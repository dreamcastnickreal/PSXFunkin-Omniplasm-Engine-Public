#ifndef STAGE_SWAP_CHARS_ONLY
#define STAGE_SWAP_CHARS_ONLY   (STAGE_LOAD_PLAYER | STAGE_LOAD_PLAYER2 | STAGE_LOAD_OPPONENT | STAGE_LOAD_OPPONENT2 | STAGE_LOAD_GIRLFRIEND)
#define STAGE_SWAP_STAGE_ONLY   (STAGE_LOAD_STAGE)
#define STAGE_SWAP_ALL          (STAGE_SWAP_CHARS_ONLY | STAGE_SWAP_STAGE_ONLY)
#endif
	{ //StageId_5_1 (Applecore)
		//Characters
		{Char_GABF_New,    FIXED_DEC(60,1),  FIXED_DEC(100,1), FIXED_DEC(1,1)},
		{NULL},
		{Char_Dad_New, FIXED_DEC(-120,1),  FIXED_DEC(100,1), FIXED_DEC(1,1)},
		{NULL},
		{Char_GF_New,     FIXED_DEC(0,1),  FIXED_DEC(-10,1), FIXED_DEC(1,1)},
		
		//Stage background
		Back_Dummy_New,

		//Camera Offset (X, Y, Scale)
		FIXED_DEC(0,1), FIXED_DEC(0,1), FIXED_DEC(1,1),

		//Song info
		{FIXED_DEC(35,10),FIXED_DEC(35,10),FIXED_DEC(35,10)},

		FIXED_DEC(1,1), FIXED_DEC(1,1),   // player_scroll_speed_mult, opponent_scroll_speed_mult
		//Song info
		5, 1,
		XA_Applecore, 0,
		false,
		false,
		true,

		StageId_5_1, 0,
		"APLCRE",
	},
	{ //StageId_5_2 (Frustration)
		//Characters
		{Char_GABF_New,    FIXED_DEC(60,1),  FIXED_DEC(100,1), FIXED_DEC(1,1)},
		{NULL},
		{Char_Dad_New, FIXED_DEC(-120,1),  FIXED_DEC(100,1), FIXED_DEC(1,1)},
		{NULL},
		{Char_GF_New,     FIXED_DEC(0,1),  FIXED_DEC(-10,1), FIXED_DEC(1,1)},
		
		//Stage background
		Back_Dummy_New,

		//Camera Offset (X, Y, Scale)
		FIXED_DEC(0,1), FIXED_DEC(0,1), FIXED_DEC(1,1),

		//Song info
		{FIXED_DEC(28,10),FIXED_DEC(28,10),FIXED_DEC(28,10)},

		FIXED_DEC(1,1), FIXED_DEC(1,1),   // player_scroll_speed_mult, opponent_scroll_speed_mult
		//Song info
		5, 2,
		XA_Frustration, 2,
		false,
		false,
		true,

		StageId_5_2, 0,
		"FRUST",
	},
	{ //StageId_5_3 (Song342)
		//Characters
		{Char_BF_New,    FIXED_DEC(60,1),  FIXED_DEC(100,1), FIXED_DEC(1,1)},
		{NULL},
		{Char_Javier_New, FIXED_DEC(-160,1),  FIXED_DEC(100,1), FIXED_DEC(1,1)},
		{NULL},
		{Char_GF_New,     FIXED_DEC(0,1),  FIXED_DEC(-10,1), FIXED_DEC(1,1)},
		
		//Stage background
		Back_Hill_New,

		//Camera Offset (X, Y, Scale)
		FIXED_DEC(0,1), FIXED_DEC(0,1), FIXED_DEC(1,1),

		//Song info
		{FIXED_DEC(28,10),FIXED_DEC(28,10),FIXED_DEC(28,10)},

		FIXED_DEC(1,1), FIXED_DEC(2,1),   // player_scroll_speed_mult, opponent_scroll_speed_mult
		//Song info
		5, 3,
		XA_Song342, 0,
		true,
		false,
		false,

		StageId_5_3, 0,
		"SONG342",
	},
