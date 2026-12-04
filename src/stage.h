/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#ifndef PSXF_GUARD_STAGE_H
#define PSXF_GUARD_STAGE_H

#include "io.h"
#include "gfx.h"
#include "pad.h"

#include "fixed.h"
#include "character.h"
#include "player.h"
#include "object.h"
#include "font.h"
#include "event.h"
#include "events.h"
#include "debug.h"
#include "tween.h"

//Stage constants
#define INPUT_LEFT  (PAD_LEFT  | PAD_SQUARE | PAD_L2)
#define INPUT_DOWN  (PAD_DOWN  | PAD_CROSS | PAD_L1)
#define INPUT_UP    (PAD_UP    | PAD_TRIANGLE | PAD_R1)
#define INPUT_RIGHT (PAD_RIGHT | PAD_CIRCLE | PAD_R2)

#define INPUT_LEFT5K  (PAD_LEFT  | PAD_SQUARE)
#define INPUT_DOWN5K  (PAD_DOWN  | PAD_CROSS)
#define INPUT_MIDDLE (PAD_L1 | PAD_L2 | PAD_R1 | PAD_R2)
#define INPUT_UP5K    (PAD_UP    | PAD_TRIANGLE)
#define INPUT_RIGHT5K (PAD_RIGHT | PAD_CIRCLE)

#define INPUT_MIDDLE7K (PAD_RIGHT  | PAD_SQUARE)

#define STAGE_FLAG_JUST_STEP     (1 << 0) //Song just stepped this frame
#define STAGE_FLAG_VOCAL_ACTIVE  (1 << 1) //Song's vocal track is currently active
#define STAGE_FLAG_SCORE_REFRESH (1 << 2) //Score text should be refreshed

#define STAGE_LOAD_PLAYER     (1 << 0) //Reload player character
#define STAGE_LOAD_PLAYER2    (1 << 1) //Reload player 2 character
#define STAGE_LOAD_OPPONENT   (1 << 2) //Reload opponent character
#define STAGE_LOAD_OPPONENT2  (1 << 3) //Reload opponent 2 character
#define STAGE_LOAD_GIRLFRIEND (1 << 4) //Reload girlfriend character
#define STAGE_LOAD_STAGE      (1 << 5) //Reload stage
#define STAGE_LOAD_FLAG       (1 << 7)

//Stage enums
typedef enum
{
	StageId_1_1, //Bopeebo
	StageId_1_2, //Fresh
	StageId_1_3, //Dadbattle
	StageId_1_4, //Tutorial
	
	StageId_2_1, //Spookeez
	StageId_2_2, //South
	StageId_2_3, //Monster
	
	StageId_3_1, //Pico
	StageId_3_2, //Philly
	StageId_3_3, //Blammed

	StageId_4_1, //Where Are You
	StageId_4_2, //Eruption
	StageId_4_3, //Kaio-Ken
	StageId_4_4, //Ferocious
	StageId_4_5, //Monochrome
	StageId_4_6, //Triple Trouble
	StageId_4_7, //Unbeatable
	StageId_4_8, //All Stars
	StageId_4_9, //Ticking
	StageId_4_10, //Cuberoot
	
	StageId_5_1, //Applecore
	StageId_5_2, //Frustration
	StageId_5_3, //Song342
	
	StageId_6_1, //Aethos
	StageId_6_2, //Rotten Smoothie
	StageId_6_3, //Twiddlefinger
	StageId_6_4, //Crimson Awakening
	StageId_6_5, //Well Done
	StageId_6_6, //Hate Boner
	
	StageId_Temp, //Placeholder For Stuff
	
	StageId_Max
} StageId;


typedef enum
{
	StageDiff_Easy,
	StageDiff_Normal,
	StageDiff_Hard,

	StageDiff_Max
} StageDiff;

typedef enum
{
	StageMode_Normal,
	StageMode_2P,
	StageMode_Swap,
	StageMode_Net1,
	StageMode_Net2,
} StageMode;

typedef enum
{
	StageTrans_Menu,
	StageTrans_NextSong,
	StageTrans_Reload,
} StageTrans;

//Stage background
typedef struct StageBack
{
	//Stage background functions
	void (*draw_hud)(struct StageBack*);
	void (*draw_fg)(struct StageBack*);
	void (*draw_md)(struct StageBack*);
	void (*draw_bg)(struct StageBack*);
	void (*free)(struct StageBack*);
} StageBack;

