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

// ui_skilltree.cpp -- Path of Jedi: the screen where skills are taken. docs/path-of-jedi.html is the design.
//
// The menu file only holds one ownerdraw item over the whole screen, everything is drawn and clicked here.
// The ranks are read from g_skillTreeData and written back after every click, the game reads them when it goes on.

#include "../server/exe_headers.h"
#include "ui_local.h"
#include "ui_shared.h"
#include "menudef.h"
#include "../game/bg_skilltree.h"

extern int	UI_MenuFontToReal( int menuFontIndex );

extern void	Text_Paint( float x, float y, float scale, vec4_t color, const char *text, int iMaxPixelWidth, int style, int iFontIndex );
extern int	Text_Width( const char *text, float scale, int iFontIndex );
extern int	Text_Height( const char *text, float scale, int iFontIndex );
extern void	UI_ForceMenuOff( void );

#define TREE_MENU		"ingameSkillTree"		// before a new game, and between missions in place of the Force screen
#define TREE_TAB		"datapadSkillsMenu"		// during a mission, a tab of the datapad

// Sizes of the wheel, in units of the design. ST_Layout() scales them to the screen.
#define WHEEL_HUB		74.0f
#define WHEEL_EDGE		352.0f
#define WHEEL_UNIT		( 360.0f / 20.7f )		// degrees between two skills of one branch
#define WHEEL_TEXTURE	360.0f					// half of the side of skilltree_disc
#define NODE_TEXTURE	1.28f					// the ring in the texture is smaller than the picture by this much

static const float	ringRadius[4] = { 0.0f, 186.0f, 250.0f, 316.0f };
static const float	nodeRadius[4] = { 0.0f, 21.0f, 23.0f, 26.0f };

static vec4_t	colBack		= { 0.016f, 0.07f, 0.094f, 0.93f };
static vec4_t	colBar		= { 0.06f, 0.21f, 0.27f, 1.0f };
static vec4_t	colPanel	= { 0.027f, 0.114f, 0.15f, 1.0f };
static vec4_t	colBorder	= { 0.32f, 0.55f, 0.62f, 1.0f };
static vec4_t	colBorderDim = { 0.17f, 0.35f, 0.41f, 1.0f };
static vec4_t	colLine		= { 0.14f, 0.31f, 0.36f, 1.0f };
static vec4_t	colText		= { 0.94f, 0.965f, 0.97f, 1.0f };
static vec4_t	colDim		= { 0.55f, 0.705f, 0.75f, 1.0f };
static vec4_t	colGold		= { 0.94f, 0.82f, 0.29f, 1.0f };
static vec4_t	colXP		= { 0.25f, 0.8f, 0.82f, 1.0f };	// the same in CG_DrawSkillBar
static vec4_t	colWord		= { 1.0f, 0.84f, 0.04f, 1.0f };	// of the buttons in the other menus
static vec4_t	colRed		= { 0.85f, 0.33f, 0.33f, 1.0f };
static vec4_t	colWhite	= { 1.0f, 1.0f, 1.0f, 1.0f };

typedef enum
{
	BTN_TAKE,
	BTN_UNDO,
	BTN_RESPEC,
	BTN_HELP,
	BTN_CONTINUE,
	BTN_BACK,
	NUM_TREE_BUTTONS
} treeButton_t;

#define XP_ROOM			50.0f	// on the right of the wheel
#define XP_WIDTH		10.0f

#define HIT_NONE		-1
#define HIT_BUTTON		100		// + treeButton_t, below it are the skills

typedef struct
{
	float	x, y, w, h;
} treeRect_t;

static struct
{
	skillTree_t	tree;
	int			floor[NUM_SKILLS];	// ranks from before the game was paused
	qboolean	fresh;				// the game was running a moment ago. Going from tab to tab changes nothing
	qboolean	free;				// between missions: everything can be given back
	qboolean	choosing;			// opened in place of the Force screen, the weapons come next
	qboolean	starting;			// opened before a new game, choosing is on too
	char		startText[256];		// what was chosen for it, so walking between the screens loses nothing
	qboolean	leaving;			// the weapons screen is opened by us now
	qboolean	help;
	int			selected;
	int			hover;

	float		ratio;				// 640 units of a menu are wider than they look on a wide screen
	float		width;				// of the screen in units as long as the vertical ones
	treeRect_t	frame, panel, button[NUM_TREE_BUTTONS];
	float		cx, cy, scale;		// the wheel
	treeRect_t	xpBar;
	float		x[NUM_SKILLS], y[NUM_SKILLS], r[NUM_SKILLS];

	qhandle_t	icon[NUM_SKILLS];
	qhandle_t	white, disc, node, ring, segment[SKILL_MAX_RANKS], halo, cross, dot, glow;
	sfxHandle_t	soundMove, soundTake, soundUndo, soundNo;
} st;

// ==============================================================================================================
// drawing
// ==============================================================================================================

static void ST_Pic( float x, float y, float w, float h, qhandle_t shader, const float *color )
{
	ui.R_SetColor( color );
	ui.R_DrawStretchPic( x * st.ratio, y, w * st.ratio, h, 0, 0, 1, 1, shader );
	ui.R_SetColor( NULL );
}

