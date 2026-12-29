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

// bg_crouchslide.cpp -- crouching at a run: a tap rolls, holding the key slides
//
// The slide begins at once, with a small push. After that the ground hardly slows it down, it follows the
// keys and gains speed downhill. Only the legs and the body belong to it, the arms stay free for the saber,
// guns, blocking and the Force. If the key is released again right away, the slide turns into a roll.

#include "../cgame/cg_local.h"
#include "g_local.h"
#include "bg_local.h"
#include "bg_public.h"
#include "anims.h"
#include "wp_saber.h"
#include "g_functions.h"
#include "bg_crouchslide.h"

extern cvar_t	*g_slide;
extern cvar_t	*g_slideBoost;
extern cvar_t	*g_slideFriction;
extern cvar_t	*g_slideDebug;

extern qboolean PM_InKnockDown( playerState_t *ps );
extern qboolean PM_InRoll( playerState_t *ps );
extern qboolean PM_InDeathAnim( void );
extern qboolean PM_KickingAnim( int anim );
extern qboolean PM_InCartwheel( int anim );
extern qboolean PM_InButterfly( int anim );
extern qboolean PM_SaberInSpecialAttack( int anim );
extern qboolean PM_SaberInKata( saberMoveName_t saberMove );
extern qboolean PM_SuperBreakLoseAnim( int anim );
extern qboolean PM_SuperBreakWinAnim( int anim );
extern qboolean PM_RidingVehicle( void );
extern void		PM_SetAnim( pmove_t *pm, int setAnimParts, int anim, int setAnimFlags, int blendTime );
extern qboolean PM_TryRoll( void );

#define SLIDE_TAP				180		// ms, a key released sooner than this means a roll
#define SLIDE_START				0.6f	// slower than this part of the running speed just crouches
#define SLIDE_STOP				0.5f	// here the slide becomes walking crouched
#define SLIDE_BOOST_ACCEL		420.0f
#define SLIDE_BOOST_MAX			1.45f	// above this part of the running speed the push adds nothing
#define SLIDE_BOOST_PAUSE		1500	// ms before the next push
#define SLIDE_SPEED_MAX			600.0f
#define SLIDE_TURN				130.0f	// degrees per second
#define SLIDE_BRAKE				500.0f
#define SLIDE_DOWNHILL			0.6f	// part of the gravity
#define SLIDE_UPHILL			0.35f
#define SLIDE_SNAP				10.0f	// stays on the ground where it falls away this much
#define SLIDE_AIR_TIME			350		// ms in the air before it is a fall

// Not in playerState_t on purpose, that would break the saved games.
static struct
{
	int			lastTime;
	qboolean	held;		// the key
	int			pressTime;
	int			pressForward, pressRight;
	qboolean	fresh;		// this press has not been used yet
	qboolean	roll;

	qboolean	active;
	int			groundTime;
	int			boostTime;
	float		boostTo;
	vec3_t		dir;		// level
	vec3_t		normal;
	float		lean;		// into a turn
	int			dustTime;
} slide;

static void Slide_Debug( const char *what )
{
	if ( g_slideDebug->integer )
	{
		const float *v = pm->ps->velocity;
		gi.Printf( "slide %d: %s, speed %.0f, at %.0f %.0f %.0f\n", level.time, what,
			sqrt( v[0] * v[0] + v[1] * v[1] ), pm->ps->origin[0], pm->ps->origin[1], pm->ps->origin[2] );
	}
}

static qboolean Slide_IsPlayer( const playerState_t *ps )
{
	return (qboolean)( player && player->client && ps == &player->client->ps && !ps->clientNum );
}

qboolean PM_CrouchSlideActive( const playerState_t *ps )
{
	return (qboolean)( slide.active && Slide_IsPlayer( ps ) && level.time >= slide.lastTime && level.time - slide.lastTime < 300 );
}

static float Slide_RunSpeed( void )
{
	return g_speed->value * Com_Clamp( 0.3f, 2.0f, g_playerSpeed->value );
}

