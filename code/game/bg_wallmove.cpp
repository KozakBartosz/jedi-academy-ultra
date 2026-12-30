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

// bg_wallmove.cpp -- the player runs on walls, holds on to them, jumps off and climbs over ledges
//
// The original wall run is an animation that carries the player along. Here the player really moves:
// a jump against a wall with enough speed sticks to it, the speed stays, gravity comes back slowly
// and the jump key throws the player off towards the next wall. The numbers started as the ones of
// Titanfall 2 (1.75 s, 1.4 of the running speed, 205 out and 230 up under its lower gravity).

#include "../cgame/cg_local.h"
#include "g_local.h"
#include "bg_local.h"
#include "bg_public.h"
#include "anims.h"
#include "wp_saber.h"
#include "g_functions.h"
#include "bg_wallmove.h"
#include "g_skilltree.h"

extern float	forceJumpHeight[];
extern cvar_t	*g_wallRun;
extern cvar_t	*g_wallRunTime;
extern cvar_t	*g_wallRunSpeed;
extern cvar_t	*g_wallRunMin;
extern cvar_t	*g_wallRunDelay;
extern cvar_t	*g_wallRunForce;
extern cvar_t	*g_wallRunDebug;
extern cvar_t	*g_ledgeClimb;

extern qboolean PM_InKnockDown( playerState_t *ps );
extern qboolean PM_InRoll( playerState_t *ps );
extern qboolean PM_KickingAnim( int anim );
extern qboolean PM_InCartwheel( int anim );
extern qboolean PM_InButterfly( int anim );
extern qboolean PM_SaberInSpecialAttack( int anim );
extern qboolean PM_SaberInKata( saberMoveName_t saberMove );
extern qboolean PM_SuperBreakLoseAnim( int anim );
extern qboolean PM_SuperBreakWinAnim( int anim );
extern qboolean PM_InDeathAnim( void );
extern qboolean PM_RidingVehicle( void );
extern void		PM_SetAnim( pmove_t *pm, int setAnimParts, int anim, int setAnimFlags, int blendTime );
extern void		WP_ForcePowerDrain( gentity_t *self, forcePowers_t forcePower, int overrideAmt );
extern qboolean WP_PlayerDashLeap( const playerState_t *ps );

// running
#define WALLRUN_ACCEL			1400.0f	// how fast the speed on the wall is reached
#define WALLRUN_SLOWDOWN		400.0f	// how fast a dash or no key slows down
#define WALLRUN_BRAKE			1200.0f	// key pressed against the run
#define WALLRUN_RISE_MAX		225.0f	// a jump carries on up the wall this fast at most
#define WALLRUN_RISE_DECEL		360.0f
#define WALLRUN_FALL_STOP		1400.0f	// how fast the wall stops a fall
#define WALLRUN_GRAVITY_AT		0.5f	// part of the time without gravity
#define WALLRUN_STAY			0.4f	// slower than this part of the running speed falls off
#define WALLRUN_SLOW_TIME		150		// ms
#define WALLRUN_ENTRY_ALONG		0.5f	// at least this part of the speed must go along the wall
#define WALLRUN_ENTRY_KEEP		0.85f	// how much of the speed a turn into the wall keeps
#define WALLRUN_CORNER			0.64f	// cosine of the sharpest corner to run around
#define WALLRUN_LEAVE			0.77f	// pushing away from the wall more than this lets go of it
#define WALLRUN_CLIMB_SPEED		300.0f	// straight up, like in the original
#define WALLRUN_CLIMB_ACCEL		1500.0f
#define WALLRUN_CLIMB_FROM		0.72f	// pushing against the wall more than this turns the run upwards
#define WALLRUN_CLIMB_FULL		0.96f	// and from here on it goes straight up
#define WALLRUN_CLIMB_BEND		70.0f
#define WALLRUN_LOOK_FROM		12.0f	// looking up more than this does the same
#define WALLRUN_LOOK_FULL		50.0f
#define WALLRUN_CATCH_RISE		350.0f	// a faster Force jump next to a wall just goes on
#define WALLRUN_COYOTE			120		// ms over a gap in the wall
#define WALLRUN_PULL			230.0f	// speed towards a wall that is almost reached
#define WALLRUN_REACH			12.0f
#define WALLRUN_REACH_STAY		24.0f
#define WALLRUN_HEIGHT			20.0f	// over the ground
#define WALLRUN_HEIGHT_FALL		40.0f	// the same without a jump, so stepping off a kerb is not enough
#define WALLRUN_NEAR			0.1f	// seconds to the wall, the view starts to lean
#define WALLRUN_FAR				0.25f	// and the keys start to pull towards it
#define WALLRUN_NO_FORCE		3		// without the Force the time on a wall passes this many times faster
#define WALLRUN_FORCE_PAUSE		200		// ms without new Force after a wall
#define WALLRUN_SAME_LOWER		12.0f	// the same wall again only this much lower
// jumping off
#define WALLJUMP_OUT			275.0f
#define WALLJUMP_UP				300.0f
#define WALLJUMP_UP_LEAST		180.0f	// at the height limit
#define WALLJUMP_WISH			110.0f
#define WALLJUMP_PAUSE			150		// ms before the next wall
#define WALLJUMP_TIME			900
#define WALLJUMP_EARLY			50		// ms on the wall at least, when jump was pressed too early
#define WALLJUMP_EARLY_HOLD		220		// ms, still pressed after this means holding on
#define WALLJUMP_GRAVITY		0.8f
#define WALLJUMP_GRAVITY_HELD	0.6f
// holding on
#define WALLHOLD_REACH			20.0f
#define WALLHOLD_TIME_MIN		90
#define WALLHOLD_TIME			900		// ms before it starts to slip
#define WALLHOLD_TIME_MAX		2200
#define WALLHOLD_SLIP			140.0f
#define WALLHOLD_OUT			270.0f
#define WALLHOLD_UP				320.0f
// ledges
#define LEDGE_LOW				14.0f	// over the feet, lower ones are just stepped on
#define LEDGE_HIGH				86.0f
#define LEDGE_HANDS				36.0f	// from here on the hands are needed
#define LEDGE_REACH				10.0f
#define LEDGE_TIME_LOW			170
#define LEDGE_TIME_HIGH			470

typedef enum
{
	WALL_NONE,
	WALL_RUN,
	WALL_HOLD,
	WALL_CLIMB
} wallMoveType_t;

// Not in playerState_t on purpose, that would break the saved games.
static struct
{
	wallMoveType_t	type;
	int				lastTime;
	float			time;			// ms since it started
	float			force;			// used, but not paid for yet, less than a point
	int				touchTime;		// when the wall was there for the last time
	vec3_t			normal;			// out of the wall, level
	vec3_t			dir;			// along the wall
	int				side;			// 1 = wall on the right, -1 left, 0 in front or behind
	float			angle;			// of the run, 0 = level, 90 = straight up
	float			slowTime;
	int				soonTime;		// a run is about to start
	qboolean		early;			// jump was pressed a moment before the wall
	float			airSpeed;		// speed and direction just before the wall
	int				airTime;
	vec3_t			airDir;
	qboolean		sameWall;		// was already here since the ground, no running up again
	float			animSpeed;
	float			bodyYaw;
	float			distance;		// from the middle of the player to the wall
	int				anim;

	int				groundTime;
	qboolean		jumped;			// left the ground with a jump, or already was on a wall
	qboolean		lastWall;		// the last wall since the ground
	float			tired;			// ms taken from the run by the walls before, only with the skill tree
	vec3_t			lastNormal;
	float			lastHeight;
	int				jumpTime;
	qboolean		jumpFlight;		// between a jump off a wall and whatever comes next
	float			tilt;			// before touching the wall

	vec3_t			climbFrom;
	vec3_t			climbTo;
	int				climbTime;
	float			climbSpeed;
	qboolean		climbHands;
} wallMove;

static void WallMove_Debug( const char *what )
{
	if ( g_wallRunDebug->integer )
	{
		const float *v = pm->ps->velocity;
		gi.Printf( "wall %d: %s, force %d, speed %.0f up %.0f, height %.0f, time %.0f, normal %.2f %.2f, at %.0f %.0f %.0f\n", level.time, what, pm->ps->forcePower,
			sqrt( v[0] * v[0] + v[1] * v[1] ), v[2], pm->ps->origin[2] - pm->ps->forceJumpZStart, wallMove.time,
			wallMove.normal[0], wallMove.normal[1], pm->ps->origin[0], pm->ps->origin[1], pm->ps->origin[2] );
	}
}