static void ST_Round( float x, float y, float half, qhandle_t shader, const float *color )
{
	ST_Pic( x - half, y - half, half * 2.0f, half * 2.0f, shader, color );
}

static void ST_Fill( const treeRect_t &r, const float *color )
{
	ST_Pic( r.x, r.y, r.w, r.h, st.white, color );
}

static void ST_Border( const treeRect_t &r, float size, const float *color )
{
	ST_Pic( r.x, r.y, r.w, size, st.white, color );
	ST_Pic( r.x, r.y + r.h - size, r.w, size, st.white, color );
	ST_Pic( r.x, r.y + size, size, r.h - size * 2.0f, st.white, color );
	ST_Pic( r.x + r.w - size, r.y + size, size, r.h - size * 2.0f, st.white, color );
}

static float ST_TextWidth( const char *text, float scale )
{
	return Text_Width( text, scale, 0 ) / st.ratio;
}

// align: 0 = x is the left end, 0.5 = the middle, 1 = the right end. y is the top, the font has some empty space there.
static void ST_Text( float x, float y, float scale, const float *color, const char *text, float align = 0.0f )
{
	vec4_t rgba;

	VectorCopy4( color, rgba );
	Text_Paint( ( x - ST_TextWidth( text, scale ) * align ) * st.ratio, y - 3.0f * scale, scale, rgba, text, 0, ITEM_TEXTSTYLE_SHADOWED, 0 );
}

// Breaks the text into lines and returns the height. The width is measured on the whole line, the letters are not equal.
static float ST_TextBox( float x, float y, float w, float scale, float lineHeight, const float *color, const char *text )
{
	const float	top = y;
	char		line[256] = { 0 };

	while ( *text )
	{
		const char	*end = strchr( text, ' ' );
		const int	length = end ? (int)( end - text ) : (int)strlen( text );
		char		longer[256];

		Com_sprintf( longer, sizeof( longer ), "%s%s%.*s", line, line[0] ? " " : "", length, text );
		if ( line[0] && ST_TextWidth( longer, scale ) > w )
		{
			ST_Text( x, y, scale, color, line );
			y += lineHeight;
			Com_sprintf( line, sizeof( line ), "%.*s", length, text );
		}
		else
		{
			Q_strncpyz( line, longer, sizeof( line ) );
		}
		text += length;
		while ( *text == ' ' )
		{
			text++;
		}
	}
	if ( line[0] )
	{
		ST_Text( x, y, scale, color, line );
		y += lineHeight;
	}
	return y - top;
}

// The renderer cannot turn a picture for the menus, so a line is a row of dots
static void ST_Link( int from, int to, float size, const float *color, qboolean dashed )
{
	const float	x1 = st.x[from], y1 = st.y[from], x2 = st.x[to], y2 = st.y[to];
	const float	mx = st.cx + ( ( x1 + x2 ) * 0.5f - st.cx ) * 1.03f, my = st.cy + ( ( y1 + y2 ) * 0.5f - st.cy ) * 1.03f;
	const float	dx = x2 - x1, dy = y2 - y1, length = sqrtf( dx * dx + dy * dy );
	const int	count = Com_Clampi( 2, 200, (int)( length / ( size * 0.25f ) ) );

	for ( int i = 0; i <= count; i++ )
	{
		const float t = (float)i / count;
		if ( length * t < st.r[from] || length * ( 1.0f - t ) < st.r[to] )
		{
			continue;
		}
		if ( dashed && fmodf( length * t, 5.0f ) > 3.0f )
		{
			continue;
		}
		const float a = ( 1.0f - t ) * ( 1.0f - t ), b = 2.0f * t * ( 1.0f - t ), c = t * t;
		ST_Round( a * x1 + b * mx + c * x2, a * y1 + b * my + c * y2, size * 0.5f, st.dot, color );
	}
}

// ==============================================================================================================
// where everything is
// ==============================================================================================================

static void ST_PlaceSkills( void )
{
	// first ring from left to right, looking from the middle, starting with the branch at the top
	static const int first[NUM_BRANCHES][3] =
	{
		{ SKILL_STAFF, SKILL_SINGLE, SKILL_DUAL },
		{ SKILL_FIREPOWER, SKILL_GRAPPLE, SKILL_TOUGHNESS },
		{ SKILL_LIGHTNING, SKILL_GRIP, SKILL_DRAIN },
		{ SKILL_PUSH, SKILL_PULL, SKILL_SENSE },
		{ SKILL_ABSORB, SKILL_PROTECT, SKILL_MIND_TRICK },
		{ SKILL_SPEED, SKILL_JUMP, SKILL_WALL_RUN },
	};
	float angle[NUM_SKILLS] = { 0.0f };

	for ( int b = 0; b < NUM_BRANCHES; b++ )
	{
		for ( int i = 0; i < 3; i++ )
		{
			angle[first[b][i]] = DEG2RAD( -90.0f + b * 60.0f + ( i - 1 ) * WHEEL_UNIT );
		}
	}
	for ( int ring = 2; ring <= 3; ring++ )
	{//outer skills stand between the ones that open them
		for ( int i = 0; i < NUM_SKILLS; i++ )
		{
			const skillDef_t *def = &skillDefs[i];
			if ( def->ring != ring )
			{
				continue;
			}
			float x = 0.0f, y = 0.0f;
			for ( int k = 0; k < SKILL_MAX_PARENTS && def->parents[k] != SKILL_NONE; k++ )
			{
				x += cosf( angle[def->parents[k]] );
				y += sinf( angle[def->parents[k]] );
			}
			angle[i] = atan2f( y, x );
		}
	}
	for ( int i = 0; i < NUM_SKILLS; i++ )
	{
		const int ring = skillDefs[i].ring;
		st.x[i] = st.cx + cosf( angle[i] ) * ringRadius[ring] * st.scale;
		st.y[i] = st.cy + sinf( angle[i] ) * ringRadius[ring] * st.scale;
		st.r[i] = nodeRadius[ring] * st.scale;
	}
}

