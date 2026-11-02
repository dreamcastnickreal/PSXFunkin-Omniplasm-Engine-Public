#include "event.h"
#include "stage.h"

#include "audio.h"
#include "mem.h"
#include "timer.h"
#include "pad.h"
#include "random.h"
#include "movie.h"
#include "mutil.h"

Event event;

void Load_Events()
{
	event.zoom = FIXED_DEC(1,1);
	event.shake = 0;
	event.flash = 0;
	event.fade = 0;
	event.fadebool = false;
	event.movieview = false;
	event.fadebehind = false;
}

void Events_Start()
{
	FollowCharCamera();
}

void Events_Front()
{
	
}

void Events_Back()
{
	
}


void FollowCharCamera()
{
    u8 sensitivity = 2;
    fixed_t camera_speed = FIXED_DEC(sensitivity, 10);
    fixed_t char_dx = 0;
    fixed_t char_dy = 0;

    Character *focus = stage.player;
    if (stage.cur_section->flag & SECTION_FLAG_GFFOCUS)
        focus = stage.gf;
    else if (stage.cur_section->flag & SECTION_FLAG_P1FOCUS)
        focus = stage.player;
    else if (stage.cur_section->flag & SECTION_FLAG_P2FOCUS)
        focus = stage.player2;
    else if (stage.cur_section->flag & SECTION_FLAG_OPP2FOCUS)
        focus = stage.opponent2;
    else if (stage.cur_section->flag & SECTION_FLAG_OPPFOCUS)
        focus = stage.opponent;

    if (focus != NULL)
    {
        switch (focus->animatable.anim)
        {
            case CharAnim_Up: char_dy = -camera_speed; break;
            case CharAnim_Down: char_dy = camera_speed; break;
            case CharAnim_Left: char_dx = -camera_speed; break;
            case CharAnim_Right: char_dx = camera_speed; break;
        }
    }
    
	if (!stage.paused)
	{
		stage.camera.x += char_dx;
		stage.camera.y += char_dy;
	}
}
