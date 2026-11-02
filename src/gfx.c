#include "gfx.h"

#include "main.h"
#include "mem.h"
#include "minf.h"
#include "lz4dec.h"
#include "mutil.h"
#include "font.h"

//Gfx constants - Optimized for memory efficiency
#ifndef GFX_OTLEN_DEFAULT
#define GFX_OTLEN_DEFAULT 6  //Keep enough depth to avoid draw instability/flicker
#endif
#ifndef GFX_PRIBUFF_LEN_DEFAULT
//24KB: modcharts pile up co-visible notes under slow scroll (xmod 0.2-0.3x
//keeps ~3x the notes inside the draw window) plus multi-slice perspective
//sustains. 16KB hard-freezes on those peaks (overflow is an ErrorLock);
//allocation failure here already ErrorLocks cleanly at boot instead.
#define GFX_PRIBUFF_LEN_DEFAULT 16384 //Keep enough primitive space to prevent overflow artifacts
#endif

//Gfx state
DISPENV disp[2];
DRAWENV draw[2];
u8 db;

static u32 *ot[2];        //Ordering tables
static u16 gfx_otlen;
static u8 *pribuff[2];    //Primitive buffers
static u32 gfx_pribuff_len;
static u8 *nextpri;       //Next primitive pointer
static u8 *nextpri_end;   //End of primitive buffer

//Deferred transient-buffer frees. Texture uploads queue LoadImage DMAs;
//freeing the source immediately would force a mid-frame DrawSync GPU drain
//per upload (each drain stalls the CPU for the queued frame — deadly on
//note hits during fill-heavy songs). Buffers queued here are freed after
//the next frame's opening DrawSync instead; GPU FIFO already keeps
//upload-then-draw ordering correct.
#define GFX_DEFERRED_FREE_MAX 16
static IO_Data gfx_deferred[GFX_DEFERRED_FREE_MAX];
static u8 gfx_deferred_count;

static void Gfx_DeferFree(IO_Data p)
{
	if (p == NULL)
		return;
	if (gfx_deferred_count >= GFX_DEFERRED_FREE_MAX)
	{
		//Should never happen (bounded switches per frame); stay correct
		DrawSync(0);
		Mem_Free(p);
		return;
	}
	gfx_deferred[gfx_deferred_count++] = p;
}

static void Gfx_FlushDeferredFrees(void)
{
	u8 i;
	for (i = 0; i < gfx_deferred_count; i++)
		Mem_Free(gfx_deferred[i]);
	gfx_deferred_count = 0;
}

//Small inflate cache: keeps recently-inflated packed TIMs so character
//animation texture switches (which cycle the same frames every few ticks)
//don't pay LZ4 decompress every time. Bounded at 32 entries; evicts oldest
//on miss. Cached buffers are freed by Gfx_FlushInflateCache() (called when
//ARCs are unloaded/swapped) and Gfx_Quit().
#define GFX_INFLATE_CACHE_MAX 32
static IO_Data gfx_inflate_src[GFX_INFLATE_CACHE_MAX];
static u8  *gfx_inflate_buf[GFX_INFLATE_CACHE_MAX];
static u32  gfx_inflate_size[GFX_INFLATE_CACHE_MAX];
static u8   gfx_inflate_count;
static u8   gfx_inflate_lru[GFX_INFLATE_CACHE_MAX]; //eviction order, [0]=oldest

static IO_Data Gfx_InflatePackedTIM(IO_Data data);

static IO_Data Gfx_InflateCached(IO_Data data)
{
	u8 i;
	//Linear search: cache is tiny, linear is faster than hashing overhead.
	for (i = 0; i < gfx_inflate_count; i++)
	{
		if (gfx_inflate_src[i] == data)
		{
			//Move to end (most recently used)
			IO_Data s = gfx_inflate_src[i];
			u8  *b = gfx_inflate_buf[i];
			u32 sz = gfx_inflate_size[i];
			for (; i < gfx_inflate_count - 1; i++)
			{
				gfx_inflate_src[i] = gfx_inflate_src[i + 1];
				gfx_inflate_buf[i] = gfx_inflate_buf[i + 1];
				gfx_inflate_size[i] = gfx_inflate_size[i + 1];
				gfx_inflate_lru[i] = gfx_inflate_lru[i + 1];
			}
			gfx_inflate_src[gfx_inflate_count - 1] = s;
			gfx_inflate_buf[gfx_inflate_count - 1] = b;
			gfx_inflate_size[gfx_inflate_count - 1] = sz;
			gfx_inflate_lru[gfx_inflate_count - 1] = gfx_inflate_count - 1;
			return (IO_Data)b;
		}
	}
	//Miss: inflate and cache
	{
		IO_Data inflated = Gfx_InflatePackedTIM(data);
		if (inflated == NULL)
			return NULL; //ErrorLock already engaged
		if (gfx_inflate_count >= GFX_INFLATE_CACHE_MAX)
		{
			//Evict oldest (index 0)
			Mem_Free(gfx_inflate_buf[0]);
			for (i = 0; i < gfx_inflate_count - 1; i++)
			{
				gfx_inflate_src[i] = gfx_inflate_src[i + 1];
				gfx_inflate_buf[i] = gfx_inflate_buf[i + 1];
				gfx_inflate_size[i] = gfx_inflate_size[i + 1];
				gfx_inflate_lru[i] = gfx_inflate_lru[i + 1];
			}
			gfx_inflate_count--;
		}
		gfx_inflate_src[gfx_inflate_count] = data;
		gfx_inflate_buf[gfx_inflate_count] = (u8*)inflated;
		gfx_inflate_size[gfx_inflate_count] = 0; //size tracked by caller if needed
		gfx_inflate_lru[gfx_inflate_count] = gfx_inflate_count;
		gfx_inflate_count++;
		return inflated;
	}
}

void Gfx_FlushInflateCache(void)
{
	u8 i;
	for (i = 0; i < gfx_inflate_count; i++)
		Mem_Free(gfx_inflate_buf[i]);
	gfx_inflate_count = 0;
}

//Per-frame perf counters removed — no streaming cache anymore. TIM inflates
//are transient (LZ4 on demand) and freed via Gfx_DeferFree after the frame
//sync in Gfx_Flip.

u32 Gfx_PrimBytesUsed(void)
{
	return (u32)(nextpri - pribuff[db]);
}

#define GFX_TINT_SKIP_MAX 32
#define GFX_TINT_ONLY_MAX 64
#define GFX_COLOR_REPLACE_MAX 64

typedef struct
{
	u16 src;
	u16 dst;
} Gfx_ColorReplace;

static u8 gfx_tint_r = 0x80;
static u8 gfx_tint_g = 0x80;
static u8 gfx_tint_b = 0x80;
static u16 gfx_tint_skip[GFX_TINT_SKIP_MAX];
static u8 gfx_tint_skip_count = 0;
static u16 gfx_tint_only[GFX_TINT_ONLY_MAX];
static u8 gfx_tint_only_count = 0;
static Gfx_ColorReplace gfx_color_replace[GFX_COLOR_REPLACE_MAX];
static u8 gfx_color_replace_count = 0;

