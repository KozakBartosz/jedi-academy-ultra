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

// bg_playerguns.cpp -- guns in the hands of the player: aiming, quick clicks, magazines and fire modes
//
// The second button aims, so the special attack key has the second fire of a gun. Guns with a magazine use the key in
// another way: a tap reloads, holding it switches what the first button fires. For rifles that is single shots or
// automatic fire, which use one unit of ammo for a shot and hit equally hard, for the pistol of Kyle normal or charged
// shots, for the bowcaster normal or bouncing ones.
//
// The ammo of the game still counts everything the player carries, a magazine only says how much of it can go before
// a reload, in shots. Magazines are not in the saved games, they are full after loading one.

#include "../cgame/cg_local.h"
#include "g_local.h"
#include "bg_local.h"
#include "bg_public.h"
#include "anims.h"
#include "wp_saber.h"
#include "g_functions.h"
#include "bg_playerguns.h"
#include "bg_crouchslide.h"
#include "g_skilltree.h"

extern cvar_t	*g_gunAim;
extern cvar_t	*g_pistolClickTime;
extern cvar_t	*g_rifleClickTime;
extern cvar_t	*g_rifleSpread;
extern cvar_t	*g_rifleMagazine;
extern cvar_t	*g_rifleAuto;
extern cvar_t	*g_pistolMagazine;
extern cvar_t	*g_pistolCharged;
extern cvar_t	*g_bowcasterMagazine;
extern cvar_t	*g_bowcasterBounce;
extern cvar_t	*g_reloadTime;
extern cvar_t	*g_gunHipSpread;
extern cvar_t	*g_gunAimWalk;

extern void		NPC_SetAnim( gentity_t *ent, int setAnimParts, int anim, int setAnimFlags, int iBlend );
extern qboolean	PM_InKnockDown( playerState_t *ps );

#define GUN_CLICK_WAITS		250		// ms, a click that comes too early waits this long for its turn
#define GUN_KEY_HOLD		300		// ms, a shorter press of the special key is a tap
#define GUN_SINGLE_TIME		350		// ms between single shots of a rifle when the button is held
#define GUN_AUTO_TIME		100		// ms, no rifle fires faster than this
#define GUN_CHARGE_UNIT		200		// ms, one more shot goes into a charged one, see BRYAR_CHARGE_UNIT and BOWCASTER_CHARGE_UNIT
#define GUN_RELOAD_RAISE	0.6f	// at this part of a reload the new magazine is in

// Not in playerState_t on purpose, that would break the saved games.
static struct
{
	int			lastTime;		// ms of the commands, level.time only moves in steps of 50
	qboolean	special;		// the key
	qboolean	specialTap;		// pressed since the last command
	qboolean	wasDown;
	qboolean	keyUsed;		// this press has already done its work
	int			downTime;
	qboolean	inHand;			// the weapon is a gun that can aim, not the pistol next to a saber
	qboolean	aiming;
	int			spent[WP_NUM_WEAPONS];	// ammo gone from the magazine
	int			reloadWeapon;
	int			reloadStart, reloadTime;
	qboolean	reloadRaised;

	qboolean	clickDown, clicked;
	int			clickTime, clickLast, clickShot;
} guns;

static qboolean Gun_IsRifle( int weapon )
{
	return (qboolean)( weapon == WP_BLASTER || weapon == WP_E5_CARBINE || weapon == WP_DC15S_CARBINE || weapon == WP_DC15A_RIFLE );
}

static qboolean Gun_IsPistol( int weapon )
{
	return (qboolean)( weapon == WP_BRYAR_PISTOL || weapon == WP_BLASTER_PISTOL || weapon == WP_IMP_PISTOL || weapon == WP_DH17_PISTOL );
}

// These use the special attack key for reloading and switching
static qboolean Gun_HasMagazine( int weapon )
{
	return (qboolean)( Gun_IsRifle( weapon ) || Gun_IsPistol( weapon ) || weapon == WP_BOWCASTER );
}

// Shots in a full one, 0 = no reloading
static int Gun_Magazine( int weapon )
{
	return Gun_IsRifle( weapon ) ? g_rifleMagazine->integer
		: Gun_IsPistol( weapon ) ? g_pistolMagazine->integer
		: weapon == WP_BOWCASTER ? g_bowcasterMagazine->integer : 0;
}

// Units of ammo for a shot
static int Gun_Shot( int weapon )
{
	return Q_max( 1, weaponData[weapon].energyPerShot );
}

