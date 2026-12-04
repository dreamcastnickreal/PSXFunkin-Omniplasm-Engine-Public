/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#include "gf.h"

#include "../mem.h"
#include "../archive.h"
#include "../stage.h"
#include "../main.h"

#include "speaker.h"

#if defined(DISC1_ONLY)
#include "../stage/week3.h"
#endif

//GF character structure
enum
{
	GF_ArcMain_GF0,
	GF_ArcMain_GF1,
	GF_ArcMain_GF2,
	GF_ArcMain_GF3,
	GF_ArcMain_GF4,
	GF_ArcMain_GF5,
	GF_ArcMain_GF6,
	GF_ArcMain_GF7,
	GF_ArcMain_GF8,
	GF_ArcMain_GF9,
	GF_ArcMain_GF10,
	
	GF_ArcScene_0, //tut0
	GF_ArcScene_1, //tut1
	
	GF_Arc_Max,
};

typedef struct
{
	//Character base structure
	Character character;
	
	//Render data and state
	IO_Data arc_main, arc_scene;
	IO_Data arc_ptr[GF_Arc_Max];
	
	Gfx_Tex tex;
	u8 frame, tex_id;
	
	//Speaker
	Speaker speaker;

	//Week 3 train reaction
	boolean prev_train_moving;

} Char_GF;

static const u16 char_gf_icons[2][4] = {
	{144,0,36,36},
	{180,0,36,36}
};

//GF character definitions
static const CharFrame char_gf_frame[] = {
	{GF_ArcMain_GF0, {  0,   0,  74, 103}, { 37,  72}}, //0 bop left 1
	{GF_ArcMain_GF0, { 75,   0,  74, 103}, { 38,  72}}, //1 bop left 2
	{GF_ArcMain_GF0, {150,   0,  73, 102}, { 37,  72}}, //2 bop left 3
	{GF_ArcMain_GF0, {  0, 104,  73, 103}, { 36,  73}}, //3 bop left 4
	{GF_ArcMain_GF0, { 74, 104,  78, 105}, { 38,  75}}, //4 bop left 5
	{GF_ArcMain_GF0, {153, 103,  81, 106}, { 41,  76}}, //5 bop left 6
	
	{GF_ArcMain_GF1, {  0,   0,  81, 104}, { 40,  73}}, //6 bop right 1
	{GF_ArcMain_GF1, { 82,   0,  81, 104}, { 40,  73}}, //7 bop right 2
	{GF_ArcMain_GF1, {164,   0,  80, 103}, { 39,  73}}, //8 bop right 3
	{GF_ArcMain_GF1, {  0, 104,  79, 103}, { 38,  74}}, //9 bop right 4
	{GF_ArcMain_GF1, { 80, 105,  74, 104}, { 32,  74}}, //10 bop right 5
	{GF_ArcMain_GF1, {155, 104,  74, 104}, { 32,  74}}, //11 bop right 6
	
	{GF_ArcMain_GF2, {  0,   0,  73, 100}, { 34,  71}}, //12 cry 1
	{GF_ArcMain_GF2, { 74,   0,  73, 102}, { 35,  72}}, //13 cry 2
	{GF_ArcMain_GF2, {148,   0,  73, 102}, { 34,  72}}, //14 cry 3
	{GF_ArcMain_GF2, {  0, 101,  74, 102}, { 35,  72}}, //15 cry 4
	{GF_ArcMain_GF2, { 75, 102,  73, 102}, { 34,  72}}, //16 cry 5
	
	{GF_ArcMain_GF3,{0,0,122,103},{86,72}}, //17 hair blow start 0
	{GF_ArcMain_GF3,{122,0,122,103},{86,72}}, //18 hair blow start 1
	{GF_ArcMain_GF3,{0,103,133,101},{97,70}}, //19 hair blow start 2
	{GF_ArcMain_GF3,{133,103,120,100},{84,70}}, //20 hair blow start 3
	{GF_ArcMain_GF4,{0,0,122,102},{86,72}}, //21 hair blow start 4
	{GF_ArcMain_GF4,{122,0,122,102},{86,72}}, //22 hair blow start 5
	{GF_ArcMain_GF4,{0,102,132,102},{95,72}}, //23 hair blow start 6
	{GF_ArcMain_GF4,{132,102,122,105},{81,75}}, //24 hair blow start 7
	{GF_ArcMain_GF5,{0,0,134,103},{93,73}}, //25 hair blow start 8
	{GF_ArcMain_GF5,{134,0,120,102},{79,72}}, //26 hair blow start 9
	{GF_ArcMain_GF5,{0,103,123,105},{81,75}}, //27 hair blow start 10
	{GF_ArcMain_GF6,{0,0,134,103},{92,73}}, //28 hair blow start 11
	{GF_ArcMain_GF6,{0,103,123,105},{81,75}}, //29 hair blow start 12
	{GF_ArcMain_GF7,{0,0,134,103},{92,73}}, //30 hair blow start 13
	
	{GF_ArcMain_GF7,{134,0,109,102},{75,73}}, //31 hair blow end 0
	{GF_ArcMain_GF7,{0,103,110,102},{76,73}}, //32 hair blow end 1
	{GF_ArcMain_GF7,{110,103,104,98},{70,69}}, //33 hair blow end 2
	{GF_ArcMain_GF8,{0,0,104,98},{70,69}}, //34 hair blow end 3
	{GF_ArcMain_GF8,{104,0,99,95},{65,66}}, //35 hair blow end 4
	{GF_ArcMain_GF8,{0,98,99,95},{65,66}}, //36 hair blow end 5
	{GF_ArcMain_GF8,{99,98,88,100},{52,71}}, //37 hair blow end 6
	{GF_ArcMain_GF9,{0,0,77,105},{38,76}}, //38 hair blow end 7
	{GF_ArcMain_GF9,{77,0,81,105},{41,76}}, //39 hair blow end 8
	{GF_ArcMain_GF9,{158,0,80,105},{41,76}}, //40 hair blow end 9
	
	{GF_ArcMain_GF10, { 17,  11,  77,  98}, { 35,  72}}, //41 fear 1
	{GF_ArcMain_GF10, {142,  10,  77,  97}, { 35,  71}}, //42 fear 2
	{GF_ArcMain_GF10, { 17, 119,  77,  97}, { 35,  71}}, //43 fear 3
	{GF_ArcMain_GF10, {142, 118,  77,  98}, { 35,  72}}, //44 fear 4
	
	{GF_ArcScene_0, {  0,   0,  75, 102}, { 39,  71}}, //45 left 1
	{GF_ArcScene_0, { 76,   0,  77, 103}, { 41,  72}}, //46 left 2
	
	{GF_ArcScene_0, {154,   0,  79, 102}, { 37,  71}}, //47 down 1
	{GF_ArcScene_0, {  0, 103,  78, 104}, { 37,  72}}, //48 down 2
	
	{GF_ArcScene_0, { 79, 104,  79, 108}, { 39,  78}}, //49 up 1
	{GF_ArcScene_0, {159, 104,  79, 109}, { 39,  78}}, //50 up 2
	
	{GF_ArcScene_1, {  0,   0,  81, 102}, { 41,  71}}, //51 right 1
	{GF_ArcScene_1, { 81,   0,  76, 103}, { 36,  72}}, //52 right 2
	
	{GF_ArcScene_1, {158,   0,  75, 108}, { 36,  78}}, //53 cheer 1
	{GF_ArcScene_1, {  0, 103,  77, 107}, { 37,  77}}, //54 cheer 2
};

