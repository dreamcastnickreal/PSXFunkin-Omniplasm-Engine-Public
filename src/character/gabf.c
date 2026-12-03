/*
   This Source Code Form is subject to the terms of the Mozilla Public
   License, v. 2.0. If a copy of the MPL was not distributed with this
   file, You can obtain one at http://mozilla.org/MPL/2.0/.
 */

#include "gabf.h"
#include "../player.h"
#include "../random.h"

#include "../mem.h"
#include "../archive.h"
#include "../stage.h"
#include "../main.h"

enum
{
	GABF_ArcMain_gabf0,
	GABF_ArcMain_gabf1,
	GABF_ArcMain_gabf2,
	GABF_ArcMain_gabf3,
	GABF_ArcMain_gabf4,
	GABF_ArcMain_gabf5,
	GABF_ArcMain_gabf6,
	GABF_ArcMain_gabf7,
	GABF_ArcMain_gabf8,
	GABF_ArcMain_gabf9,
	GABF_ArcMain_gabf10,
	GABF_ArcMain_gabf11,
	GABF_ArcMain_gabf12,
	GABF_ArcMain_gabf13,
	GABF_ArcMain_gabf14,
	GABF_ArcMain_gabf15,
	GABF_ArcMain_gabf16,
	GABF_ArcMain_gabf17,
	GABF_ArcMain_gabf18,
	GABF_ArcMain_gabf19,
	GABF_ArcMain_gabf20,
	GABF_ArcMain_gabf21,
	GABF_ArcMain_gabf22,
	GABF_ArcMain_dead0,
	GABF_ArcMain_dead1,
	GABF_ArcMain_dead2,
	GABF_ArcMain_dead3,
	GABF_ArcMain_dead4,
	GABF_ArcMain_dead5,
	GABF_ArcMain_dead6,
	GABF_ArcMain_dead7,
	GABF_ArcMain_dead8,
	GABF_ArcMain_dead9,
	GABF_ArcMain_retry,

	GABF_Arc_Max,
};


typedef struct
{
	//Character base structure
	Character character;
	
	//Render data and state
	IO_Data arc_main, arc_dead;
	IO_Data arc_ptr[GABF_Arc_Max];
	IO_Data arc_std_dead_main;
	Gfx_Tex tex, tex_retry;
	u8 frame, tex_id;
	
	u8 retry_bump;
	u8 confirm_frame;

	boolean play_full; //true = let sing/miss poses play to end instead of cutting via sing_end timer

	SkullFragment skull[15];
	u8 skull_scale;
} Char_GABF;


static const u16 char_gabf_icons[2][4] = {
	{0,0,36,36},
	{36,0,36,36}
};


//Standard BF death skull fragments (copied from gabf.c)
static SkullFragment char_gabf_skull[15] = {
	{ 1 * 8, -87 * 8, -13, -13},
	{ 9 * 8, -88 * 8,   5, -22},
	{18 * 8, -87 * 8,   9, -22},
	{26 * 8, -85 * 8,  13, -13},
	
	{-3 * 8, -82 * 8, -13, -11},
	{ 8 * 8, -85 * 8,  -9, -15},
	{20 * 8, -82 * 8,   9, -15},
	{30 * 8, -79 * 8,  13, -11},
	
	{-1 * 8, -74 * 8, -13, -5},
	{ 8 * 8, -77 * 8,  -9, -9},
	{19 * 8, -75 * 8,   9, -9},
	{26 * 8, -74 * 8,  13, -5},
	
	{ 5 * 8, -73 * 8, -5, -3},
	{14 * 8, -76 * 8,  9, -6},
	{26 * 8, -67 * 8, 15, -3},
};