static qboolean Slide_AnimReady( void )
{
	const int index = pm->gent->client->clientInfo.animFileIndex;

	if ( index < 0 || index >= level.numKnownAnimFileSets )
	{
		return qfalse;
	}

	animation_t *anims = level.knownAnimFileSets[index].animations;

	if ( anims[BOTH_FORCELONGLEAP_LAND].numFrames < 12 )
	{//not a human
		return qfalse;
	}
	if ( !anims[SLIDEANIM].numFrames )
	{//leaning back with one leg stretched forward, before standing up. Holds the last frame.
		anims[SLIDEANIM] = anims[BOTH_FORCELONGLEAP_LAND];
		anims[SLIDEANIM].firstFrame += 2;
		anims[SLIDEANIM].numFrames = 5;
		anims[SLIDEANIM].loopFrames = -1;
		anims[SLIDEANIM].frameLerp = 90;
	}
	return (qboolean)( anims[SLIDEANIM].firstFrame == anims[BOTH_FORCELONGLEAP_LAND].firstFrame + 2 );
}

static qboolean Slide_Allowed( void )
{
	playerState_t *ps = pm->ps;

	if ( !g_slide->integer || !Slide_IsPlayer( ps ) || pm->gent != player )
	{
		return qfalse;
	}
	if ( ps->pm_type != PM_NORMAL
		|| player->health <= 0
		|| in_camera
		|| ps->gravity <= 0
		|| ps->stasisTime > level.time
		|| ps->weapon == WP_EMPLACED_GUN
		|| ( ps->viewEntity > 0 && ps->viewEntity < ENTITYNUM_WORLD )
		|| ( ps->eFlags&(EF_LOCKED_TO_WEAPON|EF_IN_ATST|EF_HELD_BY_RANCOR|EF_HELD_BY_WAMPA|EF_HELD_BY_SAND_CREATURE|EF_FORCE_GRIPPED|EF_FORCE_DRAINED) )
		|| ( ps->pm_flags&(PMF_TRIGGER_PUSHED|PMF_TIME_WATERJUMP) )
		|| ps->saberLockTime > level.time
		|| pm->waterlevel > 1
		|| ( pm->watertype&CONTENTS_LADDER )
		|| PM_RidingVehicle() )
	{
		return qfalse;
	}
	if ( PM_InKnockDown( ps )
		|| PM_InRoll( ps )
		|| PM_InDeathAnim()
		|| PM_SaberInKata( (saberMoveName_t)ps->saberMove )
		|| PM_SuperBreakLoseAnim( ps->torsoAnim )
		|| PM_SuperBreakWinAnim( ps->torsoAnim ) )
	{
		return qfalse;
	}
	if ( ps->legsAnimTimer > 0
		&& ( PM_KickingAnim( ps->legsAnim )
			|| PM_InCartwheel( ps->legsAnim )
			|| PM_InButterfly( ps->legsAnim )
			|| PM_SaberInSpecialAttack( ps->legsAnim ) ) )
	{//busy with the whole body
		return qfalse;
	}
	return Slide_AnimReady();
}

// Fast enough, and not backwards
static qboolean Slide_CanStart( void )
{
	const playerState_t	*ps = pm->ps;
	const vec3_t		angles = { 0, ps->viewangles[YAW], 0 };
	vec3_t				dir = { ps->velocity[0], ps->velocity[1], 0 }, forward;

	if ( !slide.held || !slide.fresh || pm->cmd.forwardmove < 0 || VectorNormalize( dir ) < Slide_RunSpeed() * SLIDE_START )
	{
		return qfalse;
	}
	AngleVectors( angles, forward, NULL, NULL );
	return (qboolean)( DotProduct( dir, forward ) > -0.4f && Slide_Allowed() );
}

