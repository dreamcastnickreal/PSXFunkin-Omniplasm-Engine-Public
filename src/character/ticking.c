/*
   This Source Code Form is subject to the terms of the Mozilla Public
   License, v. 2.0. If a copy of the MPL was not distributed with this
   file, You can obtain one at http://mozilla.org/MPL/2.0/.
 */

#include "ticking.h"


#include "../mem.h"
#include "../archive.h"
#include "../stage.h"
#include "../main.h"

enum
{
	Ticking_ArcMain_ticking0,
	Ticking_ArcMain_ticking1,
	Ticking_ArcMain_ticking2,
	Ticking_ArcMain_ticking3,
	Ticking_ArcMain_ticking4,
	Ticking_ArcMain_ticking5,
	Ticking_ArcMain_ticking6,
	Ticking_ArcMain_ticking7,
	Ticking_ArcMain_ticking8,
	Ticking_ArcMain_ticking9,
	Ticking_ArcMain_tickin10,
	Ticking_ArcMain_tickin11,
	Ticking_ArcMain_tickin12,
	Ticking_ArcMain_tickin13,
	Ticking_ArcMain_tickin14,
	Ticking_ArcMain_tickin15,
	Ticking_ArcMain_tickin16,
	Ticking_ArcMain_tickin17,
	Ticking_ArcMain_tickin18,
	Ticking_ArcMain_tickin19,
	Ticking_ArcMain_tickin20,
	Ticking_ArcMain_tickin21,
	Ticking_ArcMain_tickin22,
	Ticking_ArcMain_tickin23,
	Ticking_ArcMain_tickin24,
	Ticking_ArcMain_tickin25,
	Ticking_ArcMain_tickin26,
	Ticking_ArcMain_tickin27,
	Ticking_ArcMain_tickin28,
	Ticking_ArcMain_tickin29,
	Ticking_ArcMain_tickin30,
	Ticking_ArcMain_tickin31,
	Ticking_ArcMain_tickin32,
	Ticking_ArcMain_tickin33,
	Ticking_ArcMain_tickin34,
	Ticking_ArcMain_tickin35,
	Ticking_ArcMain_tickin36,
	Ticking_ArcMain_tickin37,
	Ticking_ArcMain_tickin38,
	Ticking_ArcMain_tickin39,

	Ticking_Arc_Max,
};


typedef struct
{
	//Character base structure
	Character character;
	
	//Render data and state
	IO_Data arc_main;
	IO_Data arc_ptr[Ticking_Arc_Max];

	Gfx_Tex tex;
	u8 frame, tex_id;
	
	boolean play_full; //true = let sing/miss poses play to end instead of cutting via sing_end timer
} Char_Ticking;


static const u16 char_ticking_icons[2][4] = {
	{72,0,36,36},
	{108,0,36,36}
};

//Animated health icons: 1 normal frame, 40 dying frames at 24fps
//(speed 1 = 1 animf_count tick per icon frame; animf_count runs at 24Hz).
//Dying slots currently reuse the static dying rect as a placeholder —
//replace individual rows with real hud1.tim rects as needed.
static const u16 char_ticking_icon_normal[1][4] = {
	{72,0,36,36},
};

static const u16 char_ticking_icon_dying[48][4] = {
	{108,0,36,36}, {108,0,36,36}, {144,36,36,36}, {180,36,36,36},
	{216,36,36,36}, {0,72,36,36}, {144,0,36,36}, {144,0,36,36},
	{144,36,36,36}, {180,36,36,36}, {216,36,36,36}, {0,72,36,36},
	{180,0,36,36}, {180,0,36,36}, {144,36,36,36}, {180,36,36,36},
	{216,36,36,36}, {0,72,36,36}, {216,0,36,36}, {216,0,36,36},
	{144,36,36,36}, {180,36,36,36}, {216,36,36,36}, {0,72,36,36},
	{0,36,36,36}, {0,36,36,36}, {144,36,36,36}, {180,36,36,36},
	{216,36,36,36}, {0,72,36,36}, {36,36,36,36}, {36,36,36,36},
	{144,36,36,36}, {180,36,36,36}, {216,36,36,36}, {0,72,36,36},
	{72,36,36,36}, {72,36,36,36}, {144,36,36,36}, {180,36,36,36},
	{216,36,36,36}, {0,72,36,36}, {108,36,36,36}, {108,36,36,36},
	{144,36,36,36}, {180,36,36,36}, {216,36,36,36}, {0,72,36,36},
};

