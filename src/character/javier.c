/*
   This Source Code Form is subject to the terms of the Mozilla Public
   License, v. 2.0. If a copy of the MPL was not distributed with this
   file, You can obtain one at http://mozilla.org/MPL/2.0/.
 */

#include "javier.h"


#include "../mem.h"
#include "../archive.h"
#include "../stage.h"
#include "../main.h"

enum
{
	Javier_ArcMain_sonic0,
	Javier_ArcMain_sonic1,
	Javier_ArcMain_sonic2,
	Javier_ArcMain_sonic3,
	Javier_ArcMain_sonic4,
	Javier_ArcMain_sonic5,
	Javier_ArcMain_sonic6,
	Javier_ArcMain_sonic7,
	Javier_ArcMain_sonic8,
	Javier_ArcMain_sonic9,
	Javier_ArcMain_sonic10,
	Javier_ArcMain_sonic11,
	Javier_ArcMain_sonic12,
	Javier_ArcMain_sonic13,
	Javier_ArcMain_sonic14,
	Javier_ArcMain_sonic15,
	Javier_ArcMain_sonic16,
	Javier_ArcMain_carlos0,
	Javier_ArcMain_carlos1,
	Javier_ArcMain_javier0,
	Javier_ArcMain_javier1,
	Javier_ArcMain_javier2,
	Javier_ArcMain_javier3,
	Javier_ArcMain_javier4,
	Javier_ArcMain_javier5,
	Javier_ArcMain_javier6,
	Javier_ArcMain_javier7,
	Javier_ArcMain_javier8,

	Javier_Arc_Max,
};


typedef struct
{
	//Character base structure
	Character character;
	
	//Render data and state
	IO_Data arc_main;
	IO_Data arc_ptr[Javier_Arc_Max];

	Gfx_Tex tex;
	u8 frame, tex_id;
} Char_Javier;


static const u16 char_javier_icons[2][4] = {
	{72,0,36,36},
	{108,0,36,36}
};

