/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#include "stage.h"
#include "mechanics.h"
#include "debug.h"
#include "mem.h"
#include "timer.h"
#include "audio.h"
#include "event.h"
#include "events.h"
#include "modchart.h"
#include "pad.h"
#include "main.h"
#include "random.h"
#include "mutil.h"
#include "debug.h"
#include "save.h"
#include "str.h"
#include "songswap.h"

#include "menu.h"
#include "pause.h"
#include "trans.h"
#include "loadscr.h"
#include "disc_build.h"

#include "object/combo.h"

#include <ctype.h>
#include "object/splash.h"

#include <string.h>
#include <stdint.h>

#include "disc_swap_disc1.h"
#include "disc_swap_disc2.h"
#include "disc_swap_disc3.h"
#include "disc_swap_disc4.h"

//Stage constants
//#define STAGE_NOHUD //Disable the HUD

int hudEnabled = 1;
int noteEnabled = 1;
int sb_health_offset = -64;
int playerNotesEnabled = 1;
int opponentNotesEnabled = 1;

// Add these helper functions (near Stage_NoteCount or similar utility functions)
static boolean Stage_ShouldDrawPlayerNotes(void)
{
    // Rotten middle respects hiding even in 2P
    if (stage.stage_id == StageId_6_2 && stage.song_step >= 1312 && stage.song_step <= 1824)
        return playerNotesEnabled != 0;
    if (stage.prefs.mode == StageMode_2P)
        return true;
    return playerNotesEnabled != 0;
}

static boolean Stage_ShouldDrawOpponentNotes(void)
{
    if (stage.stage_id == StageId_6_2 && stage.song_step >= 1312 && stage.song_step <= 1824)
        return opponentNotesEnabled != 0;
    if (stage.prefs.mode == StageMode_2P)
        return true;
    return opponentNotesEnabled != 0;
}

static boolean Stage_UsesCustomNoteDraw(void)
{
	return stage.stage_id == StageId_Max;
}

#include "note_def.h"
//Note pointers for the keys
static u16* note_key;
static u8 (*note_anims)[3];

//Stage definitions
boolean noteshake;
int bgx = 256;

static u32 Sounds[8];

#define STAGE_DEF_FIRST StageId_1_1
#define STAGE_DEF_COUNT StageId_Temp
// Per-disc content: DISCx_ONLY comes from Makefile -DDISCx_ONLY.
// Core characters/stages are always kept; disc-specific ones are guarded
// so SMALL_BUILD per-disc filtering actually drops code (gc-sections can
// only discard constructors unreferenced by these tables).
// Core characters/stages that exist on every disc
#include "character/bf.h"
#include "character/dad.h"
#include "character/gf.h"

#include "stage/week1.h"
#include "stage/dummy.h"
#include "stage/bvoid.h"

// Disc-specific character/stage includes
#if defined(DISC1_ONLY) || !defined(DISC2_ONLY) && !defined(DISC3_ONLY) && !defined(DISC4_ONLY)
// Disc 1 exclusives
#include "character/spook.h"
#include "character/monster.h"
#include "character/pico.h"

#include "stage/week2.h"
#include "stage/week3.h"
#endif

#if defined(DISC2_ONLY) || !defined(DISC1_ONLY) && !defined(DISC3_ONLY) && !defined(DISC4_ONLY)
// Disc 2 exclusives
#include "character/3dbf.h"
#include "character/gabf.h"
#include "character/exep3.h"
#include "character/ultram.h"
#include "character/ticking.h"

#include "stage/trio.h"
#include "stage/stars.h"
#endif

#if defined(DISC3_ONLY) || !defined(DISC1_ONLY) && !defined(DISC2_ONLY) && !defined(DISC4_ONLY)
// Disc 3 exclusives
#include "character/javier.h"
#include "character/gabf.h"

#include "stage/hill.h"
#endif

#if defined(DISC4_ONLY) || !defined(DISC1_ONLY) && !defined(DISC2_ONLY) && !defined(DISC3_ONLY)
// Disc 4 exclusives
#include "character/apple.h"
#include "character/marvin.h"
#include "character/orange.h"
#include "character/jerry.h"
#include "character/logan.h"

#include "stage/kitchen.h"
#include "stage/stars.h"
#endif

#undef STAGE_DEF_FIRST
#undef STAGE_DEF_COUNT
// Per-disc stage table sizes: each DISCx_ONLY build contains only its own
// songs, so the array is sized to that disc (universal keeps everything).
#if defined(DISC1_ONLY)
#define STAGE_DEF_FIRST StageId_1_1
#define STAGE_DEF_BASE StageId_1_1
#define STAGE_DEF_COUNT 10
#elif defined(DISC2_ONLY)
#define STAGE_DEF_FIRST StageId_4_1
#define STAGE_DEF_BASE StageId_4_1
#define STAGE_DEF_COUNT 10
#elif defined(DISC3_ONLY)
#define STAGE_DEF_FIRST StageId_5_1
#define STAGE_DEF_BASE StageId_5_1
#define STAGE_DEF_COUNT 3
#elif defined(DISC4_ONLY)
#define STAGE_DEF_FIRST StageId_6_1
#define STAGE_DEF_BASE StageId_6_1
#define STAGE_DEF_COUNT 6
#else
#define STAGE_DEF_FIRST StageId_1_1
#define STAGE_DEF_BASE StageId_1_1
#define STAGE_DEF_COUNT StageId_Temp
#endif

static const StageDef stage_defs[STAGE_DEF_COUNT] = {

	#if defined(DISC1_ONLY) || (!defined(DISC2_ONLY) && !defined(DISC3_ONLY) && !defined(DISC4_ONLY))
	#include "stagedef_disc1.h"
	#endif

	#if defined(DISC2_ONLY) || (!defined(DISC1_ONLY) && !defined(DISC3_ONLY) && !defined(DISC4_ONLY))
	#include "stagedef_disc2.h"
	#endif

	#if defined(DISC3_ONLY) || (!defined(DISC1_ONLY) && !defined(DISC2_ONLY) && !defined(DISC4_ONLY))
	#include "stagedef_disc3.h"
	#endif

	#if defined(DISC4_ONLY) || (!defined(DISC1_ONLY) && !defined(DISC2_ONLY) && !defined(DISC3_ONLY))
	#include "stagedef_disc4.h"
	#endif
};

static const StageDef *Stage_GetDef(StageId id)
{
	/* Per-disc builds only contain their own songs, so translate the
	 * universal StageId into a table index. Out-of-disc requests (e.g. a
	 * stale freeplay cursor after a cancelled swap) fall back to entry 0
	 * instead of reading past the array (which used to return a
	 * zero-filled def with song_name == NULL, so no chart/modchart/XA
	 * could ever load on discs 2-4). */
#if defined(DISC1_ONLY)
	if (id < StageId_1_1 || id > StageId_3_3)
		return &stage_defs[0];
	return &stage_defs[id - StageId_1_1];
#elif defined(DISC2_ONLY)
	if (id < StageId_4_1 || id > StageId_4_10)
		return &stage_defs[0];
	return &stage_defs[id - StageId_4_1];
#elif defined(DISC3_ONLY)
	if (id < StageId_5_1 || id > StageId_5_3)
		return &stage_defs[0];
	return &stage_defs[id - StageId_5_1];
#elif defined(DISC4_ONLY)
	if (id < StageId_6_1 || id > StageId_6_6)
		return &stage_defs[0];
	return &stage_defs[id - StageId_6_1];
#else
	/* Universal table is ordered exactly like StageId. */
	if (id < StageId_1_1 || id >= StageId_Temp)
		return &stage_defs[0];
	return &stage_defs[id];
#endif
}

// --- Character mapping (string name -> constructor) ---

#include "character_mapping.h"
#include <string.h>

typedef Character* (*CharCtor)(fixed_t x, fixed_t y, fixed_t scale);

typedef struct { const char *name; CharCtor ctor; } CharMapEntry;

static const CharMapEntry char_map[] =
{
	// Core characters available on every disc
	{"bf",        Char_BF_New},
	{"boyfriend", Char_BF_New},
	{"dad",       Char_Dad_New},
	{"gf",        Char_GF_New},
	{"girlfriend",Char_GF_New},
	
	// Disc-specific characters (conditionally included)
	#if defined(DISC1_ONLY) || !defined(DISC2_ONLY) && !defined(DISC3_ONLY) && !defined(DISC4_ONLY)
	// Disc 1 exclusives
	{"spook",     Char_Spook_New},
	{"monster",   Char_Monster_New},
	{"pico",      Char_Pico_New},
	#endif
	
	#if defined(DISC2_ONLY) || !defined(DISC1_ONLY) && !defined(DISC3_ONLY) && !defined(DISC4_ONLY)
	// Disc 2 exclusives
	{"3dbf",      Char_3DBF_New},
	{"threedebf", Char_3DBF_New},
	{"gabf",      Char_GABF_New},
	{"ticking",   Char_Ticking_New},
	{"exep3",     Char_ExeP3_New},
	{"ultram",    Char_UltraM_New},
	{"ultra",     Char_UltraM_New},
	#endif
	
	#if defined(DISC3_ONLY) || !defined(DISC1_ONLY) && !defined(DISC2_ONLY) && !defined(DISC4_ONLY)
	// Disc 2 exclusives
	{"gabf",      Char_GABF_New},
	{"javier",      Char_Javier_New},
	#endif
	
	#if defined(DISC4_ONLY) || !defined(DISC1_ONLY) && !defined(DISC2_ONLY) && !defined(DISC3_ONLY)
	// Disc 4 exclusives
	{"apple",     Char_Apple_New},
	{"marvin",     Char_Marvin_New},
	{"orange",    Char_Orange_New},
	{"jerry",     Char_Jerry_New},
	{"logan",     Char_Logan_New},
	#endif
	
	{NULL, NULL}
};

Character* CharMap_GetCharacterByName(const char *name)
{
	if (name == NULL)
		return NULL;

	for (const CharMapEntry *e = char_map; e->name != NULL; e++)
	{
		if (strcmp(name, e->name) == 0)
			return e->ctor(FIXED_DEC(60,1), FIXED_DEC(100,1), FIXED_DEC(1,1));
	}
	return NULL;
}

u8 CharMap_GetAnimationByName(const char *name, const char *prefix)
{
	(void)prefix;
	if (name == NULL)
		return CharAnim_Idle;

	if (strcmp(name, "idle") == 0)        return CharAnim_Idle;
	if (strcmp(name, "left") == 0)        return CharAnim_Left;
	if (strcmp(name, "down") == 0)        return CharAnim_Down;
	if (strcmp(name, "up") == 0)          return CharAnim_Up;
	if (strcmp(name, "right") == 0)       return CharAnim_Right;
	if (strcmp(name, "singLEFT") == 0)    return CharAnim_Left;
	if (strcmp(name, "singDOWN") == 0)    return CharAnim_Down;
	if (strcmp(name, "singUP") == 0)      return CharAnim_Up;
	if (strcmp(name, "singRIGHT") == 0)   return CharAnim_Right;
	if (strcmp(name, "singleft") == 0)    return CharAnim_Left;
	if (strcmp(name, "singdown") == 0)    return CharAnim_Down;
	if (strcmp(name, "singup") == 0)      return CharAnim_Up;
	if (strcmp(name, "singright") == 0)   return CharAnim_Right;
	if (strcmp(name, "leftalt") == 0)     return CharAnim_LeftAlt;
	if (strcmp(name, "downalt") == 0)     return CharAnim_DownAlt;
	if (strcmp(name, "upalt") == 0)       return CharAnim_UpAlt;
	if (strcmp(name, "rightalt") == 0)    return CharAnim_RightAlt;
	if (strcmp(name, "singLEFTalt") == 0) return CharAnim_LeftAlt;
	if (strcmp(name, "singDOWNalt") == 0) return CharAnim_DownAlt;
	if (strcmp(name, "singUPalt") == 0)   return CharAnim_UpAlt;
	if (strcmp(name, "singRIGHTalt") == 0)return CharAnim_RightAlt;

	return CharAnim_Idle;
}

// --- Stage background mapping (string name -> constructor) ---

typedef StageBack* (*BackCtor)(void);

typedef struct { const char *name; BackCtor ctor; } BackMapEntry;

static const BackMapEntry back_map[] =
{
	#if defined(DISC1_ONLY) || defined(DISC4_ONLY) || (!defined(DISC2_ONLY) && !defined(DISC3_ONLY))
	{"week1",    Back_Week1_New},
	#endif
	{"dummy",    Back_Dummy_New},
	{"bvoid",    Back_BVoid_New},
	#if defined(DISC1_ONLY) || !defined(DISC2_ONLY) && !defined(DISC3_ONLY) && !defined(DISC4_ONLY)
	{"week2",    Back_Week2_New},
	{"week3",    Back_Week3_New},
	#endif
	#if defined(DISC2_ONLY) || !defined(DISC1_ONLY) && !defined(DISC3_ONLY) && !defined(DISC4_ONLY)
	// Disc 2 exclusives (stars unused: all disc-2 songs use Dummy/Trio)
	{"trio",     Back_Trio_New},
	#endif
	#if defined(DISC3_ONLY) || !defined(DISC1_ONLY) && !defined(DISC2_ONLY) && !defined(DISC4_ONLY)
	// Disc 2 exclusives (stars unused: all disc-2 songs use Dummy/Trio)
	{"hill",     Back_Hill_New},
	#endif
	#if defined(DISC4_ONLY) || !defined(DISC1_ONLY) && !defined(DISC2_ONLY) && !defined(DISC3_ONLY)
	// Disc 4 exclusives
	{"kitchen",  Back_Kitchen_New},
	#endif
	{NULL, NULL}
};

StageBack* StageBackMap_GetByName(const char *name)
{
	if (name == NULL)
		return NULL;

	for (const BackMapEntry *e = back_map; e->name != NULL; e++)
	{
		if (strcmp(name, e->name) == 0)
			return e->ctor();
	}
	return NULL;
}

// --- Hot-swap character (single-character swap without changing stage) ---

static void Stage_FocusCharacter(Character *ch); // forward declaration
static Character *Stage_GetSectionFocusCharacter(void);

void Stage_HotSwapCharacter(u8 slot, Character *new_char)
{
	if (new_char == NULL)
		return;

	// Free old character and assign new one
	switch (slot)
	{
		case 0: // player (bf/pchar1)
			Character_Free(stage.player);
			stage.player = new_char;
			break;
		case 1: // opponent (dad/ochar1)
			Character_Free(stage.opponent);
			stage.opponent = new_char;
			break;
		case 2: // girlfriend (gchar)
			Character_Free(stage.gf);
			stage.gf = new_char;
			break;
		case 3: // opponent2 (ochar2)
			Character_Free(stage.opponent2);
			stage.opponent2 = new_char;
			break;
		case 4: // player2 (pchar2)
			Character_Free(stage.player2);
			stage.player2 = new_char;
			break;
		default:
			Character_Free(new_char);
			return;
	}

	// Update player_state character pointers based on play mode
	if (stage.prefs.mode == StageMode_Swap)
	{
		stage.player_state[0].character = stage.opponent;
		stage.player_state[1].character = stage.player;
	}
	else
	{
		stage.player_state[0].character = stage.player;
		stage.player_state[1].character = stage.opponent;
	}

	// Ensure fallback pointers
	if (stage.player_state[0].character == NULL)
		stage.player_state[0].character = stage.player;
	if (stage.player_state[1].character == NULL)
		stage.player_state[1].character = stage.opponent;

	// Recalculate camera target, including GF camera focus.
	if (stage.cur_section != NULL)
		Stage_FocusCharacter(Stage_GetSectionFocusCharacter());

	// Suppress false misses for a few frames after the swap
	stage.swap_grace_frames = 6;
}

static u8 Stage_NoteCount(void)
{
	return stage.keys * 2;
}

static int Stage_NoteTargetX(u8 note_index)
{
	if (stage.note.x == NULL)
		return 0;

	return stage.note.x[note_index];
}

static int Stage_NoteTargetY(u8 note_index)
{
	if (stage.note.y == NULL)
		return 0;

	return stage.note.y[note_index];
}

static int Stage_NoteVisualX(u8 note_index)
{
	if (stage.note.visual_ready)
		return stage.note.visual_x[note_index];
	//funkinmodchartpak: baked strum motion (moves scrolling arrows too,
	//because arrows are drawn relative to their strum). Zero when inactive.
	// Modchart offsets are in pixels; base is in fixed_t. Convert pixels -> fixed_t.
	return Stage_NoteTargetX(note_index) + (Modchart_GetX(note_index) << FIXED_SHIFT);
}

static int Stage_NoteVisualY(u8 note_index)
{
	if (stage.note.visual_ready)
		return stage.note.visual_y[note_index];
	// Modchart offsets are in pixels; base is in fixed_t. Convert pixels -> fixed_t.
	return Stage_NoteTargetY(note_index) + (Modchart_GetY(note_index) << FIXED_SHIFT);
}

static void Stage_SnapNoteVisualOffsets(void)
{
	for (u8 i = 0; i < Stage_NoteCount(); i++)
	{
		// Include modchart offsets in the cached positions
		stage.note.visual_x[i] = Stage_NoteTargetX(i) + (Modchart_GetX(i) << FIXED_SHIFT);
		stage.note.visual_y[i] = Stage_NoteTargetY(i) + (Modchart_GetY(i) << FIXED_SHIFT);
	}

	stage.note.visual_ready = true;
}

static int Stage_ApproachNoteOffset(int value, int target, u8 speed_mul)
{
	int diff = target - value;
	int step;

	if (diff == 0)
		return target;

	step = (diff * timer_dt * speed_mul) >> (FIXED_SHIFT + 3);
	if (step == 0)
		step = (diff > 0) ? 1 : -1;

	value += step;

	if ((step > 0 && value > target) || (step < 0 && value < target))
		return target;

	return value;
}

static int Stage_ApproachNoteOffsetWithinSteps(int value, int target, u8 steps_left)
{
	int diff = target - value;
	int frames_left;
	int step;

	if (diff == 0)
		return target;
	if (steps_left == 0 || timer_dt <= 0)
		return target;

	frames_left = FIXED_DIV(stage.step_time * steps_left, timer_dt) >> FIXED_SHIFT;
	if (frames_left < 1)
		frames_left = 1;

	step = diff / frames_left;
	if (step == 0)
		step = (diff > 0) ? 1 : -1;

	value += step;

	if ((step > 0 && value > target) || (step < 0 && value < target))
		return target;

	return value;
}

static void Stage_UpdateNoteVisualOffsets(void)
{
	if (!stage.note.visual_ready)
	{
		Stage_SnapNoteVisualOffsets();
		return;
	}

	// When modchart is active, update the cached positions every frame
	// to reflect the current modchart transformations
	if (Modchart_IsActive())
	{
		for (u8 i = 0; i < Stage_NoteCount(); i++)
		{
			stage.note.visual_x[i] = Stage_NoteTargetX(i) + (Modchart_GetX(i) << FIXED_SHIFT);
			stage.note.visual_y[i] = Stage_NoteTargetY(i) + (Modchart_GetY(i) << FIXED_SHIFT);
		}
	}
}

//Stage states
Stage stage;
#ifdef ENABLE_DEBUG
Debug debug;
#endif
static boolean stage_draw_clipped;

int drain = 0;
static fixed_t bg_note_offset_x[2] = {0, 0};
static fixed_t bg_note_offset_y[2] = {0, 0};
static fixed_t universal_back_x = FIXED_DEC(50,1);
static fixed_t universal_back_y = FIXED_DEC(32,1);
static int universal_note_x_buf[18];
static u8 cur_note_draw_player = 0;
//Triple Trouble applies the flipped note columns mid-song; tracked
//explicitly because stage.note.x always ends up on universal_note_x_buf
static boolean stage_46_flipped = false;

//Triple Trouble flips BF onto the left columns for steps 1296-2832.
//Single source of truth for the swap; the per-tick layout refresh
//(Stage_ConfigureNoteLayout) must honour it or the flip is reset to
//the normal setup every frame before input and drawing run.
static boolean Stage_TripleFlippedActive(void)
{
	return stage.stage_id == StageId_4_6 &&
		stage.song_step >= 1296 && stage.song_step <= 2832;
}

//Stage note functions
static u32 Stage_GetNoteType(Note* note)
{
	u32 note_xor = 0;
	u32 note_type = note->type;

	static u32 note_types[] = {NOTE_FLAG_SUSTAIN, NOTE_FLAG_SUSTAIN_END, NOTE_FLAG_ALT_ANIM, NOTE_FLAG_MINE, NOTE_FLAG_DANGER, NOTE_FLAG_STATIC, NOTE_FLAG_PHANTOM, NOTE_FLAG_POLICE, NOTE_FLAG_MAGIC, NOTE_FLAG_HIT, NOTE_FLAG_SLAM, NOTE_FLAG_HALF, NOTE_FLAG_ASBUD, NOTE_FLAG_YOSHI, NOTE_FLAG_GFSING, NOTE_FLAG_GFDUO, NOTE_FLAG_NOANIM};

	for (u32 i = 0; i < COUNT_OF(note_types); i++)
	{
		if (note_type & note_types[i])
			note_xor |= note_types[i];
	}

	note_type ^= note_xor;

	return note_type;
}

static void Stage_CheckAnimations(PlayerState *this, u8 type)
{
	if (this->character == NULL)
		return;

	Character_GhostAnimationRequest(this->character, type);
	this->character->set_anim(this->character, type);
}

static void Stage_CheckMissAnimation(PlayerState *this, u8 type)
{
	if (this->character == NULL)
		return;

	if (this->character->spec & CHAR_SPEC_MISSANIM)
		this->character->set_anim(this->character, note_anims[type % stage.keys][2]);
	else
		this->character->set_anim(this->character, note_anims[type % stage.keys][0]);
}

Character* Stage_ChangeChars(Character* oldcharacter, Character* newcharacter)
{
		oldcharacter->pad_held = 0;

		return newcharacter;
}

//Stage music functions
static void Stage_StartVocal(void)
{
	if (stage.stage_id == StageId_Max && stage.movie_is_playing)
	{
		stage.flag |= STAGE_FLAG_VOCAL_ACTIVE;
		return;
	}

	if (!(stage.flag & STAGE_FLAG_VOCAL_ACTIVE))
	{
		Audio_ChannelXA(stage.stage_def->music_channel);
		stage.flag |= STAGE_FLAG_VOCAL_ACTIVE;
	}
}

static void Stage_CutVocal(void)
{
	if (stage.stage_id == StageId_Max && stage.movie_is_playing)
	{
		stage.flag &= ~STAGE_FLAG_VOCAL_ACTIVE;
		return;
	}

	if (stage.flag & STAGE_FLAG_VOCAL_ACTIVE)
	{
		Audio_ChannelXA(stage.stage_def->music_channel + 1);
		stage.flag &= ~STAGE_FLAG_VOCAL_ACTIVE;
	}
}

//Stage camera functions
static void Stage_FocusCharacter(Character *ch)
{
	//Use character focus settings to update target position and zoom
	if (ch != NULL) {
		stage.camera.tx = ch->x + ch->focus_x + ((stage.state == StageState_Play) ? stage.camera.offset.x : 0);
		stage.camera.ty = ch->y + ch->focus_y + ((stage.state == StageState_Play) ? stage.camera.offset.y : 0);
		stage.camera.tz = FIXED_MUL(ch->focus_zoom, event.zoom);
	}
}

static Character *Stage_GetSectionFocusCharacter(void)
{
	if (stage.cur_section != NULL && (stage.cur_section->flag & SECTION_FLAG_GFFOCUS))
		return stage.gf != NULL ? stage.gf : stage.player;
	if (stage.cur_section != NULL && (stage.cur_section->flag & SECTION_FLAG_P1FOCUS))
		return stage.player != NULL ? stage.player : stage.opponent;
	if (stage.cur_section != NULL && (stage.cur_section->flag & SECTION_FLAG_P2FOCUS))
		return stage.player2 != NULL ? stage.player2 : stage.player;
	if (stage.cur_section != NULL && (stage.cur_section->flag & SECTION_FLAG_OPP2FOCUS))
		return stage.opponent2 != NULL ? stage.opponent2 : stage.opponent;
	if (stage.cur_section != NULL && (stage.cur_section->flag & SECTION_FLAG_OPPFOCUS))
		return stage.opponent != NULL ? stage.opponent : stage.player;
	return stage.player != NULL ? stage.player : stage.opponent;
}

static void Stage_ScrollCamera(void)
{
	if (stage.prefs.debug)
	{
		#ifdef ENABLE_DEBUG
		Debug_ScrollCamera();
		#endif
	}
	else if (stage.freecam)
	{
		if (pad_state.held & PAD_LEFT)
			stage.camera.x -= FIXED_DEC(2,1);
		if (pad_state.held & PAD_UP)
			stage.camera.y -= FIXED_DEC(2,1);
		if (pad_state.held & PAD_RIGHT)
			stage.camera.x += FIXED_DEC(2,1);
		if (pad_state.held & PAD_DOWN)
			stage.camera.y += FIXED_DEC(2,1);
		if (pad_state.held & PAD_TRIANGLE)
			stage.camera.zoom -= FIXED_DEC(1,100);
		if (pad_state.held & PAD_CROSS)
			stage.camera.zoom += FIXED_DEC(1,100);
	}
	else if (!stage.paused)
	{
		//Scroll based off current divisor
		stage.camera.x = lerp(stage.camera.x, stage.camera.tx, stage.camera.speed);
		stage.camera.y = lerp(stage.camera.y, stage.camera.ty, stage.camera.speed);
		stage.camera.zoom = lerp(stage.camera.zoom, FIXED_MUL(stage.camera.tz,stage.camera.offset.zoom), stage.camera.speed);
		stage.camera.angle = lerp(stage.camera.angle, stage.camera.ta << FIXED_SHIFT, stage.camera.speed);
		stage.camera.hudangle = lerp(stage.camera.hudangle, stage.camera.hudta << FIXED_SHIFT, stage.camera.speed);
	}

	//Update other camera stuff
	stage.camera.bzoom = FIXED_MUL(stage.camera.zoom, stage.bump);
}

static void Stage_DrawStartScreen(void)
{
	fixed_t fx, fy;

	fx = stage.camera.x;
	fy = stage.camera.y;

	RECT text_src = {0, 0, 128, 48};
	RECT_FIXED text_dst = {
		FIXED_DEC(bgx,1) - fx,
		FIXED_DEC(-32,1) - fy,
		FIXED_DEC(256,1) + FIXED_DEC(SCREEN_WIDEOADD,1),
		FIXED_DEC(96,1)
	};

	Stage_DrawTex(&stage.tex_strscr, &text_src, &text_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);

	fx = stage.camera.x;
	fy = stage.camera.y;

	RECT logo_src = {0, 48, 128, 94};
	RECT_FIXED logo_dst = {
		FIXED_DEC(-64,1) - FIXED_DEC(SCREEN_WIDEOADD,2) - fx,
		FIXED_DEC(-32,1) - fy,
		FIXED_DEC(128,1) + FIXED_DEC(SCREEN_WIDEOADD,1),
		FIXED_DEC(94,1)
	};
	Stage_DrawTex(&stage.tex_strscr, &logo_src, &logo_dst, stage.camera.bzoom, FIXED_DEC(100,100), stage.camera.angle);

	u8 st_col = 255;
	static const RECT st = {0, 0, 500, 500};
	stage.startscreen -= 2;
	if(stage.startscreen < 256)
		st_col = stage.startscreen;
	Gfx_BlendRect(&st, st_col, st_col, st_col, 2);

	if (stage.song_step == -30)
	{
		bgx = 256;
	}
	if (stage.song_step >= -22)
	{
		bgx -= 16;

		if (bgx <= -128)
			bgx = -128;
	}
}

//Stage section functions
static void Stage_ChangeBPM(u16 bpm, u64 step)
{
	//Update last BPM
	stage.last_bpm = bpm;

	//Update timing base
	if (stage.step_crochet)
		stage.time_base += FIXED_DIV(((fixed_t)step - (fixed_t)stage.step_base) << FIXED_SHIFT, stage.step_crochet);
	stage.step_base = step;

	//Get new crochet and times
	stage.step_crochet = ((fixed_t)bpm << FIXED_SHIFT) * 8 / 240; //15/12/24
	stage.step_time = FIXED_DIV(FIXED_DEC(12,1), stage.step_crochet);

	//Get new crochet based values
	stage.early_safe = stage.late_safe = stage.step_crochet / 6; //10 frames
	stage.late_sus_safe = stage.late_safe;
	stage.early_sus_safe = stage.early_safe * 2 / 5;
}

static Section *Stage_GetPrevSection(Section *section)
{
	if (section > stage.sections)
		return section - 1;
	return NULL;
}

static u64 Stage_GetSectionStart(Section *section)
{
	Section *prev = Stage_GetPrevSection(section);
	if (prev == NULL)
		return 0;
	return prev->end;
}

//Section scroll structure
typedef struct
{
	fixed_t start;   //Seconds
	fixed_t length;  //Seconds
	u64 start_step;  //Sub-steps
	u64 length_step; //Sub-steps

	fixed_t size; //Note height
} SectionScroll;

static void Stage_GetSectionScroll(SectionScroll *scroll, Section *section)
{
	//Get BPM
	u16 bpm = section->flag & SECTION_FLAG_BPM_MASK;

	//Get section step info
	scroll->start_step = Stage_GetSectionStart(section);
	scroll->length_step = section->end - scroll->start_step;

	//Get section time length
	scroll->length = (scroll->length_step * FIXED_DEC(15,1) / 12) * 24 / bpm;

	//Get note height
	scroll->size = FIXED_MUL(stage.speed, scroll->length * (12 * 150) / scroll->length_step) + FIXED_UNIT;
}

static Note *Stage_GetNotesEnd(void)
{
	return stage.notes + stage.num_notes;
}

void Stage_ClearPassedMovieNotes(void)
{
	Note *notes_end = Stage_GetNotesEnd();

	if (stage.cur_note == NULL)
		return;

	while (stage.cur_note < notes_end && stage.cur_note->pos != CHART_POS_END)
	{
		fixed_t note_fp = (fixed_t)stage.cur_note->pos << FIXED_SHIFT;
		if (note_fp > stage.note_scroll + stage.late_safe)
			break;

		stage.cur_note->type |= NOTE_FLAG_HIT;
		if ((stage.cur_note + 1) < notes_end)
			stage.cur_note++;
		else
			break;
	}
}

//Note hit detection
static u8 Stage_HitNote(PlayerState *this, u8 type, fixed_t offset)
{
	//Get hit type
	if (offset < 0)
		offset = -offset;

	u8 hit_type;
	if (offset > stage.late_safe * 9 / 11)
		hit_type = HitType_Shit;
	else if (offset > stage.late_safe * 7 / 11)
		hit_type = HitType_Bad;
	else if (offset > stage.late_safe * 3 / 11)
		hit_type = HitType_Good;
	else
		hit_type = HitType_Sick;

	//Increment combo and score
	this->combo++;

	static const s32 score_inc[] = {
		35, //SICK
		20, //GOOD
		10, //BAD
		 5, //SHIT
	};
	this->score += score_inc[hit_type];

	this->min_accuracy += 20;

	{
		static const u32 acc_inc[HitType_Count] = { 20, 34, 41, 48 };
		this->max_accuracy += acc_inc[hit_type];
	}
	this->refresh_accuracy = true;
	this->refresh_score = true;
	this->last_hit_type = hit_type;
	this->last_hit_lane = type % stage.keys;
	this->last_hit_timer = FIXED_DEC(12, 60);

	//Restore vocals and health
	Stage_StartVocal();
		this->health += 230;

	//Create combo object telling of our combo
	if (this->character != NULL)
	{
		Obj_Combo *combo = Obj_Combo_New(
			this->character->focus_x,
			this->character->focus_y,
			hit_type,
			this->combo >= 10 ? (u32)this->combo : 0xFFFFFFFF
		);
		if (combo != NULL)
			ObjectList_Add(&stage.objlist_fg, (Object*)combo);
	}

	//Create note splashes if SICK
	if (hit_type == HitType_Sick)
	{
		for (int i = 0; i < 3; i++)
		{
			//Create splash object - determine background based on player's hud field
			boolean splash_background = !this->hud; // If hud is true, splash is foreground; if hud is false, splash is background
			//Splash anchor must follow the live strum layout. Triple Trouble
			//swaps BF onto the flipped columns mid-song (tracked by
			//stage_46_flipped); resolve those columns explicitly while the
			//swap is active so bursts sit on the flipped BF receptors
			//instead of the normal BF setup.
			fixed_t splash_x = Stage_NoteVisualX(type) + stage.noteshakex;
			if (stage_46_flipped)
			{
				const int *flip_cols;
				switch (stage.keys)
				{
					case 5: flip_cols = note_x5k_flipped; break;
					case 6: flip_cols = note_x6k_flipped; break;
					case 7: flip_cols = note_x7k_flipped; break;
					case 9: flip_cols = note_x9k_flipped; break;
					default: flip_cols = note_x4k_flipped; break;
				}
				splash_x = flip_cols[type] + (stage.noteshakex >> FIXED_SHIFT);
				if (!this->hud)
					splash_x += universal_back_x;
			}
			Object *splash = (Object*)Obj_Splash_New(
					//Same base position as the strum (note-x), plus screen
					//shake so bursts track shaking receptors exactly
					splash_x,
					(Stage_NoteVisualY(type) * (stage.prefs.downscroll ? -1 : 1)) + stage.noteshakey,
					type % stage.keys,
					splash_background
				);

			if (splash != NULL)
			{
				//Add to appropriate list based on background/foreground
				if (splash_background)
					ObjectList_Add(&stage.objlist_bg, (Object*)splash);
				else
					ObjectList_Add(&stage.objlist_splash, (Object*)splash);
			}
		}
	}

	return hit_type;
}

