#include "marvin.h"

#include "../mem.h"
#include "../archive.h"
#include "../stage.h"
#include "../main.h"

//Marvin player types
enum
{
	Marvin_ArcMain_marvin0,
	Marvin_ArcMain_marvin1,
	Marvin_ArcMain_marvin2,
	Marvin_ArcMain_marvin3,
	Marvin_ArcMain_marvin4,
	Marvin_ArcMain_marvin5,
	Marvin_ArcMain_marvin6,
	Marvin_ArcMain_marvin7,
	Marvin_ArcMain_marvin8,
	Marvin_ArcMain_dead0,
	Marvin_ArcMain_dead1,
	Marvin_ArcMain_dead2,
	Marvin_ArcMain_dead3,
	Marvin_ArcMain_dead4,
	Marvin_ArcMain_dead5,
	Marvin_ArcMain_dead6,
	Marvin_ArcMain_dead7,
	Marvin_ArcMain_dead8,
	Marvin_ArcMain_dead9,
	Marvin_ArcMain_dead10,
	Marvin_ArcMain_dead11,
	Marvin_ArcMain_dead12,
	Marvin_ArcMain_dead13,

	Marvin_ArcMain_Retry,

	Marvin_ArcMain_Max,
};

typedef struct
{
	//Character base structure
	Character character;
	
	//Render data and state
	IO_Data arc_main, arc_dead;
	IO_Data arc_ptr[Marvin_ArcMain_Max];
	
	Gfx_Tex tex, tex_retry;
	u8 frame, tex_id;
	
	u8 retry_bump;
} Char_Marvin;

//Marvin character definitions
static const u16 char_marvin_icons[2][4] = {
	{0,0,36,36},
	{36,0,36,36}
};

