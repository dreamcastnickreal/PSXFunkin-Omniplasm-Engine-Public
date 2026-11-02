/*
  minf: minimal raw-deflate (RFC1951) decompressor for PSXFunkin.
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.

  Purpose: inflate the MCH4 modchart payload at stage load. The baker
  (tools/funkinmodchartpak) compresses the MCH3 inner payload with raw
  deflate, so a modchart-heavy 20-minute song fits under 100KB with zero
  change to sampling, keyframes, or epsilon.

  Design notes (PSX constraints):
  - Pull API: the MCH3 field parser consumes inflated bytes strictly in
    order, so no intermediate buffer is needed; only the 32KB LZ window
    plus two small Huffman tables are kept. The whole Minf state is
    heap-allocated at load and freed right after the decode.
  - All arithmetic is 32-bit (no 64-bit, no division); window indexing
    uses a bitmask. Runs once per stage load, so a simple bit-by-bit
    canonical Huffman decode is fast enough.
  - Disc data is never trusted: every input read, output byte, match
    distance, and table is bounds-checked. Any overrun or RFC1951
    violation sets bad and the caller rejects the file (an address
    error hard-freezes the PSX, so decode must never run past a buffer).
*/

#ifndef PSXF_GUARD_MINF_H
#define PSXF_GUARD_MINF_H

#include "psx.h"

#define MINF_WINDOW_BITS 15u
#define MINF_WINDOW_SIZE (1u << MINF_WINDOW_BITS) /* 32768 */
#define MINF_WINDOW_MASK (MINF_WINDOW_SIZE - 1u)

/* FNV-1a integrity hash over the inflated bytes (not the deflate input):
   detects disc corruption that still decodes to a well-formed stream, as
   well as any decoder bug, turning wrong-motion playback into a clean
   file rejection. Folding one xor plus one multiply per byte needs no
   tables and no division. */
#define MINF_FNV_OFFSET 2166136261u
#define MINF_FNV_PRIME 16777619u

/* Canonical Huffman code: decoded bit-by-bit (small tables, load-time use).
   Deflate packs Huffman codes starting with the most-significant bit of
   the code (RFC1951 3.2.2), so bits accumulate MSB-first and compare
   directly against the canonical first code of each length. */
typedef struct
{
	u8 lens[288];    /* code length per symbol (0 = unused) */
	u16 syms[288];   /* symbols in canonical order (by length, then symbol) */
	u16 offs[16];    /* first canonical index per bit length */
	u16 counts[16];  /* number of codes per bit length */
	u16 first[16];   /* first canonical code per bit length (MSB-first) */
	u8 maxlen;       /* longest code length (0 = empty code) */
} MinfHuff;

typedef struct
{
	const u8 *in;    /* deflate input cursor */
	u32 in_left;     /* input bytes remaining */
	u32 bitbuf;      /* pending bits, LSB-first */
	u32 bitcnt;      /* number of valid bits in bitbuf (< 24 always) */
	boolean bad;     /* sticky error: overrun or format violation */
	boolean end;     /* final block fully emitted */
	u32 out_left;    /* exact remaining output budget */
	u8 window[MINF_WINDOW_SIZE]; /* LZ history ring */
	u32 wpos;        /* total bytes emitted (distance validation) */
	u32 hash;        /* FNV-1a over all emitted bytes */
	s32 block;       /* -1 = need block header, 0 = stored, 1 = huffman */
	boolean bfinal;  /* current block is the last one */
	u32 stored;      /* remaining bytes in a stored block */
	MinfHuff lit;    /* literal/length code (up to 288 symbols) */
	MinfHuff dst;    /* distance code (up to 32 symbols) */
	u32 match;       /* remaining bytes of the pending match */
	u32 mdist;       /* distance of the pending match */
} Minf;

/* RFC1951 length code 257..285 bases and extra bits. */
static const u16 minf_lenbase[29] = {
	3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
	35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258
};
static const u8 minf_lenextra[29] = {
	0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
	3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0
};

