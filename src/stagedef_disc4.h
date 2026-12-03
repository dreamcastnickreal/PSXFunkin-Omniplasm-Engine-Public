#ifndef STAGE_SWAP_CHARS_ONLY
#define STAGE_SWAP_CHARS_ONLY   (STAGE_LOAD_PLAYER | STAGE_LOAD_PLAYER2 | STAGE_LOAD_OPPONENT | STAGE_LOAD_OPPONENT2 | STAGE_LOAD_GIRLFRIEND)
#define STAGE_SWAP_STAGE_ONLY   (STAGE_LOAD_STAGE)
#define STAGE_SWAP_ALL          (STAGE_SWAP_CHARS_ONLY | STAGE_SWAP_STAGE_ONLY)
#endif
	{ //StageId_6_1 (Aethos)
		//Characters
		{Char_Marvin_New,    FIXED_DEC(100,1),  FIXED_DEC(100,1), FIXED_DEC(1,1)},
		{NULL},
		{Char_Jerry_New, FIXED_DEC(-160,1),  FIXED_DEC(100,1), FIXED_DEC(1,1)},
		{NULL},
		{Char_Logan_New,     FIXED_DEC(-24,1),  FIXED_DEC(72,1), FIXED_DEC(1,1)},
		
		//Stage background
		Back_Week1_New,

		//Camera Offset (X, Y, Scale)
		FIXED_DEC(0,1), FIXED_DEC(0,1), FIXED_DEC(1,1),
		
		//Song info
		{FIXED_DEC(32,10),FIXED_DEC(32,10),FIXED_DEC(32,10)},
				
		FIXED_DEC(1,1), FIXED_DEC(1,1),   // player_scroll_speed_mult, opponent_scroll_speed_mult
		//Song info
		6, 1,
		XA_Aethos, 0,
		false,
		false,
		false,
		
		StageId_6_2, 0,
		"AETHOS",
	},
	{ //StageId_6_2 (Rotten Smoothie)
		//Characters
		{Char_Apple_New,    FIXED_DEC(170,1),  FIXED_DEC(-50,1), FIXED_DEC(1,1)},
		{NULL},
		{Char_Orange_New, FIXED_DEC(-60,1),  FIXED_DEC(-60,1), FIXED_DEC(1,1)},
		{NULL},
		{NULL},
		
		//Stage background
		Back_Kitchen_New,

		//Camera Offset (X, Y, Scale)
		FIXED_DEC(0,1), FIXED_DEC(0,1), FIXED_DEC(1,1),
		
		//Song info
		{FIXED_DEC(3,1),FIXED_DEC(3,1),FIXED_DEC(3,1)},
				
		FIXED_DEC(1,1), FIXED_DEC(1,1),   // player_scroll_speed_mult, opponent_scroll_speed_mult
		//Song info
		6, 2,
		XA_RottenSmoothie, 2,
		false,
		false,
		false,
		
		StageId_6_3, 0,
		"ROTTENSMOOTH",
	},
	{ //StageId_6_3 (Twiddlefinger)
		//Characters
		{Char_BF_New,    FIXED_DEC(60,1),  FIXED_DEC(100,1), FIXED_DEC(1,1)},
		{NULL},
		{Char_Dad_New, FIXED_DEC(-120,1),  FIXED_DEC(100,1), FIXED_DEC(1,1)},
		{NULL},
		{Char_GF_New,     FIXED_DEC(0,1),  FIXED_DEC(-10,1), FIXED_DEC(1,1)},
		
		//Stage background
		Back_Week1_New,

		//Camera Offset (X, Y, Scale)
		FIXED_DEC(0,1), FIXED_DEC(0,1), FIXED_DEC(1,1),
		
		//Song info
		{FIXED_DEC(31,10),FIXED_DEC(31,10),FIXED_DEC(31,10)},
				
		FIXED_DEC(1,1), FIXED_DEC(1,1),   // player_scroll_speed_mult, opponent_scroll_speed_mult
		//Song info
		6, 3,
		XA_Twiddlefinger, 0,
		false,
		false,
		false,
		
		StageId_6_4, 0,
		"TWIDDLEFING",
	},
	{ //StageId_6_4 (Crimson Awakening)
		//Characters
		{Char_BF_New,    FIXED_DEC(60,1),  FIXED_DEC(100,1), FIXED_DEC(1,1)},
		{NULL},
		{Char_Dad_New, FIXED_DEC(-120,1),  FIXED_DEC(100,1), FIXED_DEC(1,1)},
		{NULL},
		{Char_GF_New,     FIXED_DEC(0,1),  FIXED_DEC(-10,1), FIXED_DEC(1,1)},
		
		//Stage background
		Back_Week1_New,

		//Camera Offset (X, Y, Scale)
		FIXED_DEC(0,1), FIXED_DEC(0,1), FIXED_DEC(1,1),
		
		//Song info
		{FIXED_DEC(29,10),FIXED_DEC(29,10),FIXED_DEC(29,10)},
				
		FIXED_DEC(1,1), FIXED_DEC(1,1),   // player_scroll_speed_mult, opponent_scroll_speed_mult
		//Song info
		6, 4,
		XA_CrimsonAwakening, 2,
		false,
		false,
		false,
		
		StageId_6_5, 0,
		"CRIMSONAWAK",
	},
	{ //StageId_6_5 (Well Done)
		//Characters
		{Char_BF_New,    FIXED_DEC(60,1),  FIXED_DEC(100,1), FIXED_DEC(1,1)},
		{NULL},
		{Char_Dad_New, FIXED_DEC(-120,1),  FIXED_DEC(100,1), FIXED_DEC(1,1)},
		{NULL},
		{Char_GF_New,     FIXED_DEC(0,1),  FIXED_DEC(-10,1), FIXED_DEC(1,1)},
		
		//Stage background
		Back_Week1_New,

		//Camera Offset (X, Y, Scale)
		FIXED_DEC(0,1), FIXED_DEC(0,1), FIXED_DEC(1,1),
		
		//Song info
		{FIXED_DEC(25,10),FIXED_DEC(25,10),FIXED_DEC(25,10)},
				
		FIXED_DEC(1,1), FIXED_DEC(1,1),   // player_scroll_speed_mult, opponent_scroll_speed_mult
		//Song info
		6, 5,
		XA_WellDone, 0,
		false,
		false,
		false,
		
		StageId_6_6, 0,
		"WELLDONE",
	},
	{ //StageId_6_6 (Hate Boner)
		//Characters
		{Char_BF_New,    FIXED_DEC(60,1),  FIXED_DEC(100,1), FIXED_DEC(1,1)},
		{NULL},
		{Char_Dad_New, FIXED_DEC(-120,1),  FIXED_DEC(100,1), FIXED_DEC(1,1)},
		{NULL},
		{Char_GF_New,     FIXED_DEC(0,1),  FIXED_DEC(-10,1), FIXED_DEC(1,1)},
		
		//Stage background
		Back_Week1_New,

		//Camera Offset (X, Y, Scale)
		FIXED_DEC(0,1), FIXED_DEC(0,1), FIXED_DEC(1,1),
		
		//Song info
		{FIXED_DEC(28,10),FIXED_DEC(28,10),FIXED_DEC(28,10)},
				
		FIXED_DEC(1,1), FIXED_DEC(1,1),   // player_scroll_speed_mult, opponent_scroll_speed_mult
		//Song info
		6, 6,
		XA_HateBoner, 2,
		false,
		false,
		false,
		
		StageId_6_6, 0,
		"HATEBONER",
	},