static qboolean WallMove_IsPlayer( const playerState_t *ps )
{
	return (qboolean)( player && player->client && ps == &player->client->ps );
}

qboolean PM_WallMoveEnabled( const playerState_t *ps )
{
	return (qboolean)( g_wallRun->integer && WallMove_IsPlayer( ps ) );
}

qboolean PM_WallMoveActive( const playerState_t *ps )
{
	return (qboolean)( wallMove.type != WALL_NONE && WallMove_IsPlayer( ps ) && level.time - wallMove.lastTime < 300 && level.time >= wallMove.lastTime );
}

qboolean PM_WallRunning( const playerState_t *ps )
{
	return (qboolean)( wallMove.type == WALL_RUN && PM_WallMoveActive( ps ) );
}

qboolean PM_WallMoveAnim( int anim )
{
	switch ( anim )
	{
	case WALLANIM_RUN:
	case WALLANIM_RUN_SABER:
	case WALLANIM_CLIMB:
	case BOTH_FORCEWALLHOLD_FORWARD:
	case BOTH_FORCEWALLHOLD_LEFT:
	case BOTH_FORCEWALLHOLD_BACK:
	case BOTH_FORCEWALLHOLD_RIGHT:
	case BOTH_FORCEWALLRELEASE_FORWARD:
	case BOTH_FORCEWALLRELEASE_LEFT:
	case BOTH_FORCEWALLRELEASE_BACK:
	case BOTH_FORCEWALLRELEASE_RIGHT:
		return qtrue;
	}
	return qfalse;
}

// Between two walls, drawn with the knees up and not with the arms spread
qboolean PM_WallJumpFlight( const playerState_t *ps )
{
	return (qboolean)( wallMove.jumpFlight && WallMove_IsPlayer( ps ) );
}

// Lower gravity makes the way to the next wall longer without making the jump higher than usual
float PM_WallJumpGravity( const playerState_t *ps )
{
	if ( !wallMove.jumpFlight || !WallMove_IsPlayer( ps ) || level.time - wallMove.jumpTime > WALLJUMP_TIME )
	{
		return 1.0f;
	}
	return ( ps->pm_flags&PMF_JUMP_HELD ) ? WALLJUMP_GRAVITY_HELD : WALLJUMP_GRAVITY;
}

// The steps follow the real speed, but only roughly: every change cuts off the blending from the
// animation before, which looks like a jerk.
float PM_WallAnimSpeed( const gentity_t *ent, int anim )
{
	if ( ent != player || ( anim != WALLANIM_RUN && anim != WALLANIM_RUN_SABER ) )
	{
		return 1.0f;
	}
	const float wanted = Com_Clamp( 0.8f, 1.4f, VectorLength( ent->client->ps.velocity ) / 230.0f );

	if ( wallMove.animSpeed <= 0 )
	{//the speed that will be reached in a moment
		wallMove.animSpeed = Com_Clamp( 0.8f, 1.4f, g_speed->value * g_playerSpeed->value * g_wallRunSpeed->value / 230.0f );
	}
	else if ( wallMove.time > 400 && fabs( wanted - wallMove.animSpeed ) > 0.25f )
	{
		wallMove.animSpeed = wanted;
	}
	return wallMove.animSpeed;
}

// Only the running animations loop without a jerk, the ones of the original wall runs do
// not. The body is turned in PM_WallMoveBody, so one of them is enough for all directions.
static qboolean WallMove_AnimsReady( void )
{
	const int index = pm->gent->client->clientInfo.animFileIndex;

	if ( index < 0 || index >= level.numKnownAnimFileSets )
	{
		return qfalse;
	}

	animation_t *anims = level.knownAnimFileSets[index].animations;

	if ( anims[BOTH_RUN1].numFrames < 10 || anims[BOTH_RUN2].numFrames < 10 || anims[BOTH_FORCE_GETUP_F2].numFrames < 40 )
	{//not a human
		return qfalse;
	}
	if ( !anims[WALLANIM_RUN].numFrames )
	{
		anims[WALLANIM_RUN] = anims[BOTH_RUN1];
	}
	if ( !anims[WALLANIM_RUN_SABER].numFrames )
	{
		anims[WALLANIM_RUN_SABER] = anims[BOTH_RUN2];
	}
	if ( !anims[WALLANIM_CLIMB].numFrames )
	{//hands on the edge, push up, legs follow
		anims[WALLANIM_CLIMB] = anims[BOTH_FORCE_GETUP_F2];
		anims[WALLANIM_CLIMB].firstFrame += 9;
		anims[WALLANIM_CLIMB].numFrames = 22;
		anims[WALLANIM_CLIMB].loopFrames = -1;
		anims[WALLANIM_CLIMB].frameLerp = 24;
	}
	return (qboolean)( anims[WALLANIM_RUN].firstFrame == anims[BOTH_RUN1].firstFrame );
}

// The skill tree lets the player run on walls without a Force jump
static int WallMove_Level( void )
{
	const int jump = Com_Clampi( FORCE_LEVEL_0, FORCE_LEVEL_3, pm->ps->forcePowerLevel[FP_LEVITATION] );

	return pm->gent ? Q_max( jump, G_SkillRank( pm->gent, SKILL_WALL_RUN ) ) : jump;
}

static qboolean WallMove_Allowed( void )
{
	playerState_t *ps = pm->ps;

	if ( ps->clientNum || !pm->gent || pm->gent != player || !pm->gent->client || !PM_WallMoveEnabled( ps ) )
	{
		return qfalse;
	}
	if ( ps->pm_type != PM_NORMAL
		|| pm->gent->health <= 0
		|| in_camera
		|| ps->gravity <= 0
		|| ps->stasisTime > level.time
		|| ( ps->viewEntity > 0 && ps->viewEntity < ENTITYNUM_WORLD )
		|| ( ps->eFlags&(EF_LOCKED_TO_WEAPON|EF_IN_ATST|EF_HELD_BY_RANCOR|EF_HELD_BY_WAMPA|EF_HELD_BY_SAND_CREATURE|EF_FORCE_GRIPPED|EF_FORCE_DRAINED) )
		|| WallMove_Level() < FORCE_LEVEL_1
		|| ( pm->gent->flags&FL_LOCK_PLAYER_WEAPONS )//the scripts took the Force away
		|| ( ps->pm_flags&(PMF_TRIGGER_PUSHED|PMF_TIME_WATERJUMP) )
		|| ps->saberLockTime > level.time
		|| pm->waterlevel > 1
		|| ( pm->watertype&CONTENTS_LADDER )
		|| cg.zoomMode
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
			|| PM_SaberInSpecialAttack( ps->legsAnim )
			|| ( ( ps->legsAnim == BOTH_FORCELONGLEAP_START || ps->legsAnim == BOTH_FORCELONGLEAP_ATTACK ) && !WP_PlayerDashLeap( ps ) ) ) )
	{//busy with the whole body
		return qfalse;
	}
	return WallMove_AnimsReady();
}

static qboolean WallMove_SaberAllows( int flag )
{
	return (qboolean)( pm->ps->weapon != WP_SABER
		|| ( !( pm->ps->saber[0].saberFlags&flag ) && ( !pm->ps->dualSabers || !( pm->ps->saber[1].saberFlags&flag ) ) ) );
}

// Is there a wall to run on in this direction? Only what can be seen, not the invisible clip brushes.
static qboolean WallMove_Trace( const vec3_t start, const vec3_t dir, float dist, float half, float low, float high, trace_t *trace, vec3_t normal )
{
	vec3_t mins = { -half, -half, low }, maxs = { half, half, high }, end;

	VectorMA( start, dist, dir, end );
	pm->trace( trace, start, mins, maxs, end, pm->ps->clientNum, CONTENTS_SOLID, (EG2_Collision)0, 0 );
	if ( trace->allsolid || trace->startsolid || trace->fraction >= 1.0f
		|| trace->plane.normal[2] < -0.25f || trace->plane.normal[2] > MAX_WALL_RUN_Z_NORMAL
		|| ( trace->surfaceFlags&(SURF_SKY|SURF_NOIMPACT) ) )
	{
		return qfalse;
	}
	if ( trace->entityNum != ENTITYNUM_WORLD )
	{
		const gentity_t *other = &g_entities[trace->entityNum];
		if ( trace->entityNum >= ENTITYNUM_WORLD || other->client || other->s.solid != SOLID_BMODEL || !VectorCompare( other->s.pos.trDelta, vec3_origin ) )
		{
			return qfalse;
		}
	}
	VectorSet( normal, trace->plane.normal[0], trace->plane.normal[1], 0 );
	return (qboolean)( VectorNormalize( normal ) > 0.0f );
}