qboolean PM_CrouchSlideReady( const playerState_t *ps )
{
	return (qboolean)( Slide_IsPlayer( ps ) && g_slide->integer && !slide.active && Slide_CanStart() );
}

static void Slide_Anim( int blend )
{
	playerState_t	*ps = pm->ps;
	const qboolean	guard = WP_SaberGuardPose( pm->gent );
	const qboolean	armsFree = (qboolean)( ps->weaponTime <= 0
		&& !guard
		&& ( ps->torsoAnim == SLIDEANIM || ps->torsoAnimTimer <= 0 || ps->torsoAnim == ps->legsAnim )
		&& ( ps->weapon == WP_SABER || ps->weapon == WP_MELEE || ps->weapon == WP_NONE )
		&& !( ps->weapon == WP_SABER && ps->saberMove != LS_READY && ps->saberMove != LS_NONE && ps->torsoAnim != ps->legsAnim ) );

	if ( guard && ps->torsoAnim == SLIDEANIM )
	{//holding the block, the blade goes up
		ps->torsoAnimTimer = 0;
	}
	PM_SetAnim( pm, armsFree ? SETANIM_BOTH : SETANIM_LEGS, SLIDEANIM, SETANIM_FLAG_OVERRIDE, blend );
	if ( ps->legsAnim == SLIDEANIM )
	{
		ps->legsAnimTimer = 200;
	}
	if ( armsFree && ps->torsoAnim == SLIDEANIM )
	{
		ps->torsoAnimTimer = 200;
	}
}

static void Slide_End( const char *why )
{
	if ( !slide.active )
	{
		return;
	}
	Slide_Debug( why );
	slide.active = qfalse;
	if ( pm->ps->legsAnim == SLIDEANIM )
	{
		pm->ps->legsAnimTimer = 0;
	}
	if ( pm->ps->torsoAnim == SLIDEANIM )
	{
		pm->ps->torsoAnimTimer = 0;
	}
}

void PM_CrouchSlideInput( void )
{
	if ( !Slide_IsPlayer( pm->ps ) )
	{
		return;
	}
	if ( level.time < slide.lastTime || level.time - slide.lastTime > 1000 )
	{//another map or a loaded game
		memset( &slide, 0, sizeof( slide ) );
	}
	slide.lastTime = level.time;

	const qboolean held = (qboolean)( pm->cmd.upmove < 0 );

	if ( held && !slide.held )
	{
		slide.pressTime = level.time;
		slide.pressForward = pm->cmd.forwardmove;
		slide.pressRight = pm->cmd.rightmove;
		slide.fresh = qtrue;
	}
	else if ( !held && slide.held && slide.active && !pm->cmd.upmove && level.time - slide.pressTime <= SLIDE_TAP )
	{//stays low, the roll comes in this very frame
		slide.roll = qtrue;
		pm->cmd.upmove = -127;
	}
	slide.held = held;
}

static void Slide_Start( void )
{
	const float speed = sqrt( pm->ps->velocity[0] * pm->ps->velocity[0] + pm->ps->velocity[1] * pm->ps->velocity[1] );

	slide.active = qtrue;
	slide.fresh = qfalse;
	slide.lean = 0;
	slide.boostTo = 0;
	slide.dustTime = 0;
	if ( !slide.boostTime || level.time - slide.boostTime > SLIDE_BOOST_PAUSE )
	{
		slide.boostTime = level.time;
		slide.boostTo = Q_min( speed + Slide_RunSpeed() * g_slideBoost->value, Slide_RunSpeed() * SLIDE_BOOST_MAX );
	}
	pm->ps->bobCycle = 0;//the view does not swing
	G_SoundOnEnt( pm->gent, CHAN_BODY, "sound/effects/boot_slide.wav" );
	AddSoundEvent( pm->gent, pm->ps->origin, 128, AEL_MINOR, qtrue, qtrue );
	Slide_Debug( "start" );
}