static void ST_Layout( void )
{
	st.ratio = uiInfo.uiDC.widthRatioCoef > 0.0f ? uiInfo.uiDC.widthRatioCoef : 1.0f;
	st.width = SCREEN_WIDTH / st.ratio;

	const float w = Q_min( st.width - ( st.choosing ? 16.0f : 76.0f ), 860.0f );
	const float panel = Com_Clamp( 170.0f, 270.0f, w - 500.0f );
	float		top, h;		// of the wheel
	if ( st.choosing )
	{
		st.frame = { ( st.width - w ) * 0.5f, 8.0f, w, 426.0f };
		st.panel = { st.frame.x + 10.0f, st.frame.y + 40.0f, panel, st.frame.h - 50.0f };
		top = st.panel.y;
		h = st.panel.h;
	}
	else
	{//between the title and the tabs of the datapad
		st.frame = { ( st.width - w ) * 0.5f, 40.0f, w, 358.0f };
		st.panel = { st.frame.x, st.frame.y, panel, st.frame.h - 30.0f };
		top = st.frame.y;
		h = st.frame.h;
	}

	const float left = st.panel.x + st.panel.w, right = st.frame.x + w - ( st.tree.xpOn ? XP_ROOM : 0.0f );
	st.cx = ( left + right ) * 0.5f;
	st.cy = top + h * 0.5f;
	st.scale = ( Q_min( h, right - left ) - 6.0f ) * 0.5f / WHEEL_EDGE;
	st.xpBar = { ( st.cx + WHEEL_EDGE * st.scale + st.frame.x + w - XP_WIDTH ) * 0.5f, top + 46.0f, XP_WIDTH, h - 92.0f };
	ST_PlaceSkills();

	const float low = st.panel.y + st.panel.h - 30.0f, half = ( panel - 30.0f ) * 0.5f;
	st.button[BTN_TAKE] = { st.panel.x + 10.0f, low, half, 20.0f };
	st.button[BTN_UNDO] = { st.panel.x + 20.0f + half, low, half, 20.0f };

	if ( !st.choosing )
	{
		const float under = st.frame.y + st.frame.h - 22.0f;
		st.button[BTN_HELP] = { st.panel.x, under, ( panel - 10.0f ) * 0.5f, 22.0f };
		st.button[BTN_RESPEC] = { st.panel.x + ( panel + 10.0f ) * 0.5f, under, ( panel - 10.0f ) * 0.5f, 22.0f };
		st.button[BTN_CONTINUE] = st.button[BTN_BACK] = { -100.0f, -100.0f, 0.0f, 0.0f };	// the datapad has its own
		return;
	}
	// in one row, where the character and the lightsaber screens have theirs
	static const int row[] = { BTN_BACK, BTN_HELP, BTN_RESPEC, BTN_CONTINUE };
	for ( int i = 0; i < 4; i++ )
	{
		const float middle = st.width * ( 124.0f + 132.0f * i ) / SCREEN_WIDTH;
		st.button[row[i]] = { middle - 62.0f, 444.0f, 124.0f, 24.0f };
	}
	if ( !st.starting )
	{
		st.button[BTN_BACK].w = -1.0f;		// the mouse never hits it
	}
}

static int ST_Hit( float x, float y )
{
	for ( int i = 0; i < NUM_TREE_BUTTONS; i++ )
	{
		const treeRect_t &b = st.button[i];
		if ( x >= b.x && x <= b.x + b.w && y >= b.y && y <= b.y + b.h )
		{
			return HIT_BUTTON + i;
		}
	}
	for ( int i = 0; i < NUM_SKILLS; i++ )
	{
		const float dx = x - st.x[i], dy = y - st.y[i], r = st.r[i] + 2.0f;
		if ( dx * dx + dy * dy <= r * r )
		{
			return i;
		}
	}
	return HIT_NONE;
}

// ==============================================================================================================
// taking and giving back
// ==============================================================================================================

static void ST_Sound( sfxHandle_t sound )
{
	ui.S_StartLocalSound( sound, CHAN_LOCAL_SOUND );
}

// Ranks that have to stay. A player who cannot pass a door of the story without the points may move all of them.
static const int *ST_Floor( void )
{
	return st.free || BG_SkillStuck( &st.tree ) ? NULL : st.floor;
}

static qboolean ST_CanUndo( int skill )
{
	skillTree_t copy = st.tree;
	return BG_SkillUndo( &copy, skill, ST_Floor() );
}

