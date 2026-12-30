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

// bg_skilltree.cpp -- Path of Jedi: the skills, their prices and the rules

#include "bg_skilltree.h"

const char *const skillBranchNames[NUM_BRANCHES] = { "Saber", "Mercenary", "Dark Side", "Force", "Light Side", "Movement" };

const vec4_t skillBranchColors[NUM_BRANCHES] =
{
	{ 0.47f, 0.78f, 0.51f, 1.0f },	// saber
	{ 0.85f, 0.60f, 0.32f, 1.0f },	// mercenary
	{ 0.82f, 0.32f, 0.38f, 1.0f },	// dark
	{ 0.42f, 0.67f, 0.85f, 1.0f },	// force
	{ 0.77f, 0.89f, 0.94f, 1.0f },	// light
	{ 0.65f, 0.51f, 0.82f, 1.0f },	// movement
};

const skillDef_t skillDefs[NUM_SKILLS] =
{
	{//SKILL_STAFF
		BRANCH_SABER, 1, "gfx/hud/w_icon_saberstaff", "Saberstaff", 3, 3, { 1, 1, 1 }, { SKILL_NONE, SKILL_NONE, SKILL_NONE },
		{
			"Unlocks saberstaff special attacks.",
			"Saberstaff deals +25% damage.",
			"Kick chains mid-combo and knocks enemies down."
		}
	},
	{//SKILL_SINGLE
		BRANCH_SABER, 1, "gfx/hud/w_icon_lightsaber", "Single Saber", 3, 3, { 1, 1, 1 }, { SKILL_NONE, SKILL_NONE, SKILL_NONE },
		{
			"Medium (yellow) style and its special attack.",
			"Fast (blue) style and its special attack.",
			"Heavy (red) style and its special attack."
		}
	},
	{//SKILL_DUAL
		BRANCH_SABER, 1, "gfx/hud/w_icon_duallightsaber", "Dual Sabers", 3, 3, { 1, 1, 1 }, { SKILL_NONE, SKILL_NONE, SKILL_NONE },
		{
			"Unlocks dual-saber special attacks.",
			"Dual sabers deal +25% damage.",
			"Attack while simultaneously deflecting blaster bolts."
		}
	},
	{//SKILL_HELD_DEFENSE
		BRANCH_SABER, 2, "gfx/hud/i_icon_shieldwall", "Held Defense", 3, 2, { 1, 1, 2 }, { SKILL_STAFF, SKILL_SINGLE, SKILL_NONE },
		{
			"Blocked shots cost half Force. Available for Staff & Single Saber.",
			"While tired, block 75% of shots instead of 50%.",
			"Living Shield: no fatigue while standing, deflects rockets & 90% lightning."
		}
	},
	{//SKILL_DEFLECT
		BRANCH_SABER, 2, "gfx/mp/f_icon_saber_defend", "Precision Deflect", 3, 2, { 1, 1, 2 }, { SKILL_SINGLE, SKILL_DUAL, SKILL_NONE },
		{
			"200 ms perfect block window, reflected shots +50% dmg. Available for Single & Dual.",
			"250 ms window, reflected shots deal 2x damage & pierce enemies.",
			"Still Point: after a perfect block, next 1.5 s of shots reflect perfectly."
		}
	},
	{//SKILL_SABER_THROW
		BRANCH_SABER, 3, "gfx/mp/f_icon_saber_throw", "Saber Throw", 3, 3, { 3, 1, 1 }, { SKILL_HELD_DEFENSE, SKILL_DEFLECT, SKILL_NONE },
		{
			"Throw any lightsaber straight ahead and call it back.",
			"Steer the blade in flight.",
			"Blade seeks nearby targets and deals +50% damage."
		}
	},
	{//SKILL_FIREPOWER
		BRANCH_MERCENARY, 1, "gfx/hud/w_icon_blaster", "Firepower", 3, 3, { 1, 1, 1 }, { SKILL_NONE, SKILL_NONE, SKILL_NONE },
		{
			"Weapon spread reduced by half.",
			"All firearms deal +25% damage.",
			"+50% damage with zero spread."
		}
	},
	{//SKILL_GRAPPLE
		BRANCH_MERCENARY, 1, "gfx/hud/i_icon_goodie_key", "Grapple Line", 3, 0, { 1, 1, 1 }, { SKILL_NONE, SKILL_NONE, SKILL_NONE },
		{
			"Pull yourself up ledges and trigger Force puzzles.",
			"Grapple pulls enemies straight to you.",
			"Binds an enemy for several seconds, Boba Fett style."
		}
	},
	{//SKILL_TOUGHNESS
		BRANCH_MERCENARY, 1, "gfx/hud/i_icon_big_bacta", "Toughness", 3, 3, { 1, 1, 1 }, { SKILL_NONE, SKILL_NONE, SKILL_NONE },
		{
			"Max armor increased by 50.",
			"Bacta heals twice as much.",
			"Take 25% less damage from all sources."
		}
	},
	{//SKILL_SNIPER_EYE
		BRANCH_MERCENARY, 2, "gfx/hud/w_icon_disruptor", "Sniper Eye", 1, 0, { 2, 0, 0 }, { SKILL_FIREPOWER, SKILL_NONE, SKILL_NONE },
		{
			"Time slows while scoped; shots against unaware enemies deal 3x damage."
		}
	},
	{//SKILL_FLAMETHROWER
		BRANCH_MERCENARY, 2, "gfx/hud/w_icon_flechette", "Flamethrower", 1, 0, { 2, 0, 0 }, { SKILL_GRAPPLE, SKILL_TOUGHNESS, SKILL_NONE },
		{
			"Wrist flamethrower burst. Hit enemies burn for 3 s."
		}
	},
	{//SKILL_OFFHAND_PISTOL
		BRANCH_MERCENARY, 3, "gfx/hud/w_icon_blaster_pistol", "Off-Hand Pistol", 1, 1, { 5, 0, 0 }, { SKILL_SNIPER_EYE, SKILL_NONE, SKILL_NONE },
		{
			"Fire a blaster pistol in your left hand while wielding a lightsaber."
		}
	},
	{//SKILL_JETPACK
		BRANCH_MERCENARY, 3, "gfx/hud/i_icon_jetpack", "Jetpack", 1, 0, { 4, 0, 0 }, { SKILL_FLAMETHROWER, SKILL_NONE, SKILL_NONE },
		{
			"Fly freely as long as you have fuel."
		}
	},
	{//SKILL_LIGHTNING
		BRANCH_DARK, 1, "gfx/mp/f_icon_dk_l1", "Lightning", 3, 3, { 1, 1, 1 }, { SKILL_NONE, SKILL_NONE, SKILL_NONE },
		{
			"Short shock burst.",
			"Hold the key for a continuous stream.",
			"Hits everyone in front of you, up to 80 dmg/s."
		}
	},
	{//SKILL_GRIP
		BRANCH_DARK, 1, "gfx/mp/f_icon_dk_grip", "Grip", 3, 3, { 1, 1, 1 }, { SKILL_NONE, SKILL_NONE, SKILL_NONE },
		{
			"Seize an enemy and hold them in place.",
			"Lift them into the air and choke them.",
			"Move and throw them around. +50% choke damage."
		}
	},
	{//SKILL_DRAIN
		BRANCH_DARK, 1, "gfx/mp/f_icon_dk_drain", "Drain", 3, 3, { 1, 1, 1 }, { SKILL_NONE, SKILL_NONE, SKILL_NONE },
		{
			"Drain health from a single enemy to heal yourself.",
			"Drain twice as much health.",
			"Drain everyone in front of you, up to 125% health."
		}
	},
	{//SKILL_CHAIN_LIGHTNING
		BRANCH_DARK, 2, "gfx/hud/w_icon_demp2", "Chain Lightning", 1, 0, { 2, 0, 0 }, { SKILL_LIGHTNING, SKILL_NONE, SKILL_NONE },
		{
			"Lightning arcs from the primary target to two nearby enemies."
		}
	},
	{//SKILL_SOUL_HARVEST
		BRANCH_DARK, 2, "gfx/mp/f_icon_dk_forceother", "Soul Harvest", 1, 0, { 2, 0, 0 }, { SKILL_GRIP, SKILL_NONE, SKILL_NONE },
		{
			"Every kill restores 20 Force."
		}
	},
	{//SKILL_BLOOD_BLADE
		BRANCH_DARK, 2, "gfx/menus/saber_icon_orange", "Blood Blade", 1, 0, { 2, 0, 0 }, { SKILL_DRAIN, SKILL_NONE, SKILL_NONE },
		{
			"Every lightsaber hit restores 5 health."
		}
	},
	{//SKILL_STORM
		BRANCH_DARK, 3, "gfx/mp/f_icon_dk_destruction", "Two-Handed Storm", 1, 1, { 4, 0, 0 }, { SKILL_CHAIN_LIGHTNING, SKILL_NONE, SKILL_NONE },
		{
			"Sheathe your saber to unleash dual-hand lightning (up to 110 dmg/s)."
		}
	},
	{//SKILL_RAGE
		BRANCH_DARK, 3, "gfx/mp/f_icon_dk_rage", "Dark Rage", 3, 3, { 3, 1, 2 }, { SKILL_SOUL_HARVEST, SKILL_BLOOD_BLADE, SKILL_NONE },
		{
			"Faster and deal 2x damage, but drain health and can die.",
			"Each kill restores 15 health.",
			"Enemies cannot kill you while Dark Rage is active."
		}
	},
	{//SKILL_PUSH
		BRANCH_FORCE, 1, "gfx/mp/f_icon_push", "Push", 3, 3, { 1, 1, 1 }, { SKILL_NONE, SKILL_NONE, SKILL_NONE },
		{
			"Push enemies back and open Force-pushable doors.",
			"Push multiple enemies at once.",
			"Slam enemies into walls for 40 impact damage."
		}
	},
	{//SKILL_PULL
		BRANCH_FORCE, 1, "gfx/mp/f_icon_pull", "Pull", 3, 3, { 1, 1, 1 }, { SKILL_NONE, SKILL_NONE, SKILL_NONE },
		{
			"Rip weapons from hands and pull distant switches.",
			"Pull multiple enemies at once.",
			"Pulled enemies take 2x damage from your next strike."
		}
	},
	{//SKILL_SENSE
		BRANCH_FORCE, 1, "gfx/mp/f_icon_sight", "Sense", 3, 3, { 1, 1, 1 }, { SKILL_NONE, SKILL_NONE, SKILL_NONE },
		{
			"Highlights enemies in view and key puzzle objects.",
			"See enemies through walls.",
			"Deal +25% damage to enemies while Sense is active."
		}
	},
	{//SKILL_REPULSE
		BRANCH_FORCE, 2, "gfx/mp/f_icon_repulse", "Repulse", 1, 1, { 2, 0, 0 }, { SKILL_PUSH, SKILL_PULL, SKILL_NONE },
		{
			"Throw everyone around you away. Hold the key to charge it, up to 50 damage."
		}
	},
	{//SKILL_BATTLE_FOCUS
		BRANCH_FORCE, 2, "gfx/mp/f_icon_lt_healother", "Battle Focus", 1, 0, { 2, 0, 0 }, { SKILL_SENSE, SKILL_NONE, SKILL_NONE },
		{
			"While Sense is active, every strike and shot deals +50% damage."
		}
	},
	{//SKILL_FORCE_THROW
		BRANCH_FORCE, 3, "gfx/mp/f_icon_pull", "Force Throw", 1, 0, { 4, 0, 0 }, { SKILL_REPULSE, SKILL_NONE, SKILL_NONE },
		{
			"Seize an enemy in mid-air like Grip, then hurl them into other enemies - bowling over and damaging everyone on impact."
		}
	},
	{//SKILL_ABSORB
		BRANCH_LIGHT, 1, "gfx/mp/f_icon_lt_absorb", "Absorb", 3, 3, { 1, 1, 1 }, { SKILL_NONE, SKILL_NONE, SKILL_NONE },
		{
			"Weakens Force attacks against you and turns them into Force.",
			"Much weaker Force attacks. Can be used while moving.",
			"Complete immunity to Force attacks."
		}
	},
	{//SKILL_PROTECT
		BRANCH_LIGHT, 1, "gfx/mp/f_icon_lt_protect", "Protect", 3, 3, { 1, 1, 1 }, { SKILL_NONE, SKILL_NONE, SKILL_NONE },
		{
			"-25% damage taken while you have Force.",
			"-50% damage, can toggle while moving.",
			"-75% damage and immune to knockback."
		}
	},
	{//SKILL_MIND_TRICK
		BRANCH_LIGHT, 1, "gfx/mp/f_icon_lt_telepathy", "Mind Trick", 3, 3, { 1, 1, 1 }, { SKILL_NONE, SKILL_NONE, SKILL_NONE },
		{
			"Target ignores you for 10 s.",
			"Affects all enemies near the target.",
			"Target switches sides and fights for you."
		}
	},
	{//SKILL_SECOND_WIND
		BRANCH_LIGHT, 2, "gfx/hud/i_icon_medkit", "Second Wind", 1, 0, { 3, 0, 0 }, { SKILL_ABSORB, SKILL_PROTECT, SKILL_NONE },
		{
			"Once per mission, a lethal hit leaves you at 1 health."
		}
	},
	{//SKILL_STASIS
		BRANCH_LIGHT, 2, "gfx/mp/f_icon_lt_stasis", "Stasis", 1, 1, { 2, 0, 0 }, { SKILL_MIND_TRICK, SKILL_NONE, SKILL_NONE },
		{
			"Freeze multiple enemies in place for several seconds."
		}
	},
	{//SKILL_HEAL
		BRANCH_LIGHT, 3, "gfx/mp/f_icon_lt_heal", "Heal", 3, 3, { 4, 1, 2 }, { SKILL_SECOND_WIND, SKILL_STASIS, SKILL_NONE },
		{
			"Heal yourself while standing still.",
			"Heal while moving.",
			"Heal even during combat."
		}
	},
	{//SKILL_SPEED
		BRANCH_MOVEMENT, 1, "gfx/mp/f_icon_speed", "Speed & Dash", 3, 3, { 1, 1, 1 }, { SKILL_NONE, SKILL_NONE, SKILL_NONE },
		{
			"World slows to 75% speed. Dash & slide knock down enemies.",
			"World slows to 50%. Entire roll animation is invulnerable.",
			"World slows to 25%. First strike after dash or roll deals 2x damage."
		}
	},
	{//SKILL_JUMP
		BRANCH_MOVEMENT, 1, "gfx/mp/f_icon_levitation", "Force Jump", 3, 3, { 1, 1, 1 }, { SKILL_NONE, SKILL_NONE, SKILL_NONE },
		{
			"Jump 3x higher.",
			"Jump 6x higher.",
			"Jump 12x higher."
		}
	},
	{//SKILL_WALL_RUN
		BRANCH_MOVEMENT, 1, "gfx/mp/f_icon_pull", "Wall Run", 3, 3, { 1, 1, 1 }, { SKILL_NONE, SKILL_NONE, SKILL_NONE },
		{
			"Jumping off a wall into an enemy knocks them down.",
			"Wall running costs half as much Force.",
			"Chaining to another wall resets full wall-run duration."
		}
	},
	{//SKILL_DROP_SLAM
		BRANCH_MOVEMENT, 2, "gfx/mp/f_icon_push", "Drop Slam", 1, 0, { 2, 0, 0 }, { SKILL_SPEED, SKILL_JUMP, SKILL_NONE },
		{
			"Dash straight down. Knocks down nearby enemies for 50 damage."
		}
	},
	{//SKILL_AIR_SLASH
		BRANCH_MOVEMENT, 2, "gfx/mp/f_icon_saber_attack", "Wall & Air Slash", 1, 0, { 2, 0, 0 }, { SKILL_JUMP, SKILL_WALL_RUN, SKILL_NONE },
		{
			"Slashing during a wall run or in mid-air deals 2x damage and knocks enemies down."
		}
	},
	{//SKILL_PHASE_DASH
		BRANCH_MOVEMENT, 3, "gfx/menus/skilltree_dash", "Phase Dash", 1, 0, { 4, 0, 0 }, { SKILL_DROP_SLAM, SKILL_NONE, SKILL_NONE },
		{
			"Dash straight through enemies, damaging and staggering everyone in your path."
		}
	},
};

