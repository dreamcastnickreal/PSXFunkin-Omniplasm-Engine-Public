#include "hill.h"

#include <stdio.h>

#include "../archive.h"
#include "../mem.h"
#include "../stage.h"
#include "../random.h"
#include "../timer.h"
#include "../animation.h"

#define JUMP_FRAME_COUNT 27
#define JUMP_FRAME_W 160
#define JUMP_FRAME_H 90

//Hill background structure
typedef struct
{
	//Stage background base structure
	StageBack back;

	//Textures
	Gfx_Tex tex_back0; //Main BG
	Gfx_Tex tex_back1; //Tails
	Gfx_Tex tex_back2; //Javier BG
	Gfx_Tex tex_back3; //Javier Tails

	//Jump animatable (27 frames, similar to kitchen.c handa)
	IO_Data arc_jump, jump_ptr[JUMP_FRAME_COUNT];
	Gfx_Tex tex_jump;
	u8 jump_frame, jump_tex_id;
	Animatable jump_animatable;
	boolean jump_active;
	fixed_t fade, fadespd;
} Back_Hill;

static const CharFrame jump_frame[JUMP_FRAME_COUNT] = {
  { 0, {0,0,JUMP_FRAME_W,JUMP_FRAME_H}, {0,0}}, //0 jump0
  { 1, {0,0,JUMP_FRAME_W,JUMP_FRAME_H}, {0,0}}, //1 jump1
  { 2, {0,0,JUMP_FRAME_W,JUMP_FRAME_H}, {0,0}}, //2 jump2
  { 3, {0,0,JUMP_FRAME_W,JUMP_FRAME_H}, {0,0}}, //3 jump3
  { 4, {0,0,JUMP_FRAME_W,JUMP_FRAME_H}, {0,0}}, //4 jump4
  { 5, {0,0,JUMP_FRAME_W,JUMP_FRAME_H}, {0,0}}, //5 jump5
  { 6, {0,0,JUMP_FRAME_W,JUMP_FRAME_H}, {0,0}}, //6 jump6
  { 7, {0,0,JUMP_FRAME_W,JUMP_FRAME_H}, {0,0}}, //7 jump7
  { 8, {0,0,JUMP_FRAME_W,JUMP_FRAME_H}, {0,0}}, //8 jump8
  { 9, {0,0,JUMP_FRAME_W,JUMP_FRAME_H}, {0,0}}, //9 jump9
  {10, {0,0,JUMP_FRAME_W,JUMP_FRAME_H}, {0,0}}, //10 jump10
  {11, {0,0,JUMP_FRAME_W,JUMP_FRAME_H}, {0,0}}, //11 jump11
  {12, {0,0,JUMP_FRAME_W,JUMP_FRAME_H}, {0,0}}, //12 jump12
  {13, {0,0,JUMP_FRAME_W,JUMP_FRAME_H}, {0,0}}, //13 jump13
  {14, {0,0,JUMP_FRAME_W,JUMP_FRAME_H}, {0,0}}, //14 jump14
  {15, {0,0,JUMP_FRAME_W,JUMP_FRAME_H}, {0,0}}, //15 jump15
  {16, {0,0,JUMP_FRAME_W,JUMP_FRAME_H}, {0,0}}, //16 jump16
  {17, {0,0,JUMP_FRAME_W,JUMP_FRAME_H}, {0,0}}, //17 jump17
  {18, {0,0,JUMP_FRAME_W,JUMP_FRAME_H}, {0,0}}, //18 jump18
  {19, {0,0,JUMP_FRAME_W,JUMP_FRAME_H}, {0,0}}, //19 jump19
  {20, {0,0,JUMP_FRAME_W,JUMP_FRAME_H}, {0,0}}, //20 jump20
  {21, {0,0,JUMP_FRAME_W,JUMP_FRAME_H}, {0,0}}, //21 jump21
  {22, {0,0,JUMP_FRAME_W,JUMP_FRAME_H}, {0,0}}, //22 jump22
  {23, {0,0,JUMP_FRAME_W,JUMP_FRAME_H}, {0,0}}, //23 jump23
  {24, {0,0,JUMP_FRAME_W,JUMP_FRAME_H}, {0,0}}, //24 jump24
  {25, {0,0,JUMP_FRAME_W,JUMP_FRAME_H}, {0,0}}, //25 jump25
  {26, {0,0,JUMP_FRAME_W,JUMP_FRAME_H}, {0,0}}, //26 jump26
};

static const Animation jump_anim[1] = {
	{1, (const u8[]) {0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26, ASCR_BACK, 0}},
};