extern int DecDCTinSync(int mode);
extern int DecDCToutSync(int mode);

static void Gfx_FreeBuffers(void)
{
	if (ot[0] != NULL)
		Mem_Free(ot[0]);
	if (ot[1] != NULL)
		Mem_Free(ot[1]);
	if (pribuff[0] != NULL)
		Mem_Free(pribuff[0]);
	if (pribuff[1] != NULL)
		Mem_Free(pribuff[1]);

	ot[0] = ot[1] = NULL;
	pribuff[0] = pribuff[1] = NULL;
	nextpri = nextpri_end = NULL;
}

static void Gfx_AllocBuffers(u16 otlen, u32 pribuff_len)
{
	gfx_otlen = otlen;
	gfx_pribuff_len = pribuff_len;

	ot[0] = Mem_Alloc(sizeof(**ot) * gfx_otlen);
	ot[1] = Mem_Alloc(sizeof(**ot) * gfx_otlen);
	pribuff[0] = Mem_Alloc(gfx_pribuff_len);
	pribuff[1] = Mem_Alloc(gfx_pribuff_len);

	if (ot[0] == NULL || ot[1] == NULL || pribuff[0] == NULL || pribuff[1] == NULL)
	{
		Gfx_FreeBuffers();
		sprintf(error_msg, "[Gfx_AllocBuffers] out of memory");
		ErrorLock();
	}
}

static void *Gfx_AllocPrim(size_t size)
{
	void *prim;

	if (nextpri == NULL || nextpri + size > nextpri_end)
	{
		sprintf(error_msg, "[Gfx_AllocPrim] primitive buffer overflow");
		ErrorLock();
	}

	prim = nextpri;
	nextpri += size;
	return prim;
}

static u16 Gfx_RGBToPSXColor(u8 r, u8 g, u8 b)
{
	return (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10);
}

static boolean Gfx_ColorTintSkipped(u16 colour)
{
	u16 rgb = colour & 0x7FFF;

	for (u8 i = 0; i < gfx_tint_skip_count; i++)
	{
		if (rgb == gfx_tint_skip[i])
			return true;
	}

	return false;
}

static boolean Gfx_ColorTintTargeted(u16 colour)
{
	u16 rgb = colour & 0x7FFF;

	if (gfx_tint_only_count == 0)
		return true;

	for (u8 i = 0; i < gfx_tint_only_count; i++)
	{
		if (rgb == gfx_tint_only[i])
			return true;
	}

	return false;
}

static boolean Gfx_ReplacePSXColor(u16 colour, u16 *replace)
{
	u16 rgb = colour & 0x7FFF;
	u16 stp = colour & 0x8000;

	for (u8 i = 0; i < gfx_color_replace_count; i++)
	{
		if (rgb == gfx_color_replace[i].src)
		{
			*replace = stp | gfx_color_replace[i].dst;
			return true;
		}
	}

	return false;
}

static u16 Gfx_TintPSXColor(u16 colour)
{
	u16 stp = colour & 0x8000;
	u16 r;
	u16 g;
	u16 b;
	u16 replace;

	if (Gfx_ReplacePSXColor(colour, &replace))
		return replace;

	if (Gfx_ColorTintSkipped(colour))
		return colour;
	if (!Gfx_ColorTintTargeted(colour))
		return colour;

	r = colour & 0x1F;
	g = (colour >> 5) & 0x1F;
	b = (colour >> 10) & 0x1F;

	r = (r * gfx_tint_r) >> 7;
	g = (g * gfx_tint_g) >> 7;
	b = (b * gfx_tint_b) >> 7;

	if (r > 0x1F)
		r = 0x1F;
	if (g > 0x1F)
		g = 0x1F;
	if (b > 0x1F)
		b = 0x1F;

	return stp | r | (g << 5) | (b << 10);
}

static void Gfx_TintImage16(const RECT *rect, u16 *data)
{
	u32 count = (u32)rect->w * (u32)rect->h;

	while (count-- > 0)
	{
		*data = Gfx_TintPSXColor(*data);
		data++;
	}
}

static boolean Gfx_TintActive(void)
{
	return gfx_tint_r != 0x80 || gfx_tint_g != 0x80 || gfx_tint_b != 0x80 || gfx_color_replace_count != 0;
}

static void Gfx_LoadImageTinted16(const RECT *rect, const u32 *src)
{
	RECT load_rect = *rect;
	u32 words = ((u32)rect->w * (u32)rect->h + 1) >> 1;
	u32 *copy = Mem_Alloc(words * sizeof(u32));

	if (copy == NULL)
	{
		sprintf(error_msg, "[Gfx_LoadImageTinted16] out of memory");
		ErrorLock();
	}

	for (u32 i = 0; i < words; i++)
		copy[i] = src[i];

	Gfx_TintImage16(rect, (u16*)copy);
	LoadImage(&load_rect, copy);
	Mem_Free(copy);
}

void Gfx_SetTint(u8 r, u8 g, u8 b)
{
	gfx_tint_r = r;
	gfx_tint_g = g;
	gfx_tint_b = b;
}

void Gfx_ClearTint(void)
{
	Gfx_SetTint(0x80, 0x80, 0x80);
}

void Gfx_ClearTintSkipColors(void)
{
	gfx_tint_skip_count = 0;
}

void Gfx_AddTintSkipColor(u8 r, u8 g, u8 b)
{
	if (gfx_tint_skip_count >= GFX_TINT_SKIP_MAX)
		return;

	gfx_tint_skip[gfx_tint_skip_count++] = Gfx_RGBToPSXColor(r, g, b);
}

void Gfx_ClearTintOnlyColors(void)
{
	gfx_tint_only_count = 0;
}

void Gfx_AddTintOnlyColor(u8 r, u8 g, u8 b)
{
	if (gfx_tint_only_count >= GFX_TINT_ONLY_MAX)
		return;

	gfx_tint_only[gfx_tint_only_count++] = Gfx_RGBToPSXColor(r, g, b);
}

void Gfx_ClearColorReplaces(void)
{
	gfx_color_replace_count = 0;
}

void Gfx_AddColorReplace(u8 src_r, u8 src_g, u8 src_b, u8 dst_r, u8 dst_g, u8 dst_b)
{
	if (gfx_color_replace_count >= GFX_COLOR_REPLACE_MAX)
		return;

	gfx_color_replace[gfx_color_replace_count].src = Gfx_RGBToPSXColor(src_r, src_g, src_b);
	gfx_color_replace[gfx_color_replace_count].dst = Gfx_RGBToPSXColor(dst_r, dst_g, dst_b);
	gfx_color_replace_count++;
}