// ==============================================================================================================
// In the cvar and in saves:  1 <missions> <visited> <bonus> <applied> <styles> <ranks> <story levels> <xp> <xp of this map> <xp on>
// Ranks and story levels are a digit for each skill and each Force power. A shorter list is fine: the rest is 0, and no XP
// means a save from before it.
// ==============================================================================================================

static void SkillTree_ParseDigits( const char *text, int *to, int count )
{
	for ( int i = 0; i < count && text[i] >= '0' && text[i] <= '9'; i++ )
	{
		to[i] = text[i] - '0';
	}
}

static qboolean SkillTree_Reached( const int *rank, int skill )
{
	const skillDef_t *def = &skillDefs[skill];

	if ( def->ring == 1 )
	{
		return qtrue;
	}
	for ( int i = 0; i < SKILL_MAX_PARENTS && def->parents[i] != SKILL_NONE; i++ )
	{
		const int parent = def->parents[i];
		if ( rank[parent] > 0 )
		{
			return qtrue;
		}
		// Nobody can buy a crossed out skill, so it would close everything behind it. The way leads through it instead,
		// from a skill of the first ring that was bought.
		if ( !skillDefs[parent].ready && skillDefs[parent].ring > 1 && SkillTree_Reached( rank, parent ) )
		{
			return qtrue;
		}
	}
	return qfalse;
}

