/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#include "jerry.h"


#include "../mem.h"
#include "../archive.h"
#include "../stage.h"
#include "../main.h"

enum
{
	Jerry_ArcMain_jerry0,
	Jerry_ArcMain_jerry1,
	Jerry_ArcMain_jerry2,
	Jerry_ArcMain_jerry3,
	Jerry_ArcMain_jerry4,
	Jerry_ArcMain_jerry5,
	Jerry_ArcMain_jerry6,
	Jerry_ArcMain_jerry7,
	Jerry_ArcMain_jerry8,
	Jerry_ArcMain_jerry9,
	Jerry_ArcMain_jerry10,
	Jerry_ArcMain_jerry11,
	Jerry_ArcMain_jerry12,
	Jerry_ArcMain_jerry13,
	Jerry_ArcMain_jerry14,
	Jerry_ArcMain_jerry15,
	Jerry_ArcMain_jerry16,
	Jerry_ArcMain_jerry17,
	Jerry_ArcMain_jerry18,
	Jerry_ArcMain_jerry19,
	Jerry_ArcMain_jerry20,

	Jerry_Arc_Max,
};


typedef struct
{
	//Character base structure
	Character character;
	
	//Render data and state
	IO_Data arc_main;
	IO_Data arc_ptr[Jerry_Arc_Max];

	Gfx_Tex tex;
	u8 frame, tex_id;
} Char_Jerry;


static const u16 char_jerry_icons[2][4] = {
	{72,0,36,36},
	{108,0,36,36}
};


//Jerry character definitions
static const CharFrame char_jerry_frame[] = {
	{Jerry_ArcMain_jerry0, {    0,    0, 135, 136},{  23,  12+140}}, // 0 jerry0 1
	{Jerry_ArcMain_jerry1, {    0,    0, 134, 137},{  22,  12+140}}, // 1 jerry1 1
	{Jerry_ArcMain_jerry2, {    0,    0, 131, 137},{  20,  13+140}}, // 2 jerry2 1
	{Jerry_ArcMain_jerry3, {    0,    0, 131, 137},{  20,  13+140}}, // 3 jerry3 1
	{Jerry_ArcMain_jerry4, {    0,    0, 131, 137},{  20,  13+140}}, // 4 jerry4 1
	{Jerry_ArcMain_jerry5, {    0,    0, 134, 126},{  10,   2+140}}, // 5 jerry5 1
	{Jerry_ArcMain_jerry5, {    0,  126, 138, 127},{   9,   3+140}}, // 6 jerry5 2
	{Jerry_ArcMain_jerry6, {    0,    0, 131, 129},{   8,   5+140}}, // 7 jerry6 1
	{Jerry_ArcMain_jerry7, {    0,    0, 131, 129},{   8,   5+140}}, // 8 jerry7 1
	{Jerry_ArcMain_jerry8, {    0,    0, 131, 129},{   8,   5+140}}, // 9 jerry8 1
	{Jerry_ArcMain_jerry9, {    0,    0, 115, 174},{   2,  50+140}}, // 10 jerry9 1
	{Jerry_ArcMain_jerry9, {  115,    0, 116, 173},{   3,  49+140}}, // 11 jerry9 2
	{Jerry_ArcMain_jerry10, {    0,    0, 119, 172},{   4,  47+140}}, // 12 jerry10 1
	{Jerry_ArcMain_jerry10, {  119,    0, 119, 172},{   4,  47+140}}, // 13 jerry10 2
	{Jerry_ArcMain_jerry11, {    0,    0, 119, 172},{   4,  47+140}}, // 14 jerry11 1
	{Jerry_ArcMain_jerry12, {    0,    0, 154, 127},{   4,   3+140}}, // 15 jerry12 1
	{Jerry_ArcMain_jerry12, {    0,  127, 169, 126},{   4,   2+140}}, // 16 jerry12 2
	{Jerry_ArcMain_jerry13, {    0,    0, 161, 125},{   5,   1+140}}, // 17 jerry13 1
	{Jerry_ArcMain_jerry13, {    0,  125, 140, 125},{   5,   1+140}}, // 18 jerry13 2
	{Jerry_ArcMain_jerry14, {    0,    0, 140, 124},{   5,   0+140}}, // 19 jerry14 1
	{Jerry_ArcMain_jerry15, {    0,    0, 121, 141},{   8,  16+140}}, // 20 jerry15 1
	{Jerry_ArcMain_jerry15, {  121,    0, 120, 141},{   8,  17+140}}, // 21 jerry15 2
	{Jerry_ArcMain_jerry16, {    0,    0, 120, 144},{   8,  19+140}}, // 22 jerry16 1
	{Jerry_ArcMain_jerry16, {  120,    0, 120, 144},{   8,  19+140}}, // 23 jerry16 2
	{Jerry_ArcMain_jerry17, {    0,    0, 120, 144},{   8,  19+140}}, // 24 jerry17 1
	{Jerry_ArcMain_jerry18, {    0,    0, 120, 143},{   8,  18+140}}, // 25 jerry18 1
	{Jerry_ArcMain_jerry18, {  120,    0, 120, 143},{   8,  18+140}}, // 26 jerry18 2
	{Jerry_ArcMain_jerry19, {    0,    0, 120, 144},{   8,  19+140}}, // 27 jerry19 1
	{Jerry_ArcMain_jerry19, {  120,    0, 120, 144},{   8,  19+140}}, // 28 jerry19 2
	{Jerry_ArcMain_jerry20, {    0,    0, 120, 144},{   8,  19+140}}, // 29 jerry20 1
};