static void Stage_MissNote(PlayerState *this)
{
	if (stage.str_cleanup_notes || stage.prefs.botplay)
		return;
	this->max_accuracy += 20;
	this->refresh_accuracy = true;
	this->miss += 1;
	this->refresh_miss = true;
	this->last_hit_timer = 0;

	if (this->combo)
	{
		//Kill combo
		if (stage.gf != NULL && this->combo > 5)
			stage.gf->set_anim(stage.gf, CharAnim_DownAlt); //Cry if we lost a large combo
		this->combo = 0;

		//Create combo object telling of our lost combo
		if (this->character != NULL)
		{
			Obj_Combo *combo = Obj_Combo_New(
				this->character->focus_x,
				this->character->focus_y,
				0xFF,
				0
			);
			if (combo != NULL)
				ObjectList_Add(&stage.objlist_fg, (Object*)combo);
		}
	}

	//Play a random miss sound from the missing player's own bank
	if (this->character != NULL)
	{
		u32 miss_addr = this->character->vag_sounds[CHARACTER_VAG_MISS0 + (u8)RandomRange(0, 2)];
		if (miss_addr != 0)
			Audio_PlaySound(miss_addr, 0x3fff);
	}
}

static void Static_tick()
{
	if (stage.hitstatic > 0)
	{
		RECT src = { 0, 0, 256, 256 };
		RECT dst = {
			0,
			stage.hitstatic * 10,
			330,
			250
		};
		if (stage.hitstatic > 7)
			Gfx_BlendTex(&stage.tex_static, &src, &dst, 10);
		else if (stage.hitstatic > 4)
			Gfx_DrawTex(&stage.tex_static, &src, &dst);
		else if (stage.hitstatic > 1)
			Gfx_BlendTex(&stage.tex_static, &src, &dst, 10);

		RECT src2 = { 0, 0, 256, 256 };
		RECT dst2 = {
			0,
			-248 + stage.hitstatic * 10,
			330,
			250
		};
		if (stage.hitstatic > 7)
			Gfx_BlendTex(&stage.tex_static, &src2, &dst2, 10);
		else if (stage.hitstatic > 4)
			Gfx_DrawTex(&stage.tex_static, &src2, &dst2);
		else if (stage.hitstatic > 1)
			Gfx_BlendTex(&stage.tex_static, &src2, &dst2, 10);

		stage.hitstatic -= 1;
	}
}

static void Stage_NoteCheck(PlayerState *this, u8 type)
{
	//Perform note check
	Note *notes_end = Stage_GetNotesEnd();
	for (Note *note = stage.cur_note; note < notes_end; note++)
	{
		if (note->type & NOTE_FLAG_ALTCHART)
			continue;
		u32 note_type = Stage_GetNoteType(note);

		if (!(note->type & (NOTE_FLAG_MINE | NOTE_FLAG_DANGER | NOTE_FLAG_STATIC | NOTE_FLAG_PHANTOM | NOTE_FLAG_POLICE | NOTE_FLAG_MAGIC)))
		{
			//Check if note can be hit
			fixed_t note_fp = (fixed_t)note->pos << FIXED_SHIFT;
			if (note_fp - stage.early_safe > stage.note_scroll)
				break;
			if (note_fp + stage.late_safe < stage.note_scroll)
				continue;
			if ((note->type & NOTE_FLAG_HIT) || (note_type % stage.max_keys) != type || (note->type & NOTE_FLAG_SUSTAIN))
				continue;

			//Hit the note
			note->type |= NOTE_FLAG_HIT;

		   Stage_CheckAnimations(this, note_anims[type % stage.keys][(note->type & NOTE_FLAG_ALT_ANIM) != 0]);

			u8 hit_type = Stage_HitNote(this, type, stage.note_scroll - note_fp);
			this->arrow_hitan[type % stage.keys] = stage.step_time;
			(void)hit_type;
			return;
		}
		else if (note->type & (NOTE_FLAG_DANGER))
		{
			//Check if danger can be hit
			fixed_t note_fp = (fixed_t)note->pos << FIXED_SHIFT;
			if (note_fp - (stage.late_safe * 3 / 5) > stage.note_scroll)
				break;
			if (note_fp + (stage.late_safe * 2 / 5) < stage.note_scroll)
				continue;
			if ((note->type & NOTE_FLAG_HIT) || (note_type % stage.max_keys) != type || (note->type & NOTE_FLAG_SUSTAIN))
				continue;

			//Hit the danger (beneficial: sing, don't play a miss animation)
			note->type |= NOTE_FLAG_HIT;
				this->health += 230;

			Stage_CheckAnimations(this, note_anims[type % stage.keys][(note->type & NOTE_FLAG_ALT_ANIM) != 0]);
			this->arrow_hitan[type % stage.keys] = -1;

			return;
		}
		else if (note->type & (NOTE_FLAG_STATIC))
		{
			//Check if static can be hit
			fixed_t note_fp = (fixed_t)note->pos << FIXED_SHIFT;
			if (note_fp - (stage.late_safe * 3 / 5) > stage.note_scroll)
				break;
			if (note_fp + (stage.late_safe * 2 / 5) < stage.note_scroll)
				continue;
			if ((note->type & NOTE_FLAG_HIT) || (note_type % stage.max_keys) != type || (note->type & NOTE_FLAG_SUSTAIN))
				continue;

			//Hit the static (harmless: sing, don't play a miss animation)
			note->type |= NOTE_FLAG_HIT;
				this->health += 230;

			Stage_CheckAnimations(this, note_anims[type % stage.keys][(note->type & NOTE_FLAG_ALT_ANIM) != 0]);
			this->arrow_hitan[type % stage.keys] = -1;

			return;
		}
		else if (note->type & (NOTE_FLAG_PHANTOM))
		{
			//Check if mine can be hit
			fixed_t note_fp = (fixed_t)note->pos << FIXED_SHIFT;
			if (note_fp - (stage.late_safe * 3 / 5) > stage.note_scroll)
				break;
			if (note_fp + (stage.late_safe * 2 / 5) < stage.note_scroll)
				continue;
			if ((note->type & NOTE_FLAG_HIT) || (note_type % stage.max_keys) != type || (note->type & NOTE_FLAG_SUSTAIN))
				continue;

			//Hit the mine
			note->type |= NOTE_FLAG_HIT;

			drain += 400;

			Stage_CheckMissAnimation(this, type);
			this->arrow_hitan[type % stage.keys] = -1;

			return;
		}
		else if (note->type & (NOTE_FLAG_POLICE))
		{
			//Check if mine can be hit
			fixed_t note_fp = (fixed_t)note->pos << FIXED_SHIFT;
			if (note_fp - (stage.late_safe * 3 / 5) > stage.note_scroll)
				break;
			if (note_fp + (stage.late_safe * 2 / 5) < stage.note_scroll)
				continue;
			if ((note->type & NOTE_FLAG_HIT) || (note_type % stage.max_keys) != type || (note->type & NOTE_FLAG_SUSTAIN))
				continue;

			//Hit the mine
			note->type |= NOTE_FLAG_HIT;

			this->health -= 2000;

			Stage_CheckMissAnimation(this, type);
			this->arrow_hitan[type % stage.keys] = -1;

			return;
		}
		else if (note->type & (NOTE_FLAG_MAGIC))
		{
			//Check if mine can be hit
			fixed_t note_fp = (fixed_t)note->pos << FIXED_SHIFT;
			if (note_fp - (stage.late_safe * 3 / 5) > stage.note_scroll)
				break;
			if (note_fp + (stage.late_safe * 2 / 5) < stage.note_scroll)
				continue;
			if ((note->type & NOTE_FLAG_HIT) || (note_type % stage.max_keys) != type || (note->type & NOTE_FLAG_SUSTAIN))
				continue;

			//Hit the mine
			note->type |= NOTE_FLAG_HIT;

			stage.camera.ta += RandomRange(45, 270);
			stage.camera.hudta += RandomRange(45, 270);

			Stage_CheckMissAnimation(this, type);
			this->arrow_hitan[type % stage.keys] = -1;

			return;
		}
		else
		{
			//Check if mine can be hit
			fixed_t note_fp = (fixed_t)note->pos << FIXED_SHIFT;
			if (note_fp - (stage.late_safe * 3 / 5) > stage.note_scroll)
				break;
			if (note_fp + (stage.late_safe * 2 / 5) < stage.note_scroll)
				continue;
			if ((note->type & NOTE_FLAG_HIT) || (note_type % stage.max_keys) != type || (note->type & NOTE_FLAG_SUSTAIN))
				continue;

			//Hit the mine
			note->type |= NOTE_FLAG_HIT;

			this->health -= 2000;

			Stage_CheckMissAnimation(this, type);
			this->arrow_hitan[type % stage.keys] = -1;

			return;
		}
	}

	//Missed a note
	this->arrow_hitan[type % stage.keys] = -1;
}

static void Stage_SustainCheck(PlayerState *this, u8 type)
{
	//Perform note check
	Note *notes_end = Stage_GetNotesEnd();
	for (Note *note = stage.cur_note; note < notes_end; note++)
	{
		if (note->type & NOTE_FLAG_ALTCHART)
			continue;
		u32 note_type = Stage_GetNoteType(note);
		//Check if note can be hit
		fixed_t note_fp = (fixed_t)note->pos << FIXED_SHIFT;
		if (note_fp - stage.early_sus_safe > stage.note_scroll)
			break;
		if (note_fp + stage.late_sus_safe < stage.note_scroll)
			continue;
		if ((note->type & NOTE_FLAG_HIT) || (note_type % stage.max_keys) != type || !(note->type & NOTE_FLAG_SUSTAIN))
			continue;

		// Hit sustain only if not in grace, otherwise allow without penalty animations
		note->type |= NOTE_FLAG_HIT;
		if (stage.swap_grace_frames == 0)
		{
			Stage_CheckAnimations(this, note_anims[type % stage.keys][(note->type & NOTE_FLAG_ALT_ANIM) != 0]);
		}

		Stage_StartVocal();
		if (!stage.movie_is_playing)
			this->health += 230;
		this->arrow_hitan[type % stage.keys] = stage.step_time;

	}
}

static void CheckNewScore()
{
	if (stage.prefs.mode != StageMode_2P && !stage.prefs.botplay)
	{
		 if (stage.player_state[0].score >= stage.prefs.savescore[stage.stage_id][stage.stage_diff])
			stage.prefs.savescore[stage.stage_id][stage.stage_diff] = stage.player_state[0].score;
	}
}

static void Stage_ProcessPlayer(PlayerState *this, Pad *pad, boolean playing)
{
	Note *notes_end = Stage_GetNotesEnd();

	//Handle player note presses
	if (!typing.istyping) {
		if (!stage.prefs.botplay) {
			if (playing)
			{
				u8 is_opponent = (this->character != NULL && this->character == stage.opponent) ? stage.keys : 0;

				this->pad_held = pad->held;
				if (this->character != NULL)
					this->character->pad_held = pad->held;
				this->pad_press = pad->press;

				//Advance cur_note past notes that are past their late-safe
				//window so all per-key checks below start from a later
				//position and scan fewer already-dead notes each frame.
				//Notes skipped here are past their timing window and cannot
				//be hit, so they are counted as misses instead of being
				//silently dropped (which previously made notes un-missable
				//once they scrolled past a certain point).
				{
					Note *notes_end = Stage_GetNotesEnd();
					while (stage.cur_note < notes_end && stage.cur_note->pos != CHART_POS_END)
					{
						fixed_t note_fp = (fixed_t)stage.cur_note->pos << FIXED_SHIFT;
						if (note_fp + stage.late_safe >= stage.note_scroll)
							break;

						Note *note = stage.cur_note;
						if (!(note->type & (NOTE_FLAG_HIT | NOTE_FLAG_MINE |
											NOTE_FLAG_PHANTOM | NOTE_FLAG_POLICE |
											NOTE_FLAG_MAGIC)))
						{
							u8 i = note->is_opponent;
							boolean bot = stage.prefs.botplay || ((stage.prefs.mode >= StageMode_2P) ? 0 : note->is_opponent);
							if (!bot &&
								(stage.prefs.mode < StageMode_Net1 ||
								 i == ((stage.prefs.mode == StageMode_Net1) ? 0 : 1)))
							{
								PlayerState *this = &stage.player_state[i];
								this->health -= 475;
								Stage_CutVocal();
								Stage_MissNote(this);
							}
						}
						note->type |= NOTE_FLAG_HIT;

						if ((stage.cur_note + 1) < notes_end)
							stage.cur_note++;
						else
							break;
					}
				}

				for (int i = 0; i < stage.keys; i++)
				{
					if (this->pad_held & note_key[i])
						Stage_SustainCheck(this, i + is_opponent);

					if (this->pad_press & note_key[i])
						Stage_NoteCheck(this, i + is_opponent);
				}
			}
			else
			{
				this->pad_held = 0;
				if (this->character != NULL)
					this->character->pad_held = 0;
				this->pad_press = 0;
			}
		}
	}

	if (stage.prefs.botplay) {
		//Do perfect note checks
		if (playing)
		{
			u8 is_opponent = (this->character != NULL && this->character == stage.opponent);
			u8 i = (is_opponent) ? stage.keys : 0;

			u8 hit[9] = {0, 0, 0, 0, 0, 0, 0, 0, 0};
			for (Note *note = stage.cur_note; note < notes_end; note++)
			{
				if (note->type & NOTE_FLAG_ALTCHART)
					continue;
				//Check if note can be hit
				fixed_t note_fp = (fixed_t)note->pos << FIXED_SHIFT;
				if (note_fp - stage.early_safe - FIXED_DEC(12,1) > stage.note_scroll)
					break;
				if (note_fp + stage.late_safe < stage.note_scroll)
					continue;

				if ((note->type & NOTE_FLAG_MINE) || (note->type & NOTE_FLAG_PHANTOM) || (note->type & NOTE_FLAG_POLICE) || (note->type & NOTE_FLAG_MAGIC) || (stage.prefs.mode != StageMode_Swap && note->is_opponent != is_opponent) || (stage.prefs.mode == StageMode_Swap && note->is_opponent == is_opponent))
					continue;

				//Handle note hit
				if (!(note->type & NOTE_FLAG_SUSTAIN))
				{
					if (note->type & NOTE_FLAG_HIT)
						continue;
					if (stage.note_scroll >= note_fp)
						hit[Stage_GetNoteType(note) % stage.keys] |= 1;
					else if (!(hit[Stage_GetNoteType(note) % stage.keys] & 8))
						hit[Stage_GetNoteType(note) % stage.keys] |= 2;
				}
				else if (!(hit[Stage_GetNoteType(note) % stage.keys] & 2))
				{
					if (stage.note_scroll <= note_fp)
						hit[Stage_GetNoteType(note) % stage.keys] |= 4;
					hit[Stage_GetNoteType(note) % stage.keys] |= 8;
				}
			}

			//Handle input
			this->pad_held = 0;
			this->pad_press = 0;

			for (u8 j = 0; j < 9; j++)
			{
				if (hit[j] & 5)
				{
					this->pad_held |= note_key[j];
					Stage_SustainCheck(this, j + i);
				}
				if (hit[j] & 1)
				{
					this->pad_press |= note_key[j];
					Stage_NoteCheck(this, j + i);
				}
			}
			if (this->character != NULL)
				this->character->pad_held = this->pad_held;
		}
		else
		{
			this->pad_held = 0;
			if (this->character != NULL)
				this->character->pad_held = 0;
			this->pad_press = 0;
		}
	}
}

//Stage drawing functions
void Stage_DrawRect(const RECT_FIXED *dst, fixed_t zoom, fixed_t scale, u8 cr, u8 cg, u8 cb)
{
    fixed_t xz = dst->x;
    fixed_t yz = dst->y;
    fixed_t wz = dst->w;
    fixed_t hz = dst->h;
	zoom = FIXED_MUL(zoom, scale);

    fixed_t l = (SCREEN_WIDTH2  * FIXED_UNIT) + FIXED_MUL(xz, zoom);// + FIXED_DEC(1,2);
    fixed_t t = (SCREEN_HEIGHT2 * FIXED_UNIT) + FIXED_MUL(yz, zoom);// + FIXED_DEC(1,2);
    fixed_t r = l + FIXED_MUL(wz, zoom);
    fixed_t b = t + FIXED_MUL(hz, zoom);

    l /= FIXED_UNIT;
    t /= FIXED_UNIT;
    r /= FIXED_UNIT;
    b /= FIXED_UNIT;

    RECT sdst = {
        l,
        t,
        r - l,
        b - t,
    };
    Gfx_DrawRect(&sdst, cr, cg, cb);
}

void Stage_BlendRect(const RECT_FIXED *dst, fixed_t zoom, fixed_t scale, u8 cr, u8 cg, u8 cb, int mode)
{
    fixed_t xz = dst->x;
    fixed_t yz = dst->y;
    fixed_t wz = dst->w;
    fixed_t hz = dst->h;
	zoom = FIXED_MUL(zoom, scale);

    fixed_t l = (SCREEN_WIDTH2  * FIXED_UNIT) + FIXED_MUL(xz, zoom);// + FIXED_DEC(1,2);
    fixed_t t = (SCREEN_HEIGHT2 * FIXED_UNIT) + FIXED_MUL(yz, zoom);// + FIXED_DEC(1,2);
    fixed_t r = l + FIXED_MUL(wz, zoom);
    fixed_t b = t + FIXED_MUL(hz, zoom);

    l /= FIXED_UNIT;
    t /= FIXED_UNIT;
    r /= FIXED_UNIT;
    b /= FIXED_UNIT;

    RECT sdst = {
        l,
        t,
        r - l,
        b - t,
    };
    Gfx_BlendRect(&sdst, cr, cg, cb, mode);
}

void Stage_DrawTexRotateCol(Gfx_Tex *tex, const RECT *src, const RECT_FIXED *dst, u8 angle, fixed_t hx, fixed_t hy, u8 cr, u8 cg, u8 cb, fixed_t zoom, fixed_t scale, fixed_t rotation)
{
    fixed_t xz = dst->x;
    fixed_t yz = dst->y;
    fixed_t wz = dst->w;
    fixed_t hz = dst->h;
	zoom = FIXED_MUL(zoom, scale);

	if (tex == &stage.tex_hud0 || tex == &stage.tex_hud1 )
	{
		#ifdef STAGE_NOHUD
			return;
		#endif

		if (hudEnabled == 0)
			return;
	}

    // Calculate the rotated coordinates
    u8 rotationAngle = rotation / FIXED_UNIT;  // Specify the desired rotation angle (in degrees)
    fixed_t rotatedX = FIXED_MUL(xz,FIXED_DEC(MUtil_Cos(rotationAngle),256)) - FIXED_MUL(yz,FIXED_DEC(MUtil_Sin(rotationAngle),256));
    fixed_t rotatedY = FIXED_MUL(xz,FIXED_DEC(MUtil_Sin(rotationAngle),256)) + FIXED_MUL(yz,FIXED_DEC(MUtil_Cos(rotationAngle),256));

    fixed_t l = (SCREEN_WIDTH2  * FIXED_UNIT) + FIXED_MUL(rotatedX, zoom);// + FIXED_DEC(1,2);
    fixed_t t = (SCREEN_HEIGHT2 * FIXED_UNIT) + FIXED_MUL(rotatedY, zoom);// + FIXED_DEC(1,2);
    fixed_t r = l + FIXED_MUL(wz, zoom);
    fixed_t b = t + FIXED_MUL(hz, zoom);

    l /= FIXED_UNIT;
    t /= FIXED_UNIT;
    r /= FIXED_UNIT;
    b /= FIXED_UNIT;

    RECT sdst = {
        l,
        t,
        r - l,
        b - t,
    };
    Gfx_DrawTexRotateCol(tex, src, &sdst, angle + rotationAngle, hx, hy, cr, cg, cb);
}

void Stage_DrawTexRotate(Gfx_Tex *tex, const RECT *src, const RECT_FIXED *dst, u8 angle, fixed_t hx, fixed_t hy, fixed_t zoom, fixed_t scale, fixed_t rotation)
{
    Stage_DrawTexRotateCol(tex, src, dst, angle, hx, hy, 128, 128, 128, zoom, scale, rotation);
}

void Stage_DrawTexCol(Gfx_Tex *tex, const RECT *src, const RECT_FIXED *dst, fixed_t zoom, fixed_t scale, fixed_t rotation, u8 cr, u8 cg, u8 cb)
{
	Stage_DrawTexColOpacity(tex, src, dst, zoom, scale, rotation, cr, cg, cb, 255);
}

void Stage_DrawTexColOpacity(Gfx_Tex *tex, const RECT *src, const RECT_FIXED *dst, fixed_t zoom, fixed_t scale, fixed_t rotation, u8 cr, u8 cg, u8 cb, u8 opacity)
{
    fixed_t xz = dst->x;
    fixed_t yz = dst->y;
    fixed_t wz = dst->w;
    fixed_t hz = dst->h;
	zoom = FIXED_MUL(zoom, scale);

	if (tex == &stage.tex_hud0 || tex == &stage.tex_hud1 || tex == &stage.tex_hude)
	{
		#ifdef STAGE_NOHUD
			return;
		#endif

		if (hudEnabled == 0)
			return;
	}

    // Calculate the rotated coordinates
    u8 rotationAngle = rotation / FIXED_UNIT;  // Specify the desired rotation angle (in degrees)
    fixed_t rotatedX = FIXED_MUL(xz,FIXED_DEC(MUtil_Cos(rotationAngle),256)) - FIXED_MUL(yz,FIXED_DEC(MUtil_Sin(rotationAngle),256));
    fixed_t rotatedY = FIXED_MUL(xz,FIXED_DEC(MUtil_Sin(rotationAngle),256)) + FIXED_MUL(yz,FIXED_DEC(MUtil_Cos(rotationAngle),256));

    fixed_t l = (SCREEN_WIDTH2  * FIXED_UNIT) + FIXED_MUL(rotatedX, zoom) + FIXED_DEC(1,2);
    fixed_t t = (SCREEN_HEIGHT2 * FIXED_UNIT) + FIXED_MUL(rotatedY, zoom) + FIXED_DEC(1,2);
    fixed_t r = l + FIXED_MUL(wz, zoom);
    fixed_t b = t + FIXED_MUL(hz, zoom);

    l /= FIXED_UNIT;
    t /= FIXED_UNIT;
    r /= FIXED_UNIT;
    b /= FIXED_UNIT;

    RECT sdst = {
        l,
        t,
        r - l,
        b - t,
    };

	if (opacity == 0)
		return;
	if (opacity != 255)
	{
		/*
		 * The PSX has no conventional alpha channel. Additive semi-transparency
		 * gives a useful, continuous 255..0 opacity control for ordinary
		 * textures; colour modulation is folded into that intensity.
		 */
		u16 intensity = ((u16)cr + cg + cb) / 3;
		u16 scaled_opacity = ((u16)opacity * intensity) / 128;
		if (scaled_opacity > 255)
			scaled_opacity = 255;
		Stage_BlendTexV2(tex, src, dst, zoom, FIXED_DEC(100,100), 1, (u8)scaled_opacity);
	}
	else if (rotationAngle == 0)
	{
		if (stage_draw_clipped == true)
			Gfx_DrawTexColClipped(tex, src, &sdst, cr, cg, cb);
		else
			Gfx_DrawTexCol(tex, src, &sdst, cr, cg, cb);
	}
	else
		Gfx_DrawTexRotateCol(tex, src, &sdst, rotationAngle, 0, 0, cr, cg, cb);
}

void Stage_SetDrawClipped(boolean enabled)
{
	stage_draw_clipped = enabled && (stage.stage_id == StageId_5_3);
}

void Stage_DrawTexCol_FlipX(Gfx_Tex *tex, const RECT *src, const RECT_FIXED *dst, fixed_t zoom, fixed_t scale, fixed_t rotation, u8 cr, u8 cg, u8 cb)
{
    fixed_t xz = dst->x;
    fixed_t yz = dst->y;
    fixed_t wz = dst->w;
    fixed_t hz = dst->h;
	zoom = FIXED_MUL(zoom, scale);

	if (tex == &stage.tex_hud0 || tex == &stage.tex_hud1 || tex == &stage.tex_hude)
	{
		#ifdef STAGE_NOHUD
			return;
		#endif

		if (hudEnabled == 0)
			return;
	}

    // Calculate the rotated coordinates with flipping the x-axis
    u8 rotationAngle = rotation / FIXED_UNIT;  // Specify the desired rotation angle (in degrees)
    fixed_t rotatedX = FIXED_MUL(xz, FIXED_DEC(MUtil_Cos(rotationAngle), 256)) - FIXED_MUL(yz, FIXED_DEC(MUtil_Sin(rotationAngle), 256));
    fixed_t rotatedY = FIXED_MUL(xz, FIXED_DEC(MUtil_Sin(rotationAngle), 256)) + FIXED_MUL(yz, FIXED_DEC(MUtil_Cos(rotationAngle), 256));

    fixed_t l = (SCREEN_WIDTH2  * FIXED_UNIT) + FIXED_MUL(rotatedX, zoom) + FIXED_DEC(1, 2);
    fixed_t t = (SCREEN_HEIGHT2 * FIXED_UNIT) + FIXED_MUL(rotatedY, zoom) + FIXED_DEC(1, 2);
    fixed_t r = l + FIXED_MUL(wz, zoom);
    fixed_t b = t + FIXED_MUL(hz, zoom);

    l /= FIXED_UNIT;
    t /= FIXED_UNIT;
    r /= FIXED_UNIT;
    b /= FIXED_UNIT;

    RECT sdst = {
        l,
        t,
        r - l,
        b - t,
    };

	if (rotationAngle == 0)
		Gfx_DrawTexColFlipX(tex, src, &sdst, cr, cg, cb);
	else
		Gfx_DrawTexRotateColFlipped(tex, src, &sdst, rotationAngle, 0, 0, cr, cg, cb);
}

void Stage_DrawTexCol_FlipY(Gfx_Tex *tex, const RECT *src, const RECT_FIXED *dst, fixed_t zoom, fixed_t rotation, u8 cr, u8 cg, u8 cb)
{
    fixed_t xz = dst->x;
    fixed_t yz = dst->y;
    fixed_t wz = dst->w;
    fixed_t hz = dst->h;

	if (tex == &stage.tex_hud0 || tex == &stage.tex_hud1 || tex == &stage.tex_hude)
	{
		#ifdef STAGE_NOHUD
			return;
		#endif

		if (hudEnabled == 0)
			return;
	}

	if (stage.bluemode && tex == &stage.tex_hud1)
	{
		cr = 0;
		cg = 0;
		cb = 255;
	}

    // Calculate the rotated coordinates
    u8 rotationAngle = rotation / FIXED_UNIT;
    fixed_t rotatedX = FIXED_MUL(xz, FIXED_DEC(MUtil_Cos(rotationAngle), 256)) -
                       FIXED_MUL(yz, FIXED_DEC(MUtil_Sin(rotationAngle), 256));
    fixed_t rotatedY = FIXED_MUL(xz, FIXED_DEC(MUtil_Sin(rotationAngle), 256)) +
                       FIXED_MUL(yz, FIXED_DEC(MUtil_Cos(rotationAngle), 256));

    fixed_t l = (SCREEN_WIDTH2  * FIXED_UNIT) + FIXED_MUL(rotatedX, zoom) + FIXED_DEC(1, 2);
    fixed_t t = (SCREEN_HEIGHT2 * FIXED_UNIT) + FIXED_MUL(rotatedY, zoom) + FIXED_DEC(1, 2);
    fixed_t r = l + FIXED_MUL(wz, zoom);
    fixed_t b = t + FIXED_MUL(hz, zoom);

    l /= FIXED_UNIT;
    t /= FIXED_UNIT;
    r /= FIXED_UNIT;
    b /= FIXED_UNIT;

    RECT sdst = {
        l,
        t,
        r - l,
        b - t,
    };

	if (rotationAngle == 0)
		Gfx_DrawTexColFlipY(tex, src, &sdst, cr, cg, cb);
	else
		Gfx_DrawTexRotateColFlipped(tex, src, &sdst, rotationAngle, 0, 1, cr, cg, cb);
}

void Stage_BlendTexCol_FlipY(Gfx_Tex *tex, const RECT *src, const RECT_FIXED *dst, fixed_t zoom, fixed_t scale, fixed_t rotation, u8 r, u8 g, u8 b, u8 mode)
{
    fixed_t xz = dst->x;
    fixed_t yz = dst->y;
    fixed_t wz = dst->w;
    fixed_t hz = dst->h;
	zoom = FIXED_MUL(zoom, scale);

	if (tex == &stage.tex_hud0 || tex == &stage.tex_hud1 || tex == &stage.tex_hude)
	{
		#ifdef STAGE_NOHUD
			return;
		#endif

		if (hudEnabled == 0)
			return;
	}

	u8 rotationAngle = rotation / FIXED_UNIT;

    fixed_t rotatedX = FIXED_MUL(xz, FIXED_DEC(MUtil_Cos(rotationAngle), 256)) -
                        FIXED_MUL(yz, FIXED_DEC(MUtil_Sin(rotationAngle), 256));

    fixed_t rotatedY = FIXED_MUL(xz, FIXED_DEC(MUtil_Sin(rotationAngle), 256)) +
                        FIXED_MUL(yz, FIXED_DEC(MUtil_Cos(rotationAngle), 256));

    fixed_t l = (SCREEN_WIDTH2  * FIXED_UNIT) + FIXED_MUL(rotatedX, zoom) + FIXED_DEC(1, 2);
    fixed_t t = (SCREEN_HEIGHT2 * FIXED_UNIT) + FIXED_MUL(rotatedY, zoom) + FIXED_DEC(1, 2);
    fixed_t rgt = l + FIXED_MUL(wz, zoom);
    fixed_t btm = t + FIXED_MUL(hz, zoom);

    l /= FIXED_UNIT;
    t /= FIXED_UNIT;
    rgt /= FIXED_UNIT;
    btm /= FIXED_UNIT;

    RECT sdst = {
        l,
        t,
        rgt - l,
        btm - t,
    };

    if (rotationAngle == 0)
    {
        // flipped Y + blended
        Gfx_DrawTexColFlipY(tex, src, &sdst, r, g, b);
    }
    else
    {
        // rotated + flipped Y + blended
        Gfx_DrawTexRotateColFlipped(tex, src, &sdst, rotationAngle, 0, 1, r, g, b);
    }
}

void Stage_DrawTex(Gfx_Tex *tex, const RECT *src, const RECT_FIXED *dst, fixed_t zoom, fixed_t scale, fixed_t rotation)
{
    Stage_DrawTexOpacity(tex, src, dst, zoom, scale, rotation, 255);
}

void Stage_DrawTexOpacity(Gfx_Tex *tex, const RECT *src, const RECT_FIXED *dst, fixed_t zoom, fixed_t scale, fixed_t rotation, u8 opacity)
{
    Stage_DrawTexColOpacity(tex, src, dst, zoom, scale, rotation, 0x80, 0x80, 0x80, opacity);
}

void Stage_DrawTex_FlipX(Gfx_Tex *tex, const RECT *src, const RECT_FIXED *dst, fixed_t zoom, fixed_t scale, fixed_t rotation)
{
    Stage_DrawTexCol_FlipX(tex, src, dst, zoom, scale, rotation, 0x80, 0x80, 0x80);
}

void Stage_DrawTex_FlipY(Gfx_Tex *tex, const RECT *src, const RECT_FIXED *dst, fixed_t zoom, fixed_t rotation)
{
    Stage_DrawTexCol_FlipY(tex, src, dst, zoom, rotation, 0x80, 0x80, 0x80);
}

void Stage_DrawTexArbCol(Gfx_Tex *tex, const RECT *src, const POINT_FIXED *p0, const POINT_FIXED *p1, const POINT_FIXED *p2, const POINT_FIXED *p3, u8 r, u8 g, u8 b, fixed_t zoom, fixed_t scale, fixed_t rotation)
{
	zoom = FIXED_MUL(zoom, scale);
	if (tex == &stage.tex_hud0 || tex == &stage.tex_hud1 || tex == &stage.tex_hude)
	{
		#ifdef STAGE_NOHUD
			return;
		#endif

		if (hudEnabled == 0)
			return;
	}

    u8 rotationAngle = rotation / FIXED_UNIT;  // Specify the desired rotation angle (in degrees)
    fixed_t cosAngle = FIXED_DEC(MUtil_Cos(rotationAngle), 256);
    fixed_t sinAngle = FIXED_DEC(MUtil_Sin(rotationAngle), 256);

    fixed_t x0 = FIXED_MUL(p0->x, cosAngle) - FIXED_MUL(p0->y, sinAngle);
    fixed_t y0 = FIXED_MUL(p0->x, sinAngle) + FIXED_MUL(p0->y, cosAngle);
    fixed_t x1 = FIXED_MUL(p1->x, cosAngle) - FIXED_MUL(p1->y, sinAngle);
    fixed_t y1 = FIXED_MUL(p1->x, sinAngle) + FIXED_MUL(p1->y, cosAngle);
    fixed_t x2 = FIXED_MUL(p2->x, cosAngle) - FIXED_MUL(p2->y, sinAngle);
    fixed_t y2 = FIXED_MUL(p2->x, sinAngle) + FIXED_MUL(p2->y, cosAngle);
    fixed_t x3 = FIXED_MUL(p3->x, cosAngle) - FIXED_MUL(p3->y, sinAngle);
    fixed_t y3 = FIXED_MUL(p3->x, sinAngle) + FIXED_MUL(p3->y, cosAngle);

    // Get screen-space points
    POINT s0 = {SCREEN_WIDTH2 + (FIXED_MUL(x0, zoom) / FIXED_UNIT), SCREEN_HEIGHT2 + (FIXED_MUL(y0, zoom) / FIXED_UNIT)};
    POINT s1 = {SCREEN_WIDTH2 + (FIXED_MUL(x1, zoom) / FIXED_UNIT), SCREEN_HEIGHT2 + (FIXED_MUL(y1, zoom) / FIXED_UNIT)};
    POINT s2 = {SCREEN_WIDTH2 + (FIXED_MUL(x2, zoom) / FIXED_UNIT), SCREEN_HEIGHT2 + (FIXED_MUL(y2, zoom) / FIXED_UNIT)};
    POINT s3 = {SCREEN_WIDTH2 + (FIXED_MUL(x3, zoom) / FIXED_UNIT), SCREEN_HEIGHT2 + (FIXED_MUL(y3, zoom) / FIXED_UNIT)};

    Gfx_DrawTexArbCol(tex, src, &s0, &s1, &s2, &s3, r, g, b);
}

