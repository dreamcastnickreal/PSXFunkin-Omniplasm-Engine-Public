/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#include "stars.h"

#include "../archive.h"
#include "../mem.h"
#include "../stage.h"
#include "../timer.h"
#include "../animation.h"
#include "../tween.h"
#include "../character_mapping.h"
#include "../str.h"

//Placeholder character used when a swap target (e.g. omega, gx)
//has no character files yet. Change to any roster name.
#define STARS_FALLBACK_CHAR "bf"

//Merged stars background: every act in one file.
//Eases are approximated to the engine Eases enum (expo/circ/sine -> quad).
//Engine-owned objects (characters, UI, cameras beyond tx/ty/zoom) are noted
//as comments at their trigger sites. Hookup: call Back_Stars_Event(back,
//v1, v2) from the EVENTS_FLAG_TRIGGER chart-event path (see events.c).

//Stage reference from stars.json (FNF px, not engine code)
//  boyfriend: [770, 450]
//  opponent: [250, 450]
//  girlfriend: [430, 1300]
//  defaultZoom: 0.65
//  isPixelStage: False
//  directory: allfinal
//  hide_girlfriend: False

//  character cameo LG = 'lg2' at [10, 74] (engine-owned)
//  character cameo w4r = 'w4r' at [-37, 91] (engine-owned)
//  character cameo y0sh = 'y0shi' at [85, 100] (engine-owned)

enum
{
	STARS_Act_ACT1,
	STARS_Act_ACT2,
	STARS_Act_ACT3,
	STARS_Act_ACT4,
	STARS_Act_Max
};

//Back_Stars background structure
typedef struct
{
	//Stage background base structure
	StageBack back;
	//Current act (1-4)
	u8 act;
	
	//Static background loaded flags (arcs are freed after VRAM upload)
	u8 tex_back_act1_loaded;
	u8 tex_back_act2_loaded;
	u8 tex_back_act3_loaded;
	u8 tex_back_act4_loaded;
	
	//Animated arcs per act
	IO_Data arc_act2IntroGF_act1, arc_act2IntroGF_act1_ptr[4];
	
	IO_Data arc_act2IntroEyes_act1, arc_act2IntroEyes_act1_ptr[4];
	
	IO_Data arc_stat_act1, arc_stat_act1_ptr[2];
	
	IO_Data arc_stat_act2, arc_stat_act2_ptr[2];
	
	IO_Data arc_body_act3, arc_body_act3_ptr[11];
	
	IO_Data arc_eyes_act3, arc_eyes_act3_ptr[1];
	
	IO_Data arc_headp1_act3, arc_headp1_act3_ptr[11];
	
	IO_Data arc_headp2_act3, arc_headp2_act3_ptr[14];
	
	IO_Data arc_hills_act3, arc_hills_act3_ptr[1];
	
	IO_Data arc_stat_act3, arc_stat_act3_ptr[2];
	
	IO_Data arc_dead_act4, arc_dead_act4_ptr[10];
	
	IO_Data arc_obj_act4, arc_obj_act4_ptr[1];
	
	IO_Data arc_rip_act4, arc_rip_act4_ptr[3];
	
	IO_Data arc_stat_act4, arc_stat_act4_ptr[2];
	
	IO_Data arc_strike_act4, arc_strike_act4_ptr[3];
	
	//Textures
	Gfx_Tex tex_act1_bg; //bg.tim
	Gfx_Tex tex_act1_fg; //fg.tim
	Gfx_Tex tex_act1_floor; //floor.tim
	Gfx_Tex tex_act1_blend; //blend.tim
	Gfx_Tex tex_act1_sky; //sky.tim
	Gfx_Tex tex_act1_sl; //sl.tim
	Gfx_Tex tex_act2_blend; //blend.tim
	Gfx_Tex tex_act2_close; //close.tim
	Gfx_Tex tex_act2_far; //far.tim
	Gfx_Tex tex_act2_pipem; //pipem.tim
	Gfx_Tex tex_act2_pipelr; //pipelr.tim
	Gfx_Tex tex_act2_scroll; //scroll.tim
	Gfx_Tex tex_act3_pipe; //pipe.tim
	Gfx_Tex tex_act3_arm; //arm.tim
	Gfx_Tex tex_act3_spot; //spot.tim
	Gfx_Tex tex_act4_go; //go.tim
	Gfx_Tex tex_act4_pipe; //pipe.tim
	Gfx_Tex tex_act4_mem; //mem.tim
	Gfx_Tex tex_act4_exe; //exe.tim
	Gfx_Tex tex_act4_light; //light.tim
	Gfx_Tex tex_act1_p1; //p1.tim
	Gfx_Tex tex_act2_p2; //p2.tim
	Gfx_Tex tex_act3_p3; //p3.tim
	Gfx_Tex tex_act2_act2_scroll1; //act2_scroll1.tim
	Gfx_Tex tex_act2IntroGF_act1; //animated act2IntroGF_act1
	Gfx_Tex tex_act2IntroEyes_act1; //animated act2IntroEyes_act1
	Gfx_Tex tex_stat_act1; //animated stat_act1
	Gfx_Tex tex_stat_act2; //animated stat_act2
	Gfx_Tex tex_body_act3; //animated body_act3
	Gfx_Tex tex_eyes_act3; //animated eyes_act3
	Gfx_Tex tex_headp1_act3; //animated headp1_act3
	Gfx_Tex tex_headp2_act3; //animated headp2_act3
	Gfx_Tex tex_hills_act3; //animated hills_act3
	Gfx_Tex tex_stat_act3; //animated stat_act3
	Gfx_Tex tex_dead_act4; //animated dead_act4
	Gfx_Tex tex_obj_act4; //animated obj_act4
	Gfx_Tex tex_rip_act4; //animated rip_act4
	Gfx_Tex tex_stat_act4; //animated stat_act4
	Gfx_Tex tex_strike_act4; //animated strike_act4
	
	//Act2introgf_Act1 state
	u8 act2IntroGF_act1_frame, act2IntroGF_act1_tex_id;
	Animatable act2IntroGF_act1_animatable;
	fixed_t act2IntroGF_act1_ix0, act2IntroGF_act1_iy0;
	fixed_t act2IntroGF_act1_iop0;
	u8 act2IntroGF_act1_ivis0;
	fixed_t act2IntroGF_act1_sx, act2IntroGF_act1_sy;
	fixed_t act2IntroGF_act1_angle;
	
	//Act2introeyes_Act1 state
	u8 act2IntroEyes_act1_frame, act2IntroEyes_act1_tex_id;
	Animatable act2IntroEyes_act1_animatable;
	fixed_t act2IntroEyes_act1_ix0, act2IntroEyes_act1_iy0;
	fixed_t act2IntroEyes_act1_iop0;
	u8 act2IntroEyes_act1_ivis0;
	fixed_t act2IntroEyes_act1_sx, act2IntroEyes_act1_sy;
	fixed_t act2IntroEyes_act1_angle;
	
	//Stat_Act1 state
	u8 stat_act1_frame, stat_act1_tex_id;
	Animatable stat_act1_animatable;
	fixed_t stat_act1_ix0, stat_act1_iy0;
	fixed_t stat_act1_iop0;
	u8 stat_act1_ivis0;
	fixed_t stat_act1_sx, stat_act1_sy;
	fixed_t stat_act1_angle;
	
	//Stat_Act2 state
	u8 stat_act2_frame, stat_act2_tex_id;
	Animatable stat_act2_animatable;
	fixed_t stat_act2_ix0, stat_act2_iy0;
	fixed_t stat_act2_iop0;
	u8 stat_act2_ivis0;
	fixed_t stat_act2_sx, stat_act2_sy;
	fixed_t stat_act2_angle;
	
	//Body_Act3 state
	u8 body_act3_frame, body_act3_tex_id;
	Animatable body_act3_animatable;
	fixed_t body_act3_ix0, body_act3_iy0;
	fixed_t body_act3_iop0;
	u8 body_act3_ivis0;
	fixed_t body_act3_sx, body_act3_sy;
	fixed_t body_act3_angle;
	
	//Eyes_Act3 state
	u8 eyes_act3_frame, eyes_act3_tex_id;
	Animatable eyes_act3_animatable;
	fixed_t eyes_act3_ix0, eyes_act3_iy0;
	fixed_t eyes_act3_iop0;
	u8 eyes_act3_ivis0;
	fixed_t eyes_act3_sx, eyes_act3_sy;
	fixed_t eyes_act3_angle;
	
	//Headp1_Act3 state
	u8 headp1_act3_frame, headp1_act3_tex_id;
	Animatable headp1_act3_animatable;
	fixed_t headp1_act3_ix0, headp1_act3_iy0;
	fixed_t headp1_act3_iop0;
	u8 headp1_act3_ivis0;
	fixed_t headp1_act3_sx, headp1_act3_sy;
	fixed_t headp1_act3_angle;
	
	//Headp2_Act3 state
	u8 headp2_act3_frame, headp2_act3_tex_id;
	Animatable headp2_act3_animatable;
	fixed_t headp2_act3_ix0, headp2_act3_iy0;
	fixed_t headp2_act3_iop0;
	u8 headp2_act3_ivis0;
	fixed_t headp2_act3_sx, headp2_act3_sy;
	fixed_t headp2_act3_angle;
	
	//Hills_Act3 state
	u8 hills_act3_frame, hills_act3_tex_id;
	Animatable hills_act3_animatable;
	fixed_t hills_act3_ix0, hills_act3_iy0;
	fixed_t hills_act3_iop0;
	u8 hills_act3_ivis0;
	fixed_t hills_act3_sx, hills_act3_sy;
	fixed_t hills_act3_angle;
	
	//Stat_Act3 state
	u8 stat_act3_frame, stat_act3_tex_id;
	Animatable stat_act3_animatable;
	fixed_t stat_act3_ix0, stat_act3_iy0;
	fixed_t stat_act3_iop0;
	u8 stat_act3_ivis0;
	fixed_t stat_act3_sx, stat_act3_sy;
	fixed_t stat_act3_angle;
	
	//Dead_Act4 state
	u8 dead_act4_frame, dead_act4_tex_id;
	Animatable dead_act4_animatable;
	fixed_t dead_act4_ix0, dead_act4_iy0;
	fixed_t dead_act4_iop0;
	u8 dead_act4_ivis0;
	fixed_t dead_act4_sx, dead_act4_sy;
	fixed_t dead_act4_angle;
	
	//Obj_Act4 state
	u8 obj_act4_frame, obj_act4_tex_id;
	Animatable obj_act4_animatable;
	fixed_t obj_act4_ix0, obj_act4_iy0;
	fixed_t obj_act4_iop0;
	u8 obj_act4_ivis0;
	fixed_t obj_act4_sx, obj_act4_sy;
	fixed_t obj_act4_angle;
	
	//Rip_Act4 state
	u8 rip_act4_frame, rip_act4_tex_id;
	Animatable rip_act4_animatable;
	fixed_t rip_act4_ix0, rip_act4_iy0;
	fixed_t rip_act4_iop0;
	u8 rip_act4_ivis0;
	fixed_t rip_act4_sx, rip_act4_sy;
	fixed_t rip_act4_angle;
	
	//Stat_Act4 state
	u8 stat_act4_frame, stat_act4_tex_id;
	Animatable stat_act4_animatable;
	fixed_t stat_act4_ix0, stat_act4_iy0;
	fixed_t stat_act4_iop0;
	u8 stat_act4_ivis0;
	fixed_t stat_act4_sx, stat_act4_sy;
	fixed_t stat_act4_angle;
	
	//Strike_Act4 state
	u8 strike_act4_frame, strike_act4_tex_id;
	Animatable strike_act4_animatable;
	fixed_t strike_act4_ix0, strike_act4_iy0;
	fixed_t strike_act4_iop0;
	u8 strike_act4_ivis0;
	fixed_t strike_act4_sx, strike_act4_sy;
	fixed_t strike_act4_angle;
	u8 vis_act1_bg;
	fixed_t op_act1_bg;
	fixed_t x_act1_bg, y_act1_bg;
	u8 vis_act1_fg;
	fixed_t op_act1_fg;
	fixed_t x_act1_fg, y_act1_fg;
	u8 vis_act1_floor;
	fixed_t op_act1_floor;
	fixed_t x_act1_floor, y_act1_floor;
	u8 vis_act1_blend;
	fixed_t op_act1_blend;
	fixed_t x_act1_blend, y_act1_blend;
	u8 vis_act1_sky;
	fixed_t op_act1_sky;
	fixed_t x_act1_sky, y_act1_sky;
	u8 vis_act1_sl;
	fixed_t op_act1_sl;
	fixed_t x_act1_sl, y_act1_sl;
	u8 vis_act2_blend;
	fixed_t op_act2_blend;
	fixed_t x_act2_blend, y_act2_blend;
	u8 vis_act2_close;
	fixed_t op_act2_close;
	fixed_t x_act2_close, y_act2_close;
	u8 vis_act2_far;
	fixed_t op_act2_far;
	fixed_t x_act2_far, y_act2_far;
	u8 vis_act2_pipem;
	fixed_t op_act2_pipem;
	fixed_t x_act2_pipem, y_act2_pipem;
	u8 vis_act2_pipelr;
	fixed_t op_act2_pipelr;
	fixed_t x_act2_pipelr, y_act2_pipelr;
	u8 vis_act2_scroll;
	fixed_t op_act2_scroll;
	fixed_t x_act2_scroll, y_act2_scroll;
	u8 vis_act3_pipe;
	fixed_t op_act3_pipe;
	fixed_t x_act3_pipe, y_act3_pipe;
	u8 vis_act3_arm;
	fixed_t op_act3_arm;
	fixed_t x_act3_arm, y_act3_arm;
	u8 vis_act3_spot;
	fixed_t op_act3_spot;
	fixed_t x_act3_spot, y_act3_spot;
	u8 vis_act4_go;
	fixed_t op_act4_go;
	fixed_t x_act4_go, y_act4_go;
	u8 vis_act4_pipe;
	fixed_t op_act4_pipe;
	fixed_t x_act4_pipe, y_act4_pipe;
	u8 vis_act4_mem;
	fixed_t op_act4_mem;
	fixed_t x_act4_mem, y_act4_mem;
	u8 vis_act4_exe;
	fixed_t op_act4_exe;
	fixed_t x_act4_exe, y_act4_exe;
	u8 vis_act4_light;
	fixed_t op_act4_light;
	fixed_t x_act4_light, y_act4_light;
	u8 vis_act1_p1;
	fixed_t op_act1_p1;
	fixed_t x_act1_p1, y_act1_p1;
	u8 vis_act2_p2;
	fixed_t op_act2_p2;
	fixed_t x_act2_p2, y_act2_p2;
	u8 vis_act3_p3;
	fixed_t op_act3_p3;
	fixed_t x_act3_p3, y_act3_p3;
	u8 vis_act2_act2_scroll1;
	fixed_t op_act2_act2_scroll1;
	fixed_t x_act2_act2_scroll1, y_act2_act2_scroll1;
	u8 hud_visible;
	fixed_t hud_alpha;
	fixed_t hud_ox, hud_oy;

	//Additional icon slots (hud1 art, bump-synced)
	u8 icon_vis[5];
	fixed_t icon_x[5], icon_y[5];
	s64 beat_last;
	fixed_t blackbar_a;
	fixed_t whiteflash_a;
	u8 whiteflash_r, whiteflash_g, whiteflash_b;
	fixed_t flash_a;
	u8 flash_r, flash_g, flash_b;
	Tween ev_tw[16];
	s8 ev_then[16];
	u8 ev_done[16];
	fixed_t ev_tm[4];
	u8 ev_tmon[4];
	s8 ev_tmid[4];
} Back_Stars;

static void Stars_Tween(Back_Stars *this, fixed_t *ptr, fixed_t to, fixed_t dur, Eases ease, int then_id)
{
	int i, slot = -1;
	for (i = 0; i < 16; i++) {
		if (this->ev_tw[i].value_pointer == NULL || this->ev_tw[i].elapsed_time >= this->ev_tw[i].duration) { slot = i; break; }
	}
	if (slot < 0) slot = 0;
	Tween_InitWithVariable(&this->ev_tw[slot], ptr, to, dur, ease, 0);
	this->ev_then[slot] = (s8)then_id;
	this->ev_done[slot] = 0;
}

static void Stars_TweenRel(Back_Stars *this, fixed_t *ptr, fixed_t delta, fixed_t dur, Eases ease, int then_id)
{
	Stars_Tween(this, ptr, *ptr + delta, dur, ease, then_id);
}

static void Stars_Timer(Back_Stars *this, fixed_t dur, int action_id)
{
	int i;
	for (i = 0; i < 4; i++) {
		if (!this->ev_tmon[i]) { this->ev_tm[i] = dur; this->ev_tmid[i] = (s8)action_id; this->ev_tmon[i] = 1; break; }
	}
}

static void Stars_Pump(Back_Stars *this);

static void Stars_Action(Back_Stars *this, int id);

static void Stars_Beat(Back_Stars *this, s64 beat);

// ---------------------------------------------------------------------------
// Per-act arc load / unload helpers (mirrors the LoadAltBank / UnloadAltBank
// pattern used in character files like sillybilly.c).
//
// Only one act's animated arcs are kept in heap at a time.  Static textures
// (bg/fg/pipe/etc.) are still uploaded to VRAM at init and never freed until
// Back_Stars_Free.  The loaded_act field tracks which act's animated arcs are
// currently in RAM so we never reload unnecessarily.
// ---------------------------------------------------------------------------

static void Stars_UnloadArcForAct(Back_Stars *this)
{
	switch (this->act)
	{
		case 1:
			Mem_Free(this->arc_act2IntroGF_act1);    this->arc_act2IntroGF_act1 = NULL;
			Mem_Free(this->arc_act2IntroEyes_act1);  this->arc_act2IntroEyes_act1 = NULL;
			Mem_Free(this->arc_stat_act1);           this->arc_stat_act1 = NULL;
			break;
		case 2:
			Mem_Free(this->arc_stat_act2);           this->arc_stat_act2 = NULL;
			break;
		case 3:
			Mem_Free(this->arc_body_act3);           this->arc_body_act3 = NULL;
			Mem_Free(this->arc_eyes_act3);           this->arc_eyes_act3 = NULL;
			Mem_Free(this->arc_headp1_act3);         this->arc_headp1_act3 = NULL;
			Mem_Free(this->arc_headp2_act3);         this->arc_headp2_act3 = NULL;
			Mem_Free(this->arc_hills_act3);          this->arc_hills_act3 = NULL;
			Mem_Free(this->arc_stat_act3);           this->arc_stat_act3 = NULL;
			break;
		case 4:
			Mem_Free(this->arc_dead_act4);           this->arc_dead_act4 = NULL;
			Mem_Free(this->arc_obj_act4);            this->arc_obj_act4 = NULL;
			Mem_Free(this->arc_rip_act4);            this->arc_rip_act4 = NULL;
			Mem_Free(this->arc_stat_act4);           this->arc_stat_act4 = NULL;
			Mem_Free(this->arc_strike_act4);         this->arc_strike_act4 = NULL;
			break;
		default:
			break;
	}
}