static qboolean ST_CanReset( void )
{
	skillTree_t copy = st.tree;
	return BG_SkillReset( &copy, ST_Floor() );
}

static qboolean ST_ButtonOn( int button )
{
	switch ( button )
	{
	case BTN_TAKE:		return BG_SkillCanTake( &st.tree, st.selected );
	case BTN_UNDO:		return ST_CanUndo( st.selected );
	case BTN_RESPEC:	return ST_CanReset();
	default:			return qtrue;
	}
}

static void ST_Changed( const char *what, qboolean done )
{
	if ( done && st.starting )
	{
		Q_strncpyz( st.startText, BG_SkillTreeText( &st.tree ), sizeof( st.startText ) );
	}
	else if ( done )
	{
		Cvar_Set( "g_skillTreeData", BG_SkillTreeText( &st.tree ) );
	}
	if ( Cvar_VariableIntegerValue( "g_skillTreeDebug" ) )
	{
		Com_Printf( "skill screen: %s %s: %s, rank %d, %d points left\n", what, skillDefs[st.selected].name, done ? "done" : "refused",
			st.tree.rank[st.selected], BG_SkillPointsLeft( &st.tree ) );
	}
}

static void ST_Take( void )
{
	const qboolean done = BG_SkillTake( &st.tree, st.selected );
	ST_Sound( done ? st.soundTake : st.soundNo );
	ST_Changed( "take", done );
}

static void ST_Undo( void )
{
	const qboolean done = BG_SkillUndo( &st.tree, st.selected, ST_Floor() );
	ST_Sound( done ? st.soundUndo : st.soundNo );
	ST_Changed( "undo", done );
}

static void ST_Close( void )
{
	Menus_CloseAll();
	if ( st.starting )
	{//also when nothing was taken, so the tab does not open by itself on the first map
		Q_strncpyz( st.startText, BG_SkillTreeText( &st.tree ), sizeof( st.startText ) );
		Cvar_Set( "ui_skillTreeStart", st.startText );		// for the map command, which clears the rest of the last game
		Menus_ActivateByName( "saberMenu" );
	}
	else if ( st.choosing )
	{
		st.leaving = qtrue;
		Menus_ActivateByName( "ingameWpnSelect" );
		st.leaving = qfalse;
	}
	else
	{
		UI_ForceMenuOff();
	}
}

static void ST_Back( void )
{
	ST_Sound( st.soundUndo );
	Menus_CloseAll();
	Menus_ActivateByName( "characterMenu" );
}

static void ST_Press( int button )
{
	switch ( button )
	{
	case BTN_TAKE:
		ST_Take();
		break;
	case BTN_UNDO:
		ST_Undo();
		break;
	case BTN_RESPEC:
		{
			const qboolean done = BG_SkillReset( &st.tree, ST_Floor() );
			ST_Sound( done ? st.soundUndo : st.soundNo );
			ST_Changed( "respec", done );
		}
		break;
	case BTN_HELP:
		st.help = (qboolean)!st.help;
		ST_Sound( st.soundTake );
		break;
	case BTN_CONTINUE:
		ST_Sound( st.soundTake );
		ST_Close();
		break;
	case BTN_BACK:
		ST_Back();
		break;
	}
}

void UI_SkillTreeKey( int key )
{
	if ( key != A_MOUSE1 && key != A_MOUSE2 )
	{
		return;
	}
	ST_Layout();
	const int hit = ST_Hit( uiInfo.uiDC.cursorx / st.ratio, uiInfo.uiDC.cursory );
	if ( hit >= HIT_BUTTON )
	{
		if ( key == A_MOUSE1 )
		{
			ST_Press( hit - HIT_BUTTON );
		}
	}
	else if ( hit != HIT_NONE )
	{
		st.selected = hit;
		st.help = qfalse;
		if ( key == A_MOUSE1 )
		{
			ST_Take();
		}
		else
		{
			ST_Undo();
		}
	}
}

// ==============================================================================================================
// the screen
// ==============================================================================================================

static void ST_DrawButton( int button, const char *text )
{
	const treeRect_t	&r = st.button[button];
	const qboolean		on = ST_ButtonOn( button ), over = (qboolean)( on && st.hover == HIT_BUTTON + button );
	const vec4_t		lit = { 0.13f, 0.36f, 0.44f, 1.0f };

	ST_Fill( r, over ? lit : on ? colBar : colPanel );
	ST_Border( r, 1.0f, on ? colBorder : colBorderDim );
	ST_Text( r.x + r.w * 0.5f, r.y + ( r.h - Text_Height( text, 0.75f, 0 ) ) * 0.5f, 0.75f, !on ? colBorderDim : over ? colWhite : colGold, text, 0.5f );
}

// Large and without a frame, like the buttons at the bottom of the other menus
static void ST_DrawWord( int button, const char *text )
{
	const treeRect_t	&r = st.button[button];
	const qboolean		on = ST_ButtonOn( button ), over = (qboolean)( on && st.hover == HIT_BUTTON + button );
	const int			font = UI_MenuFontToReal( st.choosing ? 3 : 2 );		// the main menu and the datapad have their own
	vec4_t				color;

	if ( over )
	{
		ST_Pic( r.x, r.y, r.w, r.h, st.glow, colWhite );
	}
	VectorCopy4( !on ? colBorderDim : over ? colWhite : colWord, color );
	Text_Paint( ( r.x + r.w * 0.5f ) * st.ratio - Text_Width( text, 1.0f, font ) * 0.5f, r.y - 1.0f, 1.0f, color, text, 0, ITEM_TEXTSTYLE_SHADOWED, font );
}

