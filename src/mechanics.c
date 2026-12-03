/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/
#include "mechanics.h"
	
#include "psx.h"

#include "pad.h"
#include "random.h"
#include "stage.h"

#ifndef INPUT_TRIGGER
#define INPUT_TRIGGER (PAD_L2 | PAD_R2)
#endif

#include "mechanics.h"

typedef struct
{
	int dedcounter;
	int blendmode;
	int isdying;
	int canHitPendulum;
	int hitPendulum;
	int hitcooldown;
	int skippedFirstPendulum;
} PendulumState;

TypingState typing = {0};
PendulumState pendulum = {0};

void Mechanics_Reset(void)
{
	memset(&pendulum, 0, sizeof(pendulum));
	memset(&typing, 0, sizeof(typing));
}

static int Mechanic_Type_GetSym(int i)
{
	switch (i)
	{
		case 0: return typing.symbol1;
		case 1: return typing.symbol2;
		case 2: return typing.symbol3;
		case 3: return typing.symbol4;
		case 4: return typing.symbol5;
		case 5: return typing.symbol6;
		case 6: return typing.symbol7;
		case 7: return typing.symbol8;
		case 8: return typing.symbol9;
		default: return 0;
	}
}

static void Mechanic_Type_SetSym(int i, int v)
{
	switch (i)
	{
		case 0: typing.symbol1 = v; break;
		case 1: typing.symbol2 = v; break;
		case 2: typing.symbol3 = v; break;
		case 3: typing.symbol4 = v; break;
		case 4: typing.symbol5 = v; break;
		case 5: typing.symbol6 = v; break;
		case 6: typing.symbol7 = v; break;
		case 7: typing.symbol8 = v; break;
		case 8: typing.symbol9 = v; break;
		default: break;
	}
}

void Mechanic_Pendulum()
{
	RECT screen_src = {0, 0, 320, 240};
	if (pendulum.dedcounter >= 1 && pendulum.dedcounter <= 5)
		pendulum.blendmode = 3;
	else if (pendulum.dedcounter >= 6 && pendulum.dedcounter <= 9)
		pendulum.blendmode = 0;
	else if (pendulum.dedcounter >= 10 && pendulum.dedcounter <= 13)
		pendulum.blendmode = 1;
	else if (pendulum.dedcounter == 14)
		stage.player_state[0].health = -0x7000; //die

	//FntPrint("step %d canHit %d hit %d skipped %d isdying %d ded %d", stage.song_step, hitPendulum, hitcooldown, skippedFirstPendulum, isdying, dedcounter);
	if (pendulum.dedcounter < 0)
		pendulum.dedcounter = 0;

	if (pendulum.dedcounter > 0)
		Gfx_BlendRect(&screen_src, 255, 0, 0, pendulum.blendmode);
				
	if (pendulum.isdying == 10)
	{
		pendulum.dedcounter ++;
		pendulum.isdying = 0;

	}
	if (pendulum.canHitPendulum && !pendulum.hitPendulum)
		pendulum.isdying += 1;

	if (pendulum.hitPendulum && pendulum.dedcounter >= 0 && pendulum.isdying < 9)
		pendulum.hitcooldown ++;

	if (pendulum.hitcooldown == 1)
		pendulum.dedcounter -= 1;

	//case 9: //play gf hypnotised thing 1 idle
	 //case 12; //play gf fully hypno idle
				
	if (pad_state.press & INPUT_TRIGGER) {
		if (pendulum.canHitPendulum) 
		{
			pendulum.canHitPendulum = false;
			pendulum.hitPendulum = true;
		} 
	}

	switch (stage.song_step % 16) 
	{	
		case 2:
			pendulum.canHitPendulum = false;
			if (!pendulum.hitPendulum) {
				if (pendulum.skippedFirstPendulum)
					pendulum.hitcooldown = 0;
				else
					pendulum.skippedFirstPendulum = true;
			}
			else
				pendulum.hitPendulum = false;
			break;
		case 7:
			pendulum.canHitPendulum = true;
			pendulum.isdying = 0;
			break;
		case 10:
			pendulum.canHitPendulum = false;
			if (!pendulum.hitPendulum) {
				if (pendulum.skippedFirstPendulum)
					pendulum.hitcooldown = 0;
				else
					pendulum.skippedFirstPendulum = true;
			}
			else
				pendulum.hitPendulum = false;
			break;
		case 15:
			pendulum.canHitPendulum = true;
			pendulum.isdying = 0;
			break;
	}
}