// The cvar that says what the first button fires, NULL = the gun can only do one thing
static cvar_t *Gun_Switch( int weapon )
{
	return Gun_IsRifle( weapon ) ? g_rifleAuto
		: weapon == WP_BRYAR_PISTOL ? g_pistolCharged
		: weapon == WP_BOWCASTER ? g_bowcasterBounce : NULL;
}

static qboolean Gun_Charging( const playerState_t *ps )
{
	return (qboolean)( ps->weaponstate == WEAPON_CHARGING || ps->weaponstate == WEAPON_CHARGING_ALT );
}

// The disruptor keeps its scope and explosives their second throw on the second button
qboolean PM_PlayerGunCanAim( int weapon )
{
	switch ( weapon )
	{
	case WP_BOWCASTER:
	case WP_REPEATER:
	case WP_Z6_ROTARY:
	case WP_DEMP2:
	case WP_FLECHETTE:
	case WP_ROCKET_LAUNCHER:
	case WP_CONCUSSION:
		return qtrue;
	}
	return (qboolean)( Gun_IsPistol( weapon ) || Gun_IsRifle( weapon ) );
}

qboolean PM_PlayerGunAims( void )
{
	return guns.aiming;
}

void PM_PlayerGunSpecialKey( qboolean down )
{
	guns.special = down;
	if ( down )
	{
		guns.specialTap = qtrue;
	}
}

static int Gun_Carried( const playerState_t *ps )
{
	const int	ammo = ps->ammo[weaponData[ps->weapon].ammoIndex];

	return ammo < 0 ? 999 : ammo;	// -1 never ends
}

static void Gun_Reload( gentity_t *self, usercmd_t *ucmd, qboolean wanted )
{
	playerState_t	*ps = &self->client->ps;
	const int		weapon = ps->weapon;
	const int		now = ucmd->serverTime;
	const int		carried = Gun_Carried( ps );
	const int		full = Gun_Magazine( weapon ) * Gun_Shot( weapon );

	if ( guns.reloadWeapon )
	{
		if ( guns.reloadWeapon != weapon || ucmd->weapon != weapon || PM_InKnockDown( ps ) )
		{
			guns.reloadWeapon = WP_NONE;
		}
		else if ( now >= guns.reloadStart + guns.reloadTime )
		{
			guns.reloadWeapon = WP_NONE;
			guns.spent[weapon] = Q_max( 0, full - carried );
		}
		else if ( !guns.reloadRaised && now >= guns.reloadStart + guns.reloadTime * GUN_RELOAD_RAISE )
		{
			guns.reloadRaised = qtrue;
			G_SoundOnEnt( self, CHAN_AUTO, "sound/weapons/blaster/select.wav" );
			if ( cg.renderingThirdPerson )
			{
				NPC_SetAnim( self, SETANIM_TORSO, TORSO_RAISEWEAP1, SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD, 100 );
			}
		}
	}

	const int	left = full - guns.spent[weapon];

	if ( !guns.reloadWeapon
		&& carried > Q_max( left, 0 )
		&& ( ( wanted && guns.spent[weapon] > 0 ) || ( left <= 0 && ps->weaponTime <= 50 ) )
		&& ucmd->weapon == weapon
		&& !Gun_Charging( ps )
		&& ps->weaponstate != WEAPON_RAISING
		&& ps->weaponstate != WEAPON_DROPPING
		&& !PM_InKnockDown( ps ) )
	{
		guns.reloadWeapon = weapon;
		guns.reloadStart = now;
		guns.reloadTime = Q_max( 100, g_reloadTime->integer );
		guns.reloadRaised = qfalse;
		G_SoundOnEnt( self, CHAN_AUTO, "sound/weapons/change.wav" );
		if ( cg.renderingThirdPerson )
		{
			NPC_SetAnim( self, SETANIM_TORSO, TORSO_DROPWEAP1, SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD, 100 );
			ps->torsoAnimTimer = guns.reloadTime;
		}
	}
	if ( guns.reloadWeapon || ( left <= 0 && carried > 0 ) )
	{
		ucmd->buttons &= ~( BUTTON_ATTACK|BUTTON_ALT_ATTACK );
	}
	if ( Gun_Charging( ps ) )
	{//no more goes into the shot than there is in the magazine
		const int	longest = Q_max( 1, left / Gun_Shot( weapon ) ) * GUN_CHARGE_UNIT + GUN_CHARGE_UNIT / 2;

		ps->weaponChargeTime = Q_max( ps->weaponChargeTime, level.time - longest );
	}
}

