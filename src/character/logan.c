/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#include "logan.h"


#include "../mem.h"
#include "../archive.h"
#include "../stage.h"
#include "../main.h"

enum
{
	Logan_ArcMain_logan0,

	Logan_Arc_Max,
};


typedef struct
{
	//Character base structure
	Character character;
	
	//Render data and state
	IO_Data arc_main;
	IO_Data arc_ptr[Logan_Arc_Max];

	Gfx_Tex tex;
	u8 frame, tex_id;
} Char_Logan;


static const u16 char_logan_icons[2][4] = {
	{0,0,0,0},
	{0,0,0,0}
};


//Logan character definitions
static const CharFrame char_logan_frame[] = {
	{Logan_ArcMain_logan0, {    0,    0,  21,  74},{ -15,  -3+70}}, // 0 logan0 1
	{Logan_ArcMain_logan0, {   21,    0,  23,  74},{ -13,  -1+70}}, // 1 logan0 2
	{Logan_ArcMain_logan0, {   44,    0,  25,  73},{ -13,  -2+70}}, // 2 logan0 3
	{Logan_ArcMain_logan0, {   69,    0,  34,  66},{  -9,  -7+70}}, // 3 logan0 4
	{Logan_ArcMain_logan0, {  103,    0,  44,  65},{  -2,  -8+70}}, // 4 logan0 5
	{Logan_ArcMain_logan0, {  147,    0,  31,  61},{  -8, -12+70}}, // 5 logan0 6
	{Logan_ArcMain_logan0, {  178,    0,  25,  57},{ -15, -15+70}}, // 6 logan0 7
	{Logan_ArcMain_logan0, {  203,    0,  32,  60},{  -5, -12+70}}, // 7 logan0 8
	{Logan_ArcMain_logan0, {    0,   74,  23,  56},{ -15, -16+70}}, // 8 logan0 9
	{Logan_ArcMain_logan0, {   23,   74,  31,  62},{  -8, -11+70}}, // 9 logan0 10
	{Logan_ArcMain_logan0, {   54,   74,  44,  66},{  -2,  -8+70}}, // 10 logan0 11
	{Logan_ArcMain_logan0, {   98,   74,  34,  66},{  -9,  -7+70}}, // 11 logan0 12
	{Logan_ArcMain_logan0, {  132,   74,  25,  73},{ -13,  -3+70}}, // 12 logan0 13
	{Logan_ArcMain_logan0, {  157,   74,  23,  73},{ -13,  -2+70}}, // 13 logan0 14
};


static const Animation char_logan_anim[CharAnim_Max] = {
	{1, (const u8[]){ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, ASCR_LOOP}}, //CharAnim_Idle
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_Left
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_LeftAlt
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_Down
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_DownAlt
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_Up
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_UpAlt
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_Right
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_RightAlt
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_UnGrow
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_UnShrink
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_Sing
};


//Logan character functions
void Char_Logan_SetFrame(void *user, u8 frame)
{
	Char_Logan *this = (Char_Logan*)user;
	
	//Check if this is a new frame
	if (frame != this->frame)
	{
		//Check if new art shall be loaded
		const CharFrame *cframe = &char_logan_frame[this->frame = frame];
		if (cframe->tex != this->tex_id)
			Gfx_LoadTex(&this->tex, this->arc_ptr[this->tex_id = cframe->tex], 0);
	}
}

void Char_Logan_Tick(Character *character)
{
	Char_Logan *this = (Char_Logan*)character;

	//Perform idle dance
	if ((character->pad_held & (INPUT_LEFT | INPUT_DOWN | INPUT_UP | INPUT_RIGHT)) == 0)
		Character_PerformIdle(character);

	//Animate and draw
	Animatable_Animate(&character->animatable, (void*)this, Char_Logan_SetFrame);
	Character_Draw(character, &this->tex, &char_logan_frame[this->frame]);
}

void Char_Logan_SetAnim(Character *character, u8 anim)
{
	//Set animation
	Animatable_SetAnim(&character->animatable, anim);
	Character_CheckStartSing(character);
}

void Char_Logan_Free(Character *character)
{
	Char_Logan *this = (Char_Logan*)character;
	
	//Free art
	Mem_Free(this->arc_main);
}

Character *Char_Logan_New(fixed_t x, fixed_t y, fixed_t scale)
{
	//Allocate Logan object
	Char_Logan *this = Mem_Alloc(sizeof(Char_Logan));
	if (this == NULL)
	{
		sprintf(error_msg, "[Char_Logan_New] Failed to allocate Logan object");
		ErrorLock();
		return NULL;
	}
	
	//Initialize character
	this->character.tick = Char_Logan_Tick;
	this->character.set_anim = Char_Logan_SetAnim;
	this->character.free = Char_Logan_Free;
	
	Animatable_Init(&this->character.animatable, char_logan_anim);
	Character_Init((Character*)this, x, y);
	
	//Set character information
	this->character.spec = 0;
	this->character.death_simple = false;
	
	memcpy(this->character.health_i, char_logan_icons, sizeof(char_logan_icons));

	//health bar color
	this->character.health_bar = 0xFFA1A1A1;
	
	this->character.focus_x = FIXED_DEC(2,1);
	this->character.focus_y = FIXED_DEC(-40,1);
	this->character.focus_zoom = FIXED_DEC(200,1);
	
	this->character.size = FIXED_MUL(FIXED_DEC(110,100),scale);
	
	//Load art
	this->arc_main = IO_Read("\\GCHAR\\LOGAN.ARC;1");
	
	const char **pathp = (const char *[]){
		"logan0.tim",
		NULL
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