static const CharFrame char_marvin_frame[] = {
	{Marvin_ArcMain_marvin0,{0,0,83,114},{47,24+110}}, //0 Left
	{Marvin_ArcMain_marvin0,{83,0,83,114},{46,24+110}}, //1 Left
	{Marvin_ArcMain_marvin0,{166,0,83,115},{44,25+110}}, //2 Left
	{Marvin_ArcMain_marvin0,{0,115,83,115},{44,25+110}}, //3 Left
	
	{Marvin_ArcMain_marvin1,{0,0,97,86},{38,0+110}}, //4 Down
	{Marvin_ArcMain_marvin1,{97,0,94,89},{37,3+110}}, //5 Down
	{Marvin_ArcMain_marvin1,{0,89,92,92},{36,5+110}}, //6 Down
	
	{Marvin_ArcMain_marvin2,{0,0,65,132},{1,42+110}}, //7 Up
	{Marvin_ArcMain_marvin2,{65,0,64,132},{1,42+110}}, //8 Up
	{Marvin_ArcMain_marvin2,{129,0,65,131},{2,41+110}}, //9 Up
	{Marvin_ArcMain_marvin3,{0,0,65,131},{2,41+110}}, //10 Up
	
	{Marvin_ArcMain_marvin4,{0,0,93,114},{15,25+110}}, //11 Right
	{Marvin_ArcMain_marvin4,{93,0,94,114},{17,25+110}}, //12 Right
	{Marvin_ArcMain_marvin4,{0,114,94,114},{18,25+110}}, //13 Right
	
	{Marvin_ArcMain_marvin5,{0,0,93,115},{27,26+110}}, //14 Idle
	{Marvin_ArcMain_marvin5,{93,0,92,115},{26,26+110}}, //15 Idle
	{Marvin_ArcMain_marvin5,{0,115,92,116},{26,26+110}}, //16 Idle
	{Marvin_ArcMain_marvin5,{92,115,92,116},{26,26+110}}, //17 Idle
	{Marvin_ArcMain_marvin6,{0,0,92,116},{26,26+110}}, //18 Idle
	
	{Marvin_ArcMain_marvin7,{0,0,92,115},{26,26+110}}, //19 Talk
	{Marvin_ArcMain_marvin7,{92,0,92,115},{26,26+110}}, //20 Talk
	{Marvin_ArcMain_marvin7,{0,115,92,115},{26,26+110}}, //21 Talk
	{Marvin_ArcMain_marvin7,{92,115,92,115},{26,26+110}}, //22 Talk
	{Marvin_ArcMain_marvin8,{0,0,92,115},{26,26+110}}, //23 Talk
	
	{Marvin_ArcMain_dead0, {  0,  0,191, 84}, {47,24+110}}, //24 dead 1
	{Marvin_ArcMain_dead0, {  0, 84,191, 84}, {47,24+110}}, //25 dead 2
	{Marvin_ArcMain_dead0, {  0,169,191, 85}, {47,25+110}}, //26 dead 3
	{Marvin_ArcMain_dead1, {  0,  0,191, 85}, {47,25+110}}, //27 dead 4
	{Marvin_ArcMain_dead1, {  0, 85,191, 85}, {47,25+110}}, //28 dead 5
	{Marvin_ArcMain_dead2, {  0,  0,190, 87}, {46,27+110}}, //29 dead 6
	{Marvin_ArcMain_dead2, {  0, 87,190, 87}, {46,27+110}}, //30 dead 7
	{Marvin_ArcMain_dead3, {  0,  0,190, 87}, {46,27+110}}, //31 dead 8
	{Marvin_ArcMain_dead3, {  0, 88,189, 88}, {46,28+110}}, //32 dead 9
	{Marvin_ArcMain_dead4, {  0,  0,189, 88}, {46,28+110}}, //33 dead 10
	{Marvin_ArcMain_dead4, {  0, 88,189, 88}, {46,28+110}}, //34 dead 11
	{Marvin_ArcMain_dead5, {  0,  0,189, 88}, {46,28+110}}, //35 dead 12
	{Marvin_ArcMain_dead5, {  0, 88,189, 88}, {46,28+110}}, //36 dead 13
	{Marvin_ArcMain_dead6, {  0,  0,189, 88}, {46,28+110}}, //37 dead 14
	{Marvin_ArcMain_dead6, {  0, 88,189, 88}, {46,28+110}}, //38 dead 15
	{Marvin_ArcMain_dead7, {  0,  0,189, 88}, {46,28+110}}, //39 dead 16
	{Marvin_ArcMain_dead7, {  0, 88,189, 88}, {46,28+110}}, //40 dead 17
	{Marvin_ArcMain_dead8, {  0,  0,189, 88}, {46,28+110}}, //41 dead 18
	{Marvin_ArcMain_dead8, {  0, 88,189, 85}, {46,25+110}}, //42 dead 19
	{Marvin_ArcMain_dead9, {  0,  0,189, 85}, {46,25+110}}, //43 dead 20
	{Marvin_ArcMain_dead9, {  0, 85,191, 84}, {47,24+110}}, //44 dead 21
	{Marvin_ArcMain_dead9, {  0,170,191, 84}, {47,24+110}}, //45 dead 22
	{Marvin_ArcMain_dead10, {  0,  0,191, 84}, {47,24+110}}, //46 dead 23
	{Marvin_ArcMain_dead10, {  0, 84,191, 84}, {47,24+110}}, //47 dead 24
	{Marvin_ArcMain_dead10, {  0,168,191, 84}, {47,24+110}}, //48 dead 25
	{Marvin_ArcMain_dead11, {  0,  0,191, 84}, {47,24+110}}, //49 dead 26
	{Marvin_ArcMain_dead11, {  0, 84,191, 84}, {47,24+110}}, //50 dead 27
	{Marvin_ArcMain_dead11, {  0,168,191, 84}, {47,24+110}}, //51 dead 28
	{Marvin_ArcMain_dead12, {  0,  0,191, 84}, {47,24+110}}, //52 dead 29
	{Marvin_ArcMain_dead12, {  0, 84,191, 84}, {47,24+110}}, //53 dead 30
	{Marvin_ArcMain_dead12, {  0,168,191, 84}, {47,24+110}}, //54 dead 31
	{Marvin_ArcMain_dead13, {  0,  0,191, 84}, {47,24+110}}, //55 dead 32
};

