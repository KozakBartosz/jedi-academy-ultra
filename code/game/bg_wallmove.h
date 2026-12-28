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

// bg_wallmove.h -- the player runs on walls, holds on to them, jumps off and climbs over ledges

#ifndef __BG_WALLMOVE_H__
#define __BG_WALLMOVE_H__

// Parts of the original animations. They live in places of the animation table that nothing in the
// game uses, because the size of the table is written to the saved games.
#define WALLANIM_RUN			BOTH_VT_DISMOUNT_R
#define WALLANIM_RUN_SABER		BOTH_VT_DISMOUNT_L	// with the blade on
#define WALLANIM_CLIMB			BOTH_VT_LAND

qboolean	PM_WallMoveEnabled( const playerState_t *ps );	// instead of the original wall runs
qboolean	PM_WallMoveActive( const playerState_t *ps );	// on a wall or on the way over a ledge right now
qboolean	PM_WallRunning( const playerState_t *ps );
qboolean	PM_WallMoveAnim( int anim );						// can end in the air and has to give way to falling
qboolean	PM_WallMove( void );							// moves the player and returns true, or leaves it to the normal code
qboolean	PM_WallJumpFlight( const playerState_t *ps );	// between two walls
float		PM_WallJumpGravity( const playerState_t *ps );
float		PM_WallAnimSpeed( const gentity_t *ent, int anim );

// for drawing
qboolean	PM_WallMoveBody( const gentity_t *ent, vec3_t forward, vec3_t up, vec3_t shift );
float		PM_WallMoveTilt( const gentity_t *ent );		// -1 leans the view left, 1 right
float		PM_WallMoveTorso( const gentity_t *ent, vec3_t normal, vec3_t dir, float *wall, int *side );	// wall = where it is along the normal
float		PM_WallMoveSide( const gentity_t *ent, const vec3_t right );	// 1 = on a wall to the right of the view, -1 left

#endif