// Walls have ledges and ornaments, one flat part next to the body is enough
static qboolean WallMove_Find( const vec3_t start, const vec3_t dir, float dist, trace_t *trace, vec3_t normal )
{
	static const float parts[][2] = { { -6, 24 }, { -14, 4 }, { 8, 30 }, { -4, 4 } };

	for ( int i = 0; i < (int)ARRAY_LEN( parts ); i++ )
	{
		if ( WallMove_Trace( start, dir, dist, 14, parts[i][0], parts[i][1], trace, normal ) )
		{
			return qtrue;
		}
	}
	return qfalse;
}

// Is it still there at this height?
static qboolean WallMove_Solid( const vec3_t normal, float dist, float low, float high )
{
	const vec3_t mins = { -3, -3, low }, maxs = { 3, 3, high };
	vec3_t	end, level;
	trace_t	trace;

	VectorMA( pm->ps->origin, -dist, normal, end );
	pm->trace( &trace, pm->ps->origin, mins, maxs, end, pm->ps->clientNum, CONTENTS_SOLID, (EG2_Collision)0, 0 );
	if ( trace.startsolid || trace.fraction >= 1.0f || fabs( trace.plane.normal[2] ) > 0.8f )
	{
		return qfalse;
	}
	VectorSet( level, trace.plane.normal[0], trace.plane.normal[1], 0 );
	VectorNormalize( level );
	return (qboolean)( DotProduct( level, normal ) > 0.85f );
}

// The real distance, the box of the player is wider at its corners
static void WallMove_Measure( void )
{
	trace_t	trace;
	vec3_t	in, normal;

	VectorScale( wallMove.normal, -1, in );
	if ( WallMove_Trace( pm->ps->origin, in, 48, 1, -4, 4, &trace, normal ) )
	{
		wallMove.distance = trace.fraction * 48 + 1;
	}
}

static void WallMove_Wish( vec3_t wish )
{
	const vec3_t angles = { 0, pm->ps->viewangles[YAW], 0 };
	vec3_t forward, right;

	AngleVectors( angles, forward, right, NULL );
	VectorScale( forward, pm->cmd.forwardmove, wish );
	VectorMA( wish, pm->cmd.rightmove, right, wish );
	VectorNormalize( wish );
}

static float WallMove_RunSpeed( void )
{
	return g_speed->value * Com_Clamp( 0.3f, 2.0f, g_playerSpeed->value );
}

static qboolean WallMove_JumpPressed( void )
{
	return (qboolean)( pm->cmd.upmove > 0 && !( pm->ps->pm_flags&PMF_JUMP_HELD ) );
}

static float WallMove_MaxHeight( void )
{
	return forceJumpHeight[WallMove_Level()];
}

// Full body unless the arms have something to do
static void WallMove_Anim( int anim, int blend, int hold )
{
	playerState_t	*ps = pm->ps;
	const qboolean	guard = WP_SaberGuardPose( pm->gent );
	const qboolean	armsFree = (qboolean)( ps->weaponTime <= 0
		&& !guard
		&& ( ps->torsoAnim == anim || ps->torsoAnimTimer <= 0 || ps->torsoAnim == ps->legsAnim )
		&& ( ps->weapon == WP_SABER || ps->weapon == WP_MELEE || ps->weapon == WP_NONE )
		&& !( ps->weapon == WP_SABER && ps->saberMove != LS_READY && ps->saberMove != LS_NONE && ps->torsoAnim != ps->legsAnim ) );
	const int		parts = armsFree ? SETANIM_BOTH : SETANIM_LEGS;

	if ( guard && ps->torsoAnim == anim )
	{//holding the block, the blade goes up
		ps->torsoAnimTimer = 0;
	}
	PM_SetAnim( pm, parts, anim, SETANIM_FLAG_OVERRIDE, blend );
	if ( ps->legsAnim == anim )
	{
		ps->legsAnimTimer = hold;
	}
	if ( armsFree && ps->torsoAnim == anim )
	{
		ps->torsoAnimTimer = hold;
	}
	wallMove.anim = anim;
}

static void WallMove_AnimOnce( int anim, int blend )
{
	const int parts = ( pm->ps->weaponTime <= 0 && pm->ps->torsoAnim == pm->ps->legsAnim ) ? SETANIM_BOTH : SETANIM_LEGS;

	PM_SetAnim( pm, parts, anim, SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD, blend );
}

// Cheaper than a Force jump, but not free. Without the Force the player gets tired of the wall sooner.
static void WallMove_Pass( void )
{
	playerState_t *ps = pm->ps;

	wallMove.time += pml.msec;
	if ( g_wallRunForce->value <= 0 )
	{
		return;
	}
	wallMove.force += g_wallRunForce->value * pml.frametime * ( G_SkillRank( pm->gent, SKILL_WALL_RUN ) >= 2 ? 0.5f : 1.0f );

	const int points = (int)wallMove.force;

	if ( points > 0 )
	{
		wallMove.force -= points;
		WP_ForcePowerDrain( pm->gent, FP_LEVITATION, points );
	}
	if ( ps->forcePower <= 0 )
	{
		wallMove.time += pml.msec * ( WALLRUN_NO_FORCE - 1 );
	}
	ps->forcePowerRegenDebounceTime = Q_max( ps->forcePowerRegenDebounceTime, level.time + WALLRUN_FORCE_PAUSE );
}

static void WallMove_Remember( void )
{
	wallMove.lastWall = qtrue;
	VectorCopy( wallMove.normal, wallMove.lastNormal );
	wallMove.lastHeight = pm->ps->origin[2];
}

static void WallMove_Grab( void )
{//whatever carried the player so far is over
	playerState_t *ps = pm->ps;

	ps->pm_flags &= ~(PMF_JUMPING|PMF_SLOW_MO_FALL|PMF_STUCK_TO_WALL|PMF_ALL_TIMES|PMF_DUCKED);
	ps->pm_time = 0;
	ps->forcePowersActive &= ~(1<<FP_LEVITATION);
	ps->jumpZStart = ps->origin[2];
	if ( !ps->forceJumpZStart )
	{
		ps->forceJumpZStart = ps->origin[2];
	}
	if ( wallMove.lastWall && G_SkillTreeOn( pm->gent ) && G_SkillRank( pm->gent, SKILL_WALL_RUN ) < 3 )
	{//tired from the walls before, a half of what the first one gives is the least
		wallMove.tired = Q_min( wallMove.tired + wallMove.time * 0.5f, g_wallRunTime->value * 0.5f );
	}
	else
	{
		wallMove.tired = 0;
	}
	wallMove.time = 0;
	wallMove.touchTime = level.time;
	wallMove.jumped = qtrue;
	wallMove.jumpFlight = qfalse;
	wallMove.tilt = 0;
	WallMove_Measure();
}

static void WallMove_End( const char *why )
{
	const wallMoveType_t type = wallMove.type;

	if ( type == WALL_NONE )
	{
		return;
	}
	wallMove.early = qfalse;
	WallMove_Debug( why );
	if ( type != WALL_CLIMB )
	{
		WallMove_Remember();
	}
	wallMove.type = WALL_NONE;
	pm->ps->jumpZStart = pm->ps->origin[2];
	if ( pm->ps->legsAnim == wallMove.anim )
	{
		pm->ps->legsAnimTimer = 0;
	}
	if ( pm->ps->torsoAnim == wallMove.anim )
	{
		pm->ps->torsoAnimTimer = 0;
	}
}

static void WallMove_Drop( const char *why )
{
	const qboolean	mine = (qboolean)( pm->ps->legsAnim == wallMove.anim );
	const wallMoveType_t type = wallMove.type;

	if ( type == WALL_NONE )
	{
		return;
	}
	if ( mine && pm->ps->groundEntityNum == ENTITYNUM_NONE )
	{
		if ( type == WALL_RUN )
		{
			WallMove_AnimOnce( BOTH_INAIR1, 300 );
		}
		else
		{
			WallMove_AnimOnce( BOTH_FORCEINAIR1, 250 );
		}
	}
	WallMove_End( why );
}

