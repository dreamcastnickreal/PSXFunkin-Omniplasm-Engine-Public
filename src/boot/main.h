/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#ifndef PSXF_GUARD_BOOT_MAIN_H
#define PSXF_GUARD_BOOT_MAIN_H

#include "psx.h"

#include "io.h"

//Game loop
typedef enum
{
	GameLoop_Menu,
	GameLoop_Stage,
} GameLoop;

extern GameLoop gameloop;

//Overlay interface
#ifndef PSXF_PC
void Overlay_Load(const char *path);
void Overlay_DataInit(void);
IO_Data Overlay_DataRead(void);
#endif

#endif