static const Animation char_jerry_anim[CharAnim_Max] = {
	{2, (const u8[]){ 20, 21, 22, 23, 24,  ASCR_CHGANI, CharAnim_Idle}},	//CharAnim_Idle
	{2, (const u8[]){ 0, 1, 2, 3, 4,  ASCR_BACK, 1}},			//CharAnim_Left
	{2, (const u8[]){ 25, 26, 27, 28, 29,  ASCR_BACK, 1}},		//CharAnim_LeftAlt
	{2, (const u8[]){ 5, 6, 7, 8, 9,  ASCR_BACK, 1}},			//CharAnim_Down
	{2, (const u8[]){ 25, 26, 27, 28, 29,  ASCR_BACK, 1}},		//CharAnim_DownAlt
	{2, (const u8[]){ 10, 11, 12, 13, 14,  ASCR_BACK, 1}},		//CharAnim_Up
	{2, (const u8[]){ 25, 26, 27, 28, 29,  ASCR_BACK, 1}},		//CharAnim_UpAlt
	{2, (const u8[]){ 15, 16, 17, 18, 19,  ASCR_BACK, 1}},		//CharAnim_Right
	{2, (const u8[]){ 25, 26, 27, 28, 29,  ASCR_BACK, 1}},		//CharAnim_RightAlt
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}},		//CharAnim_UnGrow
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}},		//CharAnim_UnShrink
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}},		//CharAnim_Sing

};


//Jerry character functions
void Char_Jerry_SetFrame(void *user, u8 frame)
{
	Char_Jerry *this = (Char_Jerry*)user;
	
	//Check if this is a new frame
	if (frame != this->frame)
	{
		//Check if new art shall be loaded
		const CharFrame *cframe = &char_jerry_frame[this->frame = frame];
		if (cframe->tex != this->tex_id)
			Gfx_LoadTex(&this->tex, this->arc_ptr[this->tex_id = cframe->tex], 0);
	}
}

void Char_Jerry_Tick(Character *character)
{
	Char_Jerry *this = (Char_Jerry*)character;

	//Perform idle dance
	if ((character->pad_held & (INPUT_LEFT | INPUT_DOWN | INPUT_UP | INPUT_RIGHT)) == 0)
		Character_PerformIdle(character);

	//Animate and draw
	Animatable_Animate(&character->animatable, (void*)this, Char_Jerry_SetFrame);
	Character_Draw(character, &this->tex, &char_jerry_frame[this->frame]);
}

void Char_Jerry_SetAnim(Character *character, u8 anim)
{
	//Set animation
	Animatable_SetAnim(&character->animatable, anim);
	Character_CheckStartSing(character);
}

void Char_Jerry_Free(Character *character)
{
	Char_Jerry *this = (Char_Jerry*)character;
	
	//Free art
	Mem_Free(this->arc_main);
}

Character *Char_Jerry_New(fixed_t x, fixed_t y, fixed_t scale)
{
	//Allocate jerry object
	Char_Jerry *this = Mem_Alloc(sizeof(Char_Jerry));
	if (this == NULL)
	{
		sprintf(error_msg, "[Char_Jerry_New] Failed to allocate jerry object");
		ErrorLock();
		return NULL;
	}
	
	//Initialize character
	this->character.tick = Char_Jerry_Tick;
	this->character.set_anim = Char_Jerry_SetAnim;
	this->character.free = Char_Jerry_Free;
	
	Animatable_Init(&this->character.animatable, char_jerry_anim);
	Character_Init((Character*)this, x, y);
	
	//Set character information
	this->character.spec = 0;
	this->character.death_simple = false;
	
	memcpy(this->character.health_i, char_jerry_icons, sizeof(char_jerry_icons));

	//health bar color
	this->character.health_bar = 0xFFFF793D;
	
	this->character.focus_x = FIXED_DEC(65,1);
	this->character.focus_y = FIXED_DEC(-115,1);
	this->character.focus_zoom = FIXED_DEC(1,1);
	
	this->character.size = FIXED_MUL(FIXED_DEC(110,100),scale);
	
	//Load art
	this->arc_main = IO_Read("\\OCHAR\\JERRY.ARC;1");
	
	const char **pathp = (const char *[]){
		"jerry0.tim",
		"jerry1.tim",
		"jerry2.tim",
		"jerry3.tim",
		"jerry4.tim",
		"jerry5.tim",
		"jerry6.tim",
		"jerry7.tim",
		"jerry8.tim",
		"jerry9.tim",
		"jerry10.tim",
		"jerry11.tim",
		"jerry12.tim",
		"jerry13.tim",
		"jerry14.tim",
		"jerry15.tim",
		"jerry16.tim",
		"jerry17.tim",
		"jerry18.tim",
		"jerry19.tim",
		"jerry20.tim",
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

