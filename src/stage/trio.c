/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#include "trio.h"

#include "../mem.h"
#include "../archive.h"

int swapfard;
int opacity;

//Trio background structure
typedef struct
{
	//Stage background base structure
	StageBack back;
	
	//Textures
	Gfx_Tex tex_back0; //Normal Background
	Gfx_Tex tex_back1; //Normal Forground Trees
	Gfx_Tex tex_back2; //Normal Backdrop
	Gfx_Tex tex_back3; //Xenophanes Backdrop
	Gfx_Tex tex_back4; //Xenophanes Forground Trees
	Gfx_Tex tex_back5; //Start Static
	Gfx_Tex tex_back6; //Xenophanes Background
	Gfx_Tex tex_back7; //Normal Background Flip
	Gfx_Tex tex_back8; //Normal Forground Trees Flip
	Gfx_Tex tex_back9; //Xenophanes Forground Trees Flip
	Gfx_Tex tex_back10; //Xenophanes Background Flip
} Back_Trio;

void Back_Trio_DrawFG(StageBack *back)
{
	Back_Trio *this = (Back_Trio*)back;
	
	fixed_t fx, fy;
	
	swapfard++;
	//Ramp 0 -> 255 fast enough to complete within the 16 song_step
	//static windows (resets to 0 at each window start below)
	opacity += 4;

	if (swapfard == 44)
	{
		swapfard = 0;
	}

	if (opacity > 255)
	{
		opacity = 255;
	}


	if (StageId_4_6)
	{	
		if (stage.song_step == 0)
			opacity = 0;
		if (stage.song_step == 1024)
			opacity = 0;
		if (stage.song_step == 1088)
			opacity = 0;
		if (stage.song_step == 1216)
			opacity = 0;
		if (stage.song_step == 1280)
			opacity = 0;
		if (stage.song_step == 2304)
			opacity = 0;
		if (stage.song_step == 2816)
			opacity = 0;
		if (stage.song_step == 4096)
			opacity = 0;
	}

	fx = stage.camera.x >> 4;
	fy = stage.camera.y >> 4;

	//Static-noise overlay backdrop. This replaces 45 copy-pasted switch
	//cases: swapfard ticks 0..43 show one of 9 85x85 tiles (5 ticks each;
	//cases 0-4 tile 1, ..., 40-44 tile 0), drawn during 8 song windows.
	//tile (frame + 1) % 9 reproduces that mapping exactly (the 3x3 tile
	//grid matches the old back0..back8 rects), including case 44.
	{
		RECT overlay_src;
		RECT_FIXED overlay_dst = {
			FIXED_DEC(-172 - SCREEN_WIDEOADD2,1) - fx,
			FIXED_DEC(-132,1) - fy,
			FIXED_DEC(400 + SCREEN_WIDEOADD,1),
			FIXED_DEC(300,1)
		};
		static const s16 overlay_win[8][2] = {
			{0, 16},
			{1024, 1040}, {1088, 1104}, {1216, 1232}, {1280, 1296},
			{2304, 2320}, {2816, 2832}, {4096, 4112}
		};
		int ov_frame, ov_tile, ov_i;
		if (stage.stage_id == StageId_4_6 && opacity != 0)
		{
			ov_frame = swapfard / 5;
			if (ov_frame > 8)
				ov_frame = 8;
			ov_tile = (ov_frame + 1) % 9;
			overlay_src.x = (s16)(ov_tile % 3 * 85);
			overlay_src.y = (s16)(ov_tile / 3 * 85);
			overlay_src.w = 85;
			overlay_src.h = 85;
			for (ov_i = 0; ov_i < 8; ov_i++)
			{
				if (stage.song_step >= overlay_win[ov_i][0] && stage.song_step <= overlay_win[ov_i][1])
					Stage_DrawTexAll(&this->tex_back5, &overlay_src, &overlay_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle, 0, 0x80, 0x80, 0x80, opacity, false, false, false, 0, 0);
			}
		}
	}
	
	fx = stage.camera.x;
	fy = stage.camera.y;

	//Draw normal foreground trees
	RECT normtrees_src = {0, 0, 256, 256};
	RECT_FIXED normtrees_dst = {
		FIXED_DEC(-275,1) - fx,
		FIXED_DEC(-200,1) - fy,
		FIXED_DEC(490,1),
		FIXED_DEC(380,1)
	};
	if (stage.stage_id == StageId_4_6 && stage.song_step >= -100 && stage.song_step <= 1040)
		Stage_DrawTex(&this->tex_back1, &normtrees_src, &normtrees_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	if (stage.stage_id == StageId_4_6 && stage.song_step >= 2832 && stage.song_step <= 4111)
		Stage_DrawTex(&this->tex_back1, &normtrees_src, &normtrees_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	
	RECT normtreesflip_src = {0, 0, 256, 256};
	RECT_FIXED normtreesflip_dst = {
		FIXED_DEC(-275,1) - fx,
		FIXED_DEC(-200,1) - fy,
		FIXED_DEC(490,1),
		FIXED_DEC(380,1)
	};
	
	if (stage.stage_id == StageId_4_6 && stage.song_step >= 1296 && stage.song_step <= 2320)
		Stage_DrawTex(&this->tex_back8, &normtreesflip_src, &normtreesflip_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	
	//Draw xenophanes foreground trees
	RECT xenotrees_src = {0, 0, 256, 256};
	RECT_FIXED xenotrees_dst = {
		FIXED_DEC(-275,1) - fx,
		FIXED_DEC(-200,1) - fy,
		FIXED_DEC(490,1),
		FIXED_DEC(380,1)
	};
	if (stage.stage_id == StageId_4_6 && stage.song_step >= 1040 && stage.song_step <= 1296)
		Stage_DrawTex(&this->tex_back4, &xenotrees_src, &xenotrees_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	if (stage.stage_id == StageId_4_6 && stage.song_step >= 4111 && stage.song_step <= 5250)
		Stage_DrawTex(&this->tex_back4, &xenotrees_src, &xenotrees_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	
	RECT xenotreesflip_src = {0, 0, 256, 256};
	RECT_FIXED xenotreesflip_dst = {
		FIXED_DEC(-275,1) - fx,
		FIXED_DEC(-200,1) - fy,
		FIXED_DEC(490,1),
		FIXED_DEC(380,1)
	};
	if (stage.stage_id == StageId_4_6 && stage.song_step >= 2320 && stage.song_step <= 2832)
		Stage_DrawTex(&this->tex_back9, &xenotreesflip_src, &xenotreesflip_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
}

//Trio background functions
void Back_Trio_DrawBG(StageBack *back)
{
	Back_Trio *this = (Back_Trio*)back;
	
	fixed_t fx, fy;
	fx = stage.camera.x;
	fy = stage.camera.y;
	
	//Draw background
	RECT normbg_src = {0, 0, 256, 256};
	RECT_FIXED normbg_dst = {
		FIXED_DEC(-275,1) - fx,
		FIXED_DEC(-200,1) - fy,
		FIXED_DEC(490,1),
		FIXED_DEC(380,1)
	};
	if (stage.stage_id == StageId_4_6 && stage.song_step >= -100 && stage.song_step <= 1040)
		Stage_DrawTex(&this->tex_back0, &normbg_src, &normbg_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	if (stage.stage_id == StageId_4_6 && stage.song_step >= 2832 && stage.song_step <= 4111)
		Stage_DrawTex(&this->tex_back0, &normbg_src, &normbg_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	
	RECT normbgflip_src = {0, 0, 256, 256};
	RECT_FIXED normbgflip_dst = {
		FIXED_DEC(-275,1) - fx,
		FIXED_DEC(-200,1) - fy,
		FIXED_DEC(490,1),
		FIXED_DEC(380,1)
	};
	if (stage.stage_id == StageId_4_6 && stage.song_step >= 1296 && stage.song_step <= 2320)
		Stage_DrawTex(&this->tex_back7, &normbgflip_src, &normbgflip_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	
	//Draw xenophanes background
	RECT xenobg_src = {0, 0, 256, 256};
	RECT_FIXED xenobg_dst = {
		FIXED_DEC(-275,1) - fx,
		FIXED_DEC(-200,1) - fy,
		FIXED_DEC(490,1),
		FIXED_DEC(380,1)
	};
	if (stage.stage_id == StageId_4_6 && stage.song_step >= 1040 && stage.song_step <= 1296)
		Stage_DrawTex(&this->tex_back6, &xenobg_src, &xenobg_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	if (stage.stage_id == StageId_4_6 && stage.song_step >= 4111 && stage.song_step <= 5250)
		Stage_DrawTex(&this->tex_back6, &xenobg_src, &xenobg_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	
	RECT xenobgflip_src = {0, 0, 256, 256};
	RECT_FIXED xenobgflip_dst = {
		FIXED_DEC(-275,1) - fx,
		FIXED_DEC(-200,1) - fy,
		FIXED_DEC(490,1),
		FIXED_DEC(380,1)
	};
	if (stage.stage_id == StageId_4_6 && stage.song_step >= 2320 && stage.song_step <= 2832)
		Stage_DrawTex(&this->tex_back10, &xenobgflip_src, &xenobgflip_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);	
	
	//Draw backdrop
	RECT backdrop_src = {0, 0, 256, 256};
	RECT_FIXED backdrop_dst = {
		FIXED_DEC(-275,1) - fx,
		FIXED_DEC(-200,1) - fy,
		FIXED_DEC(490,1),
		FIXED_DEC(380,1)
	};
	if (stage.stage_id == StageId_4_6 && stage.song_step >= -100 && stage.song_step <= 1040)
		Stage_DrawTex(&this->tex_back2, &backdrop_src, &backdrop_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	if (stage.stage_id == StageId_4_6 && stage.song_step >= 1296 && stage.song_step <= 2320)
		Stage_DrawTex(&this->tex_back2, &backdrop_src, &backdrop_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	if (stage.stage_id == StageId_4_6 && stage.song_step >= 2832 && stage.song_step <= 4111)
		Stage_DrawTex(&this->tex_back2, &backdrop_src, &backdrop_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);

	//Draw xenophanes backdrop
	//Static-noise overlay, table-driven like DrawFG (cases 0-4 tile 1,
	//..., 40-44 tile 0 over 3 song windows; same 3x3 tile grid).
	{
		RECT overlay_src;
		RECT_FIXED overlay_dst = {
			FIXED_DEC(-275,1) - fx,
			FIXED_DEC(-200,1) - fy,
			FIXED_DEC(490,1),
			FIXED_DEC(380,1)
		};
		static const s16 overlay_win[3][2] = {
			{1040, 1296}, {2320, 2832}, {4111, 5250}
		};
		int ov_frame, ov_tile, ov_i;
		if (stage.stage_id == StageId_4_6)
		{
			ov_frame = swapfard / 5;
			if (ov_frame > 8)
				ov_frame = 8;
			ov_tile = (ov_frame + 1) % 9;
			overlay_src.x = (s16)(ov_tile % 3 * 85);
			overlay_src.y = (s16)(ov_tile / 3 * 85);
			overlay_src.w = 85;
			overlay_src.h = 85;
			for (ov_i = 0; ov_i < 3; ov_i++)
			{
				if (stage.song_step >= overlay_win[ov_i][0] && stage.song_step <= overlay_win[ov_i][1])
					Stage_DrawTex(&this->tex_back3, &overlay_src, &overlay_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
			}
		}
	}
}

void Back_Trio_Free(StageBack *back)
{
	Back_Trio *this = (Back_Trio*)back;
	
	//Free structure
	Mem_Free(this);
}

StageBack *Back_Trio_New(void)
{
	//Allocate background structure
	Back_Trio *this = (Back_Trio*)Mem_Alloc(sizeof(Back_Trio));
	if (this == NULL)
		return NULL;

	//Set background functions
	this->back.draw_hud = NULL;
	this->back.draw_fg = Back_Trio_DrawFG;
	this->back.draw_md = NULL;
	this->back.draw_bg = Back_Trio_DrawBG;
	this->back.free = Back_Trio_Free;
	
	//Load background textures
	IO_Data arc_back = IO_Read("\\STAGES\\TRIO\\BACK.ARC;1");
	Gfx_LoadTex(&this->tex_back0, Archive_Find(arc_back, "back0.tim"), 0);
	Gfx_LoadTex(&this->tex_back1, Archive_Find(arc_back, "back1.tim"), 0);
	Gfx_LoadTex(&this->tex_back2, Archive_Find(arc_back, "back2.tim"), 0);
	Gfx_LoadTex(&this->tex_back3, Archive_Find(arc_back, "back3.tim"), 0);
	Gfx_LoadTex(&this->tex_back4, Archive_Find(arc_back, "back4.tim"), 0);
	Gfx_LoadTex(&this->tex_back5, Archive_Find(arc_back, "back5.tim"), 0);
	Gfx_LoadTex(&this->tex_back6, Archive_Find(arc_back, "back6.tim"), 0);
	Gfx_LoadTex(&this->tex_back7, Archive_Find(arc_back, "back7.tim"), 0);
	Gfx_LoadTex(&this->tex_back8, Archive_Find(arc_back, "back8.tim"), 0);
	Gfx_LoadTex(&this->tex_back9, Archive_Find(arc_back, "back9.tim"), 0);
	Gfx_LoadTex(&this->tex_back10, Archive_Find(arc_back, "back10.tim"), 0);
	Mem_Free(arc_back);
	
	return (StageBack*)this;
}