//Stage definitions
typedef struct
{
	//Characters
	struct
	{
		Character* (*new)(fixed_t x, fixed_t y, fixed_t scale);
		fixed_t x, y, scale;
	} pchar, pchar2, ochar, ochar2, gchar;

	//Stage background
	StageBack* (*back)(void);
	
	//Camera Offsets
	fixed_t offset_x, offset_y, offset_zoom;
	
	//Song info
	fixed_t speed[3];
	// Per-side scroll speed multipliers (set in stagedef_discX.h).
	// 0 = use default FIXED_DEC(1,1). Apply after speed[] in each entry.
	fixed_t player_scroll_speed_mult;   // multiplier for player notes
	fixed_t opponent_scroll_speed_mult; // multiplier for opponent notes
	
	u8 week, week_song;
	u8 music_track, music_channel;
	boolean tim;
	boolean has_note_types;
	boolean hasModchart;
	
	StageId next_stage;
	u8 next_load;

	// Lowercase filesystem-safe song directory/name used by CHART and
	// MODCHART assets. The numeric week/week_song fields remain for legacy
	// assets and gameplay progression.
	const char *song_name;
} StageDef;

//Stage state
#define SECTION_FLAG_OPPFOCUS   (1ULL << 15) //Focus on opponent
#define SECTION_FLAG_GFFOCUS    (1ULL << 16) //Focus on girlfriend
#define SECTION_FLAG_P1FOCUS    (1ULL << 17) //Focus on player1
#define SECTION_FLAG_P2FOCUS    (1ULL << 18) //Focus on player2
#define SECTION_FLAG_OPP2FOCUS  (1ULL << 19) //Focus on opponent2
#define SECTION_FLAG_BPM_MASK 0x7FFF //1/24

typedef struct
{
	u64 end; //1/12 steps (was u16)
	u32 flag;
} Section;

#define NOTE_FLAG_SUSTAIN     (1 << 4) //Note is a sustain note
#define NOTE_FLAG_SUSTAIN_END (1 << 5) //Is either end of sustain
#define NOTE_FLAG_ALT_ANIM    (1 << 6) //Note plays alt animation
#define NOTE_FLAG_MINE        (1 << 7) //Note is a mine
#define NOTE_FLAG_DANGER      (1 << 8) //Note is a danger
#define NOTE_FLAG_STATIC      (1 << 9) //Note is a static
#define NOTE_FLAG_PHANTOM     (1 << 10) //Note is a phantom
#define NOTE_FLAG_POLICE      (1 << 11) //Note is a police
#define NOTE_FLAG_MAGIC       (1 << 12) //Note is a magic
#define NOTE_FLAG_HIT         (1 << 13) //Note has been hit
#define NOTE_FLAG_SLAM        (1 << 14) //Note is a slam
#define NOTE_FLAG_HALF        (1 << 15) //Note is a half slam
#define NOTE_FLAG_ASBUD       (1 << 16) //Note makes all characters (lg, w4r, y0sh) sing together
#define NOTE_FLAG_YOSHI       (1 << 17) //Note makes y0sh sing solo
#define NOTE_FLAG_GFSING      (1 << 18) //Note makes w4r sing solo, also works with mmgf
#define NOTE_FLAG_GFDUO       (1 << 19) //Note makes gf duet sing with player/opponent
#define NOTE_FLAG_NOANIM      (1 << 20) //Note doesn't play sing animation
#define NOTE_FLAG_ALTCHART    (1u << 31) //Display-only alternate-chart note
#define NOTE_FLAG_ALT_BG      (1u << 30) //Alternate note renders behind HUD
#define NOTE_FLAG_ALT_OPP2    (1u << 29) //Alternate note animates opponent2
#define NOTE_FLAG_ALT_P2      (1u << 28) //Alternate note animates player2

typedef struct
{
	u64 pos; //1/12 steps (was u16)
	u32 type;
	u16 is_opponent;
} Note;