/* RFC1951 distance code 0..29 bases and extra bits. */
static const u16 minf_distbase[30] = {
	1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
	257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145,
	8193, 12289, 16385, 24577
};
static const u8 minf_distextra[30] = {
	0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
	7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13
};

/* RFC1951 code-length code order. */
static const u8 minf_border[19] = {
	16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
};

/* Build canonical decode tables from code lengths. Rejects over-subscribed
   codes; incomplete codes are allowed (unused symbols simply never match). */
static boolean Minf_BuildHuff(MinfHuff *h, const u8 *lens, u32 n)
{
	u32 i, len;
	u32 code;
	u32 off;
	for (len = 0; len < 16; len++)
	{
		h->counts[len] = 0;
		h->offs[len] = 0;
		h->first[len] = 0;
	}
	h->maxlen = 0;
	if (n > 288)
		return false;
	for (i = 0; i < n; i++)
	{
		if (lens[i] >= 16)
			return false;
		h->counts[lens[i]]++;
		if (lens[i] > h->maxlen)
			h->maxlen = lens[i];
	}
	/* Over-subscribed check: walk the implicit tree. */
	{
		u32 left = 1;
		for (len = 1; len < 16; len++)
		{
			left <<= 1;
			if (left < h->counts[len])
				return false;
			left -= h->counts[len];
		}
	}
	/* Canonical first codes, MSB-first (wire order), plus the symbols in
	   canonical order so a decoded offset maps back to a symbol. */
	code = 0;
	off = 0;
	for (len = 1; len < 16; len++)
	{
		h->offs[len] = (u16)off;
		h->first[len] = (u16)code;
		off += h->counts[len];
		code = (code + h->counts[len]) << 1;
	}
	{
		u32 pos[16];
		for (len = 0; len < 16; len++)
			pos[len] = h->offs[len];
		for (i = 0; i < n; i++)
		{
			if (lens[i] != 0)
			{
				if (pos[lens[i]] >= 288)
					return false;
				h->syms[pos[lens[i]]++] = (u16)i;
			}
		}
	}
	return true;
}

static void Minf_Init(Minf *m, const u8 *in, u32 in_len, u32 out_len)
{
	u32 i;
	m->in = in;
	m->in_left = in_len;
	m->bitbuf = 0;
	m->bitcnt = 0;
	m->bad = false;
	m->end = false;
	m->out_left = out_len;
	m->wpos = 0;
	m->hash = MINF_FNV_OFFSET;
	m->block = -1;
	m->bfinal = false;
	m->stored = 0;
	m->match = 0;
	m->mdist = 0;
	for (i = 0; i < MINF_WINDOW_SIZE; i++)
		m->window[i] = 0;
	for (i = 0; i < 288; i++)
	{
		m->lit.lens[i] = 0;
		m->dst.lens[i] = 0;
	}
}

/* Pull up to 16 bits (LSB-first). Never lets bitbuf exceed 23 bits. */
static u32 Minf_Bits(Minf *m, u32 n)
{
	u32 v;
	if (m->bad || n > 16u)
	{
		m->bad = true;
		return 0;
	}
	while (m->bitcnt < n)
	{
		if (m->in_left == 0)
		{
			m->bad = true;
			return 0;
		}
		m->bitbuf |= ((u32)*m->in++) << m->bitcnt;
		m->in_left--;
		m->bitcnt += 8;
	}
	v = m->bitbuf & ((n >= 32u) ? 0xFFFFFFFFu : ((1u << n) - 1u));
	m->bitbuf >>= n;
	m->bitcnt -= n;
	return v;
}

/* Decode one symbol from a Huffman code (wire order is MSB-first). */
static s32 Minf_Symbol(Minf *m, MinfHuff *h)
{
	u32 hold = 0;
	u32 len;
	for (len = 1; len <= (u32)h->maxlen; len++)
	{
		u32 bit = Minf_Bits(m, 1);
		u32 diff;
		if (m->bad)
			return -1;
		hold = (hold << 1) | bit;
		diff = hold - h->first[len];
		if (diff < h->counts[len])
			return (s32)h->syms[h->offs[len] + diff];
	}
	m->bad = true;
	return -1;
}

