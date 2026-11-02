/*
   This Source Code Form is subject to the terms of the Mozilla Public
   License, v. 2.0. If a copy of the MPL was not distributed with this
   file, You can obtain one at http://mozilla.org/MPL/2.0/.
 */

#ifndef PSXF_GUARD_GABF_H
#define PSXF_GUARD_GABF_H

#include "../player.h"

//gabf character functions
Character *Char_GABF_New(fixed_t x, fixed_t y, fixed_t scale);
void Char_GABF_SetPlayFull(Character *character, boolean play_full);

#endif