static const Animation char_marvin_anim[PlayerAnim_Max] = {
	{2, (const u8[]){ 14, 15, 16, 17, 18,  ASCR_CHGANI, CharAnim_Idle}},	//CharAnim_Idle
	{2, (const u8[]){ 0, 1, 2, 3,  ASCR_BACK, 1}},				//CharAnim_Left
	{2, (const u8[]){ 19, 20, 21, 22, 23,  ASCR_BACK, 1}},		//CharAnim_LeftAlt
	{2, (const u8[]){ 4, 5, 6,  ASCR_BACK, 1}},					//CharAnim_Down
	{2, (const u8[]){ 19, 20, 21, 22, 23,  ASCR_BACK, 1}},		//CharAnim_DownAlt
	{2, (const u8[]){ 7, 8, 9, 10,  ASCR_BACK, 1}},				//CharAnim_Up
	{2, (const u8[]){ 19, 20, 21, 22, 23,  ASCR_BACK, 1}},		//CharAnim_UpAlt
	{2, (const u8[]){ 11, 12, 13,  ASCR_BACK, 1}},				//CharAnim_Right
	{2, (const u8[]){ 19, 20, 21, 22, 23,  ASCR_BACK, 1}},		//CharAnim_RightAlt
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}},				//CharAnim_UnGrow
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}},				//CharAnim_UnShrink
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}},				//CharAnim_Sing
	{2, (const u8[]){ 0, 1, 2, 3,  ASCR_BACK, 1}},				//PlayerAnim_LeftMiss
	{2, (const u8[]){ 4, 5, 6,  ASCR_BACK, 1}},					//PlayerAnim_DownMiss
	{2, (const u8[]){ 7, 8, 9, 10,  ASCR_BACK, 1}},				//PlayerAnim_UpMiss
	{2, (const u8[]){ 11, 12, 13,  ASCR_BACK, 1}},				//PlayerAnim_RightMiss
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}},		//PlayerAnim_Peace
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}},		//PlayerAnim_Sweat
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}},		//PlayerAnim_Dead0
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}},		//PlayerAnim_Dead1
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}},		//PlayerAnim_Dead2
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}},		//PlayerAnim_Dead3
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}},		//PlayerAnim_Dead4
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}},		//PlayerAnim_Dead5
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}},		//PlayerAnim_Dead6
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}},		//PlayerAnim_Dead7
	{1, (const u8[]){24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, ASCR_CHGANI, PlayerAnim_Death1}},		//PlayerAnim_Death0
	{1, (const u8[]){24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, ASCR_LOOP}},							//PlayerAnim_Death1
	{1, (const u8[]){24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, ASCR_BACK, 1}},						//PlayerAnim_Death2

};

//Marvin player functions
void Char_Marvin_SetFrame(void *user, u8 frame)
{
	Char_Marvin *this = (Char_Marvin*)user;
	
	//Check if this is a new frame
	if (frame != this->frame)
	{
		//Check if new art shall be loaded
		const CharFrame *cframe = &char_marvin_frame[this->frame = frame];
		if (cframe->tex != this->tex_id)
			Gfx_LoadTex(&this->tex, this->arc_ptr[this->tex_id = cframe->tex], 0);
	}
}

