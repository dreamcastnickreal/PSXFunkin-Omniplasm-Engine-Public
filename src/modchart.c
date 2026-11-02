/*
  funkinmodchartpak playback for PSXFunkin Omniplasm Engine
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#include "modchart.h"
#include "minf.h"
#include "lz4dec.h"
#include "stage.h"

#include "mem.h"
#include "io.h"

#include <string.h>
#include <stdio.h>
#include <ctype.h>

/* Keep this in lockstep with funkinmodchartpak.py: KNOWN_MODS.  The PS1
 * never receives Lua/modifier names in an MCH file (only their sampled
 * position, visual and scroll results), but a central registry prevents
 * stage/chart tooling from advertising a modifier the baker cannot emit. */
static const char *const modchart_known_mods[] =
{
	"xmod", "boost", "brake", "movex", "movey", "movez",
	"drunk", "tipsy", "drunkz", "drunkspeed", "tipsyspeed",
	"zigzag", "wave", "bumpy", "tanbumpy", "bumpyoffset", "bumpyperiod",
	"digital", "digitalz", "digitaloffset", "digitalperiod",
	"tiny", "tinyx", "tinyy", "scale", "scalex", "scaley",
	"flip", "invert", "confusion", "confusionoffset", "classicsoffset",
	"rotationx", "rotationy", "rotationz", "dizzy", "roll",
	"reverse", "split", "alternate", "cross",
	"sudden", "hidden", "stealth", "suddenoffset", "alpha",
	"parabolax", "parabolay", "parabolaz", "arrowpath",
	"beat", "centered", "centeredpath", "classics", "dark",
	"mini", "skewx", "skewy", "tornado", "tornadoz", "twirl",
	"grain", "spiralholds", "blacksphere",
	"bounce", "bouncespeed", "bounceoffset", "bouncesx", "bouncesy", "bouncesz",
	"centerrotate", "centerrotatex", "centerrotatey", "centerrotatez",
	"drugged", "fieldrotate", "fieldrotatex", "fieldrotatey", "fieldrotatez",
	"infinite", "localrotate", "localrotatex", "localrotatey", "localrotatez",
	"opponentswap", "radionic", "receptorscroll",
	"sawtooth", "sawtoothperiod", "schmovindrunk", "schmovintipsy",
	"schmovintornado", "square", "squareoffset", "squareperiod",
	"counterclockwise", "eyeshape", "schmovinarrowshape", "spiral",
	"spiraldist", "vibrate", "wiggle", NULL
};

boolean Modchart_IsKnownModifier(const char *name)
{
	const char *const *known;
	if (name == NULL || *name == '\0')
		return false;
	for (known = modchart_known_mods; *known != NULL; known++)
	{
		const char *a = name;
		const char *b = *known;
		while (*a != '\0' && *b != '\0' && tolower((unsigned char)*a) == *b)
		{
			a++;
			b++;
		}
		if (*a == '\0' && *b == '\0')
			return true;
	}
	return false;
}

//Raw baked lane: matches funkinmodchartpak.py write_mch layout.
//MCH1-4: 10 bytes (legacy format)
//MCH5: 18 bytes (extended FunkinModchart parity)
typedef struct
{
	s16 dx, dy;   //pixels
	s16 ang;      //decidegrees
	u16 scl;      //x256 (256 = 1.0)
	u8 alpha, pad;
} ModLaneLegacy;

typedef struct
{
	s16 dx, dy;   //pixels
	s16 ang;      //decidegrees
	u16 scl;      //x256 (256 = 1.0)
	u16 sclX;     //x256 (non-uniform X scale, MCH5)
	u16 sclY;     //x256 (non-uniform Y scale, MCH5)
	s16 skewX;    //decidegrees x10 (MCH5)
	s16 skewY;    //decidegrees x10 (MCH5)
	u8 alpha, pad;
} ModLaneExtended;

#define MOD_LANE_SIZE_LEGACY 10u
#define MOD_LANE_SIZE_EXTENDED 18u
#define MOD_FRAME_HEAD_SIZE_32 8u  // MCH1: s32 pos + 2x s16 spd
#define MOD_FRAME_HEAD_SIZE_64 14u // MCH2: s64 pos + 2x s16 spd + u16 reserved

//Raw baked frame header for MCH1 format (32-bit position).
typedef struct
{
	s32 pos;      //1/12 steps, may be negative
	s16 spd[2];   //scroll speed x256, player + opponent
} ModFrameHead32;

//Raw baked frame header for MCH2 format (64-bit position).
typedef struct
{
	s64 pos;      //1/12 steps, may be negative (64-bit for long songs)
	s16 spd[2];   //scroll speed x256, player + opponent
	u16 reserved; // reserved for alignment
} ModFrameHead64;

// On-demand frame pool: one reusable buffer holding ONLY the current
// song's frames. Each song loads its own .mch at stage load (while the
// drive is free) and shares the buffer, so retries/replays never churn
// the heap with alloc/free cycles (that fragmentation is what kills long
// sessions on 2MB of RAM). Only a modest pool is retained across songs;
// anything bigger is freed on Unload so a large modchart never pins RAM
// after its song ends. (Deliberately NOT streamed from CD mid-song: data
// reads pause XA music, so the whole file is pulled once up front.)
// MCH7 keeps compressed frame chunks in the source image and uses two
// alternating 16 KiB decoded buffers, avoiding a full expanded frame pool.
static u8 *mod_pool = NULL;
static u32 mod_pool_size = 0;    // bytes allocated in the pool
static u8 *mod_v7_source = NULL;
static u8 *mod_v7_cache = NULL;
static u32 *mod_v7_chunk_offsets = NULL;
static s32 *mod_v7_chunk_last_pos = NULL;
static u32 mod_v7_chunk_count = 0;
static u32 mod_v7_frames_per_chunk = 0;
static u32 mod_v7_frame_stride = 0;
static u16 mod_v7_flags = 0;
static u32 mod_v7_cache_chunk[2] = {0xFFFFFFFFu, 0xFFFFFFFFu};
static u8 mod_v7_next_cache = 0;

// Grow the modchart pool dynamically: when the current pool is too small,
// allocate up to 2x its current size (or the exact need if that exceeds 2x).
static u32 Mod_PoolGrow(u32 need)
{
	if (mod_pool_size == 0 || need > mod_pool_size * 2u)
		return need;
	return mod_pool_size * 2u;
}
/* MCH5 is already fixed-width, so its IO image is a valid frame store. */
static boolean mod_pool_direct = false;
static u8 *mod_io_data = NULL;   // IO image used directly when mod_pool_direct
static u32 mod_used = 0;         // bytes used by the active song (0 = none)
static u32 mod_frames = 0;
static u16 mod_lanes = 0;        //lanes stored in file
static u16 mod_stage_lanes = 8;  //lanes the current song uses (keys * 2)
static boolean mod_64bit = false; // TRUE for MCH2 format (64-bit positions)
static boolean mod_extended = false; // TRUE for MCH5 format (extended lane data)
static boolean mod_v6 = false;       // TRUE for MCH6 unified container
static boolean mod_v7 = false;       // TRUE for MCH7 chunked container
static u16 mod_lane_map[MODCHART_MAX_LANES]; //precomputed stage->file lane map

// Cache for binary search optimization
static u32 mod_last_best = 0;    // last found frame index
static s64 mod_last_pos = -1;    // last song position searched

//Interpolated output (int pixels for X/Y, fixed_t for angle/scale/alpha, stage lane order).
static int mod_x[MODCHART_MAX_LANES];
static int mod_y[MODCHART_MAX_LANES];
static fixed_t mod_ang[MODCHART_MAX_LANES];
static fixed_t mod_scl[MODCHART_MAX_LANES];
static fixed_t mod_sclX[MODCHART_MAX_LANES]; // MCH5: non-uniform X scale
static fixed_t mod_sclY[MODCHART_MAX_LANES]; // MCH5: non-uniform Y scale
static fixed_t mod_skewX[MODCHART_MAX_LANES]; // MCH5: X skew (decidegrees x10)
static fixed_t mod_skewY[MODCHART_MAX_LANES]; // MCH5: Y skew (decidegrees x10)
static u8 mod_alpha[MODCHART_MAX_LANES];
static u8 mod_perspective[MODCHART_MAX_LANES];
static fixed_t mod_spd[2];

static u32 Mod_FileHeadSize(void)
{
	//MCH1 header is 12 bytes (magic + lanes + frames32);
	//MCH2 header is 16 bytes (magic + lanes + frames64);
	//MCH5 header is 20 bytes (magic + lanes + flags + frames64 + reserved)
	//MCH6 header is 20 bytes (magic + lanes + flags + frames + reserved)
	if (mod_extended || mod_v6)
		return 20u;
	return mod_64bit ? 16u : 12u;
}

static u32 Mod_FrameHeadSize(void)
{
	// For MCH5, use same head size as MCH2 (64-bit with reserved)
	return mod_64bit ? MOD_FRAME_HEAD_SIZE_64 : MOD_FRAME_HEAD_SIZE_32;
}

static u32 Mod_LaneSize(void)
{
	return mod_extended ? MOD_LANE_SIZE_EXTENDED : MOD_LANE_SIZE_LEGACY;
}

/* Keep all frame walking version-aware.  MCH5 adds four 16-bit channels
 * before alpha/pad; using a fixed legacy stride here used to desynchronise
 * every lane after lane zero. */
#define MOD_LANE_SIZE Mod_LaneSize()

