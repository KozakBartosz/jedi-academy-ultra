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

// bg_skilltree.h -- Path of Jedi: the skills, their prices and the rules. Built into the game library and into the engine,
// because the menu code lives there. docs/path-of-jedi.html is the design.

#ifndef __BG_SKILLTREE_H__
#define __BG_SKILLTREE_H__

#include "../qcommon/q_shared.h"

#define SKILL_MAX_RANKS			3
#define SKILL_MAX_PARENTS		3
#define SKILL_POINTS_START		3
#define SKILL_POINTS_MISSION	2		// without XP
#define SKILL_XP_NONE			-1		// a new game or a save from before XP: each finished mission counts as one more point
#define SKILL_XP_POINT			1000	// XP for a point, a mission gives only one point then

typedef enum
{
	BRANCH_SABER,
	BRANCH_MERCENARY,
	BRANCH_DARK,
	BRANCH_FORCE,
	BRANCH_LIGHT,
	BRANCH_MOVEMENT,
	NUM_BRANCHES
} skillBranch_t;

// Saves keep the ranks in this order: add new skills at the end
typedef enum
{
	SKILL_STAFF,
	SKILL_SINGLE,
	SKILL_DUAL,
	SKILL_HELD_DEFENSE,
	SKILL_DEFLECT,
	SKILL_SABER_THROW,

	SKILL_FIREPOWER,
	SKILL_GRAPPLE,
	SKILL_TOUGHNESS,
	SKILL_SNIPER_EYE,
	SKILL_FLAMETHROWER,
	SKILL_OFFHAND_PISTOL,
	SKILL_JETPACK,

	SKILL_LIGHTNING,
	SKILL_GRIP,
	SKILL_DRAIN,
	SKILL_CHAIN_LIGHTNING,
	SKILL_SOUL_HARVEST,
	SKILL_BLOOD_BLADE,
	SKILL_STORM,
	SKILL_RAGE,

	SKILL_PUSH,
	SKILL_PULL,
	SKILL_SENSE,
	SKILL_REPULSE,
	SKILL_BATTLE_FOCUS,
	SKILL_FORCE_THROW,

	SKILL_ABSORB,
	SKILL_PROTECT,
	SKILL_MIND_TRICK,
	SKILL_SECOND_WIND,
	SKILL_STASIS,
	SKILL_HEAL,

	SKILL_SPEED,
	SKILL_JUMP,
	SKILL_WALL_RUN,
	SKILL_DROP_SLAM,
	SKILL_AIR_SLASH,
	SKILL_PHASE_DASH,

	NUM_SKILLS,
	SKILL_NONE = -1
} skill_t;

typedef struct
{
	skillBranch_t	branch;
	int				ring;						// 1 = next to the middle, 3 = outside
	const char		*icon;
	const char		*name;
	int				ranks;
	int				ready;						// how many of the ranks do something already, the rest is crossed out
	int				cost[SKILL_MAX_RANKS];
	int				parents[SKILL_MAX_PARENTS];	// a rank in any of them opens this one, SKILL_NONE = no more
	const char		*desc[SKILL_MAX_RANKS];
} skillDef_t;

typedef struct
{
	int		rank[NUM_SKILLS];
	int		missions;				// completed ones
	int		visited;				// missions + 1 when the points were last offered, 0 = never
	int		bonus;					// points from the console command

	int			xp;					// SKILL_XP_NONE = not counted yet
	int			mapKills;			// XP for the enemies of this map
	qboolean	xpOn;				// g_skillTreeXP, kept here because the engine does not see changes of it in time

	// What the story gave. The tree puts its own levels in playerState_t, turning it off brings these back.
	qboolean	applied;
	int			story[NUM_FORCE_POWERS];
	int			storyStyles;
} skillTree_t;

extern const skillDef_t	skillDefs[NUM_SKILLS];
extern const char		*const skillBranchNames[NUM_BRANCHES];
extern const vec4_t		skillBranchColors[NUM_BRANCHES];

void		BG_SkillTreeParse( skillTree_t *tree, const char *text );
const char	*BG_SkillTreeText( const skillTree_t *tree );		// static buffer

int			BG_SkillPoints( const skillTree_t *tree );			// all that were earned
int			BG_SkillPointsSpent( const skillTree_t *tree );
int			BG_SkillXP( const skillTree_t *tree );				// on the way to the next point, 0 to SKILL_XP_POINT - 1
int			BG_SkillLevel( const skillTree_t *tree );				// 1 and one more for every point from XP
int			BG_SkillPointsLeft( const skillTree_t *tree );

qboolean	BG_SkillOpen( const skillTree_t *tree, int skill );	// is there a way to it?
qboolean	BG_SkillCanTake( const skillTree_t *tree, int skill );
qboolean	BG_SkillTake( skillTree_t *tree, int skill );
// Skills that are left without a way to them go too. floor = ranks that have to stay, NULL = none
qboolean	BG_SkillUndo( skillTree_t *tree, int skill, const int *floor );
qboolean	BG_SkillReset( skillTree_t *tree, const int *floor );	// qfalse = nothing to give back

int			BG_SkillForceLevel( const skillTree_t *tree, int forcePower );	// Saber Offense depends on the sabers in hand, here it is 1
// The story counts on some powers. qtrue = the tree gives less than the story did, so the player may be stuck in front of a door.
qboolean	BG_SkillStuck( const skillTree_t *tree );

#endif
