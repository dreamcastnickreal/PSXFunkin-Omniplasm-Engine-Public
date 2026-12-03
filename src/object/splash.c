/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

//Combo/splash objects spawn per note hit: route them through the fixed
//entry pool (see mem.h) instead of heap-scanning Mem_Alloc every hit.
#define MEM_POOL

#include "splash.h"

#include "../mem.h"
#include "../timer.h"
#include "../random.h"
#include "../mutil.h"

//Splash object functions
boolean Obj_Splash_Tick(Object *obj)
{
	Obj_Splash *this = (Obj_Splash*)obj;
	Gfx_Tex *note_tex = (stage.bluenotes && stage.bluenotes_ready) ? &stage.tex_note_blue : &stage.tex_note;
	
	//Move
	fixed_t lx = this->x - this->xsp * (2 + ((this->size * 4) >> FIXED_SHIFT));
	fixed_t ly = this->y - this->ysp * (2 + ((this->size * 4) >> FIXED_SHIFT));
	this->x += this->xsp;
	this->y += this->ysp;
	this->xsp = this->xsp * 5 / 6;
	this->ysp = this->ysp * 5 / 6;
	
	//Scale down
	fixed_t scale = FIXED_MUL(FIXED_UNIT - FIXED_MUL(this->size, this->size), FIXED_DEC(8,10));
	this->size += FIXED_UNIT / 25;
	
	//Draw plubbie
	RECT plub_src = {(this->colour << 2), (stage.note.size * 6), 4, 4};
	RECT_FIXED plub_dst = {
		this->x - (scale << 2),
		this->y - (scale << 2),
		scale << 3,
		scale << 3
	};
	
	//Apply background/foreground logic
	fixed_t zoom = stage.bump;
	fixed_t angle = stage.camera.hudangle;
	
	if (this->background)
	{
		zoom = stage.camera.bzoom;
		angle = stage.camera.angle;
	}
	
	if (stage.bluemode)
		Stage_DrawTexCol(note_tex, &plub_src, &plub_dst, zoom, FIXED_DEC(100,100), angle, 0, 0, 255);
	else
		Stage_DrawTex(note_tex, &plub_src, &plub_dst, zoom, FIXED_DEC(100,100), angle);
	
	//Draw tail
	fixed_t tx =  this->sin * scale >> 6;
	fixed_t ty = -this->cos * scale >> 6;
	
	RECT tail_src = {(this->colour << 2), (stage.note.size * 6) + 4, 4, 4};
	POINT_FIXED tl = {this->x - tx, this->y - ty};
	POINT_FIXED tr = {this->x + tx, this->y + ty};
	POINT_FIXED bl = {lx - tx, ly - ty};
	POINT_FIXED br = {lx + tx, ly + ty};
	
	//Apply background/foreground logic for tail
	fixed_t tail_zoom = stage.bump;
	fixed_t tail_angle = stage.camera.hudangle;
	
	if (this->background)
	{
		//Background drawing - use world camera
		tail_zoom = stage.camera.bzoom;
		tail_angle = stage.camera.angle;
	}
	
	Stage_DrawTexArb(note_tex, &tail_src, &tl, &tr, &bl, &br, tail_zoom, FIXED_DEC(100,100), tail_angle);
	
	return this->size >= FIXED_UNIT;
}

void Obj_Splash_Free(Object *obj)
{
	(void)obj;
}

Obj_Splash *Obj_Splash_New(fixed_t x, fixed_t y, u8 colour, boolean background)
{
	//Allocate new object
	Obj_Splash *this = (Obj_Splash*)Mem_PoolAlloc(sizeof(Obj_Splash));
	if (this == NULL)
		return NULL;
	
	//Set object functions
	this->obj.tick = Obj_Splash_Tick;
	this->obj.free = Obj_Splash_Free;
	
	//Initialize position
	u8 angle = Random8();
	fixed_t speed = RandomRange(FIXED_DEC(35,10), FIXED_DEC(45,10));
	this->xsp = ((this->cos = MUtil_Cos(angle)) * speed) >> 8;
	this->ysp = ((this->sin = MUtil_Sin(angle)) * speed) >> 8;
	this->size = 0;
	
	this->x = x + this->xsp;
	this->y = y + this->ysp;
	
	this->colour = colour;
	this->background = background;
	
	return this;
}
