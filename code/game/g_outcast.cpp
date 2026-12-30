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

// g_outcast.cpp -- the campaign of Jedi Outcast played with the rules of Academy
//
// The maps and scripts come from the pack made by tools/ultra/outcast/build_pack.py.
//
// In Outcast Kyle starts with a stun baton and a pistol and gets the saber, the Force and the guns back map by map, and
// the scripts take them away again before the trial on Yavin. With g_outcastArsenal the player has the chosen
// weapons on every map and the scripts do not take them. The saber comes with the basic Force powers, and then
// the scripts can only raise the Force levels. Without it the Force comes back as in Outcast.

#include "g_local.h"
#include "g_items.h"
#include "wp_saber.h"
#include "objectives.h"
#include "g_outcast.h"

extern cvar_t	*g_outcastArsenal;
extern cvar_t	*g_saber;
extern void RegisterItem( gitem_t *item );
extern qboolean WP_ExtraWeaponAllowed( int weapon );

static const char *const outcastMaps[] = {
	"kejim_post", "kejim_base", "artus_mine", "artus_detention", "artus_topside", "valley", "yavin_temple", "yavin_trial",
	"ns_streets", "ns_hideout", "ns_starpad", "bespin_undercity", "bespin_streets", "bespin_platform",
	"cairn_bay", "cairn_assembly", "cairn_reactor", "cairn_dock1", "doom_comm", "doom_detention", "doom_shields",
	"yavin_swamp", "yavin_canyon", "yavin_courtyard", "yavin_final", "pit",
};

int G_OutcastMapNumber( void )
{
	for ( size_t i = 0; i < ARRAY_LEN( outcastMaps ); i++ )
	{
		if ( !Q_stricmp( level.mapname, outcastMaps[i] ) )
		{
			return (int)i;
		}
	}
	return -1;
}

qboolean G_OutcastMap( void )
{
	return (qboolean)( G_OutcastMapNumber() >= 0 );
}

qboolean G_OutcastArsenal( void )
{
	return (qboolean)( g_outcastArsenal->integer && G_OutcastMap() );
}

qboolean G_OutcastArsenalHas( int weapon )
{
	if ( weapon >= WP_E5_CARBINE && !WP_ExtraWeaponAllowed( weapon ) )
	{
		return qfalse;
	}
	return (qboolean)( ( g_outcastArsenal->integer & OUTCAST_ARSENAL_BIT( weapon ) ) && G_OutcastMap() );
}

static const int arsenal[] = {
	WP_SABER, WP_BLASTER_PISTOL, WP_BLASTER, WP_DISRUPTOR, WP_BOWCASTER, WP_REPEATER, WP_DEMP2, WP_FLECHETTE,
	WP_ROCKET_LAUNCHER, WP_CONCUSSION, WP_THERMAL, WP_TRIP_MINE, WP_DET_PACK,
	WP_IMP_PISTOL, WP_DH17_PISTOL, WP_E5_CARBINE, WP_DC15S_CARBINE, WP_DC15A_RIFLE, WP_Z6_ROTARY,
};

// has to run before cgame starts, otherwise the models and sounds load in the middle of a fight
void G_OutcastRegisterArsenal( void )
{
	for ( size_t i = 0; i < ARRAY_LEN( arsenal ); i++ )
	{
		if ( G_OutcastArsenalHas( arsenal[i] ) )
		{
			RegisterItem( FindItemForWeapon( (weapon_t)arsenal[i] ) );
		}
	}
}

void G_OutcastShowArsenal( char *weapons )
{
	for ( size_t i = 0; i < ARRAY_LEN( arsenal ); i++ )
	{
		if ( G_OutcastArsenalHas( arsenal[i] ) )
		{
			weapons[arsenal[i]] = 1;
		}
	}
}

void G_OutcastGiveArsenal( gentity_t *ent )
{
	static const int powers[] = { FP_LEVITATION, FP_SPEED, FP_PUSH, FP_PULL, FP_SABERTHROW, FP_SABER_DEFENSE, FP_SABER_OFFENSE };
	playerState_t	*ps = &ent->client->ps;
	int				first = WP_NONE;

	for ( size_t i = 0; i < ARRAY_LEN( arsenal ); i++ )
	{
		const int	wp = arsenal[i];
		int			*ammo = &ps->ammo[weaponData[wp].ammoIndex];
		if ( !G_OutcastArsenalHas( wp ) )
		{
			continue;
		}
		if ( first == WP_NONE )
		{
			first = wp;
		}
		if ( !ps->weapons[wp] )
		{//ammo of a gun brought from the previous map stays as it was
			ps->weapons[wp] = 1;
			*ammo = Q_max( *ammo, ammoData[weaponData[wp].ammoIndex].max );
		}
	}
	for ( size_t i = 0; i < ARRAY_LEN( powers ) && G_OutcastArsenalHas( WP_SABER ); i++ )
	{
		ps->forcePowersKnown |= ( 1 << powers[i] );
		ps->forcePowerLevel[powers[i]] = Q_max( ps->forcePowerLevel[powers[i]], (int)FORCE_LEVEL_1 );
	}
	if ( first != WP_NONE && ( ps->weapon == WP_NONE || ps->weapon == WP_STUN_BATON ) )
	{
		G_RemoveWeaponModels( ent );
		ps->weapon = first;
		ps->weaponstate = WEAPON_READY;
	}
}