//gabf character definitions
static const CharFrame char_gabf_frame[] = {
	{GABF_ArcMain_gabf0,{0,0,103,102},{26,15+70}}, //0 Idle
	{GABF_ArcMain_gabf0,{103,0,103,106},{26,19+70}}, //1 Idle
	{GABF_ArcMain_gabf0,{0,106,103,108},{21,20+70}}, //2 Idle
	{GABF_ArcMain_gabf0,{103,106,101,108},{17,20+70}}, //3 Idle
	{GABF_ArcMain_gabf1,{0,0,101,108},{17,20+70}}, //4 Idle
	{GABF_ArcMain_gabf1,{101,0,102,108},{18,20+70}}, //5 Idle
	{GABF_ArcMain_gabf1,{0,108,102,108},{18,20+70}}, //6 Idle
	
	{GABF_ArcMain_gabf2,{0,0,110,107},{25,20+70}}, //7 Peace
	{GABF_ArcMain_gabf2,{110,0,106,109},{20,21+70}}, //8 Peace
	{GABF_ArcMain_gabf2,{0,109,100,110},{19,23+70}}, //9 Peace
	{GABF_ArcMain_gabf2,{100,109,97,110},{18,23+70}}, //10 Peace
	{GABF_ArcMain_gabf3,{0,0,96,110},{17,23+70}}, //11 Peace
	{GABF_ArcMain_gabf3,{96,0,96,111},{17,24+70}}, //12 Peace
	{GABF_ArcMain_gabf3,{0,111,96,110},{16,23+70}}, //13 Peace
	{GABF_ArcMain_gabf3,{96,111,98,111},{20,24+70}}, //14 Peace
	{GABF_ArcMain_gabf4,{0,0,97,109},{17,22+70}}, //15 Peace
	
	{GABF_ArcMain_gabf5,{0,0,123,111},{33,24+70}}, //16 Left
	{GABF_ArcMain_gabf5,{123,0,123,110},{24,24+70}}, //17 Left
	{GABF_ArcMain_gabf5,{0,111,121,111},{20,25+70}}, //18 Left
	{GABF_ArcMain_gabf5,{121,111,123,111},{20,25+70}}, //19 Left
	{GABF_ArcMain_gabf6,{0,0,124,111},{21,25+70}}, //20 Left
	{GABF_ArcMain_gabf6,{124,0,125,111},{21,25+70}}, //21 Left
	{GABF_ArcMain_gabf6,{0,111,125,111},{20,25+70}}, //22 Left
	{GABF_ArcMain_gabf6,{125,111,107,110},{13,24+70}}, //23 Left
	{GABF_ArcMain_gabf7,{0,0,101,111},{7,25+70}}, //24 Left
	{GABF_ArcMain_gabf7,{101,0,99,111},{4,25+70}}, //25 Left
	{GABF_ArcMain_gabf7,{0,111,102,110},{7,24+70}}, //26 Left
	{GABF_ArcMain_gabf7,{102,111,102,107},{16,22+70}}, //27 Left
	
	{GABF_ArcMain_gabf8,{0,0,113,92},{20,4+70}}, //28 Down
	{GABF_ArcMain_gabf8,{113,0,118,97},{21,8+70}}, //29 Down
	{GABF_ArcMain_gabf8,{0,97,119,99},{22,10+70}}, //30 Down
	{GABF_ArcMain_gabf8,{119,97,119,100},{22,11+70}}, //31 Down
	{GABF_ArcMain_gabf9,{0,0,119,100},{22,11+70}}, //32 Down
	{GABF_ArcMain_gabf9,{119,0,119,100},{22,11+70}}, //33 Down
	{GABF_ArcMain_gabf9,{0,100,119,100},{22,12+70}}, //34 Down
	{GABF_ArcMain_gabf9,{119,100,119,99},{22,12+70}}, //35 Down
	{GABF_ArcMain_gabf10,{0,0,119,99},{22,12+70}}, //36 Down
	{GABF_ArcMain_gabf10,{119,0,119,101},{22,13+70}}, //37 Down
	{GABF_ArcMain_gabf10,{0,101,102,104},{18,18+70}}, //38 Down
	{GABF_ArcMain_gabf10,{102,101,99,112},{10,25+70}}, //39 Down
	{GABF_ArcMain_gabf11,{0,0,99,114},{9,26+70}}, //40 Down
	{GABF_ArcMain_gabf11,{99,0,99,114},{9,26+70}}, //41 Down
	{GABF_ArcMain_gabf11,{0,114,98,114},{8,26+70}}, //42 Down
	{GABF_ArcMain_gabf11,{98,114,94,109},{10,22+70}}, //43 Down
	{GABF_ArcMain_gabf12,{0,0,99,108},{18,20+70}}, //44 Down
	
	{GABF_ArcMain_gabf13,{0,0,96,119},{10,27+70}}, //45 Up
	{GABF_ArcMain_gabf13,{96,0,101,115},{12,23+70}}, //46 Up
	{GABF_ArcMain_gabf13,{0,119,102,113},{12,21+70}}, //47 Up
	{GABF_ArcMain_gabf13,{102,119,102,112},{12,21+70}}, //48 Up
	{GABF_ArcMain_gabf14,{0,0,102,113},{12,21+70}}, //49 Up
	{GABF_ArcMain_gabf14,{102,0,103,113},{12,21+70}}, //50 Up
	{GABF_ArcMain_gabf14,{0,113,104,111},{12,19+70}}, //51 Up
	{GABF_ArcMain_gabf14,{104,113,107,112},{12,20+70}}, //52 Up
	{GABF_ArcMain_gabf15,{0,0,100,111},{13,19+70}}, //53 Up
	{GABF_ArcMain_gabf15,{100,0,91,109},{13,17+70}}, //54 Up
	{GABF_ArcMain_gabf15,{0,111,100,109},{16,19+70}}, //55 Up
	
	{GABF_ArcMain_gabf16,{0,0,106,105},{15,19+70}}, //56 Right
	{GABF_ArcMain_gabf16,{106,0,101,107},{17,20+70}}, //57 Right
	{GABF_ArcMain_gabf16,{0,107,99,105},{18,19+70}}, //58 Right
	{GABF_ArcMain_gabf16,{99,107,99,105},{19,18+70}}, //59 Right
	{GABF_ArcMain_gabf17,{0,0,99,105},{19,18+70}}, //60 Right
	{GABF_ArcMain_gabf17,{99,0,98,105},{19,18+70}}, //61 Right
	{GABF_ArcMain_gabf17,{0,105,99,105},{20,18+70}}, //62 Right
	{GABF_ArcMain_gabf17,{99,105,99,105},{20,18+70}}, //63 Right
	{GABF_ArcMain_gabf18,{0,0,99,105},{20,18+70}}, //64 Right
	{GABF_ArcMain_gabf18,{99,0,95,108},{18,20+70}}, //65 Right
	{GABF_ArcMain_gabf18,{0,108,94,109},{17,21+70}}, //66 Right
	{GABF_ArcMain_gabf18,{94,108,100,109},{22,21+70}}, //67 Right
	
	{GABF_ArcMain_gabf19,{0,0,117,111},{33,25+70}}, //68 LeftMiss
	{GABF_ArcMain_gabf19,{117,0,118,109},{25,24+70}}, //69 LeftMiss
	
	{GABF_ArcMain_gabf20,{0,0,102,91},{10,4+70}}, //70 DownMiss
	{GABF_ArcMain_gabf20,{102,0,97,97},{8,11+70}}, //71 DownMiss
	
	{GABF_ArcMain_gabf21,{0,0,105,121},{16,29+70}}, //72 UpMiss
	{GABF_ArcMain_gabf21,{105,0,103,111},{17,20+70}}, //73 UpMiss
	
	{GABF_ArcMain_gabf22,{0,0,109,104},{24,18+70}}, //74 RightMiss
	{GABF_ArcMain_gabf22,{109,0,106,104},{26,18+70}}, //75 RightMiss

	{GABF_ArcMain_dead0, {    0,    0, 105, 112},{   3,  23+70}}, // 76 dead0 1
	{GABF_ArcMain_dead0, {  105,    0, 100, 112},{   0,  23+70}}, // 77 dead0 2
	{GABF_ArcMain_dead0, {    0,  112, 100, 114},{   0,  25+70}}, // 78 dead0 3
	{GABF_ArcMain_dead0, {  100,  112,  99, 114},{   0,  24+70}}, // 79 dead0 4
	{GABF_ArcMain_dead1, {    0,    0,  99, 114},{   0,  25+70}}, // 80 dead1 1
	{GABF_ArcMain_dead1, {   99,    0,  99, 114},{   0,  25+70}}, // 81 dead1 2
	{GABF_ArcMain_dead1, {    0,  114,  99, 114},{   0,  25+70}}, // 82 dead1 3
	{GABF_ArcMain_dead1, {   99,  114,  99, 113},{   0,  23+70}}, // 83 dead1 4
	{GABF_ArcMain_dead2, {    0,    0,  97, 108},{   0,  19+70}}, // 84 dead2 1
	{GABF_ArcMain_dead2, {   97,    0,  98, 104},{   5,  16+70}}, // 85 dead2 2
	{GABF_ArcMain_dead2, {    0,  108, 106,  90},{  18,   0+70}}, // 86 dead2 3
	{GABF_ArcMain_dead2, {  106,  108, 107,  94},{  18,   5+70}}, // 87 dead2 4
	{GABF_ArcMain_dead3, {    0,    0, 107,  95},{  17,   6+70}}, // 88 dead3 1
	{GABF_ArcMain_dead4, {    0,    0, 108,  98},{  17,   6+70}}, // 89 dead4 1
	{GABF_ArcMain_dead4, {  108,    0, 108,  98},{  17,   6+70}}, // 90 dead4 2
	{GABF_ArcMain_dead4, {    0,   98, 108,  98},{  17,   6+70}}, // 91 dead4 3
	{GABF_ArcMain_dead4, {  108,   98, 109,  98},{  17,   6+70}}, // 92 dead4 4
	{GABF_ArcMain_dead5, {    0,    0, 109,  98},{  17,   6+70}}, // 93 dead5 1
	{GABF_ArcMain_dead5, {  109,    0, 108,  98},{  17,   6+70}}, // 94 dead5 2
	{GABF_ArcMain_dead5, {    0,   98, 108,  98},{  17,   6+70}}, // 95 dead5 3
	{GABF_ArcMain_dead5, {  108,   98, 108,  98},{  17,   6+70}}, // 96 dead5 4
	{GABF_ArcMain_dead6, {    0,    0, 108,  98},{  17,   6+70}}, // 97 dead6 1
	{GABF_ArcMain_dead6, {  108,    0, 108,  98},{  17,   6+70}}, // 98 dead6 2
	{GABF_ArcMain_dead7, {    0,    0, 108,  98},{  17,   6+70}}, // 99 dead7 1
	{GABF_ArcMain_dead7, {  108,    0, 108,  98},{  17,   6+70}}, // 100 dead7 2
	{GABF_ArcMain_dead7, {    0,   98, 108,  98},{  17,   6+70}}, // 101 dead7 3
	{GABF_ArcMain_dead7, {  108,   98, 109,  98},{  17,   6+70}}, // 102 dead7 4
	{GABF_ArcMain_dead8, {    0,    0, 109,  98},{  17,   6+70}}, // 103 dead8 1
	{GABF_ArcMain_dead8, {  109,    0, 108,  98},{  17,   6+70}}, // 104 dead8 2
	{GABF_ArcMain_dead8, {    0,   98, 108,  98},{  17,   6+70}}, // 105 dead8 3
	{GABF_ArcMain_dead8, {  108,   98, 108,  98},{  17,   6+70}}, // 106 dead8 4
	{GABF_ArcMain_dead9, {    0,    0, 108,  98},{  17,   6+70}}, // 107 dead9 1
	{GABF_ArcMain_dead9, {  108,    0, 108,  98},{  17,   6+70}}, // 108 dead9 2
};