static void Slide_Move( void )
{
	playerState_t	*ps = pm->ps;
	const float		dt = pml.frametime;
	const vec3_t	angles = { 0, ps->viewangles[YAW], 0 };
	float			*normal = pml.groundTrace.plane.normal;
	vec3_t			forward, right, wish, move;

	VectorCopy( normal, slide.normal );
	PM_ClipVelocity( ps->velocity, normal, ps->velocity, OVERCLIP );
	float speed = VectorLength( ps->velocity );

	VectorSet( move, ps->velocity[0], ps->velocity[1], 0 );
	if ( VectorNormalize( move ) > 1 )
	{
		VectorCopy( move, slide.dir );
	}

	//turn towards the keys, the speed stays
	float turned = 0;

	AngleVectors( angles, forward, right, NULL );
	VectorScale( forward, pm->cmd.forwardmove, wish );
	VectorMA( wish, pm->cmd.rightmove, right, wish );
	if ( VectorNormalize( wish ) > 0 )
	{
		const float angle = AngleNormalize180( vectoyaw( wish ) - vectoyaw( slide.dir ) );

		if ( fabs( angle ) > 120 )
		{
			speed -= SLIDE_BRAKE * dt;
		}
		else
		{//gently at the end
			const float most = SLIDE_TURN * dt;
			turned = Com_Clamp( -most, most, angle * Q_min( 1.0f, 8.0f * dt ) );

			const vec3_t turnedAngles = { 0, vectoyaw( slide.dir ) + turned, 0 };
			AngleVectors( turnedAngles, slide.dir, NULL, NULL );
		}
	}
	slide.lean += ( ( dt > 0 ? turned / ( SLIDE_TURN * dt ) : 0 ) - slide.lean ) * ( 1.0f - exp( -dt / 0.1f ) );

	//the push, then almost nothing
	if ( slide.boostTo > 0 && level.time - slide.boostTime < 400 && speed < slide.boostTo )
	{
		speed = Q_min( slide.boostTo, speed + SLIDE_BOOST_ACCEL * dt );
	}
	else
	{
		slide.boostTo = 0;
		speed -= Q_max( 0.0f, g_slideFriction->value ) * dt;
	}
	//slopes
	const float slope = ps->gravity * normal[2] * ( slide.dir[0] * normal[0] + slide.dir[1] * normal[1] );

	if ( slope > 0 )
	{
		if ( speed < SLIDE_SPEED_MAX )
		{
			speed = Q_min( SLIDE_SPEED_MAX, speed + slope * SLIDE_DOWNHILL * dt );
		}
	}
	else
	{
		speed += slope * SLIDE_UPHILL * dt;
	}
	speed = Q_max( 0.0f, speed );

	VectorCopy( slide.dir, move );
	move[2] = -DotProduct( slide.dir, normal ) / Q_max( 0.3f, normal[2] );
	VectorNormalize( move );
	VectorScale( move, speed, ps->velocity );
	PM_StepSlideMove( 0 );

	//the ground falls away a bit
	if ( ps->velocity[2] < 100 )
	{
		trace_t			trace;
		const vec3_t	down = { ps->origin[0], ps->origin[1], ps->origin[2] - SLIDE_SNAP };

		pm->trace( &trace, ps->origin, pm->mins, pm->maxs, down, ps->clientNum, pm->tracemask, (EG2_Collision)0, 0 );
		if ( !trace.allsolid && !trace.startsolid && trace.fraction < 1.0f && trace.plane.normal[2] >= MIN_WALK_NORMAL )
		{
			VectorCopy( trace.endpos, ps->origin );
		}
	}

	if ( level.time - slide.dustTime >= 90 )
	{
		vec3_t feet;

		VectorMA( ps->origin, 14, slide.dir, feet );
		feet[2] += pm->mins[2] + 1;
		slide.dustTime = level.time;
		G_PlayEffect( "env/slide_dust", feet, normal );
	}
	if ( g_slideDebug->integer > 1 )
	{
		Slide_Debug( "move" );
	}
}