static void ST_DrawSkill( int skill )
{
	const skillDef_t	*def = &skillDefs[skill];
	const float			x = st.x[skill], y = st.y[skill], r = st.r[skill];
	const float			*color = skillBranchColors[def->branch];
	const int			rank = st.tree.rank[skill];
	const qboolean		open = (qboolean)( def->ready && BG_SkillOpen( &st.tree, skill ) );
	const vec4_t		faded = { 1.0f, 1.0f, 1.0f, rank ? 1.0f : open ? 0.8f : 0.32f };

	if ( skill == st.selected || skill == st.hover )
	{
		ST_Round( x, y, ( r + 3.5f ) * NODE_TEXTURE, st.halo, colWhite );
	}
	ST_Round( x, y, r * NODE_TEXTURE, st.node, colPanel );
	ST_Round( x, y, r * 0.725f, st.icon[skill], faded );
	for ( int k = 0; k < def->ranks; k++ )
	{
		const vec4_t	never = { 0.10f, 0.18f, 0.21f, 1.0f };
		const float		*part = k < rank ? color : k >= def->ready ? never : open ? colBorder : colLine;
		ST_Round( x, y, r * NODE_TEXTURE, def->ranks == 1 ? st.ring : st.segment[k], part );
	}
	if ( !def->ready )
	{
		ST_Round( x, y, r * 0.95f, st.cross, colRed );
	}
}

// The branch named in the middle: the part of the wheel under the mouse, or else the one of the given skill
static int ST_LookedBranch( int skill )
{
	const float	x = uiInfo.uiDC.cursorx / st.ratio - st.cx, y = uiInfo.uiDC.cursory - st.cy;
	const float	distance = sqrtf( x * x + y * y ) / st.scale;

	if ( ( st.hover >= 0 && st.hover < HIT_BUTTON ) || distance < WHEEL_HUB || distance > WHEEL_EDGE )
	{
		return skillDefs[skill].branch;
	}
	// 0 at the left edge of the top branch, then clockwise
	return (int)( ( RAD2DEG( atan2f( y, x ) ) + 480.0f ) / 60.0f ) % NUM_BRANCHES;
}

static void ST_DrawWheel( void )
{
	const float s = st.scale;

	ST_Round( st.cx, st.cy, WHEEL_TEXTURE * s, st.disc, colWhite );

	const int looked = st.hover >= 0 && st.hover < HIT_BUTTON ? st.hover : st.selected;
	for ( int pass = 0; pass < 2; pass++ )
	{//the bought ones over the rest
		for ( int i = 0; i < NUM_SKILLS; i++ )
		{
			const skillDef_t *def = &skillDefs[i];
			for ( int k = 0; k < SKILL_MAX_PARENTS && def->parents[k] != SKILL_NONE; k++ )
			{
				const int		parent = def->parents[k];
				const qboolean	on = (qboolean)( st.tree.rank[i] && st.tree.rank[parent] );
				const qboolean	way = (qboolean)( !on && i == looked && !st.tree.rank[i] && def->ready );
				if ( ( on || way ) != ( pass == 1 ) )
				{
					continue;
				}
				ST_Link( parent, i, on ? 2.6f : 1.6f, on ? skillBranchColors[def->branch] : way ? colGold : colLine, way );
			}
		}
	}

	const int	branch = ST_LookedBranch( looked );
	ST_Text( st.cx, st.cy - 19.0f, 0.75f, skillBranchColors[branch], skillBranchNames[branch], 0.5f );
	ST_Text( st.cx, st.cy - 4.0f, 1.4f, colGold, va( "%d", Q_max( 0, BG_SkillPointsLeft( &st.tree ) ) ), 0.5f );

	for ( int i = 0; i < NUM_SKILLS; i++ )
	{
		ST_DrawSkill( i );
	}

	if ( st.hover >= 0 && st.hover < HIT_BUTTON )
	{//the name goes last, over all the skills
		const char	*name = skillDefs[st.hover].name;
		const float	w = ST_TextWidth( name, 0.8f ) + 10.0f, h = Text_Height( name, 0.8f, 0 ) + 4.0f;
		treeRect_t	tip = { st.x[st.hover] - w * 0.5f, st.y[st.hover] - st.r[st.hover] - h - 5.0f, w, h };
		ST_Fill( tip, colBack );
		ST_Border( tip, 1.0f, skillBranchColors[skillDefs[st.hover].branch] );
		ST_Text( tip.x + w * 0.5f, tip.y + 2.0f, 0.8f, skillDefs[st.hover].ready ? colText : colDim, name, 0.5f );
	}
}