/*
===============
Ledges
===============
*/
static qboolean WallMove_FindLedge( const vec3_t into, vec3_t to, float *height )
{
	playerState_t	*ps = pm->ps;
	const int		mask = pm->tracemask&~CONTENTS_BODY;
	const vec3_t	bodyMins = { pm->mins[0], pm->mins[1], pm->mins[2] };
	const vec3_t	bodyMaxs = { pm->maxs[0], pm->maxs[1], (float)pm->gent->client->standheight };
	const vec3_t	handMins = { -4, -4, 0 }, handMaxs = { 4, 4, 4 };
	const float		feet = ps->origin[2] + pm->mins[2];
	trace_t			trace;
	vec3_t			start, end;

	//something in front that stops the player
	VectorMA( ps->origin, LEDGE_REACH, into, end );
	pm->trace( &trace, ps->origin, bodyMins, pm->maxs, end, ps->clientNum, mask, (EG2_Collision)0, 0 );
	if ( trace.allsolid || trace.startsolid || trace.fraction >= 1.0f || DotProduct( trace.plane.normal, into ) > -0.64f || trace.plane.normal[2] > MIN_WALK_NORMAL )
	{
		return qfalse;
	}

	//with a top that can be reached
	VectorMA( ps->origin, trace.fraction * LEDGE_REACH + pm->maxs[0] * 1.2f + 8, into, start );
	VectorCopy( start, end );
	start[2] = feet + LEDGE_HIGH;
	end[2] = feet + LEDGE_LOW;
	pm->trace( &trace, start, handMins, handMaxs, end, ps->clientNum, mask, (EG2_Collision)0, 0 );
	if ( trace.allsolid || trace.startsolid || trace.fraction >= 1.0f || trace.plane.normal[2] < MIN_WALK_NORMAL )
	{
		return qfalse;
	}
	const float top = trace.endpos[2];

	*height = top - feet;

	//and room to stand there
	VectorCopy( trace.endpos, to );
	to[2] = top - pm->mins[2] + 1;
	pm->trace( &trace, to, bodyMins, bodyMaxs, to, ps->clientNum, mask, (EG2_Collision)0, 0 );
	if ( trace.allsolid || trace.startsolid )
	{
		return qfalse;
	}
	//the way up, then forward
	VectorSet( end, ps->origin[0], ps->origin[1], to[2] );
	pm->trace( &trace, ps->origin, bodyMins, bodyMaxs, end, ps->clientNum, mask, (EG2_Collision)0, 0 );
	if ( trace.allsolid || trace.startsolid || trace.fraction < 1.0f )
	{
		return qfalse;
	}
	pm->trace( &trace, end, bodyMins, bodyMaxs, to, ps->clientNum, mask, (EG2_Collision)0, 0 );
	return (qboolean)( !trace.startsolid && trace.fraction > 0.95f );
}

static qboolean WallMove_StartClimb( const vec3_t wish )
{
	playerState_t	*ps = pm->ps;
	vec3_t			to;
	float			height;

	if ( !g_ledgeClimb->integer
		|| pm->cmd.upmove < 0
		|| VectorCompare( wish, vec3_origin )
		|| ps->velocity[2] < -550
		|| ps->velocity[2] > 420
		|| ( ps->pm_flags&PMF_DUCKED )
		|| DotProduct( ps->velocity, wish ) < -60
		|| !WallMove_FindLedge( wish, to, &height ) )
	{
		return qfalse;
	}

	const float part = Com_Clamp( 0.0f, 1.0f, ( height - LEDGE_LOW ) / ( LEDGE_HIGH - LEDGE_LOW ) );
	const float speed = sqrt( ps->velocity[0] * ps->velocity[0] + ps->velocity[1] * ps->velocity[1] );

	VectorCopy( ps->origin, wallMove.climbFrom );
	VectorCopy( to, wallMove.climbTo );
	VectorCopy( wish, wallMove.dir );
	VectorScale( wish, -1, wallMove.normal );
	wallMove.climbTime = LEDGE_TIME_LOW + (int)( part * ( LEDGE_TIME_HIGH - LEDGE_TIME_LOW ) );
	wallMove.climbSpeed = Q_max( speed, WallMove_RunSpeed() * 0.9f );
	wallMove.climbHands = (qboolean)( height >= LEDGE_HANDS );
	WallMove_Grab();
	wallMove.type = WALL_CLIMB;
	wallMove.side = 0;
	wallMove.bodyYaw = vectoyaw( wish );
	wallMove.anim = ps->legsAnim;
	if ( wallMove.climbHands )
	{
		WallMove_Anim( WALLANIM_CLIMB, 120, wallMove.climbTime + 60 );
		G_SoundOnEnt( pm->gent, CHAN_BODY, "sound/player/roll1.wav" );
	}
	WallMove_Debug( va( "climb %.0f", height ) );
	return qtrue;
}

static void WallMove_ClimbPoint( float part, vec3_t point )
{//up first, over the edge later, both without a jerk
	const float up = Com_Clamp( 0.0f, 1.0f, part / 0.72f );
	const float over = Com_Clamp( 0.0f, 1.0f, ( part - 0.3f ) / 0.7f );
	const float upPart = 1.0f - ( 1.0f - up ) * ( 1.0f - up );
	const float overPart = over * over * ( 1.6f - 0.6f * over );

	for ( int i = 0; i < 2; i++ )
	{
		point[i] = wallMove.climbFrom[i] + ( wallMove.climbTo[i] - wallMove.climbFrom[i] ) * overPart;
	}
	point[2] = wallMove.climbFrom[2] + ( wallMove.climbTo[2] - wallMove.climbFrom[2] ) * upPart;
}

static qboolean WallMove_Climb( void )
{
	playerState_t	*ps = pm->ps;
	vec3_t			point, move;

	wallMove.time += pml.msec;
	if ( pm->cmd.upmove < 0 )
	{
		WallMove_Drop( "climb let go" );
		return qfalse;
	}

	const float part = Q_min( 1.0f, wallMove.time / wallMove.climbTime );

	WallMove_ClimbPoint( part, point );
	VectorSubtract( point, ps->origin, move );
	if ( VectorLength( move ) > 40.0f + 500.0f * pml.frametime )
	{
		WallMove_Drop( "climb blocked" );
		return qfalse;
	}
	VectorScale( move, 1.0f / pml.frametime, ps->velocity );
	PM_SlideMove( 0 );
	VectorScale( wallMove.dir, wallMove.climbSpeed * ( 0.5f + 0.5f * part ), ps->velocity );
	ps->pm_flags |= PMF_JUMP_HELD;//a jump needs a new press
	pm->cmd.upmove = 0;
	if ( part >= 1.0f )
	{//right on the ground, no falling pose for a moment
		trace_t		trace;
		const vec3_t down = { ps->origin[0], ps->origin[1], ps->origin[2] - 4 };

		pm->trace( &trace, ps->origin, pm->mins, pm->maxs, down, ps->clientNum, pm->tracemask, (EG2_Collision)0, 0 );
		if ( !trace.allsolid && !trace.startsolid && trace.fraction < 1.0f )
		{
			VectorCopy( trace.endpos, ps->origin );
		}
		WallMove_End( "climbed" );
		wallMove.lastWall = qfalse;
	}
	return qtrue;
}

/*
===============
Running
===============
*/
static void WallMove_SetWall( const vec3_t normal )
{//keeps the direction of the run
	vec3_t	along;

	VectorSet( along, normal[1], -normal[0], 0 );//the wall is on the right of this
	if ( DotProduct( along, wallMove.dir ) < 0 )
	{
		VectorScale( along, -1, along );
		wallMove.side = -1;
	}
	else
	{
		wallMove.side = 1;
	}
	VectorCopy( along, wallMove.dir );
	VectorCopy( normal, wallMove.normal );
	wallMove.bodyYaw = vectoyaw( along );
}