//Javier character definitions
static const CharFrame char_javier_frame[] = {
	{Javier_ArcMain_sonic0, {    0,    0, 104, 138},{  43,  -4+140}}, // 0 sonic left 1
	{Javier_ArcMain_sonic0, {  104,    0,  98, 140},{  37,  -2+140}}, // 1 sonic left 2
	{Javier_ArcMain_sonic1, {    0,    0,  97, 139},{  36,  -3+140}}, // 2 sonic left 3
	{Javier_ArcMain_sonic1, {   97,    0,  97, 140},{  36,  -2+140}}, // 3 sonic left 4
	{Javier_ArcMain_sonic2, {    0,    0,  97, 140},{  36,  -2+140}}, // 4 sonic left 5
	{Javier_ArcMain_sonic2, {   97,    0,  97, 140},{  36,  -2+140}}, // 5 sonic left 6
	
	{Javier_ArcMain_sonic3, {    0,    0,  90, 139},{  20, -11+140}}, // 6 sonic down 1
	{Javier_ArcMain_sonic3, {   90,    0,  90, 150},{  20,  -1+140}}, // 7 sonic down 2
	{Javier_ArcMain_sonic4, {    0,    0,  90, 150},{  20,  -1+140}}, // 8 sonic down 3
	{Javier_ArcMain_sonic4, {   90,    0,  89, 152},{  20,   1+140}}, // 9 sonic down 4
	{Javier_ArcMain_sonic5, {    0,    0,  90, 153},{  20,   2+140}}, // 10 sonic down 5
	{Javier_ArcMain_sonic5, {   90,    0,  89, 153},{  19,   2+140}}, // 11 sonic down 6
	
	{Javier_ArcMain_sonic6, {    0,    0, 114, 167},{   0,  18+140}}, // 12 sonic up 1
	{Javier_ArcMain_sonic6, {  114,    0, 113, 161},{  -1,  13+140}}, // 13 sonic up 2
	{Javier_ArcMain_sonic7, {    0,    0, 114, 161},{   0,  13+140}}, // 14 sonic up 3
	{Javier_ArcMain_sonic7, {  114,    0, 113, 161},{   0,  13+140}}, // 15 sonic up 4
	{Javier_ArcMain_sonic8, {    0,    0, 114, 160},{   0,  12+140}}, // 16 sonic up 5
	{Javier_ArcMain_sonic8, {  114,    0, 114, 161},{   0,  13+140}}, // 17 sonic up 6
	
	{Javier_ArcMain_sonic9, {    0,    0, 102, 153},{  -4,  12+140}}, // 18 sonic right 1
	{Javier_ArcMain_sonic9, {  102,    0,  98, 155},{   0,  14+140}}, // 19 sonic right 2
	{Javier_ArcMain_sonic10, {    0,    0,  98, 154},{   1,  13+140}}, // 20 sonic right 3
	{Javier_ArcMain_sonic10, {   98,    0,  98, 156},{   1,  15+140}}, // 21 sonic right 4
	{Javier_ArcMain_sonic11, {    0,    0,  97, 156},{   1,  15+140}}, // 22 sonic right 5
	{Javier_ArcMain_sonic11, {   97,    0,  97, 156},{   1,  15+140}}, // 23 sonic right 6
	
	{Javier_ArcMain_sonic12, {    0,    0, 105, 152},{  11,   1+140}}, // 24 sonic laugh 1
	{Javier_ArcMain_sonic12, {  105,    0, 102, 148},{  12,  -2+140}}, // 25 sonic laugh 2
	{Javier_ArcMain_sonic13, {    0,    0, 102, 147},{  12,  -3+140}}, // 26 sonic laugh 3
	{Javier_ArcMain_sonic13, {  102,    0, 101, 147},{  12,  -3+140}}, // 27 sonic laugh 4
	
	{Javier_ArcMain_sonic14, {    0,    0,  90, 145},{   0,   5+140}}, // 28 sonic idle 1
	{Javier_ArcMain_sonic14, {   90,    0,  90, 145},{   0,   5+140}}, // 29 sonic idle 2
	{Javier_ArcMain_sonic15, {    0,    0,  90, 145},{  -2,   5+140}}, // 30 sonic idle 3
	{Javier_ArcMain_sonic15, {   90,    0,  91, 145},{  -1,   5+140}}, // 31 sonic idle 4
	{Javier_ArcMain_sonic16, {    0,    0,  91, 145},{   0,   5+140}}, // 32 sonic idle 5	
	
	{Javier_ArcMain_carlos0, {    0,    0,  81, 146},{  -1,   0+140}}, // 33 carlos idle 1
	{Javier_ArcMain_carlos0, {   81,    0,  84, 146},{   0,   0+140}}, // 34 carlos idle 2
	{Javier_ArcMain_carlos0, {  165,    0,  82, 146},{   0,   0+140}}, // 35 carlos idle 3
	{Javier_ArcMain_carlos1, {    0,    0,  82, 146},{   0,   0+140}}, // 36 carlos idle 4
	{Javier_ArcMain_carlos1, {   82,    0,  82, 146},{   0,   0+140}}, // 37 carlos idle 5
	{Javier_ArcMain_carlos1, {  164,    0,  82, 146},{   0,   0+140}}, // 38 carlos idle 6
	
	{Javier_ArcMain_javier0, {    0,    0, 135, 150},{  54,   4+140}}, // 39 javier left 1
	{Javier_ArcMain_javier1, {    0,    0, 130, 150},{  50,   4+140}}, // 40 javier left 2
	{Javier_ArcMain_javier2, {    0,    0, 129, 148},{  48,   1+140}}, // 41 javier left 3
	
	{Javier_ArcMain_javier2, {  129,    0, 121, 146},{  29,   0+140}}, // 42 javier down 1
	{Javier_ArcMain_javier3, {    0,    0, 111, 146},{  26,   0+140}}, // 43 javier down 2
	{Javier_ArcMain_javier3, {  111,    0, 110, 146},{  25,   0+140}}, // 44 javier down 3
	
	{Javier_ArcMain_javier4, {    0,    0,  96, 185},{   2,  39+140}}, // 45 javier up 1
	{Javier_ArcMain_javier4, {   96,    0,  88, 178},{   0,  32+140}}, // 46 javier up 2
	{Javier_ArcMain_javier5, {    0,    0,  90, 175},{   1,  29+140}}, // 47 javier up 3
	
	{Javier_ArcMain_javier5, {   90,    0, 110, 160},{   1,  14+140}}, // 48 javier right 1
	{Javier_ArcMain_javier6, {    0,    0, 103, 145},{   0,   0+140}}, // 49 javier right 2
	{Javier_ArcMain_javier6, {  103,    0, 101, 145},{   1,   0+140}}, // 50 javier right 3
	
	{Javier_ArcMain_javier7, {    0,    0,  81, 146},{   0,   0+140}}, // 51 javier idle 1
	{Javier_ArcMain_javier7, {   81,    0,  84, 145},{   1,   0+140}}, // 52 javier idle 2
	{Javier_ArcMain_javier7, {  165,    0,  82, 146},{   1,   0+140}}, // 53 javier idle 3
	{Javier_ArcMain_javier8, {    0,    0,  82, 146},{   1,   0+140}}, // 54 javier idle 4
};

