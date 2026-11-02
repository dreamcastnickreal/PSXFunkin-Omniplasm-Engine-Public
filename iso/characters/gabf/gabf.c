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
	{GABF_ArcMain_gabf0, {    0,    0, 103, 102},{  26,  15}}, // 0 gabf0 1
	{GABF_ArcMain_gabf0, {  103,    0, 103, 106},{  26,  19}}, // 1 gabf0 2
	{GABF_ArcMain_gabf0, {    0,  106, 103, 108},{  21,  20}}, // 2 gabf0 3
	{GABF_ArcMain_gabf0, {  103,  106, 101, 108},{  17,  20}}, // 3 gabf0 4
	{GABF_ArcMain_gabf1, {    0,    0, 101, 108},{  17,  20}}, // 4 gabf1 1
	{GABF_ArcMain_gabf1, {  101,    0, 102, 108},{  18,  20}}, // 5 gabf1 2
	{GABF_ArcMain_gabf1, {    0,  108, 102, 108},{  18,  20}}, // 6 gabf1 3
	{GABF_ArcMain_gabf2, {    0,    0, 110, 107},{  27,  17}}, // 7 gabf2 1
	{GABF_ArcMain_gabf2, {  110,    0, 106, 109},{  21,  18}}, // 8 gabf2 2
	{GABF_ArcMain_gabf2, {    0,  109, 100, 110},{  20,  20}}, // 9 gabf2 3
	{GABF_ArcMain_gabf2, {  100,  109,  97, 110},{  18,  19}}, // 10 gabf2 4
	{GABF_ArcMain_gabf3, {    0,    0,  96, 110},{  17,  19}}, // 11 gabf3 1
	{GABF_ArcMain_gabf3, {   96,    0,  96, 111},{  17,  20}}, // 12 gabf3 2
	{GABF_ArcMain_gabf3, {    0,  111,  96, 110},{  16,  19}}, // 13 gabf3 3
	{GABF_ArcMain_gabf3, {   96,  111,  98, 111},{  20,  20}}, // 14 gabf3 4
	{GABF_ArcMain_gabf4, {    0,    0,  97, 109},{  17,  18}}, // 15 gabf4 1
	{GABF_ArcMain_gabf5, {    0,    0, 123, 111},{  27,  21}}, // 16 gabf5 1
	{GABF_ArcMain_gabf5, {  123,    0, 123, 110},{  18,  20}}, // 17 gabf5 2
	{GABF_ArcMain_gabf5, {    0,  111, 121, 111},{  14,  21}}, // 18 gabf5 3
	{GABF_ArcMain_gabf5, {  121,  111, 123, 111},{  15,  21}}, // 19 gabf5 4
	{GABF_ArcMain_gabf6, {    0,    0, 124, 111},{  16,  21}}, // 20 gabf6 1
	{GABF_ArcMain_gabf6, {  124,    0, 125, 111},{  16,  21}}, // 21 gabf6 2
	{GABF_ArcMain_gabf6, {    0,  111, 125, 111},{  15,  21}}, // 22 gabf6 3
	{GABF_ArcMain_gabf6, {  125,  111, 107, 110},{   8,  20}}, // 23 gabf6 4
	{GABF_ArcMain_gabf7, {    0,    0, 101, 111},{   2,  21}}, // 24 gabf7 1
	{GABF_ArcMain_gabf7, {  101,    0,  99, 111},{  -1,  21}}, // 25 gabf7 2
	{GABF_ArcMain_gabf7, {    0,  111, 102, 110},{   2,  19}}, // 26 gabf7 3
	{GABF_ArcMain_gabf7, {  102,  111, 102, 107},{   9,  17}}, // 27 gabf7 4
	{GABF_ArcMain_gabf8, {    0,    0, 113,  92},{  25,  -1}}, // 28 gabf8 1
	{GABF_ArcMain_gabf8, {  113,    0, 118,  97},{  26,   3}}, // 29 gabf8 2
	{GABF_ArcMain_gabf8, {    0,   97, 119,  99},{  27,   5}}, // 30 gabf8 3
	{GABF_ArcMain_gabf8, {  119,   97, 119, 100},{  26,   6}}, // 31 gabf8 4
	{GABF_ArcMain_gabf9, {    0,    0, 119, 100},{  26,   6}}, // 32 gabf9 1
	{GABF_ArcMain_gabf9, {  119,    0, 119, 100},{  26,   6}}, // 33 gabf9 2
	{GABF_ArcMain_gabf9, {    0,  100, 119, 100},{  26,   6}}, // 34 gabf9 3
	{GABF_ArcMain_gabf9, {  119,  100, 119,  99},{  26,   5}}, // 35 gabf9 4
	{GABF_ArcMain_gabf10, {    0,    0, 119,  99},{  25,   5}}, // 36 gabf10 1
	{GABF_ArcMain_gabf10, {  119,    0, 119, 101},{  27,   7}}, // 37 gabf10 2
	{GABF_ArcMain_gabf10, {    0,  101, 102, 104},{  23,  11}}, // 38 gabf10 3
	{GABF_ArcMain_gabf10, {  102,  101,  99, 112},{  15,  20}}, // 39 gabf10 4
	{GABF_ArcMain_gabf11, {    0,    0,  99, 114},{  13,  21}}, // 40 gabf11 1
	{GABF_ArcMain_gabf11, {   99,    0,  99, 114},{  13,  20}}, // 41 gabf11 2
	{GABF_ArcMain_gabf11, {    0,  114,  98, 114},{  12,  21}}, // 42 gabf11 3
	{GABF_ArcMain_gabf11, {   98,  114,  94, 109},{  14,  17}}, // 43 gabf11 4
	{GABF_ArcMain_gabf12, {    0,    0,  99, 108},{  22,  15}}, // 44 gabf12 1
	{GABF_ArcMain_gabf13, {    0,    0,  96, 119},{  18,  20}}, // 45 gabf13 1
	{GABF_ArcMain_gabf13, {   96,    0, 101, 115},{  21,  17}}, // 46 gabf13 2
	{GABF_ArcMain_gabf13, {    0,  119, 102, 113},{  21,  16}}, // 47 gabf13 3
	{GABF_ArcMain_gabf13, {  102,  119, 102, 112},{  21,  15}}, // 48 gabf13 4
	{GABF_ArcMain_gabf14, {    0,    0, 102, 113},{  21,  15}}, // 49 gabf14 1
	{GABF_ArcMain_gabf14, {  102,    0, 103, 113},{  21,  15}}, // 50 gabf14 2
	{GABF_ArcMain_gabf14, {    0,  113, 104, 111},{  21,  14}}, // 51 gabf14 3
	{GABF_ArcMain_gabf14, {  104,  113, 107, 112},{  20,  15}}, // 52 gabf14 4
	{GABF_ArcMain_gabf15, {    0,    0, 100, 111},{  22,  14}}, // 53 gabf15 1
	{GABF_ArcMain_gabf15, {  100,    0,  91, 109},{  22,  12}}, // 54 gabf15 2
	{GABF_ArcMain_gabf15, {    0,  111, 100, 109},{  26,  13}}, // 55 gabf15 3
	{GABF_ArcMain_gabf16, {    0,    0, 106, 105},{  19,  15}}, // 56 gabf16 1
	{GABF_ArcMain_gabf16, {  106,    0, 101, 107},{  22,  17}}, // 57 gabf16 2
	{GABF_ArcMain_gabf16, {    0,  107,  99, 105},{  23,  15}}, // 58 gabf16 3
	{GABF_ArcMain_gabf16, {   99,  107,  99, 105},{  24,  15}}, // 59 gabf16 4
	{GABF_ArcMain_gabf17, {    0,    0,  99, 105},{  23,  15}}, // 60 gabf17 1
	{GABF_ArcMain_gabf17, {   99,    0,  98, 105},{  23,  15}}, // 61 gabf17 2
	{GABF_ArcMain_gabf17, {    0,  105,  99, 105},{  23,  15}}, // 62 gabf17 3
	{GABF_ArcMain_gabf17, {   99,  105,  99, 105},{  23,  15}}, // 63 gabf17 4
	{GABF_ArcMain_gabf18, {    0,    0,  99, 105},{  23,  15}}, // 64 gabf18 1
	{GABF_ArcMain_gabf18, {   99,    0,  95, 108},{  21,  18}}, // 65 gabf18 2
	{GABF_ArcMain_gabf18, {    0,  108,  94, 109},{  21,  20}}, // 66 gabf18 3
	{GABF_ArcMain_gabf18, {   94,  108, 100, 109},{  26,  20}}, // 67 gabf18 4
	{GABF_ArcMain_gabf19, {    0,    0, 117, 111},{  26,  21}}, // 68 gabf19 1
	{GABF_ArcMain_gabf19, {  117,    0, 118, 109},{  18,  20}}, // 69 gabf19 2
	{GABF_ArcMain_gabf20, {    0,    0, 102,  91},{  27,  15}}, // 70 gabf20 1
	{GABF_ArcMain_gabf20, {  102,    0,  97,  97},{  24,  20}}, // 71 gabf20 2
	{GABF_ArcMain_gabf21, {    0,    0, 105, 121},{  27,  21}}, // 72 gabf21 1
	{GABF_ArcMain_gabf21, {  105,    0, 103, 111},{  27,  14}}, // 73 gabf21 2
	{GABF_ArcMain_gabf22, {    0,    0, 109, 104},{  26,  20}}, // 74 gabf22 1
	{GABF_ArcMain_gabf22, {  109,    0, 106, 104},{  27,  20}}, // 75 gabf22 2

	{GABF_ArcMain_dead0, {    0,    0, 105, 112},{   3,  23}}, // 76 dead0 1
	{GABF_ArcMain_dead0, {  105,    0, 100, 112},{   0,  23}}, // 77 dead0 2
	{GABF_ArcMain_dead0, {    0,  112, 100, 114},{   0,  25}}, // 78 dead0 3
	{GABF_ArcMain_dead0, {  100,  112,  99, 114},{   0,  24}}, // 79 dead0 4
	{GABF_ArcMain_dead1, {    0,    0,  99, 114},{   0,  25}}, // 80 dead1 1
	{GABF_ArcMain_dead1, {   99,    0,  99, 114},{   0,  25}}, // 81 dead1 2
	{GABF_ArcMain_dead1, {    0,  114,  99, 114},{   0,  25}}, // 82 dead1 3
	{GABF_ArcMain_dead1, {   99,  114,  99, 113},{   0,  23}}, // 83 dead1 4
	{GABF_ArcMain_dead2, {    0,    0,  97, 108},{   0,  19}}, // 84 dead2 1
	{GABF_ArcMain_dead2, {   97,    0,  98, 104},{   5,  16}}, // 85 dead2 2
	{GABF_ArcMain_dead2, {    0,  108, 106,  90},{  18,   0}}, // 86 dead2 3
	{GABF_ArcMain_dead2, {  106,  108, 107,  94},{  18,   5}}, // 87 dead2 4
	{GABF_ArcMain_dead3, {    0,    0, 107,  95},{  17,   6}}, // 88 dead3 1
	{GABF_ArcMain_dead4, {    0,    0, 108,  98},{  18,  25}}, // 89 dead4 1
	{GABF_ArcMain_dead4, {  108,    0, 108,  98},{  18,  25}}, // 90 dead4 2
	{GABF_ArcMain_dead4, {    0,   98, 108,  98},{  18,  25}}, // 91 dead4 3
	{GABF_ArcMain_dead4, {  108,   98, 109,  98},{  18,  25}}, // 92 dead4 4
	{GABF_ArcMain_dead5, {    0,    0, 109,  98},{  18,  25}}, // 93 dead5 1
	{GABF_ArcMain_dead5, {  109,    0, 108,  98},{  18,  25}}, // 94 dead5 2
	{GABF_ArcMain_dead5, {    0,   98, 108,  98},{  18,  25}}, // 95 dead5 3
	{GABF_ArcMain_dead5, {  108,   98, 108,  98},{  18,  25}}, // 96 dead5 4
	{GABF_ArcMain_dead6, {    0,    0, 108,  98},{  18,  25}}, // 97 dead6 1
	{GABF_ArcMain_dead6, {  108,    0, 108,  98},{  18,  25}}, // 98 dead6 2
	{GABF_ArcMain_dead7, {    0,    0, 108,  98},{  18,  25}}, // 99 dead7 1
	{GABF_ArcMain_dead7, {  108,    0, 108,  98},{  18,  25}}, // 100 dead7 2
	{GABF_ArcMain_dead7, {    0,   98, 108,  98},{  18,  25}}, // 101 dead7 3
	{GABF_ArcMain_dead7, {  108,   98, 109,  98},{  18,  25}}, // 102 dead7 4
	{GABF_ArcMain_dead8, {    0,    0, 109,  98},{  18,  25}}, // 103 dead8 1
	{GABF_ArcMain_dead8, {  109,    0, 108,  98},{  18,  25}}, // 104 dead8 2
	{GABF_ArcMain_dead8, {    0,   98, 108,  98},{  18,  25}}, // 105 dead8 3
	{GABF_ArcMain_dead8, {  108,   98, 108,  98},{  18,  25}}, // 106 dead8 4
	{GABF_ArcMain_dead9, {    0,    0, 108,  98},{  18,  25}}, // 107 dead9 1
	{GABF_ArcMain_dead9, {  108,    0, 108,  98},{  18,  25}}, // 108 dead9 2
};