static boolean Gfx_ClipTexRect(RECT *src, RECT *dst)
{
	s32 sx = src->x;
	s32 sy = src->y;
	s32 sw = src->w;
	s32 sh = src->h;
	s32 dx = dst->x;
	s32 dy = dst->y;
	s32 dw = dst->w;
	s32 dh = dst->h;
	s32 clip;
	s32 tex_clip;

	if (dw == 0 || dh == 0 || sw == 0 || sh == 0)
		return false;

	if (dw < 0 || dh < 0)
		return true;

	if (dx >= SCREEN_WIDTH || dy >= SCREEN_HEIGHT || dx + dw <= 0 || dy + dh <= 0)
		return false;

	if (dx < 0)
	{
		clip = -dx;
		tex_clip = (clip * sw) / dw;
		sx += tex_clip;
		sw -= tex_clip;
		dw -= clip;
		dx = 0;
	}
	if (dy < 0)
	{
		clip = -dy;
		tex_clip = (clip * sh) / dh;
		sy += tex_clip;
		sh -= tex_clip;
		dh -= clip;
		dy = 0;
	}
	if (dx + dw > SCREEN_WIDTH)
	{
		clip = (dx + dw) - SCREEN_WIDTH;
		tex_clip = (clip * sw) / dw;
		sw -= tex_clip;
		dw -= clip;
	}
	if (dy + dh > SCREEN_HEIGHT)
	{
		clip = (dy + dh) - SCREEN_HEIGHT;
		tex_clip = (clip * sh) / dh;
		sh -= tex_clip;
		dh -= clip;
	}

	if (dw <= 0 || dh <= 0 || sw <= 0 || sh <= 0)
		return false;

	src->x = sx;
	src->y = sy;
	src->w = sw;
	src->h = sh;
	dst->x = dx;
	dst->y = dy;
	dst->w = dw;
	dst->h = dh;
	return true;
}

//Gfx functions
void Gfx_Init(void)
{
	Gfx_AllocBuffers(GFX_OTLEN_DEFAULT, GFX_PRIBUFF_LEN_DEFAULT);

	//Reset GPU
	ResetGraph(0);
	
	//Initialize display environment
	SetDefDispEnv(&disp[0], 0, 0, 320, 240);
	SetDefDispEnv(&disp[1], 0, 240, 320, 240);
	//Initialize draw environment
	SetDefDrawEnv(&draw[0], 0, 240, 320, 240);
	SetDefDrawEnv(&draw[1], 0, 0, 320, 240);
	
	//Set video mode depending on BIOS region
	switch(*(char*)0xbfc7ff52)
	{
		case 'E':
			SetVideoMode(MODE_PAL);
#ifdef USE_LIBSND
			SsSetTickMode(SS_TICK50);
#endif
			disp[0].screen.y = disp[1].screen.y = 24;
			break;
		default:
			SetVideoMode(MODE_NTSC);
#ifdef USE_LIBSND
			SsSetTickMode(SS_TICK60);
#endif
			break;
	}
	
	//Set draw background
	draw[0].isbg = draw[1].isbg = 1;
	setRGB0(&draw[0], 0, 0, 0);
	setRGB0(&draw[1], 0, 0, 0);

	Gfx_ClearTint();
	Gfx_ClearTintSkipColors();
	Gfx_ClearTintOnlyColors();
	Gfx_ClearColorReplaces();
	Gfx_AddTintSkipColor(0x00, 0x00, 0x00);
	Gfx_AddTintSkipColor(0xFF, 0xFF, 0xFF);
	Gfx_AddTintSkipColor(0xC0, 0xCA, 0xCC);

	Gfx_VramReset();
	FontData_Load(&fonts.font_cdr, Font_CDR, NULL);
	
	//Initialize drawing state
	nextpri = pribuff[0];
	nextpri_end = pribuff[0] + gfx_pribuff_len;
	db = 0;
	ClearOTagR(ot[0], gfx_otlen);
	ClearOTagR(ot[1], gfx_otlen);
	Gfx_Flip();
	Gfx_Flip();
}

void Gfx_Quit(void)
{
	Gfx_FlushInflateCache();
	Gfx_FlushDeferredFrees();
	Gfx_FreeBuffers();
}

void Gfx_Flip(void)
{
	//Sync
	DrawSync(0);
	//Prior frames' GPU work is done: release deferred upload buffers
	Gfx_FlushDeferredFrees();
	//Non-blocking VSync(0): frame pacing left to host/emulator, gameplay
	//optimized below to fit within one VBlank window at 60Hz NTSC.
	VSync(0);

	//Apply environments
	PutDispEnv(&disp[db]);
	PutDrawEnv(&draw[db]);

	//Enable display
	SetDispMask(1);

	//Draw screen
	DrawOTag(ot[db] + gfx_otlen - 1);

	//Flip buffers
	db ^= 1;
	nextpri = pribuff[db];
	nextpri_end = pribuff[db] + gfx_pribuff_len;
	ClearOTagR(ot[db], gfx_otlen);
}

void Gfx_FlipWithoutOT(void)
{
	DrawOTag(ot[db] + gfx_otlen - 1);
  db ^= 1;

  nextpri = pribuff[db];
	nextpri_end = pribuff[db] + gfx_pribuff_len;
	ClearOTagR(ot[db], gfx_otlen);

  PutDrawEnv(&draw[db]);
  PutDispEnv(&disp[db]);
  //Enable display
	SetDispMask(1);
}

RECT* Gfx_GetDrawClip(void)
{
	return &draw[db].clip;
}

void Gfx_SetClear(u8 r, u8 g, u8 b)
{
	setRGB0(&draw[0], r, g, b);
	setRGB0(&draw[1], r, g, b);
}

void Gfx_EnableClear(void)
{
	draw[0].isbg = draw[1].isbg = 1;
}

void Gfx_DisableClear(void)
{
	draw[0].isbg = draw[1].isbg = 0;
}

//VRAM occupancy tracker for automatic atlas placement
//One bit per 16x16 cell (x in halfwords, y in lines): 64x32 cells, 256 bytes
#define GFX_VRAM_CELLS_X 64
#define GFX_VRAM_CELLS_Y 32
#define GFX_VRAM_CELL_SHIFT 4
static u8 gfx_vram_occ[(GFX_VRAM_CELLS_X * GFX_VRAM_CELLS_Y + 7) >> 3];

void Gfx_VramReset(void)
{
	u16 i;
	for (i = 0; i < (u16)sizeof(gfx_vram_occ); i++)
		gfx_vram_occ[i] = 0;
	//Reserve both framebuffers (draw/display at (0,0) and (0,240))
	Gfx_VramMark(0, 0, 320, 240);
	Gfx_VramMark(0, 240, 320, 240);
}

void Gfx_VramMark(s16 x, s16 y, s16 w, s16 h)
{
	s16 ex, ey;
	s16 cx, cy;
	u16 bit;

	//Clip to VRAM
	if (x < 0)
	{
		w += x;
		x = 0;
	}
	if (y < 0)
	{
		h += y;
		y = 0;
	}
	if (w <= 0 || h <= 0)
		return;
	ex = x + w;
	ey = y + h;
	if (ex > 1024)
		ex = 1024;
	if (ey > 512)
		ey = 512;

	for (cy = y >> GFX_VRAM_CELL_SHIFT; cy <= ((ey - 1) >> GFX_VRAM_CELL_SHIFT); cy++)
	{
		for (cx = x >> GFX_VRAM_CELL_SHIFT; cx <= ((ex - 1) >> GFX_VRAM_CELL_SHIFT); cx++)
		{
			bit = (u16)((u16)cy * GFX_VRAM_CELLS_X + (u16)cx);
			gfx_vram_occ[bit >> 3] |= (u8)(1 << (bit & 7));
		}
	}
}