void Mechanic_Type()
{
	// Generate the sequence before drawing it.  Runs even when istyping is 0
	// (called at the event step so symbols exist before typing begins).
	if (typing.generatesymbols)
	{
		typing.symbolcount = (typing.difficulty == 1) ? RandomRange(5, 9) : RandomRange(3, 7);
		for (int i = 0; i < typing.symbolcount; i++)
			Mechanic_Type_SetSym(i, RandomRange(1, 10));
		for (int i = typing.symbolcount; i < 9; i++)
			Mechanic_Type_SetSym(i, 0);
		typing.generatesymbols = 0;
	}

	if (!typing.istyping)
		return;

	if (stage.state != StageState_Play)
	{
		typing.istyping = 0;
		return;
	}

	RECT screen_src = {0, 0, 320, 240};

	// Line sprite (at 120, 120 in the unown sheet) used to indicate untyped symbols
	RECT line_src = {120, 120, 60, 60};

	// Draw the symbols (easy: 3-7, hard: 5-9)
	if (typing.symbolcount < 3)
		typing.symbolcount = (typing.difficulty == 1) ? 5 : 3;

	for (int i = 0; i < typing.symbolcount; i++)
	{
		int val = Mechanic_Type_GetSym(i);
		RECT sym_src = {0, 0, 60, 60};
		if (val != 0)
		{
			sym_src.x = ((val - 1) % 4) * 60;
			sym_src.y = ((val - 1) / 4) * 60;
		}
		else
		{
			// Untyped/empty slot uses the line sprite
			sym_src.x = 120;
			sym_src.y = 120;
		}

		RECT_FIXED sym_dst = {FIXED_DEC(-123 + i * 30, 1), FIXED_DEC(-60, 1), FIXED_DEC(30, 1), FIXED_DEC(30, 1)};

		Stage_DrawTex(&stage.tex_unown, &sym_src, &sym_dst, stage.bump ? stage.bump : FIXED_DEC(100,100), FIXED_DEC(100,100), stage.camera.hudangle);

		// Draw a line sprite under symbols that have not been typed yet
		if (typing.istyping && i >= typing.typingselect)
		{
			RECT_FIXED line_dst = {sym_dst.x, sym_dst.y + FIXED_DEC(60, 1), FIXED_DEC(30, 1), FIXED_DEC(30, 1)};
			Stage_DrawTex(&stage.tex_unown, &line_src, &line_dst, stage.bump ? stage.bump : FIXED_DEC(100,100), FIXED_DEC(100,100), stage.camera.hudangle);
		}
	}

	//some checks
	if (typing.istyping) {
		typing.typingtimer ++;
		// Match the established stage mechanic path: submit the blend after
		// the prompt sprites, once per active typing frame.
		Gfx_BlendRect(&screen_src, 255, 0, 0, 0);
	}
	else {
		typing.typingtimer = 0;
		for (int i = 0; i < 9; i++)
			Mechanic_Type_SetSym(i, 0);
		typing.symbolcount = 0;
	}

	//too slow bitch lmao (seconds from event, default 15s = 900 frames)
	{
		int __limit = typing.timelimit > 0 ? typing.timelimit : 900;
		if (typing.istyping && typing.typingtimer >= __limit)
		{
			typing.istyping = 0;
			typing.typingselect = 0;
			for (int i = 0; i < 9; i++)
				Mechanic_Type_SetSym(i, 0);
			typing.symbolcount = 0;
			// Let the normal Stage_Tick death state machine handle the transition.
			// Zero is intentional: the old negative sentinel was clamped by some
			// HUD/player paths and could leave the song in a frozen play state.
			stage.player_state[0].health = 0;
			return;
		}
	}

	//input -> buttonselect (l counts as both l1/l2, r counts as both r1/r2)
	if (pad_state.press & PAD_UP)
		typing.buttonselect = 1;	//dpad u
	else if (pad_state.press & PAD_DOWN)
		typing.buttonselect = 2;	//dpad d
	else if (pad_state.press & PAD_LEFT)
		typing.buttonselect = 3;	//dpad l
	else if (pad_state.press & PAD_RIGHT)
		typing.buttonselect = 4;	//dpad r
	else if (pad_state.press & PAD_CROSS)
		typing.buttonselect = 5;	//x
	else if (pad_state.press & PAD_CIRCLE)
		typing.buttonselect = 6;	//o
	else if (pad_state.press & PAD_SQUARE)
		typing.buttonselect = 7;	//square
	else if (pad_state.press & PAD_TRIANGLE)
		typing.buttonselect = 8;	//triangle
	else if (pad_state.press & (PAD_L1 | PAD_L2))
		typing.buttonselect = 9;	//l
	else if (pad_state.press & (PAD_R1 | PAD_R2))
		typing.buttonselect = 10;	//r
	else
		typing.buttonselect = 0;

	//advance typing progress
	if (typing.istyping && typing.buttonselect != 0 && typing.typingselect < typing.symbolcount)
	{
		if (typing.buttonselect == Mechanic_Type_GetSym(typing.typingselect))
		{
			typing.typingselect++;
			if (typing.typingselect >= typing.symbolcount)
			{
				typing.istyping = 0;
				typing.typingselect = 0;
			}
		}
	}

}

void Mechanic_Type_Easy()
{
	typing.difficulty = 0;
	Mechanic_Type();
}

void Mechanic_Type_Hard()
{
	typing.difficulty = 1;
	Mechanic_Type();
}

void Mechanic_EasyType() { Mechanic_Type_Easy(); }
void Mechanic_HardType() { Mechanic_Type_Hard(); }
void Mechanic_TypeEasy() { Mechanic_Type_Easy(); }
void Mechanic_TypeHard() { Mechanic_Type_Hard(); }
