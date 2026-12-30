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

// g_skilltree.cpp -- Path of Jedi in the game: levels of the Force, bonuses, points for missions
//
// The ranks live in the cvar g_skillTreeData, which goes into every save and from map to map like the list of finished
// missions. playerState_t only gets the usual levels of the Force powers and the saber styles. A save made without
// the tree has no such cvar, so the points come from the map and the finished missions.

#include "g_local.h"
#include "bg_local.h"
#include "g_functions.h"
#include "wp_saber.h"
#include "../cgame/cg_local.h"
#include "bg_crouchslide.h"
#include "bg_wallmove.h"
#include "g_outcast.h"
#include "g_skilltree.h"

#define SKILL_OFFER_WAIT		1000	// ms of playing before the points are offered
#define SKILL_STRIKE_WAIT		1500	// ms for the first strike after a dash
#define SKILL_PULL_WAIT			3000	// the same after a pull
#define SKILL_STRIKE_TIME		250		// ms, a swing hurts in many small bits
#define SKILL_SLAM_TIME			1000	// ms in which a pushed enemy can hit a wall
#define SKILL_SLAM_SPEED		150.0f
#define SKILL_SLAM_DAMAGE		40
#define SKILL_BUMP_SPEED		150.0f
#define SKILL_BUMP_REACH		14.0f
#define SKILL_BUMP_PAUSE		1500	// ms before the same enemy falls again

extern cvar_t	*g_skillTree;
extern cvar_t	*g_skillTreeDebug;

extern qboolean	player_locked;
extern qboolean	G_PlayerSpawned( void );
extern qboolean	G_IsRidingVehicle( const gentity_t *ent );
extern qboolean	PM_InRoll( playerState_t *ps );
extern qboolean	WP_PlayerDashing( void );
extern qboolean	ForceLightningCheck2Handed( gentity_t *self );
extern qboolean	PM_InKnockDown( playerState_t *ps );
extern qboolean	WP_UseFirstValidSaberStyle( gentity_t *ent, int *saberAnimLevel );
extern void		WP_ForcePowerStop( gentity_t *self, forcePowers_t forcePower );
extern void		G_Knockdown( gentity_t *self, gentity_t *attacker, const vec3_t pushDir, float strength, qboolean breakSaberLock );

#define SKILL_BASIC_STYLES		( ( 1 << SS_FAST ) | ( 1 << SS_MEDIUM ) | ( 1 << SS_STRONG ) )

static skillTree_t	tree;
static char			treeText[256];
static qboolean		treeRead;

static struct
{
	int			lastTime;
	int			offerTime;			// when the points can be offered
	qboolean	leaving;			// the mission is over, the next menu offers them anyway

	qboolean	dashing;
	int			dashStrike;			// the next strike is stronger until then
	int			dashStrikeHit;		// when it began to hit
	struct
	{
		int		pullUntil, pullHit;
		int		pushUntil;
		int		bumpTime;
		vec3_t	velocity;			// before this frame
	} enemy[MAX_GENTITIES];
} skills;

// ==============================================================================================================
// the cvar
// ==============================================================================================================

static void Skill_Read( void )
{
	char text[sizeof( treeText )];

	gi.Cvar_VariableStringBuffer( "g_skillTreeData", text, sizeof( text ) );
	if ( !treeRead || strcmp( text, treeText ) )
	{
		Q_strncpyz( treeText, text, sizeof( treeText ) );
		BG_SkillTreeParse( &tree, text );
		treeRead = qtrue;
	}
}

static void Skill_Write( void )
{
	const char *text = BG_SkillTreeText( &tree );

	if ( strcmp( text, treeText ) )
	{
		Q_strncpyz( treeText, text, sizeof( treeText ) );
		gi.cvar_set( "g_skillTreeData", text );
	}
}

qboolean G_SkillTreeOn( const gentity_t *ent )
{
	return (qboolean)( g_skillTree->integer && ent && !ent->s.number && ent->client && tree.applied );
}

int G_SkillRank( const gentity_t *ent, int skill )
{
	return G_SkillTreeOn( ent ) ? tree.rank[skill] : 0;
}

qboolean G_SkillAllows( const gentity_t *ent, int skill )
{
	return (qboolean)( !G_SkillTreeOn( ent ) || tree.rank[skill] > 0 );
}

static int Skill_SaberKind( const gentity_t *ent )
{
	return ent->client->ps.dualSabers ? SKILL_DUAL : ent->client->ps.saber[0].type == SABER_STAFF ? SKILL_STAFF : SKILL_SINGLE;
}