void Stage_DrawTexArb(Gfx_Tex *tex, const RECT *src, const POINT_FIXED *p0, const POINT_FIXED *p1, const POINT_FIXED *p2, const POINT_FIXED *p3, fixed_t zoom, fixed_t scale, fixed_t rotation)
{
    Stage_DrawTexArbCol(tex, src, p0, p1, p2, p3, 0x80, 0x80, 0x80, zoom, scale, rotation);
}

void Stage_BlendTexArbCol(Gfx_Tex *tex, const RECT *src, const POINT_FIXED *p0, const POINT_FIXED *p1, const POINT_FIXED *p2, const POINT_FIXED *p3, fixed_t zoom, fixed_t scale, fixed_t rotation, u8 r, u8 g, u8 b, u8 mode)
{
	zoom = FIXED_MUL(zoom, scale);
	if (tex == &stage.tex_hud0 || tex == &stage.tex_hud1 || tex == &stage.tex_hude)
	{
		#ifdef STAGE_NOHUD
			return;
		#endif

		if (hudEnabled == 0)
			return;
	}

    u8 rotationAngle = rotation / FIXED_UNIT;  // Specify the desired rotation angle (in degrees)
    fixed_t cosAngle = FIXED_DEC(MUtil_Cos(rotationAngle), 256);
    fixed_t sinAngle = FIXED_DEC(MUtil_Sin(rotationAngle), 256);

    fixed_t x0 = FIXED_MUL(p0->x, cosAngle) - FIXED_MUL(p0->y, sinAngle);
    fixed_t y0 = FIXED_MUL(p0->x, sinAngle) + FIXED_MUL(p0->y, cosAngle);
    fixed_t x1 = FIXED_MUL(p1->x, cosAngle) - FIXED_MUL(p1->y, sinAngle);
    fixed_t y1 = FIXED_MUL(p1->x, sinAngle) + FIXED_MUL(p1->y, cosAngle);
    fixed_t x2 = FIXED_MUL(p2->x, cosAngle) - FIXED_MUL(p2->y, sinAngle);
    fixed_t y2 = FIXED_MUL(p2->x, sinAngle) + FIXED_MUL(p2->y, cosAngle);
    fixed_t x3 = FIXED_MUL(p3->x, cosAngle) - FIXED_MUL(p3->y, sinAngle);
    fixed_t y3 = FIXED_MUL(p3->x, sinAngle) + FIXED_MUL(p3->y, cosAngle);

    // Get screen-space points
    POINT s0 = {SCREEN_WIDTH2 + (FIXED_MUL(x0, zoom) / FIXED_UNIT), SCREEN_HEIGHT2 + (FIXED_MUL(y0, zoom) / FIXED_UNIT)};
    POINT s1 = {SCREEN_WIDTH2 + (FIXED_MUL(x1, zoom) / FIXED_UNIT), SCREEN_HEIGHT2 + (FIXED_MUL(y1, zoom) / FIXED_UNIT)};
    POINT s2 = {SCREEN_WIDTH2 + (FIXED_MUL(x2, zoom) / FIXED_UNIT), SCREEN_HEIGHT2 + (FIXED_MUL(y2, zoom) / FIXED_UNIT)};
    POINT s3 = {SCREEN_WIDTH2 + (FIXED_MUL(x3, zoom) / FIXED_UNIT), SCREEN_HEIGHT2 + (FIXED_MUL(y3, zoom) / FIXED_UNIT)};

    Gfx_BlendTexArbCol(tex, src, &s0, &s1, &s2, &s3, r, g, b, mode);
}

void Stage_BlendTexArb(Gfx_Tex *tex, const RECT *src, const POINT_FIXED *p0, const POINT_FIXED *p1, const POINT_FIXED *p2, const POINT_FIXED *p3, fixed_t zoom, fixed_t scale, fixed_t rotation, u8 mode)
{
    Stage_BlendTexArbCol(tex, src, p0, p1, p2, p3, zoom, scale, rotation, 0x80, 0x80, 0x80, mode);
}

void Stage_BlendTex(Gfx_Tex *tex, const RECT *src, const RECT_FIXED *dst, fixed_t zoom, fixed_t scale, fixed_t rotation, u8 mode)
{
	fixed_t xz = dst->x;
	fixed_t yz = dst->y;
	fixed_t wz = dst->w;
	fixed_t hz = dst->h;
	zoom = FIXED_MUL(zoom, scale);

	if (tex == &stage.tex_hud0 || tex == &stage.tex_hud1 || tex == &stage.tex_hude)
	{
		#ifdef STAGE_NOHUD
			return;
		#endif

		if (hudEnabled == 0)
			return;
	}

    // Calculate the rotated coordinates
    u8 rotationAngle = rotation / FIXED_UNIT;  // Specify the desired rotation angle (in degrees)
    fixed_t rotatedX = FIXED_MUL(xz,FIXED_DEC(MUtil_Cos(rotationAngle),256)) - FIXED_MUL(yz,FIXED_DEC(MUtil_Sin(rotationAngle),256));
    fixed_t rotatedY = FIXED_MUL(xz,FIXED_DEC(MUtil_Sin(rotationAngle),256)) + FIXED_MUL(yz,FIXED_DEC(MUtil_Cos(rotationAngle),256));

    fixed_t l = (SCREEN_WIDTH2  * FIXED_UNIT) + FIXED_MUL(rotatedX, zoom);// + FIXED_DEC(1,2);
    fixed_t t = (SCREEN_HEIGHT2 * FIXED_UNIT) + FIXED_MUL(rotatedY, zoom);// + FIXED_DEC(1,2);
    fixed_t r = l + FIXED_MUL(wz, zoom);
    fixed_t b = t + FIXED_MUL(hz, zoom);

    l /= FIXED_UNIT;
    t /= FIXED_UNIT;
    r /= FIXED_UNIT;
    b /= FIXED_UNIT;

    RECT sdst = {
        l,
        t,
        r - l,
        b - t,
    };

	if (rotationAngle == 0)
		Gfx_BlendTex(tex, src, &sdst, mode);
	else
		Gfx_BlendTexRotate(tex, src, &sdst, rotationAngle, 0, 0, mode);
}

void Stage_BlendTexV2(Gfx_Tex *tex, const RECT *src, const RECT_FIXED *dst, fixed_t zoom, fixed_t scale, u8 mode, u8 opacity)
{
	fixed_t xz = dst->x;
	fixed_t yz = dst->y;
	fixed_t wz = dst->w;
	fixed_t hz = dst->h;
	zoom = FIXED_MUL(zoom, scale);

	//Don't draw if HUD and is disabled
	if (tex == &stage.tex_hud0 || tex == &stage.tex_hud1 || tex == &stage.tex_hude)
	{
		#ifdef STAGE_NOHUD
			return;
		#endif

		if (hudEnabled == 0)
			return;
	}

	fixed_t l = (SCREEN_WIDTH2  << FIXED_SHIFT) + FIXED_MUL(xz, zoom);// + FIXED_DEC(1,2);
	fixed_t t = (SCREEN_HEIGHT2 << FIXED_SHIFT) + FIXED_MUL(yz, zoom);// + FIXED_DEC(1,2);
	fixed_t r = l + FIXED_MUL(wz, zoom);
	fixed_t b = t + FIXED_MUL(hz, zoom);

	l >>= FIXED_SHIFT;
	t >>= FIXED_SHIFT;
	r >>= FIXED_SHIFT;
	b >>= FIXED_SHIFT;

	RECT sdst = {
		l,
		t,
		r - l,
		b - t,
	};
	Gfx_BlendTexV2(tex, src, &sdst, mode, opacity);
}

void Stage_BlendTexColOpacity(Gfx_Tex *tex, const RECT *src,
	const RECT_FIXED *dst, fixed_t zoom, fixed_t scale, fixed_t rotation,
	u8 r, u8 g, u8 b, u8 mode, u8 opacity)
{
	u8 rr, gg, bb;

	if (opacity == 0)
		return;

	/* PSX texture colour 0x80 is neutral. Scaling the requested colour toward
	 * zero supplies a 255..0 fade while retaining Character_DrawCol tinting. */
	rr = ((u16)r * opacity) / 255;
	gg = ((u16)g * opacity) / 255;
	bb = ((u16)b * opacity) / 255;
	Stage_BlendTexCol(tex, src, dst, zoom, scale, rotation, rr, gg, bb, mode);
}

void Stage_BlendTexCol(Gfx_Tex *tex, const RECT *src, const RECT_FIXED *dst, fixed_t zoom, fixed_t scale, fixed_t rotation, u8 r, u8 g, u8 b, u8 mode)
{
	fixed_t xz = dst->x;
	fixed_t yz = dst->y;
	fixed_t wz = dst->w;
	fixed_t hz = dst->h;
	zoom = FIXED_MUL(zoom, scale);

	if (tex == &stage.tex_hud0 || tex == &stage.tex_hud1 || tex == &stage.tex_hude)
	{
		#ifdef STAGE_NOHUD
			return;
		#endif

		if (hudEnabled == 0)
			return;
	}

	u8 rotationAngle = rotation / FIXED_UNIT;

	fixed_t rotatedX =
		FIXED_MUL(xz, FIXED_DEC(MUtil_Cos(rotationAngle),256)) -
		FIXED_MUL(yz, FIXED_DEC(MUtil_Sin(rotationAngle),256));

	fixed_t rotatedY =
		FIXED_MUL(xz, FIXED_DEC(MUtil_Sin(rotationAngle),256)) +
		FIXED_MUL(yz, FIXED_DEC(MUtil_Cos(rotationAngle),256));

	fixed_t l = (SCREEN_WIDTH2  * FIXED_UNIT) + FIXED_MUL(rotatedX, zoom);
	fixed_t t = (SCREEN_HEIGHT2 * FIXED_UNIT) + FIXED_MUL(rotatedY, zoom);
	fixed_t rr = l + FIXED_MUL(wz, zoom);
	fixed_t bb = t + FIXED_MUL(hz, zoom);

	l  /= FIXED_UNIT;
	t  /= FIXED_UNIT;
	rr /= FIXED_UNIT;
	bb /= FIXED_UNIT;

	RECT sdst = {
		l,
		t,
		rr - l,
		bb - t,
	};

	if (rotationAngle == 0)
		Gfx_BlendTexRotateCol(tex, src, &sdst, 0, 0, 0, mode, r, g, b);
	else
		Gfx_BlendTexRotateCol(tex, src, &sdst, rotationAngle, 0, 0, mode, r, g, b);
}

//Stage HUD functions
static void Stage_DrawHealthBounce(s16 health, Character *character, s8 ox);
static void Stage_DrawHealth(s16 health, Character *character, s8 ox)
{
	// Dispatch to bounce version if enabled
	if (stage.prefs.icon_bounce)
	{
		Stage_DrawHealthBounce(health, character, ox);
		return;
	}

    // Check if we should use 'dying' frame
	s8 dying;
	if (ox < 0)
		dying = (health >= 18000);
	else
		dying = (health <= 2000);

    // Get src and dst (animated icon when the character enables it)
    fixed_t hx = (128 << FIXED_SHIFT) * (10000 - health) / 10000;

    const u16 *icon = Character_GetHealthIcon(character, dying);
    if (icon == NULL)
        return;
    RECT src = {
        icon[0],
        icon[1],
        icon[2],
        icon[3]
    };
    RECT_FIXED dst = {
        hx + ox * FIXED_DEC(16,1) - FIXED_DEC(16,1),
		FIXED_DEC(70,1),
		src.w << FIXED_SHIFT,
		src.h << FIXED_SHIFT
    };
	if (stage.prefs.downscroll)
		dst.y = -dst.y - FIXED_DEC(44,1);

	if (stage.prefs.mode == StageMode_Swap)
	{
		dst.x += dst.w;
		dst.w = -dst.w;
	}

    dst.x += stage.noteshakex;
    dst.y += stage.noteshakey;
    if (stage.bluemode)
        Stage_DrawTexCol(&stage.tex_hud1, &src, &dst, FIXED_MUL(stage.bump, stage.sbump), FIXED_DEC(100,100), stage.camera.hudangle, 0, 0, 255);
    else
        Stage_DrawTex(&stage.tex_hud1, &src, &dst, FIXED_MUL(stage.bump, stage.sbump), FIXED_DEC(100,100), stage.camera.hudangle);
}

static void Stage_DrawHealthBounce(s16 health, Character *character, s8 ox)
{
    // Determine which icon slot (0=player, 1=opponent)
    u8 slot = (ox > 0) ? 0 : 1;

    // Check if we should use 'dying' frame
    s8 dying;
    if (ox < 0)
        dying = (health >= 18000);
    else
        dying = (health <= 2000);

    // Get current icon scale from tweens (1.0 = no bounce)
    fixed_t icon_sx = Tween_GetValue(&stage.icon_bounce[slot].scale_x);
    fixed_t icon_sy = Tween_GetValue(&stage.icon_bounce[slot].scale_y);
    fixed_t icon_angle = stage.icon_bounce[slot].angle;

    // Get src rect (animated icon when the character enables it)
    const u16 *icon = Character_GetHealthIcon(character, dying);
    if (icon == NULL)
        return;
    RECT src = {
        icon[0],
        icon[1],
        icon[2],
        icon[3]
    };

    // Calculate x from health (same as default)
    fixed_t hx = (128 << FIXED_SHIFT) * (10000 - health) / 10000;

    // Scaled icon size (base * 1.5x from Lua's 150px base, then bounce scale)
    fixed_t base_w = src.w << FIXED_SHIFT;
    fixed_t base_h = src.h << FIXED_SHIFT;
    fixed_t scaled_w = FIXED_MUL(base_w, FIXED_MUL(icon_sx, FIXED_DEC(1,1)));
    fixed_t scaled_h = FIXED_MUL(base_h, FIXED_MUL(icon_sy, FIXED_DEC(1,1)));

    // Same x/y positioning as default, just use scaled w/h
    RECT_FIXED dst = {
        hx + ox * FIXED_DEC(16,1) - FIXED_DEC(16,1),
        FIXED_DEC(70,1),
        scaled_w,
        scaled_h
    };
    if (stage.prefs.downscroll)
        dst.y = -dst.y - FIXED_DEC(44,1);

    if (stage.prefs.mode == StageMode_Swap)
    {
        dst.x += dst.w;
        dst.w = -dst.w;
    }

    dst.x += stage.noteshakex;
    dst.y += stage.noteshakey;

    // Convert icon_angle (fixed_t degrees) to PSX u8 angle (0-255 = 0-360°)
    u8 psx_icon_angle = (u8)((icon_angle >> FIXED_SHIFT) * 256 / 360);

    if (stage.bluemode)
        Stage_DrawTexAll(&stage.tex_hud1, &src, &dst, FIXED_MUL(stage.bump, stage.sbump), FIXED_DEC(100,100), stage.camera.hudangle, psx_icon_angle, 0, 0, 255, 255, false, false, false, 0, 0);
    else
        Stage_DrawTexAll(&stage.tex_hud1, &src, &dst, FIXED_MUL(stage.bump, stage.sbump), FIXED_DEC(100,100), stage.camera.hudangle, psx_icon_angle, 0x80, 0x80, 0x80, 255, false, false, false, 0, 0);
}

static void Stage_DrawOrangeHealth(s16 health, Character *character, s8 ox)
{
    // Check if we should use 'dying' frame
    s8 dying;
    if (ox < 0)
        dying = (health >= 18000);
    else
        dying = (health <= 2000);

    // Determine screen center
    s16 center_x = (SCREEN_WIDTH - 320) >> 1;

    // Calculate destination x position based on ox
    fixed_t hx = (128 << FIXED_SHIFT) * (10000 - 10000) / 10000;

    const u16 *icon = Character_GetHealthIcon(character, dying);
    if (icon == NULL)
        return;
    RECT src = {
        icon[0],
        icon[1],
        icon[2],
        icon[3]
    };

    RECT_FIXED dst = {
        (ox < 0 ? center_x - FIXED_DEC(155,1) : center_x + FIXED_DEC(90,1)), // Adjust x position for opposite sides
        FIXED_DEC(44,1),
        src.w << FIXED_SHIFT,
        src.h << FIXED_SHIFT
    };

    if (stage.prefs.downscroll)
        dst.y = -dst.y - FIXED_DEC(70,1);

    if (stage.prefs.mode == StageMode_Swap)
    {
        dst.x += dst.w;
        dst.w = -dst.w;
    }

    dst.x += stage.noteshakex;
    dst.y += stage.noteshakey;

    // Draw health icon
    Stage_DrawTex(&stage.tex_hud1, &src, &dst, FIXED_MUL(stage.bump, stage.sbump), FIXED_DEC(100,100), stage.camera.hudangle);
}

static void Stage_DrawHealthBar(s16 x, s32 color)
{
	//colors for health bar
	u8 red = (color >> 16) & 0xFF;
	u8 blue = (color >> 8) & 0xFF;
	u8 green = (color) & 0xFF;
	//Get src and dst
	RECT src = {
		0,
	  251,
	    x,
		4
	};
	RECT_FIXED dst = {
		FIXED_DEC(-128,1),
		FIXED_DEC(90,1),
		src.w << FIXED_SHIFT,
		src.h << FIXED_SHIFT
	};
	if (stage.prefs.downscroll)
		dst.y = -dst.y - dst.h;

	dst.x += stage.noteshakex;
	dst.y += stage.noteshakey;
	Stage_DrawTexCol(&stage.tex_hud0, &src, &dst, stage.bump, FIXED_DEC(100,100), stage.camera.hudangle, red >> 1, blue >> 1, green >> 1);
}

static void Stage_DrawStrum(u8 i, RECT *note_src, RECT_FIXED *note_dst)
{
	(void)note_dst;

	PlayerState *this;
	if (stage.prefs.mode == StageMode_Swap)
		this = &stage.player_state[(i < stage.keys)];
	else
		this = &stage.player_state[(i >= stage.keys)];

	i %= stage.keys;

	if (this->arrow_hitan[i] > 0)
	{
		//Play hit animation
		u8 frame = ((this->arrow_hitan[i] << 1) / stage.step_time) & 1;
		note_src->x = i * stage.note.size;
		note_src->y = stage.note.size * 3 - (frame * stage.note.size);

		this->arrow_hitan[i] -= timer_dt;
		if (this->arrow_hitan[i] <= 0)
		{
			if (this->pad_held & note_key[i])
				this->arrow_hitan[i] = 1;
			else
				this->arrow_hitan[i] = 0;
		}
	}
	else if (this->arrow_hitan[i] < 0)
	{
		//Play depress animation
		note_src->x = i * stage.note.size;
		note_src->y = stage.note.size * 4;
		if (!(this->pad_held & note_key[i]))
			this->arrow_hitan[i] = 0;
	}
	else
	{
		note_src->x = i * stage.note.size;
		note_src->y = 0;
	}
}

static void Stage_DrawNote(const RECT *src, RECT_FIXED *dst, boolean hud, Gfx_Tex *texture)
{
    // Don't draw if note is disabled
    if (noteEnabled == 0)
        return;

    if (texture == NULL)
        texture = &stage.tex_note;
    if (texture == &stage.tex_note && stage.bluenotes && stage.bluenotes_ready)
        texture = &stage.tex_note_blue;

    RECT_FIXED sdst = {
        dst->x,
        dst->y,
        dst->w,
        dst->h
    };

    fixed_t zoom = stage.camera.bzoom;

    if (hud)
        zoom = stage.bump;
    else
    {
		sdst.x += bg_note_offset_x[cur_note_draw_player];
		sdst.y += bg_note_offset_y[cur_note_draw_player];
        sdst.x -= stage.camera.x;
        sdst.y -= stage.camera.y;
    }

	if (hud)
		Stage_DrawTex(texture, src, &sdst, zoom, FIXED_DEC(100,100), stage.camera.hudangle);
	else
		Stage_BlendTex(texture, src, &sdst, zoom, FIXED_DEC(100,100), stage.camera.hudangle, 0);
}

static void Stage_DrawPhantomNote(const RECT *src, RECT_FIXED *dst, boolean hud, Gfx_Tex *texture)
{
    // Don't draw if note is disabled
    if (noteEnabled == 0)
        return;

    if (texture == NULL)
        texture = &stage.tex_note;
    if (texture == &stage.tex_note && stage.bluenotes && stage.bluenotes_ready)
        texture = &stage.tex_note_blue;

    RECT_FIXED sdst = {
        dst->x,
        dst->y,
        dst->w,
        dst->h
    };

    fixed_t zoom = stage.camera.bzoom;

    if (hud)
        zoom = stage.bump;
    else
    {
		sdst.x += bg_note_offset_x[cur_note_draw_player];
		sdst.y += bg_note_offset_y[cur_note_draw_player];
        sdst.x -= stage.camera.x;
        sdst.y -= stage.camera.y;
    }

	if (hud)
		Stage_BlendTex(texture, src, &sdst, zoom, FIXED_DEC(100,100), stage.camera.hudangle, 0);
	else
		Stage_BlendTex(texture, src, &sdst, zoom, FIXED_DEC(100,100), stage.camera.hudangle, 0);
}

//funkinmodchartpak: clamp the drawn note size to [8px, 64px] so a modstack
//can neither shrink a note to an invisible speck nor blow it up past the
//screen. The bound is applied to the *effective* scale (lane scale times the
//perspective factor), because path lanes are shrunk toward the horizon by
//the perspective and would otherwise dip well below 8px (a lane scale of
//0.25 on a 32px note lands at 2.8px once the 0.35 horizon factor applies).
//Sustain bodies keep their aspect: only the scale is corrected, so the
//connector stays as long as the hold it belongs to.
static fixed_t Stage_ModClampScale(fixed_t scl, fixed_t width_scale)
{
	fixed_t eff, lo, hi, ratio;
	if (stage.note.size != 16 && stage.note.size != 24 && stage.note.size != 32)
	{
		if (stage.keys == 6 || stage.keys == 7)
			stage.note.size = 24;
		else if (stage.keys == 9)
			stage.note.size = 16;
		else
			stage.note.size = 32;
	}
	eff = FIXED_MUL(scl, width_scale);
	if (eff <= 0)
		return scl;
	lo = FIXED_DEC(1,2);  // 0.5x scale min
	hi = FIXED_DEC(2,1);  // 2.0x scale max
	if (eff >= lo && eff <= hi)
		return scl;
	ratio = (eff < lo) ? FIXED_DIV(lo, eff) : FIXED_DIV(hi, eff);
	return FIXED_MUL(scl, ratio);
}

/* The scale clamp above is expressed against the base arrow size.  Apply a
 * second, absolute clamp after every renderer-specific scale/perspective
 * multiplier so malformed/old baked files and sustain projection cannot
 * produce oversized primitives or sub-pixel flicker. */
static void Stage_ModClampRect(RECT_FIXED *dst, fixed_t cx, fixed_t cy)
{
	fixed_t min_size, max_size;
	if (stage.note.size != 16 && stage.note.size != 24 && stage.note.size != 32)
	{
		if (stage.keys == 6 || stage.keys == 7)
			stage.note.size = 24;
		else if (stage.keys == 9)
			stage.note.size = 16;
		else
			stage.note.size = 32;
	}
	// Clamp to [size*0.5, size*2.0] = [0.5x, 2.0x] scale
	min_size = FIXED_DEC(stage.note.size, 2);  // size * 0.5
	max_size = FIXED_DEC(stage.note.size * 2, 1);  // size * 2.0
	if (dst->w < min_size) dst->w = min_size;
	if (dst->h < min_size) dst->h = min_size;
	if (dst->w > max_size) dst->w = max_size;
	if (dst->h > max_size) dst->h = max_size;
	dst->x = cx - dst->w / 2;
	dst->y = cy - dst->h / 2;
}

//funkinmodchartpak: shared renderer for modchart sprites. The destination
//rectangle is already in screen space; width and height scales are separate
//because perspective sustains provide their projected height explicitly.
/* Match FunkinModchart's gradual sudden/hidden visibility instead of the
 * previous binary cut.  `travel` is normalised (0 at the receptor, 1 at the
 * far end of the PSX draw range), so 0.30..0.70 gives the same readable
 * fade band while keeping receptors fully visible. */
static u8 Stage_ModchartNoteAlpha(u8 lane, fixed_t travel, u8 alpha)
{
	fixed_t t;
	u8 result;
	if (!Modchart_GetFade(lane) || travel <= 0)
		return alpha;
	t = travel;
	if (t < FIXED_DEC(3,10)) t = FIXED_DEC(3,10);
	if (t > FIXED_DEC(7,10)) t = FIXED_DEC(7,10);
	t = FIXED_DIV(t - FIXED_DEC(3,10), FIXED_DEC(4,10));
	/* Hidden is opaque far away and fades out near the receptor; sudden
	 * is the inverse.  This deliberately applies only to scrolling notes. */
	if (Modchart_GetHidden(lane))
		result = (u8)(FIXED_MUL((fixed_t)alpha << FIXED_SHIFT, t) >> FIXED_SHIFT);
	else
		result = (u8)(FIXED_MUL((fixed_t)alpha << FIXED_SHIFT, FIXED_UNIT - t) >> FIXED_SHIFT);
	/* PSX semi-transparency drops fully transparent primitives outright.
	 * Retaining a faint 12/255 floor for an otherwise visible arrow avoids
	 * one-frame disappear/reappear flashes at the fade boundary. */
	return (alpha != 0 && result < 12) ? 12 : result;
}

static void Stage_DrawModchartSprite(u8 lane, const RECT *src, RECT_FIXED *dst,
	boolean hud, Gfx_Tex *texture, fixed_t width_scale, fixed_t height_scale,
	fixed_t travel, boolean rotate)
{
	fixed_t ang = rotate ? Modchart_GetAngle(lane) : 0;
	/* MCH5 carries independent visual axes.  Legacy files return the uniform
	 * scale from both getters, preserving their exact old rendering. */
	fixed_t scl_x = Stage_ModClampScale(Modchart_GetScaleX(lane), width_scale);
	fixed_t scl_y = Stage_ModClampScale(Modchart_GetScaleY(lane), height_scale);
	u8 alpha = Modchart_GetAlpha(lane);
	fixed_t cx;
	fixed_t cy;
	RECT_FIXED sdst;
	int deg;
	u8 psx_ang;
	fixed_t zoom;

	alpha = Stage_ModchartNoteAlpha(lane, travel, alpha);
	if ((noteEnabled == 0 && travel != -FIXED_UNIT) || alpha == 0)
		return;
	if (texture == NULL)
		texture = &stage.tex_note;
	if (texture == &stage.tex_note && stage.bluenotes && stage.bluenotes_ready)
		texture = &stage.tex_note_blue;

	cx = dst->x + dst->w / 2;
	cy = dst->y + dst->h / 2;
	sdst.w = FIXED_MUL(dst->w, FIXED_MUL(scl_x, width_scale));
	sdst.h = FIXED_MUL(dst->h, FIXED_MUL(scl_y, height_scale));
	sdst.x = cx - sdst.w / 2;
	sdst.y = cy - sdst.h / 2;
	Stage_ModClampRect(&sdst, cx, cy);

	// Skew support: pass to Stage_DrawTexAll which handles skew internally
	fixed_t skewX = Modchart_GetSkewX(lane);
	fixed_t skewY = Modchart_GetSkewY(lane);
	deg = ang >> FIXED_SHIFT;
	psx_ang = (u8)((deg * 256) / 360);
	zoom = hud ? stage.bump : stage.camera.bzoom;
	if (!hud)
	{
		sdst.x += bg_note_offset_x[cur_note_draw_player] - stage.camera.x;
		sdst.y += bg_note_offset_y[cur_note_draw_player] - stage.camera.y;
	}
	if (alpha == 255)
		Stage_DrawTexAll(texture, src, &sdst, zoom, FIXED_DEC(100,100), stage.camera.hudangle, psx_ang, 0x80, 0x80, 0x80, 255, false, false, false, skewX, skewY);
	else
		Stage_DrawBlendTexAll(texture, src, &sdst, zoom, FIXED_DEC(100,100), stage.camera.hudangle, psx_ang, 0x80, 0x80, 0x80, alpha, false, false, false, 0, skewX, skewY);
}

static void Stage_DrawPhantomModchartSprite(u8 lane, const RECT *src, RECT_FIXED *dst,
	boolean hud, Gfx_Tex *texture, fixed_t width_scale, fixed_t height_scale,
	fixed_t travel, boolean rotate)
{
	fixed_t ang = rotate ? Modchart_GetAngle(lane) : 0;
	fixed_t scl_x = Stage_ModClampScale(Modchart_GetScaleX(lane), width_scale);
	fixed_t scl_y = Stage_ModClampScale(Modchart_GetScaleY(lane), height_scale);
	u8 alpha = Modchart_GetAlpha(lane);
	fixed_t cx;
	fixed_t cy;
	RECT_FIXED sdst;
	int deg;
	u8 psx_ang;
	fixed_t zoom;

	alpha = Stage_ModchartNoteAlpha(lane, travel, alpha);
	if ((noteEnabled == 0 && travel != -FIXED_UNIT) || alpha == 0)
		return;
	if (texture == NULL)
		texture = &stage.tex_note;
	if (texture == &stage.tex_note && stage.bluenotes && stage.bluenotes_ready)
		texture = &stage.tex_note_blue;

	cx = dst->x + dst->w / 2;
	cy = dst->y + dst->h / 2;
	sdst.w = FIXED_MUL(dst->w, FIXED_MUL(scl_x, width_scale));
	sdst.h = FIXED_MUL(dst->h, FIXED_MUL(scl_y, height_scale));
	sdst.x = cx - sdst.w / 2;
	sdst.y = cy - sdst.h / 2;
	Stage_ModClampRect(&sdst, cx, cy);

	// Skew support: pass to Stage_DrawBlendTexAll which handles skew internally
	fixed_t skewX = Modchart_GetSkewX(lane);
	fixed_t skewY = Modchart_GetSkewY(lane);
	deg = ang >> FIXED_SHIFT;
	psx_ang = (u8)((deg * 256) / 360);
	zoom = hud ? stage.bump : stage.camera.bzoom;
	if (!hud)
	{
		sdst.x += bg_note_offset_x[cur_note_draw_player] - stage.camera.x;
		sdst.y += bg_note_offset_y[cur_note_draw_player] - stage.camera.y;
	}
	/* Phantom notes retain their half-opacity identity while also honoring
	 * stealth, sudden, and hidden from the baked visual parameters. */
	alpha >>= 1;
	Stage_DrawBlendTexAll(texture, src, &sdst, zoom, FIXED_DEC(100,100), stage.camera.hudangle, psx_ang, 0x80, 0x80, 0x80, alpha, false, false, false, 0, skewX, skewY);
}

static fixed_t Stage_ModDepth(fixed_t travel)
{
	fixed_t depth = FIXED_UNIT - FIXED_MUL(travel, FIXED_DEC(2,1));
	if (depth < 0) depth = 0;
	if (depth > FIXED_UNIT) depth = FIXED_UNIT;
	return depth;
}

static fixed_t Stage_ModProjectX(fixed_t center_x, fixed_t depth)
{
	// Note and strum coordinates are centered around the camera origin.
	// Therefore the screen-center vanish point is coordinate-space zero, not
	// SCREEN_WIDTH2 (which is only used by absolute screen-space helpers).
	return FIXED_MUL(center_x, depth);
}

/* The note sprite is perspective-scaled around its centre.  Return the
 * connector's pre-modchart-offset Y at that scaled lower edge.  The sustain
 * renderer applies the lane's depth-faded Y offset itself; applying it here
 * too makes the body pass through the note head. */
static fixed_t Stage_ModProjectedHeadBottom(fixed_t top, fixed_t height, fixed_t travel)
{
	fixed_t depth = Stage_ModDepth(travel);
	fixed_t perspective = FIXED_DEC(35,100) + FIXED_MUL(depth, FIXED_DEC(65,100));
	return top + height / 2 + FIXED_MUL(height, perspective) / 2;
}

static void Stage_DrawModchartNote(u8 lane, const RECT *src, RECT_FIXED *dst, boolean hud, Gfx_Tex *texture, fixed_t travel)
{
	static int draw_debug = 0;
	if (draw_debug < 3)
	{
		printf("Stage_DrawModchartNote: lane=%u active=%d travel=%d mod_x=%d mod_y=%d mod_ang=%d\n",
			lane, Modchart_IsActive(), travel, Modchart_GetX(lane), Modchart_GetY(lane), (int)(Modchart_GetAngle(lane) >> FIXED_SHIFT));
		draw_debug++;
	}
	if (!Modchart_IsActive())
	{
		Stage_DrawNote(src, dst, hud, texture);
		return;
	}
	if (travel > 0 && Modchart_GetPerspective(lane))
	{
		fixed_t depth = Stage_ModDepth(travel);
		fixed_t perspective = FIXED_DEC(35,100) + FIXED_MUL(depth, FIXED_DEC(65,100));
		fixed_t center_x = Stage_NoteVisualX(lane);
		dst->x = Stage_ModProjectX(center_x, depth) - dst->w / 2;
		dst->y -= FIXED_MUL((Modchart_GetY(lane) << FIXED_SHIFT), FIXED_UNIT - depth);
		Stage_DrawModchartSprite(lane, src, dst, hud, texture, perspective, perspective, travel, true);
	}
	else
	{
		// Stage_NoteVisualX/Y already include the baked lane offset.
		Stage_DrawModchartSprite(lane, src, dst, hud, texture, FIXED_UNIT, FIXED_UNIT, travel, true);
	}
}