static const u8 *Mod_FramePtr(u32 i)
{
	if (mod_v7)
	{
		u32 chunk = i / mod_v7_frames_per_chunk;
		u32 frame_in_chunk = i % mod_v7_frames_per_chunk;
		u32 slot;
		u32 entry;
		u32 raw_len;
		u32 comp_len;
		u32 hash;
		u8 *dst;
		u32 k;

		if (chunk >= mod_v7_chunk_count)
			return NULL;
		if (mod_v7_cache_chunk[0] == chunk)
			slot = 0;
		else if (mod_v7_cache_chunk[1] == chunk)
			slot = 1;
		else
		{
			slot = mod_v7_next_cache;
			mod_v7_next_cache ^= 1u;
			entry = mod_v7_chunk_offsets[chunk];
			raw_len = (u32)mod_v7_source[entry] |
				((u32)mod_v7_source[entry + 1u] << 8) |
				((u32)mod_v7_source[entry + 2u] << 16) |
				((u32)mod_v7_source[entry + 3u] << 24);
			comp_len = (u32)mod_v7_source[entry + 4u] |
				((u32)mod_v7_source[entry + 5u] << 8) |
				((u32)mod_v7_source[entry + 6u] << 16) |
				((u32)mod_v7_source[entry + 7u] << 24);
			hash = (u32)mod_v7_source[entry + 8u] |
				((u32)mod_v7_source[entry + 9u] << 8) |
				((u32)mod_v7_source[entry + 10u] << 16) |
				((u32)mod_v7_source[entry + 11u] << 24);
			dst = mod_v7_cache + slot * 16384u;
			if (mod_v7_flags & MCH7_LZ4)
			{
				if (LZ4Dec_Decode(mod_v7_source + entry + 12u, comp_len,
					dst, raw_len) != (int)raw_len)
				{
					printf("modchart: MCH7 chunk %u decode failed\n", (unsigned)chunk);
					mod_used = 0;
					return NULL;
				}
			}
			else
			{
				for (k = 0; k < raw_len; k++)
					dst[k] = mod_v7_source[entry + 12u + k];
			}
			{
				u32 actual_hash = 2166136261u;
				for (k = 0; k < raw_len; k++)
					actual_hash = (actual_hash ^ dst[k]) * 16777619u;
				if (actual_hash != hash)
				{
					printf("modchart: MCH7 chunk %u hash mismatch\n", (unsigned)chunk);
					mod_used = 0;
					return NULL;
				}
			}
			mod_v7_cache_chunk[slot] = chunk;
		}
		return mod_v7_cache + slot * 16384u + frame_in_chunk * mod_v7_frame_stride;
	}
	//File header, then packed frames from the pool or IO data
	const u8 *base = mod_pool_direct ? mod_io_data : mod_pool;
	return base + Mod_FileHeadSize() + i * (Mod_FrameHeadSize() + (u32)mod_lanes * Mod_LaneSize());
}

static void Mod_ReadHead(const u8 *p, s64 *pos, s16 spd[2])
{
	if (mod_64bit) {
		// MCH2 format: 64-bit position
		*pos = (s64)((u64)p[0] | ((u64)p[1] << 8) | ((u64)p[2] << 16) | ((u64)p[3] << 24) |
		             ((u64)p[4] << 32) | ((u64)p[5] << 40) | ((u64)p[6] << 48) | ((u64)p[7] << 56));
		spd[0] = (s16)(p[8] | (p[9] << 8));
		spd[1] = (s16)(p[10] | (p[11] << 8));
	} else {
		// MCH1 format: 32-bit position
		*pos = (s32)((u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24));
		spd[0] = (s16)(p[4] | (p[5] << 8));
		spd[1] = (s16)(p[6] | (p[7] << 8));
	}
}

static u8 Mod_LaneAlpha(const u8 *l)
{
	return l[mod_extended ? 16 : 8];
}

static void Mod_ReadLane(const u8 *p, u16 lane, s16 *dx, s16 *dy, s16 *ang, u16 *scl, u8 *alpha)
{
	const u8 *l = p + Mod_FrameHeadSize() + (u32)lane * MOD_LANE_SIZE;
	*dx    = (s16)(l[0] | (l[1] << 8));
	*dy    = (s16)(l[2] | (l[3] << 8));
	*ang   = (s16)(l[4] | (l[5] << 8));
	*scl   = (u16)(l[6] | (l[7] << 8));
	*alpha = Mod_LaneAlpha(l);
}

static u8 Mod_LaneFlags(const u8 *l)
{
	return l[mod_extended ? 17 : 9];
}

static u8 Mod_LanePerspective(const u8 *p, u16 lane)
{
	const u8 *l = p + Mod_FrameHeadSize() + (u32)lane * MOD_LANE_SIZE;
	return Mod_LaneFlags(l);
}

static void Mod_SetExtendedOutput(u8 lane, const u8 *l)
{
	if (mod_extended)
	{
		mod_sclX[lane] = ((fixed_t)(u16)(l[8] | (l[9] << 8)) << FIXED_SHIFT) >> 8;
		mod_sclY[lane] = ((fixed_t)(u16)(l[10] | (l[11] << 8)) << FIXED_SHIFT) >> 8;
		mod_skewX[lane] = FIXED_DEC((s16)(l[12] | (l[13] << 8)), 10);
		mod_skewY[lane] = FIXED_DEC((s16)(l[14] | (l[15] << 8)), 10);
	}
	else
	{
		mod_sclX[lane] = mod_scl[lane];
		mod_sclY[lane] = mod_scl[lane];
		mod_skewX[lane] = mod_skewY[lane] = 0;
	}
}

//Map a stage lane to a file lane (identity when they match; side-relative
//wrap when a chart with different key counts reuses the file).
static u16 Mod_MapLane(u8 lane)
{
	u16 stage_keys, file_keys, side, lane_in_side;
	if (mod_lanes == 0)
		return 0;
	stage_keys = mod_stage_lanes >> 1;
	file_keys = mod_lanes >> 1;
	if (stage_keys == 0 || file_keys == 0)
		return 0;
	side = (lane >= stage_keys) ? 1 : 0;
	lane_in_side = lane - side * stage_keys;
	return side * file_keys + (lane_in_side % file_keys);
}

//MCH3 payload reader: bounds-checked LEB128 + zigzag. Disc data is never
//trusted: every read is validated and any overrun rejects the file instead
//of crashing (an address error hard-freezes the PSX). The byte source is
//either the file image (MCH3) or the inflater (MCH4); both are consumed
//strictly in order, so MCH4 needs no intermediate buffer.
typedef struct
{
	const u8 *p;
	const u8 *end;
	Minf *inf;
	boolean streamed;
	boolean bad;
} ModBits;

static u8 Mod_BitsByte(ModBits *b)
{
	int v;
	if (b->bad)
		return 0;
	if (b->streamed)
	{
		v = Minf_Get(b->inf);
		if (v < 0)
		{
			b->bad = true;
			return 0;
		}
		return (u8)v;
	}
	if (b->p >= b->end)
	{
		b->bad = true;
		return 0;
	}
	return *b->p++;
}

static u64 Mod_GetUVar(ModBits *b, unsigned max_shift)
{
	u64 v = 0;
	unsigned shift = 0;
	for (;;)
	{
		u8 byte;
		if (shift >= max_shift)
		{
			b->bad = true;
			return 0;
		}
		byte = Mod_BitsByte(b);
		if (b->bad)
			return 0;
		v |= (u64)(byte & 0x7Fu) << shift;
		if (!(byte & 0x80u))
			return v;
		shift += 7;
	}
}

static s32 Mod_Unzig32(u64 v)
{
	return (s32)(((u32)v >> 1) ^ (u32)(0u - (u32)(v & 1u)));
}

static s64 Mod_Unzig64(u64 v)
{
	return (s64)((v >> 1) ^ (0ULL - (v & 1ULL)));
}

static u16 Mod_GetU16(ModBits *b)
{
	u16 lo, hi;
	lo = Mod_BitsByte(b);
	hi = Mod_BitsByte(b);
	if (b->bad)
		return 0;
	return (u16)(lo | (hi << 8));
}

static u32 Mod_GetU32(ModBits *b)
{
	u32 v0, v1, v2, v3;
	v0 = Mod_BitsByte(b);
	v1 = Mod_BitsByte(b);
	v2 = Mod_BitsByte(b);
	v3 = Mod_BitsByte(b);
	if (b->bad)
		return 0;
	return v0 | (v1 << 8) | (v2 << 16) | (v3 << 24);
}

static u64 Mod_GetU64(ModBits *b)
{
	u64 v0, v1, v2, v3, v4, v5, v6, v7;
	v0 = Mod_BitsByte(b);
	v1 = Mod_BitsByte(b);
	v2 = Mod_BitsByte(b);
	v3 = Mod_BitsByte(b);
	v4 = Mod_BitsByte(b);
	v5 = Mod_BitsByte(b);
	v6 = Mod_BitsByte(b);
	v7 = Mod_BitsByte(b);
	if (b->bad)
		return 0;
	return v0 | (v1 << 8) | (v2 << 16) | (v3 << 24) |
	    (v4 << 32) | (v5 << 40) | (v6 << 48) | (v7 << 56);
}

static u8 Mod_GetU8(ModBits *b)
{
	u8 v = Mod_BitsByte(b);
	if (b->bad)
		return 0;
	return v;
}

typedef struct
{
	u8 *p;
	u8 *end;
	boolean bad;
} ModOut;

static void Mod_PutU8(ModOut *o, u8 v)
{
	if (o->p >= o->end)
	{
		o->bad = true;
		return;
	}
	*o->p++ = v;
}

static void Mod_PutU16(ModOut *o, u16 v)
{
	Mod_PutU8(o, (u8)v);
	Mod_PutU8(o, (u8)(v >> 8));
}

static void Mod_PutU32(ModOut *o, u32 v)
{
	Mod_PutU8(o, (u8)v);
	Mod_PutU8(o, (u8)(v >> 8));
	Mod_PutU8(o, (u8)(v >> 16));
	Mod_PutU8(o, (u8)(v >> 24));
}

static void Mod_PutU64(ModOut *o, u64 v)
{
	Mod_PutU8(o, (u8)v);
	Mod_PutU8(o, (u8)(v >> 8));
	Mod_PutU8(o, (u8)(v >> 16));
	Mod_PutU8(o, (u8)(v >> 24));
	Mod_PutU8(o, (u8)(v >> 32));
	Mod_PutU8(o, (u8)(v >> 40));
	Mod_PutU8(o, (u8)(v >> 48));
	Mod_PutU8(o, (u8)(v >> 56));
}

