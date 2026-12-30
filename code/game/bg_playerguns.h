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

// bg_playerguns.h -- guns in the hands of the player: aiming, quick clicks, magazines and fire modes

#ifndef __BG_PLAYERGUNS_H__
#define __BG_PLAYERGUNS_H__

void		PM_PlayerGunSpecialKey( qboolean down );							// the special attack key
void		PM_PlayerGunKeys( gentity_t *self, usercmd_t *ucmd, qboolean canUse );	// before anything else looks at the buttons
void		PM_PlayerGunWalk( const gentity_t *self, usercmd_t *ucmd );
void		PM_PlayerGunClicks( void );
int			PM_PlayerGunFireTime( const playerState_t *ps, int fireTime );		// ms to the next shot when the button is held
void		PM_PlayerGunFired( const playerState_t *ps, int amount );
float		PM_PlayerGunSpread( const gentity_t *ent );							// degrees, 0 = the original one of this gun
void		PM_PlayerGunHip( const gentity_t *ent, vec3_t dir );				// turns a shot fired without aiming a little

// for drawing
typedef enum
{
	GUNMODE_SINGLE,
	GUNMODE_AUTO,
	GUNMODE_CHARGED,
	GUNMODE_BOUNCE
} gunMode_t;

qboolean	PM_PlayerGunCanAim( int weapon );
qboolean	PM_PlayerGunAims( void );
float		PM_PlayerGunReload( int time );										// from 0 to 1, below 0 = not reloading
qboolean	PM_PlayerGunMagazine( const playerState_t *ps, int *left, int *rest, gunMode_t *mode );	// false = this gun has none

#endif
