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
// Nothing happens until it is clear which of the two it is, so a roll never shows a piece of a slide.
//
// The slide starts with a small push and mostly keeps its direction. On flat ground it is over after about
// a second: the slower and the longer it goes, the harder the ground brakes. Downhill it goes on. Only the
// legs and the body belong to it, the arms stay free for the saber, guns, blocking and the Force.
//
// The roll takes the speed the player already has, adds a burst in any of the eight directions of the keys and
// carries it along. The keys still steer it, and near the end any of them goes over to running, jumping or fighting.
//
// In the air: the key held through the landing slides, released around the landing it rolls.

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
extern cvar_t	*g_roll;
extern cvar_t	*g_rollBoost;
extern cvar_t	*g_rollFriction;
extern cvar_t	*g_rollTime;
extern cvar_t	*g_rollTurn;
extern cvar_t	*g_rollFree;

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
extern int		PM_AnimLength( int index, animNumber_t anim );

#define SLIDE_TAP				150		// ms, a key released sooner than this means a roll
#define SLIDE_LAND_WAIT			90		// ms after a landing with the key held, released in this time it is a roll
#define SLIDE_START				0.6f	// slower than this part of the running speed just crouches
#define SLIDE_STOP				0.4f	// here the momentum is gone and the player walks crouched
#define SLIDE_BOOST_ACCEL		1000.0f
#define SLIDE_BOOST_MAX			1.7f	// above this part of the running speed the push adds nothing
#define SLIDE_BOOST_PAUSE		1500	// ms before the next push
#define SLIDE_SPEED_MAX			600.0f
#define SLIDE_TURN				35.0f	// degrees per second
#define SLIDE_DRAG_SPEED		1.45f	// full speed, as a part of the running speed
#define SLIDE_DRAG_FAST			0.75f	// part of g_slideFriction at full speed
#define SLIDE_DRAG_SLOW			3.5f	// added to it with the square of the lost speed
#define SLIDE_DRAG_TIME			0.7f	// and it all grows by this much every second on flat ground
#define SLIDE_DRAG_SLOPE		0.12f	// on this slope (about 7 degrees) nothing brakes any more
#define SLIDE_BRAKE				500.0f
#define SLIDE_DOWNHILL			0.6f	// part of the gravity
#define SLIDE_UPHILL			0.35f
#define SLIDE_SNAP				10.0f	// stays on the ground where it falls away this much
#define SLIDE_AIR_TIME			350		// ms in the air before it is a fall
// rolling
#define ROLL_BOOST_ACCEL		2000.0f
#define ROLL_SPEED_MAX			1.65f	// the burst does not go above this part of the running speed
#define ROLL_BRAKE				450.0f	// the keys pointing back
#define ROLL_BRAKE_STOP			60.0f	// not slower than this
#define ROLL_SPEED_UP			500.0f	// the keys pointing on, up to the running speed
#define ROLL_LAND_EARLY			400		// ms, a key released this long before the landing still rolls
#define ROLL_LAND_LATE			700		// ms, a roll this long after a fall still softens it
#define ROLL_SAFE_FROM			0.2f	// between these parts of the roll nothing can hit the player
#define ROLL_SAFE_TO			0.8f

// Not in playerState_t on purpose, that would break the saved games.
static struct
{
	int			lastTime;
	qboolean	held;		// the key
	int			heldTime;	// ms, level.time only moves in steps of 50
	int			pressForward, pressRight;
	qboolean	fresh;		// this press has not been used yet
	qboolean	wait;		// a tap or a hold?
	int			waitTime;	// ms left to find out
	qboolean	waitLow;	// landed with the key held, so stays low meanwhile
	qboolean	softened;	// this landing already hurts less, a roll gives nothing more back
	qboolean	roll;
	int			tapTime;	// released in the air, for the landing

	qboolean	active;
	int			groundTime;
	int			boostTime;
	float		boostTo;
	float		flatTime;	// seconds
	vec3_t		dir;		// level
	vec3_t		normal;
	float		lean;		// into a turn
	int			dustTime;
} slide;

static struct
{
	qboolean	active;
	int			anim;
	int			startTime;
	int			time;
	float		boostTo;
	vec3_t		dir;		// level

	int			fallTime;	// the last fall that hurt
	int			fallDamage;
} roll;