// Drops the skills that have no way to them any more
static void SkillTree_Clean( int *rank )
{
	int reached[NUM_SKILLS] = { 0 };

	for ( qboolean again = qtrue; again; )
	{
		again = qfalse;
		for ( int i = 0; i < NUM_SKILLS; i++ )
		{
			if ( rank[i] > 0 && !reached[i] && SkillTree_Reached( reached, i ) )
			{
				reached[i] = rank[i];
				again = qtrue;
			}
		}
	}
	memcpy( rank, reached, sizeof( reached ) );
}

void BG_SkillTreeParse( skillTree_t *tree, const char *text )
{
	int		version = 0, applied = 0;
	char	ranks[NUM_SKILLS + 1] = { 0 }, story[NUM_FORCE_POWERS + 1] = { 0 };

	memset( tree, 0, sizeof( *tree ) );
	tree->xp = SKILL_XP_NONE;
	tree->xpOn = qtrue;
	if ( sscanf( text, "%d %d %d %d %d %d", &version, &tree->missions, &tree->visited, &tree->bonus, &applied, &tree->storyStyles ) != 6 || version != 1 )
	{
		memset( tree, 0, sizeof( *tree ) );
		tree->xp = SKILL_XP_NONE;
		tree->xpOn = qtrue;
		return;
	}
	for ( int i = 0; i < 6 && text; i++ )
	{
		text = strchr( text, ' ' );
		text = text ? text + 1 : NULL;
	}
	if ( text )
	{
		Q_strncpyz( ranks, text, sizeof( ranks ) );
		text = strchr( text, ' ' );
	}
	if ( text )
	{
		Q_strncpyz( story, text + 1, sizeof( story ) );
		text = strchr( text + 1, ' ' );
	}
	if ( text )
	{
		int xp, mapKills, xpOn;

		if ( sscanf( text, "%d %d %d", &xp, &mapKills, &xpOn ) == 3 )
		{
			tree->xp = Q_max( SKILL_XP_NONE, xp );
			tree->mapKills = mapKills;
			tree->xpOn = (qboolean)( xpOn != 0 );
		}
	}
	SkillTree_ParseDigits( ranks, tree->rank, NUM_SKILLS );
	SkillTree_ParseDigits( story, tree->story, NUM_FORCE_POWERS );
	tree->applied = (qboolean)( applied != 0 );
	for ( int i = 0; i < NUM_SKILLS; i++ )
	{//the number of ranks can change between versions
		tree->rank[i] = Com_Clampi( 0, skillDefs[i].ready, tree->rank[i] );
	}
	SkillTree_Clean( tree->rank );
}

