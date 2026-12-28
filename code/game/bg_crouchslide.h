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

// for drawing
qboolean	PM_CrouchSlideBody( const gentity_t *ent, vec3_t forward, vec3_t up, vec3_t shift );

#endif