void Char_Marvin_Tick(Character *character)
{
	Char_Marvin *this = (Char_Marvin*)character;
	
	//Handle animation updates
	if ((character->pad_held & (INPUT_LEFT | INPUT_DOWN | INPUT_UP | INPUT_RIGHT)) == 0 ||
	    (character->animatable.anim != CharAnim_Left &&
	     character->animatable.anim != CharAnim_LeftAlt &&
	     character->animatable.anim != CharAnim_Down &&
	     character->animatable.anim != CharAnim_DownAlt &&
	     character->animatable.anim != CharAnim_Up &&
	     character->animatable.anim != CharAnim_UpAlt &&
	     character->animatable.anim != CharAnim_Right &&
	     character->animatable.anim != CharAnim_RightAlt))
		Character_CheckEndSing(character);
	
	if (stage.flag & STAGE_FLAG_JUST_STEP)
	{
		//Perform idle dance
		if (Animatable_Ended(&character->animatable) &&
			(character->animatable.anim != CharAnim_Left &&
		     character->animatable.anim != CharAnim_LeftAlt &&
		     character->animatable.anim != PlayerAnim_LeftMiss &&
		     character->animatable.anim != CharAnim_Down &&
		     character->animatable.anim != CharAnim_DownAlt &&
		     character->animatable.anim != PlayerAnim_DownMiss &&
		     character->animatable.anim != CharAnim_Up &&
		     character->animatable.anim != CharAnim_UpAlt &&
		     character->animatable.anim != PlayerAnim_UpMiss &&
		     character->animatable.anim != CharAnim_Right &&
		     character->animatable.anim != CharAnim_RightAlt &&
		     character->animatable.anim != PlayerAnim_RightMiss) &&
			(stage.song_step & 0x7) == 0)
			character->set_anim(character, CharAnim_Idle);
	}
	
	//Retry screen prompt while Death1 loops or Death2 confirms
	//(submitted before the sprite so it draws in front of it)
	if (character->animatable.anim == PlayerAnim_Death1 ||
	    character->animatable.anim == PlayerAnim_Death2)
	{
		//Draw input options
		RECT button_src = {
			 0, 96,
			16, 16
		};
		RECT_FIXED button_dst = {
			character->x - FIXED_DEC(32,1) - stage.camera.x,
			character->y - FIXED_DEC(88,1) - stage.camera.y,
			FIXED_DEC(16,1),
			FIXED_DEC(16,1),
		};
		
		//Cross - Retry
		Stage_DrawTex(&this->tex_retry, &button_src, &button_dst, FIXED_MUL(stage.camera.zoom, stage.bump), FIXED_DEC(100,100), stage.camera.angle);
		
		//Circle - Blueball
		button_src.x = 16;
		button_dst.y += FIXED_DEC(56,1);
		Stage_DrawTex(&this->tex_retry, &button_src, &button_dst, FIXED_MUL(stage.camera.zoom, stage.bump), FIXED_DEC(100,100), stage.camera.angle);
		
		//Draw 'RETRY' (idle blink)
		u8 retry_frame = 1 + (this->retry_bump >> 2);
		if (retry_frame >= 3)
			retry_frame = 0;
		
		if (++this->retry_bump >= 55)
			this->retry_bump = 0;
		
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
	Animatable_Animate(&character->animatable, (void*)this, Char_Marvin_SetFrame);
	Character_Draw(character, &this->tex, &char_marvin_frame[this->frame]);
}

void Char_Marvin_SetAnim(Character *character, u8 anim)
{
	Char_Marvin *this = (Char_Marvin*)character;
	
	//Perform animation checks
	switch (anim)
	{
		case PlayerAnim_Death0:
			character->focus_x = FIXED_DEC(0,1);
			character->focus_y = FIXED_DEC(-70,1);
			character->focus_zoom = FIXED_DEC(125,100);
			break;
	}
	
	//Set animation
	Animatable_SetAnim(&character->animatable, anim);
	Character_CheckStartSing(character);
}

void Char_Marvin_Free(Character *character)
{
	Char_Marvin *this = (Char_Marvin*)character;
	
	//Free art
	Mem_Free(this->arc_main);
	Mem_Free(this->arc_dead);
}

Character *Char_Marvin_New(fixed_t x, fixed_t y, fixed_t scale)
{
	//Allocate marvin object
	Char_Marvin *this = Mem_Alloc(sizeof(Char_Marvin));
	if (this == NULL)
	{
		sprintf(error_msg, "[Char_Marvin_New] Failed to allocate marvin object");
		ErrorLock();
		return NULL;
	}
	
	//Initialize character
	this->character.tick = Char_Marvin_Tick;
	this->character.set_anim = Char_Marvin_SetAnim;
	this->character.free = Char_Marvin_Free;
	
	Animatable_Init(&this->character.animatable, char_marvin_anim);
	Character_Init((Character*)this, x, y);
	
	//Set character information
	this->character.spec = CHAR_SPEC_MISSANIM;
	this->character.death_simple = true;
	
	memcpy(this->character.health_i, char_marvin_icons, sizeof(char_marvin_icons));
	
	//health bar color
	this->character.health_bar = 0xFFFF0101;
	
	this->character.focus_x = FIXED_DEC(-50,1);
	this->character.focus_y = FIXED_DEC(-115,1);
	this->character.focus_zoom = FIXED_DEC(1,1);
	
	this->character.size = FIXED_MUL(FIXED_DEC(110,100),scale);
	
	//Load art
	this->arc_main = IO_Read("\\PCHAR\\MARVIN.ARC;1");
	this->arc_dead = IO_Read("\\PCHAR\\MARDEAD.ARC;1");
	
	const char **pathp = (const char *[]){
		"marvin0.tim",
		"marvin1.tim",
		"marvin2.tim",
		"marvin3.tim",
		"marvin4.tim",
		"marvin5.tim",
		"marvin6.tim",
		"marvin7.tim",
		"marvin8.tim",
		NULL
	};
	IO_Data *arc_ptr = this->arc_ptr;
	for (; *pathp != NULL; pathp++)
		*arc_ptr++ = Archive_Find(this->arc_main, *pathp);
	
	pathp = (const char *[]){
		"dead0.tim", 
		"dead1.tim", 
		"dead2.tim", 
		"dead3.tim", 
		"dead4.tim", 
		"dead5.tim", 
		"dead6.tim", 
		"dead7.tim", 
		"dead8.tim", 
		"dead9.tim", 
		"dead10.tim", 
		"dead11.tim", 
		"dead12.tim", 
		"dead13.tim", 
		"retry.tim", 
		NULL
	};
	for (; *pathp != NULL; pathp++)
		*arc_ptr++ = Archive_Find(this->arc_dead, *pathp);
	
	//Load retry art from its table slot (bf-layout prompt: 48x32 RETRY +
	//16x16 buttons; flag must be 0 so pixels + CLUT actually upload)
	Gfx_LoadTex(&this->tex_retry, this->arc_ptr[Marvin_ArcMain_Retry], 0);
	
	//Initialize render state
	this->tex_id = this->frame = 0xFF;
	this->retry_bump = 0;
	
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