/* Fixed Huffman block (RFC1951 3.2.6). */
static boolean Minf_Fixed(Minf *m)
{
	u8 lens[288];
	u32 i;
	for (i = 0; i < 288; i++)
		lens[i] = 0;
	for (i = 0; i < 144; i++)
		lens[i] = 8;
	for (i = 144; i < 256; i++)
		lens[i] = 9;
	for (i = 256; i < 280; i++)
		lens[i] = 7;
	for (i = 280; i < 288; i++)
		lens[i] = 8;
	if (!Minf_BuildHuff(&m->lit, lens, 288))
		return false;
	for (i = 0; i < 30; i++)
		lens[i] = 5;
	if (!Minf_BuildHuff(&m->dst, lens, 30))
		return false;
	return true;
}

/* Dynamic Huffman block (RFC1951 3.2.7). */
static boolean Minf_Dynamic(Minf *m)
{
	u8 clens[19];
	u8 lens[288 + 32]; /* nlen (<=288) + ndist (<=32) lengths */
	MinfHuff pre;
	u32 nlen, ndist, ncode, i, have;
	nlen = Minf_Bits(m, 5) + 257u;
	ndist = Minf_Bits(m, 5) + 1u;
	ncode = Minf_Bits(m, 4) + 4u;
	if (m->bad || nlen > 288u || ndist > 32u || ncode > 19u)
	{
		m->bad = true;
		return false;
	}
	for (i = 0; i < 19; i++)
		clens[i] = 0;
	for (i = 0; i < ncode; i++)
		clens[minf_border[i]] = (u8)Minf_Bits(m, 3);
	if (m->bad)
		return false;
	if (!Minf_BuildHuff(&pre, clens, 19))
	{
		m->bad = true;
		return false;
	}
	for (i = 0; i < 288 + 32; i++)
		lens[i] = 0;
	have = 0;
	while (have < nlen + ndist)
	{
		s32 sym = Minf_Symbol(m, &pre);
		u32 rep, k, prev;
		if (m->bad)
			return false;
		if (sym < 16)
		{
			lens[have++] = (u8)sym;
		}
		else if (sym == 16)
		{
			if (have == 0)
			{
				m->bad = true;
				return false;
			}
			rep = Minf_Bits(m, 2) + 3u;
			prev = lens[have - 1];
			if (m->bad || have + rep > nlen + ndist)
			{
				m->bad = true;
				return false;
			}
			for (k = 0; k < rep; k++)
				lens[have++] = (u8)prev;
		}
		else if (sym == 17)
		{
			rep = Minf_Bits(m, 3) + 3u;
			if (m->bad || have + rep > nlen + ndist)
			{
				m->bad = true;
				return false;
			}
			for (k = 0; k < rep; k++)
				lens[have++] = 0;
		}
		else
		{
			rep = Minf_Bits(m, 7) + 11u;
			if (m->bad || have + rep > nlen + ndist)
			{
				m->bad = true;
				return false;
			}
			for (k = 0; k < rep; k++)
				lens[have++] = 0;
		}
	}
	/* A literal/length code without an end-of-block marker is useless. */
	if (lens[256] == 0)
	{
		m->bad = true;
		return false;
	}
	if (!Minf_BuildHuff(&m->lit, lens, nlen))
	{
		m->bad = true;
		return false;
	}
	if (!Minf_BuildHuff(&m->dst, lens + nlen, ndist))
	{
		m->bad = true;
		return false;
	}
	return true;
}

/* Emit one byte into the window ring (output budget already checked). */
static void Minf_Emit(Minf *m, u8 b)
{
	m->window[m->wpos & MINF_WINDOW_MASK] = b;
	m->wpos++;
	m->out_left--;
	m->hash = (m->hash ^ b) * MINF_FNV_PRIME;
}

/* Pull the next inflated byte (0..255), or -1 on error / end of stream.
   The exact output budget is enforced: any data byte past the budget is a
   format violation. After the caller has pulled its byte count, one final
   pull must consume the end-of-block marker so Minf_Done() can verify a
   clean ending (no trailing garbage bytes). */