//Decode an MCH3 payload (memory image or inflated MCH4 stream) into the
//standard in-memory frame layout in the pool (pad and reserved bytes
//reconstructed as zero), so playback code is identical for all formats.
//All arithmetic is modular (unsigned wrap), the exact inverse of the
//baker's zigzag deltas. Returns false to reject the file on any
//inconsistency; never writes past the pool.
static boolean Mod_DecodeMCH3(ModBits *b, u8 *pool, u16 lanes, u32 frames)
{
	ModOut o;
	u64 mask_lo, mask_hi;
	u8 isconst[MODCHART_MAX_LANES];
	u32 i;
	u16 l;
	u32 rpos32 = 0;
	u64 rpos64 = 0;
	s16 rspd[2];
	s16 rdx[MODCHART_MAX_LANES], rdy[MODCHART_MAX_LANES], rang[MODCHART_MAX_LANES];
	u16 rscl[MODCHART_MAX_LANES];
	u8 ral[MODCHART_MAX_LANES], rpe[MODCHART_MAX_LANES];

	//Decoded size was validated by the caller (unpacked == header + frames);
	//cap writes at exactly that so a corrupt payload can never overflow.
	//The pool mirrors the file image, header first (Mod_FramePtr skips it).
	o.p = pool;
	o.end = pool + Mod_FileHeadSize() + frames * (Mod_FrameHeadSize() + (u32)lanes * MOD_LANE_SIZE);
	o.bad = false;

	//Reconstruct the standard file header (MCH1/MCH2 magic by width).
	if (mod_64bit)
	{
		Mod_PutU32(&o, MODCHART_MAGIC_V2);
		Mod_PutU16(&o, lanes);
		Mod_PutU16(&o, 0);
		Mod_PutU32(&o, frames);
		Mod_PutU32(&o, 0);
	}
	else
	{
		Mod_PutU32(&o, MODCHART_MAGIC_V1);
		Mod_PutU16(&o, lanes);
		Mod_PutU16(&o, 0);
		Mod_PutU32(&o, frames);
	}
	if (b->bad || o.bad)
		return false;

	//Constant-channel mask (bit lane*6+ch) and value table.
	mask_lo = Mod_GetU64(b);
	mask_hi = Mod_GetU64(b);
	if (b->bad)
		return false;
	for (l = 0; l < lanes; l++)
	{
		u8 m = 0;
		for (u8 c = 0; c < 6; c++)
		{
			u8 bit = (u8)(l * 6u + c);
			u8 set = (bit < 64u) ? (u8)((mask_lo >> bit) & 1u) : (u8)((mask_hi >> (bit - 64u)) & 1u);
			if (set)
			{
				m |= (u8)(1u << c);
				if (c < 4)
				{
					u16 v = Mod_GetU16(b);
					if (c == 0) rdx[l] = (s16)v;
					else if (c == 1) rdy[l] = (s16)v;
					else if (c == 2) rang[l] = (s16)v;
					else rscl[l] = v;
				}
				else
				{
					u8 v = Mod_GetU8(b);
					if (c == 4) ral[l] = v;
					else rpe[l] = v;
				}
			}
		}
		isconst[l] = m;
		if (b->bad)
			return false;
	}

	rspd[0] = rspd[1] = 0;
	for (i = 0; i < frames; i++)
	{
		//Position.
		if (mod_64bit)
		{
			if (i == 0)
				rpos64 = Mod_GetU64(b);
			else
				rpos64 += (u64)Mod_Unzig64(Mod_GetUVar(b, 70));
			Mod_PutU64(&o, rpos64);
		}
		else
		{
			if (i == 0)
				rpos32 = Mod_GetU32(b);
			else
				rpos32 += (u32)Mod_Unzig32(Mod_GetUVar(b, 35));
			Mod_PutU32(&o, rpos32);
		}
		//Scroll speeds.
		for (u8 s = 0; s < 2; s++)
		{
			s16 v;
			if (i == 0)
				v = (s16)Mod_GetU16(b);
			else
				v = (s16)(u16)((u16)rspd[s] + (u16)Mod_Unzig32(Mod_GetUVar(b, 35)));
			rspd[s] = v;
			Mod_PutU16(&o, (u16)v);
		}
		if (mod_64bit)
			Mod_PutU16(&o, 0); //reserved
		if (b->bad || o.bad)
			return false;
		//Lanes: dx, dy, ang, scl, alpha, persp (byte 9, the pad slot).
		for (l = 0; l < lanes; l++)
		{
			for (u8 c = 0; c < 6; c++)
			{
				if (c < 4)
				{
					u16 v;
					if (isconst[l] & (u8)(1u << c))
						v = (c == 0) ? (u16)rdx[l] : (c == 1) ? (u16)rdy[l] : (c == 2) ? (u16)rang[l] : rscl[l];
					else if (i == 0)
					{
						v = Mod_GetU16(b);
						if (c == 0) rdx[l] = (s16)v;
						else if (c == 1) rdy[l] = (s16)v;
						else if (c == 2) rang[l] = (s16)v;
						else rscl[l] = v;
					}
					else
					{
						s32 d = Mod_Unzig32(Mod_GetUVar(b, 35));
						if (c == 0) { rdx[l] = (s16)(u16)((u16)rdx[l] + (u16)d); v = (u16)rdx[l]; }
						else if (c == 1) { rdy[l] = (s16)(u16)((u16)rdy[l] + (u16)d); v = (u16)rdy[l]; }
						else if (c == 2) { rang[l] = (s16)(u16)((u16)rang[l] + (u16)d); v = (u16)rang[l]; }
						else { rscl[l] = (u16)((u16)rscl[l] + (u16)d); v = rscl[l]; }
					}
					Mod_PutU16(&o, v);
				}
				else
				{
					u8 v;
					if (isconst[l] & (u8)(1u << c))
						v = (c == 4) ? ral[l] : rpe[l];
					else if (i == 0)
					{
						v = Mod_GetU8(b);
						if (c == 4) ral[l] = v;
						else rpe[l] = v;
					}
					else
					{
						s32 d = Mod_Unzig32(Mod_GetUVar(b, 35));
						if (c == 4) { ral[l] = (u8)((u8)(ral[l] + (u8)d)); v = ral[l]; }
						else { rpe[l] = (u8)((u8)(rpe[l] + (u8)d)); v = rpe[l]; }
					}
					Mod_PutU8(&o, v);
				}
				if (b->bad || o.bad)
					return false;
			}
		}
	}
	return !b->bad && !o.bad;
}