static void Stage_DrawPhantomModchartNote(u8 lane, const RECT *src, RECT_FIXED *dst, boolean hud, Gfx_Tex *texture, fixed_t travel)
{
	if (!Modchart_IsActive())
	{
		Stage_DrawNote(src, dst, hud, texture);
		return;
	}
	if (travel > 0 && Modchart_GetPerspective(lane))
	{
		fixed_t depth = Stage_ModDepth(travel);
		fixed_t perspective = FIXED_DEC(35,100) + FIXED_MUL(depth, FIXED_DEC(65,100));
		fixed_t center_x = Stage_NoteVisualX(lane);
		dst->x = Stage_ModProjectX(center_x, depth) - dst->w / 2;
		dst->y -= FIXED_MUL((Modchart_GetY(lane) << FIXED_SHIFT), FIXED_UNIT - depth);
		Stage_DrawPhantomModchartSprite(lane, src, dst, hud, texture, perspective, perspective, travel, true);
	}
	else
	{
		Stage_DrawPhantomModchartSprite(lane, src, dst, hud, texture, FIXED_UNIT, FIXED_UNIT, travel, true);
	}
}

// Draw a sustain-end cap from the same projected endpoint as the final
// sustain body slice. The cap is edge-anchored instead of being projected
// around its own raw rectangle center.
static void Stage_DrawModchartSustainEnd(u8 lane, const RECT *src, RECT_FIXED *dst,
                                         boolean hud, Gfx_Tex *texture, fixed_t travel)
{
	if (!Modchart_IsActive())
	{
		Stage_DrawNote(src, dst, hud, texture);
		return;
	}
	if (travel > 0 && Modchart_GetPerspective(lane))
	{
		fixed_t depth = Stage_ModDepth(travel);
		fixed_t perspective = FIXED_DEC(35,100) + FIXED_MUL(depth, FIXED_DEC(65,100));
		RECT_FIXED cap = *dst;
		cap.x = Stage_ModProjectX(Stage_NoteVisualX(lane), depth) - cap.w / 2;
		// For sustains, adjust Y position to account for perspective depth
		// This keeps sustains aligned with note heads in perspective mode
		cap.y -= FIXED_MUL((Modchart_GetY(lane) << FIXED_SHIFT), FIXED_UNIT - depth);
		// Stage_DrawModchartSprite applies the lane scale. Pre-apply only
		// perspective to the cap height so its edge stays on the body edge.
		// Caps never rotate (see below).
		cap.h = FIXED_MUL(cap.h, perspective);
		// Sustains should not have modchart scale/rotation/fade applied
		// Only perspective projection for position, base scale for size
		Stage_DrawModchartSprite(lane, src, &cap, hud, texture, FIXED_UNIT,
			FIXED_UNIT, -FIXED_UNIT, false);
	}
	else
	{
		RECT_FIXED cap = *dst;
		Stage_DrawModchartSprite(lane, src, &cap, hud, texture, FIXED_UNIT,
			FIXED_UNIT, -FIXED_UNIT, false);
	}
}

// Draw a sustain body as one sprite. No slices: every slice used to cost
// its own primitives (a real overflow risk when slow scroll keeps many
// holds on screen), and slicing a straight connector buys nothing.
// Bodies never rotate on their own; heads and receptors still do, so holds
// read as trails behind their arrows.
static void Stage_DrawModChartNoteStrum(u8 lane, const RECT *src, RECT_FIXED *dst,
                                         boolean hud, Gfx_Tex *texture)
{
	Stage_DrawModchartNote(lane, src, dst, hud, texture, -FIXED_UNIT);
}

static void Stage_DrawModchartSustain(u8 lane, const RECT *src, RECT_FIXED *dst,
                                      boolean hud, Gfx_Tex *texture,
                                      fixed_t travel_start, fixed_t travel_end)
{
	if (!Modchart_IsActive())
	{
		Stage_DrawNote(src, dst, hud, texture);
		return;
	}

	if (travel_start > 0 && Modchart_GetPerspective(lane))
	{
		/* One primitive per hold: real hardware cannot afford per-slice trails
		 * during dense modcharts.  Anchor the body at its head-side travel so it
		 * meets the projected head connector, while retaining the full body height. */
		fixed_t depth = Stage_ModDepth(travel_start);
		RECT_FIXED body = *dst;
		(void)travel_end;
		body.x = Stage_ModProjectX(Stage_NoteVisualX(lane), depth) - body.w / 2;
		body.y -= FIXED_MUL((Modchart_GetY(lane) << FIXED_SHIFT), FIXED_UNIT - depth);
		// Sustains should not have modchart scale/rotation/fade applied
		// Only perspective projection for position, base scale for size
		Stage_DrawModchartSprite(lane, src, &body, hud, texture,
			FIXED_UNIT, FIXED_UNIT, -FIXED_UNIT, false);
	}
	else
	{
		RECT_FIXED body = *dst;
		Stage_DrawModchartSprite(lane, src, &body, hud, texture,
			FIXED_UNIT, FIXED_UNIT, -FIXED_UNIT, false);
	}
}

//funkinmodchartpak: per-side scroll-speed multiplier (xmod/boost/brake).
//Identity when no modchart is loaded, so timing visuals are untouched.
static fixed_t Stage_ModScrollTime(fixed_t time, u8 side)
{
	if (!Modchart_IsActive())
		return time;
	return FIXED_MUL(time, Modchart_GetSpeed(side > 1 ? 1 : side));
}

void Stage_DrawSplash(const RECT *src, RECT_FIXED *dst, boolean hud)
{
    Gfx_Tex *texture = &stage.tex_hud1;

    RECT_FIXED sdst = {
        dst->x,
        dst->y,
        dst->w,
        dst->h
    };

    fixed_t zoom = stage.camera.bzoom;

    if (hud)
        zoom = stage.bump;
    else
    {
        sdst.x -= stage.camera.x;
        sdst.y -= stage.camera.y;
        // Universal for foreground splash (hud==false)
        sdst.x += universal_back_x;
        if (stage.prefs.downscroll)
            sdst.y -= universal_back_y;
    }

	if (hud)
		Stage_DrawTex(texture, src, &sdst, zoom, FIXED_DEC(100,100), stage.camera.hudangle);
	else
		Stage_BlendTex(texture, src, &sdst, zoom, FIXED_DEC(100,100), stage.camera.hudangle, 0);
}

static void Stage_DrawHUDNotes(boolean back)
{
	RECT note_src = {0, 0, stage.note.size, stage.note.size};
	RECT_FIXED note_dst = {0, 0, FIXED_DEC(stage.note.size,1), FIXED_DEC(stage.note.size,1)};

	for (u8 i = 0; i < stage.keys; i++)
	{
		if (Stage_ShouldDrawPlayerNotes())
		{
			//BF
			note_dst.x = Stage_NoteVisualX(i) - FIXED_DEC(stage.note.size / 2,1);
			note_dst.y = Stage_NoteVisualY(i) - FIXED_DEC(stage.note.size / 2,1);
			if (stage.prefs.downscroll)
				note_dst.y = -note_dst.y - note_dst.h;

			note_dst.x += stage.noteshakex;
			note_dst.y += stage.noteshakey;

			//Base receptor drawn once (matching pass only); the overlay
			//below is already gated the same way
			if (back == stage.player_state[0].hud)
				Stage_DrawStrum(i, &note_src, &note_dst);

			if (back == stage.player_state[0].hud)
			{
				if (Modchart_IsActive())
					Stage_DrawModChartNoteStrum(i, &note_src, &note_dst, stage.player_state[0].hud, &stage.tex_note);
				else
					Stage_DrawNote(&note_src, &note_dst, stage.player_state[0].hud, &stage.tex_note);
			}
		}
		if (Stage_ShouldDrawOpponentNotes())
		{
			//Opponent
			note_dst.x = Stage_NoteVisualX(i + stage.keys) - FIXED_DEC(stage.note.size / 2,1);
			note_dst.y = Stage_NoteVisualY(i + stage.keys) - FIXED_DEC(stage.note.size / 2,1);
			// Adjust note_dst up by 32 when back is true on downscroll during StageId_Max
			if (stage.prefs.downscroll)
				note_dst.y = -note_dst.y - note_dst.h;

			note_dst.x += stage.noteshakex;
			note_dst.y += stage.noteshakey;

			if (back == stage.player_state[1].hud)
				Stage_DrawStrum(i + stage.keys, &note_src, &note_dst);

			if (back == stage.player_state[1].hud)
			{
				if (Modchart_IsActive())
					Stage_DrawModChartNoteStrum(i + stage.keys, &note_src, &note_dst, stage.player_state[1].hud, &stage.tex_note);
				else
					Stage_DrawNote(&note_src, &note_dst, stage.player_state[1].hud, &stage.tex_note);
			}
		}
	}
}

static void Stage_DrawNotes(boolean back)
{
	if (Stage_UsesCustomNoteDraw())
	{
		if (back)
		{
			Note *notes_end = Stage_GetNotesEnd();

			while (stage.cur_note < notes_end && stage.cur_note->pos != CHART_POS_END)
			{
				Note *note = stage.cur_note;
				fixed_t note_fp = (fixed_t)note->pos << FIXED_SHIFT;
				u8 bot = stage.prefs.botplay || ((stage.prefs.mode >= StageMode_2P) ? 0 : note->is_opponent);
				PlayerState *this = &stage.player_state[note->is_opponent ? 1 : 0];
				if (note_fp + stage.late_safe >= stage.note_scroll)
					break;

				if (!stage.movie_is_playing && stage.swap_grace_frames > 0)
				{
					note->type |= NOTE_FLAG_HIT;
				}
				else if (stage.movie_is_playing &&
				         stage.stage_id != StageId_Max &&
				         stage.stage_id != StageId_Max)
				{
					note->type |= NOTE_FLAG_HIT;
				}
				else
				{
					if ((note->type == NOTE_FLAG_DANGER) && !bot)
					{
						this->health -= 4750;
						Stage_CutVocal();
						Stage_MissNote(this);
					}

					if ((note->type == NOTE_FLAG_STATIC) && !bot)
					{
						Audio_PlaySound(Sounds[4], 0x3fff);
						this->health -= 2000;
						stage.hitstatic = 10;
						Stage_CutVocal();
						Stage_MissNote(this);
					}

					if (!(note->type & (NOTE_FLAG_HIT | NOTE_FLAG_MINE | NOTE_FLAG_PHANTOM | NOTE_FLAG_POLICE | NOTE_FLAG_MAGIC)) && !bot)
					{
						if (stage.prefs.mode < StageMode_Net1 || note->is_opponent == ((stage.prefs.mode == StageMode_Net1) ? 0 : 1))
						{
							this->health -= 475;
							Stage_CutVocal();
							Stage_MissNote(this);
						}
					}
				}

				if ((stage.cur_note + 1) < notes_end)
					stage.cur_note++;
				else
					break;
			}
		}
		return;
	}

	Note *notes_end = Stage_GetNotesEnd();

	//Initialize scroll state
	SectionScroll scroll;
	scroll.start = stage.time_base;

	Section *scroll_section = stage.section_base;
	Stage_GetSectionScroll(&scroll, scroll_section);

	//Push scroll back until cur_note is properly contained
	while (scroll.start_step > stage.cur_note->pos)
	{
		//Look for previous section
		Section *prev_section = Stage_GetPrevSection(scroll_section);
		if (prev_section == NULL)
			break;

		//Push scroll back
		scroll_section = prev_section;
		Stage_GetSectionScroll(&scroll, scroll_section);
		scroll.start -= scroll.length;
	}

	//Draw notes (side visibility is frame-constant; hoist out of the scan)
	boolean draw_player = Stage_ShouldDrawPlayerNotes();
	boolean draw_opponent = Stage_ShouldDrawOpponentNotes();

	//Section-invariant scroll math (recomputed when section changes)
	fixed_t time_base = scroll.start - stage.song_time;
	fixed_t pos_scale = FIXED_DIV(scroll.length, scroll.length_step);
	fixed_t size_const = FIXED_MUL(FIXED_DEC(5,3), FIXED_MUL(scroll.length, FIXED_DEC(12 * 150, 1) / scroll.length_step)) + FIXED_UNIT;

	for (Note *note = stage.cur_note; note < notes_end && note->pos != CHART_POS_END; note++)
	{
		// Check visibility based on which side the note belongs to
		if (note->is_opponent)
		{
			if (!draw_opponent)
				continue;
		}
		else
		{
			if (!draw_player)
				continue;
		}

		//Update scroll (recompute section invariants on section change)
		while (note->pos >= scroll_section->end)
		{
			//Push scroll forward
			scroll.start += scroll.length;
			Stage_GetSectionScroll(&scroll, ++scroll_section);
			time_base = scroll.start - stage.song_time;
			pos_scale = FIXED_DIV(scroll.length, scroll.length_step);
			size_const = FIXED_MUL(FIXED_DEC(5,3), FIXED_MUL(scroll.length, FIXED_DEC(12 * 150, 1) / scroll.length_step)) + FIXED_UNIT;
		}

		//Check if opponent should draw as bot
		u8 bot = stage.prefs.botplay || ((stage.prefs.mode >= StageMode_2P) ? 0 : note->is_opponent);

		//Get note information
		u8 i = note->is_opponent;
		cur_note_draw_player = i;
		PlayerState *this = &stage.player_state[i];
		boolean note_hud = this->hud;
		if (note->type & NOTE_FLAG_ALTCHART)
			note_hud = (note->type & NOTE_FLAG_ALT_BG) ? false : true;
		u32 note_type = Stage_GetNoteType(note);
		u8 note_index = (note_type % stage.keys) + (note->is_opponent ? stage.keys : 0);

		//Cache visual positions (used by multiple note-type draw blocks)
		fixed_t note_vx = Stage_NoteVisualX(note_index);
		fixed_t note_vy = Stage_NoteVisualY(note_index);

		fixed_t note_fp = (fixed_t)note->pos << FIXED_SHIFT;
		//Multiply instead of divide: time = time_base + pos_scale * (note->pos - scroll.start_step)
		fixed_t time = time_base + FIXED_MUL(pos_scale, (fixed_t)(note->pos - scroll.start_step));
		//funkinmodchartpak: per-side scroll-speed (xmod/boost/brake)
		time = Stage_ModScrollTime(time, i);
		//Per-side scroll speed multiplier (player / opponent)
		fixed_t scroll_spd = stage.speed;
		if (note->is_opponent)
			scroll_spd = FIXED_MUL(scroll_spd, stage.opponent_scroll_speed_mult);
		else
			scroll_spd = FIXED_MUL(scroll_spd, stage.player_scroll_speed_mult);
		fixed_t y;
		fixed_t size;
		fixed_t offset;

		if (!back)
		{
			y = FIXED_MUL(FIXED_DEC(5,3), time * 150);
			size = size_const;
			offset = (FIXED_DEC(MUtil_Smooth(time), 256) * 32);
		}
		else if (back)
		{
			y = note_vy + FIXED_MUL(scroll_spd, time * 150);
			size = scroll.size;
			offset = 0;
		}

		// Check if went above screen
		if (y < FIXED_DEC(-stage.note.size / 2 - SCREEN_HEIGHT2, 1))
		{
			// Wait for note to exit late time
			if (note_fp + stage.late_safe >= stage.note_scroll)
				continue;

			// Skip misses during swap grace
			if (!stage.movie_is_playing && stage.swap_grace_frames > 0)
			{
				note->type |= NOTE_FLAG_HIT;

				if ((stage.cur_note + 1) < notes_end)
					stage.cur_note++;

				continue;
			}

			// Skip misses during movies
			if (stage.movie_is_playing)
			{
				note->type |= NOTE_FLAG_HIT;

				if ((stage.cur_note + 1) < notes_end)
					stage.cur_note++;

				continue;
			}

			// Only process notes that haven't already been handled
			if (!(note->type & (NOTE_FLAG_HIT | NOTE_FLAG_MINE |
								NOTE_FLAG_PHANTOM | NOTE_FLAG_POLICE |
								NOTE_FLAG_MAGIC)) && !bot)
			{
				// DANGER note
				if (note->type & NOTE_FLAG_DANGER)
				{
					this->health -= 4750;
					Stage_CutVocal();
					Stage_MissNote(this);
				}
				// STATIC note
				else if (note->type & NOTE_FLAG_STATIC)
				{
					Audio_PlaySound(Sounds[4], 0x3fff);

					this->health -= 2000;
					stage.hitstatic = 10;

					Stage_CutVocal();
					Stage_MissNote(this);
				}
				// Regular missed note
				else
				{
					if (stage.prefs.mode < StageMode_Net1 ||
						i == ((stage.prefs.mode == StageMode_Net1) ? 0 : 1))
					{
						this->health -= 475;
						Stage_CutVocal();
						Stage_MissNote(this);
					}
				}
			}

			// Mark note as processed so it cannot be missed repeatedly
			note->type |= NOTE_FLAG_HIT;

			// Update current note
			if ((stage.cur_note + 1) < notes_end)
				stage.cur_note++;
		}
		else
		{
			//Don't draw if below screen
			RECT note_src;
			RECT_FIXED note_dst;
			if (!back && (y > (FIXED_DEC(480,2) + size) || note->pos == CHART_POS_END))
			{
				break;
			}
			else if (back && (y > (FIXED_DEC(SCREEN_HEIGHT,2) + scroll.size) || note->pos == CHART_POS_END))
			{
				break;
			}

			//Draw note
			if (note->type & NOTE_FLAG_SUSTAIN)
			{
				//Check for sustain clipping
				fixed_t clip;
				if (!back)
				{
					y -= size;
					if ((note->type & (NOTE_FLAG_HIT)) || (bot) || ((this->pad_held & note_key[note_type % stage.keys]) && (note_fp + stage.late_sus_safe >= stage.note_scroll)))
					{
						clip = 0 - y;
						if (clip < 0)
						{
							clip = 0;
						}
					}
					else
					{
						clip = 0;
					}
				}
				else if (back)
				{
					y -= size;
					if ((note->type & (NOTE_FLAG_HIT)) || (bot) || ((this->pad_held & note_key[note_type % stage.keys]) && (note_fp + stage.late_sus_safe >= stage.note_scroll)))
					{
						clip = note_vy - y;
						if (clip < 0)
						{
							clip = 0;
						}
					}
					else
					{
						clip = 0;
					}
				}

				//Draw sustain. The packed chart places the first sustain slice
				//at head + 12 substeps, so explicitly draw the missing head-to-
				//first-slice connector before drawing caps or later body slices.
				if (Modchart_IsActive() && Modchart_GetPerspective(note_index) && note > stage.notes)
				{
					Note *prev_note = note - 1;
					boolean first_sustain = !(prev_note->type & NOTE_FLAG_SUSTAIN) &&
						prev_note->is_opponent == note->is_opponent &&
						Stage_GetNoteType(prev_note) % stage.keys == note_type % stage.keys &&
						prev_note->pos + 12 == note->pos;
					if (first_sustain)
					{
						fixed_t prev_time = (scroll.start - stage.song_time) +
							(scroll.length * (prev_note->pos - scroll.start_step) / scroll.length_step);
						prev_time = Stage_ModScrollTime(prev_time, i);
						fixed_t prev_y;
						fixed_t connector_y;
						fixed_t connector_h;
						RECT connector_src;
						RECT_FIXED connector_dst;
						if (!back)
							prev_y = FIXED_MUL(FIXED_DEC(5,3), prev_time * 150) - size;
						else
							prev_y = note_vy + FIXED_MUL(scroll_spd, prev_time * 150) - size;

						connector_y = Stage_ModProjectedHeadBottom(prev_y + offset,
							FIXED_DEC(stage.note.size, 1), prev_time);
						connector_h = y + offset - connector_y;
						connector_src.x = (note_type % stage.keys) * stage.note.size;
						connector_src.y = stage.note.size * 5;
						connector_src.w = stage.note.size;
						connector_src.h = stage.note.size / 2;
						connector_dst.x = note_vx - FIXED_DEC(stage.note.size / 2,1);
						connector_dst.y = connector_y;
						connector_dst.w = connector_src.w << FIXED_SHIFT;
						connector_dst.h = connector_h;

						if (stage.prefs.downscroll)
						{
							connector_dst.y = -connector_dst.y - connector_dst.h;
							connector_dst.h = -connector_dst.h;
						}
						if (connector_h > 0 && back == note_hud)
							Stage_DrawModchartSustain(note_index, &connector_src, &connector_dst,
								note_hud, &stage.tex_note, prev_time, time);
					}
				}

				if (note->type & NOTE_FLAG_SUSTAIN_END)
				{
					if (clip < (stage.note.size - (stage.note.size / 4)) << FIXED_SHIFT)
					{
						note_src.x = (note_type % stage.keys) * stage.note.size;
						note_src.y = (stage.note.size * 5) + (clip >> FIXED_SHIFT);
						note_src.w = stage.note.size;
						note_src.h = stage.note.size - (clip >> FIXED_SHIFT);

						note_dst.x = note_vx - FIXED_DEC(stage.note.size / 2,1);

						if (!back)
						{
							note_dst.y = note_vy + y + clip;
						}
						else if (back)
						{
							note_dst.y = y + clip;
						}

						note_dst.y += offset;

						note_dst.w = (note_src.w << FIXED_SHIFT);
						note_dst.h = note_src.h << FIXED_SHIFT;

						if (stage.prefs.downscroll)
						{
							note_dst.y = -note_dst.y;
							note_dst.h = -note_dst.h;
						}


						if (back == note_hud)
							Stage_DrawModchartSustainEnd(note_index, &note_src, &note_dst, note_hud, &stage.tex_note, time);
					}
				}
				else
				{
					//Get note height
					fixed_t next_time = (scroll.start - stage.song_time) + (scroll.length * (note->pos + 12 - scroll.start_step) / scroll.length_step);
					next_time = Stage_ModScrollTime(next_time, i);
					fixed_t next_y = 0;

					if (!back)
					{
						next_y = FIXED_MUL(FIXED_DEC(5,3), next_time * 150) - size;
					}
					else if (back)
					{
						next_y = note_vy + FIXED_MUL(scroll_spd, next_time * 150) - size;
					}

					fixed_t next_size = next_y - y;

					if (clip < next_size)
					{
						note_src.x = (note_type % stage.keys) * stage.note.size;
						note_src.y = stage.note.size * 5;
						note_src.w = stage.note.size;
						note_src.h = stage.note.size / 2;  // 32x16 slices for sustain body

						note_dst.x = note_vx - FIXED_DEC(stage.note.size / 2,1);

						if (!back)
						{
							note_dst.y = note_vy + y + clip;
						}
						else if (back)
						{
							note_dst.y = y + clip;
						}

						note_dst.y += offset;

						note_dst.w = note_src.w << FIXED_SHIFT;
						note_dst.h = (next_y - y) - clip;

						if (stage.prefs.downscroll)
							note_dst.y = -note_dst.y - note_dst.h;

						if (back == note_hud)
							Stage_DrawModchartSustain(note_index, &note_src, &note_dst, note_hud, &stage.tex_note, time, next_time);
					}
				}
			}
			else if (note->type & NOTE_FLAG_MINE)
			{
				//Don't draw if already hit
				if (note->type & NOTE_FLAG_HIT)
					continue;

				//Draw note body
				if (stage.keys == 4)
				{
					note_src.x = ((note_type % stage.keys) * stage.note.size);
					note_src.y = 64;
					note_src.w = stage.note.size;
					note_src.h = stage.note.size;
				}
				else if (stage.keys == 5)
				{
					note_src.x = ((note_type % stage.keys) * stage.note.size);
					note_src.y = 64;
					note_src.w = stage.note.size;
					note_src.h = stage.note.size;
				}
				else if (stage.keys == 6)
				{
					note_src.x = ((note_type % stage.keys) * stage.note.size);
					note_src.y = 48;
					note_src.w = stage.note.size;
					note_src.h = stage.note.size;
				}
				else if (stage.keys == 7)
				{
					note_src.x = ((note_type % stage.keys) * stage.note.size);
					note_src.y = 48;
					note_src.w = stage.note.size;
					note_src.h = stage.note.size;
				}
				else if (stage.keys == 9)
				{
					note_src.x = ((note_type % stage.keys) * stage.note.size);
					note_src.y = 32;
					note_src.w = stage.note.size;
					note_src.h = stage.note.size;
				}

				note_dst.x = note_vx - FIXED_DEC(stage.note.size / 2,1);
				if (back == false)
				{
					u8 note_index = note_type % stage.keys;
					if (note->is_opponent) {
						note_index += stage.keys;
					}
					note_dst.y = note_vy + y - FIXED_DEC(stage.note.size / 2,1);
					note_dst.y += offset;
                }
                else
                {
                    note_dst.y = y - FIXED_DEC(stage.note.size / 2,1);
                    note_dst.y += offset;
                }
				note_dst.w = note_src.w << FIXED_SHIFT;
				note_dst.h = note_src.h << FIXED_SHIFT;

				if (stage.prefs.downscroll)
					note_dst.y = -note_dst.y - note_dst.h;

				if (back == note_hud)
				{
					if (Modchart_IsActive())
						Stage_DrawModchartNote(note_index, &note_src, &note_dst, note_hud, &stage.tex_type, time);
					else
						Stage_DrawNote(&note_src, &note_dst, note_hud, &stage.tex_type);
				}
			}
			else if (note->type & NOTE_FLAG_DANGER)
			{
				//Don't draw if already hit
				if (note->type & NOTE_FLAG_HIT)
					continue;

				//Draw note body
				if (stage.keys == 4)
				{
					note_src.x = ((note_type % stage.keys) * stage.note.size);
					note_src.y = 96;
					note_src.w = stage.note.size;
					note_src.h = stage.note.size;
				}
				else if (stage.keys == 5)
				{
					note_src.x = ((note_type % stage.keys) * stage.note.size);
					note_src.y = 96;
					note_src.w = stage.note.size;
					note_src.h = stage.note.size;
				}
				else if (stage.keys == 6)
				{
					note_src.x = ((note_type % stage.keys) * stage.note.size);
					note_src.y = 72;
					note_src.w = stage.note.size;
					note_src.h = stage.note.size;
				}
				else if (stage.keys == 7)
				{
					note_src.x = ((note_type % stage.keys) * stage.note.size);
					note_src.y = 72;
					note_src.w = stage.note.size;
					note_src.h = stage.note.size;
				}
				else if (stage.keys == 9)
				{
					note_src.x = ((note_type % stage.keys) * stage.note.size);
					note_src.y = 48;
					note_src.w = stage.note.size;
					note_src.h = stage.note.size;
				}

				note_dst.x = note_vx - FIXED_DEC(stage.note.size / 2,1);
				if (back == false)
				{
					u8 note_index = note_type % stage.keys;
					if (note->is_opponent) {
						note_index += stage.keys;
					}
					note_dst.y = note_vy + y - FIXED_DEC(stage.note.size / 2,1);
					note_dst.y += offset;
                }
                else
                {
                    note_dst.y = y - FIXED_DEC(stage.note.size / 2,1);
                    note_dst.y += offset;
                }
				note_dst.w = note_src.w << FIXED_SHIFT;
				note_dst.h = note_src.h << FIXED_SHIFT;

				if (stage.prefs.downscroll)
					note_dst.y = -note_dst.y - note_dst.h;

				if (back == note_hud)
				{
					if (Modchart_IsActive())
						Stage_DrawModchartNote(note_index, &note_src, &note_dst, note_hud, &stage.tex_type, time);
					else
						Stage_DrawNote(&note_src, &note_dst, note_hud, &stage.tex_type);
				}
			}
			else if (note->type & NOTE_FLAG_STATIC)
			{
				//Don't draw if already hit
				if (note->type & NOTE_FLAG_HIT)
					continue;

				//Draw note body
				if (stage.keys == 4)
				{
					note_src.x = ((note_type % stage.keys) * stage.note.size);
					note_src.y = 0;
					note_src.w = stage.note.size;
					note_src.h = stage.note.size;
				}
				else if (stage.keys == 5)
				{
					note_src.x = ((note_type % stage.keys) * stage.note.size);
					note_src.y = 0;
					note_src.w = stage.note.size;
					note_src.h = stage.note.size;
				}
				else if (stage.keys == 6)
				{
					note_src.x = ((note_type % stage.keys) * stage.note.size);
					note_src.y = 0;
					note_src.w = stage.note.size;
					note_src.h = stage.note.size;
				}
				else if (stage.keys == 7)
				{
					note_src.x = ((note_type % stage.keys) * stage.note.size);
					note_src.y = 0;
					note_src.w = stage.note.size;
					note_src.h = stage.note.size;
				}
				else if (stage.keys == 9)
				{
					note_src.x = ((note_type % stage.keys) * stage.note.size);
					note_src.y = 0;
					note_src.w = stage.note.size;
					note_src.h = stage.note.size;
				}

				note_dst.x = note_vx - FIXED_DEC(stage.note.size / 2,1);
				if (back == false)
				{
					u8 note_index = note_type % stage.keys;
					if (note->is_opponent) {
						note_index += stage.keys;
					}
					note_dst.y = note_vy + y - FIXED_DEC(stage.note.size / 2,1);
					note_dst.y += offset;
                }
                else
                {
                    note_dst.y = y - FIXED_DEC(stage.note.size / 2,1);
                    note_dst.y += offset;
                }
				note_dst.w = note_src.w << FIXED_SHIFT;
				note_dst.h = note_src.h << FIXED_SHIFT;

				if (stage.prefs.downscroll)
					note_dst.y = -note_dst.y - note_dst.h;

				if (back == note_hud)
				{
					if (Modchart_IsActive())
						Stage_DrawModchartNote(note_index, &note_src, &note_dst, note_hud, &stage.tex_type, time);
					else
						Stage_DrawNote(&note_src, &note_dst, note_hud, &stage.tex_type);
				}
			}
			else if (note->type & NOTE_FLAG_PHANTOM)
			{
				//Don't draw if already hit
				if (note->type & NOTE_FLAG_HIT)
					continue;

				//Draw note body
				if (stage.keys == 4)
				{
					note_src.x = ((note_type % stage.keys) * stage.note.size);
					note_src.y = 32;
					note_src.w = stage.note.size;
					note_src.h = stage.note.size;
				}
				else if (stage.keys == 5)
				{
					note_src.x = ((note_type % stage.keys) * stage.note.size);
					note_src.y = 32;
					note_src.w = stage.note.size;
					note_src.h = stage.note.size;
				}
				else if (stage.keys == 6)
				{
					note_src.x = ((note_type % stage.keys) * stage.note.size);
					note_src.y = 24;
					note_src.w = stage.note.size;
					note_src.h = stage.note.size;
				}
				else if (stage.keys == 7)
				{
					note_src.x = ((note_type % stage.keys) * stage.note.size);
					note_src.y = 24;
					note_src.w = stage.note.size;
					note_src.h = stage.note.size;
				}
				else if (stage.keys == 9)
				{
					note_src.x = ((note_type % stage.keys) * stage.note.size);
					note_src.y = 16;
					note_src.w = stage.note.size;
					note_src.h = stage.note.size;
				}

				note_dst.x = note_vx - FIXED_DEC(stage.note.size / 2,1);
				if (back == false)
				{
					u8 note_index = note_type % stage.keys;
					if (note->is_opponent) {
						note_index += stage.keys;
					}
					note_dst.y = note_vy + y - FIXED_DEC(stage.note.size / 2,1);
					note_dst.y += offset;
                }
                else
                {
                    note_dst.y = y - FIXED_DEC(stage.note.size / 2,1);
                    note_dst.y += offset;
                }
				note_dst.w = note_src.w << FIXED_SHIFT;
				note_dst.h = note_src.h << FIXED_SHIFT;

				if (stage.prefs.downscroll)
					note_dst.y = -note_dst.y - note_dst.h;

				if (back == note_hud)
				{
					if (Modchart_IsActive())
						Stage_DrawPhantomModchartNote(note_index, &note_src, &note_dst, note_hud, &stage.tex_type, time);
					else
						Stage_DrawPhantomNote(&note_src, &note_dst, note_hud, &stage.tex_type);
				}
			}
			else if (note->type & NOTE_FLAG_POLICE)
			{
				//Don't draw if already hit
				if (note->type & NOTE_FLAG_HIT)
					continue;

				//Draw note body
				if (stage.keys == 4)
				{
					note_src.x = ((note_type % stage.keys) * stage.note.size);
					note_src.y = 0 + ((animf_count & 0x6) << 5);
					note_src.w = stage.note.size;
					note_src.h = stage.note.size;
				}
				else if (stage.keys == 5)
				{
					note_src.x = ((note_type % stage.keys) * stage.note.size);
					note_src.y = 0 + ((animf_count & 0x6) << 5);
					note_src.w = stage.note.size;
					note_src.h = stage.note.size;
				}
				else if (stage.keys == 6)
				{
					note_src.x = ((note_type % stage.keys) * stage.note.size);
					note_src.y = 0 + ((animf_count & 0x6) << 5);
					note_src.w = stage.note.size;
					note_src.h = stage.note.size;
				}
				else if (stage.keys == 7)
				{
					note_src.x = ((note_type % stage.keys) * stage.note.size);
					note_src.y = 0 + ((animf_count & 0x6) << 5);
					note_src.w = stage.note.size;
					note_src.h = stage.note.size;
				}
				else if (stage.keys == 9)
				{
					note_src.x = ((note_type % stage.keys) * stage.note.size);
					note_src.y = 0 + ((animf_count & 0x6) << 5);
					note_src.w = stage.note.size;
					note_src.h = stage.note.size;
				}

				note_dst.x = note_vx - FIXED_DEC(stage.note.size / 2,1);
				if (back == false)
				{
					u8 note_index = note_type % stage.keys;
					if (note->is_opponent) {
						note_index += stage.keys;
					}
					note_dst.y = note_vy + y - FIXED_DEC(stage.note.size / 2,1);
					note_dst.y += offset;
                }
                else
                {
                    note_dst.y = y - FIXED_DEC(stage.note.size / 2,1);
                    note_dst.y += offset;
                }
				note_dst.w = note_src.w << FIXED_SHIFT;
				note_dst.h = note_src.h << FIXED_SHIFT;

				if (stage.prefs.downscroll)
					note_dst.y = -note_dst.y - note_dst.h;

				if (back == note_hud)
				{
					if (Modchart_IsActive())
						Stage_DrawModchartNote(note_index, &note_src, &note_dst, note_hud, &stage.tex_type2, time);
					else
						Stage_DrawNote(&note_src, &note_dst, note_hud, &stage.tex_type2);
				}
			}
			else if (note->type & NOTE_FLAG_MAGIC)
			{
				//Don't draw if already hit
				if (note->type & NOTE_FLAG_HIT)
					continue;

				//Draw note body
				if (stage.keys == 4)
				{
					note_src.x = ((note_type % stage.keys) * stage.note.size);
					note_src.y = 128 + ((animf_count & 0x2) * 16);
					note_src.w = stage.note.size;
					note_src.h = stage.note.size;
				}
				else if (stage.keys == 5)
				{
					note_src.x = ((note_type % stage.keys) * stage.note.size);
					note_src.y = 128 + ((animf_count & 0x2) * 16);
					note_src.w = stage.note.size;
					note_src.h = stage.note.size;
				}
				else if (stage.keys == 6)
				{
					note_src.x = ((note_type % stage.keys) * stage.note.size);
					note_src.y = 96 + ((animf_count & 0x2) * 16);
					note_src.w = stage.note.size;
					note_src.h = stage.note.size;
				}
				else if (stage.keys == 7)
				{
					note_src.x = ((note_type % stage.keys) * stage.note.size);
					note_src.y = 96 + ((animf_count & 0x2) * 16);
					note_src.w = stage.note.size;
					note_src.h = stage.note.size;
				}
				else if (stage.keys == 9)
				{
					note_src.x = ((note_type % stage.keys) * stage.note.size);
					note_src.y = 64 + ((animf_count & 0x2) * 16);
					note_src.w = stage.note.size;
					note_src.h = stage.note.size;
				}

				note_dst.x = note_vx - FIXED_DEC(stage.note.size / 2,1);
				if (back == false)
				{
					u8 note_index = note_type % stage.keys;
					if (note->is_opponent) {
						note_index += stage.keys;
					}
					note_dst.y = note_vy + y - FIXED_DEC(stage.note.size / 2,1);
					note_dst.y += offset;
                }
                else
                {
                    note_dst.y = y - FIXED_DEC(stage.note.size / 2,1);
                    note_dst.y += offset;
                }
				note_dst.w = note_src.w << FIXED_SHIFT;
				note_dst.h = note_src.h << FIXED_SHIFT;

				if (stage.prefs.downscroll)
					note_dst.y = -note_dst.y - note_dst.h;

				if (back == note_hud)
				{
					if (Modchart_IsActive())
						Stage_DrawModchartNote(note_index, &note_src, &note_dst, note_hud, &stage.tex_type, time);
					else
						Stage_DrawNote(&note_src, &note_dst, note_hud, &stage.tex_type);
				}
			}
			else
			{
				//Don't draw if already hit
				if (note->type & NOTE_FLAG_HIT)
					continue;

				//Draw note
				note_src.x = ((note_type % stage.keys) * stage.note.size);
				note_src.y = stage.note.size;
				note_src.w = stage.note.size;
				note_src.h = stage.note.size;

				note_dst.x = note_vx - FIXED_DEC(stage.note.size / 2,1);
				if (back == false)
				{
					u8 note_index = note_type % stage.keys;
					if (note->is_opponent) {
						note_index += stage.keys;
					}
					note_dst.y = note_vy + y - FIXED_DEC(stage.note.size / 2,1);
					note_dst.y += offset;
                }
                else
                {
                    note_dst.y = y - FIXED_DEC(stage.note.size / 2,1);
                    note_dst.y += offset;
                }
				note_dst.w = note_src.w << FIXED_SHIFT;
				note_dst.h = note_src.h << FIXED_SHIFT;

				if (stage.prefs.downscroll)
					note_dst.y = -note_dst.y - note_dst.h;

				if (back == note_hud)
				{
					if (Modchart_IsActive())
						Stage_DrawModchartNote(note_index, &note_src, &note_dst, note_hud, &stage.tex_note, time);
					else
						Stage_DrawNote(&note_src, &note_dst, note_hud, &stage.tex_note);
				}
			}
		}
	}

	//Draw HUD Notes
	Stage_DrawHUDNotes(back);
}