const char *BG_SkillTreeText( const skillTree_t *tree )
{
	static char	text[256];
	char		ranks[NUM_SKILLS + 1], story[NUM_FORCE_POWERS + 1];

	for ( int i = 0; i < NUM_SKILLS; i++ )
	{
		ranks[i] = (char)( '0' + Com_Clampi( 0, 9, tree->rank[i] ) );
	}
	for ( int i = 0; i < NUM_FORCE_POWERS; i++ )
	{
		story[i] = (char)( '0' + Com_Clampi( 0, 9, tree->story[i] ) );
	}
	ranks[NUM_SKILLS] = story[NUM_FORCE_POWERS] = '\0';
	Com_sprintf( text, sizeof( text ), "1 %d %d %d %d %d %s %s %d %d %d", tree->missions, tree->visited, tree->bonus, tree->applied ? 1 : 0,
		tree->storyStyles, ranks, story, tree->xp, tree->mapKills, tree->xpOn ? 1 : 0 );
	return text;
}

// ==============================================================================================================
// points and rules
// ==============================================================================================================

int BG_SkillPoints( const skillTree_t *tree )
{
	const int perMission = tree->xpOn && tree->xp != SKILL_XP_NONE ? 1 : SKILL_POINTS_MISSION;

	return SKILL_POINTS_START + tree->missions * perMission + tree->bonus + ( tree->xpOn ? Q_max( 0, tree->xp ) / SKILL_XP_POINT : 0 );
}