static boolean Gfx_IsZim4(IO_Data data);
static boolean Gfx_IsZim5(IO_Data data);
static boolean Gfx_IsPackedTIM(IO_Data data);

void Gfx_VramMarkTim(IO_Data data)
{
	TIM_IMAGE tparam;
	IO_Data inflated = NULL;
	IO_Data upload = data;

	if (data == NULL)
		return;
	//Compressed TIMs stay compressed in RAM: inflate transiently just to
	//learn the VRAM rect, then free. Keeps ARC residency small.
	if (Gfx_IsPackedTIM(data))
	{
		inflated = Gfx_InflatePackedTIM(data);
		if (inflated == NULL)
			return; //ErrorLock already engaged
		upload = inflated;
	}
	else if (upload[0] != 0x10)
	{
		//Only parse real TIMs (ARC files may hold other data)
		return;
	}
	OpenTIM(upload);
	ReadTIM(&tparam);
	Gfx_VramMark(tparam.prect->x, tparam.prect->y, tparam.prect->w, tparam.prect->h);
	if (tparam.mode & 0x8)
		Gfx_VramMark(tparam.crect->x, tparam.crect->y, tparam.crect->w, tparam.crect->h);
	if (inflated != NULL)
		Mem_Free(inflated);
}

//Release an exact reservation previously made with Gfx_VramMark (e.g. an
//atlas block no other rect overlaps). Never unmark foreign rects with this.
void Gfx_VramUnmark(s16 x, s16 y, s16 w, s16 h)
{
	s16 ex, ey;
	s16 cx, cy;
	u16 bit;

	//Clip to VRAM (mirror of Gfx_VramMark)
	if (x < 0)
	{
		w += x;
		x = 0;
	}
	if (y < 0)
	{
		h += y;
		y = 0;
	}
	if (w <= 0 || h <= 0)
		return;
	ex = x + w;
	ey = y + h;
	if (ex > 1024)
		ex = 1024;
	if (ey > 512)
		ey = 512;

	for (cy = y >> GFX_VRAM_CELL_SHIFT; cy <= ((ey - 1) >> GFX_VRAM_CELL_SHIFT); cy++)
	{
		for (cx = x >> GFX_VRAM_CELL_SHIFT; cx <= ((ex - 1) >> GFX_VRAM_CELL_SHIFT); cx++)
		{
			bit = (u16)((u16)cy * GFX_VRAM_CELLS_X + (u16)cx);
			gfx_vram_occ[bit >> 3] &= (u8)~(1 << (bit & 7));
		}
	}
}

boolean Gfx_VramFindFree(u16 w, u16 h, s16 *out_x, s16 *out_y)
{
	s16 x, y, ex, ey;
	s16 cx, cy;
	u16 bit;
	boolean free;

	if (w == 0 || h == 0 || w > 1024 || h > 512 || out_x == NULL || out_y == NULL)
		return false;

	//Scan bottom-right first (framebuffers sit bottom-left)
	for (y = (s16)(512 - h) & ~((s16)((1 << GFX_VRAM_CELL_SHIFT) - 1)); y >= 0; y -= (1 << GFX_VRAM_CELL_SHIFT))
	{
		//A sampled rect may not cross a 256x256 texture-page boundary
		if (((y & 255) + (s16)h) > 256)
			continue;
		for (x = (s16)(1024 - w) & ~((s16)((1 << GFX_VRAM_CELL_SHIFT) - 1)); x >= 0; x -= (1 << GFX_VRAM_CELL_SHIFT))
		{
			if (w >= 64 ? ((x & 63) != 0) : (((x & 63) + (s16)w) > 64))
				continue;
			ex = x + (s16)w;
			ey = y + (s16)h;
			free = true;
			for (cy = y >> GFX_VRAM_CELL_SHIFT; cy <= ((ey - 1) >> GFX_VRAM_CELL_SHIFT); cy++)
			{
				for (cx = x >> GFX_VRAM_CELL_SHIFT; cx <= ((ex - 1) >> GFX_VRAM_CELL_SHIFT); cx++)
				{
					bit = (u16)((u16)cy * GFX_VRAM_CELLS_X + (u16)cx);
					if (gfx_vram_occ[bit >> 3] & (1 << (bit & 7)))
					{
						free = false;
						break;
					}
				}
				if (!free)
					break;
			}
			if (free)
			{
				*out_x = x;
				*out_y = y;
				return true;
			}
		}
	}
	return false;
}

//Compressed TIM support: packed blobs stay compressed in RAM (inside ARCs
//or as standalone files) and inflate on demand straight before the VRAM
//upload. ZIM5 (LZ4) is the current format: byte-oriented decode runs ~10x
//faster than deflate on the R3000 so texture switches never stall the
//animation clock; legacy ZIM4 (deflate) still decodes for older assets.
//Packed TIMs inflate transiently via LZ4 on every texture switch — no
//streaming cache between frames.
#define GFX_ZIM4_MAGIC 0x344D495Au /* 'ZIM4' (deflate, legacy) */
#define GFX_ZIM5_MAGIC 0x354D495Au /* 'ZIM5' (LZ4) */

static u32 Gfx_ReadLE32(const u8 *p)
{
	return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}

static u32 Gfx_Crc32(const u8 *data, u32 len)
{
	//Table-driven CRC-32 (poly 0xEDB88320): ~8x faster than the bit loop,
	//which matters because every texture inflate is CRC-checked on the
	//note-hit path. Table built once on first use (1KB BSS).
	static u32 tab[256];
	static boolean tab_init = false;
	u32 crc = 0xFFFFFFFFu;
	u32 i;
	if (!tab_init)
	{
		u32 v, b;
		for (v = 0; v < 256; v++)
		{
			u32 c = v;
			for (b = 0; b < 8; b++)
				c = (c >> 1) ^ (0xEDB88320u & (u32)-(s32)(c & 1));
			tab[v] = c;
		}
		tab_init = true;
	}
	for (i = 0; i < len; i++)
		crc = tab[(crc ^ data[i]) & 0xFFu] ^ (crc >> 8);
	return crc ^ 0xFFFFFFFFu;
}

static boolean Gfx_IsZim4(IO_Data data)
{
	if (data == NULL)
		return false;
	return Gfx_ReadLE32((const u8*)data) == GFX_ZIM4_MAGIC;
}

static boolean Gfx_IsZim5(IO_Data data)
{
	if (data == NULL)
		return false;
	return Gfx_ReadLE32((const u8*)data) == GFX_ZIM5_MAGIC;
}

static boolean Gfx_IsPackedTIM(IO_Data data)
{
	return Gfx_IsZim4(data) || Gfx_IsZim5(data);
}

/* Shared header sanity check for both codecs: known magic and non-empty
 * sizes only. No upper limit on the inflated size; oversized or corrupt
 * claims fail at allocation or CRC time. */