static const Animation char_gf_anim[CharAnim_Max] = {
	{0, (const u8[]){ASCR_CHGANI, CharAnim_LeftAlt}},                        //CharAnim_Idle
	{2, (const u8[]){45, 46, ASCR_BACK, 1}},                                 //CharAnim_Left
	{1, (const u8[]){ 0,  0,  1,  1,  2,  2,  3,  4,  4,  5, ASCR_BACK, 1}}, //CharAnim_LeftAlt
	{2, (const u8[]){47, 48, ASCR_BACK, 1}},                                 //CharAnim_Down
	{1, (const u8[]){12, 13, 14, 15, 16, ASCR_REPEAT}},                      //CharAnim_DownAlt
	{2, (const u8[]){49, 50, ASCR_BACK, 1}},                                 //CharAnim_Up
	{2, (const u8[]){53, 54, ASCR_BACK, 1}},                                 //CharAnim_UpAlt
	{2, (const u8[]){51, 52, ASCR_BACK, 1}},                                 //CharAnim_Right
	{1, (const u8[]){ 6,  6,  7,  7,  8,  8,  9, 10, 10, 11, ASCR_BACK, 1}}, //CharAnim_RightAlt
	{1, (const u8[]){17, 18, 19, 20, 21, 22, ASCR_LOOP}},       //CharAnim_UnGrow
	{1, (const u8[]){31, 32, 33, 34, 35, 36, 37, 38, 39, 40, ASCR_CHGANI, CharAnim_Idle}},       //CharAnim_UnShrink
	{1, (const u8[]){41, 42, 43, 44, ASCR_LOOP}},       //CharAnim_Sing
};

