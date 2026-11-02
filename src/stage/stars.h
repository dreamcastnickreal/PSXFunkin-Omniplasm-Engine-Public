/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#ifndef PSXF_GUARD_STARS_H
#define PSXF_GUARD_STARS_H

#include "../stage.h"

//Stars functions
StageBack *Back_Stars_New();
void Back_Stars_SetAct(StageBack *back, u8 act);
void Back_Stars_Event(StageBack *back, int v1, int v2);

#endif