static boolean Gfx_CheckPackedHeader(u32 magic, u32 out_size, u32 comp_size)
{
	if (magic != GFX_ZIM4_MAGIC && magic != GFX_ZIM5_MAGIC)
		return false;
	if (out_size == 0 || comp_size == 0)
		return false;
	return true;
}

//Inflate a packed payload into out[0..out_size). Halts via ErrorLock on
//corruption or OOM; returns normally otherwise. ZIM4 decodes through Minf,
//ZIM5 through the byte-oriented LZ4 decoder (no tables, no window alloc).
static void Gfx_InflatePackedPayload(u32 magic, const u8 *comp, u32 comp_size, u8 *out, u32 out_size, u32 crc)
{
	if (magic == GFX_ZIM5_MAGIC)
	{
		if (LZ4Dec_Decode(comp, comp_size, out, out_size) != (int)out_size || Gfx_Crc32(out, out_size) != crc)
			goto corrupt;
		return;
	}
	{
		Minf *inf;
		u32 i;
		inf = Mem_Alloc(sizeof(Minf));
		if (inf == NULL)
			goto corrupt;
		Minf_Init(inf, comp, comp_size, out_size);
		for (i = 0; i < out_size; i++)
		{
			int b = Minf_Get(inf);
			if (b < 0) { Mem_Free(inf); goto corrupt; }
			out[i] = (u8)b;
		}
		if (Minf_Get(inf) >= 0 || !Minf_Done(inf) || Gfx_Crc32(out, out_size) != crc)
		{
			Mem_Free(inf); goto corrupt;
		}
		Mem_Free(inf);
		return;
	}

corrupt:
	sprintf(error_msg, "[Gfx] corrupt compressed TIM");
	ErrorLock();
}

//Inflate a packed blob into a transient buffer owned by the caller.
//Caller frees with Mem_Free.
static IO_Data Gfx_InflatePackedTIM(IO_Data data)
{
	const u8 *src = (const u8*)data;
	u32 magic, out_size, comp_size, crc;
	u8 *out;
	magic = Gfx_ReadLE32(src);
	out_size = Gfx_ReadLE32(src + 4);
	comp_size = Gfx_ReadLE32(src + 8);
	crc = Gfx_ReadLE32(src + 12);
	if (!Gfx_CheckPackedHeader(magic, out_size, comp_size))
	{
		sprintf(error_msg, "[Gfx] corrupt compressed TIM");
		ErrorLock();
		return NULL;
	}
	out = Mem_Alloc(out_size);
	if (out == NULL)
	{
		sprintf(error_msg, "[Gfx] corrupt compressed TIM");
		ErrorLock();
		return NULL;
	}
	Gfx_InflatePackedPayload(magic, src + 16, comp_size, out, out_size, crc);
	return (IO_Data)out;
}




void Gfx_LoadTex(Gfx_Tex *tex, IO_Data data, Gfx_LoadTex_Flag flag)
{
	//Catch NULL data
	if (data == NULL)
	{
		sprintf(error_msg, "[Gfx_LoadTex] data is NULL");
		ErrorLock();
	}

	//Packed TIMs inflate via LZ4; hits in the small inflate cache skip
	//decompress entirely on repeated animation texture switches.
	IO_Data inflated = NULL;
	IO_Data upload = data;
	if (Gfx_IsPackedTIM(data))
	{
		if (flag & GFX_LOADTEX_FREE)
		{
			//Load-time one-shot: inflate directly, don't pollute cache.
			inflated = Gfx_InflatePackedTIM(data);
			if (inflated == NULL)
				return; //ErrorLock already engaged
			upload = inflated;
		}
		else
		{
			//Gameplay texture switch: cache by source pointer so cycling
			//animation frames don't re-inflate every tick.
			inflated = Gfx_InflateCached(data);
			if (inflated == NULL)
				return; //ErrorLock already engaged
			upload = inflated;
		}
	}
	
	//Read TIM information
	TIM_IMAGE tparam;
	OpenTIM(upload);
	ReadTIM(&tparam);
	
	if (tex != NULL)
	{
		tex->tim_mode = tparam.mode;
		tex->pxshift = (2 - (tparam.mode & 0x3));
	}
	
	//Upload pixel data to framebuffer
	if (!(flag & GFX_LOADTEX_NOTEX))
	{
		if (tex != NULL)
		{
			tex->tim_prect = *tparam.prect;
			tex->tpage = getTPage(tparam.mode, 0, tparam.prect->x, tparam.prect->y);
		}
		if (Gfx_TintActive() && ((tparam.mode & 0x3) == 2))
			Gfx_LoadImageTinted16(tparam.prect, (u32*)tparam.paddr);
		else
			LoadImage(tparam.prect, (u32*)tparam.paddr);
		Gfx_VramMark(tparam.prect->x, tparam.prect->y, tparam.prect->w, tparam.prect->h);
	}
	
	//Upload CLUT to framebuffer if present
	if ((tparam.mode & 0x8) && !(flag & GFX_LOADTEX_NOCLUT))
	{
		if (tex != NULL)
		{
			tex->tim_crect = *tparam.crect;
			tex->clut = getClut(tparam.crect->x, tparam.crect->y);
		}
		if (Gfx_TintActive())
			Gfx_LoadImageTinted16(tparam.crect, (u32*)tparam.caddr);
		else
			LoadImage(tparam.crect, (u32*)tparam.caddr);
		Gfx_VramMark(tparam.crect->x, tparam.crect->y, tparam.crect->w, tparam.crect->h);
	}
	
	//Free data: cache-owned buffers stay in the inflate cache; only
	//directly-inflated (GFX_LOADTEX_FREE) buffers are deferred-freed.
	if (flag & GFX_LOADTEX_FREE)
		Gfx_DeferFree(inflated);
	if (flag & GFX_LOADTEX_FREE)
		Mem_Free(data);
}

void Gfx_LoadTexCustomClut(Gfx_Tex *tex, IO_Data data, Gfx_LoadTex_Flag flag, s16 clut_x, s16 clut_y)
{
	if (data == NULL)
	{
		sprintf(error_msg, "[Gfx_LoadTexCustomClut] data is NULL");
		ErrorLock();
	}

	IO_Data inflated = NULL;
	IO_Data upload = data;
	if (Gfx_IsPackedTIM(data))
	{
		if (flag & GFX_LOADTEX_FREE)
		{
			inflated = Gfx_InflatePackedTIM(data);
			if (inflated == NULL)
				return;
			upload = inflated;
		}
		else
		{
			inflated = Gfx_InflateCached(data);
			if (inflated == NULL)
				return;
			upload = inflated;
		}
	}

	TIM_IMAGE tparam;
	OpenTIM(upload);
	ReadTIM(&tparam);

	if (tex != NULL)
	{
		tex->tim_mode = tparam.mode;
		tex->pxshift = (2 - (tparam.mode & 0x3));
	}

	if (!(flag & GFX_LOADTEX_NOTEX))
	{
		if (tex != NULL)
		{
			tex->tim_prect = *tparam.prect;
			tex->tpage = getTPage(tparam.mode, 0, tparam.prect->x, tparam.prect->y);
		}
		if (Gfx_TintActive() && ((tparam.mode & 0x3) == 2))
			Gfx_LoadImageTinted16(tparam.prect, (u32*)tparam.paddr);
		else
			LoadImage(tparam.prect, (u32*)tparam.paddr);
		Gfx_VramMark(tparam.prect->x, tparam.prect->y, tparam.prect->w, tparam.prect->h);
	}

	if ((tparam.mode & 0x8) && !(flag & GFX_LOADTEX_NOCLUT))
	{
		RECT crect = *tparam.crect;
		crect.x = clut_x;
		crect.y = clut_y;

		if (tex != NULL)
		{
			tex->tim_crect = crect;
			tex->clut = getClut(crect.x, crect.y);
		}
		if (Gfx_TintActive())
			Gfx_LoadImageTinted16(&crect, (u32*)tparam.caddr);
		else
			LoadImage(&crect, (u32*)tparam.caddr);
		Gfx_VramMark(crect.x, crect.y, crect.w, crect.h);
	}

	if (flag & GFX_LOADTEX_FREE)
		Gfx_DeferFree(inflated);
	if (flag & GFX_LOADTEX_FREE)
		Mem_Free(data);
}

