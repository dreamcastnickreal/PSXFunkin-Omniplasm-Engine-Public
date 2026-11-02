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

	Marvin_Arc_Max,
};

//Marvin definitions
static const CharFrame char_marvin_frame[] = {
	{Marvin_ArcMain_marvin0, {  0,   0,  83, 114},{ 47, 24}},
	{Marvin_ArcMain_marvin0, { 83,   0,  83, 114},{ 46, 24}},
	{Marvin_ArcMain_marvin0, {166,   0,  83, 115},{ 44, 25}},
	{Marvin_ArcMain_marvin0, {  0, 115,  83, 115},{ 44, 25}},
	{Marvin_ArcMain_marvin1, {  0,   0,  97,  86},{ 38,  0}},
	{Marvin_ArcMain_marvin1, { 97,   0,  94,  89},{ 37,  3}},
	{Marvin_ArcMain_marvin1, {  0,  89,  92,  92},{ 36,  5}},
	{Marvin_ArcMain_marvin2, {  0,   0,  65, 132},{  1, 42}},
	{Marvin_ArcMain_marvin2, { 65,   0,  64, 132},{  1, 42}},
	{Marvin_ArcMain_marvin2, {129,   0,  65, 131},{  2, 41}},
	{Marvin_ArcMain_marvin3, {  0,   0,  65, 131},{  2, 41}},
	{Marvin_ArcMain_marvin4, {  0,   0,  93, 114},{ 15, 25}},
	{Marvin_ArcMain_marvin4, { 93,   0,  94, 114},{ 17, 25}},
	{Marvin_ArcMain_marvin4, {  0, 114,  94, 114},{ 18, 25}},
	{Marvin_ArcMain_marvin5, {  0,   0,  93, 115},{ 27, 26}},
	{Marvin_ArcMain_marvin5, { 93,   0,  92, 115},{ 26, 26}},
	{Marvin_ArcMain_marvin5, {  0, 115,  92, 116},{ 26, 26}},
	{Marvin_ArcMain_marvin5, { 92, 115,  92, 116},{ 26, 26}},
	{Marvin_ArcMain_marvin6, {  0,   0,  92, 116},{ 26, 26}},
	{Marvin_ArcMain_marvin7, {  0,   0,  92, 115},{ 26, 26}},
	{Marvin_ArcMain_marvin7, { 92,   0,  92, 115},{ 26, 26}},
	{Marvin_ArcMain_marvin7, {  0, 115,  92, 115},{ 26, 26}},
	{Marvin_ArcMain_marvin7, { 92, 115,  92, 115},{ 26, 26}},
	{Marvin_ArcMain_marvin8, {  0,   0,  92, 115},{ 26, 26}},
};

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
		NULL,
	};

iso/characters/marvin/main.arc: iso/characters/marvin/marvin0.tim iso/characters/marvin/marvin1.tim iso/characters/marvin/marvin2.tim iso/characters/marvin/marvin3.tim iso/characters/marvin/marvin4.tim iso/characters/marvin/marvin5.tim iso/characters/marvin/marvin6.tim iso/characters/marvin/marvin7.tim iso/characters/marvin/marvin8.tim 