qboolean PM_CrouchSlide( void )
{
	playerState_t *ps = pm->ps;

	if ( !Slide_IsPlayer( ps ) )
	{
		return qfalse;
	}

	const qboolean ground = (qboolean)( ps->groundEntityNum != ENTITYNUM_NONE && pml.walking );

	if ( slide.roll )
	{
		slide.roll = qfalse;
		if ( slide.active )
		{
			const usercmd_t cmd = pm->cmd;

			Slide_End( "roll" );
			if ( !pm->cmd.forwardmove && !pm->cmd.rightmove )
			{//all keys released together
				pm->cmd.forwardmove = slide.pressForward;
				pm->cmd.rightmove = slide.pressRight;
			}
			if ( ground && PM_TryRoll() )
			{
				AddSoundEvent( pm->gent, ps->origin, 128, AEL_MINOR, qtrue, qtrue );
			}
			pm->cmd = cmd;
		}
		return qfalse;
	}

	if ( slide.active )
	{
		if ( !Slide_Allowed() )
		{
			Slide_End( "not allowed" );
			return qfalse;
		}
		if ( ps->legsAnim != SLIDEANIM )
		{//hit, thrown, a special move
			Slide_End( "another animation" );
			return qfalse;
		}
		if ( pm->cmd.upmove > 0 )
		{
			Slide_End( "jump" );
			return qfalse;
		}
		if ( !( ps->pm_flags&PMF_DUCKED ) )
		{
			Slide_End( "key released" );
			return qfalse;
		}
	}
	else
	{
		if ( !ground )
		{
			if ( slide.held && level.time - ps->lastOnGround > 100 )
			{//a landing goes on as a slide
				slide.fresh = qtrue;
			}
			return qfalse;
		}
		if ( !slide.held )
		{
			return qfalse;
		}
		if ( !Slide_CanStart() )
		{
			if ( !PM_InRoll( ps ) && level.time - slide.pressTime > 200 )
			{//just crouching, so no slide may start later on its own
				slide.fresh = qfalse;
			}
			return qfalse;
		}
		Slide_Start();
		slide.groundTime = level.time;
	}

	if ( !ground )
	{//a stair or a bump
		if ( level.time - slide.groundTime > SLIDE_AIR_TIME )
		{
			Slide_End( "in the air" );
			PM_SetAnim( pm, SETANIM_LEGS, BOTH_INAIR1, SETANIM_FLAG_OVERRIDE, 300 );
			slide.fresh = slide.held;
		}
		else
		{
			Slide_Anim( 150 );
		}
		return qfalse;
	}
	slide.groundTime = level.time;
	Slide_Move();
	if ( sqrt( ps->velocity[0] * ps->velocity[0] + ps->velocity[1] * ps->velocity[1] ) < Slide_RunSpeed() * SLIDE_STOP )
	{
		Slide_End( "slow" );
		return qtrue;
	}
	Slide_Anim( 150 );
	if ( ps->weapon == WP_SABER )
	{//usual swings, not the ones of a crouching player
		pm->cmd.upmove = 0;
	}
	return qtrue;
}

qboolean PM_CrouchSlideBody( const gentity_t *ent, vec3_t forward, vec3_t up, vec3_t shift )
{
	vec3_t right;

	if ( ent != player || !ent || !ent->client || !PM_CrouchSlideActive( &ent->client->ps ) )
	{
		return qfalse;
	}
	VectorClear( shift );
	//into the turns, and never quite still
	VectorSet( right, slide.dir[1], -slide.dir[0], 0 );
	VectorMA( slide.normal, -0.22f * slide.lean + 0.02f * sin( level.time * 0.011f ), right, up );
	VectorMA( up, 0.02f * sin( level.time * 0.017f ), slide.dir, up );
	VectorNormalize( up );
	VectorMA( slide.dir, -DotProduct( slide.dir, up ), up, forward );
	VectorNormalize( forward );
	return qtrue;
}