boolean Gfx_CopyTexRegion(Gfx_Tex *dst, const Gfx_Tex *src, const RECT *region,
	s16 vram_x, s16 vram_y, s16 clut_x, s16 clut_y)
{
	RECT copy;
	RECT clut_copy;
	s16 pixels_per_word;

	if (dst == NULL || src == NULL || region == NULL || region->w <= 0 || region->h <= 0)
		return false;

	pixels_per_word = 1 << src->pxshift;
	copy.x = src->tim_prect.x + (region->x >> src->pxshift);
	copy.y = src->tim_prect.y + region->y;
	copy.w = ((region->x & (pixels_per_word - 1)) + region->w +
	          pixels_per_word - 1) >> src->pxshift;
	copy.h = region->h;

	if (vram_x < 0 || vram_y < 0 || vram_x + copy.w > 1024 || vram_y + copy.h > 512)
		return false;
	/* A sampled frame may not cross a 256x256 texture-page boundary. */
	if ((vram_x & 0x3F) + copy.w > 64 || (vram_y & 0xFF) + copy.h > 256)
		return false;
	if ((src->tim_mode & 0x3) != 0 || !(src->tim_mode & 0x8) ||
	    clut_x < 0 || clut_y < 0 || clut_x + 16 > 1024 || clut_y >= 512)
		return false;

	MoveImage(&copy, vram_x, vram_y);
	clut_copy = src->tim_crect;
	clut_copy.w = 16;
	clut_copy.h = 1;
	MoveImage(&clut_copy, clut_x, clut_y);
	//DrawSync(0) removed: Gfx_Flip already syncs at frame end, and ghost/trail
	//copies made during Stage_Tick are drawn next frame (after that sync).
	//Removing the per-copy stall keeps the CPU pipeline full during
	//note-heavy gameplay with ghosts/trails enabled.

	*dst = *src;
	dst->tim_prect.x = vram_x;
	dst->tim_prect.y = vram_y;
	dst->tim_prect.w = copy.w;
	dst->tim_prect.h = copy.h;
	dst->tpage = getTPage(src->tim_mode, 0, vram_x, vram_y);
	dst->tim_crect.x = clut_x;
	dst->tim_crect.y = clut_y;
	dst->tim_crect.w = 16;
	dst->tim_crect.h = 1;
	dst->clut = getClut(clut_x, clut_y);
	return true;
}

void Gfx_DrawRect(const RECT *rect, u8 r, u8 g, u8 b)
{
	//Add quad
	POLY_F4 *quad = Gfx_AllocPrim(sizeof(POLY_F4));
	setPolyF4(quad);
	setXYWH(quad, rect->x, rect->y, rect->w, rect->h);
	setRGB0(quad, r, g, b);
	
	addPrim(ot[db], quad);
}

void Gfx_BlendRect(const RECT *rect, u8 r, u8 g, u8 b, u8 mode)
{
	//Add quad
	POLY_F4 *quad = Gfx_AllocPrim(sizeof(POLY_F4));
	setPolyF4(quad);
	setXYWH(quad, rect->x, rect->y, rect->w, rect->h);
	setRGB0(quad, r, g, b);
	setSemiTrans(quad, 1);
	
	addPrim(ot[db], quad);
	
	//Add tpage change (this controls transparency mode)
	DR_TPAGE *tpage = Gfx_AllocPrim(sizeof(DR_TPAGE));
	setDrawTPage(tpage, 0, 1, getTPage(0, mode, 0, 0));
	
	addPrim(ot[db], tpage);
}

void Gfx_BlendTex(Gfx_Tex *tex, const RECT *src, const RECT *dst, u8 mode)
{
	//Manipulate rects to comply with GPU restrictions
	RECT csrc, cdst;
	csrc = *src;
	cdst = *dst;
	
	if (dst->w < 0)
		csrc.x--;
	if (dst->h < 0)
		csrc.y--;
	
	if ((csrc.x + csrc.w) >= 0x100)
	{
		csrc.w = 0xFF - csrc.x;
		cdst.w = cdst.w * csrc.w / src->w;
	}
	if ((csrc.y + csrc.h) >= 0x100)
	{
		csrc.h = 0xFF - csrc.y;
		cdst.h = cdst.h * csrc.h / src->h;
	}
	//Add quad
	POLY_FT4 *quad = Gfx_AllocPrim(sizeof(POLY_FT4));
	setPolyFT4(quad);
	setUVWH(quad, csrc.x, csrc.y, csrc.w, csrc.h);
	setXYWH(quad, cdst.x, cdst.y, cdst.w, cdst.h);
	setRGB0(quad, 0x80, 0x80, 0x80);
	setSemiTrans(quad, 1);
	quad->tpage = tex->tpage | getTPage(0, mode, 0, 0);
	quad->clut = tex->clut;
	
	addPrim(ot[db], quad);
}

void Gfx_BlendTexV2(Gfx_Tex *tex, const RECT *src, const RECT *dst, u8 mode, u8 opacity)
{
	RECT csrc, cdst;
	csrc = *src;
	cdst = *dst;

	if (dst->w < 0)
		csrc.x--;
	if (dst->h < 0)
		csrc.y--;

	if ((csrc.x + csrc.w) >= 0x100)
	{
		csrc.w = 0xFF - csrc.x;
		cdst.w = cdst.w * csrc.w / src->w;
	}

	if ((csrc.y + csrc.h) >= 0x100)
	{
		csrc.h = 0xFF - csrc.y;
		cdst.h = cdst.h * csrc.h / src->h;
	}

	POLY_FT4 *quad = Gfx_AllocPrim(sizeof(POLY_FT4));
	setPolyFT4(quad);
	setUVWH(quad, csrc.x, csrc.y, csrc.w, csrc.h);
	setXYWH(quad, cdst.x, cdst.y, cdst.w, cdst.h);

	//TRUE 0–255 opacity
	setRGB0(quad, opacity, opacity, opacity);

	setSemiTrans(quad, 1);

	quad->tpage = tex->tpage | getTPage(0, mode, 0, 0);
	quad->clut  = tex->clut;

	addPrim(ot[db], quad);
}