//Timer Code
#include "audio_def.h"

static void Stage_TimerGetLength(void)
{
    const XA_TrackDef1 *track_def1;
    const XA_TrackDef2 *track_def2;
	const XA_TrackDef3 *track_def3;
	const XA_TrackDef4 *track_def4;

	if (stage.stage_id >= StageId_1_1 && stage.stage_id <= StageId_3_3)
	{
		currentDisc = 1;
	}
	if (stage.stage_id >= StageId_4_1 && stage.stage_id <= StageId_4_10)
	{
		currentDisc = 2;
	}
	if (stage.stage_id >= StageId_5_1 && stage.stage_id <= StageId_5_3)
	{
		currentDisc = 3;
	}
	if (stage.stage_id >= StageId_6_1 && stage.stage_id <= StageId_6_6)
	{
		currentDisc = 4;
	}
    // Select the correct track array based on the current disc
    if (currentDisc == 1) {
        track_def1 = &xa_tracks_disc1[stage.stage_def->music_track];
    } else if (currentDisc == 2) {
        track_def2 = &xa_tracks_disc2[stage.stage_def->music_track];
    }
	else if (currentDisc == 3) {
        track_def3 = &xa_tracks_disc3[stage.stage_def->music_track];
    }
	else if (currentDisc == 4) {
        track_def4 = &xa_tracks_disc4[stage.stage_def->music_track];
    }

    // Calculate the timer length from the track length
	if (currentDisc == 1) {
    	stage.timerlength = (track_def1->length / 75 / IO_SECT_SIZE) - 1; // Convert in seconds
	}
	if (currentDisc == 2) {
		stage.timerlength = (track_def2->length / 75 / IO_SECT_SIZE) - 1; // Convert in seconds
	}
	if (currentDisc == 3) {
		stage.timerlength = (track_def3->length / 75 / IO_SECT_SIZE) - 1; // Convert in seconds
	}
	if (currentDisc == 4) {
		stage.timerlength = (track_def4->length / 75 / IO_SECT_SIZE) - 1; // Convert in seconds
	}

    // Calculate minutes and seconds
    stage.timermin = stage.timerlength / 60;
    stage.timersec = stage.timerlength % 60;

    stage.timepassed = 0;
}

static void Stage_TimerUpdateRemaining(void)
{
	u64 elapsed_seconds = stage.timepassed / FIXED_UNIT;
	u64 remaining = (elapsed_seconds < stage.timerlength) ? (stage.timerlength - elapsed_seconds) : 0;

	stage.timermin = remaining / 60;
	stage.timersec = remaining % 60;
}

static void Stage_TimerAdvance(void)
{
	/* Use the chart's absolute playback clock instead of accumulating a second
	 * timer.  Keeping the value in u64 makes the HUD immune to long-song
	 * counter drift and ensures hiding the HUD never pauses its state. */
	if (stage.song_time >= 0)
	{
		u64 timer_end = stage.timerlength * FIXED_UNIT;
		u64 playback_time = (u64)(u32)stage.song_time;

		stage.timepassed = (playback_time < timer_end) ? playback_time : timer_end;
	}

	Stage_TimerUpdateRemaining();
}

static void Stage_TimerTick(void)
{
	//don't draw timer if "song timer" option not be enable
	if (stage.prefs. songtimer)
	{
		char text[0x80];

		//format string
		sprintf(text, "%u : %s%u", (u32)stage.timermin, (stage.timersec > 9) ?"" :"0", (u32)stage.timersec); //making this for avoid cases like 1:4

		//Draw text
		stage.font_cdr.draw(&stage.font_cdr,
		text,
		FIXED_DEC(-18,1) + stage.noteshakex,
		(stage.prefs.downscroll) ? FIXED_DEC(103,1) + stage.noteshakey : FIXED_DEC(-111,1) + stage.noteshakey,
		FontAlign_Left
	);

		//draw square length
		RECT square_black = {0, 252, 111, 4};
		RECT square_fill = {0, 252, (stage.timerlength != 0) ? (u16)((110ULL * stage.timepassed) / (stage.timerlength * FIXED_UNIT)) : 0, 4};

		RECT_FIXED square_dst = {
		FIXED_DEC(-56,1),
		FIXED_DEC(-110,1),
		0,
		FIXED_DEC(4,1)
	};

		if (stage.prefs.downscroll)
			square_dst.y = -square_dst.y - square_dst.h + FIXED_DEC(1,1);

		square_dst.x += stage.noteshakex;
		square_dst.y += stage.noteshakey;

		square_dst.w = square_fill.w << FIXED_SHIFT;
		Stage_DrawTex(&stage.tex_hud0, &square_fill, &square_dst, stage.bump, FIXED_DEC(100,100), stage.camera.hudangle);

		square_dst.w = square_black.w << FIXED_SHIFT;
		Stage_DrawTexCol(&stage.tex_hud0, &square_black, &square_dst, stage.bump, FIXED_DEC(100,100), stage.camera.hudangle, 0, 0, 0);
	}
}

static void Stage_OrangeTimerTick(void)
{
	//don't draw timer if "song timer" option not be enable
	if (stage.prefs.songtimer)
	{
		char text[0x80];

		//format string
		sprintf(text, "%u : %s%u", (u32)stage.timermin, (stage.timersec > 9) ?"" :"0", (u32)stage.timersec); //making this for avoid cases like 1:4

		//Draw text
		if (hudEnabled == 1)
		{
			stage.font_cdr.draw_col(&stage.font_cdr,
			text,
			FIXED_DEC(-18,1) + stage.noteshakex,
			(stage.prefs.downscroll) ? FIXED_DEC(104,1) + stage.noteshakey : FIXED_DEC(-112,1) + stage.noteshakey,
			FontAlign_Left,
			255 >> 1,
			255 >> 1,
			255 >> 1
		);
		}

		//draw square length
		RECT square_black = {0, 154, 111, 4};
		RECT square_fill = {0, 154, (stage.timerlength != 0) ? (u16)((110ULL * stage.timepassed) / (stage.timerlength * FIXED_UNIT)) : 0, 4};

		RECT_FIXED square_dst = {
		FIXED_DEC(-56,1),
		FIXED_DEC(-110,1),
		0,
		FIXED_DEC(4,1)
	};

		if (stage.prefs.downscroll)
			square_dst.y = -square_dst.y - square_dst.h + FIXED_DEC(1,1);

		square_dst.x += stage.noteshakex;
		square_dst.y += stage.noteshakey;

		square_dst.w = square_fill.w << FIXED_SHIFT;
		Stage_DrawTexCol(&stage.tex_hud0, &square_fill, &square_dst, stage.bump, FIXED_DEC(100,100), stage.camera.hudangle, 255 >> 1, 128 >> 1, 0 >> 1);

		square_dst.w = square_black.w << FIXED_SHIFT;
		Stage_DrawTexCol(&stage.tex_hud0, &square_black, &square_dst, stage.bump, FIXED_DEC(100,100), stage.camera.hudangle, 0, 0, 0);
	}
}

int soundcooldown;
int drawshit;

static void Stage_CountDown(void)
{
	switch(stage.song_step)
	{
		case -20:
			if (soundcooldown == 0)
				Audio_PlaySound(Sounds[0], 0x3fff);
			soundcooldown ++;
			break;
		case -16:
			soundcooldown = 0;
			break;
		case -15:
			drawshit = 3;
			if (soundcooldown == 0)
				Audio_PlaySound(Sounds[1], 0x3fff);
			soundcooldown ++;
			break;
		case -11:
			soundcooldown = 0;
			break;
		case -10:
			drawshit = 2;
			if (soundcooldown == 0)
				Audio_PlaySound(Sounds[2], 0x3fff);
			soundcooldown ++;
			break;
		case -6:
			soundcooldown = 0;
			break;
		case -5:
			drawshit = 1;
			if (soundcooldown == 0)
				Audio_PlaySound(Sounds[3], 0x3fff);
			soundcooldown ++;
			break;
	}

	s8 sequence = 2 - (-stage.song_step) / 5;

	s8 special;

	special = 0;

	RECT sequence_src = {
		((sequence + special) % 2) * 100,
		((sequence + special) / 2) * 50,
		100,
		50
		};
	RECT_FIXED sequence_dst = {
		FIXED_DEC(-85,1) + stage.noteshakex,
		FIXED_DEC(-50,1) + stage.noteshakey,
		FIXED_DEC(100 * 2,1),
		FIXED_DEC(50 * 2,1)};

	if (stage.song_step > -15)
	Stage_DrawTex(&stage.tex_hude, &sequence_src, &sequence_dst, stage.bump, FIXED_DEC(100,100), stage.camera.hudangle);
}

//Stage loads
static void Stage_LoadPlayer(void)
{
	//Load player character
	Character_Free(stage.player);
	if (stage.stage_def->pchar.new != NULL) {
		stage.player = stage.stage_def->pchar.new(stage.stage_def->pchar.x, stage.stage_def->pchar.y, stage.stage_def->pchar.scale);
	}
	else
		stage.player = NULL;
}

static void Stage_LoadPlayer2(void)
{
	//Load player character
	Character_Free(stage.player2);
	if (stage.stage_def->pchar2.new != NULL) {
		stage.player2 = stage.stage_def->pchar2.new(stage.stage_def->pchar2.x, stage.stage_def->pchar2.y, stage.stage_def->pchar2.scale);
	}
	else
		stage.player2 = NULL;
}

static void Stage_LoadOpponent(void)
{
	//Load opponent character
	Character_Free(stage.opponent);
	if (stage.stage_def->ochar.new != NULL) {
		stage.opponent = stage.stage_def->ochar.new(stage.stage_def->ochar.x, stage.stage_def->ochar.y, stage.stage_def->ochar.scale);
	}
	else
		stage.opponent = NULL;
}

static void Stage_LoadOpponent2(void)
{
	//Load opponent character
	Character_Free(stage.opponent2);
	if (stage.stage_def->ochar2.new != NULL) {
		stage.opponent2 = stage.stage_def->ochar2.new(stage.stage_def->ochar2.x, stage.stage_def->ochar2.y, stage.stage_def->ochar2.scale);
	}
	else
		stage.opponent2 = NULL;
}

static void Stage_LoadGirlfriend(void)
{
	//Load girlfriend character
	Character_Free(stage.gf);
	if (stage.stage_def->gchar.new != NULL)
		stage.gf = stage.stage_def->gchar.new(stage.stage_def->gchar.x, stage.stage_def->gchar.y, stage.stage_def->gchar.scale);
	else
		stage.gf = NULL;
}

static void Stage_LoadStage(void)
{
	//Load back
	if (stage.back != NULL)
		stage.back->free(stage.back);
	stage.back = stage.stage_def->back();
}

// Helper function to get week and song from StageId
static void Stage_GetWeekSongFromId(StageId id, int *week, int *song)
{
	// Map StageId to week and song based on the StageId enum
	// This is a simplified mapping - we should update this based on actual StageId values
	switch (id) {
		// Week 1
		case StageId_1_1: *week = 1; *song = 1; break;
		case StageId_1_2: *week = 1; *song = 2; break;
		case StageId_1_3: *week = 1; *song = 3; break;
		case StageId_1_4: *week = 1; *song = 4; break;
		
		// Week 2
		case StageId_2_1: *week = 2; *song = 1; break;
		case StageId_2_2: *week = 2; *song = 2; break;
		case StageId_2_3: *week = 2; *song = 3; break;
		
		// Week 3
		case StageId_3_1: *week = 3; *song = 1; break;
		case StageId_3_2: *week = 3; *song = 2; break;
		case StageId_3_3: *week = 3; *song = 3; break;
		
		// Week 4
		case StageId_4_1: *week = 4; *song = 1; break;
		case StageId_4_2: *week = 4; *song = 2; break;
		case StageId_4_3: *week = 4; *song = 3; break;
		case StageId_4_4: *week = 4; *song = 4; break;
		case StageId_4_5: *week = 4; *song = 5; break;
		case StageId_4_6: *week = 4; *song = 6; break;
		case StageId_4_7: *week = 4; *song = 7; break;
		case StageId_4_8: *week = 4; *song = 8; break;
		case StageId_4_9: *week = 4; *song = 9; break;
		case StageId_4_10: *week = 4; *song = 10; break;
		
		// Week 5
		case StageId_5_1: *week = 5; *song = 1; break;
		case StageId_5_2: *week = 5; *song = 2; break;
		case StageId_5_3: *week = 5; *song = 3; break;
		
		// Week 6
		case StageId_6_1: *week = 6; *song = 1; break;
		case StageId_6_2: *week = 6; *song = 2; break;
		case StageId_6_3: *week = 6; *song = 3; break;
		case StageId_6_4: *week = 6; *song = 4; break;
		case StageId_6_5: *week = 6; *song = 5; break;
		case StageId_6_6: *week = 6; *song = 6; break;
		
		// Default fallback
		default: *week = 1; *song = 1; break;
	}
}

static boolean Stage_FindChartPath(char *path, char diff)
{
	const char *name = stage.stage_def->song_name;
	int week, song;

	if (name == NULL || name[0] == '\0')
		return false;

	Stage_GetWeekSongFromId(stage.stage_id, &week, &song);

	// PSX CD-ROM records are always uppercase (mkpsxiso uppercases every
	// name), and the BIOS search is case-sensitive: build the single
	// canonical all-caps path. No lowercase probing (it can never match
	// on hardware and only wastes CD seeks).
	char upper_name[32];
	size_t i;
	for (i = 0; i < sizeof(upper_name) - 1 && name[i] != '\0'; i++)
		upper_name[i] = toupper(name[i]);
	upper_name[i] = '\0';

	sprintf(path, "\\CHART\\%s\\%d.%d%c.CHT;1", upper_name, week, song, toupper(diff));
	if (!IO_ExistFile(path))
		sprintf(path, "\\CHART\\%d.%d%c.CHT;1", week, song, toupper(diff));
	return IO_ExistFile(path);
}

static void Stage_LoadChart(void)
{
 	//Load stage data
 	char chart_path[96];
	CdlFILE chart_file;
 	Stage_FindChartPath(chart_path, "ENH"[stage.stage_diff]);

 	if (stage.chart_data != NULL)
 		Mem_Free(stage.chart_data);
	IO_FindFile(&chart_file, chart_path);
 	stage.chart_data = IO_ReadFile(&chart_file);
 	u8 *chart_byte = (u8*)stage.chart_data;
	size_t chart_size = chart_file.size;

// Parse chart format. Legacy 32-bit charts use:
   	// [u32 speed_fixed][u16 keys][u8 lanes][u32 note_offset] (11-byte header) or
   	// [u32 speed_fixed][u16 keys][u32 note_offset] (10-byte header).
   	// New u64-capable charts use [u32 speed_fixed][u16 keys][u8 lanes][u32 note_offset][u32 magic]
   	// with 64-bit section/note/event values and a 15-byte header.
   	fixed_t speed_fixed = (fixed_t)((u32)chart_byte[0] | ((u32)chart_byte[1] << 8) | ((u32)chart_byte[2] << 16) | ((u32)chart_byte[3] << 24));
   	u16 keys = (u16)(chart_byte[4] | (chart_byte[5] << 8));
    	u8 lanes, header_size;
    	u32 note_off;
    	boolean use_u64_chart = true; // force u64 chart for all songs
 	lanes = chart_byte[6];
 	note_off = (u32)chart_byte[7] | ((u32)chart_byte[8] << 8) | ((u32)chart_byte[9] << 16) | ((u32)chart_byte[10] << 24);
 	header_size = 15;
 	if (note_off < header_size || note_off > chart_size)
 		note_off = header_size;
   	u8 *section_p = chart_byte + header_size;
  	u8 *note_p = chart_byte + note_off;
 	u8 *event_p = chart_byte + chart_size; // events immediately follow notes in file
 	u8 *chart_end = chart_byte + chart_size;
 	size_t field_size = 8;
 	size_t section_size = 12;
 	size_t note_size = 14;
 	size_t event_size = 32;

	// Count sections and notes
	size_t sections = (note_off - header_size) / section_size;
	size_t notes = 0;
	boolean notes_terminated = false;
	for (u8 *np = note_p; (np + note_size) <= chart_end; np += note_size)
	{
		u64 pos = 0;
		for (size_t i = 0; i < field_size; i++)
			pos |= ((u64)np[i]) << (i * 8);
		notes++;
		if (pos == (use_u64_chart ? CHART_POS_END : LEGACY_CHART_POS_END))
		{
			notes_terminated = true;
 			break;
		}
 	}
	if (!notes_terminated)
		notes++;
	// Events start right after notes block
	event_p = note_p + notes * note_size;
	size_t events_cnt = 0;
	boolean events_terminated = false;
	for (u8 *ep = event_p; (ep + event_size) <= chart_end; ep += event_size)
	{
		u64 pos = 0;
		for (size_t i = 0; i < field_size; i++)
			pos |= ((u64)ep[i]) << (i * 8);
		events_cnt++;
		if (pos == (use_u64_chart ? CHART_POS_END : LEGACY_CHART_POS_END))
		{
			events_terminated = true;
 			break;
		}
 	}
	if (events_cnt == 0)
		events_cnt = 1;
	u8 *lyric_p = event_p + events_cnt * event_size;
	if (lyric_p > chart_end)
		lyric_p = chart_end;
	size_t lyric_size = chart_end - lyric_p;
	u64 lyric_file_off = lyric_p - chart_byte;

	// Allocate tightly packed arrays for sections, notes and events
	 size_t sections_size = sections * sizeof(Section);
 	 size_t notes_size = notes * sizeof(Note);
 	 size_t events_size = events_cnt * sizeof(ChartEvent);
 	 size_t notes_off = MEM_ALIGN(sections_size);
 	 size_t events_off = notes_off + MEM_ALIGN(notes_size);
	size_t lyrics_off = events_off + MEM_ALIGN(events_size);
 	u8 *nchart = Mem_Alloc(lyrics_off + lyric_size);
	if (lyric_size != 0)
		memcpy(nchart + lyrics_off, lyric_p, lyric_size);

 	// Copy sections
 	 Section *nsection_p = stage.sections = (Section*)nchart;
 	for (size_t i = 0; i < sections; i++, nsection_p++)
 	 {
 		u8 *sp = section_p + i * section_size;
 		u64 end_val = 0;
 		for (size_t j = 0; j < (use_u64_chart ? 8 : 4); j++)
 			end_val |= ((u64)sp[j]) << (j * 8);
 		nsection_p->end = end_val;
 		if (use_u64_chart)
 			nsection_p->flag = (u32)(sp[8] | (sp[9] << 8) | (sp[10] << 16) | (sp[11] << 24));
 		else
 			nsection_p->flag = (u16)(sp[4] | (sp[5] << 8));
 	 }

 	// Copy notes
 	 Note *nnote_p = stage.notes = (Note*)(nchart + notes_off);
 	for (size_t i = 0; i < notes; i++, nnote_p++)
 	{
 		u8 *np = note_p + i * note_size;
 		if ((np + note_size) <= chart_end)
 		{
 			u64 pos_val = 0;
 			for (size_t j = 0; j < (use_u64_chart ? 8 : 4); j++)
 				pos_val |= ((u64)np[j]) << (j * 8);
 			nnote_p->pos = pos_val;
 			if (nnote_p->pos == (use_u64_chart ? CHART_POS_END : LEGACY_CHART_POS_END))
 				nnote_p->pos = CHART_POS_END;
 			if (use_u64_chart)
 			{
 				nnote_p->type = (u32)(np[8] | (np[9] << 8) | (np[10] << 16) | (np[11] << 24));
 				nnote_p->is_opponent = (u16)(np[12] | (np[13] << 8));
 			}
 			else
 			{
 				nnote_p->type = (u16)(np[4] | (np[5] << 8));
 				nnote_p->is_opponent = (u16)(np[6] | (np[7] << 8));
 			}
 		}
		else
		{
			nnote_p->pos = CHART_POS_END;
			nnote_p->type = 0;
			nnote_p->is_opponent = 0;
		}
  	}

  	// Copy events
 	 ChartEvent *nevent_p = stage.events = (ChartEvent*)(nchart + events_off);
  	for (size_t i = 0; i < events_cnt; i++, nevent_p++)
  	{
 		u8 *ep = event_p + i * event_size;
		if ((ep + event_size) <= chart_end)
		{
			u64 pos_val = 0;
			for (size_t j = 0; j < field_size; j++)
				pos_val |= ((u64)ep[j]) << (j * 8);
			nevent_p->pos = pos_val;
			if (nevent_p->pos == (use_u64_chart ? CHART_POS_END : LEGACY_CHART_POS_END))
				nevent_p->pos = CHART_POS_END;
			u64 event_val = 0;
			for (size_t j = 0; j < field_size; j++)
				event_val |= ((u64)ep[field_size + j]) << (j * 8);
			nevent_p->event = event_val;
			u64 value1_val = 0;
			for (size_t j = 0; j < field_size; j++)
				value1_val |= ((u64)ep[field_size * 2 + j]) << (j * 8);
			nevent_p->value1 = value1_val;
			u64 value2_val = 0;
			for (size_t j = 0; j < field_size; j++)
				value2_val |= ((u64)ep[field_size * 3 + j]) << (j * 8);
		nevent_p->value2 = value2_val;
		// String payloads (baked by funkinchartpak as blob offsets) become
		// pointers into the reformatted chart. Small integer values (StageId
		// numbers, PLAYANIM targets, ...) fail the range guard and pass
		// through untouched.
		u64 variant = nevent_p->event & EVENTS_FLAG_VARIANT;
		if (variant == EVENTS_FLAG_LYRICS || variant == EVENTS_FLAG_SUBTITLE ||
		    variant == EVENTS_FLAG_PLAYANIM)
		{
			if (nevent_p->value1 >= lyric_file_off && nevent_p->value1 < chart_size)
				nevent_p->value1 = (u64)(uintptr_t)(nchart + lyrics_off + (nevent_p->value1 - lyric_file_off));
			else if (variant == EVENTS_FLAG_LYRICS || variant == EVENTS_FLAG_SUBTITLE)
				nevent_p->value1 = (u64)(uintptr_t)"";
		}
		if (variant == EVENTS_FLAG_CHAR)
		{
			if (nevent_p->value2 >= lyric_file_off && nevent_p->value2 < chart_size)
				nevent_p->value2 = (u64)(uintptr_t)(nchart + lyrics_off + (nevent_p->value2 - lyric_file_off));
			else
				nevent_p->value2 = (u64)(uintptr_t)"";
		}
		if (variant == EVENTS_FLAG_STAGE)
		{
			if (nevent_p->value1 >= lyric_file_off && nevent_p->value1 < chart_size)
				nevent_p->value1 = (u64)(uintptr_t)(nchart + lyrics_off + (nevent_p->value1 - lyric_file_off));
		}
	}
 	}

 	// Finalize
 	stage.num_notes = notes;
	Note *notes_end = Stage_GetNotesEnd();
	stage.events_end = stage.events + events_cnt;
  	stage.keys = keys;
   	stage.max_keys = stage.keys * 2;
   	stage.lanes = lanes;

//funkinmodchartpak: load baked strum motion for this song slot
	//(same W.S + difficulty naming as charts: 1.1n.mch). Missing file
	//means a normal chart with zero overhead.
	//Only load if the stage definition has hasModchart set.
	int week, song;
	Stage_GetWeekSongFromId(stage.stage_id, &week, &song);
	printf("Loading modchart (auto): song=%s week=%d song=%d diff=%c\n",
		stage.stage_def->song_name, week, song, "ENH"[stage.stage_diff]);
	Mem_Free(stage.chart_data);
  	 stage.chart_data = (IO_Data)nchart;
	Modchart_Load(stage.stage_def->song_name, week, song, "ENH"[stage.stage_diff]);
	Modchart_SetStageLanes(stage.keys * 2);
	printf("After modchart load: active=%d\n", Modchart_IsActive());

 	 // Reformatted chart already installed before modchart load.

 	 // Swap chart
 	 if (stage.prefs.mode == StageMode_Swap)
 	 {
		for (Note *note = stage.notes; note < notes_end && note->pos != CHART_POS_END; note++)
 			note->is_opponent = !note->is_opponent;
 	 }

 	 // Count max scores
 	 stage.player_state[0].max_score = 0;
 	 stage.player_state[1].max_score = 0;
	for (Note *note = stage.notes; note < notes_end && note->pos != CHART_POS_END; note++)
 	 {
 		 if (note->type & (NOTE_FLAG_SUSTAIN | NOTE_FLAG_MINE | NOTE_FLAG_DANGER | NOTE_FLAG_STATIC | NOTE_FLAG_PHANTOM | NOTE_FLAG_POLICE | NOTE_FLAG_MAGIC | NOTE_FLAG_ALTCHART))
 			 continue;
 		 if (note->is_opponent)
 			 stage.player_state[1].max_score += 35;
 		 else
 			 stage.player_state[0].max_score += 35;
 	 }
 	 if (stage.prefs.mode >= StageMode_2P && stage.player_state[1].max_score > stage.player_state[0].max_score)
 		 stage.max_score = stage.player_state[1].max_score;
 	 else
 		 stage.max_score = stage.player_state[0].max_score;

 	 stage.cur_section = stage.sections;
 	 stage.cur_note = stage.notes;
 	stage.cur_event = stage.events;

 	// Use speed from chart header
 	stage.speed = stage.ogspeed = speed_fixed;
	stage.player_scroll_speed_mult = stage.stage_def->player_scroll_speed_mult != 0
		? stage.stage_def->player_scroll_speed_mult
		: FIXED_DEC(1,1);
	stage.opponent_scroll_speed_mult = stage.stage_def->opponent_scroll_speed_mult != 0
		? stage.stage_def->opponent_scroll_speed_mult
		: FIXED_DEC(1,1);

 	 stage.step_crochet = 0;
 	 stage.time_base = 0;
 	 stage.step_base = 0;
	 stage.song_step = 0;
	 stage.song_beat = 0;
 	 stage.section_base = stage.cur_section;
	 Stage_ChangeBPM(stage.cur_section->flag & SECTION_FLAG_BPM_MASK, 0);


	char event_path[128];
	CdlFILE event_file;
	Stage_GetWeekSongFromId(stage.stage_id, &week, &song);
	
	// Single canonical all-caps probe (see Stage_FindChartPath).
	const char *name = stage.stage_def->song_name;
	if (name != NULL)
	{
		char upper_name[32];
		size_t i;
		for (i = 0; i < sizeof(upper_name) - 1 && name[i] != '\0'; i++)
			upper_name[i] = toupper(name[i]);
		upper_name[i] = '\0';

		// Event files don't have diff character, just "EV"
		sprintf(event_path, "\\CHART\\%s\\%d.%dEV.CHT;1", upper_name, week, song);
		if (!IO_ExistFile(event_path))
			sprintf(event_path, "\\CHART\\%d.%dEV.CHT;1", week, song);
	}
	else
	{
		event_path[0] = 0;
	}
	
	if (IO_ExistFile(event_path) == true)
	{
		if (stage.event_chart_data != NULL)
			Mem_Free(stage.event_chart_data);
		IO_FindFile(&event_file, event_path);
		stage.event_chart_data = IO_ReadFile(&event_file);
	}
	else
	{
		if (stage.event_events != NULL)
			Mem_Free(stage.event_events);
		stage.event_events = NULL;
		stage.event_cur_event = NULL;
		stage.event_chart_data = NULL;
	}

	// Parse external events if present
	if (stage.event_chart_data != NULL)
	{
		// Count legacy external events, terminated by a 32-bit all-ones position.
		u8 *event_p = (u8*)stage.event_chart_data;
		u8 *event_end = event_p + event_file.size;
		size_t event_entry_size = 16;
		size_t events_cnt = 0;
		for (u8 *ep = event_p; (ep + event_entry_size) <= event_end; ep += event_entry_size)
		{
			u64 pos = 0;
			for (size_t i = 0; i < 4; i++)
				pos |= ((u64)ep[i]) << (i * 8);
			events_cnt++;
			if (pos == LEGACY_CHART_POS_END)
			{
				events_terminated = true;
				break;
			}
		}
		if (events_cnt == 0)
			events_cnt = 1;
		u8 *lyric_p = event_p + events_cnt * event_entry_size;
		if (lyric_p > event_end)
			lyric_p = event_end;
		size_t lyric_size = event_end - lyric_p;
		u64 lyric_file_off = lyric_p - (u8*)stage.event_chart_data;

		// Allocate and copy into tightly packed array
		if (stage.event_events != NULL)
			Mem_Free(stage.event_events);
		size_t events_size = MEM_ALIGN(events_cnt * sizeof(ChartEvent));
		u8 *event_mem = (u8*)Mem_Alloc(events_size + lyric_size);
		if (lyric_size != 0)
			memcpy(event_mem + events_size, lyric_p, lyric_size);
		ChartEvent *eevents = (ChartEvent*)event_mem;
		for (size_t i = 0; i < events_cnt; i++)
		{
			u8 *ep = event_p + i * event_entry_size;
			if ((ep + event_entry_size) <= event_end)
			{
				u64 pos_val = 0;
				for (size_t j = 0; j < 4; j++)
					pos_val |= ((u64)ep[j]) << (j * 8);
				eevents[i].pos = pos_val;
				if (eevents[i].pos == LEGACY_CHART_POS_END)
					eevents[i].pos = CHART_POS_END;
				u64 event_val = 0;
				for (size_t j = 0; j < 4; j++)
					event_val |= ((u64)ep[8 + j]) << (j * 8);
				eevents[i].event = event_val;
				u64 value1_val = 0;
				for (size_t j = 0; j < 4; j++)
					value1_val |= ((u64)ep[16 + j]) << (j * 8);
				eevents[i].value1 = value1_val;
				u64 value2_val = 0;
				for (size_t j = 0; j < 4; j++)
					value2_val |= ((u64)ep[24 + j]) << (j * 8);
				eevents[i].value2 = value2_val;
				if ((eevents[i].event & EVENTS_FLAG_VARIANT) == EVENTS_FLAG_LYRICS)
				{
					if (eevents[i].value1 >= lyric_file_off && eevents[i].value1 < event_file.size)
						eevents[i].value1 = (u64)(uintptr_t)(event_mem + events_size + (eevents[i].value1 - lyric_file_off));
					else
						eevents[i].value1 = (u64)(uintptr_t)"";
				}
			}
			else
			{
				eevents[i].pos = CHART_POS_END;
				eevents[i].event = EVENTS_FLAG_PLAYED;
				eevents[i].value1 = 0;
				eevents[i].value2 = 0;
			}
		}

		// Store and set current pointer
		stage.event_events = eevents;
		stage.event_events_end = stage.event_events + events_cnt;
		stage.event_cur_event = stage.event_events;

		// Free raw event chart data to save memory
		Mem_Free(stage.event_chart_data);
		stage.event_chart_data = NULL;
	}
}