// 0 = along the wall, 1 = straight up. The same keys do both: the more they push against the wall,
// or the further up the player looks, the steeper the run gets.
static float WallMove_ClimbWish( const vec3_t wish, const vec3_t normal )
{
	if ( wallMove.sameWall || VectorCompare( wish, vec3_origin ) )
	{
		return 0;
	}
	float room = WallMove_MaxHeight() - ( pm->ps->forceJumpZStart ? pm->ps->origin[2] - pm->ps->forceJumpZStart : 0 );

	if ( room > 0 )
	{//under a ceiling
		trace_t	trace;
		vec3_t	above = { pm->ps->origin[0], pm->ps->origin[1], pm->ps->origin[2] + WALLRUN_CLIMB_BEND + 8 };

		pm->trace( &trace, pm->ps->origin, pm->mins, pm->maxs, above, pm->ps->clientNum, pm->tracemask, (EG2_Collision)0, 0 );
		if ( trace.fraction < 1.0f )
		{
			room = Q_min( room, trace.fraction * ( WALLRUN_CLIMB_BEND + 8 ) - 8 );
		}
	}
	if ( room <= 4 )
	{
		return 0;
	}

	const float push = Com_Clamp( 0.0f, 1.0f, ( -DotProduct( wish, normal ) - WALLRUN_CLIMB_FROM ) / ( WALLRUN_CLIMB_FULL - WALLRUN_CLIMB_FROM ) );
	const float look = Com_Clamp( 0.0f, 1.0f, ( -AngleNormalize180( pm->ps->viewangles[PITCH] ) - WALLRUN_LOOK_FROM ) / ( WALLRUN_LOOK_FULL - WALLRUN_LOOK_FROM ) );

	//the way up bends into a level run below the height limit
	return Q_min( 1.0f, push + look * 0.6f ) * Q_min( 1.0f, room / WALLRUN_CLIMB_BEND );
}

static int WallMove_RunAnim( void )
{
	return ( pm->ps->weapon == WP_SABER && pm->ps->SaberActive() ) ? WALLANIM_RUN_SABER : WALLANIM_RUN;
}

static qboolean WallMove_StartRun( const vec3_t wish )
{
	playerState_t	*ps = pm->ps;
	const float		runSpeed = WallMove_RunSpeed();
	vec3_t			level2d = { ps->velocity[0], ps->velocity[1], 0 }, heading, right, into, normal;
	trace_t			trace;

	wallMove.tilt = 0;
	if ( pm->cmd.upmove < 0
		|| ( ps->pm_flags&PMF_DUCKED )
		|| !WallMove_SaberAllows( SFL_NO_WALL_RUNS )
		|| ps->velocity[2] < -800 )
	{
		return qfalse;
	}

	float speed = VectorNormalize2( level2d, heading );

	//a wall eats the speed in the very frame it is touched, what counts is the speed before
	if ( speed >= wallMove.airSpeed * 0.9f || level.time - wallMove.airTime > 150 || level.time < wallMove.airTime )
	{
		wallMove.airSpeed = speed;
		wallMove.airTime = level.time;
		VectorCopy( heading, wallMove.airDir );
	}
	else
	{
		speed = wallMove.airSpeed;
		VectorCopy( wallMove.airDir, heading );
	}

	if ( g_wallRunDebug->integer > 1 )
	{
		gi.Printf( "wall %d: air speed %.0f up %.0f wish %.2f at %.0f %.0f %.0f\n", level.time, speed, ps->velocity[2], DotProduct( wish, heading ), ps->origin[0], ps->origin[1], ps->origin[2] );
	}
	if ( speed < runSpeed * g_wallRunMin->value || DotProduct( wish, heading ) < -0.3f || VectorCompare( wish, vec3_origin ) )
	{
		return qfalse;
	}
	if ( level.time - wallMove.groundTime < g_wallRunDelay->integer * ( wallMove.jumped ? 1 : 2 ) )
	{
		return qfalse;
	}
	VectorSet( right, heading[1], -heading[0], 0 );

	const float near = WALLRUN_REACH + speed * WALLRUN_NEAR;
	const float reach = WALLRUN_REACH + speed * WALLRUN_FAR;

	for ( int i = 0; i < 3; i++ )
	{//left, right and straight ahead
		const int	side = i == 0 ? -1 : i == 1 ? 1 : 0;

		VectorScale( right, side, into );
		VectorMA( into, side ? 0.5f : 1.0f, heading, into );
		VectorNormalize( into );
		//look a bit further than the player sticks to the wall, because the view leans before the feet touch it
		if ( !WallMove_Find( ps->origin, into, reach, &trace, normal ) )
		{
			continue;
		}

		const float towards = -DotProduct( heading, normal );
		const float push = -DotProduct( wish, normal );
		const float along = sqrt( Q_max( 0.0f, 1.0f - towards * towards ) );
		const float dist = trace.fraction * reach * Q_max( 0.0f, -DotProduct( into, normal ) );

		wallMove.sameWall = (qboolean)( wallMove.lastWall && DotProduct( normal, wallMove.lastNormal ) > 0.7f );

		const float climb = WallMove_ClimbWish( wish, normal );

		if ( g_wallRunDebug->integer > 1 )
		{
			gi.Printf( "wall %d: side %d near, towards %.2f push %.2f climb %.2f distance %.0f\n", level.time, side, towards, push, climb, dist );
		}
		if ( DotProduct( wish, heading ) < 0.2f )
		{//already steering back, flying into it still counts as long as the keys go on along the wall
			vec3_t onward;

			VectorMA( heading, towards, normal, onward );
			VectorNormalize( onward );
			if ( towards < 0.3f || DotProduct( wish, onward ) < 0.3f )
			{
				continue;
			}
		}
		if ( dist > near && push < 0.35f )
		{//only keys towards the wall bend the flight to it from so far away
			continue;
		}
		if ( towards < -0.05f || ( towards < 0.12f && push < 0.12f ) )
		{//away from it or just passing by
			continue;
		}
		if ( along < WALLRUN_ENTRY_ALONG && climb < 0.3f )
		{//straight into it
			continue;
		}
		if ( climb > 0 && ps->velocity[2] > WALLRUN_CATCH_RISE )
		{
			continue;
		}
		if ( wallMove.sameWall && ps->origin[2] > wallMove.lastHeight - WALLRUN_SAME_LOWER )
		{//no climbing on one wall
			continue;
		}
		//a real wall, not a railing or a crate
		VectorScale( normal, -1, into );
		if ( !WallMove_Solid( normal, dist + 30, 22, 30 ) || !WallMove_Solid( normal, dist + 30, -14, -8 ) )
		{
			if ( g_wallRunDebug->integer > 1 )
			{
				gi.Printf( "wall %d: too low or too high, head %d feet %d\n", level.time, WallMove_Solid( normal, dist + 30, 22, 30 ), WallMove_Solid( normal, dist + 30, -14, -8 ) );
			}
			continue;
		}
		if ( climb < 0.3f || !wallMove.jumped )
		{//there has to be some height, or the run would hit the ground after a step or two
			const vec3_t down = { ps->origin[0], ps->origin[1], ps->origin[2] - ( wallMove.jumped ? WALLRUN_HEIGHT : WALLRUN_HEIGHT_FALL ) };
			pm->trace( &trace, ps->origin, pm->mins, pm->maxs, down, ps->clientNum, pm->tracemask, (EG2_Collision)0, 0 );
			if ( trace.fraction < 1.0f )
			{
				return qfalse;
			}
		}
		wallMove.tilt = dist < near ? side * along : 0;
		if ( dist > WALLRUN_REACH )
		{//not yet, but the wall already pulls
			if ( ( push > 0.35f || ( towards > 0.2f && push > -0.2f ) ) && ps->velocity[2] < WALLRUN_RISE_MAX )
			{
				const float pull = Q_min( WALLRUN_PULL, towards * speed + WALLRUN_ACCEL * pml.frametime );
				if ( pull > towards * speed )
				{
					VectorMA( ps->velocity, pull - towards * speed, into, ps->velocity );
				}
			}
			if ( dist < near )
			{
				wallMove.soonTime = level.time;
			}
			return qfalse;
		}

		VectorCopy( heading, wallMove.dir );
		WallMove_SetWall( normal );
		WallMove_Grab();
		wallMove.type = WALL_RUN;
		wallMove.animSpeed = 0;
		wallMove.slowTime = 0;

		//the speed turns with the wall, along it or up
		const float newSpeed = Q_max( speed * along, speed * WALLRUN_ENTRY_KEEP * ( 1.0f - climb ) );
		float rise = ps->velocity[2] > 0 ? Q_min( ps->velocity[2], climb > 0 ? WALLRUN_CLIMB_SPEED : WALLRUN_RISE_MAX ) : ps->velocity[2] * 0.4f;
		if ( climb > 0 )
		{
			rise = Q_min( WALLRUN_CLIMB_SPEED, Q_max( rise + towards * speed * 0.5f * climb, WALLRUN_CLIMB_SPEED * 0.7f * climb ) );
		}
		VectorScale( wallMove.dir, newSpeed, ps->velocity );
		ps->velocity[2] = rise;
		wallMove.angle = RAD2DEG( atan2( Q_max( 0.0f, rise ), Q_max( 1.0f, newSpeed ) ) );
		WallMove_Anim( WallMove_RunAnim(), 200, 200 );
		PM_AddEvent( EV_FALL_SHORT );//just the sound of the feet
		WallMove_Debug( climb > 0 ? va( "run up %.2f", climb ) : wallMove.side > 0 ? "run, wall on the right" : "run, wall on the left" );
		return qtrue;
	}
	return qfalse;
}