//ticking character definitions
static const CharFrame char_ticking_frame[] = {
	{Ticking_ArcMain_ticking0, {    0,    0,  66,  81},{  63,  74}}, // 0 ticking0 1
	{Ticking_ArcMain_ticking0, {   66,    0,  65,  84},{  60,  74}}, // 1 ticking0 2
	{Ticking_ArcMain_ticking0, {  131,    0,  63,  86},{  56,  76}}, // 2 ticking0 3
	{Ticking_ArcMain_ticking0, {  194,    0,  61,  87},{  56,  78}}, // 3 ticking0 4
	{Ticking_ArcMain_ticking0, {    0,   87,  62,  85},{  57,  78}}, // 4 ticking0 5
	{Ticking_ArcMain_ticking0, {   62,   87,  64,  84},{  59,  78}}, // 5 ticking0 6
	{Ticking_ArcMain_ticking0, {  126,   87,   1,   1},{ 147, 183}}, // 6 ticking0 7
	{Ticking_ArcMain_ticking0, {    0,  172, 165,  61},{ 138,  79}}, // 7 ticking0 8
	{Ticking_ArcMain_ticking1, {    0,    0, 114,  61},{  87,  79}}, // 8 ticking1 1
	{Ticking_ArcMain_ticking1, {  114,    0,  93,  81},{  66,  79}}, // 9 ticking1 2
	{Ticking_ArcMain_ticking1, {    0,   81,  93,  80},{  66,  78}}, // 10 ticking1 3
	{Ticking_ArcMain_ticking1, {   93,   81,  79,  84},{  66,  78}}, // 11 ticking1 4
	{Ticking_ArcMain_ticking1, {  172,   81,  71,  83},{  66,  78}}, // 12 ticking1 5
	{Ticking_ArcMain_ticking1, {    0,  165,  69,  84},{  64,  78}}, // 13 ticking1 6
	{Ticking_ArcMain_ticking1, {   69,  165,  61,  83},{  56,  78}}, // 14 ticking1 7
	{Ticking_ArcMain_ticking1, {  130,  165,  62,  84},{  57,  78}}, // 15 ticking1 8
	{Ticking_ArcMain_ticking1, {  192,  165,  64,  84},{  59,  78}}, // 16 ticking1 9
	{Ticking_ArcMain_ticking2, {    0,    0,  65,  84},{  60,  78}}, // 17 ticking2 1
	{Ticking_ArcMain_ticking2, {   65,    0,  63,  84},{  59,  78}}, // 18 ticking2 2
	{Ticking_ArcMain_ticking2, {  128,    0,  64,  84},{  59,  78}}, // 19 ticking2 3
	{Ticking_ArcMain_ticking2, {    0,   84,  90,  91},{  71, 106}}, // 20 ticking2 4
	{Ticking_ArcMain_ticking2, {   90,   84,  64,  83},{  59,  78}}, // 21 ticking2 5
	{Ticking_ArcMain_ticking2, {  154,   84,  78,  85},{  72,  72}}, // 22 ticking2 6
	{Ticking_ArcMain_ticking3, {    0,    0,  81,  84},{  72,  73}}, // 23 ticking3 1
	{Ticking_ArcMain_ticking3, {   81,    0,  80,  83},{  71,  73}}, // 24 ticking3 2
	{Ticking_ArcMain_ticking3, {  161,    0,  75,  91},{  69,  76}}, // 25 ticking3 3
	{Ticking_ArcMain_ticking3, {    0,   91,  76,  90},{  69,  76}}, // 26 ticking3 4
	{Ticking_ArcMain_ticking3, {   76,   91,  77,  89},{  70,  76}}, // 27 ticking3 5
	{Ticking_ArcMain_ticking3, {  153,   91,  76,  90},{  69,  76}}, // 28 ticking3 6
	{Ticking_ArcMain_ticking4, {    0,    0,  76,  90},{  69,  76}}, // 29 ticking4 1
	{Ticking_ArcMain_ticking4, {   76,    0,  77,  90},{  69,  76}}, // 30 ticking4 2
	{Ticking_ArcMain_ticking4, {  153,    0,  78,  90},{  72,  76}}, // 31 ticking4 3
	{Ticking_ArcMain_ticking4, {    0,   90, 126,  85},{ 119,  71}}, // 32 ticking4 4
	{Ticking_ArcMain_ticking4, {  126,   90,  75,  79},{  46,  66}}, // 33 ticking4 5
	{Ticking_ArcMain_ticking4, {    0,  175,  84,  80},{  56,  66}}, // 34 ticking4 6
	{Ticking_ArcMain_ticking4, {   84,  175,  84,  80},{  56,  66}}, // 35 ticking4 7
	{Ticking_ArcMain_ticking5, {    0,    0, 101,  89},{  66,  71}}, // 36 ticking5 1
	{Ticking_ArcMain_ticking5, {  101,    0,  87,  83},{  53,  71}}, // 37 ticking5 2
	{Ticking_ArcMain_ticking5, {    0,   89, 103,  84},{  56,  71}}, // 38 ticking5 3
	{Ticking_ArcMain_ticking5, {  103,   89, 103,  88},{  55,  74}}, // 39 ticking5 4
	{Ticking_ArcMain_ticking6, {    0,    0, 102,  91},{  54,  78}}, // 40 ticking6 1
	{Ticking_ArcMain_ticking6, {  102,    0, 102,  95},{  54,  81}}, // 41 ticking6 2
	{Ticking_ArcMain_ticking6, {    0,   95,  83,  78},{  53,  64}}, // 42 ticking6 3
	{Ticking_ArcMain_ticking6, {   83,   95,  83,  79},{  54,  64}}, // 43 ticking6 4
	{Ticking_ArcMain_ticking6, {  166,   95,  81,  79},{  51,  64}}, // 44 ticking6 5
	{Ticking_ArcMain_ticking6, {    0,  174,  82,  79},{  52,  64}}, // 45 ticking6 6
	{Ticking_ArcMain_ticking6, {   82,  174,  82,  78},{  52,  64}}, // 46 ticking6 7
	{Ticking_ArcMain_ticking6, {  164,  174,  81,  76},{  51,  64}}, // 47 ticking6 8
	{Ticking_ArcMain_ticking7, {    0,    0,  81,  68},{  51,  56}}, // 48 ticking7 1
	{Ticking_ArcMain_ticking7, {   81,    0,  82,  70},{  52,  57}}, // 49 ticking7 2
	{Ticking_ArcMain_ticking7, {  163,    0,  81,  72},{  51,  58}}, // 50 ticking7 3
	{Ticking_ArcMain_ticking7, {    0,   72,  83,  74},{  46,  59}}, // 51 ticking7 4
	{Ticking_ArcMain_ticking7, {   83,   72,  83,  74},{  46,  58}}, // 52 ticking7 5
	{Ticking_ArcMain_ticking7, {  166,   72,  82,  74},{  44,  51}}, // 53 ticking7 6
	{Ticking_ArcMain_ticking7, {    0,  146,  82,  70},{  52,  50}}, // 54 ticking7 7
	{Ticking_ArcMain_ticking7, {   82,  146,  83,  67},{  56,  53}}, // 55 ticking7 8
	{Ticking_ArcMain_ticking8, {    0,    0, 116,  62},{  86,  48}}, // 56 ticking8 1
	{Ticking_ArcMain_ticking8, {  116,    0,  87,  93},{  60,  64}}, // 57 ticking8 2
	{Ticking_ArcMain_ticking8, {    0,   93, 103,  99},{  82,  29}}, // 58 ticking8 3
	{Ticking_ArcMain_ticking9, {    0,    0, 154,  75},{ 124,   5}}, // 59 ticking9 1
	{Ticking_ArcMain_ticking9, {  154,    0,  66,  19},{ 102,  92}}, // 60 ticking9 2
	{Ticking_ArcMain_ticking9, {    0,   75,  76,  94},{ 104, 166}}, // 61 ticking9 3
	{Ticking_ArcMain_ticking9, {   76,   75,  76,  94},{ 104, 166}}, // 62 ticking9 4
	{Ticking_ArcMain_ticking9, {  152,   75,  76, 101},{ 108, 173}}, // 63 ticking9 5
	{Ticking_ArcMain_tickin10, {    0,    0,  76, 101},{ 111, 176}}, // 64 tickin10 1
	{Ticking_ArcMain_tickin10, {   76,    0,  76,  98},{ 108, 172}}, // 65 tickin10 2
	{Ticking_ArcMain_tickin10, {  152,    0,  76,  98},{ 106, 173}}, // 66 tickin10 3
	{Ticking_ArcMain_tickin10, {    0,  101, 106,  99},{ 100, 173}}, // 67 tickin10 4
	{Ticking_ArcMain_tickin10, {  106,  101,  78,  99},{ 100, 173}}, // 68 tickin10 5
	{Ticking_ArcMain_tickin11, {    0,    0,  94, 103},{ 109, 176}}, // 69 tickin11 1
	{Ticking_ArcMain_tickin11, {   94,    0,  94, 103},{ 110, 175}}, // 70 tickin11 2
	{Ticking_ArcMain_tickin11, {    0,  103,  92, 102},{ 112, 174}}, // 71 tickin11 3
	{Ticking_ArcMain_tickin11, {   92,  103,  91, 100},{ 115, 172}}, // 72 tickin11 4
	{Ticking_ArcMain_tickin12, {    0,    0,  90, 101},{ 114, 173}}, // 73 tickin12 1
	{Ticking_ArcMain_tickin12, {   90,    0,  91, 101},{ 115, 173}}, // 74 tickin12 2
	{Ticking_ArcMain_tickin12, {    0,  101,  91, 101},{ 115, 173}}, // 75 tickin12 3
	{Ticking_ArcMain_tickin12, {   91,  101, 101, 101},{ 125, 174}}, // 76 tickin12 4
	{Ticking_ArcMain_tickin13, {    0,    0,  90, 101},{ 119, 174}}, // 77 tickin13 1
	{Ticking_ArcMain_tickin13, {   90,    0,  91,  97},{ 120, 169}}, // 78 tickin13 2
	{Ticking_ArcMain_tickin13, {    0,  101,  88,  99},{ 117, 172}}, // 79 tickin13 3
	{Ticking_ArcMain_tickin13, {   88,  101,  81,  97},{ 109, 170}}, // 80 tickin13 4
	{Ticking_ArcMain_tickin13, {  169,  101,  76,  98},{ 104, 170}}, // 81 tickin13 5
	{Ticking_ArcMain_tickin14, {    0,    0, 123, 111},{ 134, 183}}, // 82 tickin14 1
	{Ticking_ArcMain_tickin14, {  123,    0,  94,  97},{ 112, 170}}, // 83 tickin14 2
	{Ticking_ArcMain_tickin14, {    0,  111,  93,  98},{ 112, 170}}, // 84 tickin14 3
	{Ticking_ArcMain_tickin14, {   93,  111,  91, 100},{ 111, 173}}, // 85 tickin14 4
	{Ticking_ArcMain_tickin15, {    0,    0,  92, 101},{ 112, 173}}, // 86 tickin15 1
	{Ticking_ArcMain_tickin15, {   92,    0,  94, 101},{ 111, 173}}, // 87 tickin15 2
	{Ticking_ArcMain_tickin15, {    0,  101,  91, 100},{ 111, 173}}, // 88 tickin15 3
	{Ticking_ArcMain_tickin15, {   91,  101,  91, 101},{ 111, 173}}, // 89 tickin15 4
	{Ticking_ArcMain_tickin16, {    0,    0,  87,  98},{ 107, 171}}, // 90 tickin16 1
	{Ticking_ArcMain_tickin16, {   87,    0, 109,  97},{ 116, 171}}, // 91 tickin16 2
	{Ticking_ArcMain_tickin16, {    0,   98, 121, 101},{ 128, 173}}, // 92 tickin16 3
	{Ticking_ArcMain_tickin16, {  121,   98, 117,  99},{ 132, 171}}, // 93 tickin16 4
	{Ticking_ArcMain_tickin17, {    0,    0, 118,  99},{ 130, 171}}, // 94 tickin17 1
	{Ticking_ArcMain_tickin17, {  118,    0, 117,  98},{ 127, 170}}, // 95 tickin17 2
	{Ticking_ArcMain_tickin17, {    0,   99, 120,  96},{ 133, 168}}, // 96 tickin17 3
	{Ticking_ArcMain_tickin17, {  120,   99, 123, 101},{ 131, 173}}, // 97 tickin17 4
	{Ticking_ArcMain_tickin18, {    0,    0, 124,  96},{ 132, 169}}, // 98 tickin18 1
	{Ticking_ArcMain_tickin18, {  124,    0, 122,  97},{ 136, 169}}, // 99 tickin18 2
	{Ticking_ArcMain_tickin18, {    0,   97, 130,  97},{ 141, 170}}, // 100 tickin18 3
	{Ticking_ArcMain_tickin19, {    0,    0, 138,  97},{ 144, 170}}, // 101 tickin19 1
	{Ticking_ArcMain_tickin19, {    0,   97, 145,  97},{ 124, 170}}, // 102 tickin19 2
	{Ticking_ArcMain_tickin19, {  145,   97,  12,  20},{   0, 149}}, // 103 tickin19 3
	{Ticking_ArcMain_tickin19, {  157,   97,  65,  84},{  60,  78}}, // 104 tickin19 4
	{Ticking_ArcMain_tickin20, {    0,    0,  65,  83},{  60,  78}}, // 105 tickin20 1
	{Ticking_ArcMain_tickin20, {   65,    0,  65,  84},{  60,  78}}, // 106 tickin20 2
	{Ticking_ArcMain_tickin20, {  130,    0,  65,  84},{  60,  78}}, // 107 tickin20 3
	{Ticking_ArcMain_tickin20, {    0,   84,  65,  84},{  60,  78}}, // 108 tickin20 4
	{Ticking_ArcMain_tickin20, {   65,   84,  65,  82},{  60,  78}}, // 109 tickin20 5
	{Ticking_ArcMain_tickin20, {  130,   84,  66,  84},{  60,  79}}, // 110 tickin20 6
	{Ticking_ArcMain_tickin20, {    0,  168,  68,  83},{  56,  79}}, // 111 tickin20 7
	{Ticking_ArcMain_tickin20, {   68,  168,  64,  82},{  52,  78}}, // 112 tickin20 8
	{Ticking_ArcMain_tickin20, {  132,  168,  62,  82},{  50,  78}}, // 113 tickin20 9
	{Ticking_ArcMain_tickin21, {    0,    0,  77,  80},{  56,  79}}, // 114 tickin21 1
	{Ticking_ArcMain_tickin21, {   77,    0,  85,  76},{  60,  75}}, // 115 tickin21 2
	{Ticking_ArcMain_tickin21, {  162,    0,  85,  76},{  59,  75}}, // 116 tickin21 3
	{Ticking_ArcMain_tickin21, {    0,   80,  85,  75},{  59,  75}}, // 117 tickin21 4
	{Ticking_ArcMain_tickin21, {   85,   80,  85,  74},{  59,  73}}, // 118 tickin21 5
	{Ticking_ArcMain_tickin21, {  170,   80,  86,  74},{  59,  74}}, // 119 tickin21 6
	{Ticking_ArcMain_tickin21, {    0,  155,  89,  76},{  63,  76}}, // 120 tickin21 7
	{Ticking_ArcMain_tickin21, {   89,  155,  93,  78},{  70,  78}}, // 121 tickin21 8
	{Ticking_ArcMain_tickin22, {    0,    0,  98,  81},{  78,  81}}, // 122 tickin22 1
	{Ticking_ArcMain_tickin22, {   98,    0,  87,  79},{  87,  79}}, // 123 tickin22 2
	{Ticking_ArcMain_tickin22, {    0,   81, 108,  86},{ 116,  84}}, // 124 tickin22 3
	{Ticking_ArcMain_tickin22, {  108,   81, 122,  47},{ 133,  43}}, // 125 tickin22 4
	{Ticking_ArcMain_tickin22, {    0,  167,  34,  27},{  48,  21}}, // 126 tickin22 5
	{Ticking_ArcMain_tickin22, {   34,  167,  62,  48},{  94,  37}}, // 127 tickin22 6
	{Ticking_ArcMain_tickin22, {   96,  167,  18,  18},{  76,  18}}, // 128 tickin22 7
	{Ticking_ArcMain_tickin22, {  114,  167,  71,  83},{  79,  76}}, // 129 tickin22 8
	{Ticking_ArcMain_tickin23, {    0,    0,  74,  84},{  88,  75}}, // 130 tickin23 1
	{Ticking_ArcMain_tickin23, {   74,    0,  71,  83},{  86,  74}}, // 131 tickin23 2
	{Ticking_ArcMain_tickin23, {  145,    0,  64,  84},{  78,  75}}, // 132 tickin23 3
	{Ticking_ArcMain_tickin23, {    0,   84,  60,  84},{  73,  76}}, // 133 tickin23 4
	{Ticking_ArcMain_tickin23, {   60,   84,  61,  84},{  74,  76}}, // 134 tickin23 5
	{Ticking_ArcMain_tickin23, {  121,   84,  62,  84},{  75,  76}}, // 135 tickin23 6
	{Ticking_ArcMain_tickin23, {  183,   84,  62,  82},{  68,  77}}, // 136 tickin23 7
	{Ticking_ArcMain_tickin23, {    0,  168,  62,  82},{  57,  78}}, // 137 tickin23 8
	{Ticking_ArcMain_tickin23, {   62,  168,  64,  84},{  59,  78}}, // 138 tickin23 9
	{Ticking_ArcMain_tickin23, {  126,  168,  92,  69},{  66,  55}}, // 139 tickin23 10
	{Ticking_ArcMain_tickin24, {    0,    0,  97,  77},{  64,  56}}, // 140 tickin24 1
	{Ticking_ArcMain_tickin24, {   97,    0,  91,  80},{  59,  62}}, // 141 tickin24 2
	{Ticking_ArcMain_tickin24, {    0,   80,  87,  82},{  60,  68}}, // 142 tickin24 3
	{Ticking_ArcMain_tickin24, {   87,   80,  85,  81},{  60,  68}}, // 143 tickin24 4
	{Ticking_ArcMain_tickin24, {    0,  162,  85,  81},{  61,  67}}, // 144 tickin24 5
	{Ticking_ArcMain_tickin24, {   85,  162,  86,  80},{  60,  68}}, // 145 tickin24 6
	{Ticking_ArcMain_tickin24, {  171,  162,  72,  81},{  58,  72}}, // 146 tickin24 7
	{Ticking_ArcMain_tickin25, {    0,    0,  62,  84},{  60,  78}}, // 147 tickin25 1
	{Ticking_ArcMain_tickin25, {   62,    0,  62,  83},{  59,  78}}, // 148 tickin25 2
	{Ticking_ArcMain_tickin25, {  124,    0,  66,  91},{  53, 101}}, // 149 tickin25 3
	{Ticking_ArcMain_tickin25, {  190,    0,  64,  97},{  51,  94}}, // 150 tickin25 4
	{Ticking_ArcMain_tickin25, {    0,   97,  63,  94},{  50,  90}}, // 151 tickin25 5
	{Ticking_ArcMain_tickin25, {   63,   97,  67,  91},{  53,  89}}, // 152 tickin25 6
	{Ticking_ArcMain_tickin25, {  130,   97,  67,  90},{  54,  89}}, // 153 tickin25 7
	{Ticking_ArcMain_tickin26, {    0,    0,  67,  89},{  54,  89}}, // 154 tickin26 1
	{Ticking_ArcMain_tickin26, {   67,    0,  68,  89},{  54,  88}}, // 155 tickin26 2
	{Ticking_ArcMain_tickin26, {  135,    0,  72,  79},{  59,  82}}, // 156 tickin26 3
	{Ticking_ArcMain_tickin26, {    0,   89,  62,  84},{  58,  78}}, // 157 tickin26 4
	{Ticking_ArcMain_tickin26, {   62,   89,  64,  84},{  59,  78}}, // 158 tickin26 5
	{Ticking_ArcMain_tickin26, {  126,   89,  71,  78},{  26,  65}}, // 159 tickin26 6
	{Ticking_ArcMain_tickin26, {    0,  173,  79,  80},{  21,  64}}, // 160 tickin26 7
	{Ticking_ArcMain_tickin26, {   79,  173,  78,  77},{  24,  66}}, // 161 tickin26 8
	{Ticking_ArcMain_tickin26, {  157,  173,  72,  79},{  25,  67}}, // 162 tickin26 9
	{Ticking_ArcMain_tickin27, {    0,    0,  70,  82},{  24,  68}}, // 163 tickin27 1
	{Ticking_ArcMain_tickin27, {   70,    0,  71,  82},{  24,  68}}, // 164 tickin27 2
	{Ticking_ArcMain_tickin27, {  141,    0,  71,  82},{  27,  68}}, // 165 tickin27 3
	{Ticking_ArcMain_tickin27, {    0,   82,  59,  82},{  31,  71}}, // 166 tickin27 4
	{Ticking_ArcMain_tickin27, {   59,   82,  63,  84},{  59,  79}}, // 167 tickin27 5
	{Ticking_ArcMain_tickin27, {  122,   82,  64,  84},{  59,  78}}, // 168 tickin27 6
	{Ticking_ArcMain_tickin28, {    0,    0, 105,  91},{ 127,  76}}, // 169 tickin28 1
	{Ticking_ArcMain_tickin28, {  105,    0, 110,  88},{ 130,  72}}, // 170 tickin28 2
	{Ticking_ArcMain_tickin28, {    0,   91, 110,  88},{ 130,  72}}, // 171 tickin28 3
	{Ticking_ArcMain_tickin28, {  110,   91, 112,  85},{ 130,  67}}, // 172 tickin28 4
	{Ticking_ArcMain_tickin29, {    0,    0, 112,  85},{ 130,  67}}, // 173 tickin29 1
	{Ticking_ArcMain_tickin29, {  112,    0, 115,  81},{ 131,  66}}, // 174 tickin29 2
	{Ticking_ArcMain_tickin29, {    0,   85, 115,  81},{ 131,  66}}, // 175 tickin29 3
	{Ticking_ArcMain_tickin29, {  115,   85, 114,  82},{ 130,  68}}, // 176 tickin29 4
	{Ticking_ArcMain_tickin29, {    0,  167, 113,  83},{ 129,  69}}, // 177 tickin29 5
	{Ticking_ArcMain_tickin29, {  113,  167, 103,  84},{ 120,  70}}, // 178 tickin29 6
	{Ticking_ArcMain_tickin30, {    0,    0,  82,  84},{  98,  70}}, // 179 tickin30 1
	{Ticking_ArcMain_tickin30, {   82,    0,  83,  83},{  99,  70}}, // 180 tickin30 2
	{Ticking_ArcMain_tickin30, {  165,    0,  83,  84},{  99,  70}}, // 181 tickin30 3
	{Ticking_ArcMain_tickin30, {    0,   84,  83,  84},{  99,  70}}, // 182 tickin30 4
	{Ticking_ArcMain_tickin30, {   83,   84,  83,  84},{  99,  70}}, // 183 tickin30 5
	{Ticking_ArcMain_tickin30, {  166,   84,  83,  84},{  99,  70}}, // 184 tickin30 6
	{Ticking_ArcMain_tickin30, {    0,  168,  82,  84},{  98,  70}}, // 185 tickin30 7
	{Ticking_ArcMain_tickin30, {   82,  168,  83,  84},{  99,  70}}, // 186 tickin30 8
	{Ticking_ArcMain_tickin30, {  165,  168,  83,  83},{  99,  70}}, // 187 tickin30 9
	{Ticking_ArcMain_tickin31, {    0,    0,  71,  63},{  56,  15}}, // 188 tickin31 1
	{Ticking_ArcMain_tickin31, {   71,    0,  68,  71},{  52,   0}}, // 189 tickin31 2
	{Ticking_ArcMain_tickin31, {  139,    0,  68,  68},{  54,   3}}, // 190 tickin31 3
	{Ticking_ArcMain_tickin31, {    0,   71,  64,  66},{  50,   7}}, // 191 tickin31 4
	{Ticking_ArcMain_tickin31, {   64,   71,  63,  62},{  50,   8}}, // 192 tickin31 5
	{Ticking_ArcMain_tickin31, {  127,   71,  62,  61},{  49,   8}}, // 193 tickin31 6
	{Ticking_ArcMain_tickin31, {  189,   71,  62,  62},{  49,   8}}, // 194 tickin31 7
	{Ticking_ArcMain_tickin31, {    0,  137,  61,  61},{  48,   8}}, // 195 tickin31 8
	{Ticking_ArcMain_tickin31, {   61,  137,  62,  61},{  49,   8}}, // 196 tickin31 9
	{Ticking_ArcMain_tickin31, {  123,  137,  62,  62},{  49,   8}}, // 197 tickin31 10
	{Ticking_ArcMain_tickin31, {  185,  137,  61,  62},{  48,   8}}, // 198 tickin31 11
	{Ticking_ArcMain_tickin32, {    0,    0,  62,  62},{  49,   8}}, // 199 tickin32 1
	{Ticking_ArcMain_tickin32, {   62,    0,  62,  61},{  49,   8}}, // 200 tickin32 2
	{Ticking_ArcMain_tickin32, {  124,    0,  62,  62},{  49,   8}}, // 201 tickin32 3
	{Ticking_ArcMain_tickin32, {  186,    0,  62,  62},{  49,   8}}, // 202 tickin32 4
	{Ticking_ArcMain_tickin32, {    0,   62, 105, 107},{  80, 102}}, // 203 tickin32 5
	{Ticking_ArcMain_tickin32, {  105,   62, 108, 107},{  81, 101}}, // 204 tickin32 6
	{Ticking_ArcMain_tickin33, {    0,    0, 108, 107},{  81, 101}}, // 205 tickin33 1
	{Ticking_ArcMain_tickin33, {  108,    0, 102, 101},{  79,  95}}, // 206 tickin33 2
	{Ticking_ArcMain_tickin33, {    0,  107, 103, 102},{  80,  96}}, // 207 tickin33 3
	{Ticking_ArcMain_tickin33, {  103,  107, 100,  93},{  79,  87}}, // 208 tickin33 4
	{Ticking_ArcMain_tickin34, {    0,    0, 100,  94},{  79,  88}}, // 209 tickin34 1
	{Ticking_ArcMain_tickin34, {  100,    0,  93,  90},{  71,  85}}, // 210 tickin34 2
	{Ticking_ArcMain_tickin34, {    0,   94,  94,  90},{  72,  85}}, // 211 tickin34 3
	{Ticking_ArcMain_tickin34, {   94,   94,  95,  91},{  72,  86}}, // 212 tickin34 4
	{Ticking_ArcMain_tickin35, {    0,    0,  95,  90},{  72,  85}}, // 213 tickin35 1
	{Ticking_ArcMain_tickin35, {   95,    0,  95,  91},{  72,  86}}, // 214 tickin35 2
	{Ticking_ArcMain_tickin35, {    0,   91,  95,  91},{  72,  86}}, // 215 tickin35 3
	{Ticking_ArcMain_tickin35, {   95,   91,  95,  90},{  72,  85}}, // 216 tickin35 4
	{Ticking_ArcMain_tickin36, {    0,    0,  95,  90},{  72,  85}}, // 217 tickin36 1
	{Ticking_ArcMain_tickin36, {   95,    0,  95,  91},{  72,  86}}, // 218 tickin36 2
	{Ticking_ArcMain_tickin36, {    0,   91,  94,  91},{  71,  86}}, // 219 tickin36 3
	{Ticking_ArcMain_tickin36, {   94,   91,  95,  90},{  72,  85}}, // 220 tickin36 4
	{Ticking_ArcMain_tickin37, {    0,    0,  94,  90},{  71,  85}}, // 221 tickin37 1
	{Ticking_ArcMain_tickin37, {   94,    0,  95,  91},{  72,  86}}, // 222 tickin37 2
	{Ticking_ArcMain_tickin37, {    0,   91,  94,  93},{  29,  77}}, // 223 tickin37 3
	{Ticking_ArcMain_tickin37, {   94,   91, 115,  90},{  18,  76}}, // 224 tickin37 4
	{Ticking_ArcMain_tickin38, {    0,    0, 114,  90},{  19,  81}}, // 225 tickin38 1
	{Ticking_ArcMain_tickin38, {  114,    0, 116,  86},{  24,  76}}, // 226 tickin38 2
	{Ticking_ArcMain_tickin38, {    0,   90, 108,  86},{  26,  74}}, // 227 tickin38 3
	{Ticking_ArcMain_tickin38, {  108,   90,  96,  87},{  27,  74}}, // 228 tickin38 4
	{Ticking_ArcMain_tickin38, {    0,  177,  69,  78},{  26,  66}}, // 229 tickin38 5
	{Ticking_ArcMain_tickin38, {   69,  177,  69,  79},{  26,  66}}, // 230 tickin38 6
	{Ticking_ArcMain_tickin38, {  138,  177,  70,  79},{  27,  66}}, // 231 tickin38 7
	{Ticking_ArcMain_tickin39, {    0,    0,  69,  79},{  26,  66}}, // 232 tickin39 1
	{Ticking_ArcMain_tickin39, {   69,    0,  70,  79},{  27,  66}}, // 233 tickin39 2
	{Ticking_ArcMain_tickin39, {  139,    0,  70,  79},{  27,  66}}, // 234 tickin39 3
	{Ticking_ArcMain_tickin39, {    0,   79,  70,  79},{  27,  66}}, // 235 tickin39 4
	{Ticking_ArcMain_tickin39, {   70,   79,  70,  78},{  27,  66}}, // 236 tickin39 5
	{Ticking_ArcMain_tickin39, {  140,   79,  69,  78},{  26,  66}}, // 237 tickin39 6
};