qboolean G_SkillSaberSpecial( const gentity_t *ent )
{
	return (qboolean)( !G_SkillTreeOn( ent ) || tree.rank[Skill_SaberKind( ent )] > 0 );
}

int G_SkillHeldDefense( const gentity_t *ent )
{
	return G_SkillTreeOn( ent ) && Skill_SaberKind( ent ) != SKILL_DUAL ? tree.rank[SKILL_HELD_DEFENSE] : 0;
}

int G_SkillDeflect( const gentity_t *ent )
{
	return G_SkillTreeOn( ent ) && Skill_SaberKind( ent ) != SKILL_STAFF ? tree.rank[SKILL_DEFLECT] : 0;
}

// ==============================================================================================================
// points for missions
// ==============================================================================================================

static int Skill_StoryMissions( qboolean finished )
{
	// Missions of the story that are over on a map with this name. The ones chosen from the list are in tiers_complete.
	static const struct { const char *map; int before, after; } story[] =
	{
		{ "yavin2", 0, 1 }, { "academy2", 1, 1 }, { "academy3", 2, 2 }, { "academy4", 2, 2 }, { "academy5", 3, 3 }, { "academy6", 3, 3 },
		{ "t1_", 1, 1 }, { "t2_", 2, 2 }, { "t3_", 3, 3 },
		{ "hoth3", 1, 2 }, { "hoth", 1, 1 }, { "vjun3", 2, 3 }, { "vjun", 2, 2 }, { "taspir2", 3, 4 }, { "taspir", 3, 3 }, { "kor", 4, 4 },
	};

	for ( size_t i = 0; i < ARRAY_LEN( story ); i++ )
	{
		if ( !Q_stricmpn( level.mapname, story[i].map, strlen( story[i].map ) ) )
		{
			return finished ? story[i].after : story[i].before;
		}
	}
	return 0;
}

static int Skill_Missions( qboolean finished )
{
	const int	outcast = G_OutcastMapNumber();
	int			missions;
	char		list[1024];

	if ( outcast >= 0 )
	{
		return outcast + ( finished ? 1 : 0 );
	}
	missions = Skill_StoryMissions( finished );
	gi.Cvar_VariableStringBuffer( "tiers_complete", list, sizeof( list ) );
	for ( const char *map = strtok( list, " " ); map; map = strtok( NULL, " " ) )
	{
		missions++;
	}
	return missions;
}

void G_SkillTreeLevelDone( void )
{
	skills.leaving = qtrue;
	if ( !g_skillTree->integer )
	{
		return;
	}
	Skill_Read();
	tree.missions = Q_max( tree.missions, Skill_Missions( qtrue ) );
	Skill_Write();
}

// ==============================================================================================================
// levels of the Force powers and saber styles
// ==============================================================================================================

qboolean G_SkillTreeStoryForce( const gentity_t *ent, int forcePower, int forceLevel )
{
	if ( !ent || ent->s.number || !g_skillTree->integer )
	{
		return qfalse;
	}
	Skill_Read();
	if ( !tree.applied )
	{//everything the player has now is remembered in a moment
		return qfalse;
	}
	tree.story[forcePower] = forceLevel;
	Skill_Write();
	return qtrue;
}

qboolean G_SkillTreeStoryStyles( const gentity_t *ent, int styles, qboolean add )
{
	if ( !ent || ent->s.number || !g_skillTree->integer )
	{
		return qfalse;
	}
	Skill_Read();
	if ( !tree.applied )
	{
		return qfalse;
	}
	tree.storyStyles = add ? tree.storyStyles | styles : styles;
	Skill_Write();
	return qtrue;
}

static void Skill_SetForce( gentity_t *self, int forcePower, int forceLevel )
{
	playerState_t *ps = &self->client->ps;

	if ( !forceLevel && ( ps->forcePowersActive & ( 1 << forcePower ) ) )
	{
		WP_ForcePowerStop( self, (forcePowers_t)forcePower );
	}
	ps->forcePowerLevel[forcePower] = forceLevel;
	if ( forceLevel )
	{
		ps->forcePowersKnown |= ( 1 << forcePower );
	}
	else
	{
		ps->forcePowersKnown &= ~( 1 << forcePower );
	}
}