static void WallMove_Jump( const vec3_t wish, float out, float up )
{
	playerState_t	*ps = pm->ps;
	const int		side = wallMove.side;
	const wallMoveType_t type = wallMove.type;
	const int		anim = wallMove.anim;
	const float		angle = wallMove.angle;
	vec3_t			extra;

	//towards the keys, but never back into the wall
	VectorCopy( wish, extra );
	const float into = DotProduct( extra, wallMove.normal );
	if ( into < 0 )
	{
		VectorMA( extra, -into, wallMove.normal, extra );
	}
	const float before = sqrt( ps->velocity[0] * ps->velocity[0] + ps->velocity[1] * ps->velocity[1] );
	VectorMA( ps->velocity, WALLJUMP_WISH, extra, ps->velocity );
	ps->velocity[2] = 0;
	const float after = VectorLength( ps->velocity );
	const float most = Q_max( before, WallMove_RunSpeed() * g_wallRunSpeed->value );
	if ( after > most )
	{//hopping from wall to wall does not get faster and faster
		VectorScale( ps->velocity, most / after, ps->velocity );
	}
	VectorMA( ps->velocity, out, wallMove.normal, ps->velocity );

	//the usual height limit stays, but the jump gets there softly and is never quite lost
	if ( !ps->forceJumpZStart )
	{
		ps->forceJumpZStart = ps->origin[2];
	}
	const float gravity = 2.0f * ps->gravity * WALLJUMP_GRAVITY_HELD;
	const float room = WallMove_MaxHeight() - 8 - ( ps->origin[2] - ps->forceJumpZStart );
	ps->velocity[2] = Com_Clamp( Q_min( up, WALLJUMP_UP_LEAST ), up, sqrt( Q_max( 0.0f, room * gravity ) ) );
	const float rise = ps->velocity[2] * ps->velocity[2] / gravity + 8;
	ps->forceJumpZStart = Q_max( ps->forceJumpZStart, ps->origin[2] + rise - WallMove_MaxHeight() );

	WallMove_End( "jump" );
	ps->pm_flags |= PMF_JUMP_HELD;
	ps->pm_flags &= ~PMF_JUMPING;//no Force jump on top of it
	pm->cmd.upmove = 0;
	wallMove.jumpTime = level.time;
	wallMove.jumpFlight = qtrue;
	PM_AddEvent( EV_JUMP );
	G_SoundOnEnt( pm->gent, CHAN_BODY, "sound/weapons/force/jump.wav" );

	if ( type == WALL_RUN )
	{
		if ( angle > 55 )
		{//backwards off the wall
			WallMove_AnimOnce( BOTH_FORCEWALLRUNFLIP_END, 120 );
		}
		else
		{
			WallMove_AnimOnce( side > 0 ? BOTH_FORCEWALLRELEASE_RIGHT : BOTH_FORCEWALLRELEASE_LEFT, 120 );
		}
	}
	else
	{
		WallMove_AnimOnce( BOTH_FORCEWALLRELEASE_FORWARD + ( anim - BOTH_FORCEWALLHOLD_FORWARD ), 60 );
	}
}

// Moves along the wall. Small things that stick out of it are passed, not bumped into.
static float WallMove_Slide( float speed )
{
	playerState_t	*ps = pm->ps;
	const float		wanted = speed * pml.frametime;
	vec3_t			start, first, startVelocity, move, out;
	trace_t			trace;

	VectorCopy( ps->origin, start );
	VectorCopy( ps->velocity, startVelocity );
	PM_SlideMove( 0 );
	VectorSubtract( ps->origin, start, move );

	const float done = DotProduct( move, wallMove.dir );

	if ( done > wanted * 0.6f || wanted < 0.1f )
	{
		return 1.0f;
	}
	VectorCopy( ps->origin, first );

	//try again a step away from the wall
	VectorMA( start, STEPSIZE, wallMove.normal, out );
	pm->trace( &trace, start, pm->mins, pm->maxs, out, ps->clientNum, pm->tracemask, (EG2_Collision)0, 0 );
	if ( !trace.allsolid && !trace.startsolid )
	{
		VectorCopy( trace.endpos, ps->origin );
		VectorCopy( startVelocity, ps->velocity );
		PM_SlideMove( 0 );
		VectorSubtract( ps->origin, start, move );
		if ( DotProduct( move, wallMove.dir ) > wanted * 0.8f )
		{
			return 1.0f;
		}
	}
	VectorCopy( first, ps->origin );
	return wanted > 0 ? Q_max( 0.0f, done / wanted ) : 1.0f;
}

static qboolean WallMove_StartHold( const vec3_t wish );
static qboolean WallMove_Hold( const vec3_t wish );