static void Stars_LoadArcForAct(Back_Stars *this, u8 act)
{
	switch (act)
	{
		case 1:
		{
			if (this->tex_back_act1_loaded)
				return; // already loaded

			//Load act1 static background (upload to VRAM, then free the arc)
			IO_Data arc_back = IO_Read("\\STAGES\\STARS\\ACT1.ARC;1");
			Gfx_LoadTex(&this->tex_act1_bg,    Archive_Find(arc_back, "bg.tim"),    0);
			Gfx_LoadTex(&this->tex_act1_fg,    Archive_Find(arc_back, "fg.tim"),    0);
			Gfx_LoadTex(&this->tex_act1_floor, Archive_Find(arc_back, "floor.tim"), 0);
			Gfx_LoadTex(&this->tex_act1_blend, Archive_Find(arc_back, "blend.tim"), 0);
			Gfx_LoadTex(&this->tex_act1_sky,   Archive_Find(arc_back, "sky.tim"),   0);
			Gfx_LoadTex(&this->tex_act1_sl,    Archive_Find(arc_back, "sl.tim"),    0);
			Gfx_LoadTex(&this->tex_act1_p1,    Archive_Find(arc_back, "p1.tim"),    0);
			Mem_Free(arc_back);
			this->tex_back_act1_loaded = 1;

			//Animated arcs for act1 (kept in heap for dynamic loading)
			this->arc_act2IntroGF_act1 = IO_Read("\\STAGES\\STARS\\ACT1.ARC;1");
			if (this->arc_act2IntroGF_act1 != NULL)
			{
				this->arc_act2IntroGF_act1_ptr[0] = Archive_Find(this->arc_act2IntroGF_act1, "p2tran0.tim");
				this->arc_act2IntroGF_act1_ptr[1] = Archive_Find(this->arc_act2IntroGF_act1, "p2tran1.tim");
				this->arc_act2IntroGF_act1_ptr[2] = Archive_Find(this->arc_act2IntroGF_act1, "p2tran2.tim");
				this->arc_act2IntroGF_act1_ptr[3] = Archive_Find(this->arc_act2IntroGF_act1, "p2tran3.tim");
			}

			this->arc_act2IntroEyes_act1 = IO_Read("\\STAGES\\STARS\\ACT1.ARC;1");
			if (this->arc_act2IntroEyes_act1 != NULL)
			{
				this->arc_act2IntroEyes_act1_ptr[0] = Archive_Find(this->arc_act2IntroEyes_act1, "p2tran0.tim");
				this->arc_act2IntroEyes_act1_ptr[1] = Archive_Find(this->arc_act2IntroEyes_act1, "p2tran1.tim");
				this->arc_act2IntroEyes_act1_ptr[2] = Archive_Find(this->arc_act2IntroEyes_act1, "p2tran2.tim");
				this->arc_act2IntroEyes_act1_ptr[3] = Archive_Find(this->arc_act2IntroEyes_act1, "p2tran3.tim");
			}

			this->arc_stat_act1 = IO_Read("\\STAGES\\STARS\\ACT1.ARC;1");
			if (this->arc_stat_act1 != NULL)
			{
				this->arc_stat_act1_ptr[0] = Archive_Find(this->arc_stat_act1, "stat0.tim");
				this->arc_stat_act1_ptr[1] = Archive_Find(this->arc_stat_act1, "stat1.tim");
			}
			break;
		}
		case 2:
		{
			if (this->tex_back_act2_loaded)
				return;

			//Load act2 static background (upload to VRAM, then free the arc)
			IO_Data arc_back = IO_Read("\\STAGES\\STARS\\ACT2.ARC;1");
			Gfx_LoadTex(&this->tex_act2_blend,        Archive_Find(arc_back, "blend.tim"), 0);
			Gfx_LoadTex(&this->tex_act2_close,        Archive_Find(arc_back, "close.tim"), 0);
			Gfx_LoadTex(&this->tex_act2_far,          Archive_Find(arc_back, "far.tim"),   0);
			Gfx_LoadTex(&this->tex_act2_pipem,        Archive_Find(arc_back, "pipem.tim"), 0);
			Gfx_LoadTex(&this->tex_act2_pipelr,       Archive_Find(arc_back, "pipelr.tim"), 0);
			Gfx_LoadTex(&this->tex_act2_scroll,       Archive_Find(arc_back, "scroll.tim"), 0);
			Gfx_LoadTex(&this->tex_act2_p2,           Archive_Find(arc_back, "p2.tim"),    0);
			Gfx_LoadTex(&this->tex_act2_act2_scroll1, Archive_Find(arc_back, "scroll.tim"), 0);
			Mem_Free(arc_back);
			this->tex_back_act2_loaded = 1;

			//Animated arcs for act2
			this->arc_stat_act2 = IO_Read("\\STAGES\\STARS\\ACT2.ARC;1");
			if (this->arc_stat_act2 != NULL)
			{
				this->arc_stat_act2_ptr[0] = Archive_Find(this->arc_stat_act2, "stat0.tim");
				this->arc_stat_act2_ptr[1] = Archive_Find(this->arc_stat_act2, "stat1.tim");
			}
			break;
		}
		case 3:
		{
			if (this->tex_back_act3_loaded)
				return;

			//Load act3 static background (upload to VRAM, then free the arc)
			IO_Data arc_back = IO_Read("\\STAGES\\STARS\\ACT3.ARC;1");
			Gfx_LoadTex(&this->tex_act3_pipe, Archive_Find(arc_back, "pipe.tim"), 0);
			Gfx_LoadTex(&this->tex_act3_arm,  Archive_Find(arc_back, "arm.tim"),  0);
			Gfx_LoadTex(&this->tex_act3_spot, Archive_Find(arc_back, "spot.tim"), 0);
			Gfx_LoadTex(&this->tex_act3_p3,   Archive_Find(arc_back, "p3.tim"),   0);
			Mem_Free(arc_back);
			this->tex_back_act3_loaded = 1;

			//Animated arcs for act3
			this->arc_body_act3 = IO_Read("\\STAGES\\STARS\\ACT3.ARC;1");
			if (this->arc_body_act3 != NULL)
			{
				this->arc_body_act3_ptr[0]  = Archive_Find(this->arc_body_act3, "body8.tim");
				this->arc_body_act3_ptr[1]  = Archive_Find(this->arc_body_act3, "body6.tim");
				this->arc_body_act3_ptr[2]  = Archive_Find(this->arc_body_act3, "body7.tim");
				this->arc_body_act3_ptr[3]  = Archive_Find(this->arc_body_act3, "body9.tim");
				this->arc_body_act3_ptr[4]  = Archive_Find(this->arc_body_act3, "body10.tim");
				this->arc_body_act3_ptr[5]  = Archive_Find(this->arc_body_act3, "body0.tim");
				this->arc_body_act3_ptr[6]  = Archive_Find(this->arc_body_act3, "body1.tim");
				this->arc_body_act3_ptr[7]  = Archive_Find(this->arc_body_act3, "body2.tim");
				this->arc_body_act3_ptr[8]  = Archive_Find(this->arc_body_act3, "body5.tim");
				this->arc_body_act3_ptr[9]  = Archive_Find(this->arc_body_act3, "body4.tim");
				this->arc_body_act3_ptr[10] = Archive_Find(this->arc_body_act3, "body3.tim");
			}

			this->arc_eyes_act3 = IO_Read("\\STAGES\\STARS\\ACT3.ARC;1");
			if (this->arc_eyes_act3 != NULL)
			{
				this->arc_eyes_act3_ptr[0] = Archive_Find(this->arc_eyes_act3, "eyes.tim");
			}

			this->arc_headp1_act3 = IO_Read("\\STAGES\\STARS\\ACT3.ARC;1");
			if (this->arc_headp1_act3 != NULL)
			{
				this->arc_headp1_act3_ptr[0]  = Archive_Find(this->arc_headp1_act3, "headp10.tim");
				this->arc_headp1_act3_ptr[1]  = Archive_Find(this->arc_headp1_act3, "headp12.tim");
				this->arc_headp1_act3_ptr[2]  = Archive_Find(this->arc_headp1_act3, "headp11.tim");
				this->arc_headp1_act3_ptr[3]  = Archive_Find(this->arc_headp1_act3, "headp15.tim");
				this->arc_headp1_act3_ptr[4]  = Archive_Find(this->arc_headp1_act3, "headp14.tim");
				this->arc_headp1_act3_ptr[5]  = Archive_Find(this->arc_headp1_act3, "headp13.tim");
				this->arc_headp1_act3_ptr[6]  = Archive_Find(this->arc_headp1_act3, "headp16.tim");
				this->arc_headp1_act3_ptr[7]  = Archive_Find(this->arc_headp1_act3, "headp18.tim");
				this->arc_headp1_act3_ptr[8]  = Archive_Find(this->arc_headp1_act3, "headp19.tim");
				this->arc_headp1_act3_ptr[9]  = Archive_Find(this->arc_headp1_act3, "headp17.tim");
				this->arc_headp1_act3_ptr[10] = Archive_Find(this->arc_headp1_act3, "headp110.tim");
			}

			this->arc_headp2_act3 = IO_Read("\\STAGES\\STARS\\ACT3.ARC;1");
			if (this->arc_headp2_act3 != NULL)
			{
				this->arc_headp2_act3_ptr[0]  = Archive_Find(this->arc_headp2_act3, "headp21.tim");
				this->arc_headp2_act3_ptr[1]  = Archive_Find(this->arc_headp2_act3, "headp210.tim");
				this->arc_headp2_act3_ptr[2]  = Archive_Find(this->arc_headp2_act3, "headp24.tim");
				this->arc_headp2_act3_ptr[3]  = Archive_Find(this->arc_headp2_act3, "headp20.tim");
				this->arc_headp2_act3_ptr[4]  = Archive_Find(this->arc_headp2_act3, "headp25.tim");
				this->arc_headp2_act3_ptr[5]  = Archive_Find(this->arc_headp2_act3, "headp26.tim");
				this->arc_headp2_act3_ptr[6]  = Archive_Find(this->arc_headp2_act3, "headp22.tim");
				this->arc_headp2_act3_ptr[7]  = Archive_Find(this->arc_headp2_act3, "headp213.tim");
				this->arc_headp2_act3_ptr[8]  = Archive_Find(this->arc_headp2_act3, "headp211.tim");
				this->arc_headp2_act3_ptr[9]  = Archive_Find(this->arc_headp2_act3, "headp28.tim");
				this->arc_headp2_act3_ptr[10] = Archive_Find(this->arc_headp2_act3, "headp29.tim");
				this->arc_headp2_act3_ptr[11] = Archive_Find(this->arc_headp2_act3, "headp27.tim");
				this->arc_headp2_act3_ptr[12] = Archive_Find(this->arc_headp2_act3, "headp212.tim");
				this->arc_headp2_act3_ptr[13] = Archive_Find(this->arc_headp2_act3, "headp23.tim");
			}

			this->arc_hills_act3 = IO_Read("\\STAGES\\STARS\\ACT3.ARC;1");
			if (this->arc_hills_act3 != NULL)
			{
				this->arc_hills_act3_ptr[0] = Archive_Find(this->arc_hills_act3, "hills.tim");
			}

			this->arc_stat_act3 = IO_Read("\\STAGES\\STARS\\ACT3.ARC;1");
			if (this->arc_stat_act3 != NULL)
			{
				this->arc_stat_act3_ptr[0] = Archive_Find(this->arc_stat_act3, "stat0.tim");
				this->arc_stat_act3_ptr[1] = Archive_Find(this->arc_stat_act3, "stat1.tim");
			}
			break;
		}
		case 4:
		{
			if (this->tex_back_act4_loaded)
				return;

			//Load act4 static background (upload to VRAM, then free the arc)
			IO_Data arc_back = IO_Read("\\STAGES\\STARS\\ACT4.ARC;1");
			Gfx_LoadTex(&this->tex_act4_go,    Archive_Find(arc_back, "go.tim"),    0);
			Gfx_LoadTex(&this->tex_act4_pipe,  Archive_Find(arc_back, "pipe.tim"),  0);
			Gfx_LoadTex(&this->tex_act4_mem,   Archive_Find(arc_back, "mem.tim"),   0);
			Gfx_LoadTex(&this->tex_act4_exe,   Archive_Find(arc_back, "exe.tim"),   0);
			Gfx_LoadTex(&this->tex_act4_light, Archive_Find(arc_back, "light.tim"), 0);
			Mem_Free(arc_back);
			this->tex_back_act4_loaded = 1;

			//Animated arcs for act4
			this->arc_dead_act4 = IO_Read("\\STAGES\\STARS\\ACT4.ARC;1");
			if (this->arc_dead_act4 != NULL)
			{
				this->arc_dead_act4_ptr[0] = Archive_Find(this->arc_dead_act4, "dead1.tim");
				this->arc_dead_act4_ptr[1] = Archive_Find(this->arc_dead_act4, "dead9.tim");
				this->arc_dead_act4_ptr[2] = Archive_Find(this->arc_dead_act4, "dead0.tim");
				this->arc_dead_act4_ptr[3] = Archive_Find(this->arc_dead_act4, "dead8.tim");
				this->arc_dead_act4_ptr[4] = Archive_Find(this->arc_dead_act4, "dead6.tim");
				this->arc_dead_act4_ptr[5] = Archive_Find(this->arc_dead_act4, "dead7.tim");
				this->arc_dead_act4_ptr[6] = Archive_Find(this->arc_dead_act4, "dead3.tim");
				this->arc_dead_act4_ptr[7] = Archive_Find(this->arc_dead_act4, "dead4.tim");
				this->arc_dead_act4_ptr[8] = Archive_Find(this->arc_dead_act4, "dead5.tim");
				this->arc_dead_act4_ptr[9] = Archive_Find(this->arc_dead_act4, "dead2.tim");
			}

			this->arc_obj_act4 = IO_Read("\\STAGES\\STARS\\ACT4.ARC;1");
			if (this->arc_obj_act4 != NULL)
			{
				this->arc_obj_act4_ptr[0] = Archive_Find(this->arc_obj_act4, "obj.tim");
			}

			this->arc_rip_act4 = IO_Read("\\STAGES\\STARS\\ACT4.ARC;1");
			if (this->arc_rip_act4 != NULL)
			{
				this->arc_rip_act4_ptr[0] = Archive_Find(this->arc_rip_act4, "rip1.tim");
				this->arc_rip_act4_ptr[1] = Archive_Find(this->arc_rip_act4, "rip0.tim");
				this->arc_rip_act4_ptr[2] = Archive_Find(this->arc_rip_act4, "rip2.tim");
			}

			this->arc_stat_act4 = IO_Read("\\STAGES\\STARS\\ACT4.ARC;1");
			if (this->arc_stat_act4 != NULL)
			{
				this->arc_stat_act4_ptr[0] = Archive_Find(this->arc_stat_act4, "stat0.tim");
				this->arc_stat_act4_ptr[1] = Archive_Find(this->arc_stat_act4, "stat1.tim");
			}

			this->arc_strike_act4 = IO_Read("\\STAGES\\STARS\\ACT4.ARC;1");
			if (this->arc_strike_act4 != NULL)
			{
				this->arc_strike_act4_ptr[0] = Archive_Find(this->arc_strike_act4, "strike0.tim");
				this->arc_strike_act4_ptr[1] = Archive_Find(this->arc_strike_act4, "strike1.tim");
				this->arc_strike_act4_ptr[2] = Archive_Find(this->arc_strike_act4, "strike2.tim");
			}
			break;
		}
		default:
			break;
	}
}

//Additional icon rects in hud1 (x, y, w, h). Set yours here.
#define STARS_ICON_MAX 5
static const u16 stars_icon_rects[STARS_ICON_MAX][4] = {
	{72, 216, 36, 36},	// ACT4_0
	{108, 216, 36, 36},	// ACT4_1
	{0, 0, 32, 32},	// LG // TODO: set rect
	{0, 0, 32, 32},	// W4R // TODO: set rect
	{0, 0, 32, 32},	// Y0SH // TODO: set rect
};

//Act2introgf_Act1 animation and rects
static const CharFrame act2IntroGF_act1_frame[] = {
	{0, {  148,  0,  72,  67}, { 0,  0}},
	{0, {  148,  67,  72,  66}, { 0,  0}},
	{0, {  148,  133,  72,  66}, { 0,  0}},
	{1, {  148,  0,  72,  66}, { 0,  0}},
	{1, {  148,  66,  72,  66}, { 0,  0}},
	{1, {  148,  132,  68,  66}, { 0,  0}},
	{1, {  0,  148,  68,  66}, { 0,  0}},
	{1, {  68,  148,  68,  66}, { 0,  0}},
	{2, {  0,  0,  64,  67}, { 1,  0}},
	{2, {  0,  67,  64,  67}, { 1,  0}},
	{2, {  0,  134,  64,  67}, { 1,  0}},
	{2, {  64,  0,  64,  67}, { 1,  0}},
	{2, {  128,  0,  64,  67}, { 1,  0}},
	{2, {  192,  0,  64,  67}, { 1,  0}},
	{2, {  64,  67,  60,  67}, { 1,  0}},
	{2, {  64,  134,  60,  67}, { 1,  0}},
	{2, {  124,  67,  60,  67}, { 1,  0}},
	{2, {  184,  67,  60,  67}, { 1,  0}},
	{2, {  124,  134,  60,  67}, { 1,  0}},
	{2, {  184,  134,  60,  67}, { 1,  0}},
	{3, {  0,  0,  60,  67}, { 1,  0}},
	{3, {  0,  67,  60,  67}, { 1,  0}},
	{3, {  0,  134,  60,  67}, { 1,  0}},
	{3, {  60,  0,  60,  67}, { 1,  0}},
	{3, {  120,  0,  60,  67}, { 1,  0}},
	{3, {  180,  0,  60,  67}, { 1,  0}},
};

static const Animation act2IntroGF_act1_anim[] = {
	{2, (const u8[]) {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, ASCR_LOOP}},
};

void Stars_Act2introgf_Act1_SetFrame(void *user, u8 frame)
{
	Back_Stars *this = (Back_Stars*)user;
	
	//Check if this is a new frame
	if (frame != this->act2IntroGF_act1_frame)
	{
		//Check if new art shall be loaded
		const CharFrame *cframe = &act2IntroGF_act1_frame[this->act2IntroGF_act1_frame = frame];
		if (cframe->tex != this->act2IntroGF_act1_tex_id)
			Gfx_LoadTex(&this->tex_act2IntroGF_act1, this->arc_act2IntroGF_act1_ptr[this->act2IntroGF_act1_tex_id = cframe->tex], 0);
	}
}