// XP to the next point. The same bar lies at the bottom of the screen during the game, see CG_DrawSkillBar.
static void ST_DrawXP( void )
{
	if ( !st.tree.xpOn )
	{
		return;
	}
	const int			xp = BG_SkillXP( &st.tree );
	const treeRect_t	&bar = st.xpBar;
	const float			room = bar.h - 4.0f, height = room * xp / SKILL_XP_POINT, x = bar.x + bar.w * 0.5f;
	const treeRect_t	done = { bar.x + 2.0f, bar.y + 2.0f + room - height, bar.w - 4.0f, height };

	ST_Fill( bar, colBack );
	ST_Fill( done, colXP );
	for ( int i = 1; i < 4; i++ )
	{
		const treeRect_t line = { bar.x + 2.0f, bar.y + 2.0f + room * i / 4, bar.w - 4.0f, 1.0f };
		ST_Fill( line, colBorderDim );
	}
	ST_Border( bar, 1.0f, colBorder );
	ST_Text( x, bar.y - 25.0f, 0.7f, colText, va( "%d", xp ), 0.5f );
	ST_Text( x, bar.y - 13.0f, 0.55f, colDim, va( "/ %d XP", SKILL_XP_POINT ), 0.5f );
	ST_Text( x, bar.y + bar.h + 4.0f, 0.55f, colDim, "LEVEL", 0.5f );
	ST_Text( x, bar.y + bar.h + 14.0f, 1.0f, colXP, va( "%d", BG_SkillLevel( &st.tree ) ), 0.5f );
}

static void ST_DrawHelp( void )
{
	const char *const lines[] =
	{
		st.tree.xpOn ? "You start with 3 points and get 1 for every completed mission and 1 for every 1000 XP."
			: "You start with 3 points and get 2 for every completed mission.",
		st.tree.xpOn ? "XP comes from goals of the mission, planted and disarmed charges, enemies, secrets, ammo and supplies." : "",
		"Left click takes a skill or its next rank. Right click gives it back.",
		"One rank in a skill opens the ones connected to it, further from the middle.",
		"Between missions everything can be given back for free. During a mission only what you have just taken.",
		"Crossed out skills are not in the game yet. Paths lead through them, so they do not block the skills behind.",
	};
	const float	x = st.panel.x + 10.0f, w = st.panel.w - 20.0f;
	float		y = st.panel.y + 10.0f;

	ST_Text( x, y, 1.0f, colGold, "HELP" );
	y += 26.0f;
	for ( size_t i = 0; i < ARRAY_LEN( lines ); i++ )
	{
		if ( lines[i][0] )
		{
			y += ST_TextBox( x, y, w, 0.75f, 14.0f, colText, lines[i] ) + 7.0f;
		}
	}
}

static void ST_DrawInspector( void )
{
	const int			skill = st.hover >= 0 && st.hover < HIT_BUTTON ? st.hover : st.selected;
	const skillDef_t	*def = &skillDefs[skill];
	const float			*color = skillBranchColors[def->branch];
	const int			rank = st.tree.rank[skill], left = BG_SkillPointsLeft( &st.tree );
	const float			x = st.panel.x + 10.0f, w = st.panel.w - 20.0f;
	float				y = st.panel.y + 10.0f;

	const treeRect_t box = { x, y, 44.0f, 44.0f };
	ST_Fill( box, colBack );
	ST_Pic( x + 3.0f, y + 3.0f, 38.0f, 38.0f, st.icon[skill], colWhite );
	ST_Border( box, 1.5f, color );
	ST_Text( x + 52.0f, y + 2.0f, 0.65f, color, skillBranchNames[def->branch] );
	ST_Text( x + 52.0f, y + 17.0f, ST_TextWidth( def->name, 1.05f ) > w - 52.0f ? 0.85f : 1.05f, colText, def->name );
	y += 56.0f;

	for ( int k = 0; k < def->ranks; k++ )
	{
		const qboolean		have = (qboolean)( k < rank ), never = (qboolean)( k >= def->ready );
		const float			*text = never ? colBorderDim : have ? colText : colDim;
		const float			indent = def->ranks > 1 ? 24.0f : 0.0f;
		const treeRect_t	number = { x, y, 16.0f, 16.0f };

		if ( def->ranks > 1 )
		{
			ST_Fill( number, have ? color : colBack );
			ST_Border( number, 1.0f, never ? colBorderDim : color );
			ST_Text( x + 8.0f, y + 1.5f, 0.7f, have ? colWhite : text, va( "%d", k + 1 ), 0.5f );
			if ( never )
			{
				ST_Pic( x + 1.0f, y + 1.0f, 14.0f, 14.0f, st.cross, colRed );
			}
		}
		y += Q_max( 16.0f, ST_TextBox( x + indent, y, w - indent, 0.75f, 14.0f, text, def->desc[k] ) );
		if ( never )
		{
			ST_Text( x + indent, y, 0.65f, colRed, "Not in the game yet" );
			y += 13.0f;
		}
		y += 8.0f;
	}

	if ( def->ready && !BG_SkillOpen( &st.tree, skill ) )
	{
		char	text[256];
		int		count = 0;

		Q_strncpyz( text, "Requires: ", sizeof( text ) );
		for ( int k = 0; k < SKILL_MAX_PARENTS && def->parents[k] != SKILL_NONE; k++ )
		{
			const int parent = def->parents[k];
			if ( skillDefs[parent].ready )
			{
				Q_strcat( text, sizeof( text ), va( "%s%s", count++ ? " or " : "", skillDefs[parent].name ) );
				continue;
			}
			for ( int j = 0; j < SKILL_MAX_PARENTS && skillDefs[parent].parents[j] != SKILL_NONE; j++ )
			{//a crossed out one lets through from the skills before it
				if ( skillDefs[skillDefs[parent].parents[j]].ready )
				{
					Q_strcat( text, sizeof( text ), va( "%s%s", count++ ? " or " : "", skillDefs[skillDefs[parent].parents[j]].name ) );
				}
			}
		}
		y += ST_TextBox( x, y, w, 0.75f, 14.0f, colGold, text );
	}

	// The buttons work on the selected skill. A look at another one only shows its text.
	const treeRect_t &take = st.button[BTN_TAKE];
	if ( skill == st.selected )
	{
		if ( rank < def->ready )
		{
			ST_DrawButton( BTN_TAKE, va( "%s (%d pt)", rank ? "UPGRADE" : "TAKE", def->cost[rank] ) );
		}
		ST_DrawButton( BTN_UNDO, "UNDO" );
	}
	if ( rank < def->ready && def->cost[rank] > left )
	{
		ST_Text( x, take.y - 18.0f, 0.7f, colRed, va( "Need %d more", def->cost[rank] - left ) );
	}
	else if ( skill != st.selected && rank < def->ready )
	{
		ST_Text( x, take.y - 18.0f, 0.7f, colDim, va( "Cost: %d pt", def->cost[rank] ) );
	}
}