void PM_PlayerGunKeys( gentity_t *self, usercmd_t *ucmd, qboolean canUse )
{
	const playerState_t	*ps = &self->client->ps;
	const int			now = ucmd->serverTime;

	if ( now < guns.lastTime )
	{//another map or a loaded game
		const qboolean special = guns.special;
		memset( &guns, 0, sizeof( guns ) );
		guns.special = special;
	}
	guns.lastTime = now;

	const qboolean	down = (qboolean)( guns.special || guns.specialTap );
	const qboolean	released = (qboolean)( !down && guns.wasDown );

	guns.specialTap = qfalse;
	if ( down && !guns.wasDown )
	{
		guns.downTime = now;
		guns.keyUsed = qfalse;
	}
	guns.wasDown = down;
	guns.aiming = guns.inHand = qfalse;

	if ( !canUse || !PM_PlayerGunCanAim( ps->weapon ) )
	{
		guns.keyUsed = qtrue;
		guns.reloadWeapon = WP_NONE;
		return;
	}

	guns.inHand = qtrue;
	if ( g_gunAim->integer )
	{
		guns.aiming = (qboolean)( ( ucmd->buttons & BUTTON_ALT_ATTACK )
			&& ps->weaponstate != WEAPON_DROPPING
			&& ucmd->weapon == ps->weapon );
		ucmd->buttons &= ~BUTTON_ALT_ATTACK;
	}

	if ( !Gun_HasMagazine( ps->weapon ) )
	{
		guns.reloadWeapon = WP_NONE;
		if ( g_gunAim->integer && down && !guns.keyUsed )
		{
			ucmd->buttons |= BUTTON_ALT_ATTACK;
			ucmd->buttons &= ~BUTTON_ATTACK;
		}
		return;
	}

	const qboolean	magazine = (qboolean)( Gun_Magazine( ps->weapon ) > 0 );
	const cvar_t	*mode = g_gunAim->integer ? Gun_Switch( ps->weapon ) : NULL;

	if ( mode && !Gun_Charging( ps ) && down && !guns.keyUsed && ( !magazine || now - guns.downTime >= GUN_KEY_HOLD ) )
	{
		guns.keyUsed = qtrue;
		gi.cvar_set( mode->name, mode->integer ? "0" : "1" );
		G_SoundOnEnt( self, CHAN_AUTO, "sound/weapons/noammo.wav" );
	}
	if ( mode && mode->integer && !Gun_IsRifle( ps->weapon ) && ( ucmd->buttons & BUTTON_ATTACK ) )
	{//these two really have a second fire
		ucmd->buttons &= ~BUTTON_ATTACK;
		ucmd->buttons |= BUTTON_ALT_ATTACK;
	}
	if ( magazine )
	{
		Gun_Reload( self, ucmd, (qboolean)( released && !guns.keyUsed ) );
		if ( guns.reloadWeapon )
		{
			guns.aiming = qfalse;
		}
	}
	else
	{
		guns.reloadWeapon = WP_NONE;
	}
}

// Aiming slows a run on the ground down to a walk. Slides and jumps keep their speed.
void PM_PlayerGunWalk( const gentity_t *self, usercmd_t *ucmd )
{
	if ( !guns.aiming
		|| !g_gunAimWalk->integer
		|| self->client->ps.groundEntityNum == ENTITYNUM_NONE
		|| PM_CrouchSlideActive( &self->client->ps ) )
	{
		return;
	}
	ucmd->buttons |= BUTTON_WALKING;
	ucmd->forwardmove = Com_Clampi( -64, 64, ucmd->forwardmove );
	ucmd->rightmove = Com_Clampi( -64, 64, ucmd->rightmove );
}

// Each click fires. A click that comes too early waits for its turn, so quick clicking reaches the limit without losing
// shots. Holding the button fires at the normal speed of the gun.
void PM_PlayerGunClicks( void )
{
	if ( pm->ps->clientNum )
	{//the enemies come through here too, leave the clicks of the player alone
		return;
	}

	const int	weapon = pm->ps->weapon;
	const int	shortest = Gun_IsPistol( weapon ) ? g_pistolClickTime->integer
						: Gun_IsRifle( weapon ) && !( g_gunAim->integer && g_rifleAuto->integer ) ? g_rifleClickTime->integer : 0;

	if ( shortest <= 0 || guns.reloadWeapon )
	{
		guns.clicked = qfalse;
		guns.clickDown = qtrue;
		guns.clickLast = 0;
		return;
	}
	if ( weapon == WP_BLASTER_PISTOL && ( pm->cmd.buttons & BUTTON_ALT_ATTACK ) )
	{//no charged shot in this one
		pm->cmd.buttons &= ~BUTTON_ALT_ATTACK;
		pm->cmd.buttons |= BUTTON_ATTACK;
	}
	if ( pm->ps->weaponTime > guns.clickLast )
	{//fired in the previous frame
		guns.clickShot = pm->ps->weaponTime;
		guns.clicked = qfalse;
	}
	guns.clickLast = pm->ps->weaponTime;

	const qboolean	down = (qboolean)( ( pm->cmd.buttons & BUTTON_ATTACK ) != 0 );
	if ( down && !guns.clickDown )
	{
		guns.clicked = qtrue;
		guns.clickTime = pm->cmd.serverTime;
	}
	guns.clickDown = down;
	if ( guns.clicked && ( pm->cmd.serverTime - guns.clickTime > GUN_CLICK_WAITS || pm->cmd.serverTime < guns.clickTime ) )
	{
		guns.clicked = qfalse;
	}
	if ( !guns.clicked )
	{
		return;
	}
	if ( pm->ps->weaponstate == WEAPON_FIRING && pm->ps->weaponTime <= guns.clickShot - shortest )
	{
		pm->ps->weaponTime = 0;
	}
	if ( pm->ps->weaponTime <= 0 )
	{
		pm->cmd.buttons |= BUTTON_ATTACK;
	}
}

