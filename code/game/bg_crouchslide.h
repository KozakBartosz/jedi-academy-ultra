/*
===========================================================================
This file is part of the OpenJK source code.

OpenJK is free software; you can redistribute it and/or modify it
under the terms of the GNU General Public License version 2 as
published by the Free Software Foundation.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, see <http://www.gnu.org/licenses/>.
===========================================================================
*/

// bg_crouchslide.h -- crouching at a run: a tap rolls, holding the key slides

#ifndef __BG_CROUCHSLIDE_H__
#define __BG_CROUCHSLIDE_H__

// The end of the long Force leap, held. In a place of the animation table that nothing in the game uses.
#define SLIDEANIM				BOTH_VT_SLIDEF

void		PM_CrouchSlideInput( void );						// before the player ducks
qboolean	PM_CrouchSlide( void );								// moves the player and returns true, or leaves it to the normal code
qboolean	PM_CrouchSlideActive( const playerState_t *ps );
qboolean	PM_CrouchSlideReady( const playerState_t *ps );		// about to slide, so no roll now

// The roll of the player, moved by its own speed
qboolean	PM_CrouchLanding( void );							// a tap just before the landing rolls and returns true
qboolean	PM_CrouchWaiting( void );							// just landed, a roll or a slide comes in a moment
qboolean	PM_PlayerRollDir( vec3_t dir, int *anim );			// false leaves the roll to the original code
void		PM_PlayerRollStart( const vec3_t dir, int anim );
int			PM_PlayerRollTime( void );
qboolean	PM_PlayerRollSteers( const playerState_t *ps );		// the keys keep working during this roll
float		PM_PlayerRollAnimSpeed( const gentity_t *ent, int anim );
qboolean	PM_PlayerRollSafe( void );							// in the middle of a roll nothing can hit the player
void		PM_PlayerFellHard( int damage );					// a roll soon after this gives half of it back

// for drawing
qboolean	PM_CrouchSlideBody( const gentity_t *ent, vec3_t forward, vec3_t up, vec3_t shift );

#endif