static void Slide_Debug( const char *what )
{
	if ( g_slideDebug->integer )
	{
		const float *v = pm->ps->velocity;
		gi.Printf( "slide %d: %s, speed %.0f, at %.0f %.0f %.0f\n", level.time, what,
			sqrt( v[0] * v[0] + v[1] * v[1] ), pm->ps->origin[0], pm->ps->origin[1], pm->ps->origin[2] );
	}
}

static qboolean Roll_FellHard( void );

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

	if ( !slide.held || !slide.fresh || slide.wait || pm->cmd.forwardmove < 0 || VectorNormalize( dir ) < Slide_RunSpeed() * SLIDE_START )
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
		memset( &roll, 0, sizeof( roll ) );
	}
	slide.lastTime = level.time;

	const qboolean held = (qboolean)( pm->cmd.upmove < 0 );

	if ( held && !slide.held )
	{
		slide.heldTime = 0;
		slide.pressForward = pm->cmd.forwardmove;
		slide.pressRight = pm->cmd.rightmove;
		slide.fresh = qtrue;
		slide.held = qtrue;
		slide.wait = (qboolean)( pm->ps->groundEntityNum != ENTITYNUM_NONE
			&& ( Slide_CanStart() || ( Roll_FellHard() && ( pm->cmd.forwardmove || pm->cmd.rightmove ) && Slide_Allowed() ) ) );
		slide.waitTime = SLIDE_TAP;
		slide.waitLow = qfalse;
	}
	else if ( !held && slide.held && !pm->cmd.upmove )
	{
		if ( pm->ps->groundEntityNum == ENTITYNUM_NONE )
		{
			if ( g_slide->integer && !slide.active )
			{
				slide.tapTime = level.time;
			}
		}
		else if ( slide.wait )
		{//gets low, the roll comes in this very frame
			slide.roll = qtrue;
			pm->cmd.upmove = -127;
		}
	}
	if ( held )
	{
		slide.heldTime += pml.msec;
		slide.waitTime -= pml.msec;
	}
	if ( !held || slide.waitTime < 0 )
	{
		slide.wait = qfalse;
	}
	if ( slide.wait && !slide.waitLow )
	{//just runs on
		pm->cmd.upmove = 0;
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
	slide.flatTime = 0;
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

// What the slope adds to the speed in a second
static float Slide_Slope( const vec3_t dir )
{
	const float *normal = pml.groundTrace.plane.normal;

	return pm->ps->gravity * normal[2] * ( dir[0] * normal[0] + dir[1] * normal[1] );
}

// Along the ground, also where it falls away a bit
static void Slide_Along( const vec3_t dir, float speed )
{
	playerState_t	*ps = pm->ps;
	const float		*normal = pml.groundTrace.plane.normal;
	vec3_t			move;

	VectorCopy( dir, move );
	move[2] = -DotProduct( dir, normal ) / Q_max( 0.3f, normal[2] );
	VectorNormalize( move );
	VectorScale( move, speed, ps->velocity );
	PM_StepSlideMove( 0 );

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

	//the keys only bend the way a little, the speed stays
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

	const float slope = Slide_Slope( slide.dir );
	//1 on flat ground and uphill, 0 on a real slope
	const float flat = Com_Clamp( 0.0f, 1.0f, 1.0f - slope / ( ps->gravity * SLIDE_DRAG_SLOPE ) );

	//the push, then the ground brakes
	if ( slide.boostTo > 0 && level.time - slide.boostTime < 400 && speed < slide.boostTo )
	{
		speed = Q_min( slide.boostTo, speed + SLIDE_BOOST_ACCEL * dt );
	}
	else
	{
		const float lost = Q_max( 0.0f, 1.0f - speed / ( Slide_RunSpeed() * SLIDE_DRAG_SPEED ) );
		const float drag = ( SLIDE_DRAG_FAST + SLIDE_DRAG_SLOW * lost * lost ) * ( 1.0f + SLIDE_DRAG_TIME * slide.flatTime );

		slide.boostTo = 0;
		speed -= Q_max( 0.0f, g_slideFriction->value ) * drag * flat * dt;
		slide.flatTime = flat > 0 ? slide.flatTime + flat * dt : Q_max( 0.0f, slide.flatTime - 2.0f * dt );
	}
	//slopes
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
	Slide_Along( slide.dir, speed );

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

/*
===============
Rolling
===============
*/
static qboolean Roll_FellHard( void )
{
	return (qboolean)( roll.fallDamage > 0 && level.time >= roll.fallTime && level.time - roll.fallTime < ROLL_LAND_LATE );
}

void PM_PlayerFellHard( int damage )
{
	if ( slide.softened )
	{
		return;
	}
	roll.fallTime = level.time;
	roll.fallDamage = damage;
	if ( g_slideDebug->integer )
	{
		gi.Printf( "fall %d: damage %d, health %d\n", level.time, damage, player->health );
	}
}

// Which way, and with which animation? Between two directions the body turns and uses the nearest one.
qboolean PM_PlayerRollDir( vec3_t dir, int *anim )
{
	const playerState_t *ps = pm->ps;

	if ( !Slide_IsPlayer( ps ) || !g_roll->integer )
	{
		return qfalse;
	}

	const vec3_t	angles = { 0, ps->viewangles[YAW], 0 };
	vec3_t			forward, right;

	AngleVectors( angles, forward, right, NULL );
	VectorScale( forward, pm->cmd.forwardmove, dir );
	VectorMA( dir, pm->cmd.rightmove, right, dir );
	if ( VectorNormalize( dir ) <= 0 )
	{
		return qfalse;
	}
	*anim = pm->cmd.forwardmove > 0 ? BOTH_ROLL_F : pm->cmd.forwardmove < 0 ? BOTH_ROLL_B : pm->cmd.rightmove > 0 ? BOTH_ROLL_R : BOTH_ROLL_L;
	return qtrue;
}

// Before the animation starts, because its speed depends on this
void PM_PlayerRollStart( const vec3_t dir, int anim )
{
	const playerState_t	*ps = pm->ps;
	const float			run = Slide_RunSpeed();
	const float			speed = Q_max( run, DotProduct( ps->velocity, dir ) );

	roll.active = qtrue;
	roll.anim = anim;
	roll.startTime = level.time;
	roll.time = Com_Clampi( 300, 3000, g_rollTime->integer );
	roll.boostTo = Q_max( speed, Q_min( speed + run * g_rollBoost->value, run * ROLL_SPEED_MAX ) );
	VectorCopy( dir, roll.dir );
	if ( Roll_FellHard() && player->health > 0 )
	{//rolled off a part of the fall
		const int back = Q_min( roll.fallDamage / 2, ps->stats[STAT_MAX_HEALTH] - player->health );

		if ( back > 0 )
		{
			player->health += back;
			pm->ps->stats[STAT_HEALTH] = player->health;
		}
		if ( g_slideDebug->integer )
		{
			gi.Printf( "roll %d: fall damage %d, given back %d\n", level.time, roll.fallDamage, back );
		}
	}
	roll.fallDamage = 0;
}

float PM_PlayerRollAnimSpeed( const gentity_t *ent, int anim )
{
	if ( ent != player || !roll.active || anim != roll.anim || level.time - roll.startTime > 50 )
	{
		return 1.0f;
	}
	return PM_AnimLength( ent->client->clientInfo.animFileIndex, (animNumber_t)anim ) / (float)roll.time;
}

int PM_PlayerRollTime( void )
{
	return roll.time;
}

qboolean PM_PlayerRollSteers( const playerState_t *ps )
{
	return (qboolean)( roll.active && Slide_IsPlayer( ps ) && ps->legsAnim == roll.anim && ps->legsAnimTimer > 0 );
}

// All keys released together still means the way they pointed, and no key at all the way the player flies
static qboolean Roll_Try( void )
{
	const usercmd_t	cmd = pm->cmd;
	const float		*velocity = pm->ps->velocity;

	if ( !pm->cmd.forwardmove && !pm->cmd.rightmove && slide.heldTime < 300 )
	{
		pm->cmd.forwardmove = slide.pressForward;
		pm->cmd.rightmove = slide.pressRight;
	}
	if ( !pm->cmd.forwardmove && !pm->cmd.rightmove && velocity[0] * velocity[0] + velocity[1] * velocity[1] > 80 * 80 )
	{
		const vec3_t	angles = { 0, pm->ps->viewangles[YAW], 0 };
		vec3_t			dir = { velocity[0], velocity[1], 0 }, forward, right;

		VectorNormalize( dir );
		AngleVectors( angles, forward, right, NULL );
		pm->cmd.forwardmove = (signed char)( 127 * DotProduct( dir, forward ) );
		pm->cmd.rightmove = (signed char)( 127 * DotProduct( dir, right ) );
	}

	const qboolean rolled = PM_TryRoll();

	if ( rolled )
	{
		AddSoundEvent( pm->gent, pm->ps->origin, 128, AEL_MINOR, qtrue, qtrue );
	}
	pm->cmd = cmd;
	return rolled;
}

qboolean PM_CrouchLanding( void )
{
	slide.softened = qfalse;
	if ( !Slide_IsPlayer( pm->ps ) || !g_slide->integer )
	{
		return qfalse;
	}
	if ( slide.held && !slide.active )
	{//not clear yet, released in a moment it is still a roll
		const qboolean tap = (qboolean)( slide.heldTime <= SLIDE_TAP );

		slide.fresh = qtrue;
		slide.wait = qfalse;
		if ( !tap && !Slide_CanStart() )
		{
			return qfalse;
		}
		slide.wait = qtrue;
		slide.waitTime = Q_max( SLIDE_LAND_WAIT, SLIDE_TAP - slide.heldTime );
		//the speed of the flight goes into the slide or the roll
		pm->ps->pm_flags &= ~PMF_ALL_TIMES;
		pm->ps->pm_flags |= PMF_TIME_NOFRICTION;
		pm->ps->pm_time = slide.waitTime;
		slide.waitLow = slide.softened = (qboolean)!tap;
		if ( !tap )
		{//no steps in between
			pm->ps->legsAnimTimer = Q_max( pm->ps->legsAnimTimer, slide.waitTime );
		}
		return slide.softened;
	}
	if ( !slide.held && slide.tapTime && level.time - slide.tapTime < ROLL_LAND_EARLY )
	{
		slide.tapTime = 0;
		return (qboolean)( Slide_Allowed() && Roll_Try() );
	}
	return qfalse;
}

qboolean PM_CrouchWaiting( void )
{
	return (qboolean)( slide.wait && Slide_IsPlayer( pm->ps ) );
}

// Near the end the player is back on their feet, so whatever the keys want goes first
static qboolean Roll_Free( void )
{
	const playerState_t	*ps = pm->ps;
	const qboolean		attack = (qboolean)( ( pm->cmd.buttons&( BUTTON_ATTACK|BUTTON_ALT_ATTACK ) ) != 0 );

	if ( g_rollFree->value >= 1 || roll.time - ps->legsAnimTimer < roll.time * Q_max( 0.3f, g_rollFree->value ) )
	{
		return qfalse;
	}
	if ( attack && ps->weapon == WP_SABER && roll.anim == BOTH_ROLL_F && ps->legsAnimTimer > 150 )
	{//the stab at the end of a roll
		return qfalse;
	}
	return (qboolean)( attack || pm->cmd.forwardmove || pm->cmd.rightmove || pm->cmd.upmove > 0 );
}

// The keys bend the way, brake or keep up the speed
static float Roll_Steer( float speed )
{
	const float		dt = pml.frametime;
	const vec3_t	angles = { 0, pm->ps->viewangles[YAW], 0 };
	vec3_t			forward, right, wish;

	AngleVectors( angles, forward, right, NULL );
	VectorScale( forward, pm->cmd.forwardmove, wish );
	VectorMA( wish, pm->cmd.rightmove, right, wish );
	if ( g_rollTurn->value <= 0 || VectorNormalize( wish ) <= 0 )
	{
		return speed;
	}

	const float along = DotProduct( wish, roll.dir );
	const float angle = AngleNormalize180( vectoyaw( wish ) - vectoyaw( roll.dir ) );

	if ( fabs( angle ) < 150 )
	{//straight back only brakes
		const float		most = g_rollTurn->value * dt;
		const vec3_t	turned = { 0, vectoyaw( roll.dir ) + Com_Clamp( -most, most, angle * Q_min( 1.0f, 12.0f * dt ) ), 0 };

		AngleVectors( turned, roll.dir, NULL, NULL );
	}
	if ( along < 0 )
	{
		return Q_max( Q_min( speed, ROLL_BRAKE_STOP ), speed + along * ROLL_BRAKE * dt );
	}
	return Q_max( speed, Q_min( Slide_RunSpeed(), speed + along * ROLL_SPEED_UP * dt ) );
}

static qboolean Roll_Move( void )
{
	playerState_t	*ps = pm->ps;
	const float		dt = pml.frametime;

	if ( ps->legsAnim != roll.anim || !ps->legsAnimTimer || level.time < roll.startTime )
	{
		roll.active = qfalse;
		Slide_Debug( "roll over" );
		return qfalse;
	}
	if ( Roll_Free() )
	{
		roll.active = qfalse;
		ps->legsAnimTimer = 0;
		if ( ps->torsoAnim == roll.anim )
		{
			ps->torsoAnimTimer = 0;
		}
		ps->weaponTime = 0;
		Slide_Debug( "roll left" );
		return qfalse;
	}
	if ( ps->groundEntityNum == ENTITYNUM_NONE || !pml.walking )
	{
		roll.boostTo = 0;
		return qfalse;
	}
	PM_ClipVelocity( ps->velocity, pml.groundTrace.plane.normal, ps->velocity, OVERCLIP );
	float speed = VectorLength( ps->velocity );

	if ( roll.boostTo > 0 && level.time - roll.startTime < 250 && speed < roll.boostTo )
	{
		speed = Q_min( roll.boostTo, Q_max( speed, DotProduct( ps->velocity, roll.dir ) ) + ROLL_BOOST_ACCEL * dt );
	}
	else
	{
		vec3_t dir = { ps->velocity[0], ps->velocity[1], 0 };

		roll.boostTo = 0;
		if ( VectorNormalize( dir ) > 30 )
		{//walls bend it
			VectorCopy( dir, roll.dir );
		}
		speed = Roll_Steer( speed - Q_max( 0.0f, g_rollFriction->value ) * dt );
	}
	const float slope = Slide_Slope( roll.dir );

	speed += slope * ( slope > 0 ? SLIDE_DOWNHILL : SLIDE_UPHILL ) * dt;
	Slide_Along( roll.dir, Com_Clamp( 0.0f, SLIDE_SPEED_MAX, speed ) );
	if ( g_slideDebug->integer > 1 )
	{
		Slide_Debug( "roll" );
	}
	return qtrue;
}

qboolean PM_PlayerRollSafe( void )
{
	const float part = ( level.time - roll.startTime ) / (float)Q_max( 1, roll.time );

	return (qboolean)( roll.active && part >= ROLL_SAFE_FROM && part <= ROLL_SAFE_TO
		&& player && player->client && player->client->ps.legsAnim == roll.anim && player->client->ps.legsAnimTimer > 0 );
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
		if ( ground && !slide.active && !PM_InRoll( ps ) )
		{
			Roll_Try();
		}
	}
	if ( roll.active )
	{
		return Roll_Move();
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
		if ( !slide.held || slide.wait )
		{
			return qfalse;
		}
		if ( !Slide_CanStart() )
		{
			if ( !PM_InRoll( ps ) && slide.heldTime > 200 )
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

	if ( ent != player || !ent || !ent->client )
	{
		return qfalse;
	}
	VectorClear( shift );
	if ( roll.active && ent->client->ps.legsAnim == roll.anim && ent->client->ps.legsAnimTimer > 0 )
	{//rolls where it goes, wherever the player looks
		VectorSet( up, 0, 0, 1 );
		switch ( roll.anim )
		{
		case BOTH_ROLL_B:
			VectorScale( roll.dir, -1, forward );
			break;
		case BOTH_ROLL_R:
			VectorSet( forward, -roll.dir[1], roll.dir[0], 0 );
			break;
		case BOTH_ROLL_L:
			VectorSet( forward, roll.dir[1], -roll.dir[0], 0 );
			break;
		default:
			VectorCopy( roll.dir, forward );
			break;
		}
		return qtrue;
	}
	if ( !PM_CrouchSlideActive( &ent->client->ps ) )
	{
		return qfalse;
	}
	//into the turns, and never quite still
	VectorSet( right, slide.dir[1], -slide.dir[0], 0 );
	VectorMA( slide.normal, -0.22f * slide.lean + 0.02f * sin( level.time * 0.011f ), right, up );
	VectorMA( up, 0.02f * sin( level.time * 0.017f ), slide.dir, up );
	VectorNormalize( up );
	VectorMA( slide.dir, -DotProduct( slide.dir, up ), up, forward );
	VectorNormalize( forward );
	return qtrue;
}