void Hill_Jump_SetFrame(void* user, u8 frame)
{
	Back_Hill* this = (Back_Hill*)user;

	//Check if this is a new frame
	if (frame != this->jump_frame)
	{
		//Check if new art shall be loaded
		const CharFrame* cframe = &jump_frame[this->jump_frame = frame];
		if (cframe->tex != this->jump_tex_id)
			Gfx_LoadTex(&this->tex_jump, this->jump_ptr[this->jump_tex_id = cframe->tex], 0);
	}
}

void Hill_Jump_Draw(Back_Hill* this, fixed_t x, fixed_t y)
{
	//Draw jump animation, centered exactly at the center of the 320x240 screen
	const CharFrame* cframe = &jump_frame[this->jump_frame];

	RECT src = { cframe->src[0], cframe->src[1], cframe->src[2], cframe->src[3] };

	// Sprite size (including any added extent); Stage_DrawTex adds
	// SCREEN_WIDTH2 (160) / SCREEN_HEIGHT2 (120) internally, so offset by
	// -half size + caller offset to land the sprite's center on screen center.
	fixed_t wz = (src.w << FIXED_SHIFT) + FIXED_DEC(320, 1);
	fixed_t hz = (src.h << FIXED_SHIFT) + FIXED_DEC(180, 1);
	RECT_FIXED dst = { x - (wz / 2), y - (hz / 2), wz, hz };

	Stage_DrawTex(&this->tex_jump, &src, &dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
}

//Hill background functions
void Back_Hill_DrawHUD(StageBack *back)
{
	Back_Hill *this = (Back_Hill*)back;

	//Play + draw jump only at 888->898 and 2332->2342; undraw otherwise
	if (stage.stage_id == StageId_5_3)
	{
		s64 step = stage.song_step;
		boolean jump_now = (step >= 888 && step <= 898) || (step >= 2336 && step <= 2356);

		if (jump_now && !this->jump_active)
		{
			//Rising edge: start the animation from the first frame
			Animatable_SetAnim(&this->jump_animatable, 0);
		}
		this->jump_active = jump_now;

		if (jump_now)
		{
			Animatable_Animate(&this->jump_animatable, (void*)this, Hill_Jump_SetFrame);
			// Positioned at exactly the center of the 320x240 screen
			Hill_Jump_Draw(this, FIXED_DEC(0,1), FIXED_DEC(0,1));
		}
	}
	//else: undrawn (nothing drawn this frame)
	if (stage.stage_id == StageId_5_3)
	{
		if (stage.song_step >= 248 && stage.song_step <= 256)
		{
			this->fade = FIXED_DEC(255,1);
			this->fadespd = FIXED_DEC(1024,1);
		}
	}
    if (this->fade > 0)
    {
        RECT flash = {0, 0, SCREEN_WIDTH, SCREEN_HEIGHT};
        u8 flash_col = this->fade >> FIXED_SHIFT;
        Gfx_BlendRect(&flash, flash_col, flash_col, flash_col, 2);
        if (!stage.paused)
            this->fade -= FIXED_MUL(this->fadespd, timer_dt);
    }
}	
	
//Hill background functions
void Back_Hill_DrawBG(StageBack *back)
{
	Back_Hill *this = (Back_Hill*)back;
	
	fixed_t fx, fy;
	
	//Draw curtains
	fx = stage.camera.x;
	fy = stage.camera.y;
	
	RECT tails_src = {0, 0, 72, 208};
	RECT_FIXED tails_dst = {
		FIXED_DEC(-260,1) - fx,
		FIXED_DEC(-120,1) - fy,
		FIXED_DEC(72,1),
		FIXED_DEC(208,1)
	};
	
	RECT javtails_src = {0, 0, 72, 208};
	RECT_FIXED javtails_dst = {
		FIXED_DEC(-260,1) - fx,
		FIXED_DEC(-120,1) - fy,
		FIXED_DEC(72,1),
		FIXED_DEC(208,1)
	};
	
	if (stage.stage_id == StageId_5_3)
	{
		if (stage.song_step >= -64 && stage.song_step <= 512)
		{
			Stage_DrawTex(&this->tex_back1, &tails_src, &tails_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
		}
		else if (stage.song_step >= 512)
		{
			Stage_DrawTex(&this->tex_back3, &javtails_src, &javtails_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
		}
	}
	else
	{
		Stage_DrawTex(&this->tex_back1, &tails_src, &tails_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	}
	
	//Draw stage
	fx = stage.camera.x;
	fy = stage.camera.y;
	
	RECT ground_src = {0, 0, 256, 59};
	RECT_FIXED ground_dst = {
		FIXED_DEC(-255,1) - FIXED_DEC(SCREEN_WIDEOADD,2) - fx,
		FIXED_DEC(50,1) - fy,
		FIXED_DEC(428,1) + FIXED_DEC(SCREEN_WIDEOADD,1),
		FIXED_DEC(106,1)
	};
	RECT javground_src = {0, 0, 256, 59};
	RECT_FIXED javground_dst = {
		FIXED_DEC(-255,1) - FIXED_DEC(SCREEN_WIDEOADD,2) - fx,
		FIXED_DEC(50,1) - fy,
		FIXED_DEC(428,1) + FIXED_DEC(SCREEN_WIDEOADD,1),
		FIXED_DEC(106,1)
	};
	
	if (stage.stage_id == StageId_5_3)
	{
		if (stage.song_step >= -64 && stage.song_step <= 512)
		{
			Stage_DrawTex(&this->tex_back0, &ground_src, &ground_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
		}
		else if (stage.song_step >= 512)
		{
			Stage_DrawTex(&this->tex_back2, &javground_src, &javground_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
		}
	}
	else
	{
		Stage_DrawTex(&this->tex_back0, &ground_src, &ground_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	}
	
	//Draw back
	fx = stage.camera.x * 2 / 3;
	fy = stage.camera.y * 2 / 3;
	
	RECT sky_src = {0, 59, 256, 197};
	RECT_FIXED sky_dst = {
		FIXED_DEC(-250,1) - fx,
		FIXED_DEC(-175,1) - fy,
		FIXED_DEC(450,1),
		FIXED_DEC(350,1)
	};
	RECT javsky_src = {0, 59, 256, 197};
	RECT_FIXED javsky_dst = {
		FIXED_DEC(-250,1) - fx,
		FIXED_DEC(-175,1) - fy,
		FIXED_DEC(450,1),
		FIXED_DEC(350,1)
	};
	
	if (stage.stage_id == StageId_5_3)
	{
		if (stage.song_step >= -64 && stage.song_step <= 512)
		{
			Stage_DrawTex(&this->tex_back0, &sky_src, &sky_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
		}
		else if (stage.song_step >= 512)
		{
			Stage_DrawTex(&this->tex_back2, &javsky_src, &javsky_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
		}
	}
	else
	{
		Stage_DrawTex(&this->tex_back0, &sky_src, &sky_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);
	}
}

void Back_Hill_Free(StageBack *back)
{
	Back_Hill *this = (Back_Hill*)back;

	//Free jump animation art
	Mem_Free(this->arc_jump);

	//Free structure
	Mem_Free(this);
}

StageBack *Back_Hill_New(void)
{
	//Allocate background structure
	Back_Hill *this = (Back_Hill*)Mem_Alloc(sizeof(Back_Hill));
	if (this == NULL)
		return NULL;
	
	//Set background functions
	this->back.draw_hud = Back_Hill_DrawHUD;
	this->back.draw_fg = NULL;
	this->back.draw_md = NULL;
	this->back.draw_bg = Back_Hill_DrawBG;
	this->back.free = Back_Hill_Free;
	
	//Use non-pitch black background
	Gfx_SetClear(0, 0, 0);
	
	//Load background textures
	IO_Data arc_back = IO_Read("\\STAGES\\HILL\\BACK.ARC;1");
	Gfx_LoadTex(&this->tex_back0, Archive_Find(arc_back, "back0.tim"), 0);
	Gfx_LoadTex(&this->tex_back1, Archive_Find(arc_back, "back1.tim"), 0);
	Gfx_LoadTex(&this->tex_back2, Archive_Find(arc_back, "back2.tim"), 0);
	Gfx_LoadTex(&this->tex_back3, Archive_Find(arc_back, "back3.tim"), 0);
	Mem_Free(arc_back);

	//Initialize jump animatable + load its frames (tims are packed into JUMP.ARC)
	this->arc_jump = IO_Read("\\STAGES\\HILL\\JUMP.ARC;1");
	for (u8 i = 0; i < JUMP_FRAME_COUNT; i++)
	{
		char jump_name[16];
		sprintf(jump_name, "jump%u.tim", (unsigned)i);
		this->jump_ptr[i] = Archive_Find(this->arc_jump, jump_name);
	}
	Animatable_Init(&this->jump_animatable, jump_anim);
	Animatable_SetAnim(&this->jump_animatable, 0);
	this->jump_frame = this->jump_tex_id = 0xFF; //Force art load
	this->jump_active = false;

	return (StageBack*)this;
}