void Gfx_BlitTexCol(Gfx_Tex *tex, const RECT *src, s32 x, s32 y, u8 r, u8 g, u8 b)
{
	//Add sprite
	SPRT *sprt = Gfx_AllocPrim(sizeof(SPRT));
	setSprt(sprt);
	setXY0(sprt, x, y);
	setWH(sprt, src->w, src->h);
	setUV0(sprt, src->x, src->y);
	setRGB0(sprt, r, g, b);
	sprt->clut = tex->clut;
	
	addPrim(ot[db], sprt);
	
	//Add tpage change (TODO: reduce tpage changes)
	DR_TPAGE *tpage = Gfx_AllocPrim(sizeof(DR_TPAGE));
	setDrawTPage(tpage, 0, 1, tex->tpage);
	
	addPrim(ot[db], tpage);
}

void Gfx_BlitTex(Gfx_Tex *tex, const RECT *src, s32 x, s32 y)
{
	Gfx_BlitTexCol(tex, src, x, y, 0x80, 0x80, 0x80);
}

void Gfx_DrawTexRotateCol(Gfx_Tex *tex, const RECT *src, const RECT *dst, u8 angle, fixed_t hx, fixed_t hy, u8 r, u8 g, u8 b)
{	
	//Manipulate rects to comply with GPU restrictions
    RECT csrc = *src;
    RECT cdst = *dst;

    if (dst->w < 0)
        csrc.x--;
    if (dst->h < 0)
        csrc.y--;

    if ((csrc.x + csrc.w) >= 0x100)
    {
        csrc.w = 0xFF - csrc.x;
        cdst.w = cdst.w * csrc.w / src->w;
    }
    if ((csrc.y + csrc.h) >= 0x100)
    {
        csrc.h = 0xFF - csrc.y;
        cdst.h = cdst.h * csrc.h / src->h;
    }

    s16 sinVal = MUtil_Sin(angle);
    s16 cosVal = MUtil_Cos(angle);

    hx = hx * (cdst.w / csrc.w);
    hy = hy * (cdst.h / csrc.h);

    // Get rotated points
    POINT points[4] = {
        {0 - hx, 0 - hy},
        {cdst.w - hx, 0 - hy},
        {0 - hx, cdst.h - hy},
        {cdst.w - hx, cdst.h - hy}
    };

    for (int i = 0; i < 4; i++)
    {
        MUtil_RotatePoint(&points[i], sinVal, cosVal);
        points[i].x += cdst.x;
        points[i].y += cdst.y;
    }
	
	//Add quad
	POLY_FT4 *quad = Gfx_AllocPrim(sizeof(POLY_FT4));
	setPolyFT4(quad);
	setUVWH(quad, src->x, csrc.y, csrc.w, csrc.h);
    setXY4(quad, points[0].x, points[0].y, points[1].x, points[1].y, points[2].x, points[2].y, points[3].x, points[3].y);
	setRGB0(quad, r, g, b);
	quad->tpage = tex->tpage;
	quad->clut = tex->clut;
	
	addPrim(ot[db], quad);
}

void Gfx_DrawTexRotateColFlipped(Gfx_Tex *tex, const RECT *src, const RECT *dst, u8 angle, fixed_t hx, fixed_t hy, u8 r, u8 g, u8 b)
{	
	//Manipulate rects to comply with GPU restrictions
    RECT csrc = *src;
    RECT cdst = *dst;

    if (dst->w < 0)
        csrc.x--;
    if (dst->h < 0)
        csrc.y--;

    if ((csrc.x + csrc.w) >= 0x100)
    {
        csrc.w = 0xFF - csrc.x;
        cdst.w = cdst.w * csrc.w / src->w;
    }
    if ((csrc.y + csrc.h) >= 0x100)
    {
        csrc.h = 0xFF - csrc.y;
        cdst.h = cdst.h * csrc.h / src->h;
    }

    s16 sinVal = MUtil_Sin(angle);
    s16 cosVal = MUtil_Cos(angle);

    hx = hx * (cdst.w / csrc.w);
    hy = hy * (cdst.h / csrc.h);

    // Get rotated points
    POINT points[4] = {
        {0 - hx, 0 - hy},
        {cdst.w - hx, 0 - hy},
        {0 - hx, cdst.h - hy},
        {cdst.w - hx, cdst.h - hy}
    };

    for (int i = 0; i < 4; i++)
    {
        MUtil_RotatePoint(&points[i], sinVal, cosVal);
        points[i].x += cdst.x;
        points[i].y += cdst.y;
    }
	
	//Add quad
	POLY_FT4 *quad = Gfx_AllocPrim(sizeof(POLY_FT4));
	setPolyFT4(quad);
	setUVWH(quad, -csrc.x, csrc.y, -csrc.w, csrc.h);
    setXY4(quad, points[0].x, points[0].y, points[1].x, points[1].y, points[2].x, points[2].y, points[3].x, points[3].y);
	setRGB0(quad, r, g, b);
	quad->tpage = tex->tpage;
	quad->clut = tex->clut;
	
	addPrim(ot[db], quad);
}

void Gfx_DrawTexRotate(Gfx_Tex *tex, const RECT *src, const RECT *dst, u8 angle, fixed_t hx, fixed_t hy)
{
	Gfx_DrawTexRotateCol(tex, src, dst, angle, hx, hy, 128, 128, 128);
}

void Gfx_DrawTexCol(Gfx_Tex *tex, const RECT *src, const RECT *dst, u8 r, u8 g, u8 b)
{
	//Manipulate rects to comply with GPU restrictions
	RECT csrc, cdst;
	csrc = *src;
	cdst = *dst;
	
	if (dst->w < 0)
		csrc.x--;
	if (dst->h < 0)
		csrc.y--;
	
	if ((csrc.x + csrc.w) >= 0x100)
	{
		csrc.w = 0xFF - csrc.x;
		cdst.w = cdst.w * csrc.w / src->w;
	}
	if ((csrc.y + csrc.h) >= 0x100)
	{
		csrc.h = 0xFF - csrc.y;
		cdst.h = cdst.h * csrc.h / src->h;
	}
	//Add quad
	POLY_FT4 *quad = Gfx_AllocPrim(sizeof(POLY_FT4));
	setPolyFT4(quad);
	setUVWH(quad, csrc.x, csrc.y, csrc.w, csrc.h);
	setXYWH(quad, cdst.x, cdst.y, cdst.w, cdst.h);
	setRGB0(quad, r, g, b);
	quad->tpage = tex->tpage;
	quad->clut = tex->clut;
	
	addPrim(ot[db], quad);
}