static qboolean WallMove_Run( const vec3_t wish )
{
	playerState_t	*ps = pm->ps;
	const float		runSpeed = WallMove_RunSpeed();
	const float		maxSpeed = runSpeed * g_wallRunSpeed->value;
	static const float levelScale[NUM_FORCE_POWER_LEVELS] = { 0.6f, 0.7f, 0.85f, 1.0f };
	const float		limit = Q_max( 200.0f, g_wallRunTime->value * levelScale[WallMove_Level()] - wallMove.tired );
	const float		dt = pml.frametime;
	vec3_t			in, normal, ahead;
	trace_t			trace;
	float			gap = 0;

	WallMove_Pass();

	if ( wallMove.early && pm->cmd.upmove > 0 && wallMove.time > WALLJUMP_EARLY_HOLD )
	{
		wallMove.early = qfalse;
		if ( WallMove_StartHold( wish ) )
		{
			return WallMove_Hold( wish );
		}
	}
	if ( wallMove.early ? pm->cmd.upmove <= 0 && wallMove.time > WALLJUMP_EARLY : WallMove_JumpPressed() )
	{
		wallMove.early = qfalse;
		WallMove_Jump( wish, WALLJUMP_OUT, WALLJUMP_UP );
		PM_SlideMove( 0 );
		return qtrue;
	}
	if ( pm->cmd.upmove < 0 )
	{
		WallMove_Drop( "crouch" );
		return qfalse;
	}
	if ( DotProduct( wish, wallMove.normal ) > WALLRUN_LEAVE )
	{
		WallMove_Drop( "pushed off" );
		return qfalse;
	}
	if ( ps->legsAnim != wallMove.anim )
	{//hit, thrown, a special move
		WallMove_End( "another animation" );
		return qfalse;
	}
	if ( wallMove.time >= limit )
	{
		WallMove_Drop( "time" );
		return qfalse;
	}

	//where is the wall now
	VectorScale( wallMove.normal, -1, in );
	qboolean found = WallMove_Find( ps->origin, in, WALLRUN_REACH_STAY, &trace, normal );
	if ( !found )
	{//it may turn away
		VectorMA( in, -0.7f, wallMove.dir, in );
		VectorNormalize( in );
		found = WallMove_Find( ps->origin, in, WALLRUN_REACH_STAY + 10, &trace, normal );
	}
	if ( found && DotProduct( normal, wallMove.normal ) >= WALLRUN_CORNER )
	{
		gap = trace.fraction * WALLRUN_REACH_STAY;
		wallMove.touchTime = level.time;
		WallMove_SetWall( normal );
	}
	else if ( level.time - wallMove.touchTime > WALLRUN_COYOTE )
	{
		WallMove_Drop( "end of the wall" );
		return qfalse;
	}

	//speed
	const float climb = WallMove_ClimbWish( wish, wallMove.normal );
	float speed = DotProduct( ps->velocity, wallMove.dir );
	const float push = DotProduct( wish, wallMove.dir );

	if ( climb > 0 )
	{//the more it goes up, the less it goes along
		const float	want = fabs( push ) > 0.15f ? ( push < 0 ? -1 : 1 ) * maxSpeed * cos( climb * M_PI * 0.5f ) : 0;

		speed = speed < want ? Q_min( want, speed + WALLRUN_ACCEL * dt ) : Q_max( want, speed - WALLRUN_ACCEL * dt );
		if ( speed < 0 )
		{//turned around on the way up
			vec3_t back;
			VectorScale( wallMove.dir, -1, wallMove.dir );
			VectorCopy( wallMove.normal, back );
			WallMove_SetWall( back );
			speed = -speed;
		}
	}
	else if ( push < -0.3f )
	{
		speed -= WALLRUN_BRAKE * dt;
	}
	else if ( speed > maxSpeed )
	{
		speed = Q_max( maxSpeed, speed - WALLRUN_SLOWDOWN * dt );
	}
	else if ( push > 0.15f || ( push > -0.1f && DotProduct( wish, wallMove.normal ) < -0.5f ) )
	{//the keys go on along the wall or press against it
		speed = Q_min( maxSpeed, speed + WALLRUN_ACCEL * dt );
	}
	else
	{
		speed -= WALLRUN_SLOWDOWN * dt;
	}

	//up and down
	float rise = ps->velocity[2];

	if ( climb > 0 )
	{//slower and slower towards the height limit
		const float room = WallMove_MaxHeight() - ( ps->origin[2] - ps->forceJumpZStart );
		const float want = Q_min( WALLRUN_CLIMB_SPEED * (float)sin( climb * M_PI * 0.5f ), 30.0f + sqrt( Q_max( 0.0f, room ) * 2.0f * WALLRUN_RISE_DECEL * 2.0f ) );

		rise = rise < want ? Q_min( want, rise + WALLRUN_CLIMB_ACCEL * dt ) : Q_max( want, rise - WALLRUN_CLIMB_ACCEL * dt );
	}
	else if ( rise > 0 )
	{
		rise = Q_max( 0.0f, rise - WALLRUN_RISE_DECEL * dt );
		if ( ps->forceJumpZStart && ps->origin[2] - ps->forceJumpZStart >= WallMove_MaxHeight() )
		{
			rise = 0;
		}
	}
	else if ( wallMove.time < limit * WALLRUN_GRAVITY_AT )
	{
		rise = Q_min( 0.0f, rise + WALLRUN_FALL_STOP * dt );
	}
	if ( climb <= 0 && wallMove.time >= limit * WALLRUN_GRAVITY_AT )
	{
		const float part = ( wallMove.time - limit * WALLRUN_GRAVITY_AT ) / ( limit * ( 1.0f - WALLRUN_GRAVITY_AT ) );
		rise -= ps->gravity * part * part * dt;
	}
	if ( sqrt( speed * speed + ( rise > 0 ? rise * rise : 0 ) ) >= runSpeed * WALLRUN_STAY )
	{
		wallMove.slowTime = 0;
	}
	else if ( ( wallMove.slowTime += pml.msec ) > WALLRUN_SLOW_TIME )
	{
		WallMove_Drop( "too slow" );
		return qfalse;
	}
	{//what the body follows
		const float wanted = Com_Clamp( -25.0f, 90.0f, RAD2DEG( atan2( rise, Q_max( 1.0f, speed ) ) ) );
		wallMove.angle += ( wanted - wallMove.angle ) * ( 1.0f - exp( -dt / 0.08f ) );
	}

	VectorScale( wallMove.dir, speed, ps->velocity );
	VectorMA( ps->velocity, -Com_Clamp( 0.0f, 150.0f, gap * 12.0f ), wallMove.normal, ps->velocity );
	ps->velocity[2] = rise;

	const float moved = WallMove_Slide( speed );

	if ( moved < 0.6f )
	{//something in the way, maybe the wall just turns
		VectorCopy( wallMove.dir, ahead );
		if ( WallMove_Trace( ps->origin, ahead, 10, 14, -6, 24, &trace, normal ) && DotProduct( normal, wallMove.normal ) >= WALLRUN_CORNER )
		{
			WallMove_SetWall( normal );
			speed *= 0.95f;
		}
		else
		{
			VectorScale( wallMove.dir, speed * moved, ps->velocity );
			ps->velocity[2] = rise;
			WallMove_Drop( "blocked" );
			return qtrue;
		}
	}
	if ( ps->velocity[2] < rise )
	{//ceiling
		rise = ps->velocity[2];
	}
	VectorScale( wallMove.dir, speed, ps->velocity );
	ps->velocity[2] = rise;
	ps->jumpZStart = ps->origin[2];//falls start here
	WallMove_Measure();
	WallMove_Anim( WallMove_RunAnim(), 200, 200 );
	pm->cmd.upmove = 0;
	return qtrue;
}

/*
===============
Holding on to the wall
===============
*/
static qboolean WallMove_StartHold( const vec3_t wish )
{
	playerState_t	*ps = pm->ps;
	const vec3_t	angles = { 0, ps->viewangles[YAW], 0 };
	vec3_t			dirs[6], normal, in, other;
	int				count = 0, best = -1;
	trace_t			trace;
	float			bestFraction = 1.0f;

	if ( !WallMove_JumpPressed()
		|| ps->forcePowerLevel[FP_LEVITATION] < FORCE_LEVEL_2
		|| ps->velocity[2] < -1200
		|| level.time - ps->lastOnGround < 200
		|| !WallMove_SaberAllows( SFL_NO_WALL_GRAB ) )
	{
		return qfalse;
	}

	//where the keys push, else any wall close enough
	if ( !VectorCompare( wish, vec3_origin ) )
	{
		VectorCopy( wish, dirs[count++] );
	}
	AngleVectors( angles, dirs[count], dirs[count + 1], NULL );
	VectorScale( dirs[count], -1, dirs[count + 2] );
	VectorScale( dirs[count + 1], -1, dirs[count + 3] );
	count += 4;
	for ( int i = 0; i < count; i++ )
	{
		if ( WallMove_Find( ps->origin, dirs[i], WALLHOLD_REACH, &trace, other )
			&& trace.fraction < bestFraction
			&& DotProduct( other, dirs[i] ) < -0.6f
			&& DotProduct( other, ps->velocity ) < 60 )
		{
			best = i;
			bestFraction = trace.fraction;
			VectorCopy( other, normal );
			if ( i == 0 && count == 5 )
			{
				break;
			}
		}
	}
	if ( best < 0 )
	{
		return qfalse;
	}

	VectorCopy( normal, wallMove.normal );
	VectorScale( normal, -1, in );
	VectorCopy( in, wallMove.dir );
	WallMove_Grab();
	wallMove.type = WALL_HOLD;

	//the pose depends on where the wall is, the view stays free
	const float wallYaw = vectoyaw( in );
	const float turn = AngleNormalize180( wallYaw - ps->viewangles[YAW] );
	int anim;

	wallMove.side = 0;
	if ( fabs( turn ) < 50 )
	{
		anim = BOTH_FORCEWALLHOLD_FORWARD;
		wallMove.bodyYaw = wallYaw;
	}
	else if ( fabs( turn ) > 130 )
	{
		anim = BOTH_FORCEWALLHOLD_BACK;
		wallMove.bodyYaw = AngleNormalize360( wallYaw + 180 );
	}
	else if ( turn > 0 )
	{
		anim = BOTH_FORCEWALLHOLD_LEFT;
		wallMove.bodyYaw = AngleNormalize360( wallYaw - 90 );
		wallMove.side = -1;
	}
	else
	{
		anim = BOTH_FORCEWALLHOLD_RIGHT;
		wallMove.bodyYaw = AngleNormalize360( wallYaw + 90 );
		wallMove.side = 1;
	}
	WallMove_Anim( anim, 110, 200 );
	PM_AddEvent( EV_FALL_SHORT );//just the sound of the feet
	ps->pm_flags |= PMF_JUMP_HELD;
	WallMove_Debug( "hold" );
	return qtrue;
}