static void Skill_SetStyle( gentity_t *self )
{
	playerState_t	*ps = &self->client->ps;
	int				style;

	if ( ps->dualSabers || ps->saber[0].type == SABER_STAFF )
	{
		return;
	}
	for ( int i = 0; i < 2; i++ )
	{//the one in use and the one that waits for the end of a swing
		int *current = i ? &cg.saberAnimLevelPending : &ps->saberAnimLevel;

		if ( ( SKILL_BASIC_STYLES & ( 1 << *current ) ) && !( ps->saberStylesKnown & ( 1 << *current ) ) )
		{
			style = SS_MEDIUM;
			WP_UseFirstValidSaberStyle( self, &style );
			*current = style;
		}
	}
}

// The game, the story and loaded saves write into playerState_t in many places, so this runs in every frame
static void Skill_Apply( gentity_t *self )
{
	playerState_t	*ps = &self->client->ps;
	const int		kind = Skill_SaberKind( self );
	const int		single = tree.rank[SKILL_SINGLE];
	int				styles = ( 1 << SS_MEDIUM );

	for ( int i = 0; i < NUM_FORCE_POWERS; i++ )
	{
		int wanted = BG_SkillForceLevel( &tree, i );

		if ( i == FP_SABER_OFFENSE )
		{
			wanted = Q_max( 1, tree.rank[kind] );
		}
		else if ( i == FP_SABER_DEFENSE )
		{
			wanted = 1 + Q_min( 2, G_SkillHeldDefense( self ) );
		}
		else if ( i == FP_LIGHTNING && wanted && tree.rank[SKILL_STORM] && ForceLightningCheck2Handed( self ) )
		{//both hands always throw the strongest one
			wanted = 3;
		}

		if ( ps->forcePowerLevel[i] != wanted || !( ps->forcePowersKnown & ( 1 << i ) ) != !wanted )
		{
			Skill_SetForce( self, i, wanted );
		}
	}
	if ( single >= 2 )
	{
		styles |= ( 1 << SS_FAST );
	}
	if ( single >= 3 )
	{
		styles |= ( 1 << SS_STRONG );
	}
	ps->saberStylesKnown = ( ps->saberStylesKnown & ~SKILL_BASIC_STYLES ) | styles;
	Skill_SetStyle( self );
}

static void Skill_TurnOn( gentity_t *self )
{
	const playerState_t *ps = &self->client->ps;

	for ( int i = 0; i < NUM_FORCE_POWERS; i++ )
	{
		tree.story[i] = ps->forcePowerLevel[i];
	}
	tree.storyStyles = ps->saberStylesKnown;
	tree.applied = qtrue;
}

static void Skill_TurnOff( gentity_t *self )
{
	for ( int i = 0; i < NUM_FORCE_POWERS; i++ )
	{
		Skill_SetForce( self, i, tree.story[i] );
	}
	self->client->ps.saberStylesKnown = tree.storyStyles;
	tree.applied = qfalse;
}

// ==============================================================================================================
// the screen
// ==============================================================================================================

static qboolean Skill_CanOpen( const gentity_t *self )
{
	return (qboolean)( self->health > 0
		&& self->client->ps.pm_type == PM_NORMAL
		&& !in_camera
		&& !player_locked
		&& ( self->client->ps.viewEntity <= 0 || self->client->ps.viewEntity >= ENTITYNUM_WORLD ) );
}

// New points, or an older save that sees the tree for the first time
static void Skill_Offer( const gentity_t *self )
{
	if ( skills.leaving || tree.visited > tree.missions || BG_SkillPointsLeft( &tree ) <= 0 || !Skill_CanOpen( self ) )
	{
		skills.offerTime = 0;
		return;
	}
	if ( !skills.offerTime )
	{
		skills.offerTime = level.time + SKILL_OFFER_WAIT;
	}
	else if ( level.time >= skills.offerTime )
	{
		skills.offerTime = 0;
		gi.SendConsoleCommand( "uimenu datapadSkillsMenu\n" );
	}
}

