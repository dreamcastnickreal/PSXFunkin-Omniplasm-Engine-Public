/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#include "psx.h"

#ifndef PSXF_GUARD_MECHANICS_H
#define PSXF_GUARD_MECHANICS_H

void Mechanic_Pendulum();
void Mechanic_Type();
void Mechanics_Reset();

// Expose typing state for event integration
typedef struct
{
	int symbol1, symbol2, symbol3, symbol4, symbol5, symbol6, symbol7, symbol8, symbol9;
	int symbolcount;
	int typingselect;
	int istyping;
	int typingtimer;
	int generatesymbols;
	int buttonselect;
	int difficulty;
	int timelimit;
} TypingState;

extern TypingState typing;
void Mechanic_Type_Easy();
void Mechanic_Type_Hard();
void Mechanic_EasyType();
void Mechanic_HardType();
void Mechanic_TypeEasy();
void Mechanic_TypeHard();

#endif