static const Animation char_sonic_anim[CharAnim_Max] = {
	{2, (const u8[]){ 28, 29, 30, 31, 32, ASCR_LOOP}}, 				        //CharAnim_Idle
	{2, (const u8[]){ 0, 1, 2, 3, 4, 5, ASCR_CHGANI, CharAnim_Idle}},       //CharAnim_Left
	{2, (const u8[]){ 24, 25, 26, 27, ASCR_CHGANI, CharAnim_Idle}},         //CharAnim_LeftAlt
	{2, (const u8[]){ 6, 7, 8, 9, 10, 11, ASCR_CHGANI, CharAnim_Idle}},     //CharAnim_Down
	{2, (const u8[]){ 24, 25, 26, 27, ASCR_CHGANI, CharAnim_Idle}},         //CharAnim_DownAlt
	{2, (const u8[]){ 12, 13, 14, 15, 16, 17, ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_Up
	{2, (const u8[]){ 24, 25, 26, 27, ASCR_CHGANI, CharAnim_Idle}},         //CharAnim_UpAlt
	{2, (const u8[]){ 18, 19, 20, 21, 22, 23, ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_Right
	{2, (const u8[]){ 24, 25, 26, 27, ASCR_CHGANI, CharAnim_Idle}},         //CharAnim_RightAlt
	{2, (const u8[]){ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_UnGrow
	{2, (const u8[]){ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_UnShrink
	{2, (const u8[]){ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_Sing
};

static const Animation char_carlos_anim[CharAnim_Max] = {
	{2, (const u8[]){ 33, 34, 35, 36, 37, 38, ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_Idle
	{2, (const u8[]){ 33, 34, 35, 36, 37, 38, ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_Left
	{2, (const u8[]){ 33, 34, 35, 36, 37, 38, ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_LeftAlt
	{2, (const u8[]){ 33, 34, 35, 36, 37, 38, ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_Down
	{2, (const u8[]){ 33, 34, 35, 36, 37, 38, ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_DownAlt
	{2, (const u8[]){ 33, 34, 35, 36, 37, 38, ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_Up
	{2, (const u8[]){ 33, 34, 35, 36, 37, 38, ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_UpAlt
	{2, (const u8[]){ 33, 34, 35, 36, 37, 38, ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_Right
	{2, (const u8[]){ 33, 34, 35, 36, 37, 38, ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_RightAlt
	{2, (const u8[]){ 33, 34, 35, 36, 37, 38, ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_UnGrow
	{2, (const u8[]){ 33, 34, 35, 36, 37, 38, ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_UnShrink
	{2, (const u8[]){ 33, 34, 35, 36, 37, 38, ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_Sing
};

static const Animation char_javier_anim[CharAnim_Max] = {
	{2, (const u8[]){ 51, 52, 53, 54, ASCR_LOOP}}, //CharAnim_Idle
	{1, (const u8[]){ 39, 40, 41, ASCR_BACK, 1}}, //CharAnim_Left
	{1, (const u8[]){ 39, 40, 41, ASCR_BACK, 1}}, //CharAnim_LeftAlt
	{1, (const u8[]){ 42, 43, 44, ASCR_BACK, 1}}, //CharAnim_Down
	{1, (const u8[]){ 42, 43, 44, ASCR_BACK, 1}}, //CharAnim_DownAlt
	{1, (const u8[]){ 45, 46, 47, ASCR_BACK, 1}}, //CharAnim_Up
	{1, (const u8[]){ 45, 46, 47, ASCR_BACK, 1}}, //CharAnim_UpAlt
	{1, (const u8[]){ 48, 49, 50, ASCR_BACK, 1}}, //CharAnim_Right
	{1, (const u8[]){ 48, 49, 50, ASCR_BACK, 1}}, //CharAnim_RightAlt
	{2, (const u8[]){ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_UnGrow
	{2, (const u8[]){ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_UnShrink
	{2, (const u8[]){ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_Sing
};

//Javier character functions
void Char_Javier_SetFrame(void *user, u8 frame)
{
	Char_Javier *this = (Char_Javier*)user;
	
	//Check if this is a new frame
	if (frame != this->frame)
	{
		//Check if new art shall be loaded
		const CharFrame *cframe = &char_javier_frame[this->frame = frame];
		if (cframe->tex != this->tex_id)
			Gfx_LoadTex(&this->tex, this->arc_ptr[this->tex_id = cframe->tex], 0);
	}
}

void Char_Javier_Tick(Character *character)
{
	Char_Javier *this = (Char_Javier*)character;

	//Perform idle dance
	if ((character->pad_held & (INPUT_LEFT | INPUT_DOWN | INPUT_UP | INPUT_RIGHT)) == 0)
		Character_PerformIdle(character);

	if (stage.stage_id == StageId_5_3)
	{
		switch(stage.song_step)
		{
			case 0:
				Animatable_Init(&this->character.animatable, char_sonic_anim);
				break;
			case 256:
				Animatable_Init(&this->character.animatable, char_carlos_anim);
				break;
			case 512:
				Animatable_Init(&this->character.animatable, char_javier_anim);
				break;
		}
	}
	
	//Animate and draw
	Animatable_Animate(&character->animatable, (void*)this, Char_Javier_SetFrame);
	Character_Draw(character, &this->tex, &char_javier_frame[this->frame]);
}

void Char_Javier_SetAnim(Character *character, u8 anim)
{
	if (stage.stage_id == StageId_5_3)
	{
		if (stage.song_step >= 256 && stage.song_step <= 512)
		{
			if (anim != CharAnim_Idle)
			{
				return;
			}
		}
	}
	
	//Set animation
	Animatable_SetAnim(&character->animatable, anim);
	Character_CheckStartSing(character);
}

void Char_Javier_Free(Character *character)
{
	Char_Javier *this = (Char_Javier*)character;
	
	//Free art
	Mem_Free(this->arc_main);
}

Character *Char_Javier_New(fixed_t x, fixed_t y, fixed_t scale)
{
	//Allocate Javier object
	Char_Javier *this = Mem_Alloc(sizeof(Char_Javier));
	if (this == NULL)
	{
		sprintf(error_msg, "[Char_Javier_New] Failed to allocate Javier object");
		ErrorLock();
		return NULL;
	}
	
	//Initialize character
	this->character.tick = Char_Javier_Tick;
	this->character.set_anim = Char_Javier_SetAnim;
	this->character.free = Char_Javier_Free;
	
	Animatable_Init(&this->character.animatable, char_sonic_anim);
	Character_Init((Character*)this, x, y);
	
	//Set character information
	this->character.spec = 0;
	this->character.death_simple = false;
	
	memcpy(this->character.health_i, char_javier_icons, sizeof(char_javier_icons));

	//health bar color
	this->character.health_bar = 0x000365CA;
	
	this->character.focus_x = FIXED_DEC(105,1);
	this->character.focus_y = FIXED_DEC(-85,1);
	this->character.focus_zoom = FIXED_DEC(1,1);
	
	this->character.size = FIXED_MUL(FIXED_DEC(100,100),scale);
	
	//Load art
	this->arc_main = IO_Read("\\OCHAR\\JAVIER.ARC;1");
	
	const char **pathp = (const char *[]){
		"sonic0.tim",
		"sonic1.tim",
		"sonic2.tim",
		"sonic3.tim",
		"sonic4.tim",
		"sonic5.tim",
		"sonic6.tim",
		"sonic7.tim",
		"sonic8.tim",
		"sonic9.tim",
		"sonic10.tim",
		"sonic11.tim",
		"sonic12.tim",
		"sonic13.tim",
		"sonic14.tim",
		"sonic15.tim",
		"sonic16.tim",
		"carlos0.tim",
		"carlos1.tim",
		"javier0.tim",
		"javier1.tim",
		"javier2.tim",
		"javier3.tim",
		"javier4.tim",
		"javier5.tim",
		"javier6.tim",
		"javier7.tim",
		"javier8.tim",
		NULL,
	};
	IO_Data *arc_ptr = this->arc_ptr;
	for (; *pathp != NULL; pathp++)
		*arc_ptr++ = Archive_Find(this->arc_main, *pathp);
	
	//Initialize render state
	this->tex_id = this->frame = 0xFF;

	//Evil trail (FlxTrail equivalent of `new FlxTrail(dad, null, 4, 24, 0.3, 0.069)`)
	//Negative VRAM = auto placement in free VRAM on first capture
	Character_TrailConfigure((Character*)this, true, -1, -1, 4, 24,
		FIXED_DEC(3,10), FIXED_DEC(69,1000));
	Character_GhostSetNoHealthbarColor((Character*)this, true);
	Character_TrailSetActive((Character*)this, false);

	return (Character*)this;
}