static int Minf_Get(Minf *m)
{
	for (;;)
	{
		s32 sym;
		u32 len, dsym, dist;
		if (m->bad || m->end)
			return -1;
		/* Finish a pending match first. */
		if (m->match != 0)
		{
			u8 b;
			if (m->out_left == 0)
			{
				m->bad = true;
				return -1;
			}
			if (m->mdist == 0 || m->mdist > MINF_WINDOW_SIZE || m->mdist > m->wpos)
			{
				m->bad = true;
				return -1;
			}
			b = m->window[(m->wpos - m->mdist) & MINF_WINDOW_MASK];
			Minf_Emit(m, b);
			m->match--;
			return (int)b;
		}
		/* Stored block: raw bytes (header already aligned to a byte). */
		if (m->block == 0)
		{
			u8 b;
			if (m->stored == 0)
			{
				m->block = -1;
				continue;
			}
			if (m->out_left == 0 || m->in_left == 0)
			{
				m->bad = true;
				return -1;
			}
			b = *m->in++;
			m->in_left--;
			m->stored--;
			if (m->stored == 0)
			{
				if (m->bfinal)
					m->end = true;
				else
					m->block = -1;
			}
			Minf_Emit(m, b);
			return (int)b;
		}
		/* New block header. */
		if (m->block < 0)
		{
			u32 btype;
			m->bfinal = Minf_Bits(m, 1) != 0;
			btype = Minf_Bits(m, 2);
			if (m->bad)
				return -1;
			if (btype == 0)
			{
				u32 slen, nlen;
				/* Skip to the next byte boundary. */
				if ((m->bitcnt & 7u) != 0)
					Minf_Bits(m, m->bitcnt & 7u);
				m->bitbuf = 0;
				m->bitcnt = 0;
				if (m->bad)
					return -1;
				slen = Minf_Bits(m, 16);
				nlen = Minf_Bits(m, 16);
				if (m->bad || ((slen ^ nlen) & 0xFFFFu) != 0xFFFFu)
				{
					m->bad = true;
					return -1;
				}
				m->stored = slen;
				m->block = 0;
				if (slen == 0)
				{
					if (m->bfinal)
						m->end = true;
					else
						m->block = -1;
				}
				continue;
			}
			if (btype == 1)
			{
				if (!Minf_Fixed(m))
				{
					m->bad = true;
					return -1;
				}
			}
			else if (btype == 2)
			{
				if (!Minf_Dynamic(m))
					return -1;
			}
			else
			{
				m->bad = true;
				return -1;
			}
			m->block = 1;
			continue;
		}
		/* Huffman-coded symbol. */
		sym = Minf_Symbol(m, &m->lit);
		if (m->bad)
			return -1;
		if (sym < 256)
		{
			if (m->out_left == 0)
			{
				m->bad = true;
				return -1;
			}
			Minf_Emit(m, (u8)sym);
			return sym;
		}
		if (sym == 256)
		{
			if (m->bfinal)
				m->end = true;
			else
				m->block = -1;
			continue;
		}
		if (sym > 285)
		{
			m->bad = true;
			return -1;
		}
		len = minf_lenbase[sym - 257] + Minf_Bits(m, minf_lenextra[sym - 257]);
		dsym = (u32)Minf_Symbol(m, &m->dst);
		if (m->bad || dsym > 29u)
		{
			m->bad = true;
			return -1;
		}
		dist = minf_distbase[dsym] + Minf_Bits(m, minf_distextra[dsym]);
		if (m->bad || dist == 0 || dist > MINF_WINDOW_SIZE || dist > m->wpos)
		{
			m->bad = true;
			return -1;
		}
		m->match = len;
		m->mdist = dist;
	}
}

/* True once the final block was consumed, the exact output budget is spent,
   and no input bytes remain (up to 7 padding bits of the last byte are
   already discarded by the bit reader). */
static boolean Minf_Done(Minf *m)
{
	return !m->bad && m->end && m->out_left == 0 && m->in_left == 0;
}

#endif