typedef struct
{
	Character *character;
	
	fixed_t arrow_hitan[9]; //Arrow hit animation for presses

	s16 health;
	u32 combo;
	
	boolean refresh_score;
	int score, max_score;
	char score_text[30];

	boolean refresh_miss;
	s32 miss;
	char miss_text[13];
	
	boolean refresh_accuracy;
	s32 min_accuracy;
	s32 accuracy;
	s32 max_accuracy;
	char accuracy_text[21];

	char rank[13];
	
	u16 pad_held, pad_press;
	u8 last_hit_type;
	u8 last_hit_lane;
	fixed_t last_hit_timer;
	
	//player prefs for boolean back logic
	boolean visible, hud;
} PlayerState;

typedef struct
{
	DISPENV disp[2];
	DRAWENV draw[2];
	//Stage settings
	int pause_state;
	struct
	{
		s32 mode;
		boolean ghost, downscroll, middlescroll, expsync, debug, songtimer, botplay, flash;
		boolean icon_bounce;
		int savescore[StageId_Max][StageDiff_Max];
	}prefs;	
	u32 offset;

	fixed_t pause_scroll;
	u8 pause_select;
	boolean paused;

	//HUD textures
	u8 hitstatic;
	Gfx_Tex tex_note, tex_note_blue, tex_type, tex_type2, tex_hud0, tex_hud1, tex_hude, tex_static, tex_strscr, tex_unown;
	//font
	FontData font_cdr, font_bold, font_arial;
	
	//Stage data
	const StageDef *stage_def;
	StageId stage_id;
	StageDiff stage_diff;
	// Original song info for reliable restarts (unchanged by mid-song swaps)
	StageId original_stage_id;
	StageDiff original_stage_diff;
	boolean original_story;
	// Active music/flow state (persists across mid-game swaps)
	u8 music_disc_active;      // 1, 2, 3, or 4 (disc index)
	u16 music_track_active;    // track enum value for current song
	u8 music_channel_active;   // XA channel for current song
	StageId next_stage_active; // story progression target from original def
	u8 next_load_active;       // flags for partial reload on next
	
	IO_Data chart_data;
	Section *sections;
	Note *notes;
	ChartEvent* events;
	ChartEvent* events_end;
	size_t num_notes;
	u16 keys;
	u16 max_keys;
	u16 lanes;

	IO_Data event_chart_data;
	Section *event_sections;
	Note *event_notes;
	ChartEvent* event_events;
	ChartEvent* event_events_end;
	
	fixed_t speed, ogspeed;
	fixed_t player_scroll_speed_mult;   // per-side scroll speed multiplier (default 1.0)
	fixed_t opponent_scroll_speed_mult; // per-side scroll speed multiplier (default 1.0)
	fixed_t step_crochet, step_time;
	fixed_t early_safe, late_safe, early_sus_safe, late_sus_safe;
	fixed_t flash, flashspd;
	
	boolean movie_is_playing;
	boolean movie_paused;

	fixed_t movie_pos;
	fixed_t audio_last_pos_before_movie;
	fixed_t audio_start_pos;

	//STR Lbas
	CdlFILE str_grace_lba;
	boolean str_cleanup_notes;
	CdlFILE str_alt_miss_lba;
	boolean has_alt_miss;
	boolean alt_miss_active;
	u32 alt_miss_start_step;
	CdlFILE str_asintro_lba;
	CdlFILE str_act4_lba;
	boolean has_asintro;
	boolean has_act4;

	//if stage have intro or no
	boolean intro;
	
	//Stage state
	boolean story;
	u8 flag;
	StageTrans trans;
	
	struct
	{
		// Specs
		boolean force;
		fixed_t speed;
		
		// Positions
		fixed_t x, y, zoom, bzoom, angle, hudangle;
		
		struct
		{
			fixed_t x, y, zoom;
		} offset;
		
		// Targets
		fixed_t tx, ty, tz;
		s16 ta, hudta;
	} camera;
	fixed_t bump, sbump;
	
	// Icon bounce state (per-icon scale and angle tweens)
	struct
	{
		Tween scale_x, scale_y;  // Per-icon scale tweens
		fixed_t angle;           // Current icon angle
		Tween angle_tween;       // Angle tween back to 0
	} icon_bounce[2];
	
	StageBack *back;
	
	Character *player;
	Character *player2;
	Character *opponent;
	Character *opponent2;
	Character *gf;
	
	Section *cur_section; //Current section
	Note *cur_note; //First visible and hittable note, used for drawing and hit detection
	ChartEvent* cur_event; //Current event
	
	// For event.json
	Section *event_cur_section; //Current section
	Note *event_cur_note; //First visible and hittable note, used for drawing and hit detection
	ChartEvent* event_cur_event; //Current event

	fixed_t note_scroll, song_time, interp_time, interp_ms, interp_speed;

	struct
	{
		int* x;
		int* y;
		int target_y[18];
		int visual_x[18];
		int visual_y[18];
		boolean visual_ready;
		u16 size;
	} note;
	
	u16 last_bpm;

	u64 timerlength, timermin, timersec, timepassed;
	
	fixed_t time_base;
	u64 step_base;
	Section *section_base;

	// Grace period after swaps to avoid false misses
	u8 swap_grace_frames;
	
	// Scroll freeze (Mult SV event)
	fixed_t scroll_freeze_until; // song_time at which freeze ends (0 = not frozen)
	
	// Maxima action (from chart events)
	u8 maxima_action; // 0 = no pending action
	
	s16 noteshakex;
	s16 noteshakey;

	s64 song_step;
	s64 song_beat;

	boolean freecam;
	boolean bluenotes;
	boolean bluenotes_ready;
	boolean bluemode;
	
	u8 gf_speed; //Typically 4 steps, changes in Fresh
	
	PlayerState player_state[2];
	int max_score;
	
	enum
	{
		StageState_Play, //Game is playing as normal
		StageState_Dead,       //Start BREAK animation and reading extra data from CD
		StageState_DeadLoad,   //Wait for said data to be read
		StageState_DeadDrop,   //Mic drop
		StageState_DeadRetry,  //Retry prompt
		StageState_DeadDecide, //Decided
	} state;
	
	//Simple death scheme (Death0 -> Death1 loop -> Death2 confirm),
	//latched from the dying player character's death_simple bool
	boolean death_simple;
	
	u8 note_swap;
	
	//Object lists
	ObjectList objlist_splash, objlist_fg, objlist_bg;
	
	//Animations
	u16 startscreen;
} Stage;