static const Animation char_gabf_anim[PlayerAnim_Max] = {
	{2, (const u8[]){ 0, 1, 2, 3, 4, 5, 6, 6, 6, 6, ASCR_LOOP}}, //CharAnim_Idle
	{2, (const u8[]){ 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_Left
	{2, (const u8[]){ 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_LeftAlt
	{2, (const u8[]){ 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_Down
	{2, (const u8[]){ 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_DownAlt
	{2, (const u8[]){ 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_Up
	{2, (const u8[]){ 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_UpAlt
	{2, (const u8[]){ 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_Right
	{2, (const u8[]){ 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_RightAlt
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}},   //CharAnim_UnGrow
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}},   //CharAnim_UnShrink
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}},   //CharAnim_Sing
	{2, (const u8[]){ 16, 68, 68, 69, ASCR_BACK, 1}}, //PlayerAnim_LeftMiss
	{2, (const u8[]){ 28, 70, 70, 71, ASCR_BACK, 1}}, //PlayerAnim_DownMiss
	{2, (const u8[]){ 45, 72, 72, 73, ASCR_BACK, 1}}, //PlayerAnim_UpMiss
	{2, (const u8[]){ 56, 74, 74, 75, ASCR_BACK, 1}}, //PlayerAnim_RightMiss
	{2, (const u8[]){ 7, 8, 9, 10, 11, 12, 13, 14, 15, ASCR_CHGANI, CharAnim_Idle}}, //PlayerAnim_Peace
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}}, //PlayerAnim_Sweat
	{0, (const u8[]){ASCR_CHGANI, PlayerAnim_Death0}}, //PlayerAnim_Dead0 (legacy, unused)
	{0, (const u8[]){ASCR_CHGANI, PlayerAnim_Death1}}, //PlayerAnim_Dead1 (legacy, unused)
	{0, (const u8[]){ASCR_CHGANI, PlayerAnim_Death1}}, //PlayerAnim_Dead2 (legacy, unused)
	{0, (const u8[]){ASCR_CHGANI, PlayerAnim_Death1}}, //PlayerAnim_Dead3 (legacy, unused)
	{0, (const u8[]){ASCR_CHGANI, PlayerAnim_Death1}}, //PlayerAnim_Dead4 (legacy, unused)
	{0, (const u8[]){ASCR_CHGANI, PlayerAnim_Death1}}, //PlayerAnim_Dead5 (legacy, unused)
	{0, (const u8[]){ASCR_CHGANI, PlayerAnim_Death1}}, //PlayerAnim_Dead6 (legacy, unused)
	{0, (const u8[]){ASCR_CHGANI, PlayerAnim_Death1}}, //PlayerAnim_Dead7 (legacy, unused)
	{2, (const u8[]){76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, ASCR_CHGANI, PlayerAnim_Death1}}, //PlayerAnim_Death0
	{2, (const u8[]){89, 90, 91, 92, 93, 94, 95, 96, 97, 98, ASCR_LOOP}},           //PlayerAnim_Death1
	{2, (const u8[]){99, 100, 101, 102, 103, 104, 105, 106, 107, 108, ASCR_BACK, 1}},      //PlayerAnim_Death2
};




//gabf player functions (gabf.c/3dgabf.c layout)
void Char_GABF_SetFrame(void *user, u8 frame)
{
	Char_GABF *this = (Char_GABF*)user;
	
	//Check if this is a new frame
	if (frame != this->frame)
	{
		//Check if new art shall be loaded
		const CharFrame *cframe = &char_gabf_frame[this->frame = frame];
		if (cframe->tex != this->tex_id)
			Gfx_LoadTex(&this->tex, this->arc_ptr[this->tex_id = cframe->tex], 0);
	}
}

void Char_GABF_Tick(Character *character)
{
	Char_GABF *this = (Char_GABF*)character;

	//Perform idle dance
	//When play_full is true, sing/miss poses run to their ASCR_CHGANI Idle
	//at the end of the script instead of being cut early by the sing_end timer
	boolean is_sing = (character->animatable.anim == CharAnim_Left ||
	                   character->animatable.anim == CharAnim_LeftAlt ||
	                   character->animatable.anim == CharAnim_Down ||
	                   character->animatable.anim == CharAnim_DownAlt ||
	                   character->animatable.anim == CharAnim_Up ||
	                   character->animatable.anim == CharAnim_UpAlt ||
	                   character->animatable.anim == CharAnim_Right ||
	                   character->animatable.anim == CharAnim_RightAlt ||
	                   character->animatable.anim == PlayerAnim_LeftMiss ||
	                   character->animatable.anim == PlayerAnim_DownMiss ||
	                   character->animatable.anim == PlayerAnim_UpMiss ||
	                   character->animatable.anim == PlayerAnim_RightMiss);
	if ((!this->play_full || !is_sing) &&
	    (character->pad_held & (INPUT_LEFT | INPUT_DOWN | INPUT_UP | INPUT_RIGHT)) == 0)
		Character_PerformIdle(character);

	//Retry screen
	if (character->animatable.anim >= PlayerAnim_Dead3)
	{
		//Tick skull fragments
		if (this->skull_scale)
		{
			SkullFragment *frag = this->skull;
			size_t i;
			for (i = 0; i < 15; i++, frag++)
			{
				//Draw fragment
				RECT frag_src = {
					(i & 1) ? 112 : 96,
					(i >> 1) << 4,
					16,
					16
				};
				fixed_t skull_dim = (FIXED_DEC(16,1) * this->skull_scale) >> 6;
				fixed_t skull_rad = skull_dim >> 1;
				RECT_FIXED frag_dst = {
					character->x + (((fixed_t)frag->x << FIXED_SHIFT) >> 3) - skull_rad - stage.camera.x,
					character->y + (((fixed_t)frag->y << FIXED_SHIFT) >> 3) - skull_rad - stage.camera.y,
					skull_dim,
					skull_dim,
				};
				Stage_DrawTex(&this->tex_retry, &frag_src, &frag_dst, FIXED_MUL(stage.camera.zoom, stage.bump), FIXED_DEC(100,100), stage.camera.angle);
				
				//Move fragment
				frag->x += frag->xsp;
				frag->y += ++frag->ysp;
			}
			
			//Decrease scale
			this->skull_scale--;
		}
		
		//Draw input options
		u8 input_scale = 16 - this->skull_scale;
		if (input_scale > 16)
			input_scale = 0;
		
		RECT button_src = {
			 0, 96,
			16, 16
		};
		RECT_FIXED button_dst = {
			character->x - FIXED_DEC(32,1) - stage.camera.x,
			character->y - FIXED_DEC(88,1) - stage.camera.y,
			(FIXED_DEC(16,1) * input_scale) >> 4,
			FIXED_DEC(16,1),
		};
		
		//Cross - Retry
		Stage_DrawTex(&this->tex_retry, &button_src, &button_dst, FIXED_MUL(stage.camera.zoom, stage.bump), FIXED_DEC(100,100), stage.camera.angle);
		
		//Circle - Blueball
		button_src.x = 16;
		button_dst.y += FIXED_DEC(56,1);
		Stage_DrawTex(&this->tex_retry, &button_src, &button_dst, FIXED_MUL(stage.camera.zoom, stage.bump), FIXED_DEC(100,100), stage.camera.angle);
		
		u8 retry_frame;
		
		if (character->animatable.anim == PlayerAnim_Dead6)
		{
			// Selected retry: play 3 -> 4 -> 5 -> 0 once
			if (this->confirm_frame < 24)
			{
				retry_frame = 3 + (this->confirm_frame >> 3);
				this->confirm_frame++;
			}
			else
			{
				retry_frame = 0;
			}
		}
		else
		{
			// Idle
			retry_frame = 1 + (this->retry_bump >> 2);
			
			if (retry_frame >= 3)
				retry_frame = 0;
			
			if (++this->retry_bump >= 55)
				this->retry_bump = 0;
			
			// Reset confirm animation when not selected
			this->confirm_frame = 0;
		}
		
		RECT retry_src = {
			(retry_frame & 1) ? 48 : 0,
			(retry_frame >> 1) << 5,
			48,
			32
		};
		RECT_FIXED retry_dst = {
			character->x -  FIXED_DEC(7,1) - stage.camera.x,
			character->y - FIXED_DEC(92,1) - stage.camera.y,
			FIXED_DEC(48,1),
			FIXED_DEC(32,1),
		};
		Stage_DrawTex(&this->tex_retry, &retry_src, &retry_dst, FIXED_MUL(stage.camera.zoom, stage.bump), FIXED_DEC(100,100), stage.camera.angle);
	}
	
	//Animate and draw character
	Animatable_Animate(&character->animatable, (void*)this, Char_GABF_SetFrame);
	Character_Draw(character, &this->tex, &char_gabf_frame[this->frame]);
}

void Char_GABF_SetAnim(Character *character, u8 anim)
{
	//Perform animation checks
	if (anim == PlayerAnim_Death0)
	{
		//Begin death: adjust focus
		character->focus_x = FIXED_DEC(0,1);
		character->focus_y = FIXED_DEC(-40,1);
		character->focus_zoom = FIXED_DEC(125,100);
	}
	
	//Set animation
	Animatable_SetAnim(&character->animatable, anim);
	Character_CheckStartSing(character);

	//When play_full is enabled, hold sing/miss poses until the script
	//reaches its trailing ASCR_CHGANI Idle instead of expiring via sing_end
	if (((Char_GABF*)character)->play_full &&
	    (anim == CharAnim_Left ||
	     anim == CharAnim_LeftAlt ||
	     anim == CharAnim_Down ||
	     anim == CharAnim_DownAlt ||
	     anim == CharAnim_Up ||
	     anim == CharAnim_UpAlt ||
	     anim == CharAnim_Right ||
	     anim == CharAnim_RightAlt ||
	     anim == PlayerAnim_LeftMiss ||
	     anim == PlayerAnim_DownMiss ||
	     anim == PlayerAnim_UpMiss ||
	     anim == PlayerAnim_RightMiss))
		character->sing_end = FIXED_DEC(0x7FFF,1);
}

void Char_GABF_SetPlayFull(Character *character, boolean play_full)
{
	((Char_GABF*)character)->play_full = play_full;
}

void Char_GABF_Free(Character *character)
{
	Char_GABF *this = (Char_GABF*)character;
	
	//Free art
	Mem_Free(this->arc_main);
	Mem_Free(this->arc_dead);
}

Character *Char_GABF_New(fixed_t x, fixed_t y, fixed_t scale)
{
	//Allocate gabf object
	Char_GABF *this = Mem_Alloc(sizeof(Char_GABF));
	if (this == NULL)
	{
		sprintf(error_msg, "[Char_GABF_New] Failed to allocate gabf object");
		ErrorLock();
		return NULL;
	}
	
	//Initialize character
	this->character.tick = Char_GABF_Tick;
	this->character.set_anim = Char_GABF_SetAnim;
	this->character.free = Char_GABF_Free;
	
	Animatable_Init(&this->character.animatable, char_gabf_anim);
	Character_Init((Character*)this, x, y);
	
	//Set character information
	this->character.spec = CHAR_SPEC_MISSANIM;
	this->character.death_simple = true;
	
	memcpy(this->character.health_i, char_gabf_icons, sizeof(char_gabf_icons));

	//health bar color
	this->character.health_bar = 0xFF29B5D6;
	
	this->character.focus_x = FIXED_DEC(-50,1);
	this->character.focus_y = FIXED_DEC(-65,1);
	this->character.focus_zoom = FIXED_DEC(1,1);
	
	this->character.size = FIXED_MUL(FIXED_DEC(100,100),scale);
	
	//Load art
	this->arc_main = IO_Read("\\PCHAR\\GABF.ARC;1");
	this->arc_dead = IO_Read("\\PCHAR\\GABFDED.ARC;1");
	
	const char **pathp = (const char *[]){
		"gabf0.tim", //GABF_ArcMain_gabf0
		"gabf1.tim", //GABF_ArcMain_gabf1
		"gabf2.tim", //GABF_ArcMain_gabf2
		"gabf3.tim", //GABF_ArcMain_gabf3
		"gabf4.tim", //GABF_ArcMain_gabf4
		"gabf5.tim", //GABF_ArcMain_gabf5
		"gabf6.tim", //GABF_ArcMain_gabf6
		"gabf7.tim", //GABF_ArcMain_gabf7
		"gabf8.tim", //GABF_ArcMain_gabf8
		"gabf9.tim", //GABF_ArcMain_gabf9
		"gabf10.tim", //GABF_ArcMain_gabf10
		"gabf11.tim", //GABF_ArcMain_gabf11
		"gabf12.tim", //GABF_ArcMain_gabf12
		"gabf13.tim", //GABF_ArcMain_gabf13
		"gabf14.tim", //GABF_ArcMain_gabf14
		"gabf15.tim", //GABF_ArcMain_gabf15
		"gabf16.tim", //GABF_ArcMain_gabf16
		"gabf17.tim", //GABF_ArcMain_gabf17
		"gabf18.tim", //GABF_ArcMain_gabf18
		"gabf19.tim", //GABF_ArcMain_gabf19
		"gabf20.tim", //GABF_ArcMain_gabf20
		"gabf21.tim", //GABF_ArcMain_gabf21
		"gabf22.tim", //GABF_ArcMain_gabf22
		NULL
	};
	IO_Data *arc_ptr = this->arc_ptr;
	for (; *pathp != NULL; pathp++)
		*arc_ptr++ = Archive_Find(this->arc_main, *pathp);
	
	pathp = (const char *[]){
		"dead0.tim",  //GABF_ArcMain_Dead0
		"dead1.tim",  //GABF_ArcMain_Dead1
		"dead2.tim",  //GABF_ArcMain_Dead2
		"dead3.tim",  //GABF_ArcMain_Dead3
		"dead4.tim",  //GABF_ArcMain_Dead4
		"dead5.tim",  //GABF_ArcMain_Dead5
		"dead6.tim",  //GABF_ArcMain_Dead6
		"dead7.tim",  //GABF_ArcMain_Dead7
		"dead8.tim",  //GABF_ArcMain_Dead8
		"dead9.tim",  //GABF_ArcMain_Dead9
		"retry.tim",  //GABF_ArcMain_Retry
		NULL
	};
	for (; *pathp != NULL; pathp++)
		*arc_ptr++ = Archive_Find(this->arc_dead, *pathp);
	
	Gfx_LoadTex(&this->tex_retry, this->arc_ptr[GABF_ArcMain_retry], 0);

	//Initialize render state
	this->tex_id = this->frame = 0xFF;
	this->retry_bump = 0;
	this->confirm_frame = 0;
	this->play_full = true;

	//Copy skull fragments
	memcpy(this->skull, char_gabf_skull, sizeof(char_gabf_skull));
	this->skull_scale = 64;
	{
		SkullFragment *frag = this->skull;
		size_t i;
		for (i = 0; i < 15; i++, frag++)
		{
			//Randomize trajectory
			frag->xsp += RandomRange(-4, 4);
			frag->ysp += RandomRange(-2, 2);
		}
	}
	
	//FlxTrail-style trail (inactive by default, auto VRAM on first capture)
	Character_TrailConfigure((Character*)this, true, -1, -1, 4, 24,
		FIXED_DEC(3,10), FIXED_DEC(69,1000));
	Character_GhostSetNoHealthbarColor((Character*)this, true);
	Character_TrailSetActive((Character*)this, false);
	
	//Death sounds into this player's own bank (missing files are skipped)
	Character_LoadVagSound((Character*)this, CHARACTER_VAG_DEATH0, "\\SOUNDS\\DEATH0.VAG;1");
	Character_LoadVagSound((Character*)this, CHARACTER_VAG_DEATH2, "\\SOUNDS\\DEATH2.VAG;1");
	
	//Miss sounds into this player's own bank (a random one plays per miss)
	Character_LoadVagSound((Character*)this, CHARACTER_VAG_MISS0, "\\SOUNDS\\MISS1.VAG;1");
	Character_LoadVagSound((Character*)this, CHARACTER_VAG_MISS1, "\\SOUNDS\\MISS2.VAG;1");
	Character_LoadVagSound((Character*)this, CHARACTER_VAG_MISS2, "\\SOUNDS\\MISS3.VAG;1");
	
	return (Character*)this;
}