static void Stage_LoadSFX(void)
{
	//Load SFX
	CdlFILE file;
	u32* data;

	// Load INTRO0.VAG
	IO_FindFile(&file, "\\SOUNDS\\INTRO0.VAG;1");
	data = IO_ReadFile(&file);
	Sounds[0] = Audio_LoadVAGData(data, file.size);
	Mem_Free(data);

	// Load INTRO1.VAG
	IO_FindFile(&file, "\\SOUNDS\\INTRO1.VAG;1");
	data = IO_ReadFile(&file);
	Sounds[1] = Audio_LoadVAGData(data, file.size);
	Mem_Free(data);

	// Load INTRO2.VAG
	IO_FindFile(&file, "\\SOUNDS\\INTRO2.VAG;1");
	data = IO_ReadFile(&file);
	Sounds[2] = Audio_LoadVAGData(data, file.size);
	Mem_Free(data);

	// Load INTRO3.VAG
	IO_FindFile(&file, "\\SOUNDS\\INTRO3.VAG;1");
	data = IO_ReadFile(&file);
	Sounds[3] = Audio_LoadVAGData(data, file.size);
	Mem_Free(data);

	//Load HITSTAT.VAG
	IO_FindFile(&file, "\\SOUNDS\\HITSTAT.VAG;1");
	data = IO_ReadFile(&file);
	Sounds[4] = Audio_LoadVAGData(data, file.size);
	Mem_Free(data);
	
	//Load SCRIMER.VAG
	IO_FindFile(&file, "\\SOUNDS\\SCRIMER.VAG;1");
	data = IO_ReadFile(&file);
	Sounds[5] = Audio_LoadVAGData(data, file.size);
	Mem_Free(data);
	//Death SFX live in each player character's own bank (see
	//Character_LoadVagSound), not in the stage's Sounds
}

static void Stage_LoadMusic(void)
{
	//Offset sing ends
	if (stage.player != NULL)
		stage.player->sing_end -= stage.note_scroll;
	if (stage.player2 != NULL)
		stage.player2->sing_end -= stage.note_scroll;
	if (stage.opponent != NULL)
		stage.opponent->sing_end -= stage.note_scroll;
	if (stage.opponent2 != NULL)
		stage.opponent2->sing_end -= stage.note_scroll;
	if (stage.gf != NULL)
		stage.gf->sing_end -= stage.note_scroll;

	if (stage.stage_id == StageId_Max)
	{
		stage.audio_start_pos = 11;
	}
	else
	{
		stage.audio_start_pos = 0;
	}

	//Find music file and begin seeking to it
	if (stage.stage_id >= StageId_1_1 && stage.stage_id <= StageId_3_3)
	{
		Audio_SeekXA_TrackDisc1(stage.stage_def->music_track, stage.audio_start_pos);
	}
	if (stage.stage_id >= StageId_4_1 && stage.stage_id <= StageId_4_10)
	{
		Audio_SeekXA_TrackDisc2(stage.stage_def->music_track, stage.audio_start_pos);
	}
	if (stage.stage_id >= StageId_5_1 && stage.stage_id <= StageId_5_3)
	{
		Audio_SeekXA_TrackDisc3(stage.stage_def->music_track, stage.audio_start_pos);
	}
	if (stage.stage_id >= StageId_6_1 && stage.stage_id <= StageId_6_6)
	{
		Audio_SeekXA_TrackDisc4(stage.stage_def->music_track, stage.audio_start_pos);
	}
	if (stage.stage_id >= StageId_Max && stage.stage_id <= StageId_Max)
	{
		Audio_SeekXA_TrackDisc4(stage.stage_def->music_track, stage.audio_start_pos);
	}

	//Initialize music state
	stage.intro = true;
	stage.note_scroll = FIXED_DEC(-5 * 6 * 12,1);
	stage.song_time = FIXED_DIV(stage.note_scroll, stage.step_crochet);
	stage.interp_time = 0;
	stage.interp_ms = 0;
	stage.interp_speed = 0;

	//Offset sing ends again
	if (stage.player != NULL)
		stage.player->sing_end += stage.note_scroll;
	if (stage.player2 != NULL)
		stage.player2->sing_end += stage.note_scroll;
	if (stage.opponent != NULL)
		stage.opponent->sing_end += stage.note_scroll;
	if (stage.opponent2 != NULL)
		stage.opponent2->sing_end += stage.note_scroll;
	if (stage.gf != NULL)
		stage.gf->sing_end += stage.note_scroll;
}

static void Stage_ConfigureNoteLayout(void)
{
	u16 keys = stage.keys ? stage.keys : 4;
	switch (keys)
	{
		case 5: stage.note.x = note_x5k_normal; note_anims = note_anims5k; note_key = note_key5k; stage.note.size = 32; break;
		case 6: stage.note.x = note_x6k_normal; note_anims = note_anims6k; note_key = note_key6k; stage.note.size = 24; break;
		case 7: stage.note.x = note_x7k_normal; note_anims = note_anims7k; note_key = note_key7k; stage.note.size = 24; break;
		case 9: stage.note.x = note_x9k_normal; note_anims = note_anims9k; note_key = note_key9k; stage.note.size = 16; break;
		case 4:
		default: stage.note.x = note_x4k_normal; note_anims = note_anims4k; note_key = note_key4k; stage.note.size = 32; break;
	}
	if (!stage.keys)
		stage.keys = 4;
	// Rotten Smoothie middle section - 1312 to 1824: centered BF, hidden opponent
	if (stage.stage_id == StageId_6_2 && stage.prefs.mode != StageMode_2P && stage.song_step >= 1312 && stage.song_step <= 1824)
	{
		switch (stage.keys)
		{
			case 4: stage.note.x = note_x4k_rotten_smoothie_middle; break;
			case 5: stage.note.x = note_x5k_rotten_smoothie_middle; break;
			case 6: stage.note.x = note_x6k_rotten_smoothie_middle; break;
			case 7: stage.note.x = note_x7k_rotten_smoothie_middle; break;
			case 9: stage.note.x = note_x9k_rotten_smoothie_middle; break;
			default: break;
		}
		opponentNotesEnabled = 0;
	}
	else
	{
		opponentNotesEnabled = 1;
	}
	//Triple Trouble mid-song swap: BF moves onto the flipped columns.
	//Must live here because this refresh runs every tick; leaving the
	//normal setup in place would wipe the swap before input/draw.
	if (Stage_TripleFlippedActive())
	{
		switch (stage.keys)
		{
			case 5: stage.note.x = note_x5k_flipped; break;
			case 6: stage.note.x = note_x6k_flipped; break;
			case 7: stage.note.x = note_x7k_flipped; break;
			case 9: stage.note.x = note_x9k_flipped; break;
			case 4:
			default: stage.note.x = note_x4k_flipped; break;
		}
	}

	for (int i = 0; i < stage.keys; i++)
	{
		stage.note.y[i] = FIXED_DEC(32 - SCREEN_HEIGHT2, 1);
	}

	for (int i = 0; i < stage.keys; i++)
	{
		stage.note.y[i + stage.keys] = FIXED_DEC(32 - SCREEN_HEIGHT2, 1);
	}
	// Apply universal back offset to stage.note positions - only when player hud==false, only notex/notey
	for (int i = 0; i < stage.keys * 2; i++) {
		int p = (i < stage.keys) ? 0 : 1;
		if (!stage.player_state[p].hud) {
			universal_note_x_buf[i] = stage.note.x[i] + universal_back_x;
		} else {
			universal_note_x_buf[i] = stage.note.x[i];
		}
	}
	stage.note.x = universal_note_x_buf;
	for (int i = 0; i < stage.keys * 2; i++) {
		int p = (i < stage.keys) ? 0 : 1;
		if (!stage.player_state[p].hud) {
			if (stage.prefs.downscroll)
				stage.note.y[i] -= universal_back_y;
		}
	}
	Stage_SnapNoteVisualOffsets();
	//Track whether the flipped Triple Trouble columns are the ones
	//currently applied (set from the same condition that selects them
	//above, since this refresh runs every tick)
	stage_46_flipped = Stage_TripleFlippedActive();
}

static void Stage_LoadState(void)
{
	//Get Length of Song
	Stage_TimerGetLength();
	//Initialize stage state
	stage.flag = STAGE_FLAG_VOCAL_ACTIVE;

	stage.gf_speed = 1 << 2;

	drain = 0;

	stage.state = StageState_Play;

	if (stage.prefs.mode == StageMode_Swap)
	{
		stage.player_state[0].character = stage.opponent;
		stage.player_state[1].character = stage.player;
	}
	else
	{
		stage.player_state[0].character = stage.player;
		stage.player_state[1].character = stage.opponent;
	}

	for (int i = 0; i < 2; i++)
	{
		memset(stage.player_state[i].arrow_hitan, 0, sizeof(stage.player_state[i].arrow_hitan));
		bg_note_offset_x[i] = 0;
		bg_note_offset_y[i] = 0;

		stage.player_state[i].health = 10000;
		stage.player_state[i].combo = 0;
		soundcooldown = 0;
		drawshit = 0;
		if (!stage.prefs.debug)
			stage.freecam = 0;
		stage.player_state[i].miss = 0;
		stage.player_state[i].accuracy = 0;
		stage.player_state[i].max_accuracy = 0;
		stage.player_state[i].min_accuracy = 0;
		stage.player_state[i].refresh_score = false;
		stage.player_state[i].score = 0;
		stage.song_beat = 0;
		stage.paused = false;
		strcpy(stage.player_state[i].accuracy_text, "Accuracy: ?");
		strcpy(stage.player_state[i].miss_text, "Misses: 0");
		strcpy(stage.player_state[i].score_text, "Score: ?");

		stage.player_state[i].pad_held = stage.player_state[i].pad_press = 0;

		//Initialize boolean back logic fields
		stage.player_state[i].visible = true;
		stage.player_state[i].hud = true;
	}

	stage.note.y = stage.note.target_y;
	stage.note.visual_ready = false;

	Stage_ConfigureNoteLayout();
	Stage_SnapNoteVisualOffsets();
	stage_46_flipped = false;

	ObjectList_Free(&stage.objlist_splash);
	ObjectList_Free(&stage.objlist_fg);
	ObjectList_Free(&stage.objlist_bg);
}

// --- Mid-game swap support ---
static StageId g_pendingSwapTarget = StageId_Max; // invalid when no swap pending
static u8 g_pendingSwapFlags = 0;                 // STAGE_LOAD_* bitfield
static boolean g_pendingSwapKeepStageId = false;
static boolean g_pendingSwapRestartMusic = false;

// Hot-swap queue: deferred single-character swaps from chart events
static struct { u8 slot; Character *new_char; } g_pendingCharSwap = { 0xFF, NULL };
// Hot-swap queue: deferred stage background swap from chart events
static StageBack* g_pendingBackSwap = NULL;

static void Stage_FreeMidSwapObjects(void)
{
	ObjectList_Free(&stage.objlist_splash);
	ObjectList_Free(&stage.objlist_fg);
	ObjectList_Free(&stage.objlist_bg);
}

static void Stage_FreeMidSwapCharacters(u8 load_flags)
{
	if (load_flags & STAGE_LOAD_PLAYER)
	{
		Character_Free(stage.player);
		stage.player = NULL;
	}

	if (load_flags & STAGE_LOAD_PLAYER2)
	{
		Character_Free(stage.player2);
		stage.player2 = NULL;
	}

	if (load_flags & STAGE_LOAD_OPPONENT)
	{
		Character_Free(stage.opponent);
		stage.opponent = NULL;
	}

	if (load_flags & STAGE_LOAD_OPPONENT2)
	{
		Character_Free(stage.opponent2);
		stage.opponent2 = NULL;
	}

	if (load_flags & STAGE_LOAD_GIRLFRIEND)
	{
		Character_Free(stage.gf);
		stage.gf = NULL;
	}
}

static void Stage_PerformMidSwap(StageId target, u8 load_flags, boolean keep_stage_id, boolean restart_music)
{
	StageId prev_stage_id = stage.stage_id;
	const StageDef *prev_stage_def = stage.stage_def;

	// Update definition pointer and stage id
	stage.stage_def = Stage_GetDef(target);
	if (!keep_stage_id)
		stage.stage_id = target;

	/* Give all requested constructors one uninterrupted CD ownership window.
	 * IO resumes the existing song once after the final archive read. */
	IO_BeginAssetBatch();

	Stage_FreeMidSwapCharacters(load_flags);

	// Swap background if requested
	if (load_flags & STAGE_LOAD_STAGE)
	{
		Stage_FreeMidSwapObjects();
		Stage_LoadStage();
	}

	// Handle player character
	if (load_flags & STAGE_LOAD_PLAYER)
		Stage_LoadPlayer();
	else if (stage.stage_def->pchar.new != NULL) {
		if (stage.player != NULL) {
			stage.player->x = stage.stage_def->pchar.x;
			stage.player->y = stage.stage_def->pchar.y;
		}
	} else if (stage.player != NULL) {
		// Unload player if target stage doesn't have one
		Character_Free(stage.player);
		stage.player = NULL;
	}

	// Handle player2 character
	if (load_flags & STAGE_LOAD_PLAYER2)
		Stage_LoadPlayer2();
	else if (stage.stage_def->pchar2.new != NULL) {
		if (stage.player2 != NULL) {
			stage.player2->x = stage.stage_def->pchar2.x;
			stage.player2->y = stage.stage_def->pchar2.y;
		}
	} else if (stage.player2 != NULL) {
		// Unload player2 if target stage doesn't have one
		Character_Free(stage.player2);
		stage.player2 = NULL;
	}

	// Handle opponent character
	if (load_flags & STAGE_LOAD_OPPONENT)
		Stage_LoadOpponent();
	else if (stage.stage_def->ochar.new != NULL) {
		if (stage.opponent != NULL) {
			stage.opponent->x = stage.stage_def->ochar.x;
			stage.opponent->y = stage.stage_def->ochar.y;
		}
	} else if (stage.opponent != NULL) {
		// Unload opponent if target stage doesn't have one
		Character_Free(stage.opponent);
		stage.opponent = NULL;
	}

	// Handle opponent2 character
	if (load_flags & STAGE_LOAD_OPPONENT2)
		Stage_LoadOpponent2();
	else if (stage.stage_def->ochar2.new != NULL) {
		if (stage.opponent2 != NULL) {
			stage.opponent2->x = stage.stage_def->ochar2.x;
			stage.opponent2->y = stage.stage_def->ochar2.y;
		}
	} else if (stage.opponent2 != NULL) {
		// Unload opponent2 if target stage doesn't have one
		Character_Free(stage.opponent2);
		stage.opponent2 = NULL;
	}

	// Handle girlfriend character
	if (load_flags & STAGE_LOAD_GIRLFRIEND)
		Stage_LoadGirlfriend();
	else if (stage.stage_def->gchar.new != NULL) {
		if (stage.gf != NULL) {
			stage.gf->x = stage.stage_def->gchar.x;
			stage.gf->y = stage.stage_def->gchar.y;
		}
	} else if (stage.gf != NULL) {
		// Unload girlfriend if target stage doesn't have one
		Character_Free(stage.gf);
		stage.gf = NULL;
	}

	// Keep current chart/music/timers; update player_state character pointers only
	if (stage.prefs.mode == StageMode_Swap)
	{
		stage.player_state[0].character = stage.opponent;
		stage.player_state[1].character = stage.player;
	}
	else
	{
		stage.player_state[0].character = stage.player;
		stage.player_state[1].character = stage.opponent;
	}

	// Ensure player_state character pointers are valid
	if (stage.player_state[0].character == NULL)
		stage.player_state[0].character = stage.player; // Fallback to player if opponent is NULL
	if (stage.player_state[1].character == NULL)
		stage.player_state[1].character = stage.opponent; // Fallback to opponent if player is NULL

	// Recalculate camera target to avoid a sudden snap, including GF focus.
	if (stage.cur_section != NULL)
		Stage_FocusCharacter(Stage_GetSectionFocusCharacter());

	if (keep_stage_id)
	{
		stage.stage_id = prev_stage_id;
		stage.stage_def = prev_stage_def;
	}

	IO_EndAssetBatch(true);

	//Texture streaming removed entirely — packed TIMs inflate transiently
	//via LZ4 on every texture switch with no cache between frames.
	//Gfx_ArcStreamPreloadAll();

	// Do not reload music or chart here to keep timing continuous
	(void)restart_music;
	if ((load_flags & (STAGE_LOAD_PLAYER | STAGE_LOAD_PLAYER2 | STAGE_LOAD_OPPONENT | STAGE_LOAD_OPPONENT2 | STAGE_LOAD_GIRLFRIEND)) != 0)
	{
		stage.swap_grace_frames = 6;
	}
}

void Stage_RequestSwapTo(StageId target, u8 load_flags)
{
	g_pendingSwapTarget = target;
	g_pendingSwapFlags = load_flags;
	g_pendingSwapKeepStageId = false;
	g_pendingSwapRestartMusic = true;
}

void Stage_RequestSceneSwapTo(StageId target, u8 load_flags)
{
	g_pendingSwapTarget = target;
	g_pendingSwapFlags = load_flags;
	g_pendingSwapKeepStageId = true;
	g_pendingSwapRestartMusic = false;
}

void Stage_RequestNextLoadSwap(void)
{
	// Use the stage's defined next hop
	Stage_RequestSwapTo(stage.stage_def->next_stage, stage.stage_def->next_load);
}

void Stage_QueueCharacterSwap(u8 slot, Character *new_char)
{
	if (new_char == NULL || slot > 4)
		return;
	// If there's already a pending swap, free the new character
	if (g_pendingCharSwap.new_char != NULL)
		Character_Free(new_char);
	else
	{
		g_pendingCharSwap.slot = slot;
		g_pendingCharSwap.new_char = new_char;
	}
}

void Stage_QueueBackSwap(StageBack *new_back)
{
	if (new_back == NULL)
		return;
	// If there's already a pending back swap, free the new one
	if (g_pendingBackSwap != NULL)
		new_back->free(new_back);
	else
		g_pendingBackSwap = new_back;
}

void Stage_SetBGNoteOffset(u8 player_index, fixed_t x, fixed_t y)
{
	if (player_index > 1)
		return;

	bg_note_offset_x[player_index] = x;
	bg_note_offset_y[player_index] = y;
}

void Stage_SetUniversalBackOffset(fixed_t x, fixed_t y)
{
	universal_back_x = x;
	universal_back_y = y;
}

static void Stage_LoadNoteTextures(void)
{
	char note_text[32];

	sprintf(note_text, "\\NOTE\\NOTE%dK.TIM;1", stage.keys);
	Gfx_LoadTex(&stage.tex_note, IO_Read(note_text), GFX_LOADTEX_FREE);

	stage.tex_note_blue = stage.tex_note;
	stage.bluenotes_ready = false;


}

//Stage functions
void Stage_Load(StageId id, StageDiff difficulty, boolean story)
{
	//Get stage definition
	stage.stage_def = Stage_GetDef(stage.stage_id = id);
	stage_draw_clipped = false;
	stage.stage_diff = difficulty;
	stage.story = story;
	stage.bluenotes = false;
	stage.bluenotes_ready = false;
	stage.bluemode = false;
	if (stage.keys == 6 || stage.keys == 7)
		stage.note.size = 24;
	else if (stage.keys == 9)
		stage.note.size = 16;
	else
		stage.note.size = 32;
	stage.song_step = 0;
	stage.song_beat = 0;
	stage.str_cleanup_notes = false;

	//Unload any previous modchart before loading new stage
	Modchart_Unload();

	//Fresh VRAM map for this song: HUD, stage, characters and ARCs re-mark
	//themselves as they load, so auto ghost/trail atlases avoid them
	Gfx_VramReset();

	// Track the original requested song for restarts
	stage.original_stage_id = id;
	stage.original_stage_diff = difficulty;
	stage.original_story = story;

	// Persist music/flow state for this song
	if (id >= StageId_1_1 && id <= StageId_3_3) stage.music_disc_active = 1; else
	if (id >= StageId_4_1 && id <= StageId_4_10) stage.music_disc_active = 2; else
	if (id >= StageId_5_1 && id <= StageId_5_3) stage.music_disc_active = 3; else
	if (id >= StageId_6_1 && id <= StageId_6_6) stage.music_disc_active = 4;
	stage.music_track_active = stage.stage_def->music_track;
	stage.music_channel_active = stage.stage_def->music_channel;
	stage.next_stage_active = stage.stage_def->next_stage;
	stage.next_load_active = stage.stage_def->next_load;

	if (stage.stage_id == StageId_6_2)
	{
		IO_FindFile(&stage.str_grace_lba, "\\STR\\GRACE.STR;1");
		// Grace does not need a miss STR
		stage.has_alt_miss = false;
		stage.alt_miss_active = false;
		stage.alt_miss_start_step = 0;
	} else {
		stage.has_alt_miss = false;
		stage.alt_miss_active = false;
	}
	if (stage.stage_id == StageId_4_8)
	{
		// Mid-song LBAs for All Stars - asintro and act4 readily available
		if (IO_ExistFile("\\STR\\ASINTRO.STR;1")) {
			IO_FindFile(&stage.str_asintro_lba, "\\STR\\ASINTRO.STR;1");
			stage.has_asintro = true;
		} else stage.has_asintro = false;
		if (IO_ExistFile("\\STR\\ACT4.STR;1")) {
			IO_FindFile(&stage.str_act4_lba, "\\STR\\ACT4.STR;1");
			stage.has_act4 = true;
		} else stage.has_act4 = false;
	} else {
		stage.has_asintro = false;
		stage.has_act4 = false;
	}

    // Check movies
	Str_CanPlayDef();

	// Don't play movie if you are retrying the song
    // if (stage.trans != StageTrans_Reload)
    //     Str_CanPlayDef();

	//Load HUD textures
	if (stage.stage_def->tim)
	{
		stage.startscreen = 512;
		if (stage.stage_id == StageId_4_6)
		{
			Gfx_LoadTex(&stage.tex_strscr, IO_Read("\\STAGE\\PHASE3.TIM;1"), GFX_LOADTEX_FREE);
		}
		if (stage.stage_id == StageId_5_3)
		{
			Gfx_LoadTex(&stage.tex_strscr, IO_Read("\\STAGE\\SONG342.TIM;1"), GFX_LOADTEX_FREE);
		}
	}
	if (stage.stage_id >= StageId_1_1 && stage.stage_id <= StageId_4_8)
	{
		Gfx_LoadTex(&stage.tex_hud0, IO_Read("\\STAGE\\HUD0.TIM;1"), GFX_LOADTEX_FREE);
		Gfx_LoadTex(&stage.tex_hud1, IO_Read("\\STAGE\\GRID0.TIM;1"), GFX_LOADTEX_FREE);
		Gfx_LoadTex(&stage.tex_hude, IO_Read("\\STAGE\\HUDE.TIM;1"), GFX_LOADTEX_FREE);
	}
	if (stage.stage_id >= StageId_4_9 && stage.stage_id <= StageId_5_2)
	{
		Gfx_LoadTex(&stage.tex_hud0, IO_Read("\\STAGE\\HUD0.TIM;1"), GFX_LOADTEX_FREE);
		Gfx_LoadTex(&stage.tex_hud1, IO_Read("\\STAGE\\GRID2.TIM;1"), GFX_LOADTEX_FREE);
		Gfx_LoadTex(&stage.tex_hude, IO_Read("\\STAGE\\HUDE.TIM;1"), GFX_LOADTEX_FREE);
	}
	else if (stage.stage_id == StageId_5_3)
	{
		Gfx_LoadTex(&stage.tex_hud0, IO_Read("\\STAGE\\HUD0.TIM;1"), GFX_LOADTEX_FREE);
		Gfx_LoadTex(&stage.tex_hud1, IO_Read("\\STAGE\\GRID3.TIM;1"), GFX_LOADTEX_FREE);
		Gfx_LoadTex(&stage.tex_hude, IO_Read("\\STAGE\\HUDE.TIM;1"), GFX_LOADTEX_FREE);
	}
	else if (stage.stage_id == StageId_6_1)
	{
		Gfx_LoadTex(&stage.tex_hud0, IO_Read("\\STAGE\\HUD0.TIM;1"), GFX_LOADTEX_FREE);
		Gfx_LoadTex(&stage.tex_hud1, IO_Read("\\STAGE\\GRID0.TIM;1"), GFX_LOADTEX_FREE);
		Gfx_LoadTex(&stage.tex_hude, IO_Read("\\STAGE\\HUDE.TIM;1"), GFX_LOADTEX_FREE);
	}
	else if (stage.stage_id == StageId_6_2)
	{
		Gfx_LoadTex(&stage.tex_hud0, IO_Read("\\STAGE\\HUD0.TIM;1"), GFX_LOADTEX_FREE);
		Gfx_LoadTex(&stage.tex_hud1, IO_Read("\\STAGE\\GRID1.TIM;1"), GFX_LOADTEX_FREE);
		Gfx_LoadTex(&stage.tex_hude, IO_Read("\\STAGE\\HUDE.TIM;1"), GFX_LOADTEX_FREE);
	}
	else if (stage.stage_id >= StageId_6_3 && stage.stage_id <= StageId_6_6)
	{
		Gfx_LoadTex(&stage.tex_hud0, IO_Read("\\STAGE\\HUD0.TIM;1"), GFX_LOADTEX_FREE);
		Gfx_LoadTex(&stage.tex_hud1, IO_Read("\\STAGE\\GRID0.TIM;1"), GFX_LOADTEX_FREE);
		Gfx_LoadTex(&stage.tex_hude, IO_Read("\\STAGE\\HUDE.TIM;1"), GFX_LOADTEX_FREE);
	}
	else if (stage.stage_id >= StageId_Max && stage.stage_id <= StageId_Max && stage.stage_id != StageId_Max)
	{
		Gfx_LoadTex(&stage.tex_hud0, IO_Read("\\STAGE\\HUD0.TIM;1"), GFX_LOADTEX_FREE);
		Gfx_LoadTex(&stage.tex_hud1, IO_Read(stage.stage_id == StageId_Max ? "\\STAGE\\GRID2.TIM;1" : "\\STAGE\\GRID0.TIM;1"), GFX_LOADTEX_FREE);
		Gfx_LoadTex(&stage.tex_hude, IO_Read("\\STAGE\\HUDE.TIM;1"), GFX_LOADTEX_FREE);
	}


	if (stage.stage_id == StageId_4_5)
		Gfx_LoadTex(&stage.tex_unown, IO_Read("\\STAGE\\UNOWN.TIM;1"), GFX_LOADTEX_FREE);
	Mechanics_Reset();

	//Load stage background
	Stage_LoadStage();

	//Load SFX
	Stage_LoadSFX();

	//Load Events
	Load_Events();

	//load fonts
	FontData_Load(&stage.font_cdr, Font_CDR, NULL);
	FontData_Load(&stage.font_bold, Font_Bold, NULL);
	FontData_Load(&stage.font_arial, Font_Arial, NULL);

	//Load characters
	Stage_LoadPlayer();
	Stage_LoadPlayer2();
	Stage_LoadOpponent();
	Stage_LoadOpponent2();
	Stage_LoadGirlfriend();

	//Load stage chart
	Stage_LoadChart();

	char type_text[32];
	char type2_text[32];

	if (stage.stage_id != StageId_Max)
		Stage_LoadNoteTextures();
	if (stage.stage_def->has_note_types)
	{
		if (stage.stage_id == StageId_4_4)
		{
			sprintf(type_text, "\\NOTE\\TYPE%dK1.TIM;1", stage.keys);
			Gfx_LoadTex(&stage.tex_type, IO_Read(type_text), GFX_LOADTEX_FREE);
			sprintf(type2_text, "\\NOTE\\TYPE%dK0.TIM;1", stage.keys);
			Gfx_LoadTex(&stage.tex_type2, IO_Read(type2_text), GFX_LOADTEX_FREE);
			Gfx_LoadTex(&stage.tex_static, IO_Read("\\STAGE\\STATIC.TIM;1"), GFX_LOADTEX_FREE);
		}
		else
		{
			sprintf(type_text, "\\NOTE\\TYPE%dK1.TIM;1", stage.keys);
			Gfx_LoadTex(&stage.tex_type, IO_Read(type_text), GFX_LOADTEX_FREE);
			Gfx_LoadTex(&stage.tex_static, IO_Read("\\STAGE\\STATIC.TIM;1"), GFX_LOADTEX_FREE);
		}
	}

	//Initialize stage state
	stage.story = story;

	Stage_LoadState();

	//Initialize camera using the packed BF/Dad/GF focus state.
	Stage_FocusCharacter(Stage_GetSectionFocusCharacter());

	//Reset Rotations
	stage.camera.ta = 0;
	stage.camera.hudta = 0;

	//Initialize Camera
	stage.camera.speed = FIXED_DEC(5,100);
	stage.camera.force = false;

	stage.camera.x = stage.camera.tx;
	stage.camera.y = stage.camera.ty;
	stage.camera.zoom = stage.camera.tz;
	stage.camera.angle = stage.camera.ta;
	stage.camera.hudangle = stage.camera.hudta;

	stage.camera.offset.x = stage.stage_def->offset_x;
	stage.camera.offset.y = stage.stage_def->offset_y;
	stage.camera.offset.zoom = stage.stage_def->offset_zoom;

	stage.bump = FIXED_UNIT;
	stage.sbump = FIXED_UNIT;

	//Initialize icon bounce tweens to identity
	for (u8 i = 0; i < 2; i++)
	{
		Tween_InitWithValue(&stage.icon_bounce[i].scale_x, FIXED_DEC(1,1), FIXED_DEC(1,1), 1, EASING_QUAD_OUT, 0);
		Tween_InitWithValue(&stage.icon_bounce[i].scale_y, FIXED_DEC(1,1), FIXED_DEC(1,1), 1, EASING_QUAD_OUT, 0);
		Tween_InitWithValue(&stage.icon_bounce[i].angle_tween, 0, 0, 1, EASING_QUAD_OUT, 0);
		stage.icon_bounce[i].angle = 0;
	}

	//Initialize stage according to mode
	stage.note_swap = (stage.prefs.mode == StageMode_Swap) ? 4 : 0;

	//Load music
	stage.note_scroll = 0;
	Stage_LoadMusic();

	//Load Psych events
	Events_Load();

	//Init scroll freeze and maxima state
	stage.scroll_freeze_until = 0;
	stage.maxima_action = 0;

	//Test offset
	stage.offset = 0;

	//Texture streaming removed entirely — packed TIMs inflate transiently
	//via LZ4 on every texture switch with no cache between frames.
	//Gfx_ArcStreamPreloadAll();
}

void Stage_Unload(void)
{
	//Disable net mode to not break the game
	if (stage.prefs.mode >= StageMode_Net1)
		stage.prefs.mode = StageMode_Normal;

	//Unload stage background
	if (stage.back != NULL)
		stage.back->free(stage.back);
	stage.back = NULL;

	//Unload stage data
	Mem_Free(stage.chart_data);
	stage.chart_data = NULL;

	//funkinmodchartpak: free baked strum motion
	Modchart_Unload();

	//Free objects
	ObjectList_Free(&stage.objlist_splash);
	ObjectList_Free(&stage.objlist_fg);
	ObjectList_Free(&stage.objlist_bg);

	//Free characters
	Character_Free(stage.player);
	stage.player = NULL;
	Character_Free(stage.player2);
	stage.player2 = NULL;
	Character_Free(stage.opponent);
	stage.opponent = NULL;
	Character_Free(stage.opponent2);
	stage.opponent2 = NULL;
	Character_Free(stage.gf);
	stage.gf = NULL;

	//Clear inflate cache: all character/stage ARCs are gone, their
	//compressed blobs would dangle.
	Gfx_FlushInflateCache();
}