void Svcmd_SkillTree_f( void )
{
	if ( !player || !player->client || !G_PlayerSpawned() )
	{
		return;
	}
	if ( !Q_stricmp( gi.argv( 1 ), "print" ) )
	{
		const playerState_t	*ps = &player->client->ps;
		char				levels[NUM_FORCE_POWERS + 1];

		for ( int i = 0; i < NUM_FORCE_POWERS; i++ )
		{
			levels[i] = (char)( '0' + Com_Clampi( 0, 9, ps->forcePowerLevel[i] ) );
		}
		levels[NUM_FORCE_POWERS] = '\0';
		gi.Printf( "skill tree %s: %d missions, %d points left of %d, data %s\n", g_skillTree->integer ? "on" : "off", tree.missions,
			BG_SkillPointsLeft( &tree ), BG_SkillPoints( &tree ), treeText );
		gi.Printf( "Force levels %s, known %x, saber styles %x, style %d\n", levels, ps->forcePowersKnown, ps->saberStylesKnown, ps->saberAnimLevel );
		return;
	}
	if ( !g_skillTree->integer || !tree.applied )
	{
		gi.Printf( "The skill tree is off, set g_skillTree 1\n" );
		return;
	}
	if ( !Q_stricmp( gi.argv( 1 ), "points" ) )
	{//for tests
		if ( !g_cheats->integer )
		{
			gi.Printf( "Cheats are not enabled on this server.\n" );
			return;
		}
		tree.bonus = atoi( gi.argv( 2 ) );
		Skill_Write();
		return;
	}
	if ( Skill_CanOpen( player ) )
	{
		gi.SendConsoleCommand( "uimenu datapadSkillsMenu\n" );
	}
}

// ==============================================================================================================
// bonuses
// ==============================================================================================================

static qboolean Skill_Enemy( const gentity_t *self, const gentity_t *targ )
{
	return (qboolean)( targ && targ != self && targ->inuse && targ->client && targ->NPC && targ->health > 0
		&& targ->client->playerTeam != self->client->playerTeam
		&& ( targ->client->playerTeam == self->client->enemyTeam || targ->enemy == self ) );
}

static qboolean Skill_CanFall( const gentity_t *targ )
{
	switch ( targ->client->NPC_class )
	{
	case CLASS_ATST:
	case CLASS_DESANN:
	case CLASS_GALAKMECH:
	case CLASS_GONK:
	case CLASS_HAZARD_TROOPER:
	case CLASS_INTERROGATOR:
	case CLASS_MARK1:
	case CLASS_MARK2:
	case CLASS_MOUSE:
	case CLASS_PROBE:
	case CLASS_R2D2:
	case CLASS_R5D2:
	case CLASS_RANCOR:
	case CLASS_REMOTE:
	case CLASS_SAND_CREATURE:
	case CLASS_SEEKER:
	case CLASS_SENTRY:
	case CLASS_VEHICLE:
	case CLASS_WAMPA:
		return qfalse;
	default:
		return (qboolean)!( targ->flags & FL_NO_KNOCKBACK );
	}
}

// Strikes that are stronger just once. All the bits of one swing count as the same strike.
static qboolean Skill_Strike( int *until, int *hit )
{
	if ( *hit && level.time >= *hit && level.time - *hit < SKILL_STRIKE_TIME )
	{
		return qtrue;
	}
	if ( *until <= level.time )
	{
		return qfalse;
	}
	*until = 0;
	*hit = level.time;
	return qtrue;
}

int G_SkillDamage( const gentity_t *targ, const gentity_t *inflictor, const gentity_t *attacker, int damage, int dflags, int mod )
{
	float scale = 1.0f;

	if ( damage <= 0 )
	{
		return damage;
	}
	if ( G_SkillRank( targ, SKILL_TOUGHNESS ) >= 3 && !( dflags & DAMAGE_NO_PROTECTION ) )
	{
		scale *= 0.75f;
	}
	if ( targ != attacker && G_SkillTreeOn( attacker ) )
	{
		const playerState_t	*ps = &attacker->client->ps;
		const qboolean		saber = (qboolean)( mod == MOD_SABER );
		const qboolean		reflected = (qboolean)( inflictor && inflictor->lastEnemy && inflictor->lastEnemy != attacker && inflictor->s.eType == ET_MISSILE );
		const int			num = targ->s.number;

		if ( mod >= MOD_BRYAR && mod <= MOD_CONC_ALT && !reflected )
		{
			scale *= tree.rank[SKILL_FIREPOWER] >= 3 ? 1.5f : tree.rank[SKILL_FIREPOWER] >= 2 ? 1.25f : 1.0f;
		}
		if ( saber )
		{
			const int kind = Skill_SaberKind( attacker );

			if ( kind != SKILL_SINGLE && tree.rank[kind] >= 2 )
			{
				scale *= 1.25f;
			}
			if ( tree.rank[SKILL_SABER_THROW] >= 3 && ps->saberInFlight
				&& ( !ps->dualSabers || Distance( targ->currentOrigin, attacker->currentOrigin ) > 100.0f ) )//the other saber stays in the hand
			{
				scale *= 1.5f;
			}
		}
		if ( saber || mod == MOD_MELEE )
		{
			if ( targ->client && tree.rank[SKILL_PULL] >= 3 && Skill_Strike( &skills.enemy[num].pullUntil, &skills.enemy[num].pullHit ) )
			{
				scale *= 2.0f;
			}
			if ( targ->client && tree.rank[SKILL_SPEED] >= 3 && Skill_Strike( &skills.dashStrike, &skills.dashStrikeHit ) )
			{
				scale *= 2.0f;
			}
		}
		if ( ps->forcePowersActive & ( 1 << FP_RAGE ) )
		{
			scale *= 2.0f;
		}
		if ( targ->client && tree.rank[SKILL_SENSE] >= 3 && ( ps->forcePowersActive & ( 1 << FP_SEE ) ) )
		{
			scale *= 1.25f;
		}
	}
	if ( scale == 1.0f )
	{
		return damage;
	}
	const int scaled = Q_max( 1, (int)( damage * scale + 0.5f ) );
	if ( g_skillTreeDebug->integer )
	{
		gi.Printf( "skills %d: damage %d to %d, target %d, mod %d\n", level.time, damage, scaled, targ->s.number, mod );
	}
	return scaled;
}

