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

// g_outcast.h -- see g_outcast.cpp

#ifndef __G_OUTCAST_H__
#define __G_OUTCAST_H__

qboolean	G_OutcastMap( void );
int			G_OutcastMapNumber( void );				// in the order of the story, -1 = a map of Academy
qboolean	G_OutcastArsenal( void );
qboolean	G_OutcastArsenalHas( int weapon );
void		G_OutcastRegisterArsenal( void );
void		G_OutcastGiveArsenal( gentity_t *ent );
void		G_OutcastShowArsenal( char *weapons );			// adds it to a list for the loading screen
int			G_ObjectiveIndex( const char *name );
const char	*G_ObjectiveName( int index );

#endif