static boolean Stage_NextLoad(void)
{
	CheckNewScore();

	u8 load = stage.stage_def->next_load;
	if (load == 0)
	{
		//Do stage transition if full reload
		stage.trans = StageTrans_NextSong;
		Trans_Start();
		return false;
	}
	else
	{
		//Get stage definition
		stage.stage_def = Stage_GetDef(stage.stage_id = stage.stage_def->next_stage);

		//Check movies
		Str_CanPlayDef();

		//Load stage background
		if (load & STAGE_LOAD_STAGE)
			Stage_LoadStage();

		//Load characters
		if (load & STAGE_LOAD_PLAYER)
		{
			Stage_LoadPlayer();
		}
		else if (stage.stage_def->pchar.new != NULL)
		{
			if (stage.player != NULL) {
				stage.player->x = stage.stage_def->pchar.x;
				stage.player->y = stage.stage_def->pchar.y;
			}
		} else if (stage.player != NULL) {
			// Unload player if target stage doesn't have one
			Character_Free(stage.player);
			stage.player = NULL;
		}

		if (load & STAGE_LOAD_PLAYER2)
		{
			Stage_LoadPlayer2();
		}
		else if (stage.stage_def->pchar2.new != NULL)
		{
			if (stage.player2 != NULL) {
				stage.player2->x = stage.stage_def->pchar2.x;
				stage.player2->y = stage.stage_def->pchar2.y;
			}
		} else if (stage.player2 != NULL) {
			// Unload player2 if target stage doesn't have one
			Character_Free(stage.player2);
			stage.player2 = NULL;
		}

		if (load & STAGE_LOAD_OPPONENT)
		{
			Stage_LoadOpponent();
		}
		else if (stage.stage_def->ochar.new != NULL)
		{
			if (stage.opponent != NULL) {
				stage.opponent->x = stage.stage_def->ochar.x;
				stage.opponent->y = stage.stage_def->ochar.y;
			}
		} else if (stage.opponent != NULL) {
			// Unload opponent if target stage doesn't have one
			Character_Free(stage.opponent);
			stage.opponent = NULL;
		}

		if (load & STAGE_LOAD_OPPONENT2)
		{
			Stage_LoadOpponent2();
		}
		else if (stage.stage_def->ochar2.new != NULL)
		{
			if (stage.opponent2 != NULL) {
				stage.opponent2->x = stage.stage_def->ochar2.x;
				stage.opponent2->y = stage.stage_def->ochar2.y;
			}
		} else if (stage.opponent2 != NULL) {
			// Unload opponent2 if target stage doesn't have one
			Character_Free(stage.opponent2);
			stage.opponent2 = NULL;
		}

		if (load & STAGE_LOAD_GIRLFRIEND)
		{
			Stage_LoadGirlfriend();
		}
		else if (stage.stage_def->gchar.new != NULL)
		{
			if (stage.gf != NULL) {
				stage.gf->x = stage.stage_def->gchar.x;
				stage.gf->y = stage.stage_def->gchar.y;
			}
		} else if (stage.gf != NULL) {
			// Unload girlfriend if target stage doesn't have one
			Character_Free(stage.gf);
			stage.gf = NULL;
		}

		//Load stage chart
		Stage_LoadChart();

		//Initialize stage state
		Stage_LoadState();

		//Load music
		Stage_LoadMusic();

		//Load Psych events
		Events_Load();

		//Reset timer
		Timer_Reset();
		return true;
	}
}

static int deadtimer;
static boolean inctimer;

//Plays the game over track for the current disc and enters the retry state.
//Shared by the legacy mic-drop flow and the simple Death0 -> Death1 flow.
static void Stage_DeadRetryMusic(void)
{
	if (stage.stage_id >= StageId_1_1 && stage.stage_id <= StageId_3_3)
	{
		currentDisc = 1;
	}
	if (stage.stage_id >= StageId_4_1 && stage.stage_id <= StageId_4_10)
	{
		currentDisc = 2;
	}
	if (stage.stage_id >= StageId_5_1 && stage.stage_id <= StageId_5_2)
	{
		currentDisc = 3;
	}
	if (stage.stage_id >= StageId_6_1 && stage.stage_id <= StageId_6_6)
	{
		currentDisc = 4;
	}
	if (stage.stage_id >= StageId_Max && stage.stage_id <= StageId_Max)
	{
		currentDisc = 4;
	}
	if (currentDisc == 1) {
		stage.state = StageState_DeadRetry;
		Audio_PlayXA_TrackDisc1(XA_GameOver_Disc1, 0x40, 1, true, 0);
	}
	if (currentDisc == 2) {
		stage.state = StageState_DeadRetry;
		Audio_PlayXA_TrackDisc2(XA_GameOver_Disc2, 0x40, 1, true, 0);
	}
	if (currentDisc == 3) {
		stage.state = StageState_DeadRetry;
		Audio_PlayXA_TrackDisc3(XA_GameOver_Disc3, 0x40, 1, true, 0);
	}
	if (currentDisc == 4) {
		stage.state = StageState_DeadRetry;
		Audio_PlayXA_TrackDisc4(XA_GameOver_Disc4, 0x40, 1, true, 0);
	}
}