static qboolean WallMove_Hold( const vec3_t wish )
{
	playerState_t	*ps = pm->ps;
	const float		dt = pml.frametime;
	vec3_t			in, normal, leap;
	trace_t			trace;

	WallMove_Pass();
	VectorScale( wallMove.normal, -1, in );

	const qboolean found = WallMove_Find( ps->origin, in, WALLRUN_REACH_STAY, &trace, normal );

	if ( pm->cmd.upmove < 0 )
	{
		WallMove_Drop( "crouch" );
		return qfalse;
	}
	if ( ps->legsAnim != wallMove.anim )
	{
		WallMove_End( "another animation" );
		return qfalse;
	}
	if ( !found || wallMove.time > WALLHOLD_TIME_MAX )
	{
		WallMove_Drop( found ? "time" : "end of the wall" );
		return qfalse;
	}
	if ( pm->cmd.upmove <= 0 && wallMove.time >= WALLHOLD_TIME_MIN )
	{//let go of the key, so leap. Where the player looks, if that is away from the wall
		const vec3_t angles = { 0, ps->viewangles[YAW], 0 };

		AngleVectors( angles, leap, NULL, NULL );
		const float away = DotProduct( leap, wallMove.normal );
		VectorClear( ps->velocity );
		if ( away > 0 )
		{
			VectorMA( ps->velocity, 90.0f * away, leap, ps->velocity );
		}
		WallMove_Jump( wish, WALLHOLD_OUT, WALLHOLD_UP );
		PM_SlideMove( 0 );
		return qtrue;
	}

	//the momentum dies softly
	const float keep = exp( -dt / 0.06f );

	ps->velocity[0] *= keep;
	ps->velocity[1] *= keep;
	ps->velocity[2] *= keep;
	if ( wallMove.time > WALLHOLD_TIME )
	{
		const float slip = -WALLHOLD_SLIP * Com_Clamp( 0.0f, 1.0f, ( wallMove.time - WALLHOLD_TIME ) / 800.0f );
		ps->velocity[2] = Q_min( ps->velocity[2], slip );
	}
	VectorMA( ps->velocity, -Com_Clamp( 0.0f, 150.0f, trace.fraction * WALLRUN_REACH_STAY * 12.0f ), wallMove.normal, ps->velocity );
	const float rise = ps->velocity[2];
	PM_SlideMove( 0 );
	ps->velocity[2] = rise;
	ps->jumpZStart = ps->origin[2];
	WallMove_Measure();
	WallMove_Anim( wallMove.anim, 110, 200 );
	return qtrue;
}

/*
===============
PM_WallMove
===============
*/
qboolean PM_WallMove( void )
{
	vec3_t wish;

	if ( pm->ps->clientNum || !WallMove_IsPlayer( pm->ps ) )
	{
		return qfalse;
	}
	if ( level.time < wallMove.lastTime || level.time - wallMove.lastTime > 1000 )
	{//another map or a loaded game
		memset( &wallMove, 0, sizeof( wallMove ) );
	}
	wallMove.lastTime = level.time;

	if ( !WallMove_Allowed() )
	{
		WallMove_End( "not allowed" );
		wallMove.jumpFlight = qfalse;
		wallMove.tilt = 0;
		return qfalse;
	}
	if ( pm->ps->groundEntityNum == ENTITYNUM_NONE )
	{
		if ( pm->ps->velocity[2] > 100 && level.time - wallMove.groundTime < 200 )
		{
			wallMove.jumped = qtrue;
		}
	}
	else
	{
		wallMove.groundTime = level.time;
		wallMove.jumped = qfalse;
		if ( wallMove.type != WALL_CLIMB )
		{
			WallMove_End( "ground" );
			wallMove.early = qfalse;
			wallMove.lastWall = qfalse;
			wallMove.jumpFlight = qfalse;
			wallMove.tilt = 0;
			return qfalse;
		}
	}

	WallMove_Wish( wish );
	if ( wallMove.type == WALL_CLIMB )
	{
		return WallMove_Climb();
	}
	if ( WallMove_StartClimb( wish ) )
	{
		return WallMove_Climb();
	}
	if ( wallMove.type == WALL_RUN )
	{
		return WallMove_Run( wish );
	}
	if ( wallMove.type == WALL_HOLD )
	{
		return WallMove_Hold( wish );
	}
	if ( !wallMove.jumpFlight || level.time - wallMove.jumpTime > WALLJUMP_PAUSE )
	{
		if ( WallMove_StartRun( wish ) )
		{
			return WallMove_Run( wish );
		}
		if ( level.time - wallMove.soonTime < 100 && level.time >= wallMove.soonTime )
		{//the feet get there first, the jump waits for them
			if ( WallMove_JumpPressed() )
			{
				wallMove.early = qtrue;
			}
			return qfalse;
		}
		wallMove.early = qfalse;
		if ( WallMove_StartHold( wish ) )
		{
			return WallMove_Hold( wish );
		}
	}
	return qfalse;
}

/*
===============
Drawing
===============
*/
qboolean PM_WallMoveBody( const gentity_t *ent, vec3_t forward, vec3_t up, vec3_t shift )
{
	if ( ent != player || !ent || !ent->client || !PM_WallMoveActive( &ent->client->ps ) )
	{
		return qfalse;
	}
	VectorClear( shift );
	if ( wallMove.type == WALL_RUN )
	{//the feet on the wall, the body leans out of it and forward, the more level the run the more upright.
		//Along the wall, up and everything between is the same movement in another direction.
		const float	angle = DEG2RAD( wallMove.angle );
		const float	steep = Q_max( 0.0f, (float)sin( angle ) );
		vec3_t		dir;

		VectorScale( wallMove.dir, cos( angle ), dir );
		dir[2] = sin( angle );
		VectorScale( dir, 0.35f + 0.2f * steep, up );
		VectorMA( up, 0.6f, wallMove.normal, up );
		up[2] += 0.75f * cos( angle );
		VectorNormalize( up );
		VectorMA( dir, -DotProduct( dir, up ), up, forward );
		VectorNormalize( forward );
		//where the feet of this animation reach the wall
		VectorScale( wallMove.normal, 14.0f + 7.0f * steep - Com_Clamp( 4.0f, 32.0f, wallMove.distance ), shift );
	}
	else
	{
		const vec3_t angles = { 0, wallMove.bodyYaw, 0 };

		AngleVectors( angles, forward, NULL, NULL );
		VectorSet( up, 0, 0, 1 );
	}
	return qtrue;
}

float PM_WallMoveTilt( const gentity_t *ent )
{
	if ( ent != player || !ent || !ent->client )
	{
		return 0;
	}
	if ( PM_WallRunning( &ent->client->ps ) )
	{//away from the wall
		return -wallMove.side * Q_max( 0.0f, (float)cos( DEG2RAD( wallMove.angle ) ) );
	}
	return ( ent->client->ps.groundEntityNum == ENTITYNUM_NONE && level.time - wallMove.lastTime < 300 ) ? -wallMove.tilt * 0.5f : 0;
}

// for the camera, which has to know it a moment before the feet touch the wall
float PM_WallMoveSide( const gentity_t *ent, const vec3_t right )
{
	if ( ent != player || !ent || !ent->client || !PM_WallMoveEnabled( &ent->client->ps )
		|| level.time < wallMove.lastTime || level.time - wallMove.lastTime > 300 )
	{
		return 0;
	}
	if ( wallMove.type == WALL_RUN || wallMove.type == WALL_HOLD )
	{
		return -DotProduct( wallMove.normal, right );
	}
	return ( wallMove.type == WALL_NONE && ent->client->ps.groundEntityNum == ENTITYNUM_NONE ) ? wallMove.tilt : 0;
}

// The upper body and a hand get what they need to follow the wall. Returns 0 when there is nothing to do,
// 1 on a level run, less the steeper it is.
float PM_WallMoveTorso( const gentity_t *ent, vec3_t normal, vec3_t dir, float *wall, int *side )
{
	if ( ent != player || !ent || !ent->client || !PM_WallRunning( &ent->client->ps ) || !wallMove.side )
	{
		return 0;
	}
	VectorCopy( wallMove.normal, normal );
	VectorCopy( wallMove.dir, dir );
	*wall = DotProduct( ent->client->ps.origin, normal ) - wallMove.distance;
	*side = wallMove.side;
	return Com_Clamp( 0.0f, 1.0f, ( 55.0f - wallMove.angle ) / 30.0f );
}