// For test scripts, which have no mouse: set ui_skillTreeTest "<skill number or respec, help, continue> <mouse button>"
static void ST_Test( void )
{
	char name[64], button[8];

	if ( !Cvar_VariableIntegerValue( "g_skillTreeDebug" ) || sscanf( Cvar_VariableString( "ui_skillTreeTest" ), "%63s %7s", name, button ) != 2 )
	{
		return;
	}
	Cvar_Set( "ui_skillTreeTest", "" );
	static const char *const names[NUM_TREE_BUTTONS] = { "take", "undo", "respec", "help", "continue", "back" };
	const int skill = Com_Clampi( 0, NUM_SKILLS - 1, atoi( name ) );
	float x = st.x[skill], y = st.y[skill];
	if ( !st.choosing && !Q_stricmp( name, "continue" ) )
	{
		ST_Close();
		return;
	}
	for ( int i = 0; i < NUM_TREE_BUTTONS; i++ )
	{
		if ( !Q_stricmp( names[i], name ) )
		{
			x = st.button[i].x + 5.0f;
			y = st.button[i].y + 5.0f;
		}
	}
	uiInfo.uiDC.cursorx = (int)( x * st.ratio + 0.5f );
	uiInfo.uiDC.cursory = (int)( y + 0.5f );
	if ( atoi( button ) )
	{
		UI_SkillTreeKey( atoi( button ) == 2 ? A_MOUSE2 : A_MOUSE1 );
	}
}

void UI_SkillTreeDraw( void )
{
	ST_Layout();
	if ( !st.starting )
	{//"skilltree points" can change it while the screen is open
		BG_SkillTreeParse( &st.tree, Cvar_VariableString( "g_skillTreeData" ) );
	}
	ST_Test();

	const int hover = ST_Hit( uiInfo.uiDC.cursorx / st.ratio, uiInfo.uiDC.cursory );
	if ( hover != st.hover )
	{
		if ( hover != HIT_NONE )
		{
			ST_Sound( st.soundMove );
		}
		st.hover = hover;
	}

	const treeRect_t	&f = st.frame;
	const treeRect_t	bar = { f.x, f.y, f.w, 32.0f };
	const int			points = BG_SkillPoints( &st.tree ), left = Q_max( 0, BG_SkillPointsLeft( &st.tree ) );

	if ( st.choosing )
	{
		ST_Fill( f, colBack );
		ST_Fill( bar, colBar );
		ST_Border( f, 2.5f, colBorder );
		ST_Text( f.x + 14.0f, f.y + 7.0f, 1.1f, colText, "Path of Jedi" );
		ST_Text( f.x + f.w - 14.0f, f.y + 9.0f, 0.9f, left > 0 ? colGold : colDim, va( "Points: %d / %d", left, points ), 1.0f );
		ST_Text( f.x + f.w * 0.5f, f.y + 11.0f, 0.7f, colDim, "Left click: take    Right click: undo", 0.5f );
	}

	ST_Fill( st.panel, colPanel );
	ST_Border( st.panel, 1.0f, colBorderDim );
	ST_DrawXP();
	ST_DrawWheel();
	if ( st.help )
	{
		ST_DrawHelp();
	}
	else
	{
		ST_DrawInspector();
	}

	ST_DrawWord( BTN_HELP, "HELP" );
	ST_DrawWord( BTN_RESPEC, "RESPEC" );
	if ( st.choosing )
	{
		ST_DrawWord( BTN_CONTINUE, st.starting ? "NEXT" : "WEAPONS" );
	}
	if ( st.starting )
	{
		ST_DrawWord( BTN_BACK, "BACK" );
	}
}

// ==============================================================================================================
// opening
// ==============================================================================================================