int BG_SkillXP( const skillTree_t *tree )
{
	return Q_max( 0, tree->xp ) % SKILL_XP_POINT;
}

int BG_SkillLevel( const skillTree_t *tree )
{
	return Q_max( 0, tree->xp ) / SKILL_XP_POINT + 1;
}

int BG_SkillPointsSpent( const skillTree_t *tree )
{
	int spent = 0;

	for ( int i = 0; i < NUM_SKILLS; i++ )
	{
		for ( int k = 0; k < tree->rank[i]; k++ )
		{
			spent += skillDefs[i].cost[k];
		}
	}
	return spent;
}

int BG_SkillPointsLeft( const skillTree_t *tree )
{
	return BG_SkillPoints( tree ) - BG_SkillPointsSpent( tree );
}

qboolean BG_SkillOpen( const skillTree_t *tree, int skill )
{
	return SkillTree_Reached( tree->rank, skill );
}

qboolean BG_SkillCanTake( const skillTree_t *tree, int skill )
{
	const int rank = tree->rank[skill];

	return (qboolean)( rank < skillDefs[skill].ready
		&& BG_SkillOpen( tree, skill )
		&& skillDefs[skill].cost[rank] <= BG_SkillPointsLeft( tree ) );
}

qboolean BG_SkillTake( skillTree_t *tree, int skill )
{
	if ( skill < 0 || skill >= NUM_SKILLS || !BG_SkillCanTake( tree, skill ) )
	{
		return qfalse;
	}
	tree->rank[skill]++;
	return qtrue;
}