static const Animation char_fear_anim[CharAnim_Max] = {
	{1, (const u8[]){41, 42, 43, 44, ASCR_LOOP}},                            //CharAnim_Idle
	{2, (const u8[]){45, 46, ASCR_BACK, 1}},                                 //CharAnim_Left
	{1, (const u8[]){41, 42, 43, 44, ASCR_LOOP}},                            //CharAnim_LeftAlt
	{2, (const u8[]){47, 48, ASCR_BACK, 1}},                                 //CharAnim_Down
	{1, (const u8[]){41, 42, 43, 44, ASCR_LOOP}},                            //CharAnim_DownAlt
	{2, (const u8[]){49, 50, ASCR_BACK, 1}},                                 //CharAnim_Up
	{2, (const u8[]){53, 54, ASCR_BACK, 1}},                                 //CharAnim_UpAlt
	{2, (const u8[]){51, 52, ASCR_BACK, 1}},                                 //CharAnim_Right
	{1, (const u8[]){41, 42, 43, 44, ASCR_LOOP}},                            //CharAnim_RightAlt
	{1, (const u8[]){17, 18, 19, 20, 21, 22, ASCR_LOOP}},       			 //CharAnim_UnGrow
	{1, (const u8[]){31, 32, 33, 34, 35, 36, 37, 38, 39, 40, ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_UnShrink
	{1, (const u8[]){41, 42, 43, 44, ASCR_LOOP}},       					 //CharAnim_Sing
};

//GF character functions
void Char_GF_SetFrame(void *user, u8 frame)
{
	Char_GF *this = (Char_GF*)user;
	
	//Check if this is a new frame
	if (frame != this->frame)
	{
		//Check if new art shall be loaded
		const CharFrame *cframe = &char_gf_frame[this->frame = frame];
		if (cframe->tex != this->tex_id)
			Gfx_LoadTex(&this->tex, this->arc_ptr[this->tex_id = cframe->tex], 0);
	}
}

void Char_GF_Tick(Character *character)
{
	Char_GF *this = (Char_GF*)character;

	//Week 3 train reaction (StageId_3_1 .. StageId_3_3) - disc 1 only
	boolean on_week3 = stage.stage_id == StageId_3_1 ||
	                   stage.stage_id == StageId_3_2 ||
	                   stage.stage_id == StageId_3_3;
#if defined(DISC1_ONLY)
	if (on_week3)
	{
		if (train_moving && !this->prev_train_moving)
		{
			//Train started moving: ungrow (loops while moving)
			character->set_anim(character, CharAnim_UnGrow);
		}
		else if (!train_moving && this->prev_train_moving)
		{
			//Train stopped moving: unshrink back to idle
			character->set_anim(character, CharAnim_UnShrink);
		}
	}
	this->prev_train_moving = train_moving;
#else
	(void)on_week3;
#endif

	//Initialize Pico test
	if (stage.flag & STAGE_FLAG_JUST_STEP)
	{
		//Stage specific animations
		if (stage.note_scroll >= 0)
		{
			switch (stage.stage_id)
			{
				case StageId_1_2: //Fresh GF bop
					switch (stage.song_step)
					{
						case 16 << 2:
							stage.gf_speed = 2 << 2;
							break;
						case 48 << 2:
							stage.gf_speed = 1 << 2;
							break;
						case 80 << 2:
							stage.gf_speed = 2 << 2;
							break;
						case 112 << 2:
							stage.gf_speed = 1 << 2;
							break;
					}
					break;
					
				case StageId_1_4: //Tutorial cheer
					if (stage.song_step > 64 && stage.song_step < 192 && (stage.song_step & 0x3F) == 60)
						character->set_anim(character, CharAnim_UpAlt);
					break;
				default:
					break;
			}
		}
			
		//Perform dance (skip while train is moving on week 3, disc 1)
#if defined(DISC1_ONLY)
	    if (!(on_week3 && train_moving) && stage.note_scroll >= character->sing_end && (stage.song_step % stage.gf_speed) == 0)
#else
	    if (stage.note_scroll >= character->sing_end && (stage.song_step % stage.gf_speed) == 0)
#endif
		{
			//Switch animation
			if (character->animatable.anim == CharAnim_LeftAlt || character->animatable.anim == CharAnim_Right)
				character->set_anim(character, CharAnim_RightAlt);
			else
				character->set_anim(character, CharAnim_LeftAlt);
			
			//Bump speakers
			Speaker_Bump(&this->speaker);
		}
	}
	
	if (stage.stage_id == StageId_5_3)
	{
		switch(stage.song_step)
		{
			case 0:
				Animatable_Init(&this->character.animatable, char_gf_anim);
				break;
			case 512:
				Animatable_Init(&this->character.animatable, char_fear_anim);
				break;
		}
	}

	//Get parallax
	fixed_t parallax;
	if (stage.stage_id >= StageId_1_1 && stage.stage_id <= StageId_1_4)
		parallax = FIXED_DEC(7,10);
	else
		parallax = FIXED_UNIT;
	
	//Animate and draw
	Animatable_Animate(&character->animatable, (void*)this, Char_GF_SetFrame);
	Character_DrawParallax(character, &this->tex, &char_gf_frame[this->frame], parallax);
	
	//Tick speakers
	Speaker_Tick(&this->speaker, character->x, character->y, parallax);
}

void Char_GF_SetAnim(Character *character, u8 anim)
{
	//Set animation
	if (anim == CharAnim_Left || anim == CharAnim_Down || anim == CharAnim_Up || anim == CharAnim_Right || anim == CharAnim_UpAlt)
		character->sing_end = stage.note_scroll + FIXED_DEC(22,1); //Nearly 2 steps
	Animatable_SetAnim(&character->animatable, anim);
}

void Char_GF_Free(Character *character)
{
	Char_GF *this = (Char_GF*)character;
	
	//Free art
	Mem_Free(this->arc_main);
	Mem_Free(this->arc_scene);
}

Character *Char_GF_New(fixed_t x, fixed_t y, fixed_t scale)
{
	//Allocate gf object
	Char_GF *this = Mem_Alloc(sizeof(Char_GF));
	if (this == NULL)
	{
		sprintf(error_msg, "[Char_GF_New] Failed to allocate gf object");
		ErrorLock();
		return NULL;
	}
	
	//Initialize character
	this->character.tick = Char_GF_Tick;
	this->character.set_anim = Char_GF_SetAnim;
	this->character.free = Char_GF_Free;
	
	Animatable_Init(&this->character.animatable, char_gf_anim);
	Character_Init((Character*)this, x, y);
	this->prev_train_moving = false;
	
	//Set character information
	this->character.spec = 0;
	this->character.death_simple = false;
	
	memcpy(this->character.health_i, char_gf_icons, sizeof(char_gf_icons));

	//health bar color
	this->character.health_bar = 0xFFA5004A;
	
	this->character.focus_x = FIXED_DEC(2,1);
	this->character.focus_y = FIXED_DEC(-40,1);
	this->character.focus_zoom = FIXED_DEC(200,100);
	
	this->character.size = FIXED_MUL(FIXED_DEC(100,100),scale);
	
		//Load art
		this->arc_main = IO_Read("\\GCHAR\\GF.ARC;1");
		
		const char **pathp = (const char *[]){
			"gf0.tim", //GF_ArcMain_GF0
			"gf1.tim", //GF_ArcMain_GF1
			"gf2.tim", //GF_ArcMain_GF2
			"gf3.tim", //GF_ArcMain_GF3
			"gf4.tim", //GF_ArcMain_GF4
			"gf5.tim", //GF_ArcMain_GF5
			"gf6.tim", //GF_ArcMain_GF6
			"gf7.tim", //GF_ArcMain_GF7
			"gf8.tim", //GF_ArcMain_GF8
			"gf9.tim", //GF_ArcMain_GF9
			"gf10.tim", //GF_ArcMain_GF10
			NULL
		};
		IO_Data *arc_ptr = this->arc_ptr;
		for (; *pathp != NULL; pathp++)
			*arc_ptr++ = Archive_Find(this->arc_main, *pathp);
	
	//Load scene specific art
	switch (stage.stage_id)
	{
		case StageId_1_4: //Tutorial
		{
			this->arc_scene = IO_Read("\\GCHAR\\GFTUT.ARC;1");
			
			const char **pathp = (const char *[]){
				"tut0.tim", //GF_ArcScene_0
				"tut1.tim", //GF_ArcScene_1
				NULL
			};
			IO_Data *arc_ptr = &this->arc_ptr[GF_ArcScene_0];
			for (; *pathp != NULL; pathp++)
				*arc_ptr++ = Archive_Find(this->arc_scene, *pathp);
			break;
		}
		default:
			this->arc_scene = NULL;
			break;
	}
	
	//Initialize render state
	this->tex_id = this->frame = 0xFF;
	
	//FlxTrail-style trail (inactive by default, auto VRAM on first capture)
	Character_TrailConfigure((Character*)this, true, -1, -1, 4, 24,
		FIXED_DEC(3,10), FIXED_DEC(69,1000));
	Character_GhostSetNoHealthbarColor((Character*)this, true);
	Character_TrailSetActive((Character*)this, false);
	
	//Initialize speaker
	Speaker_Init(&this->speaker);
	
	return (Character*)this;
}