static void ST_Open( void )
{
	static const char *const segments[SKILL_MAX_RANKS] = { "gfx/menus/skilltree_seg1", "gfx/menus/skilltree_seg2", "gfx/menus/skilltree_seg3" };

	// before a new game the cvar can still hold the last one
	BG_SkillTreeParse( &st.tree, st.starting ? st.startText : Cvar_VariableString( "g_skillTreeData" ) );
	st.hover = HIT_NONE;
	if ( st.fresh || st.choosing )
	{
		memcpy( st.floor, st.tree.rank, sizeof( st.floor ) );
		// the first look after a mission, or a test script
		st.free = (qboolean)( st.choosing || st.tree.visited <= st.tree.missions || Cvar_VariableIntegerValue( "ui_skillTreeFree" ) );
		st.help = qfalse;
		st.selected = SKILL_SINGLE;
		st.fresh = qfalse;
	}
	if ( st.free )
	{
		st.tree.visited = st.tree.missions + 1;
		if ( !st.starting )
		{
			Cvar_Set( "g_skillTreeData", BG_SkillTreeText( &st.tree ) );
		}
	}

	st.white = ui.R_RegisterShaderNoMip( "white" );
	st.disc = ui.R_RegisterShaderNoMip( "gfx/menus/skilltree_disc" );
	st.node = ui.R_RegisterShaderNoMip( "gfx/menus/skilltree_node" );
	st.ring = ui.R_RegisterShaderNoMip( "gfx/menus/skilltree_ring" );
	st.halo = ui.R_RegisterShaderNoMip( "gfx/menus/skilltree_halo" );
	st.cross = ui.R_RegisterShaderNoMip( "gfx/menus/skilltree_cross" );
	st.glow = ui.R_RegisterShaderNoMip( "gfx/menus/menu_buttonback" );
	st.dot = ui.R_RegisterShaderNoMip( "gfx/menus/skilltree_dot" );
	for ( int i = 0; i < SKILL_MAX_RANKS; i++ )
	{
		st.segment[i] = ui.R_RegisterShaderNoMip( segments[i] );
	}
	for ( int i = 0; i < NUM_SKILLS; i++ )
	{
		st.icon[i] = ui.R_RegisterShaderNoMip( skillDefs[i].icon );
	}
	st.soundMove = ui.S_RegisterSound( "sound/interface/menuroam.wav" );
	st.soundTake = ui.S_RegisterSound( "sound/interface/button1.wav" );
	st.soundUndo = ui.S_RegisterSound( "sound/interface/weapon_deselect.mp3" );
	st.soundNo = ui.S_RegisterSound( "sound/interface/blip_click.wav" );
}

// Scripts of the menu file. qtrue = the name was one of ours
qboolean UI_SkillTreeScript( const char *name )
{
	if ( !Q_stricmp( name, "skilltreeopen" ) )
	{
		ST_Open();
		return qtrue;
	}
	if ( !Q_stricmp( name, "skilltreenext" ) )
	{//NEXT under the character
		UI_SkillTreeNewGame( "saberMenu" );
		return qtrue;
	}
	if ( !Q_stricmp( name, "skilltreeback" ) )
	{//BACK under the lightsaber
		UI_SkillTreeNewGame( "characterMenu" );
		return qtrue;
	}
	if ( !Q_stricmp( name, "skilltreeesc" ) )
	{
		if ( st.starting )
		{
			ST_Back();
		}
		else
		{//between missions there is no game to go back to, the Force screen does the same
			ST_Sound( st.soundNo );
		}
		return qtrue;
	}
	return qfalse;
}

// The game has just been paused for a menu
void UI_SkillTreePaused( void )
{
	st.fresh = qtrue;
}

// A new game goes: character, skills, lightsaber. Without the tree the step is left out, in both directions
void UI_SkillTreeNewGame( const char *without )
{
	const qboolean on = (qboolean)( Cvar_VariableIntegerValue( "g_skillTree" ) && Menus_FindByName( TREE_MENU ) );
	Menus_CloseAll();
	Menus_ActivateByName( on ? TREE_MENU : without );
}

// The next new game starts with an empty tree
void UI_SkillTreeStartGame( void )
{
	if ( !Cvar_VariableIntegerValue( "g_skillTree" ) )
	{//turned off after the choice
		Cvar_Set( "ui_skillTreeStart", "" );
	}
	st.startText[0] = '\0';
}

// Between missions the tree takes the place of the Force screen. When the story gives no star to spend, the game goes
// straight to the weapons, so the tree comes before them too.
const char *UI_SkillTreeMenu( const char *menu )
{
	if ( !Q_stricmp( menu, TREE_TAB ) )
	{
		st.choosing = st.starting = qfalse;
	}
	else if ( !Q_stricmp( menu, TREE_MENU ) )
	{//only a new game opens it by name
		st.choosing = st.starting = qtrue;
	}
	else if ( Cvar_VariableIntegerValue( "g_skillTree" ) && Menus_FindByName( TREE_MENU )
		&& ( !Q_stricmp( menu, "ingameForceSelect" ) || ( !Q_stricmp( menu, "ingameWpnSelect" ) && !st.leaving ) ) )
	{
		st.choosing = qtrue;
		st.starting = qfalse;
		return TREE_MENU;
	}
	return menu;
}