static const Animation char_ticking_anim[CharAnim_Max] = {
	{2, (const u8[]){ 0, 1, 2, 3, 4, 5, ASCR_LOOP}}, //CharAnim_Idle
	{2, (const u8[]){ 129, 130, 131, 132, 133, 134, 135, 136, 137, 138, ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_Left
	{2, (const u8[]){ 169, 170, 171, 172, 173, 174, 175, 176, 177, 178, 179, 180, 181, 182, 183, 184, 185, 186, 187, ASCR_CHGANI, CharAnim_Idle}}, //extra 4: LeftAlt
	{2, (const u8[]){ 139, 140, 141, 142, 143, 144, 145, 146, 147, 148, ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_Down
	{2, (const u8[]){ 188, 189, 190, 191, 192, 193, 194, 195, 196, 197, 198, 199, 200, 201, 202, ASCR_CHGANI, CharAnim_Idle}}, //extra 5: DownAlt
	{2, (const u8[]){ 149, 150, 151, 152, 153, 154, 155, 156, 157, 158, ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_Up
	{2, (const u8[]){ 203, 204, 205, 206, 207, 208, 209, 210, 211, 212, 213, 214, 215, 216, 217, 218, 219, 220, 221, 222, ASCR_CHGANI, CharAnim_Idle}}, //extra 6: UpAlt
	{2, (const u8[]){ 159, 160, 161, 162, 163, 164, 165, 166, 167, 168, ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_Right
	{2, (const u8[]){ 223, 224, 225, 226, 227, 228, 229, 230, 231, 232, 233, 234, 235, 236, 237, ASCR_CHGANI, CharAnim_Idle}}, //extra 7: RightAlt
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_UnGrow
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_UnShrink
	{0, (const u8[]){ASCR_CHGANI, CharAnim_Idle}}, //CharAnim_Sing
	{2, (const u8[]){ 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, ASCR_CHGANI, CharAnim_Idle}}, //ExtraAnim_Entrance
	{3, (const u8[]){ 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, ASCR_CHGANI, ExtraAnim_MidSong1}}, //ExtraAnim_MidSong1
	{3, (const u8[]){ 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95, 96, 97, 98, 99, 100, 101, 102, 103, ASCR_CHGANI, ExtraAnim_MidSong2}}, //ExtraAnim_MidSong2
	{2, (const u8[]){ 104, 105, 106, 107, 108, 109, 110, 111, 112, 113, 114, 115, 116, 117, 118, 119, 120, 121, 122, 123, 124, 125, 126, 127, 128, ASCR_BACK, 0}}, //ExtraAnim_Goodbye

};

//ticking character functions
void Char_Ticking_SetFrame(void *user, u8 frame)
{
	Char_Ticking *this = (Char_Ticking*)user;
	
	//Check if this is a new frame
	if (frame != this->frame)
	{
		//Check if new art shall be loaded
		const CharFrame *cframe = &char_ticking_frame[this->frame = frame];
		if (cframe->tex != this->tex_id)
			Gfx_LoadTex(&this->tex, this->arc_ptr[this->tex_id = cframe->tex], 0);
	}
}

void Char_Ticking_Tick(Character *character)
{
	Char_Ticking *this = (Char_Ticking*)character;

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
	                   character->animatable.anim == CharAnim_RightAlt);
	if ((!this->play_full || !is_sing) &&
	    (character->pad_held & (INPUT_LEFT | INPUT_DOWN | INPUT_UP | INPUT_RIGHT)) == 0)
		Character_PerformIdle(character);

	//Animate and draw
	Animatable_Animate(&character->animatable, (void*)this, Char_Ticking_SetFrame);
	Character_Draw(character, &this->tex, &char_ticking_frame[this->frame]);
}

void Char_Ticking_SetPlayFull(Character *character, boolean play_full)
{
	((Char_Ticking*)character)->play_full = play_full;
}

void Char_Ticking_SetAnim(Character *character, u8 anim)
{
	//Set animation
	Animatable_SetAnim(&character->animatable, anim);
	Character_CheckStartSing(character);
}

void Char_Ticking_Free(Character *character)
{
	Char_Ticking *this = (Char_Ticking*)character;
	
	//Free art
	Mem_Free(this->arc_main);
}

Character *Char_Ticking_New(fixed_t x, fixed_t y, fixed_t scale)
{
	//Allocate ticking object
	Char_Ticking *this = Mem_Alloc(sizeof(Char_Ticking));
	if (this == NULL)
	{
		sprintf(error_msg, "[Char_Ticking_New] Failed to allocate ticking object");
		ErrorLock();
		return NULL;
	}
	
	//Initialize character
	this->character.tick = Char_Ticking_Tick;
	this->character.set_anim = Char_Ticking_SetAnim;
	this->character.free = Char_Ticking_Free;
	
	Animatable_Init(&this->character.animatable, char_ticking_anim);
	Character_Init((Character*)this, x, y);
	
	//Set character information
	this->character.spec = 0;
	
	memcpy(this->character.health_i, char_ticking_icons, sizeof(char_ticking_icons));

	//1 normal icon frame, 40 dying icon frames at 24fps
	Character_SetHealthIconFrames((Character*)this, 1, char_ticking_icon_normal, 48, char_ticking_icon_dying);
	Character_SetHealthIconAnim((Character*)this, true, 2);

	//health bar color
	this->character.health_bar = 0xFFFFFFFF;
	
	this->character.focus_x = FIXED_DEC(65,1);
	this->character.focus_y = FIXED_DEC(-115,1);
	this->character.focus_zoom = FIXED_DEC(100,100);
	
	this->character.size = FIXED_MUL(FIXED_DEC(200,100),scale);
	
	//Load art
	this->arc_main = IO_Read("\\OCHAR\\TICKING.ARC;1");
	
	const char **pathp = (const char *[]){
		"ticking0.tim",
		"ticking1.tim",
		"ticking2.tim",
		"ticking3.tim",
		"ticking4.tim",
		"ticking5.tim",
		"ticking6.tim",
		"ticking7.tim",
		"ticking8.tim",
		"ticking9.tim",
		"tickin10.tim",
		"tickin11.tim",
		"tickin12.tim",
		"tickin13.tim",
		"tickin14.tim",
		"tickin15.tim",
		"tickin16.tim",
		"tickin17.tim",
		"tickin18.tim",
		"tickin19.tim",
		"tickin20.tim",
		"tickin21.tim",
		"tickin22.tim",
		"tickin23.tim",
		"tickin24.tim",
		"tickin25.tim",
		"tickin26.tim",
		"tickin27.tim",
		"tickin28.tim",
		"tickin29.tim",
		"tickin30.tim",
		"tickin31.tim",
		"tickin32.tim",
		"tickin33.tim",
		"tickin34.tim",
		"tickin35.tim",
		"tickin36.tim",
		"tickin37.tim",
		"tickin38.tim",
		"tickin39.tim",
		NULL
	};
	IO_Data *arc_ptr = this->arc_ptr;
	for (; *pathp != NULL; pathp++)
		*arc_ptr++ = Archive_Find(this->arc_main, *pathp);

	//Initialize render state
	this->tex_id = this->frame = 0xFF;
	this->play_full = true;
	
	//Evil trail (FlxTrail equivalent of `new FlxTrail(dad, null, 4, 24, 0.3, 0.069)`)
	//Negative VRAM = auto placement in free VRAM on first capture
	Character_TrailConfigure((Character*)this, true, -1, -1, 4, 24,
		FIXED_DEC(3,10), FIXED_DEC(69,1000));
	Character_GhostSetNoHealthbarColor((Character*)this, true);
	Character_TrailSetActive((Character*)this, false);
	
	return (Character*)this;
}