int PM_PlayerGunFireTime( const playerState_t *ps, int fireTime )
{
	if ( ps->clientNum || !g_gunAim->integer || !Gun_IsRifle( ps->weapon ) )
	{
		return fireTime;
	}
	if ( g_rifleAuto->integer )
	{//the speed of the old second fire, but the DC-15A would empty its magazine in a moment
		const int	fast = weaponData[ps->weapon].altFireTime;
		return fast < GUN_AUTO_TIME ? fireTime : fast;
	}
	return Q_max( fireTime, GUN_SINGLE_TIME );
}

void PM_PlayerGunFired( const playerState_t *ps, int amount )
{
	if ( !ps->clientNum && Gun_Magazine( ps->weapon ) > 0 )
	{
		guns.spent[ps->weapon] += amount;
	}
}

float PM_PlayerGunSpread( const gentity_t *ent )
{
	if ( ent->s.number || !g_gunAim->integer || !Gun_IsRifle( ent->s.weapon ) )
	{
		return 0.0f;
	}
	return g_rifleSpread->value;
}

void PM_PlayerGunHip( const gentity_t *ent, vec3_t dir )
{
	if ( ent->s.number || !guns.inHand || guns.aiming || !g_gunAim->integer || g_gunHipSpread->value <= 0.0f )
	{
		return;
	}
	if ( ent->client->ps.forcePowersActive & ( 1 << FP_SEE ) && ent->client->ps.forcePowerLevel[FP_SEE] >= FORCE_LEVEL_2 )
	{//perfect aim, as for the other spreads
		return;
	}

	float	spread = g_gunHipSpread->value * G_SkillGunSpread( ent );
	vec3_t	angs;

	switch ( ent->s.weapon )
	{
	case WP_FLECHETTE:			// wide enough already
	case WP_ROCKET_LAUNCHER:
	case WP_CONCUSSION:
		return;
	}
	if ( Gun_IsPistol( ent->s.weapon ) )
	{
		spread *= 0.5f;
	}
	vectoangles( dir, angs );
	angs[PITCH] += Q_flrand( -1.0f, 1.0f ) * spread;
	angs[YAW] += Q_flrand( -1.0f, 1.0f ) * spread;
	AngleVectors( angs, dir, NULL, NULL );
}

float PM_PlayerGunReload( int time )
{
	if ( !guns.reloadWeapon )
	{
		return -1.0f;
	}
	return Com_Clamp( 0.0f, 1.0f, (float)( time - guns.reloadStart ) / guns.reloadTime );
}

qboolean PM_PlayerGunMagazine( const playerState_t *ps, int *left, int *rest, gunMode_t *mode )
{
	if ( ps->clientNum || Gun_Magazine( ps->weapon ) <= 0 )
	{
		return qfalse;
	}

	const int		shot = Gun_Shot( ps->weapon );
	const int		units = Com_Clampi( 0, Gun_Carried( ps ), Gun_Magazine( ps->weapon ) * shot - guns.spent[ps->weapon] );
	const cvar_t	*other = g_gunAim->integer ? Gun_Switch( ps->weapon ) : NULL;

	*left = units / shot;
	*rest = ( Gun_Carried( ps ) - units ) / shot;
	*mode = !other || !other->integer ? GUNMODE_SINGLE
		: Gun_IsRifle( ps->weapon ) ? GUNMODE_AUTO
		: ps->weapon == WP_BOWCASTER ? GUNMODE_BOUNCE : GUNMODE_CHARGED;
	return qtrue;
}