void Modchart_Load(const char *song_name, u8 week, u8 week_song, char diff)
{
	char path[96];
	CdlFILE file;
	IO_Data raw;
	u8 *p;
	u32 magic, frames;
	u16 lanes;
	u16 mch5_flags = 0;
	u32 mch5_comp_len = 0;

	printf("Modchart_Load called: song=%s week=%d song=%d diff=%c\n", song_name, week, week_song, diff);

	Modchart_Unload();
	/* Packed MCH3/4 decode paths consult these helpers before their own
	 * header is reconstructed.  Do not let a previously played MCH5 make a
	 * subsequent legacy file use the 18-byte stride. */
	mod_64bit = false;
	mod_extended = false;
	mod_v6 = false;
	mod_v7 = false;
	
	if (song_name != NULL)
	{
		char upper_name[32];
		size_t i;
		for (i = 0; i < sizeof(upper_name) - 1 && song_name[i] != '\0'; i++)
			upper_name[i] = (char)toupper((unsigned char)song_name[i]);
		upper_name[i] = '\0';

		// Try multiple path patterns to match different disc XML layouts.
		// 1) \MODCHART\<song_name>\<week>.<song><diff>.MCH;1  (song subdir)
		// 2) \MODCHART\<week>.<song><diff>.MCH;1              (no subdir, matches disc 2 flat layout)
		sprintf(path, "\\MODCHART\\%s\\%d.%d%c.MCH;1", upper_name, week, week_song, (char)toupper((unsigned char)diff));
		if (!IO_ExistFile(path))
			sprintf(path, "\\MODCHART\\%d.%d%c.MCH;1", week, week_song, (char)toupper((unsigned char)diff));
		// 3) Disc 3 uses abbreviated subdirectory names
		if (!IO_ExistFile(path))
		{
			if (strcmp(upper_name, "APLCRE") == 0)
				sprintf(path, "\\MODCHART\\APLCRE\\%d.%d%c.MCH;1", week, week_song, (char)toupper((unsigned char)diff));
			else if (strcmp(upper_name, "FRUST") == 0)
				sprintf(path, "\\MODCHART\\FRUST\\%d.%d%c.MCH;1", week, week_song, (char)toupper((unsigned char)diff));
		}
	}
	else
	{
		path[0] = 0;
	}
		
	// Missing file just means a normal chart with zero overhead.
	if (path[0] == 0 || !IO_ExistFile(path))
	{
		printf("modchart: not found %s\n", path);
		return;
	}

	IO_FindFile(&file, path);
	raw = IO_ReadFile(&file);
	if (raw == NULL)
		return;

	p = (u8*)raw;
	if (file.size < 6u)
	{
		printf("modchart: rejected %s (truncated header)\n", path);
		Mem_Free(raw);
		return;
	}
	magic = (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
	lanes = (u16)(p[4] | (p[5] << 8));

	//MCH7 stores independently compressed frame blocks. The compressed
	//file remains resident, while two 16 KiB decoded buffers alternate
	//during playback; no CD access is needed after XA starts.
	if (magic == MODCHART_MAGIC_V7)
	{
		u32 chunk_count, offset, expected_chunks, i, previous_pos = 0;
		u32 stride, frames_per_chunk;
		boolean have_previous_pos = false;

		if (file.size < 16u)
		{
			printf("modchart: rejected %s (truncated MCH7 header)\n", path);
			Mem_Free(raw);
			return;
		}
		mod_v7_flags = (u16)(p[6] | (p[7] << 8));
		frames = (u32)p[8] | ((u32)p[9] << 8) | ((u32)p[10] << 16) | ((u32)p[11] << 24);
		chunk_count = (u32)p[12] | ((u32)p[13] << 8) | ((u32)p[14] << 16) | ((u32)p[15] << 24);
		if ((mod_v7_flags & MCH7_64BIT) || !(mod_v7_flags & MCH7_EXTENDED) ||
			(mod_v7_flags & ~(MCH7_64BIT | MCH7_EXTENDED | MCH7_LZ4)) ||
			lanes == 0 || lanes > MODCHART_MAX_LANES || frames == 0)
		{
			printf("modchart: rejected %s (bad MCH7 header)\n", path);
			Mem_Free(raw);
			return;
		}
		stride = MOD_FRAME_HEAD_SIZE_32 + (u32)lanes * MOD_LANE_SIZE_EXTENDED;
		frames_per_chunk = 16384u / stride;
		if (frames_per_chunk == 0)
		{
			printf("modchart: rejected %s (frame exceeds chunk size)\n", path);
			Mem_Free(raw);
			return;
		}
		expected_chunks = (frames - 1u) / frames_per_chunk + 1u;
		if (chunk_count != expected_chunks ||
			chunk_count > 0xFFFFFFFFu / sizeof(u32))
		{
			printf("modchart: rejected %s (bad MCH7 chunk count)\n", path);
			Mem_Free(raw);
			return;
		}

		mod_v7_source = (u8*)raw;
		raw = NULL;
		mod_v7 = true;
		mod_extended = true;
		mod_64bit = false;
		mod_v6 = false;
		mod_lanes = lanes;
		mod_frames = frames;
		mod_stage_lanes = 8;
		mod_v7_chunk_count = chunk_count;
		mod_v7_frames_per_chunk = frames_per_chunk;
		mod_v7_frame_stride = stride;
		mod_v7_chunk_offsets = (u32*)Mem_Alloc(chunk_count * sizeof(u32));
		mod_v7_chunk_last_pos = (s32*)Mem_Alloc(chunk_count * sizeof(s32));
		mod_v7_cache = (u8*)Mem_Alloc(32768u);
		if (mod_v7_chunk_offsets == NULL || mod_v7_chunk_last_pos == NULL || mod_v7_cache == NULL)
		{
			printf("modchart: MCH7 buffer allocation failed\n");
			Modchart_Unload();
			return;
		}

		offset = 16u;
		for (i = 0; i < chunk_count; i++)
		{
			u32 remaining = frames - i * frames_per_chunk;
			u32 frames_here = remaining < frames_per_chunk ? remaining : frames_per_chunk;
			u32 expected_raw = frames_here * stride;
			u32 raw_len, comp_len;
			if (offset > file.size || file.size - offset < 12u)
			{
				printf("modchart: rejected %s (truncated MCH7 chunk header)\n", path);
				Modchart_Unload();
				return;
			}
			mod_v7_chunk_offsets[i] = offset;
			raw_len = (u32)mod_v7_source[offset] |
				((u32)mod_v7_source[offset + 1u] << 8) |
				((u32)mod_v7_source[offset + 2u] << 16) |
				((u32)mod_v7_source[offset + 3u] << 24);
			comp_len = (u32)mod_v7_source[offset + 4u] |
				((u32)mod_v7_source[offset + 5u] << 8) |
				((u32)mod_v7_source[offset + 6u] << 16) |
				((u32)mod_v7_source[offset + 7u] << 24);
			if (raw_len != expected_raw || comp_len == 0 ||
				comp_len > file.size - offset - 12u ||
				(!(mod_v7_flags & MCH7_LZ4) && comp_len != raw_len))
			{
				printf("modchart: rejected %s (invalid MCH7 chunk size)\n", path);
				Modchart_Unload();
				return;
			}
			offset += 12u + comp_len;
		}
		if (offset != file.size)
		{
			printf("modchart: rejected %s (trailing MCH7 data)\n", path);
			Modchart_Unload();
			return;
		}

		// Validate every block before music starts and build an index of
		// chunk end positions so playback only searches the active block.
		for (i = 0; i < chunk_count; i++)
		{
			u32 first_frame = i * frames_per_chunk;
			u32 remaining = frames - first_frame;
			u32 frames_here = remaining < frames_per_chunk ? remaining : frames_per_chunk;
			const u8 *first = Mod_FramePtr(first_frame);
			u32 j;
			if (first == NULL)
			{
				printf("modchart: rejected %s (MCH7 decode failed)\n", path);
				Modchart_Unload();
				return;
			}
			for (j = 0; j < frames_here; j++)
			{
				u32 raw_pos = (u32)first[j * stride] |
					((u32)first[j * stride + 1u] << 8) |
					((u32)first[j * stride + 2u] << 16) |
					((u32)first[j * stride + 3u] << 24);
				s32 position = (s32)raw_pos;
				if (have_previous_pos && position < (s32)previous_pos)
				{
					printf("modchart: rejected %s (unordered MCH7 frames)\n", path);
					Modchart_Unload();
					return;
				}
				previous_pos = raw_pos;
				have_previous_pos = true;
			}
			mod_v7_chunk_last_pos[i] = (s32)previous_pos;
		}

		// Start playback with the first block already decoded and the next
		// block in the alternate buffer whenever the chart has one.
		if (Mod_FramePtr(0) == NULL ||
			(chunk_count > 1u && Mod_FramePtr(frames_per_chunk) == NULL))
		{
			printf("modchart: rejected %s (MCH7 preload failed)\n", path);
			Modchart_Unload();
			return;
		}
		mod_used = 1u;
		mod_last_pos = -1;
		printf("modchart: loaded %s (%u frames, %u lanes, MCH7, %u chunks x 16 KiB)\n",
			path, (unsigned)frames, lanes, (unsigned)chunk_count);
		Modchart_Reset();
		return;
	}

	//MCH3: lossless packed container, decoded to the standard in-memory
	//layout so playback is identical for every format.
	if (magic == MODCHART_MAGIC_V3)
	{
		u16 flags = (u16)(p[6] | (p[7] << 8));
		u32 unpacked = (u32)p[12] | ((u32)p[13] << 8) | ((u32)p[14] << 16) | ((u32)p[15] << 24);
		u32 need;
		ModBits b;
		if (file.size < 16u)
		{
			printf("modchart: rejected %s (truncated header)\n", path);
			Mem_Free(raw);
			return;
		}
		mod_64bit = (flags & 1u) != 0;
		frames = (u32)p[8] | ((u32)p[9] << 8) | ((u32)p[10] << 16) | ((u32)p[11] << 24);
		if (lanes == 0 || lanes > MODCHART_MAX_LANES || frames == 0 || frames > MODCHART_MAX_FRAMES)
		{
			printf("modchart: rejected %s (bad header: lanes %u frames %u)\n",
				path, lanes, (unsigned)frames);
			Mem_Free(raw);
			return;
		}
		need = Mod_FileHeadSize() + frames * (Mod_FrameHeadSize() + (u32)lanes * MOD_LANE_SIZE);
		if (unpacked != need)
		{
			printf("modchart: rejected %s (size mismatch)\n", path);
			Mem_Free(raw);
			return;
		}
		if (need > mod_pool_size)
		{
			if (mod_pool != NULL)
				Mem_Free(mod_pool);
			mod_pool = Mem_Alloc(Mod_PoolGrow(need));
			if (mod_pool == NULL)
			{
				//Do not leave the freed pointer dangling: a later load
				//would free it again.
				mod_pool = NULL;
				mod_pool_size = 0;
				Mem_Free(raw);
				return;
			}
			mod_pool_size = Mod_PoolGrow(need);
		}
		b.p = p + 16;
		b.end = p + file.size;
		b.inf = NULL;
		b.streamed = false;
		b.bad = false;
		if (!Mod_DecodeMCH3(&b, mod_pool, lanes, frames))
		{
			printf("modchart: rejected %s (corrupt payload)\n", path);
			mod_used = 0;
			mod_frames = 0;
			mod_lanes = 0;
			Mem_Free(raw);
			return;
		}
		Mem_Free(raw);
		mod_used = need;
		mod_lanes = lanes;
		mod_frames = frames;
		mod_stage_lanes = 8;
		printf("modchart: loaded %s (%u frames, %u lanes)\n", path, (unsigned)frames, lanes);
		Modchart_Reset();
		return;
	}

	//MCH4: compressed MCH3 payload (deflate or LZ4). Bit 1 of flags selects
	//LZ4 (fast decode, no 33KB inflater state); bit 0 selects 64-bit positions.
	//Same frames and eps as MCH3 either way. The payload is decoded to the
	//standard in-memory layout; an FNV-1a hash over the inflated bytes rejects
	//corruption that still decodes to a well-formed stream.
	if (magic == MODCHART_MAGIC_V4)
	{
		u16 flags;
		u32 unpacked, inner_len, inner_hash, comp_len;
		u32 need;
		boolean use_lz4;
		u8 *temp = NULL;
		ModBits b;
		if (file.size < 28u)
		{
			printf("modchart: rejected %s (truncated header)\n", path);
			Mem_Free(raw);
			return;
		}
		flags = (u16)(p[6] | (p[7] << 8));
		frames = (u32)p[8] | ((u32)p[9] << 8) | ((u32)p[10] << 16) | ((u32)p[11] << 24);
		unpacked = (u32)p[12] | ((u32)p[13] << 8) | ((u32)p[14] << 16) | ((u32)p[15] << 24);
		inner_len = (u32)p[16] | ((u32)p[17] << 8) | ((u32)p[18] << 16) | ((u32)p[19] << 24);
		inner_hash = (u32)p[20] | ((u32)p[21] << 8) | ((u32)p[22] << 16) | ((u32)p[23] << 24);
		comp_len = (u32)p[24] | ((u32)p[25] << 8) | ((u32)p[26] << 16) | ((u32)p[27] << 24);
		mod_64bit = (flags & 1u) != 0;
		use_lz4 = (flags & 2u) != 0;
		if (lanes == 0 || lanes > MODCHART_MAX_LANES || frames == 0 || frames > MODCHART_MAX_FRAMES_V4)
		{
			printf("modchart: rejected %s (bad header: lanes %u frames %u)\n",
				path, lanes, (unsigned)frames);
			Mem_Free(raw);
			return;
		}
		need = Mod_FileHeadSize() + frames * (Mod_FrameHeadSize() + (u32)lanes * MOD_LANE_SIZE);
		if (unpacked != need)
		{
			printf("modchart: rejected %s (size mismatch)\n", path);
			Mem_Free(raw);
			return;
		}
		//Inner payload sanity: always at least the 16-byte const mask, and
		//bounded so a corrupt header cannot force a pathological decode
		//loop. comp_len must match the file exactly: no trailing garbage.
		if (inner_len < 16u || inner_len > unpacked * 4u + 4096u || comp_len != file.size - 28u)
		{
			printf("modchart: rejected %s (bad payload header)\n", path);
			Mem_Free(raw);
			return;
		}
		if (need > mod_pool_size)
		{
			if (mod_pool != NULL)
				Mem_Free(mod_pool);
			mod_pool = Mem_Alloc(Mod_PoolGrow(need));
			if (mod_pool == NULL)
			{
				mod_pool = NULL;
				mod_pool_size = 0;
				Mem_Free(raw);
				return;
			}
			mod_pool_size = Mod_PoolGrow(need);
		}
		if (use_lz4)
		{
			//LZ4 path: decode the whole payload into a transient buffer,
			//verify its hash, then feed it to the field parser as a memory
			//image (no 33KB inflater state, no bit-by-bit Huffman).
			temp = Mem_Alloc(inner_len);
			if (temp == NULL)
			{
				Mem_Free(raw);
				return;
			}
			if (LZ4Dec_Decode(p + 28, comp_len, temp, inner_len) != (int)inner_len)
			{
				printf("modchart: rejected %s (lz4 decode failed)\n", path);
				Mem_Free(temp);
				Mem_Free(raw);
				return;
			}
			{
				u32 h = 2166136261u;
				u32 k;
				for (k = 0; k < inner_len; k++)
					h = (h ^ temp[k]) * 16777619u;
				if (h != inner_hash)
				{
					printf("modchart: rejected %s (hash mismatch)\n", path);
					Mem_Free(temp);
					Mem_Free(raw);
					return;
				}
			}
			b.p = temp;
			b.end = temp + inner_len;
			b.inf = NULL;
			b.streamed = false;
			b.bad = false;
			if (!Mod_DecodeMCH3(&b, mod_pool, lanes, frames))
			{
				printf("modchart: rejected %s (corrupt payload)\n", path);
				mod_used = 0;
				mod_frames = 0;
				mod_lanes = 0;
				Mem_Free(temp);
				Mem_Free(raw);
				return;
			}
			Mem_Free(temp);
		}
		else
		{
			//Deflate path: stream through the minimal inflater (~33KB state,
			//freed right after decode), pulling bytes straight into the field
			//parser with no intermediate buffer.
			Minf *inf;
			inf = (Minf*)Mem_Alloc(sizeof(Minf));
			if (inf == NULL)
			{
				Mem_Free(raw);
				return;
			}
			Minf_Init(inf, p + 28, comp_len, inner_len);
			b.p = NULL;
			b.end = NULL;
			b.inf = inf;
			b.streamed = true;
			b.bad = false;
			if (!Mod_DecodeMCH3(&b, mod_pool, lanes, frames) ||
			    Minf_Get(inf) >= 0 || !Minf_Done(inf) || inf->hash != inner_hash)
			{
				printf("modchart: rejected %s (corrupt payload)\n", path);
				mod_used = 0;
				mod_frames = 0;
				mod_lanes = 0;
				Mem_Free(inf);
				Mem_Free(raw);
				return;
			}
			Mem_Free(inf);
		}
		Mem_Free(raw);
		mod_used = need;
		mod_lanes = lanes;
		mod_frames = frames;
		mod_stage_lanes = 8;
		printf("modchart: loaded %s (%u frames, %u lanes)\n", path, (unsigned)frames, lanes);
		Modchart_Reset();
		return;
	}

	//MCH6: unified container — all features (movements, scales, rotations,
	//skews, perspectives), optional deflate/LZ4 compression, single format
	//that replaces MCH1-MCH5. Engine still reads legacy containers for
	//backward compatibility.
	if (magic == MODCHART_MAGIC_V6)
	{
		if (file.size < 28u) { Mem_Free(raw); return; }
		u16 flags = (u16)(p[6] | (p[7] << 8));
		u32 frames_v6 = (u32)p[8] | ((u32)p[9] << 8) | ((u32)p[10] << 16) | ((u32)p[11] << 24);
		u32 unpacked = (u32)p[12] | ((u32)p[13] << 8) | ((u32)p[14] << 16) | ((u32)p[15] << 24);
		u32 inner_hash = (u32)p[16] | ((u32)p[17] << 8) | ((u32)p[18] << 16) | ((u32)p[19] << 24);
		u32 comp_len = (u32)p[20] | ((u32)p[21] << 8) | ((u32)p[22] << 16) | ((u32)p[23] << 24);
		mod_64bit = (flags & MCH6_64BIT) != 0;
		mod_extended = (flags & MCH6_EXTENDED) != 0;
		mod_v6 = true;
		boolean use_lz4 = (flags & (MCH6_COMPRESSED | MCH6_LZ4)) == (MCH6_COMPRESSED | MCH6_LZ4);
		frames = frames_v6;
		if (lanes == 0 || lanes > MODCHART_MAX_LANES || frames == 0 || frames > MODCHART_MAX_FRAMES_V6)
		{
			printf("modchart: rejected %s (bad header: lanes %u frames %u)\n", path, lanes, (unsigned)frames);
			Mem_Free(raw);
			return;
		}
		u32 need = Mod_FileHeadSize() + frames * (Mod_FrameHeadSize() + (u32)lanes * Mod_LaneSize());
		//unpacked is the frame-payload size (excludes the 20-byte runtime header)
		if (unpacked != 0 && unpacked != need - 20u)
		{
			printf("modchart: rejected %s (size mismatch: unpacked=%u need=%u)\n", path, unpacked, need);
			Mem_Free(raw);
			return;
		}
		u32 file_need = (flags & MCH6_COMPRESSED) ? 28u + comp_len : 28u + (need - 20u);
		if (file.size < file_need)
		{
			printf("modchart: rejected %s (truncated file: size=%u need=%u)\n", path, file.size, file_need);
			Mem_Free(raw);
			return;
		}
		if (need > mod_pool_size)
		{
			if (mod_pool != NULL)
				Mem_Free(mod_pool);
			mod_pool = Mem_Alloc(Mod_PoolGrow(need));
			if (mod_pool == NULL)
			{
				printf("modchart: MCH6 alloc failed need=%u\\n", need);
				mod_pool_size = 0;
				Mem_Free(raw);
				return;
			}
			mod_pool_size = Mod_PoolGrow(need);
		}
		if (flags & MCH6_COMPRESSED)
		{
			if (use_lz4)
			{
				//LZ4 raw block: decode payload into the pool's frame region
				u32 frame_len = need - 20u;
				if (LZ4Dec_Decode(p + 28, comp_len, mod_pool + 20, frame_len) != (int)frame_len)
				{
					printf("modchart: MCH6 lz4 decode failed\n");
					Mem_Free(raw);
					mod_used = 0;
					return;
				}
				{
					u32 h = 2166136261u;
					u32 k;
					for (k = 0; k < frame_len; k++)
						h = (h ^ mod_pool[20u + k]) * 16777619u;
					if (h != inner_hash)
					{
						printf("modchart: MCH6 lz4 hash mismatch\n");
						Mem_Free(raw);
						mod_used = 0;
						return;
					}
				}
				//Construct the 20-byte runtime header (frames zero-extended to u64)
				mod_pool[0] = p[0]; mod_pool[1] = p[1]; mod_pool[2] = p[2]; mod_pool[3] = p[3];
				mod_pool[4] = p[4]; mod_pool[5] = p[5];
				mod_pool[6] = p[6]; mod_pool[7] = p[7];
				mod_pool[8] = p[8]; mod_pool[9] = p[9]; mod_pool[10] = p[10]; mod_pool[11] = p[11];
				mod_pool[12] = 0; mod_pool[13] = 0; mod_pool[14] = 0; mod_pool[15] = 0;
				mod_pool[16] = 0; mod_pool[17] = 0; mod_pool[18] = 0; mod_pool[19] = 0;
			}
			else
			{
				//Raw deflate payload via the minimal inflater
				Minf *inf = (Minf*)Mem_Alloc(sizeof(Minf));
				u32 k;
				u32 frame_len = need - 20u;
				if (inf == NULL) { Mem_Free(raw); return; }
				mod_pool[0] = p[0]; mod_pool[1] = p[1]; mod_pool[2] = p[2]; mod_pool[3] = p[3];
				mod_pool[4] = p[4]; mod_pool[5] = p[5];
				mod_pool[6] = p[6]; mod_pool[7] = p[7];
				mod_pool[8] = p[8]; mod_pool[9] = p[9]; mod_pool[10] = p[10]; mod_pool[11] = p[11];
				mod_pool[12] = 0; mod_pool[13] = 0; mod_pool[14] = 0; mod_pool[15] = 0;
				mod_pool[16] = 0; mod_pool[17] = 0; mod_pool[18] = 0; mod_pool[19] = 0;
				Minf_Init(inf, p + 28, comp_len, frame_len);
				for (k = 20u; k < need; k++)
				{
					int byte = Minf_Get(inf);
					if (byte < 0) break;
					mod_pool[k] = (u8)byte;
				}
				if (k != need || Minf_Get(inf) >= 0 || !Minf_Done(inf) || inf->hash != inner_hash)
				{
					printf("modchart: MCH6 decompress failed\n");
					Mem_Free(inf); Mem_Free(raw); mod_used = 0; return;
				}
				Mem_Free(inf);
			}
		}
		else
		{
			//Raw (uncompressed): construct the 20-byte runtime header and
			//copy frame data directly from file offset 28.
			mod_pool[0] = p[0]; mod_pool[1] = p[1]; mod_pool[2] = p[2]; mod_pool[3] = p[3]; //magic
			mod_pool[4] = p[4]; mod_pool[5] = p[5];                                        //lanes
			mod_pool[6] = p[6]; mod_pool[7] = p[7];                                        //flags
			mod_pool[8] = p[8]; mod_pool[9] = p[9]; mod_pool[10] = p[10]; mod_pool[11] = p[11]; //frames (zero-extended to frames64)
			mod_pool[12] = 0; mod_pool[13] = 0; mod_pool[14] = 0; mod_pool[15] = 0;
			mod_pool[16] = 0; mod_pool[17] = 0; mod_pool[18] = 0; mod_pool[19] = 0;        //reserved
			u32 frame_data_size = need - 20u;
			for (u32 k = 0; k < frame_data_size; k++)
				mod_pool[20u + k] = p[28u + k];
		}
		Mem_Free(raw);
		mod_used = need;
		mod_pool_direct = false;
		mod_lanes = lanes;
		mod_frames = frames;
		mod_stage_lanes = 8;
		printf("modchart: loaded %s (%u frames, %u lanes, MCH6%s%s%s)\n", path, (unsigned)frames, lanes,
			mod_extended ? " ext" : "",
			(flags & MCH6_COMPRESSED) ? (use_lz4 ? " lz4" : " deflate") : " raw",
			mod_64bit ? " 64bit" : "");
		Modchart_Reset();
		return;
	}
	
	// Detect format version
	mod_64bit = (magic == MODCHART_MAGIC_V2); // 'MCH2'
	mod_extended = (magic == MODCHART_MAGIC_V5); // 'MCH5' (extended FunkinModchart parity)
	
	if (mod_extended) {
		// MCH5 format: 64-bit frame count + flags (header is 32 bytes with hash)
		if (file.size < 32u) { Mem_Free(raw); return; }
		u16 flags = (u16)(p[6] | (p[7] << 8));
		u64 frames64 = (u64)p[8] | ((u64)p[9] << 8) | ((u64)p[10] << 16) | ((u64)p[11] << 24) |
		               ((u64)p[12] << 32) | ((u64)p[13] << 40) | ((u64)p[14] << 48) | ((u64)p[15] << 56);
		mod_64bit = true; // MCH5 always uses 64-bit positions
		mch5_flags = flags;
		if (flags & 1u)
		{
			if (file.size < 32u) { Mem_Free(raw); return; }
			u32 unpacked = (u32)p[16] | ((u32)p[17] << 8) | ((u32)p[18] << 16) | ((u32)p[19] << 24);
			u32 inner_hash = (u32)p[20] | ((u32)p[21] << 8) | ((u32)p[22] << 16) | ((u32)p[23] << 24);
			mch5_comp_len = (u32)p[24] | ((u32)p[25] << 8) | ((u32)p[26] << 16) | ((u32)p[27] << 24);
			printf("modchart: MCH5 compressed flags=%u frames=%llu unpacked=%u hash=%08x comp_len=%u file_size=%u\n", flags, frames64, unpacked, inner_hash, mch5_comp_len, file.size);
		}
		//Frame counts are still bounded; saturate so the u32 cast cannot wrap
		if (frames64 > MODCHART_MAX_FRAMES_V5)
			frames = MODCHART_MAX_FRAMES_V5;
		else
			frames = (u32)frames64;
	} else if (mod_64bit) {
		// MCH2 format: 64-bit frame count (header is 16 bytes)
		u64 frames64 = (u64)p[8] | ((u64)p[9] << 8) | ((u64)p[10] << 16) | ((u64)p[11] << 24) |
		               ((u64)p[12] << 32) | ((u64)p[13] << 40) | ((u64)p[14] << 48) | ((u64)p[15] << 56);
		//Frame counts are still bounded (see reject below); saturate so the
		//u32 cast below cannot wrap a huge value into a small one.
		if (frames64 > MODCHART_MAX_FRAMES)
			frames = MODCHART_MAX_FRAMES + 1u;
		else
			frames = (u32)frames64;
	} else {
		// MCH1 format: 32-bit frame count (header is 12 bytes)
		frames = (u32)p[8] | ((u32)p[9] << 8) | ((u32)p[10] << 16) | ((u32)p[11] << 24);
	}

	if ((magic != MODCHART_MAGIC_V1 && magic != MODCHART_MAGIC_V2 && magic != MODCHART_MAGIC_V5) || lanes == 0 || lanes > MODCHART_MAX_LANES || frames == 0 || frames > (mod_extended ? MODCHART_MAX_FRAMES_V5 : MODCHART_MAX_FRAMES))
	{
		printf("modchart: rejected %s (bad header: magic %08x lanes %u frames %u ext=%d 64bit=%d)\n",
			path, magic, lanes, (unsigned)frames, mod_extended, mod_64bit);
		Mem_Free(raw);
		return;
	}
	if (file.size < ((mod_extended && (mch5_flags & 1u)) ? 32u + mch5_comp_len :
		Mod_FileHeadSize() + frames * (Mod_FrameHeadSize() + (u32)lanes * Mod_LaneSize())))
	{
		printf("modchart: rejected %s (truncated file: size=%u need=%u flags=%x comp_len=%u)\n",
			path, file.size,
			(mod_extended && (mch5_flags & 1u)) ? 32u + mch5_comp_len :
				Mod_FileHeadSize() + frames * (Mod_FrameHeadSize() + (u32)lanes * Mod_LaneSize()),
			mch5_flags, mch5_comp_len);
		Mem_Free(raw);
		return;
	}

	//MCH5 is a fixed-width, directly addressable file. Use IO data directly.
	//For MCH5 with compression, decompress into pool. For uncompressed MCH5 or other formats, use pool.
	{
		u32 need = Mod_FileHeadSize() + frames * (Mod_FrameHeadSize() + (u32)lanes * Mod_LaneSize());
		if (mod_extended && (mch5_flags & 1u))
		{
			// Compressed MCH5 - decompress into pool. flags bit 1 selects
			// LZ4 (fast PSX decode, matches MCH4); otherwise the payload is
			// raw deflate via the minimal inflater.
			boolean use_lz4 = (mch5_flags & 2u) != 0;
			u32 inner_hash = (u32)p[20] | ((u32)p[21] << 8) | ((u32)p[22] << 16) | ((u32)p[23] << 24);
			u32 k;
			if (need > mod_pool_size)
			{
				if (mod_pool != NULL)
					Mem_Free(mod_pool);
				mod_pool = Mem_Alloc(Mod_PoolGrow(need));
				if (mod_pool == NULL)
				{
					printf("modchart: MCH5 alloc failed need=%u\\n", need);
					Mem_Free(raw);
					return;
				}
				mod_pool_size = Mod_PoolGrow(need);
			}
			if (use_lz4)
			{
				// LZ4 raw block: decode straight into the pool's frame region
				// (the 20-byte runtime header is copied in afterwards).
				u32 frame_len = need - 20u;
				if (LZ4Dec_Decode(p + 32, mch5_comp_len, mod_pool + 20, frame_len) != (int)frame_len)
				{
					printf("modchart: MCH5 lz4 decode failed\n");
					Mem_Free(raw);
					mod_used = 0;
					return;
				}
				{
					u32 h = 2166136261u;
					for (k = 0; k < frame_len; k++)
						h = (h ^ mod_pool[20u + k]) * 16777619u;
					if (h != inner_hash)
					{
						printf("modchart: MCH5 lz4 hash mismatch\n");
						Mem_Free(raw);
						mod_used = 0;
						return;
					}
				}
				mod_pool[0] = p[0]; mod_pool[1] = p[1]; mod_pool[2] = p[2]; mod_pool[3] = p[3];
				mod_pool[4] = p[4]; mod_pool[5] = p[5];
				mod_pool[6] = p[6]; mod_pool[7] = p[7];
				for (k = 8u; k < 16u; k++) mod_pool[k] = p[k];
				mod_pool[16] = 0; mod_pool[17] = 0; mod_pool[18] = 0; mod_pool[19] = 0;
				Mem_Free(raw);
				mod_pool_direct = false;
				mod_used = need;
			}
			else
			{
				// Raw deflate payload via the minimal inflater.
				Minf *inf = (Minf*)Mem_Alloc(sizeof(Minf));
				if (inf == NULL) { Mem_Free(raw); return; }
				mod_pool[0] = p[0]; mod_pool[1] = p[1]; mod_pool[2] = p[2]; mod_pool[3] = p[3];
				mod_pool[4] = p[4]; mod_pool[5] = p[5];
				mod_pool[6] = p[6]; mod_pool[7] = p[7];
				for (k = 8u; k < 16u; k++) mod_pool[k] = p[k];
				mod_pool[16] = 0; mod_pool[17] = 0; mod_pool[18] = 0; mod_pool[19] = 0;
				Minf_Init(inf, p + 32, mch5_comp_len, need - 20u);
				for (k = 20u; k < need; k++)
				{
					int byte = Minf_Get(inf);
					if (byte < 0) break;
					mod_pool[k] = (u8)byte;
				}
				if (k != need || Minf_Get(inf) >= 0 || !Minf_Done(inf) || inf->hash != inner_hash)
				{
					printf("modchart: MCH5 decompress failed\n");
					Mem_Free(inf); Mem_Free(raw); mod_used = 0; return;
				}
				Mem_Free(inf);
				Mem_Free(raw);
				mod_used = need;
			}
		}
		else if (mod_extended)
		{
			// Uncompressed MCH5 - file has 32-byte header, need 20-byte runtime format
			// Allocate pool and copy with correct header size
			u32 need = Mod_FileHeadSize() + frames * (Mod_FrameHeadSize() + (u32)lanes * Mod_LaneSize());
			if (need > mod_pool_size)
			{
				if (mod_pool != NULL)
					Mem_Free(mod_pool);
				mod_pool = Mem_Alloc(Mod_PoolGrow(need));
				if (mod_pool == NULL)
				{
					Mem_Free(raw);
					return;
				}
				mod_pool_size = Mod_PoolGrow(need);
			}
			// Copy 20-byte header (magic, lanes, flags, frames64, reserved)
			for (u32 k = 0; k < 8u; k++) mod_pool[k] = p[k];
			for (u32 k = 8u; k < 16u; k++) mod_pool[k] = p[k];
			mod_pool[16] = 0; mod_pool[17] = 0; mod_pool[18] = 0; mod_pool[19] = 0;
			// Copy frame data from file offset 32 (skip hash fields)
			u32 frame_data_size = need - 20u;
			for (u32 k = 0; k < frame_data_size; k++)
				mod_pool[20u + k] = p[32u + k];
			Mem_Free(raw);
			mod_used = need;
			mod_pool_direct = false;
		}
		else
		{
			// Other formats - use pool
			if (need > mod_pool_size)
			{
				if (mod_pool != NULL)
					Mem_Free(mod_pool);
				mod_pool = Mem_Alloc(Mod_PoolGrow(need));
				if (mod_pool == NULL)
				{
					Mem_Free(raw);
					return;
				}
				mod_pool_size = Mod_PoolGrow(need);
			}
			for (u32 k = 0; k < need; k++)
				mod_pool[k] = p[k];
			Mem_Free(raw);
			mod_used = need;
		}
	}

	mod_lanes = lanes;
	mod_frames = frames;
	mod_stage_lanes = 8;

	printf("modchart: loaded %s (%u frames, %u lanes, %s)\n", path, (unsigned)frames, lanes, mod_extended ? "MCH5" : (mod_64bit ? "MCH2" : "MCH1"));
	printf("modchart: active check: pool=%p used=%u frames=%u\n", mod_pool, mod_used, mod_frames);
	printf("modchart: IsActive() returns %d\n", Modchart_IsActive());

	//Identity output until the first tick.
	Modchart_Reset();
}

void Modchart_Reset(void)
{
	for (u8 i = 0; i < MODCHART_MAX_LANES; i++)
	{
		mod_x[i] = 0;
		mod_y[i] = 0;
		mod_ang[i] = 0;
		//Default scale is FIXED_DEC(100,100) == 1.0: 32px notes at base size.
		//sizex2 should be sizex1 until scale changes it to 0.5 or 2
		mod_scl[i] = FIXED_DEC(100,100);
		mod_sclX[i] = FIXED_DEC(100,100);
		mod_sclY[i] = FIXED_DEC(100,100);
		mod_skewX[i] = 0;
		mod_skewY[i] = 0;
		mod_alpha[i] = 255;
		mod_perspective[i] = 0;
	}
	mod_spd[0] = mod_spd[1] = FIXED_UNIT;
	
	// Reset cache
	mod_last_best = 0;
	mod_last_pos = -1;
}

void Modchart_Unload(void)
{
	//Mark the pool inactive...
	mod_used = 0;
	mod_frames = 0;
	mod_lanes = 0;
	//...and return oversized buffers to the heap: only a modest reusable
	//pool is kept across songs, so memory is held on demand (while a
	//modchart song is loaded) instead of pinning the biggest file seen.
	if (mod_pool != NULL)
	{
		Mem_Free(mod_pool);
		mod_pool = NULL;
		mod_pool_size = 0;
	}
	if (mod_v7_source != NULL)
		Mem_Free(mod_v7_source);
	if (mod_v7_cache != NULL)
		Mem_Free(mod_v7_cache);
	if (mod_v7_chunk_offsets != NULL)
		Mem_Free(mod_v7_chunk_offsets);
	if (mod_v7_chunk_last_pos != NULL)
		Mem_Free(mod_v7_chunk_last_pos);
	mod_v7_source = NULL;
	mod_v7_cache = NULL;
	mod_v7_chunk_offsets = NULL;
	mod_v7_chunk_last_pos = NULL;
	mod_v7_chunk_count = 0;
	mod_v7_frames_per_chunk = 0;
	mod_v7_frame_stride = 0;
	mod_v7_flags = 0;
	mod_v7_cache_chunk[0] = mod_v7_cache_chunk[1] = 0xFFFFFFFFu;
	mod_v7_next_cache = 0;
	mod_pool_direct = false;
	mod_extended = false;
	mod_64bit = false;
	mod_v6 = false;
	mod_v7 = false;
	Modchart_Reset();
}

boolean Modchart_IsActive(void)
{
	return (mod_pool != NULL || mod_v7_source != NULL) && mod_used != 0 && mod_frames != 0;
}

void Modchart_Tick(u64 song_pos)
{
	s64 cur;
	u32 lo, hi, best;
	s64 p0, p1;
	s16 spd0[2], spd1[2];
	fixed_t t;
	u8 i;
	u32 head_size;

	if (!Modchart_IsActive())
		return;
	//Paranoia: hi = mod_frames - 1 underflows to 0xFFFFFFFF when empty and
	//the binary search below would then read far out of bounds (an address
	//error hard-freezes the PSX). IsActive already implies non-empty, but
	//this costs nothing.
	if (mod_frames == 0)
		return;
	// Disable stale-frame cache: it could hold an old frame and skip motion.
	mod_last_pos = -1;

	//Song positions are small (note_scroll >> FIXED_SHIFT); saturate any
	//sentinel (e.g. 0xFFFFFFFFFFFFFFFF) into s32 range so the 32-bit lerp
	//below never overflows.
	if (song_pos >= (u64)0x7FFFFFFF)
		cur = (s64)0x7FFFFFFF;
	else
		cur = (s64)song_pos;

	head_size = Mod_FrameHeadSize();

	if (mod_v7)
	{
		u32 chunk_lo = 0, chunk_hi = mod_v7_chunk_count;
		u32 chunk, first_frame, last_frame;
		s64 first_pos;
		s16 dummy[2];
		const u8 *first_ptr;

		// Find the first chunk whose final frame is after cur. This keeps
		// the per-tick search inside one 16 KiB block instead of decoding
		// arbitrary blocks while doing a whole-chart binary search.
		while (chunk_lo < chunk_hi)
		{
			u32 mid = (chunk_lo + chunk_hi) >> 1;
			if ((s64)mod_v7_chunk_last_pos[mid] <= cur)
				chunk_lo = mid + 1u;
			else
				chunk_hi = mid;
		}
		chunk = chunk_lo < mod_v7_chunk_count ? chunk_lo : mod_v7_chunk_count - 1u;
		first_frame = chunk * mod_v7_frames_per_chunk;
		last_frame = first_frame + mod_v7_frames_per_chunk - 1u;
		if (last_frame >= mod_frames)
			last_frame = mod_frames - 1u;
		first_ptr = Mod_FramePtr(first_frame);
		Mod_ReadHead(first_ptr, &first_pos, dummy);
		if (cur < first_pos && chunk != 0)
			best = first_frame - 1u;
		else
		{
			lo = first_frame;
			hi = last_frame;
			best = first_frame;
			while (lo <= hi)
			{
				u32 mid = (lo + hi) >> 1;
				s64 mp;
				const u8 *frame = Mod_FramePtr(mid);
				Mod_ReadHead(frame, &mp, dummy);
				if (mp <= cur)
				{
					best = mid;
					lo = mid + 1u;
				}
				else
				{
					if (mid == first_frame)
						break;
					hi = mid - 1u;
				}
			}
		}
	}
	else
	{
		//Binary search: last frame with pos <= cur.
		lo = 0;
		hi = mod_frames - 1;
		best = 0;
		while (lo <= hi)
		{
			u32 mid = (lo + hi) >> 1;
			s64 mp;
			s16 dummy[2];
			Mod_ReadHead(Mod_FramePtr(mid), &mp, dummy);
			if (mp <= cur)
			{
				best = mid;
				lo = mid + 1u;
				if (mid == mod_frames - 1)
					break;
			}
			else
			{
				if (mid == 0)
					break;
				hi = mid - 1u;
			}
		}
	}

	//Hold first frame before the start, hold last frame past the end.
	if (best >= mod_frames - 1)
	{
		const u8 *p = Mod_FramePtr(mod_frames - 1);
		Mod_ReadHead(p, &p0, spd0);
		mod_spd[0] = ((fixed_t)spd0[0] << FIXED_SHIFT) >> 8;
		mod_spd[1] = ((fixed_t)spd0[1] << FIXED_SHIFT) >> 8;
		{
			const u8 *lane_base = p + head_size;
for (i = 0; i < mod_stage_lanes && i < MODCHART_MAX_LANES; i++)
			{
				u16 flane = Mod_MapLane(i);
				const u8 *l = lane_base + (u32)flane * MOD_LANE_SIZE;
				s16 dx, dy, ang;
				u16 scl;
				u8 alpha;
				Mod_ReadLane(p, flane, &dx, &dy, &ang, &scl, &alpha);
				mod_perspective[i] = Mod_LanePerspective(p, flane);
				mod_x[i] = dx;
				mod_y[i] = dy;
				mod_ang[i] = FIXED_DEC(ang, 10);
				mod_scl[i] = ((fixed_t)scl << FIXED_SHIFT) >> 8;
				Mod_SetExtendedOutput(i, l);
				mod_alpha[i] = alpha;
			}
		}
		static int update_count = 0;
		if (update_count < 3)
		{
			printf("modchart update: cur=%lld mod_x[0]=%d mod_y[0]=%d mod_ang[0]=%d\n", cur, mod_x[0], mod_y[0], (int)(mod_ang[0] >> FIXED_SHIFT));
			update_count++;
		}
		return;
	}
	if (best == 0)
	{
		s64 mp;
		s16 dummy[2];
		Mod_ReadHead(Mod_FramePtr(0), &mp, dummy);
		if (cur <= mp)
		{
			const u8 *p = Mod_FramePtr(0);
			Mod_ReadHead(p, &p0, spd0);
			mod_spd[0] = ((fixed_t)spd0[0] << FIXED_SHIFT) >> 8;
			mod_spd[1] = ((fixed_t)spd0[1] << FIXED_SHIFT) >> 8;
			{
				const u8 *lane_base = p + head_size;
				for (i = 0; i < mod_stage_lanes && i < MODCHART_MAX_LANES; i++)
				{
					u16 flane = Mod_MapLane(i);
					const u8 *l = lane_base + (u32)flane * MOD_LANE_SIZE;
					s16 dx, dy, ang;
					u16 scl;
					u8 alpha;
					Mod_ReadLane(p, flane, &dx, &dy, &ang, &scl, &alpha);
					mod_perspective[i] = Mod_LanePerspective(p, flane);
					mod_x[i] = dx;
					mod_y[i] = dy;
					mod_ang[i] = FIXED_DEC(ang, 10);
					mod_scl[i] = ((fixed_t)scl << FIXED_SHIFT) >> 8;
					Mod_SetExtendedOutput(i, l);
					mod_alpha[i] = alpha;
				}
			}
			return;
		}
	}

	//Lerp between best and best+1 (32-bit fixed, no 64-bit needed: lane
	//deltas are small and t is 0..1024).
	{
		const u8 *pa = Mod_FramePtr(best);
		const u8 *pb = Mod_FramePtr(best + 1);
		Mod_ReadHead(pa, &p0, spd0);
		Mod_ReadHead(pb, &p1, spd1);
		if (p1 <= p0)
			t = 0;
		else
		{
			//Frame deltas are small, so narrow to 32-bit before the shift
			//and divide: keeps everything in 32-bit arithmetic (no
			//__divdi3 on MIPS1 freestanding) without overflow.
			s32 diff32 = (s32)(cur - p0);
			s32 span32 = (s32)(p1 - p0);
			if (diff32 <= 0)
				t = 0;
			else if (diff32 >= span32)
				t = FIXED_UNIT;
			else
				t = (fixed_t)((diff32 << FIXED_SHIFT) / span32);
		}
		if (t < 0)
			t = 0;
		if (t > FIXED_UNIT)
			t = FIXED_UNIT;

		// Optimized: skip interpolation when t is 0 or FIXED_UNIT
		if (t == 0)
		{
			mod_spd[0] = ((fixed_t)spd0[0] << FIXED_SHIFT) >> 8;
			mod_spd[1] = ((fixed_t)spd0[1] << FIXED_SHIFT) >> 8;
			{
				const u8 *lane_base = pa + head_size;
				for (i = 0; i < mod_stage_lanes && i < MODCHART_MAX_LANES; i++)
				{
					u16 flane = Mod_MapLane(i);
					const u8 *l = lane_base + (u32)flane * MOD_LANE_SIZE;
					s16 dx, dy, ang;
					u16 scl;
					u8 alpha;
					Mod_ReadLane(pa, flane, &dx, &dy, &ang, &scl, &alpha);
					mod_perspective[i] = Mod_LanePerspective(pa, flane);
					mod_x[i] = dx;
					mod_y[i] = dy;
					mod_ang[i] = FIXED_DEC(ang, 10);
					mod_scl[i] = ((fixed_t)scl << FIXED_SHIFT) >> 8;
					Mod_SetExtendedOutput(i, l);
					mod_alpha[i] = alpha;
				}
			}
		}
		else if (t == FIXED_UNIT)
		{
			mod_spd[0] = ((fixed_t)spd1[0] << FIXED_SHIFT) >> 8;
			mod_spd[1] = ((fixed_t)spd1[1] << FIXED_SHIFT) >> 8;
			{
				const u8 *lane_base = pb + head_size;
				for (i = 0; i < mod_stage_lanes && i < MODCHART_MAX_LANES; i++)
				{
					u16 flane = Mod_MapLane(i);
					const u8 *l = lane_base + (u32)flane * MOD_LANE_SIZE;
					s16 dx, dy, ang;
					u16 scl;
					u8 alpha;
					Mod_ReadLane(pb, flane, &dx, &dy, &ang, &scl, &alpha);
					mod_perspective[i] = Mod_LanePerspective(pb, flane);
					mod_x[i] = dx;
					mod_y[i] = dy;
					mod_ang[i] = FIXED_DEC(ang, 10);
					mod_scl[i] = ((fixed_t)scl << FIXED_SHIFT) >> 8;
					Mod_SetExtendedOutput(i, l);
					mod_alpha[i] = alpha;
				}
			}
		}
		else
		{
			// Full interpolation
			mod_spd[0] = (((fixed_t)spd0[0] * FIXED_UNIT + (fixed_t)(spd1[0] - spd0[0]) * t) >> 8);
			mod_spd[1] = (((fixed_t)spd0[1] * FIXED_UNIT + (fixed_t)(spd1[1] - spd0[1]) * t) >> 8);

			{
				const u8 *lane_base_a = pa + head_size;
				const u8 *lane_base_b = pb + head_size;
				for (i = 0; i < mod_stage_lanes && i < MODCHART_MAX_LANES; i++)
				{
					s16 adx, ady, aang, bdx, bdy, bang;
					u16 ascl, bscl;
					u8 aalpha, balpha;
					u16 flane = Mod_MapLane(i);
					const u8 *la = lane_base_a + (u32)flane * MOD_LANE_SIZE;
					const u8 *lb = lane_base_b + (u32)flane * MOD_LANE_SIZE;
					Mod_ReadLane(pa, flane, &adx, &ady, &aang, &ascl, &aalpha);
					Mod_ReadLane(pb, flane, &bdx, &bdy, &bang, &bscl, &balpha);
					mod_perspective[i] = (u8)(Mod_LanePerspective(pa, flane) | Mod_LanePerspective(pb, flane));
					mod_x[i] = adx + ((bdx - adx) * t >> FIXED_SHIFT);
					mod_y[i] = ady + ((bdy - ady) * t >> FIXED_SHIFT);
					mod_ang[i] = FIXED_DEC(aang, 10) + (fixed_t)(((s32)(bang - aang) * t) / 10);
					mod_scl[i] = (((fixed_t)ascl * FIXED_UNIT + (fixed_t)((s32)bscl - (s32)ascl) * t) >> 8);
					if (mod_extended)
					{
						u16 asx = (u16)(la[8] | (la[9] << 8)), bsx = (u16)(lb[8] | (lb[9] << 8));
						u16 asy = (u16)(la[10] | (la[11] << 8)), bsy = (u16)(lb[10] | (lb[11] << 8));
						s16 akx = (s16)(la[12] | (la[13] << 8)), bkx = (s16)(lb[12] | (lb[13] << 8));
						s16 aky = (s16)(la[14] | (la[15] << 8)), bky = (s16)(lb[14] | (lb[15] << 8));
						mod_sclX[i] = (((fixed_t)asx * FIXED_UNIT + (fixed_t)((s32)bsx - asx) * t) >> 8);
						mod_sclY[i] = (((fixed_t)asy * FIXED_UNIT + (fixed_t)((s32)bsy - asy) * t) >> 8);
						mod_skewX[i] = FIXED_DEC(akx, 10) + (fixed_t)(((s32)(bkx - akx) * t) / 10);
						mod_skewY[i] = FIXED_DEC(aky, 10) + (fixed_t)(((s32)(bky - aky) * t) / 10);
					}
					else Mod_SetExtendedOutput(i, la);
					mod_alpha[i] = (u8)((s32)aalpha + (((s32)balpha - (s32)aalpha) * t >> FIXED_SHIFT));
				}
			}
			static int interp_count = 0;
			if (interp_count < 3)
			{
				printf("modchart interp: cur=%lld mod_x[0]=%d mod_y[0]=%d mod_ang[0]=%d\n", cur, mod_x[0], mod_y[0], (int)(mod_ang[0] >> FIXED_SHIFT));
				interp_count++;
			}
		}
	}
}

int Modchart_GetX(u8 lane)
{
	// MCH7 keeps its source outside mod_pool.
	if ((mod_pool == NULL && mod_v7_source == NULL) ||
		mod_used == 0 || lane >= MODCHART_MAX_LANES)
		return 0;
	return mod_x[lane];
}

int Modchart_GetY(u8 lane)
{
	if ((mod_pool == NULL && mod_v7_source == NULL) ||
		mod_used == 0 || lane >= MODCHART_MAX_LANES)
		return 0;
	return mod_y[lane];
}

fixed_t Modchart_GetAngle(u8 lane)
{
	if ((mod_pool == NULL && mod_v7_source == NULL) ||
		mod_used == 0 || lane >= MODCHART_MAX_LANES)
		return 0;
	return mod_ang[lane];
}

fixed_t Modchart_GetScale(u8 lane)
{
	if ((mod_pool == NULL && mod_v7_source == NULL) ||
		mod_used == 0 || lane >= MODCHART_MAX_LANES)
		return FIXED_DEC(100,100);
	if (mod_scl[lane] <= 0)
		return FIXED_DEC(100,100);
	return mod_scl[lane];
}

fixed_t Modchart_GetScaleX(u8 lane)
{
	// MCH5: non-uniform X scale, falls back to uniform scale in legacy mode
	if ((mod_pool == NULL && mod_v7_source == NULL) ||
		mod_used == 0 || lane >= MODCHART_MAX_LANES)
		return FIXED_DEC(100,100);
	if (mod_extended)
	{
		if (mod_sclX[lane] <= 0)
			return FIXED_DEC(100,100);
		return mod_sclX[lane];
	}
	if (mod_scl[lane] <= 0)
		return FIXED_DEC(100,100);
	return mod_scl[lane];
}

fixed_t Modchart_GetScaleY(u8 lane)
{
	// MCH5: non-uniform Y scale, falls back to uniform scale in legacy mode
	if ((mod_pool == NULL && mod_v7_source == NULL) ||
		mod_used == 0 || lane >= MODCHART_MAX_LANES)
		return FIXED_DEC(100,100);
	if (mod_extended)
	{
		if (mod_sclY[lane] <= 0)
			return FIXED_DEC(100,100);
		return mod_sclY[lane];
	}
	if (mod_scl[lane] <= 0)
		return FIXED_DEC(100,100);
	return mod_scl[lane];
}

fixed_t Modchart_GetSkewX(u8 lane)
{
	// MCH5: X skew (decidegrees x10)
	if ((mod_pool == NULL && mod_v7_source == NULL) ||
		mod_used == 0 || lane >= MODCHART_MAX_LANES)
		return 0;
	return mod_skewX[lane];
}

fixed_t Modchart_GetSkewY(u8 lane)
{
	// MCH5: Y skew (decidegrees x10)
	if ((mod_pool == NULL && mod_v7_source == NULL) ||
		mod_used == 0 || lane >= MODCHART_MAX_LANES)
		return 0;
	return mod_skewY[lane];
}

u8 Modchart_GetAlpha(u8 lane)
{
	if (!Modchart_IsActive() || lane >= MODCHART_MAX_LANES)
		return 255;
	return mod_alpha[lane];
}

boolean Modchart_GetPerspective(u8 lane)
{
	if (!Modchart_IsActive() || lane >= MODCHART_MAX_LANES)
		return false;
	return (mod_perspective[lane] & 1) != 0;
}

boolean Modchart_GetFade(u8 lane)
{
	if (!Modchart_IsActive() || lane >= MODCHART_MAX_LANES)
		return false;
	return (mod_perspective[lane] & 2) != 0;
}

boolean Modchart_GetHidden(u8 lane)
{
	if (!Modchart_IsActive() || lane >= MODCHART_MAX_LANES)
		return false;
	return (mod_perspective[lane] & 4) != 0;
}

fixed_t Modchart_GetSpeed(u8 side)
{
	if (!Modchart_IsActive() || side > 1)
		return FIXED_UNIT;
	return mod_spd[side];
}

boolean Modchart_HasExtendedFormat(void)
{
	return mod_extended;
}

//Tell the player how many lanes the current song uses (called by stage
//after the chart header is parsed).
void Modchart_SetStageLanes(u16 lanes)
{
	if (lanes == 0 || lanes > MODCHART_MAX_LANES)
		lanes = 8;
	mod_stage_lanes = lanes;
	//Precompute stage->file lane map once. When no modchart is loaded
	//(mod_lanes == 0) the map is identity; otherwise side-relative wrap.
	{
		u16 stage_keys = lanes >> 1;
		u16 file_keys = mod_lanes >> 1;
		u8 i;
		for (i = 0; i < lanes; i++)
		{
			u16 side = (i >= stage_keys) ? 1u : 0u;
			u16 lin = (u16)(i - side * stage_keys);
			mod_lane_map[i] = (file_keys == 0) ? i : (side * file_keys + (lin % file_keys));
		}
	}
	for (u8 i = lanes; i < MODCHART_MAX_LANES; i++)
	{
		mod_x[i] = 0;
		mod_y[i] = 0;
		mod_ang[i] = 0;
		mod_scl[i] = FIXED_DEC(100,100);
		mod_sclX[i] = FIXED_DEC(100,100);
		mod_sclY[i] = FIXED_DEC(100,100);
		mod_skewX[i] = 0;
		mod_skewY[i] = 0;
		mod_alpha[i] = 255;
		mod_perspective[i] = 0;
	}
}