void Stars_Act2introgf_Act1_Draw(Back_Stars *this, fixed_t x, fixed_t y, u8 op, int ii)
{
	(void)ii;
	//Draw character
	const CharFrame *cframe = &act2IntroGF_act1_frame[this->act2IntroGF_act1_frame];
	
	fixed_t ox = x - ((fixed_t)cframe->off[0] << FIXED_SHIFT);
	fixed_t oy = y - ((fixed_t)cframe->off[1] << FIXED_SHIFT);

	RECT src = {cframe->src[0], cframe->src[1], cframe->src[2], cframe->src[3]};
	int _dw = FIXED_MUL(FIXED_DEC(src.w,1), this->act2IntroGF_act1_sx) >> FIXED_SHIFT;
	int _dh = FIXED_MUL(FIXED_DEC(src.h,1), this->act2IntroGF_act1_sy) >> FIXED_SHIFT;
	int _ow = _dw, _oh = _dh;
	if (_dw > 640) { _dh = _dh * 640 / _dw; _dw = 640; }
	ox += (((fixed_t)(_ow - _dw) / 2) << FIXED_SHIFT);
	oy += (((fixed_t)(_oh - _dh) / 2) << FIXED_SHIFT);
	RECT_FIXED dst = {ox, oy, _dw << FIXED_SHIFT, _dh << FIXED_SHIFT};
	u8 _a = (u8)this->act2IntroGF_act1_angle;
	if (_a)
		Stage_DrawTexRotate(&this->tex_act2IntroGF_act1, &src, &dst, _a, dst.w >> 1, dst.h >> 1, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	else if (op >= 255)
		Stage_DrawTex(&this->tex_act2IntroGF_act1, &src, &dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	else
		Stage_DrawTexOpacity(&this->tex_act2IntroGF_act1, &src, &dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, op);
}

//Act2introeyes_Act1 animation and rects
static const CharFrame act2IntroEyes_act1_frame[] = {
	{1, {  0,  227,  148,  11}, { 0,  4}},
	{1, {  0,  214,  148,  13}, { 0,  4}},
	{1, {  0,  113,  148,  35}, { 0,  2}},
	{1, {  0,  63,  148,  50}, { 0,  1}},
	{0, {  0,  195,  148,  58}, { 0,  1}},
	{1, {  0,  0,  148,  63}, { 0,  0}},
	{0, {  0,  0,  148,  65}, { 0,  0}},
	{0, {  0,  65,  148,  65}, { 0,  0}},
	{0, {  0,  130,  148,  65}, { 0,  0}},
};

static const Animation act2IntroEyes_act1_anim[] = {
	{2, (const u8[]) {0, 1, 2, 3, 4, 5, 6, 7, 8, ASCR_LOOP}},
};

void Stars_Act2introeyes_Act1_SetFrame(void *user, u8 frame)
{
	Back_Stars *this = (Back_Stars*)user;
	
	//Check if this is a new frame
	if (frame != this->act2IntroEyes_act1_frame)
	{
		//Check if new art shall be loaded
		const CharFrame *cframe = &act2IntroEyes_act1_frame[this->act2IntroEyes_act1_frame = frame];
		if (cframe->tex != this->act2IntroEyes_act1_tex_id)
			Gfx_LoadTex(&this->tex_act2IntroEyes_act1, this->arc_act2IntroEyes_act1_ptr[this->act2IntroEyes_act1_tex_id = cframe->tex], 0);
	}
}

void Stars_Act2introeyes_Act1_Draw(Back_Stars *this, fixed_t x, fixed_t y, u8 op, int ii)
{
	(void)ii;
	//Draw character
	const CharFrame *cframe = &act2IntroEyes_act1_frame[this->act2IntroEyes_act1_frame];
	
	fixed_t ox = x - ((fixed_t)cframe->off[0] << FIXED_SHIFT);
	fixed_t oy = y - ((fixed_t)cframe->off[1] << FIXED_SHIFT);

	RECT src = {cframe->src[0], cframe->src[1], cframe->src[2], cframe->src[3]};
	int _dw = FIXED_MUL(FIXED_DEC(src.w,1), this->act2IntroEyes_act1_sx) >> FIXED_SHIFT;
	int _dh = FIXED_MUL(FIXED_DEC(src.h,1), this->act2IntroEyes_act1_sy) >> FIXED_SHIFT;
	int _ow = _dw, _oh = _dh;
	if (_dw > 640) { _dh = _dh * 640 / _dw; _dw = 640; }
	ox += (((fixed_t)(_ow - _dw) / 2) << FIXED_SHIFT);
	oy += (((fixed_t)(_oh - _dh) / 2) << FIXED_SHIFT);
	RECT_FIXED dst = {ox, oy, _dw << FIXED_SHIFT, _dh << FIXED_SHIFT};
	u8 _a = (u8)this->act2IntroEyes_act1_angle;
	if (_a)
		Stage_DrawTexRotate(&this->tex_act2IntroEyes_act1, &src, &dst, _a, dst.w >> 1, dst.h >> 1, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	else if (op >= 255)
		Stage_DrawTex(&this->tex_act2IntroEyes_act1, &src, &dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	else
		Stage_DrawTexOpacity(&this->tex_act2IntroEyes_act1, &src, &dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, op);
}

//Stat_Act1 animation and rects
static const CharFrame stat_act1_frame[] = {
	{0, {  0,  0,  164,  91}, { 0,  0}},
	{0, {  0,  91,  164,  91}, { 0,  0}},
	{1, {  0,  0,  164,  91}, { 0,  0}},
	{1, {  0,  91,  164,  91}, { 0,  0}},
};

static const Animation stat_act1_anim[] = {
	{2, (const u8[]) {0, 1, 2, 3, ASCR_LOOP}},
};

void Stars_Stat_Act1_SetFrame(void *user, u8 frame)
{
	Back_Stars *this = (Back_Stars*)user;
	
	//Check if this is a new frame
	if (frame != this->stat_act1_frame)
	{
		//Check if new art shall be loaded
		const CharFrame *cframe = &stat_act1_frame[this->stat_act1_frame = frame];
		if (cframe->tex != this->stat_act1_tex_id)
			Gfx_LoadTex(&this->tex_stat_act1, this->arc_stat_act1_ptr[this->stat_act1_tex_id = cframe->tex], 0);
	}
}

void Stars_Stat_Act1_Draw(Back_Stars *this, fixed_t x, fixed_t y, u8 op, int ii)
{
	(void)ii;
	//Draw character
	const CharFrame *cframe = &stat_act1_frame[this->stat_act1_frame];
	
	fixed_t ox = x;
	fixed_t oy = y;

	RECT src = {cframe->src[0], cframe->src[1], cframe->src[2], cframe->src[3]};
	int _dw = FIXED_MUL(FIXED_DEC(src.w,1), this->stat_act1_sx) >> FIXED_SHIFT;
	int _dh = FIXED_MUL(FIXED_DEC(src.h,1), this->stat_act1_sy) >> FIXED_SHIFT;
	int _ow = _dw, _oh = _dh;
	if (_dw > 640) { _dh = _dh * 640 / _dw; _dw = 640; }
	ox += (((fixed_t)(_ow - _dw) / 2) << FIXED_SHIFT);
	oy += (((fixed_t)(_oh - _dh) / 2) << FIXED_SHIFT);
	RECT_FIXED dst = {ox, oy, _dw << FIXED_SHIFT, _dh << FIXED_SHIFT};
	u8 _a = (u8)this->stat_act1_angle;
	if (_a)
		Stage_DrawTexRotate(&this->tex_stat_act1, &src, &dst, _a, dst.w >> 1, dst.h >> 1, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	else if (op >= 255)
		Stage_DrawTex(&this->tex_stat_act1, &src, &dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	else
		Stage_DrawTexOpacity(&this->tex_stat_act1, &src, &dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, op);
}

//Stat_Act2 animation and rects
static const CharFrame stat_act2_frame[] = {
	{0, {  0,  0,  164,  91}, { 0,  0}},
	{0, {  0,  91,  164,  91}, { 0,  0}},
	{1, {  0,  0,  164,  91}, { 0,  0}},
	{1, {  0,  91,  164,  91}, { 0,  0}},
};

static const Animation stat_act2_anim[] = {
	{2, (const u8[]) {0, 1, 2, 3, ASCR_LOOP}},
};

void Stars_Stat_Act2_SetFrame(void *user, u8 frame)
{
	Back_Stars *this = (Back_Stars*)user;
	
	//Check if this is a new frame
	if (frame != this->stat_act2_frame)
	{
		//Check if new art shall be loaded
		const CharFrame *cframe = &stat_act2_frame[this->stat_act2_frame = frame];
		if (cframe->tex != this->stat_act2_tex_id)
			Gfx_LoadTex(&this->tex_stat_act2, this->arc_stat_act2_ptr[this->stat_act2_tex_id = cframe->tex], 0);
	}
}

void Stars_Stat_Act2_Draw(Back_Stars *this, fixed_t x, fixed_t y, u8 op, int ii)
{
	(void)ii;
	//Draw character
	const CharFrame *cframe = &stat_act2_frame[this->stat_act2_frame];
	
	fixed_t ox = x;
	fixed_t oy = y;

	RECT src = {cframe->src[0], cframe->src[1], cframe->src[2], cframe->src[3]};
	int _dw = FIXED_MUL(FIXED_DEC(src.w,1), this->stat_act2_sx) >> FIXED_SHIFT;
	int _dh = FIXED_MUL(FIXED_DEC(src.h,1), this->stat_act2_sy) >> FIXED_SHIFT;
	int _ow = _dw, _oh = _dh;
	if (_dw > 640) { _dh = _dh * 640 / _dw; _dw = 640; }
	ox += (((fixed_t)(_ow - _dw) / 2) << FIXED_SHIFT);
	oy += (((fixed_t)(_oh - _dh) / 2) << FIXED_SHIFT);
	RECT_FIXED dst = {ox, oy, _dw << FIXED_SHIFT, _dh << FIXED_SHIFT};
	u8 _a = (u8)this->stat_act2_angle;
	if (_a)
		Stage_DrawTexRotate(&this->tex_stat_act2, &src, &dst, _a, dst.w >> 1, dst.h >> 1, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	else if (op >= 255)
		Stage_DrawTex(&this->tex_stat_act2, &src, &dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	else
		Stage_DrawTexOpacity(&this->tex_stat_act2, &src, &dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, op);
}

//Body_Act3 animation and rects
static const CharFrame body_act3_frame[] = {
	{0, {  0,  0,  156,  119}, { -210,  -9}},
	{1, {  0,  0,  160,  118}, { -209,  -10}},
	{2, {  0,  0,  160,  117}, { -210,  -13}},
	{0, {  0,  119,  160,  116}, { -210,  -14}},
	{3, {  0,  0,  160,  116}, { -211,  -12}},
	{2, {  0,  117,  160,  117}, { -211,  -8}},
	{1, {  0,  118,  160,  118}, { -211,  -6}},
	{3, {  0,  116,  156,  118}, { -211,  -6}},
	{4, {  0,  0,  156,  118}, { -211,  -6}},
	{5, {  0,  117,  196,  117}, { -28,  -6}},
	{5, {  0,  0,  216,  117}, { 0,  -6}},
	{6, {  0,  0,  192,  118}, { 0,  0}},
	{6, {  0,  118,  188,  118}, { -10,  0}},
	{7, {  0,  0,  188,  118}, { -14,  0}},
	{8, {  0,  0,  184,  117}, { -20,  -7}},
	{9, {  0,  0,  188,  115}, { -21,  -15}},
	{8, {  0,  117,  188,  114}, { -21,  -16}},
	{9, {  0,  115,  188,  115}, { -20,  -12}},
	{10, {  0,  0,  188,  117}, { -19,  -4}},
	{10, {  0,  117,  188,  117}, { -16,  -1}},
	{7, {  0,  118,  188,  118}, { -14,  0}},
};

static const Animation body_act3_anim[] = {
	{2, (const u8[]) {0, 1, 2, 3, 4, 5, 6, 7, 14, 15, 16, 17, 18, 19, 20, ASCR_HOLD}},
	{2, (const u8[]) {8, 9, 10, 11, 12, 13, ASCR_HOLD}},
};

void Stars_Body_Act3_SetFrame(void *user, u8 frame)
{
	Back_Stars *this = (Back_Stars*)user;
	
	//Check if this is a new frame
	if (frame != this->body_act3_frame)
	{
		//Check if new art shall be loaded
		const CharFrame *cframe = &body_act3_frame[this->body_act3_frame = frame];
		if (cframe->tex != this->body_act3_tex_id)
			Gfx_LoadTex(&this->tex_body_act3, this->arc_body_act3_ptr[this->body_act3_tex_id = cframe->tex], 0);
	}
}

void Stars_Body_Act3_Draw(Back_Stars *this, fixed_t x, fixed_t y, u8 op, int ii)
{
	(void)ii;
	//Draw character
	const CharFrame *cframe = &body_act3_frame[this->body_act3_frame];
	
	fixed_t ox = x - ((fixed_t)cframe->off[0] << FIXED_SHIFT);
	fixed_t oy = y - ((fixed_t)cframe->off[1] << FIXED_SHIFT);

	RECT src = {cframe->src[0], cframe->src[1], cframe->src[2], cframe->src[3]};
	int _dw = FIXED_MUL(FIXED_DEC(src.w,1), this->body_act3_sx) >> FIXED_SHIFT;
	int _dh = FIXED_MUL(FIXED_DEC(src.h,1), this->body_act3_sy) >> FIXED_SHIFT;
	int _ow = _dw, _oh = _dh;
	if (_dw > 640) { _dh = _dh * 640 / _dw; _dw = 640; }
	ox += (((fixed_t)(_ow - _dw) / 2) << FIXED_SHIFT);
	oy += (((fixed_t)(_oh - _dh) / 2) << FIXED_SHIFT);
	RECT_FIXED dst = {ox, oy, _dw << FIXED_SHIFT, _dh << FIXED_SHIFT};
	u8 _a = (u8)this->body_act3_angle;
	if (_a)
		Stage_DrawTexRotate(&this->tex_body_act3, &src, &dst, _a, dst.w >> 1, dst.h >> 1, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	else if (op >= 255)
		Stage_DrawTex(&this->tex_body_act3, &src, &dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	else
		Stage_DrawTexOpacity(&this->tex_body_act3, &src, &dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, op);
}

//Eyes_Act3 animation and rects
static const CharFrame eyes_act3_frame[] = {
	{0, {  0,  0,  28,  11}, { 0,  0}},
	{0, {  84,  0,  28,  9}, { -2,  -1}},
	{0, {  28,  0,  28,  10}, { -2,  0}},
	{0, {  56,  0,  28,  10}, { 0,  -2}},
};

static const Animation eyes_act3_anim[] = {
	{2, (const u8[]) {0, 1, 2, 3, ASCR_LOOP}},
};

void Stars_Eyes_Act3_SetFrame(void *user, u8 frame)
{
	Back_Stars *this = (Back_Stars*)user;
	
	//Check if this is a new frame
	if (frame != this->eyes_act3_frame)
	{
		//Check if new art shall be loaded
		const CharFrame *cframe = &eyes_act3_frame[this->eyes_act3_frame = frame];
		if (cframe->tex != this->eyes_act3_tex_id)
			Gfx_LoadTex(&this->tex_eyes_act3, this->arc_eyes_act3_ptr[this->eyes_act3_tex_id = cframe->tex], 0);
	}
}

void Stars_Eyes_Act3_Draw(Back_Stars *this, fixed_t x, fixed_t y, u8 op, int ii)
{
	(void)ii;
	//Draw character
	const CharFrame *cframe = &eyes_act3_frame[this->eyes_act3_frame];
	
	fixed_t ox = x - ((fixed_t)cframe->off[0] << FIXED_SHIFT);
	fixed_t oy = y - ((fixed_t)cframe->off[1] << FIXED_SHIFT);

	RECT src = {cframe->src[0], cframe->src[1], cframe->src[2], cframe->src[3]};
	int _dw = FIXED_MUL(FIXED_DEC(src.w,1), this->eyes_act3_sx) >> FIXED_SHIFT;
	int _dh = FIXED_MUL(FIXED_DEC(src.h,1), this->eyes_act3_sy) >> FIXED_SHIFT;
	int _ow = _dw, _oh = _dh;
	if (_dw > 640) { _dh = _dh * 640 / _dw; _dw = 640; }
	ox += (((fixed_t)(_ow - _dw) / 2) << FIXED_SHIFT);
	oy += (((fixed_t)(_oh - _dh) / 2) << FIXED_SHIFT);
	RECT_FIXED dst = {ox, oy, _dw << FIXED_SHIFT, _dh << FIXED_SHIFT};
	u8 _a = (u8)this->eyes_act3_angle;
	if (_a)
		Stage_DrawTexRotate(&this->tex_eyes_act3, &src, &dst, _a, dst.w >> 1, dst.h >> 1, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	else if (op >= 255)
		Stage_DrawTex(&this->tex_eyes_act3, &src, &dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	else
		Stage_DrawTexOpacity(&this->tex_eyes_act3, &src, &dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, op);
}

//Headp1_Act3 animation and rects
static const CharFrame headp1_act3_frame[] = {
	{0, {  0,  0,  84,  122}, { -1,  -9}},
	{1, {  0,  0,  84,  111}, { -1,  -9}},
	{0, {  168,  0,  84,  117}, { -1,  -9}},
	{0, {  0,  122,  84,  122}, { -1,  -9}},
	{0, {  84,  0,  84,  121}, { -1,  -9}},
	{2, {  0,  122,  84,  116}, { -1,  -9}},
	{3, {  0,  111,  84,  105}, { -1,  -9}},
	{4, {  0,  0,  84,  106}, { -1,  -9}},
	{4, {  0,  106,  84,  106}, { -1,  -9}},
	{4, {  84,  0,  84,  106}, { -1,  -9}},
	{5, {  0,  110,  84,  109}, { -1,  -9}},
	{1, {  84,  0,  84,  110}, { -1,  -9}},
	{3, {  80,  0,  84,  105}, { -1,  -9}},
	{4, {  168,  0,  84,  106}, { -1,  -9}},
	{5, {  84,  0,  84,  109}, { -1,  -9}},
	{1, {  160,  110,  84,  110}, { -1,  -9}},
	{5, {  168,  0,  84,  109}, { -1,  -9}},
	{3, {  164,  0,  84,  105}, { -1,  -9}},
	{1, {  168,  0,  84,  110}, { -1,  -9}},
	{5, {  168,  109,  84,  108}, { -1,  -9}},
	{5, {  84,  109,  84,  109}, { -1,  -9}},
	{5, {  0,  0,  84,  110}, { -1,  -9}},
	{6, {  80,  110,  84,  104}, { -1,  -9}},
	{7, {  0,  108,  84,  102}, { 0,  -16}},
	{4, {  84,  106,  84,  106}, { -1,  -9}},
	{4, {  168,  106,  80,  111}, { -1,  -9}},
	{2, {  80,  0,  80,  121}, { -1,  -9}},
	{0, {  168,  117,  80,  122}, { -1,  -9}},
	{2, {  84,  121,  80,  121}, { -1,  -9}},
	{1, {  0,  111,  80,  116}, { -1,  -9}},
	{8, {  80,  0,  80,  105}, { -4,  -9}},
	{6, {  164,  110,  80,  109}, { -1,  -9}},
	{3, {  84,  105,  80,  110}, { -1,  -9}},
	{8, {  160,  0,  80,  105}, { -4,  -9}},
	{9, {  80,  109,  80,  108}, { -1,  -9}},
	{3, {  164,  105,  80,  110}, { -1,  -9}},
	{9, {  160,  109,  80,  108}, { -1,  -9}},
	{8, {  80,  105,  80,  105}, { -1,  -9}},
	{7, {  80,  0,  80,  106}, { -1,  -9}},
	{2, {  160,  0,  80,  117}, { -1,  -9}},
	{8, {  160,  105,  80,  105}, { -1,  -9}},
	{7, {  160,  0,  80,  106}, { -1,  -9}},
	{10, {  0,  0,  80,  105}, { -1,  -9}},
	{7, {  84,  106,  80,  106}, { -1,  -9}},
	{9, {  0,  0,  80,  109}, { -1,  -9}},
	{6, {  0,  0,  80,  110}, { -4,  -5}},
	{7, {  164,  106,  80,  106}, { -1,  -9}},
	{9, {  0,  109,  80,  109}, { -1,  -9}},
	{6, {  0,  110,  80,  110}, { -4,  -5}},
	{6, {  80,  0,  80,  110}, { -4,  -5}},
	{8, {  0,  0,  80,  106}, { -1,  -9}},
	{2, {  164,  117,  80,  117}, { -1,  -9}},
	{0, {  84,  121,  80,  122}, { -1,  -9}},
	{2, {  0,  0,  80,  122}, { -1,  -9}},
	{1, {  80,  111,  80,  116}, { -1,  -9}},
	{10, {  0,  105,  80,  105}, { -1,  -9}},
	{8, {  0,  106,  80,  106}, { -1,  -9}},
	{7, {  0,  0,  80,  108}, { -1,  -9}},
	{10, {  80,  0,  80,  105}, { -1,  -9}},
	{9, {  80,  0,  80,  109}, { -1,  -9}},
	{3, {  0,  0,  80,  111}, { -4,  -5}},
	{6, {  160,  0,  80,  110}, { -4,  -5}},
	{10, {  160,  0,  80,  105}, { -1,  -9}},
	{9, {  160,  0,  80,  109}, { -1,  -9}},
};

static const Animation headp1_act3_anim[] = {
	{2, (const u8[]) {0, ASCR_LOOP}},
	{2, (const u8[]) {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, ASCR_HOLD}},
};

void Stars_Headp1_Act3_SetFrame(void *user, u8 frame)
{
	Back_Stars *this = (Back_Stars*)user;
	
	//Check if this is a new frame
	if (frame != this->headp1_act3_frame)
	{
		//Check if new art shall be loaded
		const CharFrame *cframe = &headp1_act3_frame[this->headp1_act3_frame = frame];
		if (cframe->tex != this->headp1_act3_tex_id)
			Gfx_LoadTex(&this->tex_headp1_act3, this->arc_headp1_act3_ptr[this->headp1_act3_tex_id = cframe->tex], 0);
	}
}

void Stars_Headp1_Act3_Draw(Back_Stars *this, fixed_t x, fixed_t y, u8 op, int ii)
{
	(void)ii;
	//Draw character
	const CharFrame *cframe = &headp1_act3_frame[this->headp1_act3_frame];
	
	fixed_t ox = x - ((fixed_t)cframe->off[0] << FIXED_SHIFT);
	fixed_t oy = y - ((fixed_t)cframe->off[1] << FIXED_SHIFT);

	RECT src = {cframe->src[0], cframe->src[1], cframe->src[2], cframe->src[3]};
	int _dw = FIXED_MUL(FIXED_DEC(src.w,1), this->headp1_act3_sx) >> FIXED_SHIFT;
	int _dh = FIXED_MUL(FIXED_DEC(src.h,1), this->headp1_act3_sy) >> FIXED_SHIFT;
	int _ow = _dw, _oh = _dh;
	if (_dw > 640) { _dh = _dh * 640 / _dw; _dw = 640; }
	ox += (((fixed_t)(_ow - _dw) / 2) << FIXED_SHIFT);
	oy += (((fixed_t)(_oh - _dh) / 2) << FIXED_SHIFT);
	RECT_FIXED dst = {ox, oy, _dw << FIXED_SHIFT, _dh << FIXED_SHIFT};
	u8 _a = (u8)this->headp1_act3_angle;
	if (_a)
		Stage_DrawTexRotate(&this->tex_headp1_act3, &src, &dst, _a, dst.w >> 1, dst.h >> 1, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	else if (op >= 255)
		Stage_DrawTex(&this->tex_headp1_act3, &src, &dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	else
		Stage_DrawTexOpacity(&this->tex_headp1_act3, &src, &dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, op);
}

//Headp2_Act3 animation and rects
static const CharFrame headp2_act3_frame[] = {
	{0, {  84,  138,  88,  117}, { -2,  -4}},
	{1, {  88,  119,  88,  117}, { -1,  -5}},
	{1, {  0,  0,  88,  119}, { -1,  -5}},
	{2, {  0,  0,  88,  134}, { 0,  0}},
	{0, {  0,  0,  84,  146}, { -2,  -5}},
	{3, {  88,  0,  88,  141}, { -1,  -9}},
	{0, {  84,  0,  88,  138}, { 0,  -12}},
	{3, {  0,  0,  88,  144}, { -1,  -7}},
	{4, {  88,  130,  88,  122}, { 0,  0}},
	{5, {  88,  0,  88,  128}, { 0,  0}},
	{6, {  0,  0,  88,  135}, { 0,  0}},
	{0, {  172,  0,  84,  133}, { -2,  -3}},
	{5, {  0,  0,  88,  129}, { 0,  0}},
	{7, {  0,  117,  88,  116}, { 0,  0}},
	{8, {  0,  0,  88,  117}, { -1,  -5}},
	{5, {  88,  128,  88,  128}, { 0,  0}},
	{2, {  88,  0,  88,  134}, { 0,  0}},
	{6, {  88,  0,  88,  135}, { 0,  0}},
	{4, {  0,  0,  88,  130}, { 0,  0}},
	{5, {  0,  129,  88,  123}, { 0,  0}},
	{8, {  0,  117,  88,  117}, { 0,  0}},
	{8, {  88,  0,  88,  117}, { 0,  0}},
	{9, {  88,  122,  88,  121}, { 0,  -8}},
	{2, {  0,  134,  88,  122}, { 0,  0}},
	{7, {  88,  0,  88,  116}, { 0,  0}},
	{8, {  88,  117,  88,  117}, { 0,  0}},
	{10, {  0,  121,  88,  120}, { 0,  0}},
	{2, {  88,  134,  88,  122}, { 0,  0}},
	{10, {  88,  0,  88,  120}, { 0,  0}},
	{7, {  88,  116,  88,  116}, { 0,  0}},
	{11, {  0,  128,  88,  122}, { 0,  0}},
	{1, {  0,  119,  88,  119}, { 0,  0}},
	{6, {  0,  135,  88,  121}, { 0,  0}},
	{11, {  88,  0,  88,  122}, { 0,  0}},
	{1, {  88,  0,  88,  119}, { 0,  0}},
	{12, {  0,  0,  88,  117}, { 0,  0}},
	{6, {  88,  135,  88,  121}, { 0,  0}},
	{11, {  88,  122,  88,  122}, { 0,  0}},
	{12, {  0,  117,  88,  117}, { 0,  0}},
	{13, {  0,  135,  88,  121}, { 0,  0}},
	{9, {  0,  0,  88,  122}, { 0,  0}},
	{9, {  0,  122,  88,  122}, { 0,  0}},
	{12, {  88,  0,  88,  117}, { 0,  0}},
	{4, {  88,  0,  88,  130}, { 0,  0}},
	{13, {  0,  0,  88,  135}, { 0,  0}},
	{13, {  88,  0,  88,  135}, { 0,  0}},
	{11, {  0,  0,  88,  128}, { 0,  0}},
	{10, {  88,  120,  88,  120}, { 0,  0}},
	{12, {  88,  117,  88,  117}, { 0,  0}},
	{13, {  88,  135,  88,  121}, { 0,  0}},
	{4, {  0,  130,  88,  123}, { 0,  0}},
	{9, {  88,  0,  88,  122}, { 0,  0}},
	{7, {  0,  0,  88,  117}, { 0,  0}},
	{10, {  0,  0,  88,  121}, { 0,  0}},
};

static const Animation headp2_act3_anim[] = {
	{2, (const u8[]) {0, 1, 2, 4, 5, 6, 7, 14, ASCR_HOLD}},
	{2, (const u8[]) {3, 8, 9, 10, 11, 12, 13, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, ASCR_HOLD}},
};

void Stars_Headp2_Act3_SetFrame(void *user, u8 frame)
{
	Back_Stars *this = (Back_Stars*)user;
	
	//Check if this is a new frame
	if (frame != this->headp2_act3_frame)
	{
		//Check if new art shall be loaded
		const CharFrame *cframe = &headp2_act3_frame[this->headp2_act3_frame = frame];
		if (cframe->tex != this->headp2_act3_tex_id)
			Gfx_LoadTex(&this->tex_headp2_act3, this->arc_headp2_act3_ptr[this->headp2_act3_tex_id = cframe->tex], 0);
	}
}

void Stars_Headp2_Act3_Draw(Back_Stars *this, fixed_t x, fixed_t y, u8 op, int ii)
{
	(void)ii;
	//Draw character
	const CharFrame *cframe = &headp2_act3_frame[this->headp2_act3_frame];
	
	fixed_t ox = x - ((fixed_t)cframe->off[0] << FIXED_SHIFT);
	fixed_t oy = y - ((fixed_t)cframe->off[1] << FIXED_SHIFT);

	RECT src = {cframe->src[0], cframe->src[1], cframe->src[2], cframe->src[3]};
	int _dw = FIXED_MUL(FIXED_DEC(src.w,1), this->headp2_act3_sx) >> FIXED_SHIFT;
	int _dh = FIXED_MUL(FIXED_DEC(src.h,1), this->headp2_act3_sy) >> FIXED_SHIFT;
	int _ow = _dw, _oh = _dh;
	if (_dw > 640) { _dh = _dh * 640 / _dw; _dw = 640; }
	ox += (((fixed_t)(_ow - _dw) / 2) << FIXED_SHIFT);
	oy += (((fixed_t)(_oh - _dh) / 2) << FIXED_SHIFT);
	RECT_FIXED dst = {ox, oy, _dw << FIXED_SHIFT, _dh << FIXED_SHIFT};
	u8 _a = (u8)this->headp2_act3_angle;
	if (_a)
		Stage_DrawTexRotate(&this->tex_headp2_act3, &src, &dst, _a, dst.w >> 1, dst.h >> 1, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	else if (op >= 255)
		Stage_DrawTex(&this->tex_headp2_act3, &src, &dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	else
		Stage_DrawTexOpacity(&this->tex_headp2_act3, &src, &dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, op);
}

//Hills_Act3 animation and rects
static const CharFrame hills_act3_frame[] = {
	{0, {  0,  0,  172,  43}, { 0,  0}},
	{0, {  0,  86,  168,  43}, { -2,  -1}},
	{0, {  0,  43,  172,  43}, { -2,  -1}},
};

static const Animation hills_act3_anim[] = {
	{2, (const u8[]) {0, 1, 2, ASCR_LOOP}},
};

void Stars_Hills_Act3_SetFrame(void *user, u8 frame)
{
	Back_Stars *this = (Back_Stars*)user;
	
	//Check if this is a new frame
	if (frame != this->hills_act3_frame)
	{
		//Check if new art shall be loaded
		const CharFrame *cframe = &hills_act3_frame[this->hills_act3_frame = frame];
		if (cframe->tex != this->hills_act3_tex_id)
			Gfx_LoadTex(&this->tex_hills_act3, this->arc_hills_act3_ptr[this->hills_act3_tex_id = cframe->tex], 0);
	}
}

void Stars_Hills_Act3_Draw(Back_Stars *this, fixed_t x, fixed_t y, u8 op, int ii)
{
	(void)ii;
	//Draw character
	const CharFrame *cframe = &hills_act3_frame[this->hills_act3_frame];
	
	fixed_t ox = x - ((fixed_t)cframe->off[0] << FIXED_SHIFT);
	fixed_t oy = y - ((fixed_t)cframe->off[1] << FIXED_SHIFT);

	RECT src = {cframe->src[0], cframe->src[1], cframe->src[2], cframe->src[3]};
	int _dw = FIXED_MUL(FIXED_DEC(src.w,1), this->hills_act3_sx) >> FIXED_SHIFT;
	int _dh = FIXED_MUL(FIXED_DEC(src.h,1), this->hills_act3_sy) >> FIXED_SHIFT;
	int _ow = _dw, _oh = _dh;
	if (_dw > 640) { _dh = _dh * 640 / _dw; _dw = 640; }
	ox += (((fixed_t)(_ow - _dw) / 2) << FIXED_SHIFT);
	oy += (((fixed_t)(_oh - _dh) / 2) << FIXED_SHIFT);
	RECT_FIXED dst = {ox, oy, _dw << FIXED_SHIFT, _dh << FIXED_SHIFT};
	u8 _a = (u8)this->hills_act3_angle;
	if (_a)
		Stage_DrawTexRotate(&this->tex_hills_act3, &src, &dst, _a, dst.w >> 1, dst.h >> 1, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	else if (op >= 255)
		Stage_DrawTex(&this->tex_hills_act3, &src, &dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	else
		Stage_DrawTexOpacity(&this->tex_hills_act3, &src, &dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, op);
}

//Stat_Act3 animation and rects
static const CharFrame stat_act3_frame[] = {
	{0, {  0,  0,  184,  92}, { 0,  0}},
	{0, {  0,  92,  184,  92}, { 0,  0}},
	{1, {  0,  0,  184,  92}, { 0,  0}},
	{1, {  0,  92,  184,  92}, { 0,  0}},
};

static const Animation stat_act3_anim[] = {
	{2, (const u8[]) {0, 1, 2, 3, ASCR_LOOP}},
};

void Stars_Stat_Act3_SetFrame(void *user, u8 frame)
{
	Back_Stars *this = (Back_Stars*)user;
	
	//Check if this is a new frame
	if (frame != this->stat_act3_frame)
	{
		//Check if new art shall be loaded
		const CharFrame *cframe = &stat_act3_frame[this->stat_act3_frame = frame];
		if (cframe->tex != this->stat_act3_tex_id)
			Gfx_LoadTex(&this->tex_stat_act3, this->arc_stat_act3_ptr[this->stat_act3_tex_id = cframe->tex], 0);
	}
}

void Stars_Stat_Act3_Draw(Back_Stars *this, fixed_t x, fixed_t y, u8 op, int ii)
{
	(void)ii;
	//Draw character
	const CharFrame *cframe = &stat_act3_frame[this->stat_act3_frame];
	
	fixed_t ox = x;
	fixed_t oy = y;

	RECT src = {cframe->src[0], cframe->src[1], cframe->src[2], cframe->src[3]};
	int _dw = FIXED_MUL(FIXED_DEC(src.w,1), this->stat_act3_sx) >> FIXED_SHIFT;
	int _dh = FIXED_MUL(FIXED_DEC(src.h,1), this->stat_act3_sy) >> FIXED_SHIFT;
	int _ow = _dw, _oh = _dh;
	if (_dw > 640) { _dh = _dh * 640 / _dw; _dw = 640; }
	ox += (((fixed_t)(_ow - _dw) / 2) << FIXED_SHIFT);
	oy += (((fixed_t)(_oh - _dh) / 2) << FIXED_SHIFT);
	RECT_FIXED dst = {ox, oy, _dw << FIXED_SHIFT, _dh << FIXED_SHIFT};
	u8 _a = (u8)this->stat_act3_angle;
	if (_a)
		Stage_DrawTexRotate(&this->tex_stat_act3, &src, &dst, _a, dst.w >> 1, dst.h >> 1, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	else if (op >= 255)
		Stage_DrawTex(&this->tex_stat_act3, &src, &dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	else
		Stage_DrawTexOpacity(&this->tex_stat_act3, &src, &dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, op);
}

//Dead_Act4 animation and rects
static const CharFrame dead_act4_frame[] = {
	{0, {  0,  193,  60,  57}, { 15,  8}},
	{1, {  0,  0,  108,  90}, { 8,  4}},
	{0, {  0,  96,  128,  97}, { 3,  3}},
	{0, {  0,  0,  132,  96}, { 2,  2}},
	{2, {  0,  95,  136,  95}, { 1,  3}},
	{2, {  0,  0,  140,  95}, { 1,  3}},
	{2, {  140,  0,  108,  95}, { 5,  3}},
	{3, {  108,  0,  108,  95}, { 5,  3}},
	{0, {  132,  0,  108,  96}, { 5,  2}},
	{4, {  108,  97,  108,  96}, { 5,  2}},
	{5, {  0,  0,  108,  96}, { 5,  2}},
	{5, {  108,  0,  108,  96}, { 5,  2}},
	{5, {  0,  96,  108,  96}, { 5,  2}},
	{5, {  108,  96,  108,  96}, { 5,  2}},
	{3, {  0,  0,  108,  96}, { 5,  2}},
	{4, {  108,  0,  108,  97}, { 5,  2}},
	{3, {  108,  95,  108,  95}, { 5,  3}},
	{3, {  0,  96,  108,  95}, { 5,  3}},
	{6, {  108,  114,  108,  109}, { 5,  1}},
	{7, {  0,  0,  108,  109}, { 5,  1}},
	{7, {  0,  109,  108,  109}, { 5,  1}},
	{7, {  108,  0,  108,  109}, { 5,  1}},
	{7, {  108,  109,  108,  109}, { 5,  1}},
	{8, {  0,  0,  108,  109}, { 5,  1}},
	{8, {  0,  109,  108,  109}, { 5,  1}},
	{8, {  108,  0,  108,  109}, { 5,  1}},
	{8, {  108,  109,  108,  109}, { 5,  1}},
	{4, {  0,  0,  108,  109}, { 5,  1}},
	{4, {  0,  109,  108,  109}, { 5,  1}},
	{2, {  136,  95,  108,  114}, { 5,  0}},
	{0, {  128,  96,  108,  114}, { 5,  0}},
	{9, {  0,  0,  108,  114}, { 5,  0}},
	{9, {  0,  114,  108,  114}, { 5,  0}},
	{9, {  108,  0,  108,  114}, { 5,  0}},
	{9, {  108,  114,  108,  114}, { 5,  0}},
	{6, {  0,  0,  108,  114}, { 5,  0}},
	{6, {  0,  114,  108,  114}, { 5,  0}},
	{6, {  108,  0,  108,  114}, { 5,  0}},
	{0, {  0,  250,  44,  5}, { 0,  0}},
};

static const Animation dead_act4_anim[] = {
	{2, (const u8[]) {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, ASCR_HOLD}},
	{2, (const u8[]) {38, ASCR_LOOP}},
};

void Stars_Dead_Act4_SetFrame(void *user, u8 frame)
{
	Back_Stars *this = (Back_Stars*)user;
	
	//Check if this is a new frame
	if (frame != this->dead_act4_frame)
	{
		//Check if new art shall be loaded
		const CharFrame *cframe = &dead_act4_frame[this->dead_act4_frame = frame];
		if (cframe->tex != this->dead_act4_tex_id)
			Gfx_LoadTex(&this->tex_dead_act4, this->arc_dead_act4_ptr[this->dead_act4_tex_id = cframe->tex], 0);
	}
}

void Stars_Dead_Act4_Draw(Back_Stars *this, fixed_t x, fixed_t y, u8 op, int ii)
{
	(void)ii;
	//Draw character
	const CharFrame *cframe = &dead_act4_frame[this->dead_act4_frame];
	
	fixed_t ox = x - ((fixed_t)cframe->off[0] << FIXED_SHIFT);
	fixed_t oy = y - ((fixed_t)cframe->off[1] << FIXED_SHIFT);

	RECT src = {cframe->src[0], cframe->src[1], cframe->src[2], cframe->src[3]};
	int _dw = FIXED_MUL(FIXED_DEC(src.w,1), this->dead_act4_sx) >> FIXED_SHIFT;
	int _dh = FIXED_MUL(FIXED_DEC(src.h,1), this->dead_act4_sy) >> FIXED_SHIFT;
	int _ow = _dw, _oh = _dh;
	if (_dw > 640) { _dh = _dh * 640 / _dw; _dw = 640; }
	ox += (((fixed_t)(_ow - _dw) / 2) << FIXED_SHIFT);
	oy += (((fixed_t)(_oh - _dh) / 2) << FIXED_SHIFT);
	RECT_FIXED dst = {ox, oy, _dw << FIXED_SHIFT, _dh << FIXED_SHIFT};
	u8 _a = (u8)this->dead_act4_angle;
	if (_a)
		Stage_DrawTexRotate(&this->tex_dead_act4, &src, &dst, _a, dst.w >> 1, dst.h >> 1, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	else if (op >= 255)
		Stage_DrawTex(&this->tex_dead_act4, &src, &dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	else
		Stage_DrawTexOpacity(&this->tex_dead_act4, &src, &dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, op);
}

//Obj_Act4 animation and rects
static const CharFrame obj_act4_frame[] = {
	{0, {  112,  0,  48,  42}, { -6,  -11}},
	{0, {  200,  40,  36,  38}, { -12,  -11}},
	{0, {  112,  42,  44,  35}, { -8,  -12}},
	{0, {  68,  49,  40,  37}, { -10,  -11}},
	{0, {  160,  0,  40,  40}, { -8,  -11}},
	{0, {  108,  77,  40,  36}, { -11,  -12}},
	{0, {  160,  40,  40,  39}, { -10,  -8}},
	{0, {  68,  0,  44,  49}, { -9,  -6}},
	{0, {  200,  0,  40,  40}, { -11,  -10}},
	{0, {  0,  0,  68,  60}, { 0,  0}},
};

static const Animation obj_act4_anim[] = {
	{2, (const u8[]) {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, ASCR_LOOP}},
};

void Stars_Obj_Act4_SetFrame(void *user, u8 frame)
{
	Back_Stars *this = (Back_Stars*)user;
	
	//Check if this is a new frame
	if (frame != this->obj_act4_frame)
	{
		//Check if new art shall be loaded
		const CharFrame *cframe = &obj_act4_frame[this->obj_act4_frame = frame];
		if (cframe->tex != this->obj_act4_tex_id)
			Gfx_LoadTex(&this->tex_obj_act4, this->arc_obj_act4_ptr[this->obj_act4_tex_id = cframe->tex], 0);
	}
}

void Stars_Obj_Act4_Draw(Back_Stars *this, fixed_t x, fixed_t y, u8 op, int ii)
{
	(void)ii;
	//Draw character
	const CharFrame *cframe = &obj_act4_frame[this->obj_act4_frame];
	
	fixed_t ox = x - ((fixed_t)cframe->off[0] << FIXED_SHIFT);
	fixed_t oy = y - ((fixed_t)cframe->off[1] << FIXED_SHIFT);

	RECT src = {cframe->src[0], cframe->src[1], cframe->src[2], cframe->src[3]};
	int _dw = FIXED_MUL(FIXED_DEC(src.w,1), this->obj_act4_sx) >> FIXED_SHIFT;
	int _dh = FIXED_MUL(FIXED_DEC(src.h,1), this->obj_act4_sy) >> FIXED_SHIFT;
	int _ow = _dw, _oh = _dh;
	if (_dw > 640) { _dh = _dh * 640 / _dw; _dw = 640; }
	ox += (((fixed_t)(_ow - _dw) / 2) << FIXED_SHIFT);
	oy += (((fixed_t)(_oh - _dh) / 2) << FIXED_SHIFT);
	RECT_FIXED dst = {ox, oy, _dw << FIXED_SHIFT, _dh << FIXED_SHIFT};
	u8 _a = (u8)this->obj_act4_angle;
	if (_a)
		Stage_DrawTexRotate(&this->tex_obj_act4, &src, &dst, _a, dst.w >> 1, dst.h >> 1, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	else if (op >= 255)
		Stage_DrawTex(&this->tex_obj_act4, &src, &dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	else
		Stage_DrawTexOpacity(&this->tex_obj_act4, &src, &dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, op);
}

//Rip_Act4 animation and rects
static const CharFrame rip_act4_frame[] = {
	{0, {  0,  95,  180,  50}, { -14,  -25}},
	{0, {  0,  0,  192,  49}, { -10,  -25}},
	{1, {  0,  175,  200,  48}, { 0,  -27}},
	{0, {  0,  49,  200,  46}, { 0,  -32}},
	{2, {  0,  95,  192,  43}, { -7,  -30}},
	{2, {  0,  138,  188,  43}, { -8,  -38}},
	{0, {  0,  145,  188,  47}, { -14,  -30}},
	{1, {  0,  62,  184,  57}, { -14,  -9}},
	{1, {  0,  0,  184,  62}, { -14,  0}},
	{1, {  0,  119,  184,  56}, { -12,  -9}},
	{2, {  0,  0,  180,  48}, { -14,  -29}},
	{2, {  0,  48,  180,  47}, { -14,  -29}},
	{0, {  0,  192,  180,  49}, { -14,  -25}},
};

static const Animation rip_act4_anim[] = {
	{2, (const u8[]) {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, ASCR_LOOP}},
};

void Stars_Rip_Act4_SetFrame(void *user, u8 frame)
{
	Back_Stars *this = (Back_Stars*)user;
	
	//Check if this is a new frame
	if (frame != this->rip_act4_frame)
	{
		//Check if new art shall be loaded
		const CharFrame *cframe = &rip_act4_frame[this->rip_act4_frame = frame];
		if (cframe->tex != this->rip_act4_tex_id)
			Gfx_LoadTex(&this->tex_rip_act4, this->arc_rip_act4_ptr[this->rip_act4_tex_id = cframe->tex], 0);
	}
}

void Stars_Rip_Act4_Draw(Back_Stars *this, fixed_t x, fixed_t y, u8 op, int ii)
{
	(void)ii;
	//Draw character
	const CharFrame *cframe = &rip_act4_frame[this->rip_act4_frame];
	
	fixed_t ox = x - ((fixed_t)cframe->off[0] << FIXED_SHIFT);
	fixed_t oy = y - ((fixed_t)cframe->off[1] << FIXED_SHIFT);

	RECT src = {cframe->src[0], cframe->src[1], cframe->src[2], cframe->src[3]};
	int _dw = FIXED_MUL(FIXED_DEC(src.w,1), this->rip_act4_sx) >> FIXED_SHIFT;
	int _dh = FIXED_MUL(FIXED_DEC(src.h,1), this->rip_act4_sy) >> FIXED_SHIFT;
	int _ow = _dw, _oh = _dh;
	if (_dw > 640) { _dh = _dh * 640 / _dw; _dw = 640; }
	ox += (((fixed_t)(_ow - _dw) / 2) << FIXED_SHIFT);
	oy += (((fixed_t)(_oh - _dh) / 2) << FIXED_SHIFT);
	RECT_FIXED dst = {ox, oy, _dw << FIXED_SHIFT, _dh << FIXED_SHIFT};
	u8 _a = (u8)this->rip_act4_angle;
	if (_a)
		Stage_DrawTexRotate(&this->tex_rip_act4, &src, &dst, _a, dst.w >> 1, dst.h >> 1, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	else if (op >= 255)
		Stage_DrawTex(&this->tex_rip_act4, &src, &dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	else
		Stage_DrawTexOpacity(&this->tex_rip_act4, &src, &dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, op);
}

//Stat_Act4 animation and rects
static const CharFrame stat_act4_frame[] = {
	{0, {  0,  0,  176,  99}, { 0,  0}},
	{0, {  0,  99,  176,  99}, { 0,  0}},
	{1, {  0,  0,  176,  99}, { 0,  0}},
	{1, {  0,  99,  176,  99}, { 0,  0}},
};

static const Animation stat_act4_anim[] = {
	{2, (const u8[]) {0, 1, 2, 3, ASCR_LOOP}},
};

void Stars_Stat_Act4_SetFrame(void *user, u8 frame)
{
	Back_Stars *this = (Back_Stars*)user;
	
	//Check if this is a new frame
	if (frame != this->stat_act4_frame)
	{
		//Check if new art shall be loaded
		const CharFrame *cframe = &stat_act4_frame[this->stat_act4_frame = frame];
		if (cframe->tex != this->stat_act4_tex_id)
			Gfx_LoadTex(&this->tex_stat_act4, this->arc_stat_act4_ptr[this->stat_act4_tex_id = cframe->tex], 0);
	}
}

void Stars_Stat_Act4_Draw(Back_Stars *this, fixed_t x, fixed_t y, u8 op, int ii)
{
	(void)ii;
	//Draw character
	const CharFrame *cframe = &stat_act4_frame[this->stat_act4_frame];
	
	fixed_t ox = x;
	fixed_t oy = y;

	RECT src = {cframe->src[0], cframe->src[1], cframe->src[2], cframe->src[3]};
	int _dw = FIXED_MUL(FIXED_DEC(src.w,1), this->stat_act4_sx) >> FIXED_SHIFT;
	int _dh = FIXED_MUL(FIXED_DEC(src.h,1), this->stat_act4_sy) >> FIXED_SHIFT;
	int _ow = _dw, _oh = _dh;
	if (_dw > 640) { _dh = _dh * 640 / _dw; _dw = 640; }
	ox += (((fixed_t)(_ow - _dw) / 2) << FIXED_SHIFT);
	oy += (((fixed_t)(_oh - _dh) / 2) << FIXED_SHIFT);
	RECT_FIXED dst = {ox, oy, _dw << FIXED_SHIFT, _dh << FIXED_SHIFT};
	u8 _a = (u8)this->stat_act4_angle;
	if (_a)
		Stage_DrawTexRotate(&this->tex_stat_act4, &src, &dst, _a, dst.w >> 1, dst.h >> 1, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	else if (op >= 255)
		Stage_DrawTex(&this->tex_stat_act4, &src, &dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	else
		Stage_DrawTexOpacity(&this->tex_stat_act4, &src, &dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, op);
}

//Strike_Act4 animation and rects
static const CharFrame strike_act4_frame[] = {
	{0, {  0,  0,  184,  216}, { 2,  0}},
	{1, {  0,  0,  184,  216}, { 1,  0}},
	{2, {  0,  0,  180,  216}, { -4,  0}},
};

static const Animation strike_act4_anim[] = {
	{2, (const u8[]) {0, 1, 2, ASCR_LOOP}},
};

void Stars_Strike_Act4_SetFrame(void *user, u8 frame)
{
	Back_Stars *this = (Back_Stars*)user;
	
	//Check if this is a new frame
	if (frame != this->strike_act4_frame)
	{
		//Check if new art shall be loaded
		const CharFrame *cframe = &strike_act4_frame[this->strike_act4_frame = frame];
		if (cframe->tex != this->strike_act4_tex_id)
			Gfx_LoadTex(&this->tex_strike_act4, this->arc_strike_act4_ptr[this->strike_act4_tex_id = cframe->tex], 0);
	}
}

void Stars_Strike_Act4_Draw(Back_Stars *this, fixed_t x, fixed_t y, u8 op, int ii)
{
	(void)ii;
	//Draw character
	const CharFrame *cframe = &strike_act4_frame[this->strike_act4_frame];
	
	fixed_t ox = x - ((fixed_t)cframe->off[0] << FIXED_SHIFT);
	fixed_t oy = y - ((fixed_t)cframe->off[1] << FIXED_SHIFT);

	RECT src = {cframe->src[0], cframe->src[1], cframe->src[2], cframe->src[3]};
	int _dw = FIXED_MUL(FIXED_DEC(src.w,1), this->strike_act4_sx) >> FIXED_SHIFT;
	int _dh = FIXED_MUL(FIXED_DEC(src.h,1), this->strike_act4_sy) >> FIXED_SHIFT;
	int _ow = _dw, _oh = _dh;
	if (_dw > 640) { _dh = _dh * 640 / _dw; _dw = 640; }
	ox += (((fixed_t)(_ow - _dw) / 2) << FIXED_SHIFT);
	oy += (((fixed_t)(_oh - _dh) / 2) << FIXED_SHIFT);
	RECT_FIXED dst = {ox, oy, _dw << FIXED_SHIFT, _dh << FIXED_SHIFT};
	u8 _a = (u8)this->strike_act4_angle;
	if (_a)
		Stage_DrawTexRotate(&this->tex_strike_act4, &src, &dst, _a, dst.w >> 1, dst.h >> 1, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	else if (op >= 255)
		Stage_DrawTex(&this->tex_strike_act4, &src, &dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	else
		Stage_DrawTexOpacity(&this->tex_strike_act4, &src, &dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, op);
}

void Back_Stars_DrawBG(StageBack *back)
{
	Back_Stars *this = (Back_Stars*)back;
	
	fixed_t fx, fy;
	
	Stars_Pump(this);
	
	if (this->act == 1)
	{
		u8 _o = (u8)(this->op_act1_bg >> FIXED_SHIFT);
		if (this->vis_act1_bg && _o > 0)
		{
			RECT _src = {0, 0, 188, 73};
			fx = stage.camera.x * 4 / 5;
			fy = stage.camera.y * 4 / 5;
			RECT_FIXED _dst = {this->x_act1_bg - fx,
				this->y_act1_bg - fy,
				FIXED_DEC(188,1),
				FIXED_DEC(73,1)
			};
			if (_o >= 255)
				Stage_DrawTex(&this->tex_act1_bg, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
			else
				Stage_DrawTexOpacity(&this->tex_act1_bg, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, _o);
		}
	}
	if (this->act == 1)
	{
		u8 _o = (u8)(this->op_act1_floor >> FIXED_SHIFT);
		if (this->vis_act1_floor && _o > 0)
		{
			RECT _src = {0, 0, 244, 114};
			fx = stage.camera.x;
			fy = stage.camera.y;
			RECT_FIXED _dst = {this->x_act1_floor - fx,
				this->y_act1_floor - fy,
				FIXED_DEC(244,1),
				FIXED_DEC(114,1)
			};
			if (_o >= 255)
				Stage_DrawTex(&this->tex_act1_floor, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
			else
				Stage_DrawTexOpacity(&this->tex_act1_floor, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, _o);
		}
	}
	if (this->act == 1)
	{
		u8 _o = (u8)(this->op_act1_blend >> FIXED_SHIFT);
		if (this->vis_act1_blend && _o > 0)
		{
			RECT _src = {0, 0, 244, 98};
			RECT_FIXED _dst = {this->x_act1_blend - fx,
				this->y_act1_blend - fy,
				FIXED_DEC(244,1),
				FIXED_DEC(98,1)
			};
			if (_o >= 255)
				Stage_DrawTex(&this->tex_act1_blend, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
			else
				Stage_DrawTexOpacity(&this->tex_act1_blend, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, _o);
		}
	}
	if (this->act == 1)
	{
		u8 _o = (u8)(this->op_act1_sky >> FIXED_SHIFT);
		if (this->vis_act1_sky && _o > 0)
		{
			RECT _src = {0, 0, 244, 149};
			fx = stage.camera.x * 3 / 5;
			fy = stage.camera.y * 3 / 5;
			RECT_FIXED _dst = {this->x_act1_sky - fx,
				this->y_act1_sky - fy,
				FIXED_DEC(244,1),
				FIXED_DEC(149,1)
			};
			if (_o >= 255)
				Stage_DrawTex(&this->tex_act1_sky, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
			else
				Stage_DrawTexOpacity(&this->tex_act1_sky, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, _o);
		}
	}
	if (this->act == 1)
	{
		u8 _o = (u8)(this->op_act1_sl >> FIXED_SHIFT);
		if (this->vis_act1_sl && _o > 0)
		{
			RECT _src = {0, 0, 244, 120};
			fx = stage.camera.x * 4 / 5;
			fy = stage.camera.y * 4 / 5;
			RECT_FIXED _dst = {this->x_act1_sl - fx,
				this->y_act1_sl - fy,
				FIXED_DEC(244,1),
				FIXED_DEC(120,1)
			};
			if (_o >= 255)
				Stage_DrawTex(&this->tex_act1_sl, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
			else
				Stage_DrawTexOpacity(&this->tex_act1_sl, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, _o);
		}
	}
	if (this->act == 2)
	{
		u8 _o = (u8)(this->op_act2_blend >> FIXED_SHIFT);
		if (this->vis_act2_blend && _o > 0)
		{
			RECT _src = {0, 0, 144, 41};
			fx = stage.camera.x * 3 / 5;
			fy = stage.camera.y * 3 / 5;
			RECT_FIXED _dst = {this->x_act2_blend - fx,
				this->y_act2_blend - fy,
				FIXED_DEC(144,1),
				FIXED_DEC(41,1)
			};
			if (_o >= 255)
				Stage_DrawTex(&this->tex_act2_blend, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
			else
				Stage_DrawTexOpacity(&this->tex_act2_blend, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, _o);
		}
	}
	if (this->act == 2)
	{
		u8 _o = (u8)(this->op_act2_close >> FIXED_SHIFT);
		if (this->vis_act2_close && _o > 0)
		{
			RECT _src = {0, 0, 224, 76};
			fx = stage.camera.x * 4 / 5;
			fy = stage.camera.y * 4 / 5;
			RECT_FIXED _dst = {this->x_act2_close - fx,
				this->y_act2_close - fy,
				FIXED_DEC(224,1),
				FIXED_DEC(76,1)
			};
			if (_o >= 255)
				Stage_DrawTex(&this->tex_act2_close, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
			else
				Stage_DrawTexOpacity(&this->tex_act2_close, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, _o);
		}
	}
	if (this->act == 2)
	{
		u8 _o = (u8)(this->op_act2_far >> FIXED_SHIFT);
		if (this->vis_act2_far && _o > 0)
		{
			RECT _src = {0, 0, 188, 33};
			fx = stage.camera.x * 3 / 5;
			fy = stage.camera.y * 3 / 5;
			RECT_FIXED _dst = {this->x_act2_far - fx,
				this->y_act2_far - fy,
				FIXED_DEC(188,1),
				FIXED_DEC(33,1)
			};
			if (_o >= 255)
				Stage_DrawTex(&this->tex_act2_far, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
			else
				Stage_DrawTexOpacity(&this->tex_act2_far, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, _o);
		}
	}
	if (this->act == 2)
	{
		u8 _o = (u8)(this->op_act2_pipem >> FIXED_SHIFT);
		if (this->vis_act2_pipem && _o > 0)
		{
			RECT _src = {0, 0, 156, 56};
			fx = stage.camera.x * 7 / 10;
			fy = stage.camera.y * 7 / 10;
			RECT_FIXED _dst = {this->x_act2_pipem - fx,
				this->y_act2_pipem - fy,
				FIXED_DEC(156,1),
				FIXED_DEC(56,1)
			};
			if (_o >= 255)
				Stage_DrawTex(&this->tex_act2_pipem, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
			else
				Stage_DrawTexOpacity(&this->tex_act2_pipem, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, _o);
		}
	}
	if (this->act == 2)
	{
		u8 _o = (u8)(this->op_act2_pipelr >> FIXED_SHIFT);
		if (this->vis_act2_pipelr && _o > 0)
		{
			RECT _src = {0, 0, 48, 51};
			fx = stage.camera.x * 19 / 20;
			fy = stage.camera.y * 19 / 20;
			RECT_FIXED _dst = {this->x_act2_pipelr - fx,
				this->y_act2_pipelr - fy,
				FIXED_DEC(48,1),
				FIXED_DEC(51,1)
			};
			if (_o >= 255)
				Stage_DrawTex(&this->tex_act2_pipelr, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
			else
				Stage_DrawTexOpacity(&this->tex_act2_pipelr, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, _o);
		}
	}
	if (this->act == 2)
	{
		u8 _o = (u8)(this->op_act2_scroll >> FIXED_SHIFT);
		if (this->vis_act2_scroll && _o > 0)
		{
			RECT _src = {0, 0, 228, 108};
			fx = stage.camera.x;
			fy = stage.camera.y;
			RECT_FIXED _dst = {this->x_act2_scroll - fx,
				this->y_act2_scroll - fy,
				FIXED_DEC(228,1),
				FIXED_DEC(108,1)
			};
			if (_o >= 255)
				Stage_DrawTex(&this->tex_act2_scroll, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
			else
				Stage_DrawTexOpacity(&this->tex_act2_scroll, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, _o);
		}
	}
	if (this->act == 3)
	{
		u8 _o = (u8)(this->op_act3_pipe >> FIXED_SHIFT);
		if (this->vis_act3_pipe && _o > 0)
		{
			RECT _src = {0, 0, 132, 107};
			RECT_FIXED _dst = {this->x_act3_pipe - fx,
				this->y_act3_pipe - fy,
				FIXED_DEC(132,1),
				FIXED_DEC(107,1)
			};
			if (_o >= 255)
				Stage_DrawTex(&this->tex_act3_pipe, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
			else
				Stage_DrawTexOpacity(&this->tex_act3_pipe, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, _o);
		}
	}
	if (this->act == 3)
	{
		u8 _o = (u8)(this->op_act3_arm >> FIXED_SHIFT);
		if (this->vis_act3_arm && _o > 0)
		{
			RECT _src = {0, 0, 104, 166};
			fx = stage.camera.x * 4 / 5;
			fy = stage.camera.y * 4 / 5;
			RECT_FIXED _dst = {this->x_act3_arm - fx,
				this->y_act3_arm - fy,
				FIXED_DEC(104,1),
				FIXED_DEC(166,1)
			};
			if (_o >= 255)
				Stage_DrawTex(&this->tex_act3_arm, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
			else
				Stage_DrawTexOpacity(&this->tex_act3_arm, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, _o);
		}
	}
	if (this->act == 3)
	{
		u8 _o = (u8)(this->op_act3_spot >> FIXED_SHIFT);
		if (this->vis_act3_spot && _o > 0)
		{
			RECT _src = {0, 0, 176, 122};
			fx = stage.camera.x;
			fy = stage.camera.y;
			RECT_FIXED _dst = {this->x_act3_spot - fx,
				this->y_act3_spot - fy,
				FIXED_DEC(176,1),
				FIXED_DEC(122,1)
			};
			if (_o >= 255)
				Stage_DrawTex(&this->tex_act3_spot, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
			else
				Stage_DrawTexOpacity(&this->tex_act3_spot, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, _o);
		}
	}
	if (this->act == 4)
	{
		u8 _o = (u8)(this->op_act4_go >> FIXED_SHIFT);
		if (this->vis_act4_go && _o > 0)
		{
			RECT _src = {0, 0, 88, 9};
			RECT_FIXED _dst = {this->x_act4_go - fx,
				this->y_act4_go - fy,
				FIXED_DEC(88,1),
				FIXED_DEC(9,1)
			};
			if (_o >= 255)
				Stage_DrawTex(&this->tex_act4_go, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
			else
				Stage_DrawTexOpacity(&this->tex_act4_go, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, _o);
		}
	}
	if (this->act == 4)
	{
		u8 _o = (u8)(this->op_act4_pipe >> FIXED_SHIFT);
		if (this->vis_act4_pipe && _o > 0)
		{
			RECT _src = {0, 0, 60, 59};
			RECT_FIXED _dst = {this->x_act4_pipe - fx,
				this->y_act4_pipe - fy,
				FIXED_DEC(60,1),
				FIXED_DEC(59,1)
			};
			if (_o >= 255)
				Stage_DrawTex(&this->tex_act4_pipe, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
			else
				Stage_DrawTexOpacity(&this->tex_act4_pipe, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, _o);
		}
	}
	if (this->act == 4)
	{
		u8 _o = (u8)(this->op_act4_mem >> FIXED_SHIFT);
		if (this->vis_act4_mem && _o > 0)
		{
			RECT _src = {0, 0, 188, 142};
			fx = stage.camera.x * 11 / 10;
			fy = stage.camera.y * 11 / 10;
			RECT_FIXED _dst = {this->x_act4_mem - fx,
				this->y_act4_mem - fy,
				FIXED_DEC(188,1),
				FIXED_DEC(142,1)
			};
			if (_o >= 255)
				Stage_DrawTex(&this->tex_act4_mem, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
			else
				Stage_DrawTexOpacity(&this->tex_act4_mem, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, _o);
		}
	}
	if (this->act == 4)
	{
		u8 _o = (u8)(this->op_act4_exe >> FIXED_SHIFT);
		if (this->vis_act4_exe && _o > 0)
		{
			RECT _src = {0, 0, 188, 142};
			RECT_FIXED _dst = {this->x_act4_exe - fx,
				this->y_act4_exe - fy,
				FIXED_DEC(188,1),
				FIXED_DEC(142,1)
			};
			if (_o >= 255)
				Stage_DrawTex(&this->tex_act4_exe, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
			else
				Stage_DrawTexOpacity(&this->tex_act4_exe, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, _o);
		}
	}
	if (this->act == 4)
	{
		u8 _o = (u8)(this->op_act4_light >> FIXED_SHIFT);
		if (this->vis_act4_light && _o > 0)
		{
			RECT _src = {0, 0, 164, 91};
			fx = stage.camera.x;
			fy = stage.camera.y;
			RECT_FIXED _dst = {this->x_act4_light - fx,
				this->y_act4_light - fy,
				FIXED_DEC(164,1),
				FIXED_DEC(91,1)
			};
			if (_o >= 255)
				Stage_DrawTex(&this->tex_act4_light, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
			else
				Stage_DrawTexOpacity(&this->tex_act4_light, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, _o);
		}
	}
	if (this->act == 2)
	{
		u8 _o = (u8)(this->op_act2_act2_scroll1 >> FIXED_SHIFT);
		if (this->vis_act2_act2_scroll1 && _o > 0)
		{
			RECT _src = {0, 0, 2240, 1068};
			fx = stage.camera.x * 3 / 10;
			fy = stage.camera.y * 3 / 10;
			RECT_FIXED _dst = {this->x_act2_act2_scroll1 - fx,
				this->y_act2_act2_scroll1 - fy,
				FIXED_DEC(560,1),
				FIXED_DEC(267,1)
			};
			if (_o >= 255)
				Stage_DrawTex(&this->tex_act2_act2_scroll1, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
			else
				Stage_DrawTexOpacity(&this->tex_act2_act2_scroll1, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, _o);
		}
	}
	if (this->act == 1)
	{
		if (this->act2IntroGF_act1_ivis0)
		{
			u8 _o = (u8)(this->act2IntroGF_act1_iop0 >> FIXED_SHIFT);
			if (_o > 0)
			{
				Animatable_Animate(&this->act2IntroGF_act1_animatable, (void*)this, Stars_Act2introgf_Act1_SetFrame);
				fx = stage.camera.x * 1 / 5;
				fy = stage.camera.y * 1 / 5;
				Stars_Act2introgf_Act1_Draw(this, this->act2IntroGF_act1_ix0 - fx, this->act2IntroGF_act1_iy0 - fy, _o, 0);
			}
		}
	}
	if (this->act == 1)
	{
		if (this->act2IntroEyes_act1_ivis0)
		{
			u8 _o = (u8)(this->act2IntroEyes_act1_iop0 >> FIXED_SHIFT);
			if (_o > 0)
			{
				Animatable_Animate(&this->act2IntroEyes_act1_animatable, (void*)this, Stars_Act2introeyes_Act1_SetFrame);
				Stars_Act2introeyes_Act1_Draw(this, this->act2IntroEyes_act1_ix0 - fx, this->act2IntroEyes_act1_iy0 - fy, _o, 0);
			}
		}
	}
	if (this->act == 1)
	{
		if (this->stat_act1_ivis0)
		{
			u8 _o = (u8)(this->stat_act1_iop0 >> FIXED_SHIFT);
			if (_o > 0)
			{
				Animatable_Animate(&this->stat_act1_animatable, (void*)this, Stars_Stat_Act1_SetFrame);
				fx = stage.camera.x * 2 / 5;
				fy = stage.camera.y * 2 / 5;
				Stars_Stat_Act1_Draw(this, this->stat_act1_ix0 - fx, this->stat_act1_iy0 - fy, _o, 0);
			}
		}
	}
	if (this->act == 2)
	{
		if (this->stat_act2_ivis0)
		{
			u8 _o = (u8)(this->stat_act2_iop0 >> FIXED_SHIFT);
			if (_o > 0)
			{
				Animatable_Animate(&this->stat_act2_animatable, (void*)this, Stars_Stat_Act2_SetFrame);
				fx = stage.camera.x * 1 / 5;
				fy = stage.camera.y * 1 / 5;
				Stars_Stat_Act2_Draw(this, this->stat_act2_ix0 - fx, this->stat_act2_iy0 - fy, _o, 0);
			}
		}
	}
	if (this->act == 3)
	{
		if (this->body_act3_ivis0)
		{
			u8 _o = (u8)(this->body_act3_iop0 >> FIXED_SHIFT);
			if (_o > 0)
			{
				Animatable_Animate(&this->body_act3_animatable, (void*)this, Stars_Body_Act3_SetFrame);
				fx = stage.camera.x * 4 / 5;
				fy = stage.camera.y * 4 / 5;
				Stars_Body_Act3_Draw(this, this->body_act3_ix0 - fx, this->body_act3_iy0 - fy, _o, 0);
			}
		}
	}
	if (this->act == 3)
	{
		if (this->eyes_act3_ivis0)
		{
			u8 _o = (u8)(this->eyes_act3_iop0 >> FIXED_SHIFT);
			if (_o > 0)
			{
				Animatable_Animate(&this->eyes_act3_animatable, (void*)this, Stars_Eyes_Act3_SetFrame);
				Stars_Eyes_Act3_Draw(this, this->eyes_act3_ix0 - fx, this->eyes_act3_iy0 - fy, _o, 0);
			}
		}
	}
	if (this->act == 3)
	{
		if (this->headp1_act3_ivis0)
		{
			u8 _o = (u8)(this->headp1_act3_iop0 >> FIXED_SHIFT);
			if (_o > 0)
			{
				Animatable_Animate(&this->headp1_act3_animatable, (void*)this, Stars_Headp1_Act3_SetFrame);
				Stars_Headp1_Act3_Draw(this, this->headp1_act3_ix0 - fx, this->headp1_act3_iy0 - fy, _o, 0);
			}
		}
	}
	if (this->act == 3)
	{
		if (this->headp2_act3_ivis0)
		{
			u8 _o = (u8)(this->headp2_act3_iop0 >> FIXED_SHIFT);
			if (_o > 0)
			{
				Animatable_Animate(&this->headp2_act3_animatable, (void*)this, Stars_Headp2_Act3_SetFrame);
				Stars_Headp2_Act3_Draw(this, this->headp2_act3_ix0 - fx, this->headp2_act3_iy0 - fy, _o, 0);
			}
		}
	}
	if (this->act == 3)
	{
		if (this->hills_act3_ivis0)
		{
			u8 _o = (u8)(this->hills_act3_iop0 >> FIXED_SHIFT);
			if (_o > 0)
			{
				Animatable_Animate(&this->hills_act3_animatable, (void*)this, Stars_Hills_Act3_SetFrame);
				fx = stage.camera.x * 2 / 5;
				fy = stage.camera.y * 2 / 5;
				Stars_Hills_Act3_Draw(this, this->hills_act3_ix0 - fx, this->hills_act3_iy0 - fy, _o, 0);
			}
		}
	}
	if (this->act == 3)
	{
		if (this->stat_act3_ivis0)
		{
			u8 _o = (u8)(this->stat_act3_iop0 >> FIXED_SHIFT);
			if (_o > 0)
			{
				Animatable_Animate(&this->stat_act3_animatable, (void*)this, Stars_Stat_Act3_SetFrame);
				fx = stage.camera.x * 1 / 5;
				fy = stage.camera.y * 1 / 5;
				Stars_Stat_Act3_Draw(this, this->stat_act3_ix0 - fx, this->stat_act3_iy0 - fy, _o, 0);
			}
		}
	}
	if (this->act == 4)
	{
		if (this->dead_act4_ivis0)
		{
			u8 _o = (u8)(this->dead_act4_iop0 >> FIXED_SHIFT);
			if (_o > 0)
			{
				Animatable_Animate(&this->dead_act4_animatable, (void*)this, Stars_Dead_Act4_SetFrame);
				fx = stage.camera.x;
				fy = stage.camera.y;
				Stars_Dead_Act4_Draw(this, this->dead_act4_ix0 - fx, this->dead_act4_iy0 - fy, _o, 0);
			}
		}
	}
	if (this->act == 4)
	{
		if (this->obj_act4_ivis0)
		{
			u8 _o = (u8)(this->obj_act4_iop0 >> FIXED_SHIFT);
			if (_o > 0)
			{
				Animatable_Animate(&this->obj_act4_animatable, (void*)this, Stars_Obj_Act4_SetFrame);
				Stars_Obj_Act4_Draw(this, this->obj_act4_ix0 - fx, this->obj_act4_iy0 - fy, _o, 0);
			}
		}
	}
	if (this->act == 4)
	{
		if (this->rip_act4_ivis0)
		{
			u8 _o = (u8)(this->rip_act4_iop0 >> FIXED_SHIFT);
			if (_o > 0)
			{
				Animatable_Animate(&this->rip_act4_animatable, (void*)this, Stars_Rip_Act4_SetFrame);
				fx = stage.camera.x >> 1;
				fy = stage.camera.y >> 1;
				Stars_Rip_Act4_Draw(this, this->rip_act4_ix0 - fx, this->rip_act4_iy0 - fy, _o, 0);
			}
		}
	}
	if (this->act == 4)
	{
		if (this->stat_act4_ivis0)
		{
			u8 _o = (u8)(this->stat_act4_iop0 >> FIXED_SHIFT);
			if (_o > 0)
			{
				Animatable_Animate(&this->stat_act4_animatable, (void*)this, Stars_Stat_Act4_SetFrame);
				fx = stage.camera.x * 3 / 10;
				fy = stage.camera.y * 3 / 10;
				Stars_Stat_Act4_Draw(this, this->stat_act4_ix0 - fx, this->stat_act4_iy0 - fy, _o, 0);
			}
		}
	}
	if (this->act == 4)
	{
		if (this->strike_act4_ivis0)
		{
			u8 _o = (u8)(this->strike_act4_iop0 >> FIXED_SHIFT);
			if (_o > 0)
			{
				Animatable_Animate(&this->strike_act4_animatable, (void*)this, Stars_Strike_Act4_SetFrame);
				fx = stage.camera.x;
				fy = stage.camera.y;
				Stars_Strike_Act4_Draw(this, this->strike_act4_ix0 - fx, this->strike_act4_iy0 - fy, _o, 0);
			}
		}
	}
}

void Back_Stars_DrawMD(StageBack *back)
{
	(void)back;
}

void Back_Stars_DrawFG(StageBack *back)
{
	Back_Stars *this = (Back_Stars*)back;
	
	fixed_t fx, fy;
	
	if (this->act == 1)
	{
		u8 _o = (u8)(this->op_act1_fg >> FIXED_SHIFT);
		if (this->vis_act1_fg && _o > 0)
		{
			RECT _src = {0, 0, 244, 43};
			fx = stage.camera.x * 17 / 10;
			fy = stage.camera.y * 17 / 10;
			RECT_FIXED _dst = {this->x_act1_fg - fx,
				this->y_act1_fg - fy,
				FIXED_DEC(244,1),
				FIXED_DEC(43,1)
			};
			if (_o >= 255)
				Stage_DrawTex(&this->tex_act1_fg, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
			else
				Stage_DrawTexOpacity(&this->tex_act1_fg, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, _o);
		}
	}
}

void Back_Stars_DrawHUD(StageBack *back)
{
	Back_Stars *this = (Back_Stars*)back;
	
	fixed_t fx, fy;
	
	if (this->act == 1)
	{
		if (!this->hud_visible) {} else
		{
			u8 _o = (u8)((int)(this->op_act1_p1 >> FIXED_SHIFT) * (int)(this->hud_alpha >> FIXED_SHIFT) / 255);
			if (this->vis_act1_p1 && _o > 0)
			{
				RECT _src = {0, 0, 164, 91};
				fx = stage.camera.x;
				fy = stage.camera.y;
				RECT_FIXED _dst = {this->x_act1_p1 + this->hud_ox - fx,
					this->y_act1_p1 + this->hud_oy - fy,
					FIXED_DEC(164,1),
					FIXED_DEC(91,1)
				};
				if (_o >= 255)
					Stage_DrawTex(&this->tex_act1_p1, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
				else
					Stage_DrawTexOpacity(&this->tex_act1_p1, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, _o);
			}
		}
	}
	if (this->act == 2)
	{
		if (!this->hud_visible) {} else
		{
			u8 _o = (u8)((int)(this->op_act2_p2 >> FIXED_SHIFT) * (int)(this->hud_alpha >> FIXED_SHIFT) / 255);
			if (this->vis_act2_p2 && _o > 0)
			{
				RECT _src = {0, 0, 164, 91};
				RECT_FIXED _dst = {this->x_act2_p2 + this->hud_ox - fx,
					this->y_act2_p2 + this->hud_oy - fy,
					FIXED_DEC(164,1),
					FIXED_DEC(91,1)
				};
				if (_o >= 255)
					Stage_DrawTex(&this->tex_act2_p2, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
				else
					Stage_DrawTexOpacity(&this->tex_act2_p2, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, _o);
			}
		}
	}
	if (this->act == 3)
	{
		if (!this->hud_visible) {} else
		{
			u8 _o = (u8)((int)(this->op_act3_p3 >> FIXED_SHIFT) * (int)(this->hud_alpha >> FIXED_SHIFT) / 255);
			if (this->vis_act3_p3 && _o > 0)
			{
				RECT _src = {0, 0, 164, 91};
				RECT_FIXED _dst = {this->x_act3_p3 + this->hud_ox - fx,
					this->y_act3_p3 + this->hud_oy - fy,
					FIXED_DEC(164,1),
					FIXED_DEC(91,1)
				};
				if (_o >= 255)
					Stage_DrawTex(&this->tex_act3_p3, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
				else
					Stage_DrawTexOpacity(&this->tex_act3_p3, &_src, &_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, _o);
			}
		}
	}

	//Additional icons (hud1 art, bump-synced)
	if (this->icon_vis[0])
	{
		RECT _isrc0 = {72, 216, 36, 36};
		RECT_FIXED _idst0 = {this->icon_x[0] - FIXED_DEC(18,1),
			this->icon_y[0] - FIXED_DEC(18,1),
			FIXED_DEC(36,1),
			FIXED_DEC(36,1)};
		Stage_DrawTex(&stage.tex_hud1, &_isrc0, &_idst0, FIXED_MUL(stage.bump, stage.sbump), FIXED_DEC(100,100), stage.camera.hudangle);
	}
	if (this->icon_vis[1])
	{
		RECT _isrc1 = {108, 216, 36, 36};
		RECT_FIXED _idst1 = {this->icon_x[1] - FIXED_DEC(18,1),
			this->icon_y[1] - FIXED_DEC(18,1),
			FIXED_DEC(36,1),
			FIXED_DEC(36,1)};
		Stage_DrawTex(&stage.tex_hud1, &_isrc1, &_idst1, FIXED_MUL(stage.bump, stage.sbump), FIXED_DEC(100,100), stage.camera.hudangle);
	}
	if (this->icon_vis[2])
	{
		RECT _isrc2 = {0, 0, 32, 32};
		RECT_FIXED _idst2 = {this->icon_x[2] - FIXED_DEC(16,1),
			this->icon_y[2] - FIXED_DEC(16,1),
			FIXED_DEC(32,1),
			FIXED_DEC(32,1)};
		Stage_DrawTex(&stage.tex_hud1, &_isrc2, &_idst2, FIXED_MUL(stage.bump, stage.sbump), FIXED_DEC(100,100), stage.camera.hudangle);
	}
	if (this->icon_vis[3])
	{
		RECT _isrc3 = {0, 0, 32, 32};
		RECT_FIXED _idst3 = {this->icon_x[3] - FIXED_DEC(16,1),
			this->icon_y[3] - FIXED_DEC(16,1),
			FIXED_DEC(32,1),
			FIXED_DEC(32,1)};
		Stage_DrawTex(&stage.tex_hud1, &_isrc3, &_idst3, FIXED_MUL(stage.bump, stage.sbump), FIXED_DEC(100,100), stage.camera.hudangle);
	}
	if (this->icon_vis[4])
	{
		RECT _isrc4 = {0, 0, 32, 32};
		RECT_FIXED _idst4 = {this->icon_x[4] - FIXED_DEC(16,1),
			this->icon_y[4] - FIXED_DEC(16,1),
			FIXED_DEC(32,1),
			FIXED_DEC(32,1)};
		Stage_DrawTex(&stage.tex_hud1, &_isrc4, &_idst4, FIXED_MUL(stage.bump, stage.sbump), FIXED_DEC(100,100), stage.camera.hudangle);
	}

	//Overlays (fullscreen covers + flash)
	if (this->blackbar_a >= 128)
	{
		RECT _br = {0, 0, SCREEN_WIDTH, SCREEN_HEIGHT};
		Gfx_BlendRect(&_br, 0, 0, 0, 1);
	}
	if (this->whiteflash_a >= 128)
	{
		RECT _wr = {0, 0, SCREEN_WIDTH, SCREEN_HEIGHT};
		Gfx_BlendRect(&_wr, this->whiteflash_r, this->whiteflash_g, this->whiteflash_b, 1);
	}
	if (this->flash_a >= 128)
	{
		RECT _fr = {0, 0, SCREEN_WIDTH, SCREEN_HEIGHT};
		Gfx_BlendRect(&_fr, this->flash_r, this->flash_g, this->flash_b, 1);
	}
}

static void Stars_Pump(Back_Stars *this)
{
	if (stage.song_beat != this->beat_last)
	{
		this->beat_last = stage.song_beat;
		Stars_Beat(this, stage.song_beat);
	}
	int i;
	for (i = 0; i < 16; i++) {
		if (this->ev_tw[i].value_pointer == NULL) continue;
		Tween_Tick(&this->ev_tw[i]);
		if (this->ev_tw[i].elapsed_time >= this->ev_tw[i].duration && this->ev_then[i] >= 0 && !this->ev_done[i]) {
			this->ev_done[i] = 1;
			Stars_Action(this, this->ev_then[i]);
		}
	}
	for (i = 0; i < 4; i++) {
		if (!this->ev_tmon[i]) continue;
		this->ev_tm[i] -= timer_dt;
		if (this->ev_tm[i] <= 0) { this->ev_tmon[i] = 0; Stars_Action(this, this->ev_tmid[i]); }
	}
}

void Back_Stars_Event(StageBack *back, int v1, int v2)
{
	Back_Stars *this = (Back_Stars*)back;
	
	switch (v1)
	{
	case 1:
		switch (v2)
		{
		case 1:
		{
			this->hud_visible = 0;
			this->blackbar_a = FIXED_DEC(255,1);
			// asintro.str plays via engine songswap (Str_PlayFileEx), no sprite
			break;
		}
		case 2:
		{
			{
				this->flash_r = 255;
				this->flash_g = 0;
				this->flash_b = 0;
				this->flash_a = FIXED_DEC(255,1);
				Stars_Timer(this, FIXED_DEC(8,10), -1);
			}
			this->hud_visible = 1;
			this->blackbar_a = FIXED_DEC(0,1);
			this->vis_act1_p1 = 1;
			break;
		}
		break;
	}
	case 0:
		switch (v2)
		{
		case 0:
		{
			this->vis_act1_p1 = 0;
			this->act2IntroGF_act1_iop0 = FIXED_DEC(255,1);
			// play idle on unknown actor act2introgf_act1
			Stars_Tween(this, &this->act2IntroGF_act1_sx, FIXED_DEC(1,100), FIXED_DEC(3,1), EASING_QUAD_OUT, -1);
			Stars_Tween(this, &this->act2IntroGF_act1_sy, FIXED_DEC(1,100), FIXED_DEC(3,1), EASING_QUAD_OUT, -1);
			Stars_TweenRel(this, &this->act2IntroGF_act1_iy0, FIXED_DEC(-400,1), FIXED_DEC(3,1), EASING_QUAD_OUT, -1);
			Stars_Tween(this, &this->act2IntroGF_act1_angle, FIXED_DEC(5,1), FIXED_DEC(3,1), EASING_QUAD_OUT, -1);
			break;
		}
		case 1:
		{
			Stars_Tween(this, &this->act2IntroGF_act1_iop0, FIXED_DEC(0,1), FIXED_DEC(6,10), EASING_LINEAR, -1);
			break;
		}
		case 2:
		{
			this->act2IntroEyes_act1_iop0 = FIXED_DEC(255,1);
			// play idle on unknown actor act2introeyes_act1
			Stars_Tween(this, &this->act2IntroEyes_act1_sx, FIXED_DEC(18,10), FIXED_DEC(8,10), EASING_QUAD_IN, -1);
			Stars_Tween(this, &this->act2IntroEyes_act1_sy, FIXED_DEC(18,10), FIXED_DEC(8,10), EASING_QUAD_IN, -1);
			Stars_TweenRel(this, &this->act2IntroEyes_act1_ix0, FIXED_DEC(-185,1), FIXED_DEC(8,10), EASING_QUAD_IN, -1);
			Stars_Tween(this, &this->act2IntroEyes_act1_iy0, FIXED_DEC(120,1), FIXED_DEC(8,10), EASING_QUAD_OUT, -1);
			break;
		}
		case 3:
		{
			Stars_Tween(this, &this->blackbar_a, FIXED_DEC(0,1), FIXED_DEC(7,10), EASING_QUAD_OUT, -1);
			Stars_Tween(this, &this->act2IntroEyes_act1_iop0, FIXED_DEC(0,1), FIXED_DEC(2,10), EASING_QUAD_OUT, -1);
			Stars_Tween(this, &this->op_act2_p2, FIXED_DEC(178,1), FIXED_DEC(7,10), EASING_QUAD_OUT, -1);
			this->act2IntroEyes_act1_ivis0 = 0;
			this->act2IntroGF_act1_ivis0 = 0;
			this->hud_visible = 1;
			// setVar dadZoom 0.6, posValDad [520,350] (FNF camera vars)
			break;
		}
		break;
	}
	case 2:
		switch (v2)
		{
		case 0:
		{
			// titles: All-Stars (Act 2) / Sandi ft. iKenny
			this->blackbar_a = FIXED_DEC(255,1);
			this->hud_alpha = FIXED_DEC(0,1);
			if (CharMap_GetCharacterByName("omega") != NULL)
				Stage_QueueCharacterSwap(1, CharMap_GetCharacterByName("omega"));
			else
				Stage_QueueCharacterSwap(1, CharMap_GetCharacterByName(STARS_FALLBACK_CHAR)); // placeholder while the real character is missing
			if (CharMap_GetCharacterByName("bf_behind") != NULL)
				Stage_QueueCharacterSwap(0, CharMap_GetCharacterByName("bf_behind"));
			else
				Stage_QueueCharacterSwap(0, CharMap_GetCharacterByName(STARS_FALLBACK_CHAR)); // placeholder while the real character is missing
			// dad.x=320 y=-130 scroll 0.5; gf.visible=false; dadGroup reorder (engine chars)
			// act1Stage removed except fog/intro handling below
			this->stat_act1_ivis0 = 0;
			this->vis_act1_sky = 0;
			this->vis_act1_sl = 0;
			this->vis_act1_bg = 0;
			this->vis_act1_floor = 0;
			this->vis_act1_fg = 0;
			this->vis_act1_blend = 0;
			this->stat_act2_iop0 = FIXED_DEC(255,1);
			this->op_act2_act2_scroll1 = FIXED_DEC(255,1);
			this->op_act2_far = FIXED_DEC(255,1);
			this->op_act2_blend = FIXED_DEC(255,1);
			this->op_act2_pipem = FIXED_DEC(255,1);
			this->op_act2_close = FIXED_DEC(255,1);
			// TODO: set act2LPipe.op = 255 (unresolved)
			this->op_act2_pipelr = FIXED_DEC(255,1);
			// TODO: set act2YPipe.op = 255 (unresolved)
			// TODO: set act2BFPipe.op = 255 (unresolved)
			this->op_act2_p2 = FIXED_DEC(255,1);
			this->whiteflash_a = FIXED_DEC(0,1);
			break;
		}
		case 1:
		{
			// LG.alpha=1; posValGF (engine char LG)
			this->icon_vis[2] = 1;
			// TODO: tween act2LPipe.y (unresolved)
			// LG.y -800; act2Sky.velocity.x -> 10 (engine/char ops)
			break;
		}
		case 2:
		{
			// posValDad/bfZoom/dadZoom vars; w4r.alpha=1 (engine char)
			this->icon_vis[3] = 1;
			Stars_TweenRel(this, &this->y_act2_pipelr, FIXED_DEC(-800,1), FIXED_DEC(2,1), EASING_QUAD_OUT, -1);
			break;
		}
		case 3:
		{
			// y0sh.alpha=1 (engine char)
			this->icon_vis[4] = 1;
			// act2Sky.velocity.x -> -700 (scroll backdrop)
			// TODO: tween act2YPipe.y (unresolved)
			break;
		}
		case 4:
		{
			Stars_Tween(this, &this->blackbar_a, FIXED_DEC(255,1), FIXED_DEC(8,10), EASING_QUAD_IN_OUT, -1);
			Stars_Tween(this, &this->op_act2_p2, FIXED_DEC(0,1), FIXED_DEC(8,10), EASING_QUAD_IN_OUT, -1);
			Stars_Tween(this, &this->hud_alpha, FIXED_DEC(0,1), FIXED_DEC(36,10), EASING_QUAD_IN_OUT, -1);
			// camHUD angle -> 15 (no hud-rotate support)
			Stars_Tween(this, &this->hud_oy, FIXED_DEC(500,1), FIXED_DEC(36,10), EASING_QUAD_IN, -1);
			break;
		}
		case 5:
		{
			if (stage.opponent != NULL && stage.opponent->set_anim != NULL)
				stage.opponent->set_anim(stage.opponent, CharMap_GetAnimationByName("scream", ""));
			// camMove off (FNF var)
			Stars_Timer(this, FIXED_DEC(11,10), 0);
			Stars_Timer(this, FIXED_DEC(2,10), 1);
			Stars_Tween(this, &stage.camera.ty, FIXED_DEC(-470,1), FIXED_DEC(8,10), EASING_QUAD_OUT, -1);
			// camGame.zoom -> dadZoom+0.5 (unresolvable FNF var)
			break;
		}
		case 6:
		{
			// camMove off (FNF var)
			Stars_Tween(this, &stage.camera.ty, FIXED_DEC(130,1), FIXED_DEC(6,10), EASING_QUAD_OUT, -1);
			Stars_Tween(this, &stage.camera.zoom, FIXED_DEC(9,10), FIXED_DEC(6,10), EASING_QUAD_OUT, -1);
			break;
		}
		case 7:
		{
			// dad.visible=false (engine char)
			break;
		}
		case 8:
		{
			Stars_TweenRel(this, &this->x_act2_act2_scroll1, FIXED_DEC(-75,1), FIXED_DEC(35,100), EASING_QUAD_OUT, -1);
			if (stage.prefs.flash) {
				this->flash_r = 255;
				this->flash_g = 255;
				this->flash_b = 255;
				this->flash_a = FIXED_DEC(255,1);
				Stars_Timer(this, FIXED_DEC(35,100), -1);
			}
			break;
		}
		break;
	}
	case 3:
		switch (v2)
		{
		case 0:
		{
			// titles: All-Stars (Act 3); swaps bfASsad/gx; camera vars; dad/bf placement (engine)
			if (CharMap_GetCharacterByName("bfASsad") != NULL)
				Stage_QueueCharacterSwap(0, CharMap_GetCharacterByName("bfASsad"));
			else
				Stage_QueueCharacterSwap(0, CharMap_GetCharacterByName(STARS_FALLBACK_CHAR)); // placeholder while the real character is missing
			if (CharMap_GetCharacterByName("gx") != NULL)
				Stage_QueueCharacterSwap(1, CharMap_GetCharacterByName("gx"));
			else
				Stage_QueueCharacterSwap(1, CharMap_GetCharacterByName(STARS_FALLBACK_CHAR)); // placeholder while the real character is missing
			this->icon_vis[2] = 0;
			this->icon_vis[3] = 0;
			this->icon_vis[4] = 0;
			this->stat_act3_iop0 = FIXED_DEC(255,1);
			this->hills_act3_iop0 = FIXED_DEC(255,1);
			this->op_act3_arm = FIXED_DEC(255,1);
			this->body_act3_iop0 = FIXED_DEC(255,1);
			this->headp1_act3_iop0 = FIXED_DEC(255,1);
			this->eyes_act3_iop0 = FIXED_DEC(255,1);
			this->op_act3_pipe = FIXED_DEC(255,1);
			this->op_act3_spot = FIXED_DEC(178,1);
			this->stat_act2_iop0 = FIXED_DEC(0,1);
			this->op_act2_act2_scroll1 = FIXED_DEC(0,1);
			this->op_act2_far = FIXED_DEC(0,1);
			this->op_act2_blend = FIXED_DEC(0,1);
			this->op_act2_pipem = FIXED_DEC(0,1);
			this->op_act2_close = FIXED_DEC(0,1);
			// TODO: set act2LPipe.op = 0 (unresolved)
			this->op_act2_pipelr = FIXED_DEC(0,1);
			// TODO: set act2YPipe.op = 0 (unresolved)
			// TODO: set act2BFPipe.op = 0 (unresolved)
			this->op_act2_p2 = FIXED_DEC(0,1);
			// y0sh/LG/w4r/gf hidden (engine chars)
			if (stage.player != NULL && stage.player->set_anim != NULL)
				stage.player->set_anim(stage.player, CharMap_GetAnimationByName("cut", ""));
			this->op_act3_p3 = FIXED_DEC(0,1);
			Stars_Tween(this, &this->op_act3_p3, FIXED_DEC(178,1), FIXED_DEC(1,1), EASING_QUAD_IN, -1);
			Stars_Tween(this, &this->blackbar_a, FIXED_DEC(0,1), FIXED_DEC(1,1), EASING_QUAD_OUT, -1);
			Stars_Timer(this, FIXED_DEC(16,10), 2);
			Stars_Timer(this, FIXED_DEC(16,10), 3);
			Stars_Timer(this, FIXED_DEC(16,10), 4);
			break;
		}
		case 1:
		{
			// dad.y +900 (engine char)
			Stars_Tween(this, &this->op_act3_spot, FIXED_DEC(0,1), FIXED_DEC(32,10), EASING_QUAD_IN_OUT, -1);
			break;
		}
		case 2:
		{
			// posValDad/bfZoom vars reset (FNF vars)
			break;
		}
		case 3:
		{
			// play sing on unknown actor headp_act3
			break;
		}
		case 4:
		{
			this->headp1_act3_ivis0 = 0;
			this->headp2_act3_iop0 = FIXED_DEC(255,1);
			// play sing on unknown actor act3ultrahead2_act3
			Animatable_SetAnim(&this->body_act3_animatable, 1);
			// posVal/dadMove/bfMove/camMoveZoom vars (FNF vars)
			stage.camera.zoom = FIXED_DEC(5,10);
			Stars_Tween(this, &stage.camera.zoom, FIXED_DEC(5,10), FIXED_DEC(8,10), EASING_QUAD_IN_OUT, -1);
			// defaultCamZoom 0.5 (engine song var)
			break;
		}
		case 5:
		{
			// camHUD.angle = 0 (no hud-rotate support)
			this->hud_oy = FIXED_DEC(0,1);
			Stars_Tween(this, &this->hud_alpha, FIXED_DEC(255,1), FIXED_DEC(24,10), EASING_QUAD_IN_OUT, -1);
			break;
		}
		case 6:
		{
			this->eyes_act3_ivis0 = 0;
			break;
		}
		case 7:
		{
			// camMove off (FNF var)
			// play laugh on unknown actor act3ultrahead2_act3
			Stars_Tween(this, &this->hud_alpha, FIXED_DEC(0,1), FIXED_DEC(1,1), EASING_QUAD_IN_OUT, -1);
			Stars_Tween(this, &stage.camera.ty, FIXED_DEC(750,1), FIXED_DEC(16,10), EASING_QUAD_IN_OUT, 5);
			break;
		}
		break;
	}
	case 4:
		switch (v2)
		{
		case 0:
		{
			// titles: All-Stars (Act 4); camera vars (FNF vars)
			if (CharMap_GetCharacterByName("bf_ultrafinale") != NULL)
				Stage_QueueCharacterSwap(0, CharMap_GetCharacterByName("bf_ultrafinale"));
			else
				Stage_QueueCharacterSwap(0, CharMap_GetCharacterByName(STARS_FALLBACK_CHAR)); // placeholder while the real character is missing
			if (CharMap_GetCharacterByName("mario_ultra2") != NULL)
				Stage_QueueCharacterSwap(1, CharMap_GetCharacterByName("mario_ultra2"));
			else
				Stage_QueueCharacterSwap(1, CharMap_GetCharacterByName(STARS_FALLBACK_CHAR)); // placeholder while the real character is missing
			// dadGroup/boyfriendGroup shifts (engine chars)
			// act4Floaters spawner: random floating-objects drift x -> -450 (not auto-spawned; obj_act4 covers the art)
			this->stat_act3_ivis0 = 0;
			this->hills_act3_ivis0 = 0;
			this->vis_act3_arm = 0;
			this->body_act3_ivis0 = 0;
			this->headp1_act3_ivis0 = 0;
			this->eyes_act3_ivis0 = 0;
			this->vis_act3_pipe = 0;
			this->vis_act3_spot = 0;
			this->vis_act3_p3 = 0;
			this->stat_act4_iop0 = FIXED_DEC(255,1);
			this->rip_act4_iop0 = FIXED_DEC(255,1);
			this->op_act4_pipe = FIXED_DEC(255,1);
			// dad.visible=true (engine char); act4Intro inserted to draw order (drawn late-hud)
			break;
		}
		case 1:
		{
			// posValBF/bfZoom vars; uiGroup alpha (engine UI)
			Stars_Tween(this, &this->blackbar_a, FIXED_DEC(255,1), FIXED_DEC(16,10), EASING_QUAD_IN_OUT, -1);
			Stars_Tween(this, &stage.camera.tx, FIXED_DEC(720,1), FIXED_DEC(16,10), EASING_QUAD_IN_OUT, 8);
			Stars_Tween(this, &stage.camera.ty, FIXED_DEC(480,1), FIXED_DEC(16,10), EASING_QUAD_IN_OUT, -1);
			// camGame.zoom -> bfZoom (unresolvable FNF var)
			break;
		}
		case 2:
		{
			this->stat_act4_iop0 = FIXED_DEC(0,1);
			this->rip_act4_iop0 = FIXED_DEC(0,1);
			this->op_act4_pipe = FIXED_DEC(0,1);
			// TODO: set act4Pipe2.op = 255 (unresolved)
			this->op_act4_mem = FIXED_DEC(255,1);
			this->op_act4_exe = FIXED_DEC(255,1);
			this->op_act4_light = FIXED_DEC(64,1);
			// dad.visible=false (engine char); act4SpawnNum=1
			// floaters tint (no live floaters)
			if (CharMap_GetCharacterByName("bf_ultrafinale2") != NULL)
				Stage_QueueCharacterSwap(0, CharMap_GetCharacterByName("bf_ultrafinale2"));
			else
				Stage_QueueCharacterSwap(0, CharMap_GetCharacterByName(STARS_FALLBACK_CHAR)); // placeholder while the real character is missing
			// posValBF/bfZoom vars
			Stars_Tween(this, &this->blackbar_a, FIXED_DEC(0,1), FIXED_DEC(8,10), EASING_QUAD_IN_OUT, -1);
			// act4Spotlight inserted after boyfriendGroup (draw order note)
			break;
		}
		case 3:
		{
			// bfZoom var
			Stars_Tween(this, &this->op_act4_light, FIXED_DEC(255,1), FIXED_DEC(20,1), EASING_LINEAR, -1);
			Stars_TweenRel(this, &this->y_act4_mem, FIXED_DEC(-300,1), FIXED_DEC(9,1), EASING_LINEAR, -1);
			Stars_Tween(this, &this->op_act4_mem, FIXED_DEC(102,1), FIXED_DEC(45,10), EASING_QUAD_IN, 9);
			break;
		}
		case 4:
		{
			Stars_TweenRel(this, &this->y_act4_exe, FIXED_DEC(300,1), FIXED_DEC(9,1), EASING_LINEAR, -1);
			Stars_Tween(this, &this->op_act4_exe, FIXED_DEC(102,1), FIXED_DEC(45,10), EASING_QUAD_IN, 10);
			break;
		}
		case 5:
		{
			// camMoveZoom off (FNF var)
			Stars_Tween(this, &stage.camera.zoom, FIXED_DEC(5,10), FIXED_DEC(8,10), EASING_QUAD_IN_OUT, 11);
			break;
		}
		case 6:
		{
			// uiGroup alpha (engine UI); floaters tint (no live floaters)
			{
				this->flash_r = 255;
				this->flash_g = 255;
				this->flash_b = 255;
				this->flash_a = FIXED_DEC(255,1);
				Stars_Timer(this, FIXED_DEC(8,10), -1);
			}
			if (CharMap_GetCharacterByName("bf_ultrafinale3") != NULL)
				Stage_QueueCharacterSwap(0, CharMap_GetCharacterByName("bf_ultrafinale3"));
			else
				Stage_QueueCharacterSwap(0, CharMap_GetCharacterByName(STARS_FALLBACK_CHAR)); // placeholder while the real character is missing
			if (CharMap_GetCharacterByName("mario_ultra3") != NULL)
				Stage_QueueCharacterSwap(1, CharMap_GetCharacterByName("mario_ultra3"));
			else
				Stage_QueueCharacterSwap(1, CharMap_GetCharacterByName(STARS_FALLBACK_CHAR)); // placeholder while the real character is missing
			// defaultCamZoom 1.05 (engine song var)
			// boyfriendGroup/dadGroup shifts (engine chars)
			this->stat_act4_iop0 = FIXED_DEC(255,1);
			this->rip_act4_iop0 = FIXED_DEC(255,1);
			// TODO: set act4Pipe2.op = 255 (unresolved)
			this->op_act4_mem = FIXED_DEC(0,1);
			this->op_act4_exe = FIXED_DEC(0,1);
			this->vis_act4_pipe = 0;
			this->vis_act4_light = 0;
			this->rip_act4_ix0 += FIXED_DEC(300,1);
			this->rip_act4_iy0 += FIXED_DEC(75,1);
			this->stat_act4_ix0 += FIXED_DEC(150,1);
			this->stat_act4_iy0 += FIXED_DEC(75,1);
			// posVal snapshots (FNF vars)
			Stars_Tween(this, &stage.camera.tx, FIXED_DEC(720,1), FIXED_DEC(1,10), EASING_LINEAR, -1);
			Stars_Tween(this, &stage.camera.ty, FIXED_DEC(480,1), FIXED_DEC(1,10), EASING_LINEAR, -1);
			// act4Lightning inserted after boyfriendGroup (draw order note)
			break;
		}
		case 7:
		{
			{
				this->flash_r = 255;
				this->flash_g = 0;
				this->flash_b = 0;
				this->flash_a = FIXED_DEC(255,1);
				Stars_Timer(this, FIXED_DEC(1,1), -1);
			}
			this->whiteflash_a = FIXED_DEC(255,1);
			this->icon_vis[0] = 1;
			this->icon_vis[1] = 1;
			Animatable_SetAnim(&this->dead_act4_animatable, 0);
			this->dead_act4_iop0 = FIXED_DEC(255,1);
			this->op_act4_go = FIXED_DEC(0,1);
			this->hud_visible = 0;
			// camMove off; groups hidden (engine chars/layers)
			this->vis_act3_p3 = 0;
			this->strike_act4_ivis0 = 0;
			this->stat_act4_ivis0 = 0;
			this->rip_act4_ivis0 = 0;
			this->vis_act4_pipe = 0;
			// TODO: visible False on unknown target act4Pipe2
			this->vis_act4_mem = 0;
			this->vis_act4_exe = 0;
			this->vis_act4_light = 0;
			for (int _ti = 0; _ti < 4; _ti++) this->ev_tmon[_ti] = 0;
			// extraTimers cancelled
			// camMoveZoom/bfZoom/defaultCamZoom/camZooming vars
			stage.camera.zoom = FIXED_DEC(7,10);
			break;
		}
		case 8:
		{
			Stars_Tween(this, &stage.camera.zoom, FIXED_DEC(25,100), FIXED_DEC(72,10), EASING_QUAD_IN, -1);
			Stars_Tween(this, &this->dead_act4_iop0, FIXED_DEC(0,1), FIXED_DEC(48,10), EASING_QUAD_IN, -1);
			break;
		}
		case 9:
		{
			Stars_Tween(this, &this->op_act4_go, FIXED_DEC(255,1), FIXED_DEC(48,10), EASING_QUAD_IN_OUT, -1);
			break;
		}
		case 10:
		{
			Stars_Tween(this, &this->blackbar_a, FIXED_DEC(255,1), FIXED_DEC(48,10), EASING_QUAD_IN_OUT, -1);
			break;
		}
		case 11:
		{
			// act4SpawnNum=3 (spawner var)
			break;
		}
		case 12:
		{
			// act4SpawnNum=2 (spawner var)
			break;
		}
		case 13:
		{
			Stars_Tween(this, &stage.camera.zoom, FIXED_DEC(11,10), FIXED_DEC(8,10), EASING_QUAD_IN, -1);
			Stars_Tween(this, &stage.camera.tx, FIXED_DEC(1150,1), FIXED_DEC(8,10), EASING_QUAD_IN, 12);
			Stars_Tween(this, &stage.camera.ty, FIXED_DEC(475,1), FIXED_DEC(8,10), EASING_QUAD_IN, -1);
			break;
		}
		case 14:
		{
			if (stage.has_act4) Str_PlayFile(&stage.str_act4_lba);
			break;
		}
		case 15:
		{
			// posVal snapshots (FNF vars)
			stage.camera.tx = FIXED_DEC(570,1);
			stage.camera.ty = FIXED_DEC(440,1);
			// defaultCamZoom 1 (engine song var)
			// onSectionHit/opponentNoteHit lua calls
			Stars_Tween(this, &this->blackbar_a, FIXED_DEC(0,1), FIXED_DEC(7,10), EASING_QUAD_OUT, -1);
			Stars_Tween(this, &this->op_act3_p3, FIXED_DEC(178,1), FIXED_DEC(7,10), EASING_QUAD_OUT, -1);
			this->hud_alpha = FIXED_DEC(255,1);
			this->icon_vis[0] = 0;
			this->icon_vis[1] = 0;
			break;
		}
		break;
	}
		default:
			break;
	}
}

void Back_Stars_SetAct(StageBack *back, u8 act)
{
	Back_Stars *this = (Back_Stars*)back;
	if (this->act == act)
		return;
	Stars_UnloadArcForAct(this);
	this->act = act;
	Stars_LoadArcForAct(this, act);
}

static void Stars_Beat(Back_Stars *this, s64 beat)
{
	//fuckyoupysch dance() calls target engine characters (see stars.hx)
	if ((beat & 3) != 0)
		return;
	boolean musthit = 1;
	if (stage.cur_section != NULL)
		musthit = (stage.cur_section->flag & (SECTION_FLAG_OPPFOCUS | SECTION_FLAG_OPP2FOCUS)) == 0;
	if (musthit)
		Stars_Tween(this, &this->eyes_act3_ix0, FIXED_DEC(-175,10), FIXED_DEC(15,10), EASING_QUAD_IN_OUT, -1);
	else
		Stars_Tween(this, &this->eyes_act3_ix0, FIXED_DEC(-22,1), FIXED_DEC(15,10), EASING_QUAD_IN_OUT, -1);
	Stars_Tween(this, &this->headp1_act3_iy0, FIXED_DEC(-18,1), FIXED_DEC(1,10), EASING_QUAD_OUT, 13);
	Stars_Tween(this, &this->headp2_act3_iy0, FIXED_DEC(-295,10), FIXED_DEC(1,10), EASING_QUAD_OUT, 14);
	Stars_Tween(this, &this->eyes_act3_iy0, FIXED_DEC(135,10), FIXED_DEC(1,10), EASING_QUAD_OUT, 15);
	if (beat <= 810)
	{
		if (beat != 808)
			Animatable_SetAnim(&this->body_act3_animatable, 0);
	}
	else
	{
		if (beat <= 872)
			stage.camera.zoom += FIXED_DEC(5,1000);
			Animatable_SetAnim(&this->body_act3_animatable, 0);
	}
}

static void Stars_Action(Back_Stars *this, int id)
{
	switch (id)
	{
	case 0:
	{
		// camMove on (FNF var)
		break;
	}
	case 1:
	{
		// Screen Shake 0.8/0.01 (chart-driven)
		break;
	}
	case 2:
	{
		Stars_Tween(this, &stage.camera.tx, FIXED_DEC(-800,1), FIXED_DEC(32,10), EASING_QUAD_IN_OUT, -1);
		break;
	}
	case 3:
	{
		Stars_Tween(this, &stage.camera.ty, FIXED_DEC(400,1), FIXED_DEC(32,10), EASING_QUAD_IN_OUT, -1);
		break;
	}
	case 4:
	{
		Stars_Tween(this, &stage.camera.zoom, FIXED_DEC(6,10), FIXED_DEC(32,10), EASING_QUAD_OUT, -1);
		break;
	}
	case 5:
	{
		Stars_Tween(this, &this->op_act3_p3, FIXED_DEC(0,1), FIXED_DEC(35,100), EASING_QUAD_IN_OUT, 6);
		break;
	}
	case 6:
	{
		Stars_Tween(this, &stage.camera.zoom, FIXED_DEC(8,1), FIXED_DEC(35,100), EASING_QUAD_IN, 7);
		break;
	}
	case 7:
	{
		this->blackbar_a = FIXED_DEC(255,1);
		break;
	}
	case 8:
	{
		stage.camera.tx += FIXED_DEC(40,1);
		stage.camera.ty += FIXED_DEC(-250,1);
		break;
	}
	case 9:
	{
		Stars_Tween(this, &this->op_act4_mem, FIXED_DEC(0,1), FIXED_DEC(45,10), EASING_QUAD_OUT, -1);
		break;
	}
	case 10:
	{
		Stars_Tween(this, &this->op_act4_exe, FIXED_DEC(0,1), FIXED_DEC(45,10), EASING_QUAD_OUT, -1);
		break;
	}
	case 11:
	{
		// act4SpawnNum=4 (spawner var)
		Stars_Tween(this, &stage.camera.zoom, FIXED_DEC(12,10), FIXED_DEC(8,10), EASING_QUAD_IN, -1);
		break;
	}
	case 12:
	{
		stage.camera.tx = FIXED_DEC(1000,1);
		stage.camera.ty = FIXED_DEC(425,1);
		break;
	}
	case 13:
	{
		Stars_Tween(this, &this->headp1_act3_iy0, FIXED_DEC(-21,1), FIXED_DEC(4,10), EASING_QUAD_IN_OUT, -1);
		break;
	}
	case 14:
	{
		Stars_Tween(this, &this->headp2_act3_iy0, FIXED_DEC(-325,10), FIXED_DEC(4,10), EASING_QUAD_IN_OUT, -1);
		break;
	}
	case 15:
	{
		Stars_Tween(this, &this->eyes_act3_iy0, FIXED_DEC(105,10), FIXED_DEC(4,10), EASING_QUAD_IN_OUT, -1);
		break;
	}
	default:
		break;
	}
}

void Back_Stars_Free(StageBack *back)
{
	Back_Stars *this = (Back_Stars*)back;
	
	//Free the animated arcs for whichever act is currently loaded
	Stars_UnloadArcForAct(this);
	
	//Free structure
	Mem_Free(this);
}

StageBack *Back_Stars_New(void)
{
	//Allocate background structure
	Back_Stars *this = (Back_Stars*)Mem_Alloc(sizeof(Back_Stars));
	if (this == NULL)
		return NULL;
	
	this->act = 1;
	
	//Load act1 arcs (both static background and animated)
	Stars_LoadArcForAct(this, 1);
	this->vis_act1_bg = 1;
	this->op_act1_bg = FIXED_DEC(255,1);
	this->x_act1_bg = FIXED_DEC(5,10);
	this->y_act1_bg = FIXED_DEC(375,100);
	this->vis_act1_fg = 1;
	this->op_act1_fg = FIXED_DEC(255,1);
	this->x_act1_fg = FIXED_DEC(-253,1);
	this->y_act1_fg = FIXED_DEC(35425,100);
	this->vis_act1_floor = 1;
	this->op_act1_floor = FIXED_DEC(255,1);
	this->x_act1_floor = FIXED_DEC(-230,1);
	this->y_act1_floor = FIXED_DEC(8625,100);
	this->vis_act1_blend = 1;
	this->op_act1_blend = FIXED_DEC(255,1);
	this->x_act1_blend = FIXED_DEC(-230,1);
	this->y_act1_blend = FIXED_DEC(-91,1);
	this->vis_act1_sky = 1;
	this->op_act1_sky = FIXED_DEC(255,1);
	this->x_act1_sky = FIXED_DEC(-185,1);
	this->y_act1_sky = FIXED_DEC(-5775,100);
	this->vis_act1_sl = 1;
	this->op_act1_sl = FIXED_DEC(255,1);
	this->x_act1_sl = FIXED_DEC(-210,1);
	this->y_act1_sl = FIXED_DEC(605,10);
	this->vis_act2_blend = 1;
	this->op_act2_blend = FIXED_DEC(255,1);
	this->x_act2_blend = FIXED_DEC(-50,1);
	this->y_act2_blend = FIXED_DEC(15025,100);
	this->vis_act2_close = 1;
	this->op_act2_close = FIXED_DEC(255,1);
	this->x_act2_close = FIXED_DEC(-4175,100);
	this->y_act2_close = FIXED_DEC(13525,100);
	this->vis_act2_far = 1;
	this->op_act2_far = FIXED_DEC(255,1);
	this->x_act2_far = FIXED_DEC(55,10);
	this->y_act2_far = FIXED_DEC(11025,100);
	this->vis_act2_pipem = 1;
	this->op_act2_pipem = FIXED_DEC(255,1);
	this->x_act2_pipem = FIXED_DEC(3575,100);
	this->y_act2_pipem = FIXED_DEC(12075,100);
	this->vis_act2_pipelr = 1;
	this->op_act2_pipelr = FIXED_DEC(255,1);
	this->x_act2_pipelr = FIXED_DEC(2975,100);
	this->y_act2_pipelr = FIXED_DEC(287,1);
	this->vis_act2_scroll = 1;
	this->op_act2_scroll = FIXED_DEC(255,1);
	this->x_act2_scroll = FIXED_DEC(0,1);
	this->y_act2_scroll = FIXED_DEC(0,1);
	this->vis_act3_pipe = 1;
	this->op_act3_pipe = FIXED_DEC(255,1);
	this->x_act3_pipe = FIXED_DEC(115,10);
	this->y_act3_pipe = FIXED_DEC(605,10);
	this->vis_act3_arm = 1;
	this->op_act3_arm = FIXED_DEC(255,1);
	this->x_act3_arm = FIXED_DEC(-1175,10);
	this->y_act3_arm = FIXED_DEC(-775,10);
	this->vis_act3_spot = 1;
	this->op_act3_spot = FIXED_DEC(178,1);
	this->x_act3_spot = FIXED_DEC(-155,1);
	this->y_act3_spot = FIXED_DEC(-30,1);
	this->vis_act4_go = 1;
	this->op_act4_go = FIXED_DEC(0,1);
	this->x_act4_go = FIXED_DEC(-4325,100);
	this->y_act4_go = FIXED_DEC(-2,1);
	this->vis_act4_pipe = 0;
	this->op_act4_pipe = FIXED_DEC(255,1);
	this->x_act4_pipe = FIXED_DEC(89,1);
	this->y_act4_pipe = FIXED_DEC(62,1);
	this->vis_act4_mem = 1;
	this->op_act4_mem = FIXED_DEC(0,1);
	this->x_act4_mem = FIXED_DEC(-28,10);
	this->y_act4_mem = FIXED_DEC(31,1);
	this->vis_act4_exe = 1;
	this->op_act4_exe = FIXED_DEC(0,1);
	this->x_act4_exe = FIXED_DEC(1292,10);
	this->y_act4_exe = FIXED_DEC(1,1);
	this->vis_act4_light = 0;
	this->op_act4_light = FIXED_DEC(64,1);
	this->x_act4_light = FIXED_DEC(40,1);
	this->y_act4_light = FIXED_DEC(3,1);
	this->vis_act1_p1 = 0;
	this->op_act1_p1 = FIXED_DEC(255,1);
	this->x_act1_p1 = FIXED_DEC(0,1);
	this->y_act1_p1 = FIXED_DEC(0,1);
	this->vis_act2_p2 = 1;
	this->op_act2_p2 = FIXED_DEC(255,1);
	this->x_act2_p2 = FIXED_DEC(0,1);
	this->y_act2_p2 = FIXED_DEC(0,1);
	this->vis_act3_p3 = 0;
	this->op_act3_p3 = FIXED_DEC(0,1);
	this->x_act3_p3 = FIXED_DEC(0,1);
	this->y_act3_p3 = FIXED_DEC(0,1);
	this->vis_act2_act2_scroll1 = 1;
	this->op_act2_act2_scroll1 = FIXED_DEC(0,1);
	this->x_act2_act2_scroll1 = FIXED_DEC(-50,1);
	this->y_act2_act2_scroll1 = FIXED_DEC(-30,1);
	this->act2IntroGF_act1_sx = FIXED_DEC(4,1);
	this->act2IntroGF_act1_sy = FIXED_DEC(4,1);
	this->act2IntroGF_act1_angle = 0;
	this->act2IntroGF_act1_ix0 = FIXED_DEC(-2755,10);
	this->act2IntroGF_act1_iy0 = FIXED_DEC(-2625,10);
	this->act2IntroGF_act1_iop0 = FIXED_DEC(255,1);
	this->act2IntroGF_act1_ivis0 = 1;
	Animatable_Init(&this->act2IntroGF_act1_animatable, act2IntroGF_act1_anim);
	Animatable_SetAnim(&this->act2IntroGF_act1_animatable, 0);
	this->act2IntroGF_act1_frame = this->act2IntroGF_act1_tex_id = 0xFF;
	this->act2IntroEyes_act1_sx = FIXED_DEC(16,10);
	this->act2IntroEyes_act1_sy = FIXED_DEC(16,10);
	this->act2IntroEyes_act1_angle = 0;
	this->act2IntroEyes_act1_ix0 = FIXED_DEC(-347,1);
	this->act2IntroEyes_act1_iy0 = FIXED_DEC(-1395,10);
	this->act2IntroEyes_act1_iop0 = FIXED_DEC(255,1);
	this->act2IntroEyes_act1_ivis0 = 1;
	Animatable_Init(&this->act2IntroEyes_act1_animatable, act2IntroEyes_act1_anim);
	Animatable_SetAnim(&this->act2IntroEyes_act1_animatable, 0);
	this->act2IntroEyes_act1_frame = this->act2IntroEyes_act1_tex_id = 0xFF;
	this->stat_act1_sx = FIXED_DEC(8,1);
	this->stat_act1_sy = FIXED_DEC(8,1);
	this->stat_act1_angle = 0;
	this->stat_act1_ix0 = FIXED_DEC(-90,1);
	this->stat_act1_iy0 = FIXED_DEC(-86,1);
	this->stat_act1_iop0 = FIXED_DEC(255,1);
	this->stat_act1_ivis0 = 1;
	Animatable_Init(&this->stat_act1_animatable, stat_act1_anim);
	Animatable_SetAnim(&this->stat_act1_animatable, 0);
	this->stat_act1_frame = this->stat_act1_tex_id = 0xFF;
	this->stat_act2_sx = FIXED_DEC(35,10);
	this->stat_act2_sy = FIXED_DEC(35,10);
	this->stat_act2_angle = 0;
	this->stat_act2_ix0 = FIXED_DEC(-7,1);
	this->stat_act2_iy0 = FIXED_DEC(-36,1);
	this->stat_act2_iop0 = FIXED_DEC(255,1);
	this->stat_act2_ivis0 = 1;
	Animatable_Init(&this->stat_act2_animatable, stat_act2_anim);
	Animatable_SetAnim(&this->stat_act2_animatable, 0);
	this->stat_act2_frame = this->stat_act2_tex_id = 0xFF;
	this->body_act3_sx = FIXED_DEC(35,10);
	this->body_act3_sy = FIXED_DEC(35,10);
	this->body_act3_angle = 0;
	this->body_act3_ix0 = FIXED_DEC(-1185,10);
	this->body_act3_iy0 = FIXED_DEC(-5,1);
	this->body_act3_iop0 = FIXED_DEC(255,1);
	this->body_act3_ivis0 = 1;
	Animatable_Init(&this->body_act3_animatable, body_act3_anim);
	Animatable_SetAnim(&this->body_act3_animatable, 0);
	this->body_act3_frame = this->body_act3_tex_id = 0xFF;
	this->eyes_act3_sx = FIXED_DEC(25,10);
	this->eyes_act3_sy = FIXED_DEC(25,10);
	this->eyes_act3_angle = 0;
	this->eyes_act3_ix0 = FIXED_DEC(-175,10);
	this->eyes_act3_iy0 = FIXED_DEC(105,10);
	this->eyes_act3_iop0 = FIXED_DEC(255,1);
	this->eyes_act3_ivis0 = 0;
	Animatable_Init(&this->eyes_act3_animatable, eyes_act3_anim);
	Animatable_SetAnim(&this->eyes_act3_animatable, 0);
	this->eyes_act3_frame = this->eyes_act3_tex_id = 0xFF;
	this->headp1_act3_sx = FIXED_DEC(275,100);
	this->headp1_act3_sy = FIXED_DEC(275,100);
	this->headp1_act3_angle = 0;
	this->headp1_act3_ix0 = FIXED_DEC(-475,10);
	this->headp1_act3_iy0 = FIXED_DEC(-21,1);
	this->headp1_act3_iop0 = FIXED_DEC(255,1);
	this->headp1_act3_ivis0 = 0;
	Animatable_Init(&this->headp1_act3_animatable, headp1_act3_anim);
	Animatable_SetAnim(&this->headp1_act3_animatable, 0);
	this->headp1_act3_frame = this->headp1_act3_tex_id = 0xFF;
	this->headp2_act3_sx = FIXED_DEC(25,10);
	this->headp2_act3_sy = FIXED_DEC(25,10);
	this->headp2_act3_angle = 0;
	this->headp2_act3_ix0 = FIXED_DEC(-50,1);
	this->headp2_act3_iy0 = FIXED_DEC(-325,10);
	this->headp2_act3_iop0 = FIXED_DEC(255,1);
	this->headp2_act3_ivis0 = 1;
	Animatable_Init(&this->headp2_act3_animatable, headp2_act3_anim);
	Animatable_SetAnim(&this->headp2_act3_animatable, 0);
	this->headp2_act3_frame = this->headp2_act3_tex_id = 0xFF;
	this->hills_act3_sx = FIXED_DEC(52,10);
	this->hills_act3_sy = FIXED_DEC(52,10);
	this->hills_act3_angle = 0;
	this->hills_act3_ix0 = FIXED_DEC(-705,10);
	this->hills_act3_iy0 = FIXED_DEC(45,1);
	this->hills_act3_iop0 = FIXED_DEC(255,1);
	this->hills_act3_ivis0 = 1;
	Animatable_Init(&this->hills_act3_animatable, hills_act3_anim);
	Animatable_SetAnim(&this->hills_act3_animatable, 0);
	this->hills_act3_frame = this->hills_act3_tex_id = 0xFF;
	this->stat_act3_sx = FIXED_DEC(52,10);
	this->stat_act3_sy = FIXED_DEC(52,10);
	this->stat_act3_angle = 0;
	this->stat_act3_ix0 = FIXED_DEC(-1005,10);
	this->stat_act3_iy0 = FIXED_DEC(-28,1);
	this->stat_act3_iop0 = FIXED_DEC(255,1);
	this->stat_act3_ivis0 = 1;
	Animatable_Init(&this->stat_act3_animatable, stat_act3_anim);
	Animatable_SetAnim(&this->stat_act3_animatable, 0);
	this->stat_act3_frame = this->stat_act3_tex_id = 0xFF;
	this->dead_act4_sx = FIXED_DEC(2,1);
	this->dead_act4_sy = FIXED_DEC(2,1);
	this->dead_act4_angle = 0;
	this->dead_act4_ix0 = FIXED_DEC(34,1);
	this->dead_act4_iy0 = FIXED_DEC(-85,10);
	this->dead_act4_iop0 = FIXED_DEC(255,1);
	this->dead_act4_ivis0 = 1;
	Animatable_Init(&this->dead_act4_animatable, dead_act4_anim);
	Animatable_SetAnim(&this->dead_act4_animatable, 0);
	this->dead_act4_frame = this->dead_act4_tex_id = 0xFF;
	this->obj_act4_sx = FIXED_DEC(1,1);
	this->obj_act4_sy = FIXED_DEC(1,1);
	this->obj_act4_angle = 0;
	this->obj_act4_ix0 = FIXED_DEC(0,1);
	this->obj_act4_iy0 = FIXED_DEC(0,1);
	this->obj_act4_iop0 = FIXED_DEC(255,1);
	this->obj_act4_ivis0 = 1;
	Animatable_Init(&this->obj_act4_animatable, obj_act4_anim);
	Animatable_SetAnim(&this->obj_act4_animatable, 0);
	this->obj_act4_frame = this->obj_act4_tex_id = 0xFF;
	this->rip_act4_sx = FIXED_DEC(2,1);
	this->rip_act4_sy = FIXED_DEC(2,1);
	this->rip_act4_angle = 0;
	this->rip_act4_ix0 = FIXED_DEC(12,1);
	this->rip_act4_iy0 = FIXED_DEC(10,1);
	this->rip_act4_iop0 = FIXED_DEC(255,1);
	this->rip_act4_ivis0 = 1;
	Animatable_Init(&this->rip_act4_animatable, rip_act4_anim);
	Animatable_SetAnim(&this->rip_act4_animatable, 0);
	this->rip_act4_frame = this->rip_act4_tex_id = 0xFF;
	this->stat_act4_sx = FIXED_DEC(2,1);
	this->stat_act4_sy = FIXED_DEC(2,1);
	this->stat_act4_angle = 0;
	this->stat_act4_ix0 = FIXED_DEC(75,10);
	this->stat_act4_iy0 = FIXED_DEC(-225,10);
	this->stat_act4_iop0 = FIXED_DEC(255,1);
	this->stat_act4_ivis0 = 1;
	Animatable_Init(&this->stat_act4_animatable, stat_act4_anim);
	Animatable_SetAnim(&this->stat_act4_animatable, 0);
	this->stat_act4_frame = this->stat_act4_tex_id = 0xFF;
	this->strike_act4_sx = FIXED_DEC(1,1);
	this->strike_act4_sy = FIXED_DEC(1,1);
	this->strike_act4_angle = 0;
	this->strike_act4_ix0 = FIXED_DEC(55,1);
	this->strike_act4_iy0 = FIXED_DEC(4,1);
	this->strike_act4_iop0 = FIXED_DEC(255,1);
	this->strike_act4_ivis0 = 0;
	Animatable_Init(&this->strike_act4_animatable, strike_act4_anim);
	Animatable_SetAnim(&this->strike_act4_animatable, 0);
	this->strike_act4_frame = this->strike_act4_tex_id = 0xFF;
	this->hud_visible = 0;
	this->hud_alpha = FIXED_DEC(255,1);
	this->hud_ox = 0;
	this->hud_oy = 0;
	this->icon_vis[0] = 0;
	this->icon_x[0] = FIXED_DEC(48,1);
	this->icon_y[0] = FIXED_DEC(32,1);
	this->icon_vis[1] = 0;
	this->icon_x[1] = FIXED_DEC(88,1);
	this->icon_y[1] = FIXED_DEC(32,1);
	this->icon_vis[2] = 0;
	this->icon_x[2] = FIXED_DEC(272,1);
	this->icon_y[2] = FIXED_DEC(40,1);
	this->icon_vis[3] = 0;
	this->icon_x[3] = FIXED_DEC(272,1);
	this->icon_y[3] = FIXED_DEC(80,1);
	this->icon_vis[4] = 0;
	this->icon_x[4] = FIXED_DEC(272,1);
	this->icon_y[4] = FIXED_DEC(120,1);
	this->beat_last = -1;
	this->blackbar_a = FIXED_DEC(255,1);
	this->whiteflash_a = 0;
	this->whiteflash_r = 255;
	this->whiteflash_g = 255;
	this->whiteflash_b = 255;
	this->flash_a = 0;
	this->flash_r = 255;
	this->flash_g = 255;
	this->flash_b = 255;
	this->ev_tw[0].value_pointer = NULL;
	this->ev_tw[0].elapsed_time = 0;
	this->ev_tw[0].duration = FIXED_DEC(1,1);
	this->ev_then[0] = -1;
	this->ev_done[0] = 0;
	this->ev_tw[1].value_pointer = NULL;
	this->ev_tw[1].elapsed_time = 0;
	this->ev_tw[1].duration = FIXED_DEC(1,1);
	this->ev_then[1] = -1;
	this->ev_done[1] = 0;
	this->ev_tw[2].value_pointer = NULL;
	this->ev_tw[2].elapsed_time = 0;
	this->ev_tw[2].duration = FIXED_DEC(1,1);
	this->ev_then[2] = -1;
	this->ev_done[2] = 0;
	this->ev_tw[3].value_pointer = NULL;
	this->ev_tw[3].elapsed_time = 0;
	this->ev_tw[3].duration = FIXED_DEC(1,1);
	this->ev_then[3] = -1;
	this->ev_done[3] = 0;
	this->ev_tw[4].value_pointer = NULL;
	this->ev_tw[4].elapsed_time = 0;
	this->ev_tw[4].duration = FIXED_DEC(1,1);
	this->ev_then[4] = -1;
	this->ev_done[4] = 0;
	this->ev_tw[5].value_pointer = NULL;
	this->ev_tw[5].elapsed_time = 0;
	this->ev_tw[5].duration = FIXED_DEC(1,1);
	this->ev_then[5] = -1;
	this->ev_done[5] = 0;
	this->ev_tw[6].value_pointer = NULL;
	this->ev_tw[6].elapsed_time = 0;
	this->ev_tw[6].duration = FIXED_DEC(1,1);
	this->ev_then[6] = -1;
	this->ev_done[6] = 0;
	this->ev_tw[7].value_pointer = NULL;
	this->ev_tw[7].elapsed_time = 0;
	this->ev_tw[7].duration = FIXED_DEC(1,1);
	this->ev_then[7] = -1;
	this->ev_done[7] = 0;
	this->ev_tw[8].value_pointer = NULL;
	this->ev_tw[8].elapsed_time = 0;
	this->ev_tw[8].duration = FIXED_DEC(1,1);
	this->ev_then[8] = -1;
	this->ev_done[8] = 0;
	this->ev_tw[9].value_pointer = NULL;
	this->ev_tw[9].elapsed_time = 0;
	this->ev_tw[9].duration = FIXED_DEC(1,1);
	this->ev_then[9] = -1;
	this->ev_done[9] = 0;
	this->ev_tw[10].value_pointer = NULL;
	this->ev_tw[10].elapsed_time = 0;
	this->ev_tw[10].duration = FIXED_DEC(1,1);
	this->ev_then[10] = -1;
	this->ev_done[10] = 0;
	this->ev_tw[11].value_pointer = NULL;
	this->ev_tw[11].elapsed_time = 0;
	this->ev_tw[11].duration = FIXED_DEC(1,1);
	this->ev_then[11] = -1;
	this->ev_done[11] = 0;
	this->ev_tw[12].value_pointer = NULL;
	this->ev_tw[12].elapsed_time = 0;
	this->ev_tw[12].duration = FIXED_DEC(1,1);
	this->ev_then[12] = -1;
	this->ev_done[12] = 0;
	this->ev_tw[13].value_pointer = NULL;
	this->ev_tw[13].elapsed_time = 0;
	this->ev_tw[13].duration = FIXED_DEC(1,1);
	this->ev_then[13] = -1;
	this->ev_done[13] = 0;
	this->ev_tw[14].value_pointer = NULL;
	this->ev_tw[14].elapsed_time = 0;
	this->ev_tw[14].duration = FIXED_DEC(1,1);
	this->ev_then[14] = -1;
	this->ev_done[14] = 0;
	this->ev_tw[15].value_pointer = NULL;
	this->ev_tw[15].elapsed_time = 0;
	this->ev_tw[15].duration = FIXED_DEC(1,1);
	this->ev_then[15] = -1;
	this->ev_done[15] = 0;
	this->ev_tm[0] = 0;
	this->ev_tmon[0] = 0;
	this->ev_tmid[0] = -1;
	this->ev_tm[1] = 0;
	this->ev_tmon[1] = 0;
	this->ev_tmid[1] = -1;
	this->ev_tm[2] = 0;
	this->ev_tmon[2] = 0;
	this->ev_tmid[2] = -1;
	this->ev_tm[3] = 0;
	this->ev_tmon[3] = 0;
	this->ev_tmid[3] = -1;
	this->back.draw_bg = Back_Stars_DrawBG;
	this->back.draw_md = Back_Stars_DrawMD;
	this->back.draw_fg = Back_Stars_DrawFG;
	this->back.draw_hud = Back_Stars_DrawHUD;
	this->back.free = Back_Stars_Free;
	
	return (StageBack*)this;
}