qboolean BG_SkillUndo( skillTree_t *tree, int skill, const int *floor )
{
	int rank[NUM_SKILLS];

	if ( skill < 0 || skill >= NUM_SKILLS || !tree->rank[skill] )
	{
		return qfalse;
	}
	memcpy( rank, tree->rank, sizeof( rank ) );
	rank[skill]--;
	SkillTree_Clean( rank );
	for ( int i = 0; floor && i < NUM_SKILLS; i++ )
	{
		if ( rank[i] < floor[i] )
		{
			return qfalse;
		}
	}
	memcpy( tree->rank, rank, sizeof( rank ) );
	return qtrue;
}

qboolean BG_SkillReset( skillTree_t *tree, const int *floor )
{
	qboolean changed = qfalse;

	for ( int i = 0; i < NUM_SKILLS; i++ )
	{
		const int left = floor ? floor[i] : 0;
		if ( tree->rank[i] != left )
		{
			tree->rank[i] = left;
			changed = qtrue;
		}
	}
	return changed;
}

// ==============================================================================================================
// levels of the Force powers
// ==============================================================================================================

int BG_SkillForceLevel( const skillTree_t *tree, int forcePower )
{
	static const struct { int power, skill; } same[] =
	{
		{ FP_HEAL, SKILL_HEAL }, { FP_LEVITATION, SKILL_JUMP }, { FP_SPEED, SKILL_SPEED }, { FP_PUSH, SKILL_PUSH }, { FP_PULL, SKILL_PULL },
		{ FP_TELEPATHY, SKILL_MIND_TRICK }, { FP_GRIP, SKILL_GRIP }, { FP_LIGHTNING, SKILL_LIGHTNING }, { FP_SABERTHROW, SKILL_SABER_THROW },
		{ FP_RAGE, SKILL_RAGE }, { FP_PROTECT, SKILL_PROTECT }, { FP_ABSORB, SKILL_ABSORB }, { FP_DRAIN, SKILL_DRAIN }, { FP_SEE, SKILL_SENSE },
	};

	switch ( forcePower )
	{
	case FP_SABER_OFFENSE:
		return 1;
	case FP_SABER_DEFENSE:
		return 1 + Q_min( 2, tree->rank[SKILL_HELD_DEFENSE] );
	case FP_STASIS:
		return tree->rank[SKILL_STASIS] ? 2 : 0;
	case FP_REPULSE:
		return tree->rank[SKILL_REPULSE] ? 3 : 0;
	}
	for ( size_t i = 0; i < ARRAY_LEN( same ); i++ )
	{
		if ( same[i].power == forcePower )
		{
			return tree->rank[same[i].skill];
		}
	}
	return 0;
}

qboolean BG_SkillStuck( const skillTree_t *tree )
{
	static const int needed[] = { FP_LEVITATION, FP_PUSH, FP_PULL };

	for ( size_t i = 0; i < ARRAY_LEN( needed ); i++ )
	{
		if ( BG_SkillForceLevel( tree, needed[i] ) < tree->story[needed[i]] )
		{
			return qtrue;
		}
	}
	return qfalse;
}