void Stage_Tick(void)
{
	SeamLoad:;
	Note *notes_end = Stage_GetNotesEnd();

	//Tick transition
	//Return to menu when start is pressed

	if (pad_state.press & (PAD_START | PAD_CROSS) && stage.state != StageState_Play)
	{
		if (deadtimer == 0)
		{
			inctimer = true;
			Audio_StopXA();
			//Simple scheme: confirming the retry plays Death2 while reloading.
			//Legacy plays Death2 too (mapped to the character's real confirm
			//state, e.g. Dead6) plus its bank sound, with no state change.
			if (stage.state == StageState_DeadRetry && stage.player != NULL)
			{
				if (stage.death_simple)
				{
					stage.player->set_anim(stage.player, PlayerAnim_Death2);
					if (stage.player->vag_sounds[CHARACTER_VAG_DEATH2] != 0)
						Audio_PlaySound(stage.player->vag_sounds[CHARACTER_VAG_DEATH2], 0x3fff);
					stage.state = StageState_DeadDecide;
				}
				else
				{
					stage.player->set_anim(stage.player, PlayerAnim_Dead6);
					if (stage.player->vag_sounds[CHARACTER_VAG_DEATH2] != 0)
						Audio_PlaySound(stage.player->vag_sounds[CHARACTER_VAG_DEATH2], 0x3fff);
				}
			}
		}
	}
	else if (pad_state.press & PAD_CIRCLE && stage.state != StageState_Play)
	{
		// Allow immediate transition to menu only on death screen (player restart or exit), keep during play
		stage.trans = StageTrans_Menu;
		Trans_Start();
	}

	if (inctimer)
		deadtimer ++;

	if (deadtimer == 200 && stage.state != StageState_Play)
	{
		stage.trans = StageTrans_Reload;
		Trans_Start();
	}

	if (Trans_Tick())
	{
		stage.paused = false;
		switch (stage.trans)
		{
			case StageTrans_Menu:
				//Load appropriate menu
				Stage_Unload();
				CheckCurrentDisc();
				LoadScr_Start();

				if (stage.story)
				{
					Menu_Load(MenuPage_Story);
				}
				else
				{
					Menu_Load(MenuPage_Freeplay);
				}

				LoadScr_End();

				gameloop = GameLoop_Menu;
				return;
			case StageTrans_NextSong:
				//Load next song
				Stage_Unload();

				LoadScr_Start();
				Stage_Load(stage.stage_def->next_stage, stage.stage_diff, stage.story);
				LoadScr_End();
				break;
			case StageTrans_Reload:
				//Reload song
				Stage_Unload();

				LoadScr_Start();
				// Restart should load the original song requested at menu time, not any swapped state
				Stage_Load(stage.original_stage_id, stage.original_stage_diff, stage.original_story);
				LoadScr_End();
				break;
		}
	}

    // Process deferred character swap from chart events
    if (g_pendingCharSwap.new_char != NULL && !stage.movie_is_playing)
    {
        IO_BeginAssetBatch();
        Stage_HotSwapCharacter(g_pendingCharSwap.slot, g_pendingCharSwap.new_char);
        IO_EndAssetBatch(true);
        g_pendingCharSwap.new_char = NULL;
        g_pendingCharSwap.slot = 0xFF;
    }

    // Process deferred stage background swap from chart events
    if (g_pendingBackSwap != NULL && !stage.movie_is_playing)
    {
        IO_BeginAssetBatch();
        if (stage.back != NULL)
            stage.back->free(stage.back);
        stage.back = g_pendingBackSwap;
        IO_EndAssetBatch(true);
        g_pendingBackSwap = NULL;
    }

    // Apply pending mid-game swap at a safe point each frame.
    // Defer while STR is playing so movie decode/XA state cannot be interrupted mid-cutscene.
    if (g_pendingSwapTarget != StageId_Max && !stage.movie_is_playing)
    {
        Stage_PerformMidSwap(g_pendingSwapTarget, g_pendingSwapFlags, g_pendingSwapKeepStageId, g_pendingSwapRestartMusic);
        g_pendingSwapTarget = StageId_Max;
        g_pendingSwapFlags = 0;
        g_pendingSwapKeepStageId = false;
        g_pendingSwapRestartMusic = false;
    }

    // Per-frame note layout (instant, works mid-cutscene) - must be before any early returns
    if (gameloop == GameLoop_Stage && stage.state == StageState_Play)
    {
        if (stage.stage_id == StageId_6_2 && stage.prefs.mode == StageMode_2P)
        {
            // 2P: force normal, no middle
            if (opponentNotesEnabled == 0)
            {
                Stage_ConfigureNoteLayout();
                Stage_SnapNoteVisualOffsets();
                opponentNotesEnabled = 1;
            }
        }
        else if (stage.stage_id == StageId_6_2 && stage.prefs.mode != StageMode_2P)
        {
            boolean in_middle = (stage.song_step >= 1312 && stage.song_step <= 1824);
            if (in_middle)
            {
                if (opponentNotesEnabled != 0)
                {
                    Stage_ConfigureNoteLayout();
                    Stage_SnapNoteVisualOffsets();
                    opponentNotesEnabled = 0;
                }
            }
            else
            {
                if (opponentNotesEnabled == 0)
                {
                    Stage_ConfigureNoteLayout();
                    Stage_SnapNoteVisualOffsets();
                    opponentNotesEnabled = 1;
                }
            }
        }
        else if (stage.stage_id == StageId_4_6)
        {
            //Triple Trouble swaps the note columns mid-song. The applied
            //layout is tracked explicitly: stage.note.x always ends up on
            //universal_note_x_buf, so comparing against the flipped arrays
            //could never trigger and the flip never engaged.
            boolean in_flipped = (stage.song_step >= 1296 && stage.song_step <= 2832);
            if (in_flipped && !stage_46_flipped)
            {
                switch (stage.keys)
                {
                    case 5: stage.note.x = note_x5k_flipped; break;
                    case 6: stage.note.x = note_x6k_flipped; break;
                    case 7: stage.note.x = note_x7k_flipped; break;
                    case 9: stage.note.x = note_x9k_flipped; break;
                    case 4:
                    default: stage.note.x = note_x4k_flipped; break;
                }
                for (int i = 0; i < stage.keys * 2; i++) { int p = (i < stage.keys) ? 0 : 1; if (!stage.player_state[p].hud) universal_note_x_buf[i] = stage.note.x[i] + universal_back_x; else universal_note_x_buf[i] = stage.note.x[i]; }
                stage.note.x = universal_note_x_buf;
                Stage_SnapNoteVisualOffsets();
                stage_46_flipped = true;
            }
            else if (!in_flipped && stage_46_flipped)
            {
                Stage_ConfigureNoteLayout();
                Stage_SnapNoteVisualOffsets();
                stage_46_flipped = false;
            }
            if (opponentNotesEnabled == 0) opponentNotesEnabled = 1;
        }
        // Alt miss STR - preserve vocal, use step for end (1824 for rotten), no XA from STR
        if (stage.has_alt_miss) {
            static u32 last_miss_count = 0;
            boolean is_missing = false;
            // missing if health low or recent miss and combo low
            if (stage.player_state[0].health < 7500) is_missing = true;
            if (stage.player_state[0].miss > last_miss_count) is_missing = true;
            if (stage.player_state[0].combo > 3) is_missing = false;
            last_miss_count = stage.player_state[0].miss;
            boolean in_video_range = (stage.song_step >= 0 && stage.song_step < 1824);
            // preserve vocal
            boolean was_vocal = (stage.flag & STAGE_FLAG_VOCAL_ACTIVE) != 0;
            if (in_video_range) {
                if (is_missing && !stage.alt_miss_active) {
                    u32 saved_pos = stage.movie_pos;
                    // switch to miss without XA handoff, preserve vocal
                    extern void Str_SwitchToAltMiss(boolean to_miss, u32 pos);
                    Str_SwitchToAltMiss(true, saved_pos);
                    stage.alt_miss_active = true;
                    // preserve vocal channel 0/2 vs 1/3
                    if (was_vocal) { stage.flag |= STAGE_FLAG_VOCAL_ACTIVE; Audio_ChannelXA(stage.stage_def->music_channel); }
                    else { stage.flag &= ~STAGE_FLAG_VOCAL_ACTIVE; Audio_ChannelXA(stage.stage_def->music_channel+1); }
                } else if (!is_missing && stage.alt_miss_active) {
                    u32 saved_pos = stage.movie_pos;
                    boolean was_vocal2 = (stage.flag & STAGE_FLAG_VOCAL_ACTIVE) != 0;
                    extern void Str_SwitchToAltMiss(boolean to_miss, u32 pos);
                    Str_SwitchToAltMiss(false, saved_pos);
                    stage.alt_miss_active = false;
                    if (was_vocal2) { stage.flag |= STAGE_FLAG_VOCAL_ACTIVE; Audio_ChannelXA(stage.stage_def->music_channel); }
                    else { stage.flag &= ~STAGE_FLAG_VOCAL_ACTIVE; Audio_ChannelXA(stage.stage_def->music_channel+1); }
                }
            }
            // End video at 1824 using step, not XA - uses already playing STR and step
            if (!stage.movie_is_playing) {
                extern void Str_StopStreamAlt(void);
                Str_StopStreamAlt();
                stage.alt_miss_active = false;
            }
        }
    }

    switch (stage.state)
	{
		case StageState_Play:
		{
	if (stage.stage_id >= StageId_1_1 && stage.stage_id <= StageId_3_3)
	{
		currentDisc = 1;
	}
	if (stage.stage_id >= StageId_4_1 && stage.stage_id <= StageId_4_10)
	{
		currentDisc = 2;
	}
	if (stage.stage_id >= StageId_5_1 && stage.stage_id <= StageId_5_2)
	{
		currentDisc = 3;
	}
	if (stage.stage_id >= StageId_6_1 && stage.stage_id <= StageId_6_6)
	{
		currentDisc = 4;
	}
			if (stage.stage_id >= StageId_Max && stage.stage_id <= StageId_Max)
			{
				currentDisc = 4;
			}

			if ((stage.stage_id == StageId_Temp)) //PLACEHOLDER
			{
				stage.flash = FIXED_DEC(255,1);
				stage.flashspd = FIXED_DEC(1000,1);
			}
			if (stage.prefs.flash != 0)
			{
				if (stage.flash > 0)
				{
					RECT flash = {0, 0, SCREEN_WIDTH, SCREEN_HEIGHT};
					u8 flash_col = stage.flash >> FIXED_SHIFT;
					Gfx_BlendRect(&flash, flash_col, flash_col, flash_col, 1);
					if (stage.paused == false)
						stage.flash -= FIXED_MUL(stage.flashspd, timer_dt);
				}
			}
			
			// StageId_5_3: color everything pitch blue at steps 508 -> 512.
			// Fullscreen overlay on top of stage elements, characters (javier/bf/gf)
			// and HUD so all are pitch blue for the duration.
			if (stage.stage_id == StageId_5_3 && stage.song_step >= 508 && stage.song_step <= 512)
			{
				RECT blue_src = {0, 0, SCREEN_WIDTH, SCREEN_HEIGHT};
				Gfx_BlendRect(&blue_src, 0, 0, 255, 0); // pitch blue
			}

			if (stage.stage_id == StageId_Max)
			{
				if (stage.paused)
				{
					switch (stage.pause_state)
					{
						case 0:
							PausedState();
							break;
						case 1:
							OptionsState();
							break;
					}
				}

				if (stage.prefs.debug)
				{
					#ifdef ENABLE_DEBUG
					Debug_Tick();
					#endif
				}

				{
					// char debug_text[32];
					// sprintf(debug_text, "step %d, beat %d", stage.song_step, stage.song_beat);
					// fonts.font_cdr.draw(&fonts.font_cdr, debug_text, (gameloop == GameLoop_Stage) ? FIXED_DEC(-SCREEN_WIDTH2 + 10,1) : 10, (gameloop == GameLoop_Stage) ? FIXED_DEC(-SCREEN_HEIGHT2 + 20,1) : 20, FontAlign_Left);
				}

				if(stage.song_step > 128)
				{
					Events_DrawLyrics();

					//Tick note splashes
					ObjectList_Tick(&stage.objlist_splash);

					//Draw stage notes
					Stage_DrawNotes(true);

					if (hudEnabled == 1 && stage.song_step < 3888)
					{
						//Draw score
						for (int i = 0; i < ((stage.prefs.mode == StageMode_2P) ? 2 : 1); i++)
						{
							PlayerState *this = &stage.player_state[i];

							//Get string representing number
							if (this->refresh_score)
							{
								if (this->score != 0)
									sprintf(this->score_text, "Score: %d", this->score * 10);
								else
									strcpy(this->score_text, "Score: ?");
								this->refresh_score = false;
							}

								//Draw text
								stage.font_cdr.draw(&stage.font_cdr,
									this->score_text,
									((stage.prefs.mode == StageMode_2P && i == 0) ? FIXED_DEC(10,1) : FIXED_DEC(-130,1)) + stage.noteshakex,
									((stage.prefs.downscroll) ? FIXED_DEC(-88,1) : FIXED_DEC(98,1)) + stage.noteshakey,
									FontAlign_Left
								);
							}

						//Draw Miss
						for (u8 i = 0; i < ((stage.prefs.mode == StageMode_2P) ? 2 : 1); i++)
						{
							PlayerState *this = &stage.player_state[i];

							//Get string representing number
							if (this->refresh_miss)
							{
								if (this->miss != 0)
									sprintf(this->miss_text, "Misses: %d", this->miss);
								else
									strcpy(this->miss_text, "Misses: 0");
								this->refresh_miss = false;
							}

								//Draw text
								stage.font_cdr.draw(&stage.font_cdr,
									this->miss_text,
									((stage.prefs.mode == StageMode_2P && i == 0) ? FIXED_DEC(90,1) : FIXED_DEC(-50,1)) + stage.noteshakex,
									((stage.prefs.downscroll) ? FIXED_DEC(-88,1) : FIXED_DEC(98,1)) + stage.noteshakey,
									FontAlign_Left
								);
							}

						//Draw accuracy
						for (u8 i = 0; i < ((stage.prefs.mode == StageMode_2P) ? 0 : 1); i++)
						{
							PlayerState *this = &stage.player_state[i];

						static const char *rating_text[] = {
						"F", // 0 - 9%
						"F", //10 - 19% repeating this because it's more easy LOL
						"D", //20 - 29%
						"D", //30 - 39% repeating this because it's more easy LOL
						"C", //40 - 49%
						"C", //50 - 59%
						"B", //60 - 69%
						"B", //70 - 79%
						"A", //80 - 89%
						"A", //90 - 99%
						"S", //100%
					};

						static const char *fc_text[] = {
						"- FC", // 0 - 79%
						"- GFC", //80 - 99%
						"- PFC", //100%
					};

						this->accuracy = (this->min_accuracy * 100) / (this->max_accuracy);

						//making this for in the case of special ratings,like Nice!
						static u8 rating;

						switch (this->accuracy)
						{
							default:
								rating = this->accuracy/10;
							break;
						}

						//fc rating
						static u8 fc;

						if (this->accuracy <= 79)
							fc = 0;

						else if (this->accuracy <= 99)
							fc = 1;

						else
							fc = 2;

						//Get string representing number
						if (this->refresh_accuracy)
						{
							if (this->accuracy != 0)
							{
								const char *fc_display = "";
								if (this->miss == 0)
									fc_display = fc_text[fc];
								sprintf(this->accuracy_text, "Accuracy: (%d%%) %s %s", this->accuracy, rating_text[rating], fc_display);
							}
							else
								strcpy(this->accuracy_text, "Accuracy: ?");
							this->refresh_accuracy = false;
						}

							//Draw text
							stage.font_cdr.draw(&stage.font_cdr,
								this->accuracy_text,
								FIXED_DEC(15,1) + stage.noteshakex,
								((stage.prefs.downscroll) ? FIXED_DEC(-87,1) : FIXED_DEC(98,1)) + stage.noteshakey,
								FontAlign_Left
							);
						}
					}
				}

				//Draw stage hud elements
				if (stage.back->draw_hud != NULL)
					stage.back->draw_hud(stage.back);

				if (stage.startscreen > 0)
					Stage_DrawStartScreen();

				Static_tick();
			}
			else
			{
				if (stage.paused)
				{
					switch (stage.pause_state)
					{
						case 0:
							PausedState();
							break;
						case 1:
							OptionsState();
							break;
					}
				}

				if (stage.prefs.debug)
				{
					#ifdef ENABLE_DEBUG
					Debug_Tick();
					#endif
				}

				{
					// char debug_text[32];
					// sprintf(debug_text, "step %d, beat %d", stage.song_step, stage.song_beat);
					// fonts.font_cdr.draw(&fonts.font_cdr, debug_text, (gameloop == GameLoop_Stage) ? FIXED_DEC(-SCREEN_WIDTH2 + 10,1) : 10, (gameloop == GameLoop_Stage) ? FIXED_DEC(-SCREEN_HEIGHT2 + 20,1) : 20, FontAlign_Left);
				}

				//Draw stage hud elements
				if (stage.back->draw_hud != NULL)
					stage.back->draw_hud(stage.back);

				if (stage.startscreen > 0)
					Stage_DrawStartScreen();

				Static_tick();

				Events_DrawLyrics();

				//Tick note splashes
				if (!Stage_UsesCustomNoteDraw())
					ObjectList_Tick(&stage.objlist_splash);

				//Draw stage notes
				Stage_DrawNotes(true);

				if (hudEnabled == 1)
				{
					//Draw score
					for (int i = 0; i < ((stage.prefs.mode == StageMode_2P) ? 2 : 1); i++)
					{
						PlayerState *this = &stage.player_state[i];

						//Get string representing number
						if (this->refresh_score)
						{
							if (this->score != 0)
								sprintf(this->score_text, "Score: %d", this->score * 10);
							else
								strcpy(this->score_text, "Score: ?");
							this->refresh_score = false;
						}

							//Draw text
							stage.font_cdr.draw(&stage.font_cdr,
								this->score_text,
								((stage.prefs.mode == StageMode_2P && i == 0) ? FIXED_DEC(10,1) : FIXED_DEC(-130,1)) + stage.noteshakex,
								((stage.prefs.downscroll) ? FIXED_DEC(-88,1) : FIXED_DEC(98,1)) + stage.noteshakey,
								FontAlign_Left
							);
						}

					//Draw Miss
					for (u8 i = 0; i < ((stage.prefs.mode == StageMode_2P) ? 2 : 1); i++)
					{
						PlayerState *this = &stage.player_state[i];

						//Get string representing number
						if (this->refresh_miss)
						{
							if (this->miss != 0)
								sprintf(this->miss_text, "Misses: %d", this->miss);
							else
								strcpy(this->miss_text, "Misses: 0");
							this->refresh_miss = false;
						}

							//Draw miss
							stage.font_cdr.draw(&stage.font_cdr,
								this->miss_text,
								((stage.prefs.mode == StageMode_2P && i == 0) ? FIXED_DEC(90,1) : FIXED_DEC(-50,1)) + stage.noteshakex,
								((stage.prefs.downscroll) ? FIXED_DEC(-88,1) : FIXED_DEC(98,1)) + stage.noteshakey,
								FontAlign_Left
							);
						}

					//Draw accuracy
					for (u8 i = 0; i < ((stage.prefs.mode == StageMode_2P) ? 0 : 1); i++)
					{
						PlayerState *this = &stage.player_state[i];

					static const char *rating_text[] = {
					"F", // 0 - 9%
					"F", //10 - 19% repeating this because it's more easy LOL
					"D", //20 - 29%
					"D", //30 - 39% repeating this because it's more easy LOL
					"C", //40 - 49%
					"C", //50 - 59%
					"B", //60 - 69%
					"B", //70 - 79%
					"A", //80 - 89%
					"A", //90 - 99%
					"S", //100%
				};

					static const char *fc_text[] = {
					"- FC", // 0 - 79%
					"- GFC", //80 - 99%
					"- PFC", //100%
				};

					this->accuracy = (this->min_accuracy * 100) / (this->max_accuracy);

					//making this for in the case of special ratings,like Nice!
					static u8 rating;

					switch (this->accuracy)
					{
						default:
							rating = this->accuracy/10;
						break;
					}

					//fc rating
					static u8 fc;

					if (this->accuracy <= 79)
						fc = 0;

					else if (this->accuracy <= 99)
						fc = 1;

					else
						fc = 2;

					//Get string representing number
					if (this->refresh_accuracy)
					{
						if (this->accuracy != 0)
						{
							const char *fc_display = "";
							if (this->miss == 0)
								fc_display = fc_text[fc];
							sprintf(this->accuracy_text, "Accuracy: (%d%%) %s %s", this->accuracy, rating_text[rating], fc_display);
						}
						else
							strcpy(this->accuracy_text, "Accuracy: ?");
						this->refresh_accuracy = false;
					}

						//Draw text
						stage.font_cdr.draw(&stage.font_cdr,
							this->accuracy_text,
							FIXED_DEC(15,1) + stage.noteshakex,
							((stage.prefs.downscroll) ? FIXED_DEC(-87,1) : FIXED_DEC(98,1)) + stage.noteshakey,
							FontAlign_Left
						);
					}
				}
			}

			if (stage.song_step >= 0)
			{
				if (stage.paused == false && pad_state.press & PAD_START)
				{
					stage.pause_scroll = -1;
					if (stage.movie_is_playing)
						Str_SetPaused(true);
					else
						Audio_PauseXA();
					stage.paused = true;
					pad_state.press = 0;
				}
			}
			
			if (stage.stage_id == StageId_5_3)
			{
				if (stage.song_step >= -64 && stage.song_step <= 248)
				{
					hudEnabled = 1;
					noteEnabled = 1;
					opponentNotesEnabled = 1;
					playerNotesEnabled = 1;
				}
				if (stage.song_step >= 249 && stage.song_step <= 2400)
				{
					hudEnabled = 0;
					noteEnabled = 1;
					opponentNotesEnabled = 1;
					playerNotesEnabled = 1;
				}
				else
				{
					hudEnabled = 1;
					noteEnabled = 1;
					opponentNotesEnabled = 1;
					playerNotesEnabled = 1;
				}
			}
			else if (stage.stage_id == StageId_6_2)
			{
				if (stage.song_step > -48 && stage.song_step <= 16)
				{
					hudEnabled = 0;
					noteEnabled = 0;
					opponentNotesEnabled = 1;
					playerNotesEnabled = 1;
				}
				else if (stage.song_step >= 512 && stage.song_step <= 528)
				{
					hudEnabled = 0;
					noteEnabled = 1;
					opponentNotesEnabled = 1;
					playerNotesEnabled = 1;
				}
				else if (stage.song_step >= 1304 && stage.song_step <= 1559)
				{
					hudEnabled = 0;
					noteEnabled = 0;
					opponentNotesEnabled = 1;
					playerNotesEnabled = 1;
				}
				else if (stage.song_step >= 1560 && stage.song_step <= 1824)
				{
					hudEnabled = 0;
					noteEnabled = 1;
					opponentNotesEnabled = 0;
					playerNotesEnabled = 1;
				}
				else if (stage.song_step >= 2080 && stage.song_step <= 2084)
				{
					hudEnabled = 0;
					noteEnabled = 0;
					opponentNotesEnabled = 1;
					playerNotesEnabled = 1;
				}
				else if (stage.song_step >= 2208 && stage.song_step <= 2224)
				{
					hudEnabled = 0;
					noteEnabled = 0;
					opponentNotesEnabled = 1;
					playerNotesEnabled = 1;
				}
				else if (stage.song_step >= 2364 && stage.song_step <= 5500)
				{
					hudEnabled = 0;
					noteEnabled = 0;
					opponentNotesEnabled = 1;
					playerNotesEnabled = 1;
				}
				else
				{
					hudEnabled = 1;
					noteEnabled = 1;
					opponentNotesEnabled = 1;
					playerNotesEnabled = 1;
				}
			}
			else if (stage.stage_id == StageId_Max)
			{
				if (stage.song_step >= -48 && stage.song_step <= 128)
				{
					hudEnabled = 0;
					noteEnabled = 0;
					opponentNotesEnabled = 1;
					playerNotesEnabled = 1;
				}
				if (stage.song_step >= 3356 && stage.song_step <= 3620)
				{
					hudEnabled = 0;
					noteEnabled = 0;
				}
				else if (stage.song_step >= 3621 && stage.song_step <= 3888)
				{
					hudEnabled = 0;
					noteEnabled = 1;
				}
				else if (stage.song_step >= 3889 && stage.song_step <= 5600)
				{
					hudEnabled = 1;
					noteEnabled = 1;
				}

				else
				{
					hudEnabled = 1;
					noteEnabled = 1;
				}
			}
			else if (stage.stage_id == StageId_Max)
			{
				hudEnabled = 1;
				noteEnabled = 1;
				opponentNotesEnabled = 0;
				playerNotesEnabled = 1;
			}
			else if (stage.stage_id == StageId_Max)
			{
				hudEnabled = 0;
				noteEnabled = 0;
				opponentNotesEnabled = 0;
				playerNotesEnabled = 1;
			}
			else if (stage.stage_id == StageId_Max)
			{
				hudEnabled = 1;
				noteEnabled = 1;
				opponentNotesEnabled = 0;
				playerNotesEnabled = 1;
			}
			else if (stage.stage_id == StageId_Max)
			{
				hudEnabled = 1;
				noteEnabled = 1;
				opponentNotesEnabled = 0;
				playerNotesEnabled = 1;
			}
			else
			{
				hudEnabled = 1;
				noteEnabled = 1;
				opponentNotesEnabled = 1;
				playerNotesEnabled = 1;
			}

			// Modcharts own note/HUD visibility. Legacy stage cutscene ranges
			// must not blank the receptors or scrolling notes during sudden.
			if (Modchart_IsActive())
			{
				hudEnabled = 1;
				noteEnabled = 1;
				opponentNotesEnabled = 1;
				playerNotesEnabled = 1;
			}

			Stage_ConfigureNoteLayout();
			Stage_UpdateNoteVisualOffsets();

			if (noteshake)
			{
				stage.noteshakex = RandomRange(FIXED_DEC(-5,1),FIXED_DEC(5,1));
				stage.noteshakey = RandomRange(FIXED_DEC(-5,1),FIXED_DEC(5,1));
			}
			else
			{
				stage.noteshakex = 0;
				stage.noteshakey = 0;
			}

			//drain effect
			if (drain > 0)
			{
				drain -= 1;
				if (stage.player_state[0].health >= 1)
					stage.player_state[0].health -= 45;
			}

			//rotate effect
			stage.camera.ta -= 1;
			if (stage.camera.ta <= 0)
				stage.camera.ta = 0;

			stage.camera.hudta -= 1;
			if (stage.camera.hudta <= 0)
				stage.camera.hudta = 0;

			//Clear per-frame flags
			stage.flag &= ~(STAGE_FLAG_JUST_STEP | STAGE_FLAG_SCORE_REFRESH);

			// Consume swap grace period frames
			if (stage.swap_grace_frames > 0)
				stage.swap_grace_frames--;

			//Get song position
			boolean playing;
			fixed_t next_scroll;

			const fixed_t interp_int = FIXED_UNIT * 8 / 75;

			if (!stage.paused)
			{
				if (stage.note_scroll < 0)
				{
					stage.song_time += timer_dt;

					//Update song
					if (stage.song_time >= 0)
					{
						//Song has started
						playing = true;

						if (currentDisc == 1) {
							Audio_PlayXA_TrackDisc1(stage.stage_def->music_track, 0x40, stage.stage_def->music_channel, false, stage.audio_start_pos);
							Audio_WaitPlayXA();
						}
						if (currentDisc == 2) {
							Audio_PlayXA_TrackDisc2(stage.stage_def->music_track, 0x40, stage.stage_def->music_channel, false, stage.audio_start_pos);
							Audio_WaitPlayXA();
						}
						if (currentDisc == 3) {
							Audio_PlayXA_TrackDisc3(stage.stage_def->music_track, 0x40, stage.stage_def->music_channel, false, stage.audio_start_pos);
							Audio_WaitPlayXA();
						}
						if (currentDisc == 4) {
							Audio_PlayXA_TrackDisc4(stage.stage_def->music_track, 0x40, stage.stage_def->music_channel, false, stage.audio_start_pos);
							Audio_WaitPlayXA();
						}

						//Update song time
						fixed_t audio_time = (fixed_t)Audio_TellXA_Milli() - stage.offset;
						if (audio_time < 0)
							audio_time = 0;
						stage.interp_ms = (fixed_t)(((s64)audio_time * FIXED_UNIT) / 1000);
						stage.interp_time = 0;
						stage.song_time = stage.interp_ms;
					}
					else
					{
						//Still scrolling
						playing = false;
					}

					//Update scroll
					next_scroll = FIXED_MUL(stage.song_time, stage.step_crochet);
				}
				/*
				 * During an STR the CD drive is no longer in XA playback mode,
				 * but the chart must continue against the movie clock.
				 */
				else if (Audio_PlayingXA() || stage.movie_is_playing)
				{
					fixed_t audio_time_pof;

					if (stage.movie_is_playing)
						audio_time_pof = stage.audio_last_pos_before_movie + stage.movie_pos;
					else
					{
						audio_time_pof = (fixed_t)Audio_TellXA_Milli();
					}
					fixed_t audio_time = (audio_time_pof > 0) ? (audio_time_pof - stage.offset) : 0;

					if (stage.prefs.expsync)
					{
						//Get playing song position
						if (audio_time_pof > 0)
						{
							stage.song_time += timer_dt;
							stage.interp_time += timer_dt;
						}

						if (stage.interp_time >= interp_int)
						{
							//Update interp state
							while (stage.interp_time >= interp_int)
								stage.interp_time -= interp_int;
							stage.interp_ms = (fixed_t)(((s64)audio_time * FIXED_UNIT) / 1000);
						}

						//Resync
						fixed_t next_time = stage.interp_ms + stage.interp_time;
						if (stage.song_time >= next_time + FIXED_DEC(25,1000) || stage.song_time <= next_time - FIXED_DEC(25,1000))
						{
							stage.song_time = next_time;
						}
						else
						{
							if (stage.song_time < next_time - FIXED_DEC(1,1000))
								stage.song_time += FIXED_DEC(1,1000);
							if (stage.song_time > next_time + FIXED_DEC(1,1000))
								stage.song_time -= FIXED_DEC(1,1000);
						}
					}
					else
					{
						//Old sync
						stage.interp_ms = (fixed_t)(((s64)audio_time * FIXED_UNIT) / 1000);
						stage.interp_time = 0;
						stage.song_time = stage.interp_ms;
					}

					playing = true;

					//Update scroll
					next_scroll = ((fixed_t)stage.step_base << FIXED_SHIFT) + FIXED_MUL(stage.song_time - stage.time_base, stage.step_crochet);

				}
                else
                {
                    // XA not playing; continue local timing for botplay/scroll until chart ends
                    u64 last_note_pos = 0;
                    for (Note *n = stage.notes; n < notes_end && n->pos != CHART_POS_END; n++)
                        last_note_pos = n->pos;

                    // Keep playing true while chart hasn't ended yet
                    boolean chart_ended = false;
                    if (last_note_pos != 0)
                    {
                        fixed_t last_note_scroll = ((fixed_t)last_note_pos << FIXED_SHIFT) + stage.late_safe;
                        if (stage.note_scroll >= last_note_scroll)
                            chart_ended = true;
                    }

                    if (Audio_XAEnded() || chart_ended)
					{
						playing = false;

						// Advance local song time while disc IO blocks XA playback
						stage.song_time += timer_dt;
						stage.interp_time += timer_dt;

						next_scroll =
							((fixed_t)stage.step_base << FIXED_SHIFT) +
							FIXED_MUL(stage.song_time - stage.time_base,
									stage.step_crochet);
					}
					else
					{
						// XA temporarily unavailable (ARC load, seek, resync)
						// or paused by STR stopping the CD drive. Keep local
						// time advancing so the chart doesn't freeze; it will be
						// resynced to XA when playback resumes.
						playing = true;
						stage.song_time += timer_dt;
						stage.interp_time += timer_dt;
					}

                    if (!playing && !stage.movie_is_playing)
                    {
                        if (stage.story && stage.stage_def->next_stage != stage.stage_id)
                        {
                            if (Stage_NextLoad())
                                goto SeamLoad;
                        }
                        else
                        {
                            CheckNewScore();
                            stage.trans = StageTrans_Menu;
                            Trans_Start();
                        }
                    }
                }
            }

			// Freeze scroll if Mult SV freeze is active
			if (stage.scroll_freeze_until > 0)
			{
				fixed_t freeze_scroll = next_scroll; // save would-be scroll for event timing
				if (stage.song_time >= stage.scroll_freeze_until)
				{
					next_scroll = freeze_scroll; // unfreeze, catch up
					stage.scroll_freeze_until = 0;
				}
				else
					next_scroll = stage.note_scroll; // Hold visual scroll position

				// Advance song_step from saved scroll so events keep firing
				if (freeze_scroll > stage.note_scroll)
				{
					s64 ns = (s64)freeze_scroll;
					s64 fs = ns >> FIXED_SHIFT;
					if (ns < 0) fs -= 11;
					fs /= 12;
					if (fs > stage.song_step)
					{
						stage.song_step = fs;
						stage.song_beat = stage.song_step / 4;
					}
				}
			}

			RecalcScroll:;
				//update song scroll and step
				{
					s64 ns64 = (s64)stage.step_base << FIXED_SHIFT;
					ns64 += ((s64)(stage.song_time - stage.time_base) * (s64)stage.step_crochet) >> FIXED_SHIFT;
					if (ns64 > (s64)stage.note_scroll)
					{
						if (((stage.note_scroll / 12) & FIXED_UAND) != (((fixed_t)ns64 / 12) & FIXED_UAND))
							stage.flag |= STAGE_FLAG_JUST_STEP;

						stage.note_scroll = (fixed_t)ns64;
						stage.song_step = ns64 >> FIXED_SHIFT;
						if (ns64 < 0)
							stage.song_step -= 11;
						stage.song_step /= 12;
						stage.song_beat = stage.song_step / 4;
					}
				}

				// Handle song swap events (like playing videos) - call after step is updated
				SongSwap_Tick();

				// Example: mid-song swap from Bopeebo (1_1) to Pico (3_1) at step 64
				/*if ((stage.flag & STAGE_FLAG_JUST_STEP) &&
					stage.stage_id == StageId_1_1 &&
					stage.song_step == 64)
				{
					Stage_RequestSwapTo(StageId_3_1, STAGE_SWAP_ALL);
				}*/

				//Update section
				if (stage.note_scroll >= 0)
				{
					//Check if current section has ended
					u64 end = stage.cur_section->end;
					if ((u64)(stage.note_scroll >> FIXED_SHIFT) >= end)
					{
						//Increment section pointer
						stage.cur_section++;

						//Update BPM
						u16 next_bpm = stage.cur_section->flag & SECTION_FLAG_BPM_MASK;
						Stage_ChangeBPM(next_bpm, end);
						stage.section_base = stage.cur_section;

						//Recalculate scroll based off new BPM
						next_scroll = ((fixed_t)stage.step_base << FIXED_SHIFT) + FIXED_MUL(stage.song_time - stage.time_base, stage.step_crochet);
						goto RecalcScroll;
					}
				}

			//funkinmodchartpak: advance baked strum motion (no-op without .mch).
			//Hold identity until the song actually starts: during the
			//countdown song_step is negative. Modchart starts at step 0
			//when the countdown finishes and the song begins.
			//Pass full sub-step precision (note_scroll >> FIXED_SHIFT) so
			//modchart interpolation is smooth every frame, not quantized
			//to whole steps.
			if (stage.song_step >= 0)
			{
				Modchart_Tick((u64)((s64)stage.note_scroll >> FIXED_SHIFT));
			}
			else
				Modchart_Reset();

			// Psych events: process chart events each frame during gameplay
			Events_Start();
			Events_StartEvents();

			if (stage.song_step >= 0 && stage.stage_id == StageId_4_5)
			{
				// Hardcoded PSX Unown typing triggers (Easy / Hard)
				// Pattern: generatesymbols=1 at event step, 0 otherwise;
				// istyping=1 at event step + 1
				static const s16 typing_steps_easy[] = { 256, 512, 640, 912, 1408 };
				static const s16 typing_steps_hard[] = { 1664, 1921, 2052, 2160, 2441 };
				int i;
				boolean is_easy_step = false;
				boolean is_hard_step = false;

				for (i = 0; i < 5; i++)
				{
					if (stage.song_step == typing_steps_easy[i])
						is_easy_step = true;
					if (stage.song_step == typing_steps_hard[i])
						is_hard_step = true;
				}

				if (is_easy_step)
				{
					typing.difficulty = 0;
					typing.typingselect = 0;
					typing.typingtimer = 0;
					typing.timelimit = 16 * 60; // 16 seconds
					typing.generatesymbols = 1;
				}
				else if (is_hard_step)
				{
					typing.difficulty = 1;
					typing.typingselect = 0;
					typing.typingtimer = 0;
					typing.timelimit = 16 * 60; // 16 seconds
					typing.generatesymbols = 1;
				}
				else
				{
					typing.generatesymbols = 0;
				}

				for (i = 0; i < 5; i++)
				{
					if (stage.song_step == typing_steps_easy[i] + 1)
					{
						typing.istyping = 1;
						break;
					}
					if (stage.song_step == typing_steps_hard[i] + 1)
					{
						typing.istyping = 1;
						break;
					}
				}

				// PSX Unown typing: run every frame during gameplay so
				// symbol generation, drawing, input and timeout all work.
				Mechanic_Type();
			}

			//Play CountDown
			if (stage.song_step < 0)
			{
				if (stage.intro)
				{
					Stage_CountDown();
				}
			}

			switch (stage.stage_id)
			{
				case StageId_1_1:
					stage.intro = true;
				break;
				case StageId_1_2:
					stage.intro = true;
				break;
				case StageId_1_3:
					stage.intro = true;
				break;
				case StageId_1_4:
					stage.intro = true;
				break;
				case StageId_2_1:
					stage.intro = true;
				break;
				case StageId_2_2:
					stage.intro = true;
				break;
				case StageId_2_3:
					stage.intro = true;
				break;
				case StageId_3_1:
					stage.intro = true;
				break;
				case StageId_3_2:
					stage.intro = true;
				break;
				case StageId_3_3:
					stage.intro = true;
				break;
				case StageId_4_1:
					stage.intro = true;
				break;
				case StageId_4_2:
					stage.intro = true;
				break;
				case StageId_4_3:
					stage.intro = true;
				break;
				case StageId_4_4:
					stage.intro = true;
				break;
				case StageId_4_5:
					stage.intro = false;
				break;
				case StageId_4_6:
					stage.intro = false;
				break;
				case StageId_4_7:
					stage.intro = true;
				break;
				case StageId_4_8:
					stage.intro = true;
				break;
				case StageId_4_9:
					stage.intro = true;
				break;
				case StageId_4_10:
					stage.intro = true;
				break;
				case StageId_5_1:
					stage.intro = true;
				break;
				case StageId_5_2:
					stage.intro = true;
				break;
				case StageId_5_3:
					stage.intro = false;
				break;
				case StageId_6_1:
					stage.intro = false;
				break;
				case StageId_6_2:
					stage.intro = false;
				break;
				case StageId_6_3:
					stage.intro = false;
				break;
				case StageId_6_4:
					stage.intro = false;
				break;
				case StageId_6_5:
					stage.intro = false;
				break;
				case StageId_6_6:
					stage.intro = false;
				break;
				case StageId_Temp:
					stage.intro = false;
				break;
				default:
					stage.intro = true;
				break;
			}

			//Handle bump
			if ((stage.bump = FIXED_UNIT + FIXED_MUL(stage.bump - FIXED_UNIT, FIXED_DEC(95,100))) <= FIXED_DEC(1003,1000))
				stage.bump = FIXED_UNIT;
			stage.sbump = FIXED_UNIT + FIXED_MUL(stage.sbump - FIXED_UNIT, FIXED_DEC(60,100));

			if (playing && (stage.flag & STAGE_FLAG_JUST_STEP))
			{
				if (stage.stage_id == StageId_5_3 && stage.song_step == 2336)
					Audio_PlaySound(Sounds[5], 0x3fff);

				//Check if screen should bump
				boolean is_bump_step = (stage.song_step & 0xF) == 0;

				//Bump screen
				if (is_bump_step)
					stage.bump = FIXED_DEC(103,100);

				//Bump health every 4 steps
				if ((stage.song_step & 0x3) == 0)
					stage.sbump = FIXED_DEC(103,100);

				//Icon bounce on beat (every gf_speed steps) - fixed to scale/rotate at any duration
				if (stage.prefs.icon_bounce && (stage.song_step % stage.gf_speed) == 0)
				{
					// Use step_crochet based duration so it works at any BPM/duration
					// bounce lasts ~0.15 sec, visible at any BPM
					fixed_t bounce_dur = FIXED_DEC(15,100);
					// fallback to beat-based if we have valid bpm
					u16 bpm = stage.cur_section->flag & SECTION_FLAG_BPM_MASK;
					if (bpm >= 30 && bpm <= 300)
					{
						fixed_t beat_sec = FIXED_DIV(FIXED_DEC(60,1), (fixed_t)bpm << FIXED_SHIFT);
						bounce_dur = FIXED_MUL(beat_sec, FIXED_DEC(3,10)); // 0.3 * beat
						if (bounce_dur < FIXED_DEC(8,100)) bounce_dur = FIXED_DEC(8,100);
						if (bounce_dur > FIXED_DEC(25,100)) bounce_dur = FIXED_DEC(25,100);
					}
					if (bounce_dur < 1)
						bounce_dur = 1;

					// Alternate every other beat
					if ((stage.song_step / stage.gf_speed) & 1)
					{
						// Even beat: P1 squish vertical, P2 stretch vertical
						Tween_InitWithValue(&stage.icon_bounce[0].scale_x, FIXED_DEC(110,100), FIXED_DEC(1,1), bounce_dur, EASING_QUAD_OUT, 0);
						Tween_InitWithValue(&stage.icon_bounce[0].scale_y, FIXED_DEC(80,100),  FIXED_DEC(1,1), bounce_dur, EASING_QUAD_OUT, 0);
						Tween_InitWithValue(&stage.icon_bounce[1].scale_x, FIXED_DEC(110,100), FIXED_DEC(1,1), bounce_dur, EASING_QUAD_OUT, 0);
						Tween_InitWithValue(&stage.icon_bounce[1].scale_y, FIXED_DEC(130,100), FIXED_DEC(1,1), bounce_dur, EASING_QUAD_OUT, 0);
						Tween_InitWithValue(&stage.icon_bounce[0].angle_tween, FIXED_DEC(-15,1), 0, bounce_dur, EASING_QUAD_OUT, 0);
						Tween_InitWithValue(&stage.icon_bounce[1].angle_tween, FIXED_DEC(15,1),  0, bounce_dur, EASING_QUAD_OUT, 0);
					}
					else
					{
						// Odd beat: P1 stretch vertical, P2 squish vertical
						Tween_InitWithValue(&stage.icon_bounce[0].scale_x, FIXED_DEC(110,100), FIXED_DEC(1,1), bounce_dur, EASING_QUAD_OUT, 0);
						Tween_InitWithValue(&stage.icon_bounce[0].scale_y, FIXED_DEC(130,100), FIXED_DEC(1,1), bounce_dur, EASING_QUAD_OUT, 0);
						Tween_InitWithValue(&stage.icon_bounce[1].scale_x, FIXED_DEC(110,100), FIXED_DEC(1,1), bounce_dur, EASING_QUAD_OUT, 0);
						Tween_InitWithValue(&stage.icon_bounce[1].scale_y, FIXED_DEC(80,100),  FIXED_DEC(1,1), bounce_dur, EASING_QUAD_OUT, 0);
						Tween_InitWithValue(&stage.icon_bounce[0].angle_tween, FIXED_DEC(15,1),  0, bounce_dur, EASING_QUAD_OUT, 0);
						Tween_InitWithValue(&stage.icon_bounce[1].angle_tween, FIXED_DEC(-15,1), 0, bounce_dur, EASING_QUAD_OUT, 0);
					}
				}
			}

			//Tick icon bounce tweens
			if (stage.prefs.icon_bounce)
			{
				for (u8 i = 0; i < 2; i++)
				{
					Tween_Tick(&stage.icon_bounce[i].scale_x);
					Tween_Tick(&stage.icon_bounce[i].scale_y);
					Tween_Tick(&stage.icon_bounce[i].angle_tween);
					stage.icon_bounce[i].angle = Tween_GetValue(&stage.icon_bounce[i].angle_tween);
				}
			}



			//Scroll camera using the packed BF/Dad/GF focus state.
			Stage_FocusCharacter(Stage_GetSectionFocusCharacter());
			Stage_ScrollCamera();

			//Apply screen shake (after camera lerp so it isn't nullified)
			Events_ApplyShake();

			// Advance the timer even while its HUD display is disabled.
			Stage_TimerAdvance();

			//Draw Timer
			if (stage.prefs.songtimer)
			{
				if (stage.stage_id == StageId_6_2)
					Stage_OrangeTimerTick();
				else
					Stage_TimerTick();
			}

			// Draw modchart debug info
			/*
			static int mc_debug_frame = 0;
			if (mc_debug_frame < 1000)
			{
				char mc_text[64];
				sprintf(mc_text, "MC: %s s=%lld", Modchart_IsActive() ? "Active" : "Inactive", (long long)stage.song_step);
				stage.font_cdr.draw(&stage.font_cdr, mc_text, FIXED_DEC(0,1), FIXED_DEC(0,1), FontAlign_Center);
				mc_debug_frame++;
			}
			*/

			if (stage.prefs.botplay && stage.stage_id != StageId_Max)
			{
				//Draw skill issue mode (botplay)
				RECT skill_issue_src = {188, 111, 67, 16};
				RECT_FIXED skill_issue_dst = {
				FIXED_DEC(-33,1),
				FIXED_DEC(-60,1),
				FIXED_DEC(67,1),
				FIXED_DEC(16,1)
			};

				skill_issue_dst.y += stage.noteshakey;
				skill_issue_dst.x += stage.noteshakex;

				if (!stage.prefs.debug)
					Stage_DrawTex(&stage.tex_hud0, &skill_issue_src, &skill_issue_dst, stage.bump, FIXED_DEC(100,100), stage.camera.hudangle);
			}

			/* Movie playback still advances the chart, so input and opponent
			 * autoplay must use the same gameplay path while the STR is active. */
			boolean gameplay_active = playing || stage.movie_is_playing;
			switch (stage.prefs.mode)
			{
				case StageMode_Normal:
				case StageMode_Swap:
				{
					//Handle player 1 inputs
					Stage_ProcessPlayer(&stage.player_state[0], &pad_state, gameplay_active);

					//Handle opponent notes
					u8 opponent_anote = CharAnim_Idle;
					u8 opponent_snote = CharAnim_Idle;

					for (Note *note = stage.cur_note; note < notes_end; note++)
					{
						if (note->type & NOTE_FLAG_ALTCHART)
						{
							if (note->pos > (stage.note_scroll >> FIXED_SHIFT))
								break;
							if (gameplay_active && !(note->type & NOTE_FLAG_HIT))
							{
								u8 alt_anim = note_anims[Stage_GetNoteType(note) % stage.keys]
									[(note->type & NOTE_FLAG_ALT_ANIM) != 0];
								if (note->type & NOTE_FLAG_ALT_OPP2)
								{
									Character *alt_character = stage.opponent2 != NULL ? stage.opponent2 : stage.opponent;
									if (alt_character != NULL)
										alt_character->set_anim(alt_character, alt_anim);
								}
								else if (note->type & NOTE_FLAG_ALT_P2)
								{
									Character *alt_character = stage.player2 != NULL ? stage.player2 : stage.player;
									if (alt_character != NULL)
										alt_character->set_anim(alt_character, alt_anim);
								}
								note->type |= NOTE_FLAG_HIT;
							}
							continue;
						}
						if (note->pos > (stage.note_scroll >> FIXED_SHIFT))
							break;

						//Opponent note hits
						if (gameplay_active && !(note->type & NOTE_FLAG_HIT) && note->is_opponent)
						{
							u8 opponent_note_anim =
								note_anims[Stage_GetNoteType(note) % stage.keys]
								          [(note->type & NOTE_FLAG_ALT_ANIM) != 0];

						//Opponent hits note
						stage.player_state[1].arrow_hitan[Stage_GetNoteType(note) % stage.keys] = stage.step_time;
						Stage_StartVocal();
						if (stage.player_state[1].character != NULL)
							Character_GhostAnimationRequest(stage.player_state[1].character,
								opponent_note_anim);
						if (note->type & NOTE_FLAG_SUSTAIN)
							opponent_snote = opponent_note_anim;
						else
							opponent_anote = opponent_note_anim;
						note->type |= NOTE_FLAG_HIT;

							switch(stage.stage_id)
							{
								case StageId_Max:
									if (stage.player_state[0].health >= 230)
									{
										stage.player_state[0].health -= 115;
									}
								break;
								default:
									if (stage.player_state[0].health >= 230)
									{
										stage.player_state[0].health -= 0;
									}
							}
						}
					}

					if (opponent_anote != CharAnim_Idle && stage.player_state[1].character != NULL)
						stage.player_state[1].character->set_anim(stage.player_state[1].character, opponent_anote);
					else if (opponent_snote != CharAnim_Idle && stage.player_state[1].character != NULL)
						stage.player_state[1].character->set_anim(stage.player_state[1].character, opponent_snote);
					break;
				}
				case StageMode_2P:
				{
					//Handle player 1 and 2 inputs
					Stage_ProcessPlayer(&stage.player_state[0], &pad_state, gameplay_active);
					Stage_ProcessPlayer(&stage.player_state[1], &pad_state_2, gameplay_active);
					break;
				}
			}

			if (!stage.prefs.debug)
			{
				if (stage.movie_is_playing == true || stage.prefs.mode < StageMode_2P)
				{
					if (stage.stage_id == StageId_Max && stage.player_state[0].health <= 10000)
						stage.player_state[0].health = 10000;

					else if (stage.stage_id == StageId_Max && stage.player_state[0].health <= 10000)
						stage.player_state[0].health = 10000;

					// Perform health checks
					if (!stage.movie_is_playing)
					{
						if (stage.stage_id != StageId_Max && stage.player_state[0].health <= 0)
						{
							// Player has died
							stage.player_state[0].health = 0;
							stage.state = StageState_Dead;
						}
					}
					else if (stage.stage_id != StageId_Max && stage.player_state[0].health <= 0)
					{
						stage.player_state[0].health = 0;
					}

					if (stage.player_state[0].health > 20000)
						stage.player_state[0].health = 20000;

				if (stage.stage_id >= StageId_1_1 && stage.stage_id <= StageId_5_3)
				{
						if (stage.stage_id == StageId_5_3)
						{
							if (stage.song_step > 0 && stage.song_step <= 248)
							{
								if (stage.player != NULL)
									Stage_DrawHealth(stage.player_state[0].health, stage.player, 1);
								if (stage.opponent != NULL)
									Stage_DrawHealth(stage.player_state[0].health, stage.opponent, -1);

								if (stage.player_state[1].character != NULL)
									Stage_DrawHealthBar(251 - (251 * stage.player_state[0].health / 20000), stage.player_state[1].character->health_bar);
								if (stage.player_state[0].character != NULL)
									Stage_DrawHealthBar(251, stage.player_state[0].character->health_bar);
							}
						}
						else
						{
							if (stage.player != NULL)
								Stage_DrawHealth(stage.player_state[0].health, stage.player, 1);
							if (stage.opponent != NULL)
								Stage_DrawHealth(stage.player_state[0].health, stage.opponent, -1);

							if (stage.player_state[1].character != NULL)
								Stage_DrawHealthBar(251 - (251 * stage.player_state[0].health / 20000), stage.player_state[1].character->health_bar);
							if (stage.player_state[0].character != NULL)
								Stage_DrawHealthBar(251, stage.player_state[0].character->health_bar);
						}
					}
					else if (stage.stage_id == StageId_6_1)
					{
						if (stage.player != NULL)
							Stage_DrawHealth(stage.player_state[0].health, stage.player, 1);
						if (stage.opponent != NULL)
							Stage_DrawHealth(stage.player_state[0].health, stage.opponent, -1);

						if (stage.player_state[1].character != NULL)
							Stage_DrawHealthBar(251 - (251 * stage.player_state[0].health / 20000), stage.player_state[1].character->health_bar);
						if (stage.player_state[0].character != NULL)
							Stage_DrawHealthBar(251, stage.player_state[0].character->health_bar);
					}
					else if (stage.stage_id == StageId_6_2)
					{
						if (stage.player != NULL)
							Stage_DrawOrangeHealth(stage.player_state[0].health, stage.player, 1);
						if (stage.opponent != NULL)
							Stage_DrawOrangeHealth(stage.player_state[0].health, stage.opponent, -1);

						// Draw health bar
						RECT health_fill = {0, 208, 256 - (256 * stage.player_state[0].health / 20000), 48};
						RECT health_back = {0, 160, 256, 48};
						RECT_FIXED health_dst = {FIXED_DEC(-128,1), (SCREEN_HEIGHT2 - 64) << FIXED_SHIFT, 0, FIXED_DEC(48,1)};
						if (stage.prefs.downscroll)
							health_dst.y = -health_dst.y - health_dst.h;

						health_dst.x += stage.noteshakex;
						health_dst.y += stage.noteshakey;
						health_dst.w = health_fill.w << FIXED_SHIFT;
						Stage_DrawTex(&stage.tex_hud1, &health_fill, &health_dst, stage.bump, FIXED_DEC(100,100), stage.camera.hudangle);
						health_dst.w = health_back.w << FIXED_SHIFT;
						Stage_DrawTex(&stage.tex_hud1, &health_back, &health_dst, stage.bump, FIXED_DEC(100,100), stage.camera.hudangle);
					}
					else if (stage.stage_id >= StageId_6_3 && stage.stage_id <= StageId_Max)
					{
						if (stage.stage_id == StageId_Max)
						{
							if (stage.song_step > 0 && stage.song_step <+ 3888)
							{
							}
						}
						else
						{
							if (stage.player != NULL)
								Stage_DrawHealth(stage.player_state[0].health, stage.player, 1);
							if (stage.opponent != NULL)
								Stage_DrawHealth(stage.player_state[0].health, stage.opponent, -1);

							if (stage.player_state[1].character != NULL)
								Stage_DrawHealthBar(251 - (251 * stage.player_state[0].health / 20000), stage.player_state[1].character->health_bar);
							if (stage.player_state[0].character != NULL)
								Stage_DrawHealthBar(251, stage.player_state[0].character->health_bar);
						}
					}
					else if (stage.stage_id == StageId_Max)
					{
						if (stage.player != NULL)
							Stage_DrawHealth(stage.player_state[0].health, stage.player, 1);
						if (stage.opponent != NULL)
							Stage_DrawHealth(stage.player_state[0].health, stage.opponent, -1);

						if (stage.player_state[1].character != NULL)
							Stage_DrawHealthBar(251 - (251 * stage.player_state[0].health / 20000), stage.player_state[1].character->health_bar);
						if (stage.player_state[0].character != NULL)
							Stage_DrawHealthBar(251, stage.player_state[0].character->health_bar);
					}
				}

				if (stage.movie_is_playing)
					return;

				for (int i = 0; i < ((stage.prefs.mode >= StageMode_2P) ? 2 : 1); i++)
				{
					if (stage.movie_is_playing)
						return;

					PlayerState *this = &stage.player_state[i];
				}
			}

			Events_Back();

			//Draw stage foreground
			if (stage.back->draw_fg != NULL)
				stage.back->draw_fg(stage.back);

			//Tick foreground objects
			ObjectList_Tick(&stage.objlist_fg);

			if (stage.player != NULL)
				stage.player->tick(stage.player);
			//Tick characters
			if(stage.stage_id != StageId_Max){
				if (stage.opponent != NULL)
					stage.opponent->tick(stage.opponent);
			}


      		if (stage.player2 != NULL)
				stage.player2->tick(stage.player2);
			if (stage.opponent2 != NULL)
				stage.opponent2->tick(stage.opponent2);

			//Draw stage middle
			if (stage.back->draw_md != NULL)
				stage.back->draw_md(stage.back);

			if(stage.stage_id == StageId_Max){
				if (stage.opponent != NULL)
					stage.opponent->tick(stage.opponent);
			}

			//Draw stage notes (background)
			Stage_DrawNotes(false);

			//Tick girlfriend
			if (stage.gf != NULL)
				stage.gf->tick(stage.gf);

			//Tick background objects
			ObjectList_Tick(&stage.objlist_bg);

			//Draw stage background
			if (stage.back->draw_bg != NULL)
				stage.back->draw_bg(stage.back);
			break;
		}
		case StageState_Dead: //Start BREAK animation and reading extra data from CD
		{
			//Stop music immediately
			Audio_StopXA();
			deadtimer = 0;
			inctimer = false;

			//Unload stage data
			Mem_Free(stage.chart_data);
			stage.chart_data = NULL;

			//Free background
			stage.back->free(stage.back);
			stage.back = NULL;

				//Free objects
	ObjectList_Free(&stage.objlist_fg);
	ObjectList_Free(&stage.objlist_bg);

			//Free opponent and girlfriend
			Character_Free(stage.player2);
			stage.player2 = NULL;
			Character_Free(stage.opponent);
			stage.opponent = NULL;
			Character_Free(stage.opponent2);
			stage.opponent2 = NULL;
			Character_Free(stage.gf);
			stage.gf = NULL;

			//Reset stage state
			stage.flag = 0;
			stage.bump = stage.sbump = FIXED_UNIT;
			for (u8 i = 0; i < 2; i++)
			{
				Tween_InitWithValue(&stage.icon_bounce[i].scale_x, FIXED_DEC(1,1), FIXED_DEC(1,1), 1, EASING_QUAD_OUT, 0);
				Tween_InitWithValue(&stage.icon_bounce[i].scale_y, FIXED_DEC(1,1), FIXED_DEC(1,1), 1, EASING_QUAD_OUT, 0);
				Tween_InitWithValue(&stage.icon_bounce[i].angle_tween, 0, 0, 1, EASING_QUAD_OUT, 0);
				stage.icon_bounce[i].angle = 0;
			}

			//Change background colour to black
			Gfx_SetClear(0, 0, 0);

			//Run death animation, focus on player, and change state.
			//The scheme is latched from the dying player character: legacy
			//Dead0..Dead5, or simple Death0 (first death) when opted in.
			stage.death_simple = (stage.player != NULL && stage.player->death_simple);
			if (stage.death_simple)
			{
				stage.player->set_anim(stage.player, PlayerAnim_Death0);
				if (stage.player->vag_sounds[CHARACTER_VAG_DEATH0] != 0)
					Audio_PlaySound(stage.player->vag_sounds[CHARACTER_VAG_DEATH0], 0x3fff);
			}
			else
			{
				stage.player->set_anim(stage.player, PlayerAnim_Dead0);
				if (stage.player->vag_sounds[CHARACTER_VAG_DEATH0] != 0)
					Audio_PlaySound(stage.player->vag_sounds[CHARACTER_VAG_DEATH0], 0x3fff);
			}

			Stage_FocusCharacter(stage.player);
			stage.song_time = 0;

			stage.state = StageState_DeadLoad;
		}
	//Fallthrough
		case StageState_DeadLoad:
		{
			//Scroll camera and tick player
			if (stage.song_time < FIXED_UNIT)
				stage.song_time += FIXED_UNIT / 60;
			Stage_ScrollCamera();
			stage.player->tick(stage.player);

			if (stage.death_simple)
			{
				//First death animation done: enter the Death1 retry loop.
				//Death0 should CHGANI into Death1 like the legacy scheme;
				//an ended Death0 is linked here as well. No dead.arc read.
				if (stage.player->animatable.anim != PlayerAnim_Death1 &&
				    !Animatable_Ended(&stage.player->animatable))
					break;
				if (stage.player->animatable.anim != PlayerAnim_Death1)
					stage.player->set_anim(stage.player, PlayerAnim_Death1);
				Stage_DeadRetryMusic();
				break;
			}

			//Drop mic and change state if CD has finished reading and animation has ended
			if (IO_IsReading() || stage.player->animatable.anim != PlayerAnim_Dead1)
				break;

			stage.player->set_anim(stage.player, PlayerAnim_Dead2);
			stage.state = StageState_DeadDrop;
			break;
		}
		case StageState_DeadDrop:
		{
			//Scroll camera and tick player
			Stage_ScrollCamera();
			stage.player->tick(stage.player);

			//Enter next state once mic has been dropped
			if (stage.player->animatable.anim == PlayerAnim_Dead3)
				Stage_DeadRetryMusic();
			break;
		}
		case StageState_DeadRetry:
		{
			if (!stage.death_simple)
			{
				//Randomly twitch (legacy scheme only; Death1 loops itself)
				if (stage.player->animatable.anim == PlayerAnim_Dead3)
				{
					if (RandomRange(0, 29) == 0)
						stage.player->set_anim(stage.player, PlayerAnim_Dead4);
					if (RandomRange(0, 29) == 0)
						stage.player->set_anim(stage.player, PlayerAnim_Dead5);
				}
			}

			//Scroll camera and tick player
			Stage_ScrollCamera();
			stage.player->tick(stage.player);
			break;
		}
		case StageState_DeadDecide:
		{
			//Scroll camera and tick player while Death2 confirms the retry
			Stage_ScrollCamera();
			stage.player->tick(stage.player);
			break;
		}
		default:
			break;
	}
}