void Gfx_DrawTexColFlipX(Gfx_Tex *tex, const RECT *src, const RECT *dst, u8 r, u8 g, u8 b)
{
	RECT csrc = *src;
	RECT cdst = *dst;

	if ((csrc.x + csrc.w) >= 0x100)
	{
		csrc.w = 0xFF - csrc.x;
		cdst.w = cdst.w * csrc.w / src->w;
	}
	if ((csrc.y + csrc.h) >= 0x100)
	{
		csrc.h = 0xFF - csrc.y;
		cdst.h = cdst.h * csrc.h / src->h;
	}

	POLY_FT4 *quad = Gfx_AllocPrim(sizeof(POLY_FT4));
	setPolyFT4(quad);
	setXYWH(quad, cdst.x, cdst.y, cdst.w, cdst.h);
	setUV4(
		quad,
		csrc.x + csrc.w, csrc.y,
		csrc.x,          csrc.y,
		csrc.x + csrc.w, csrc.y + csrc.h,
		csrc.x,          csrc.y + csrc.h
	);
	setRGB0(quad, r, g, b);
	quad->tpage = tex->tpage;
	quad->clut = tex->clut;

	addPrim(ot[db], quad);
}

void Gfx_DrawTexColFlipY(Gfx_Tex *tex, const RECT *src, const RECT *dst, u8 r, u8 g, u8 b)
{
	RECT csrc = *src;
	RECT cdst = *dst;

	if ((csrc.x + csrc.w) >= 0x100)
	{
		csrc.w = 0xFF - csrc.x;
		cdst.w = cdst.w * csrc.w / src->w;
	}

	if ((csrc.y + csrc.h) >= 0x100)
	{
		csrc.h = 0xFF - csrc.y;
		cdst.h = cdst.h * csrc.h / src->h;
	}

	POLY_FT4 *quad = Gfx_AllocPrim(sizeof(POLY_FT4));
	setPolyFT4(quad);
	setXYWH(quad, cdst.x, cdst.y, cdst.w, cdst.h);

	// ENABLE SEMI-TRANSPARENCY (BLEND MODE)
	setSemiTrans(quad, 1);

	// FLIP Y UVs
	setUV4(
		quad,
		csrc.x,          csrc.y + csrc.h,
		csrc.x + csrc.w, csrc.y + csrc.h,
		csrc.x,          csrc.y,
		csrc.x + csrc.w, csrc.y
	);

	setRGB0(quad, r, g, b);

	quad->tpage = tex->tpage;
	quad->clut  = tex->clut;

	addPrim(ot[db], quad);
}

void Gfx_DrawTexColClipped(Gfx_Tex *tex, const RECT *src, const RECT *dst, u8 r, u8 g, u8 b)
{
	RECT csrc = *src;
	RECT cdst = *dst;

	if (!Gfx_ClipTexRect(&csrc, &cdst))
		return;

	Gfx_DrawTexCol(tex, &csrc, &cdst, r, g, b);
}

void Gfx_DrawTex(Gfx_Tex *tex, const RECT *src, const RECT *dst)
{
	Gfx_DrawTexCol(tex, src, dst, 128, 128, 128);
}

void Gfx_DrawTexArbCol(Gfx_Tex *tex, const RECT *src, const POINT *p0, const POINT *p1, const POINT *p2, const POINT *p3, u8 r, u8 g, u8 b)
{
	//Add quad
	POLY_FT4 *quad = Gfx_AllocPrim(sizeof(POLY_FT4));
	setPolyFT4(quad);
	setUVWH(quad, src->x, src->y, src->w, src->h);
	setXY4(quad, p0->x, p0->y, p1->x, p1->y, p2->x, p2->y, p3->x, p3->y);
	setRGB0(quad, r, g, b);
	quad->tpage = tex->tpage;
	quad->clut = tex->clut;
	
	addPrim(ot[db], quad);
}

void Gfx_DrawTexArb(Gfx_Tex *tex, const RECT *src, const POINT *p0, const POINT *p1, const POINT *p2, const POINT *p3)
{
	Gfx_DrawTexArbCol(tex, src, p0, p1, p2, p3, 128, 128, 128);
}

void Gfx_BlendTexArbCol(Gfx_Tex *tex, const RECT *src, const POINT *p0, const POINT *p1, const POINT *p2, const POINT *p3, u8 r, u8 g, u8 b, u8 mode)
{
	//Add quad
	POLY_FT4 *quad = Gfx_AllocPrim(sizeof(POLY_FT4));
	setPolyFT4(quad);
	setUVWH(quad, src->x, src->y, src->w, src->h);
	setXY4(quad, p0->x, p0->y, p1->x, p1->y, p2->x, p2->y, p3->x, p3->y);
	setRGB0(quad, r, g, b);
	setSemiTrans(quad, 1);
	quad->tpage = tex->tpage | getTPage(0, mode, 0, 0);
	quad->clut = tex->clut;
	
	addPrim(ot[db], quad);
}

void Gfx_BlendTexArb(Gfx_Tex *tex, const RECT *src, const POINT *p0, const POINT *p1, const POINT *p2, const POINT *p3, u8 mode)
{
	Gfx_BlendTexArbCol(tex, src, p0, p1, p2, p3, 128, 128, 128, mode);
}

void Gfx_BlendTexRotateCol(Gfx_Tex *tex, const RECT *src, const RECT *dst, u8 angle, fixed_t hx, fixed_t hy, u8 mode, u8 r, u8 g, u8 b)
{	
	//Manipulate rects to comply with GPU restrictions
    RECT csrc = *src;
    RECT cdst = *dst;

    if (dst->w < 0)
        csrc.x--;
    if (dst->h < 0)
        csrc.y--;

    if ((csrc.x + csrc.w) >= 0x100)
    {
        csrc.w = 0xFF - csrc.x;
        cdst.w = cdst.w * csrc.w / src->w;
    }
    if ((csrc.y + csrc.h) >= 0x100)
    {
        csrc.h = 0xFF - csrc.y;
        cdst.h = cdst.h * csrc.h / src->h;
    }

    s16 sinVal = MUtil_Sin(angle);
    s16 cosVal = MUtil_Cos(angle);

    hx = hx * (cdst.w / csrc.w);
    hy = hy * (cdst.h / csrc.h);

    // Get rotated points
    POINT points[4] = {
        {0 - hx, 0 - hy},
        {cdst.w - hx, 0 - hy},
        {0 - hx, cdst.h - hy},
        {cdst.w - hx, cdst.h - hy}
    };

    for (int i = 0; i < 4; i++)
    {
        MUtil_RotatePoint(&points[i], sinVal, cosVal);
        points[i].x += cdst.x;
        points[i].y += cdst.y;
    }
	
	//Add quad
	POLY_FT4 *quad = Gfx_AllocPrim(sizeof(POLY_FT4));
	setPolyFT4(quad);
	setUVWH(quad, src->x, csrc.y, csrc.w, csrc.h);
    setXY4(quad, points[0].x, points[0].y, points[1].x, points[1].y, points[2].x, points[2].y, points[3].x, points[3].y);
	setRGB0(quad, r, g, b);
	setSemiTrans(quad, 1);
	quad->tpage = tex->tpage | getTPage(0, mode, 0, 0);
	quad->clut = tex->clut;
	
	addPrim(ot[db], quad);
}

void Gfx_BlendTexRotate(Gfx_Tex *tex, const RECT *src, const RECT *dst, u8 angle, fixed_t hx, fixed_t hy, u8 mode)
{
	Gfx_BlendTexRotateCol(tex, src, dst, angle, hx, hy, mode, 128, 128, 128);
}