extern Stage stage;

//Stage drawing functions
void Stage_DrawRect(const RECT_FIXED *dst, fixed_t zoom, fixed_t scale, u8 cr, u8 cg, u8 cb);
void Stage_BlendRect(const RECT_FIXED *dst, fixed_t zoom, fixed_t scale, u8 cr, u8 cg, u8 cb, int mode);
void Stage_DrawTexRotateCol(Gfx_Tex *tex, const RECT *src, const RECT_FIXED *dst, u8 angle, fixed_t hx, fixed_t hy, u8 r, u8 g, u8 b, fixed_t zoom, fixed_t scale, fixed_t rotation);
void Stage_DrawTexRotate(Gfx_Tex *tex, const RECT *src, const RECT_FIXED *dst, u8 angle, fixed_t hx, fixed_t hy, fixed_t zoom, fixed_t scale, fixed_t rotation);
void Stage_DrawTexCol(Gfx_Tex *tex, const RECT *src, const RECT_FIXED *dst, fixed_t zoom, fixed_t scale, fixed_t rotation, u8 r, u8 g, u8 b);
void Stage_DrawTexColOpacity(Gfx_Tex *tex, const RECT *src, const RECT_FIXED *dst, fixed_t zoom, fixed_t scale, fixed_t rotation, u8 r, u8 g, u8 b, u8 opacity);
void Stage_DrawTexCol_FlipX(Gfx_Tex *tex, const RECT *src, const RECT_FIXED *dst, fixed_t zoom, fixed_t scale, fixed_t rotation, u8 r, u8 g, u8 b);
void Stage_DrawTex(Gfx_Tex *tex, const RECT *src, const RECT_FIXED *dst, fixed_t zoom, fixed_t scale, fixed_t rotation);
void Stage_DrawTexOpacity(Gfx_Tex *tex, const RECT *src, const RECT_FIXED *dst, fixed_t zoom, fixed_t scale, fixed_t rotation, u8 opacity);
void Stage_DrawTex_FlipX(Gfx_Tex *tex, const RECT *src, const RECT_FIXED *dst, fixed_t zoom, fixed_t scale, fixed_t rotation);
void Stage_DrawTexArbCol(Gfx_Tex *tex, const RECT *src, const POINT_FIXED *p0, const POINT_FIXED *p1, const POINT_FIXED *p2, const POINT_FIXED *p3, u8 r, u8 g, u8 b, fixed_t zoom, fixed_t scale, fixed_t rotation);
void Stage_DrawTexArb(Gfx_Tex *tex, const RECT *src, const POINT_FIXED *p0, const POINT_FIXED *p1, const POINT_FIXED *p2, const POINT_FIXED *p3, fixed_t zoom, fixed_t scale, fixed_t rotation);
void Stage_BlendTexArbCol(Gfx_Tex *tex, const RECT *src, const POINT_FIXED *p0, const POINT_FIXED *p1, const POINT_FIXED *p2, const POINT_FIXED *p3, fixed_t zoom, fixed_t scale, fixed_t rotation, u8 r, u8 g, u8 b, u8 mode);
void Stage_BlendTexArb(Gfx_Tex *tex, const RECT *src, const POINT_FIXED *p0, const POINT_FIXED *p1, const POINT_FIXED *p2, const POINT_FIXED *p3, fixed_t zoom, fixed_t scale, fixed_t rotation, u8 mode);
void Stage_BlendTex(Gfx_Tex *tex, const RECT *src, const RECT_FIXED *dst, fixed_t zoom, fixed_t scale, fixed_t rotation, u8 mode);
void Stage_BlendTexV2(Gfx_Tex *tex, const RECT *src, const RECT_FIXED *dst, fixed_t zoom, fixed_t scale, u8 mode, u8 opacity);
void Stage_BlendTexColOpacity(Gfx_Tex *tex, const RECT *src, const RECT_FIXED *dst, fixed_t zoom, fixed_t scale, fixed_t rotation, u8 r, u8 g, u8 b, u8 mode, u8 opacity);
void Stage_BlendTexCol(Gfx_Tex *tex, const RECT *src, const RECT_FIXED *dst, fixed_t zoom, fixed_t scale, fixed_t rotation, u8 r, u8 g, u8 b, u8 mode);
void Stage_SetDrawClipped(boolean enabled);