void G_SkillKill( const gentity_t *targ, gentity_t *attacker )
{
	if ( targ != attacker && targ->client && G_SkillRank( attacker, SKILL_RAGE ) >= 2
		&& ( attacker->client->ps.forcePowersActive & ( 1 << FP_RAGE ) ) && attacker->health > 0 )
	{
		attacker->health = Q_max( attacker->health, Q_min( attacker->client->ps.stats[STAT_MAX_HEALTH], attacker->health + 15 ) );
		attacker->client->ps.stats[STAT_HEALTH] = attacker->health;
	}
}

float G_SkillGunSpread( const gentity_t *ent )
{
	const int rank = G_SkillRank( ent, SKILL_FIREPOWER );

	return rank >= 3 ? 0.0f : rank >= 1 ? 0.5f : 1.0f;
}

qboolean G_SkillKickFells( const gentity_t *ent )
{
	return (qboolean)( G_SkillRank( ent, SKILL_STAFF ) >= 3 && ent->client->ps.weapon == WP_SABER && Skill_SaberKind( ent ) == SKILL_STAFF );
}

int G_SkillMaxArmor( const gentity_t *ent )
{
	return ent->client->ps.stats[STAT_MAX_HEALTH] + ( G_SkillRank( ent, SKILL_TOUGHNESS ) >= 1 ? 50 : 0 );
}

void G_SkillPushed( const gentity_t *self, const gentity_t *targ, qboolean pull )
{
	if ( G_SkillRank( self, pull ? SKILL_PULL : SKILL_PUSH ) < 3 || !targ->client )
	{
		return;
	}
	if ( pull )
	{
		skills.enemy[targ->s.number].pullUntil = level.time + SKILL_PULL_WAIT;
	}
	else
	{
		skills.enemy[targ->s.number].pushUntil = level.time + SKILL_SLAM_TIME;
		VectorCopy( targ->client->ps.velocity, skills.enemy[targ->s.number].velocity );
	}
}

// Pushed enemies that fly into a wall
static void Skill_Slams( gentity_t *self )
{
	for ( int i = 1; i < globals.num_entities; i++ )
	{
		gentity_t	*targ = &g_entities[i];
		int			*until = &skills.enemy[i].pushUntil;
		vec3_t		dir, mins, end;
		trace_t		trace;

		if ( !*until )
		{
			continue;
		}
		if ( *until <= level.time || !PInUse( i ) || !targ->client || targ->health <= 0 )
		{
			*until = 0;
			continue;
		}
		VectorSet( dir, skills.enemy[i].velocity[0], skills.enemy[i].velocity[1], 0.0f );
		VectorCopy( targ->client->ps.velocity, skills.enemy[i].velocity );
		if ( VectorNormalize( dir ) < SKILL_SLAM_SPEED )
		{
			continue;
		}
		VectorCopy( targ->mins, mins );
		mins[2] += STEPSIZE;
		VectorMA( targ->currentOrigin, 8.0f, dir, end );
		gi.trace( &trace, targ->currentOrigin, mins, targ->maxs, end, i, MASK_SOLID, (EG2_Collision)0, 0 );
		if ( trace.startsolid || trace.fraction >= 1.0f || trace.plane.normal[2] > MIN_WALK_NORMAL || DotProduct( trace.plane.normal, dir ) > -0.5f )
		{
			continue;
		}
		*until = 0;
		if ( g_skillTreeDebug->integer )
		{
			gi.Printf( "skills %d: %d hit a wall\n", level.time, i );
		}
		G_SoundOnEnt( targ, CHAN_BODY, va( "sound/weapons/melee/punch%d.mp3", Q_irand( 1, 4 ) ) );
		G_Damage( targ, self, self, dir, trace.endpos, SKILL_SLAM_DAMAGE, DAMAGE_NO_KNOCKBACK|DAMAGE_NO_ARMOR, MOD_IMPACT );
	}
}

