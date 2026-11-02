/*
   This Source Code Form is subject to the terms of the Mozilla Public
   License, v. 2.0. If a copy of the MPL was not distributed with this
   file, You can obtain one at http://mozilla.org/MPL/2.0/.
 */

#ifndef PSXF_GUARD_TICKING_H
#define PSXF_GUARD_TICKING_H

#include "../extra_anims.h"

//Ticking character functions
Character *Char_Ticking_New(fixed_t x, fixed_t y, fixed_t scale);
void Char_Ticking_SetPlayFull(Character *character, boolean play_full);

#endif
