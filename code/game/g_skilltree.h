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

// g_skilltree.h -- Path of Jedi in the game: levels of the Force, bonuses, points for missions

#ifndef __G_SKILLTREE_H__
#define __G_SKILLTREE_H__

#include "bg_skilltree.h"

void		G_SkillTreeInit( void );										// a map starts
void		G_SkillTreeFrame( void );
void		G_SkillTreeLevelDone( void );

// XP. A point for every SKILL_XP_POINT, next to the ones for missions.
void		G_SkillGoal( int objective, qboolean done );					// a goal of the mission is reached (done) or shown, before its state changes
void		G_SkillSecret( void );
void		G_SkillCounter( const gentity_t *counter );						// a target_counter that goes on
void		G_SkillPickup( const gentity_t *item, const gentity_t *other );
void		G_SkillTouched( const gentity_t *self, const gentity_t *targ );	// if the enemy falls to its death now, it is the player's kill
float		G_SkillMessage( const char **text, qboolean *point );			// for the HUD: how visible it is, 0 = nothing to show
const skillTree_t	*G_SkillProgress( void );								// for the HUD, NULL = without XP
void		Svcmd_SkillTree_f( void );

// The story gives a power or a saber style. qtrue = only remembered, the tree decides about it now.
qboolean	G_SkillTreeStoryForce( const gentity_t *ent, int forcePower, int forceLevel );
qboolean	G_SkillTreeStoryStyles( const gentity_t *ent, int styles, qboolean add );

qboolean	G_SkillTreeOn( const gentity_t *ent );							// only ever for the player
int			G_SkillRank( const gentity_t *ent, int skill );					// 0 without the tree
qboolean	G_SkillAllows( const gentity_t *ent, int skill );				// qtrue without the tree
qboolean	G_SkillSaberSpecial( const gentity_t *ent );					// special attacks of the sabers in hand

// Ranks that count with the sabers in hand
int			G_SkillHeldDefense( const gentity_t *ent );						// a single saber or a staff
int			G_SkillDeflect( const gentity_t *ent );							// one saber or two

int			G_SkillDamage( const gentity_t *targ, const gentity_t *inflictor, const gentity_t *attacker, int damage, int dflags, int mod );
void		G_SkillKill( const gentity_t *targ, gentity_t *attacker );
float		G_SkillGunSpread( const gentity_t *ent );						// 1 = usual, 0 = none
qboolean	G_SkillKickFells( const gentity_t *ent );						// strong kicks with a staff, also in the middle of a combo
int			G_SkillMaxArmor( const gentity_t *ent );
void		G_SkillPushed( const gentity_t *self, const gentity_t *targ, qboolean pull );

#endif