//Stage functions
void Stage_Load(StageId id, StageDiff difficulty, boolean story);
void Stage_Unload();
void Stage_Tick();
void Stage_ClearPassedMovieNotes(void);

// Mid-game swap API (does not reload chart or music)
// Queue a swap to a specific `StageId` with selected load flags (STAGE_LOAD_*)
void Stage_RequestSwapTo(StageId target, u8 load_flags);
// Queue an asset-only swap using another StageDef without changing the current StageId or XA playback
void Stage_RequestSceneSwapTo(StageId target, u8 load_flags);
// Queue a swap using current `stage.stage_def->next_stage` and `next_load`
void Stage_RequestNextLoadSwap(void);
// Queue a single-character hot-swap (freed/created at next safe frame via IO batching)
void Stage_QueueCharacterSwap(u8 slot, Character *new_char);
// Queue a stage background hot-swap (freed/created at next safe frame via IO batching)
void Stage_QueueBackSwap(StageBack *new_back);
// Immediately swap a character in the given slot (call within IO_BeginAssetBatch/EndAssetBatch)
void Stage_HotSwapCharacter(u8 slot, Character *new_char);
// Stage background string-name lookup (e.g. "week1", "week3", "kitchen")
StageBack* StageBackMap_GetByName(const char *name);
void Stage_SetBGNoteOffset(u8 player_index, fixed_t x, fixed_t y);
void Stage_SetUniversalBackOffset(fixed_t x, fixed_t y);
void Stage_BlendTexCol_FlipY(Gfx_Tex *tex, const RECT *src, const RECT_FIXED *dst, fixed_t zoom, fixed_t scale, fixed_t rotation, u8 r, u8 g, u8 b, u8 mode);
void Stage_DrawTexAll(Gfx_Tex *tex, const RECT *src, const RECT_FIXED *dst, fixed_t zoom, fixed_t scale, fixed_t rotation, u8 angle, u8 r, u8 g, u8 b, u8 alpha, boolean flip_x, boolean flip_y, boolean clipped, fixed_t skewX, fixed_t skewY);
void Stage_DrawBlendTexAll(Gfx_Tex *tex, const RECT *src, const RECT_FIXED *dst, fixed_t zoom, fixed_t scale, fixed_t rotation, u8 angle, u8 r, u8 g, u8 b, u8 alpha, boolean flip_x, boolean flip_y, boolean clipped, u8 mode, fixed_t skewX, fixed_t skewY);

#endif
