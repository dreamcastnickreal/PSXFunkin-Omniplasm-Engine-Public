#ifndef STAGE_SWAP_CHARS_ONLY
#define STAGE_SWAP_CHARS_ONLY   (STAGE_LOAD_PLAYER | STAGE_LOAD_PLAYER2 | STAGE_LOAD_OPPONENT | STAGE_LOAD_OPPONENT2 | STAGE_LOAD_GIRLFRIEND)
#define STAGE_SWAP_STAGE_ONLY   (STAGE_LOAD_STAGE)
#define STAGE_SWAP_ALL          (STAGE_SWAP_CHARS_ONLY | STAGE_SWAP_STAGE_ONLY)
#endif
	{ //StageId_1_1 (Bopeebo)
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
		{FIXED_DEC(1,1),FIXED_DEC(1,1),FIXED_DEC(13,10)},
		FIXED_DEC(1,1), FIXED_DEC(1,1),   // player_scroll_speed_mult, opponent_scroll_speed_mult
		1, 1,
		XA_Bopeebo, 0,
		false,
		false,
		false,
		
		StageId_1_2, 0,
		"BOPEEBO",
	},
	{ //StageId_1_2 (Fresh)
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
		{FIXED_DEC(1,1),FIXED_DEC(13,10),FIXED_DEC(18,10)},
		FIXED_DEC(1,1), FIXED_DEC(1,1),   // player_scroll_speed_mult, opponent_scroll_speed_mult
		1, 2,
		XA_Fresh, 2,
		false,
		false,
		false,
		
		StageId_1_3, 0,
		"FRESH",
	},
	{ //StageId_1_3 (Dadbattle)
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
		{FIXED_DEC(13,10),FIXED_DEC(15,10),FIXED_DEC(23,10)},
		FIXED_DEC(1,1), FIXED_DEC(1,1),   // player_scroll_speed_mult, opponent_scroll_speed_mult
		1, 3,
		XA_Dadbattle, 0,
		false,
		false,
		false,
		
		StageId_1_3, 0,
		"DADBATTLE",
	},
	{ //StageId_1_4 (Tutorial)
		//Characters
		{Char_BF_New, FIXED_DEC(60,1),  FIXED_DEC(100,1), FIXED_DEC(1,1)},
		{NULL},
		{Char_GF_New,  FIXED_DEC(0,1),  FIXED_DEC(-15,1), FIXED_DEC(1,1)},
		{NULL},
		{NULL},
		
		//Stage background
		Back_Week1_New,

		//Camera Offset (X, Y, Scale)
		FIXED_DEC(0,1), FIXED_DEC(0,1), FIXED_DEC(1,1),
		
		//Song info
		{FIXED_DEC(1,1),FIXED_DEC(1,1),FIXED_DEC(1,1)},
		FIXED_DEC(1,1), FIXED_DEC(1,1),   // player_scroll_speed_mult, opponent_scroll_speed_mult
		1, 4,
		XA_Tutorial, 2,
		false,
		false,
		false,
		
		StageId_1_4, 0,
		"TUTORIAL",
	},
	
	{ //StageId_2_1 (Spookeez)
		//Characters
		{Char_BF_New,      FIXED_DEC(56,1),   FIXED_DEC(85,1), FIXED_DEC(1,1)},
		{NULL},
		{Char_Spook_New,  FIXED_DEC(-90,1),   FIXED_DEC(85,1), FIXED_DEC(1,1)},
		{NULL},
		{Char_GF_New,       FIXED_DEC(0,1),  FIXED_DEC(-15,1), FIXED_DEC(1,1)},
		
		//Stage background
		Back_Week2_New,
		
		//Camera Offset (X, Y, Scale)
		FIXED_DEC(0,1), FIXED_DEC(0,1), FIXED_DEC(1,1),
		
		//Song info
		{FIXED_DEC(1,1),FIXED_DEC(17,10),FIXED_DEC(24,10)},
		FIXED_DEC(1,1), FIXED_DEC(1,1),   // player_scroll_speed_mult, opponent_scroll_speed_mult
		2, 1,
		XA_Spookeez, 0,
		false,
		false,
		false,
		
		StageId_2_2, 0,
		"SPOOKEEZ",
	},
	{ //StageId_2_2 (South)
		//Characters
		{Char_BF_New,      FIXED_DEC(56,1),   FIXED_DEC(85,1), FIXED_DEC(1,1)},
		{NULL},
		{Char_Spook_New,  FIXED_DEC(-90,1),   FIXED_DEC(85,1), FIXED_DEC(1,1)},
		{NULL},
		{Char_GF_New,       FIXED_DEC(0,1),  FIXED_DEC(-15,1), FIXED_DEC(1,1)},
		
		//Stage background
		Back_Week2_New,
		
		//Camera Offset (X, Y, Scale)
		FIXED_DEC(0,1), FIXED_DEC(0,1), FIXED_DEC(1,1),
		
		//Song info
		{FIXED_DEC(11,10),FIXED_DEC(15,10),FIXED_DEC(22,10)},
		FIXED_DEC(1,1), FIXED_DEC(1,1),   // player_scroll_speed_mult, opponent_scroll_speed_mult
		2, 2,
		XA_South, 2,
		false,
		false,
		false,
		
		StageId_2_3, 0,
		"SOUTH",
	},
	{ //StageId_2_3 (Monster)
		//Characters
		{Char_BF_New,      FIXED_DEC(56,1),   FIXED_DEC(85,1), FIXED_DEC(1,1)},
		{NULL},
		{Char_Monster_New,  FIXED_DEC(-90,1),   FIXED_DEC(85,1), FIXED_DEC(1,1)},
		{NULL},
		{Char_GF_New,       FIXED_DEC(0,1),  FIXED_DEC(-15,1), FIXED_DEC(1,1)},
		
		//Stage background
		Back_Week2_New,
		
		//Camera Offset (X, Y, Scale)
		FIXED_DEC(0,1), FIXED_DEC(0,1), FIXED_DEC(1,1),
		
		//Song info
		{FIXED_DEC(13,10),FIXED_DEC(13,10),FIXED_DEC(16,10)},
		FIXED_DEC(1,1), FIXED_DEC(1,1),   // player_scroll_speed_mult, opponent_scroll_speed_mult
		2, 3,
		XA_Monster, 0,
		false,
		false,
		false,
		
		StageId_2_3, 0,
		"MONSTER",
	},
	
	{ //StageId_3_1 (Pico)
		//Characters
		{Char_BF_New,     FIXED_DEC(56,1),   FIXED_DEC(85,1), FIXED_DEC(1,1)},
		{NULL},
		{Char_Pico_New, FIXED_DEC(-105,1),   FIXED_DEC(85,1), FIXED_DEC(1,1)},
		{NULL},
		{Char_GF_New,      FIXED_DEC(0,1),  FIXED_DEC(-15,1), FIXED_DEC(1,1)},
		
		//Stage background
		Back_Week3_New,
		
		//Camera Offset (X, Y, Scale)
		FIXED_DEC(0,1), FIXED_DEC(0,1), FIXED_DEC(1,1),
		
		//Song info
		{FIXED_DEC(12,10),FIXED_DEC(14,10),FIXED_DEC(16,10)},
		FIXED_DEC(1,1), FIXED_DEC(1,1),   // player_scroll_speed_mult, opponent_scroll_speed_mult
		3, 1,
		XA_Pico, 0,
		false,
		false,
		false,
		
		StageId_3_2, 0,
		"PICO",
	},
	{ //StageId_3_2 (Philly)
		//Characters
		{Char_BF_New,     FIXED_DEC(56,1),   FIXED_DEC(85,1), FIXED_DEC(1,1)},
		{NULL},
		{Char_Pico_New, FIXED_DEC(-105,1),   FIXED_DEC(85,1), FIXED_DEC(1,1)},
		{NULL},
		{Char_GF_New,      FIXED_DEC(0,1),  FIXED_DEC(-15,1), FIXED_DEC(1,1)},
		
		//Stage background
		Back_Week3_New,
		
		//Camera Offset (X, Y, Scale)
		FIXED_DEC(0,1), FIXED_DEC(0,1), FIXED_DEC(1,1),
		
		//Song info
		{FIXED_DEC(12,10),FIXED_DEC(15,10),FIXED_DEC(23,10)},
		FIXED_DEC(1,1), FIXED_DEC(1,1),   // player_scroll_speed_mult, opponent_scroll_speed_mult
		3, 2,
		XA_Philly, 2,
		false,
		false,
		false,
		
		StageId_3_3, 0,
		"PHILLY",
	},
	{ //StageId_3_3 (Blammed)
		//Characters
		{Char_BF_New,     FIXED_DEC(56,1),   FIXED_DEC(85,1), FIXED_DEC(1,1)},
		{NULL},
		{Char_Pico_New, FIXED_DEC(-105,1),   FIXED_DEC(85,1), FIXED_DEC(1,1)},
		{NULL},
		{Char_GF_New,      FIXED_DEC(0,1),  FIXED_DEC(-15,1), FIXED_DEC(1,1)},
		
		//Stage background
		Back_Week3_New,
		
		//Camera Offset (X, Y, Scale)
		FIXED_DEC(0,1), FIXED_DEC(0,1), FIXED_DEC(1,1),
		
		//Song info
		{FIXED_DEC(13,10),FIXED_DEC(16,10),FIXED_DEC(18,10)},
		FIXED_DEC(1,1), FIXED_DEC(1,1),   // player_scroll_speed_mult, opponent_scroll_speed_mult
		3, 3,
		XA_Blammed, 0,
		false,
		false,
		false,
		
		StageId_3_3, 0,
		"BLAMMED",
	},