// Outcast objectives use the same slots of the saved game as the Academy ones, because their number cannot
// grow. Slot 0 is left alone, there Academy remembers whether the player turned to the dark side.
static const char *const outcastObjectives[] = {
	"KEJIM_POST_OBJ1", "KEJIM_POST_OBJ2", "KEJIM_POST_OBJ3", "KEJIM_POST_OBJ4", "KEJIM_POST_OBJ5",
	"KEJIM_BASE_OBJ1", "KEJIM_BASE_OBJ2", "KEJIM_BASE_OBJ3",
	"ARTUS_MINE_OBJ1", "ARTUS_MINE_OBJ2", "ARTUS_MINE_OBJ3",
	"ARTUS_DETENTION_OBJ1", "ARTUS_DETENTION_OBJ2", "ARTUS_DETENTION_OBJ3",
	"ARTUS_TOPSIDE_OBJ1", "ARTUS_TOPSIDE_OBJ2",
	"YAVIN_TEMPLE_OBJ1",
	"YAVIN_TRIAL_OBJ1", "YAVIN_TRIAL_OBJ2",
	"NS_STREETS_OBJ1", "NS_STREETS_OBJ2", "NS_STREETS_OBJ3",
	"NS_HIDEOUT_OBJ1", "NS_HIDEOUT_OBJ2",
	"NS_STARPAD_OBJ1", "NS_STARPAD_OBJ2", "NS_STARPAD_OBJ3", "NS_STARPAD_OBJ4", "NS_STARPAD_OBJ5",
	"BESPIN_UNDERCITY_OBJ1", "BESPIN_UNDERCITY_OBJ2",
	"BESPIN_STREETS_OBJ1", "BESPIN_STREETS_OBJ2",
	"BESPIN_PLATFORM_OBJ1", "BESPIN_PLATFORM_OBJ2",
	"CAIRN_BAY_OBJ1", "CAIRN_BAY_OBJ2",
	"CAIRN_ASSEMBLY_OBJ1",
	"CAIRN_REACTOR_OBJ1", "CAIRN_REACTOR_OBJ2",
	"CAIRN_DOCK1_OBJ1", "CAIRN_DOCK1_OBJ2",
	"DOOM_COMM_OBJ1", "DOOM_COMM_OBJ2", "DOOM_COMM_OBJ3", "DOOM_COMM_OBJ4",
	"DOOM_DETENTION_OBJ1", "DOOM_DETENTION_OBJ2",
	"DOOM_SHIELDS_OBJ1", "DOOM_SHIELDS_OBJ2", "DOOM_SHIELDS_OBJ3",
	"YAVIN_SWAMP_OBJ1", "YAVIN_SWAMP_OBJ2",
	"YAVIN_CANYON_OBJ1", "YAVIN_CANYON_OBJ2",
	"YAVIN_COURTYARD_OBJ1", "YAVIN_COURTYARD_OBJ2",
	"YAVIN_FINAL_OBJ1",
};
static_assert( ARRAY_LEN( outcastObjectives ) < MAX_OBJECTIVES, "objectives are drawn only up to MAX_OBJECTIVES" );

int G_ObjectiveIndex( const char *name )
{
	if ( G_OutcastMap() )
	{
		for ( size_t i = 0; i < ARRAY_LEN( outcastObjectives ); i++ )
		{
			if ( !Q_stricmp( name, outcastObjectives[i] ) )
			{
				return (int)i + 1;
			}
		}
	}
	return GetIDForString( objectiveTable, name );
}

const char *G_ObjectiveName( int index )
{
	if ( index > 0 && G_OutcastMap() )
	{
		return index <= (int)ARRAY_LEN( outcastObjectives ) ? outcastObjectives[index - 1] : "";
	}
	return objectiveTable[index].name;
}