// Running into an enemy during a dash, a slide or a jump off a wall
static void Skill_Bumps( gentity_t *self, qboolean dashing )
{
	playerState_t	*ps = &self->client->ps;
	const qboolean	jump = (qboolean)( tree.rank[SKILL_WALL_RUN] >= 1 && PM_WallJumpFlight( ps ) );
	gentity_t		*list[MAX_GENTITIES];
	vec3_t			dir, mins, maxs;

	if ( !jump && !( tree.rank[SKILL_SPEED] >= 1 && ( dashing || PM_CrouchSlideActive( ps ) ) ) )
	{
		return;
	}
	VectorSet( dir, ps->velocity[0], ps->velocity[1], 0.0f );
	if ( VectorNormalize( dir ) < SKILL_BUMP_SPEED )
	{
		return;
	}
	for ( int i = 0; i < 3; i++ )
	{
		mins[i] = self->absmin[i] + Q_min( 0.0f, dir[i] * SKILL_BUMP_REACH );
		maxs[i] = self->absmax[i] + Q_max( 0.0f, dir[i] * SKILL_BUMP_REACH );
	}
	const int count = gi.EntitiesInBox( mins, maxs, list, MAX_GENTITIES );
	for ( int i = 0; i < count; i++ )
	{
		gentity_t	*targ = list[i];
		int			*last = &skills.enemy[targ->s.number].bumpTime;
		vec3_t		to;

		if ( !Skill_Enemy( self, targ ) || !Skill_CanFall( targ ) || PM_InKnockDown( &targ->client->ps )
			|| ( *last && level.time - *last < SKILL_BUMP_PAUSE ) )
		{
			continue;
		}
		VectorSubtract( targ->currentOrigin, self->currentOrigin, to );
		if ( DotProduct( to, dir ) <= 0.0f )
		{//already behind
			continue;
		}
		*last = level.time;
		if ( g_skillTreeDebug->integer )
		{
			gi.Printf( "skills %d: ran into %d\n", level.time, targ->s.number );
		}
		G_SoundOnEnt( targ, CHAN_BODY, va( "sound/weapons/melee/punch%d.mp3", Q_irand( 1, 4 ) ) );
		G_Knockdown( targ, self, dir, 300, qtrue );
	}
}

// ==============================================================================================================

void G_SkillTreeInit( void )
{
	memset( &skills, 0, sizeof( skills ) );
	treeRead = qfalse;
}

void G_SkillTreeFrame( void )
{
	if ( !player || !player->client || !G_PlayerSpawned() )
	{//a loaded save puts the player in place later than the map starts
		return;
	}
	if ( level.time < skills.lastTime )
	{
		memset( &skills, 0, sizeof( skills ) );
	}
	skills.lastTime = level.time;

	Skill_Read();
	if ( !g_skillTree->integer )
	{
		if ( tree.applied )
		{
			Skill_TurnOff( player );
			Skill_Write();
		}
		return;
	}
	if ( !tree.applied )
	{
		Skill_TurnOn( player );
	}
	tree.missions = Q_max( tree.missions, Skill_Missions( qfalse ) );
	Skill_Write();
	Skill_Apply( player );
	Skill_Offer( player );

	if ( player->health <= 0 || in_camera )
	{
		return;
	}
	const qboolean dash = WP_PlayerDashing();
	const qboolean dashing = (qboolean)( dash || PM_InRoll( &player->client->ps ) );
	if ( dashing && ( !skills.dashing || skills.dashStrike ) )
	{//counted from the end of the move
		skills.dashStrike = level.time + SKILL_STRIKE_WAIT;
	}
	skills.dashing = dashing;
	Skill_Bumps( player, dash );
	Skill_Slams( player );
}