static const Animation char_gabf_anim[PlayerAnim_Max] = {
	{2, (const u8[]){ 0, 1, 2, 3, 4, 5, 6, ASCR_LOOP}}, //CharAnim_Idle
	{2, (const u8[]){ 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, ASCR_BACK, 1}}, //CharAnim_Left
	{2, (const u8[]){ 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, ASCR_BACK, 1}}, //CharAnim_LeftAlt
	{2, (const u8[]){ 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, ASCR_BACK, 1}}, //CharAnim_Down
	{2, (const u8[]){ 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, ASCR_BACK, 1}}, //CharAnim_DownAlt
	{2, (const u8[]){ 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, ASCR_BACK, 1}}, //CharAnim_Up
	{2, (const u8[]){ 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, ASCR_BACK, 1}}, //CharAnim_UpAlt
	{2, (const u8[]){ 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, ASCR_BACK, 1}}, //CharAnim_Right
	{2, (const u8[]){ 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, ASCR_BACK, 1}}, //CharAnim_RightAlt
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}},   //CharAnim_UnGrow
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}},   //CharAnim_UnShrink
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}},   //CharAnim_Sing
	{2, (const u8[]){ 16, 68, 68, 69, ASCR_BACK, 1}}, //PlayerAnim_LeftMiss
	{2, (const u8[]){ 28, 70, 70, 71, ASCR_BACK, 1}}, //PlayerAnim_DownMiss
	{2, (const u8[]){ 45, 72, 72, 73, ASCR_BACK, 1}}, //PlayerAnim_UpMiss
	{2, (const u8[]){ 56, 74, 74, 75, ASCR_BACK, 1}}, //PlayerAnim_RightMiss
	{2, (const u8[]){ 7, 8, 9, 10, 11, 12, 13, 14, 15, ASCR_BACK, 1}}, //PlayerAnim_Peace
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
	if ((character->pad_held & (INPUT_LEFT | INPUT_DOWN | INPUT_UP | INPUT_RIGHT)) == 0)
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
				Stage_DrawTex(&this->tex_retry, &frag_src, &frag_dst, FIXED_MUL(stage.camera.zoom, stage.bump), stage.camera.angle);
				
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
		Stage_DrawTex(&this->tex_retry, &button_src, &button_dst, FIXED_MUL(stage.camera.zoom, stage.bump), stage.camera.angle);
		
		//Circle - Blueball
		button_src.x = 16;
		button_dst.y += FIXED_DEC(56,1);
		Stage_DrawTex(&this->tex_retry, &button_src, &button_dst, FIXED_MUL(stage.camera.zoom, stage.bump), stage.camera.angle);
		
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
		Stage_DrawTex(&this->tex_retry, &retry_src, &retry_dst, FIXED_MUL(stage.camera.zoom, stage.bump), stage.camera.angle);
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

