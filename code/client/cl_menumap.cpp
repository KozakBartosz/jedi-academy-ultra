/*
===========================================================================
Copyright (C) 2013 - 2015, OpenJK contributors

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

// cl_menumap.cpp -- a camera moving in a real map behind a menu
//
// Only the renderer loads the map. There is no server and no cgame, so nothing in it moves or
// makes sounds, only the actors play their animation. Starting a game throws it away together with everything else in the renderer.
//
// The menuDef names a text file in "worldFlight", and in "background" the picture of the first
// second, which is there until the map is loaded:
//
//	map		t2_rogue
//	center	2000 -2500 -300		// the camera circles around this point at this height
//	radius	800
//	start	45					// where on the circle it begins, in degrees
//	turn	90					// seconds for the whole circle, negative goes the other way
//	swing	0					// not a circle, only this many degrees to both sides of the start and back
//	pitch	15					// how much it looks down
//	aside	12					// looks this much to the left of the center, away from the text
//	fov		80					// horizontal, on a 16:9 screen
//	light	-1408 -1200 800 250 1 .95 .85	// origin, radius, color
//	actor	jedi_tf head_a1|torso_a1|lower_d1 -1406 -978 672 270 BOTH_STAND1 90 170 180
//								// a person: model, skin or default, origin, yaw, animation, color of the clothes

#include "../server/exe_headers.h"

#include "client.h"
#include "client_ui.h"
#include "../qcommon/qfiles.h"

#define MAX_FLIGHT_MODELS	256
#define MAX_FLIGHT_SHADERS	1024
#define MAX_FLIGHT_ACTORS	24
#define MAX_FLIGHT_LIGHTS	4
#define FLIGHT_FADE			1500	// msec from the picture to the map
#define FLIGHT_LOAD			15		// msec of loading in one frame, or one shader if that takes longer

typedef struct {
	char			model[MAX_QPATH], skin[MAX_QPATH], anim[MAX_QPATH];
	vec3_t			origin;
	float			yaw;
	byte			color[3];
	CGhoul2Info_v	*ghoul2;			// NULL until it is loaded
	qhandle_t		skinHandle;
} flightActor_t;

static struct {
	char			file[MAX_QPATH];	// what the menu asked for
	bool			wanted;				// go on loading it before the next frame
	bool			failed;				// do not try again and again
	bool			loaded;				// the renderer has the map
	int				loadTime, worldTime;	// msec

	char			map[MAX_QPATH];
	vec3_t			center;
	float			radius, start, turn, swing, pitch, aside, fov;
	flightActor_t	actors[MAX_FLIGHT_ACTORS];
	int				numActors, nextActor;
	float			lights[MAX_FLIGHT_LIGHTS][7];	// origin, radius, color
	int				numLights;

	char			*entities;			// only while loading
	const char		*nextEntity;		// NULL until the renderer has the map
	char			shaders[MAX_FLIGHT_SHADERS][MAX_QPATH];
	int				numShaders, nextShader;

	refEntity_t		models[MAX_FLIGHT_MODELS];
	int				numModels;
	bool			skyPortal;
	vec3_t			skyOrigin;
	int				time, lastFrame;
} flight;

static cvar_t	*cl_menuMap;
static cvar_t	*cl_menuMapTime;

/*
Every map and picture in the renderer is gone
*/
void CL_MenuMap_Forget( void ) {
	flight.loaded = flight.wanted = flight.failed = false;
	for ( int i = 0; i < flight.numActors; i++ ) {
		if ( flight.actors[i].ghoul2 ) {
			re.G2API_CleanGhoul2Models( *flight.actors[i].ghoul2 );
			delete flight.actors[i].ghoul2;
			flight.actors[i].ghoul2 = NULL;
		}
	}
	flight.numActors = 0;
	if ( flight.entities ) {
		Z_Free( flight.entities );
		flight.entities = NULL;
	}
}

static void CL_MenuMap_ParseActor( const char *model, const char **p ) {
	if ( flight.numActors == MAX_FLIGHT_ACTORS ) {
		Com_Printf( S_COLOR_YELLOW "%s has more than %d actors\n", flight.file, MAX_FLIGHT_ACTORS );
		SkipRestOfLine( p );
		return;
	}
	flightActor_t *actor = &flight.actors[flight.numActors++];
	Q_strncpyz( actor->model, model, sizeof( actor->model ) );
	Q_strncpyz( actor->skin, COM_ParseExt( p, qfalse ), sizeof( actor->skin ) );
	for ( int i = 0; i < 3; i++ ) {
		actor->origin[i] = atof( COM_ParseExt( p, qfalse ) );
	}
	actor->yaw = atof( COM_ParseExt( p, qfalse ) );
	Q_strncpyz( actor->anim, COM_ParseExt( p, qfalse ), sizeof( actor->anim ) );
	for ( int i = 0; i < 3; i++ ) {
		const char *value = COM_ParseExt( p, qfalse );
		actor->color[i] = value[0] ? Com_Clampi( 0, 255, atoi( value ) ) : 255;
	}
	actor->ghoul2 = NULL;
}

static bool CL_MenuMap_Parse( void ) {
	char *buffer;
	if ( FS_ReadFile( flight.file, (void **)&buffer ) <= 0 ) {
		return false;
	}

	flight.map[0] = 0;
	VectorClear( flight.center );
	flight.radius = 500;
	flight.start = flight.pitch = flight.aside = flight.swing = 0;
	flight.numActors = flight.nextActor = flight.numLights = 0;
	flight.turn = 90;
	flight.fov = 80;

	const char *p = buffer;
	COM_BeginParseSession();
	while ( 1 ) {
		char key[MAX_TOKEN_CHARS];
		Q_strncpyz( key, COM_ParseExt( &p, qtrue ), sizeof( key ) );
		if ( !key[0] ) {
			break;
		}
		const char *value = COM_ParseExt( &p, qfalse );
		if ( !Q_stricmp( key, "map" ) ) Q_strncpyz( flight.map, value, sizeof( flight.map ) );
		else if ( !Q_stricmp( key, "radius" ) ) flight.radius = atof( value );
		else if ( !Q_stricmp( key, "start" ) ) flight.start = atof( value );
		else if ( !Q_stricmp( key, "turn" ) ) flight.turn = atof( value );
		else if ( !Q_stricmp( key, "swing" ) ) flight.swing = atof( value );
		else if ( !Q_stricmp( key, "pitch" ) ) flight.pitch = atof( value );
		else if ( !Q_stricmp( key, "aside" ) ) flight.aside = atof( value );
		else if ( !Q_stricmp( key, "fov" ) ) flight.fov = Com_Clamp( 10, 140, atof( value ) );
		else if ( !Q_stricmp( key, "actor" ) ) {
			char model[MAX_QPATH];
			Q_strncpyz( model, value, sizeof( model ) );
			CL_MenuMap_ParseActor( model, &p );
		}
		else if ( !Q_stricmp( key, "light" ) && flight.numLights < MAX_FLIGHT_LIGHTS ) {
			float *light = flight.lights[flight.numLights++];
			light[0] = atof( value );
			for ( int i = 1; i < 7; i++ ) {
				light[i] = atof( COM_ParseExt( &p, qfalse ) );
			}
		}
		else if ( !Q_stricmp( key, "center" ) ) {
			flight.center[0] = atof( value );
			flight.center[1] = atof( COM_ParseExt( &p, qfalse ) );
			flight.center[2] = atof( COM_ParseExt( &p, qfalse ) );
		}
	}
	COM_EndParseSession();
	FS_FreeFile( buffer );
	return flight.map[0] && flight.turn;
}

/*
Reads the entities and the names of the shaders from the map file
*/
static bool CL_MenuMap_ReadMap( void ) {
	const char *name = va( "maps/%s.bsp", flight.map );
	byte *bsp;
	const int length = FS_ReadFile( name, (void **)&bsp );
	if ( length <= 0 ) {
		return false;
	}

	int		offset[HEADER_LUMPS], size[HEADER_LUMPS];
	bool	good = length >= (int)sizeof( dheader_t );
	for ( int i = 0; good && i < HEADER_LUMPS; i++ ) {
		const lump_t *lump = &((const dheader_t *)bsp)->lumps[i];
		offset[i] = LittleLong( lump->fileofs );
		size[i] = LittleLong( lump->filelen );
		good = offset[i] >= 0 && size[i] >= 0 && size[i] <= length - offset[i];
	}
	if ( good ) {
		flight.entities = (char *)Z_Malloc( size[LUMP_ENTITIES] + 1, TAG_TEMP_WORKSPACE, qfalse );
		memcpy( flight.entities, bsp + offset[LUMP_ENTITIES], size[LUMP_ENTITIES] );
		flight.entities[size[LUMP_ENTITIES]] = 0;

		// the file also names shaders that are not on any surface
		const dshader_t		*shaders = (const dshader_t *)( bsp + offset[LUMP_SHADERS] );
		const dsurface_t	*surfaces = (const dsurface_t *)( bsp + offset[LUMP_SURFACES] );
		const int			numShaders = Q_min( MAX_FLIGHT_SHADERS, size[LUMP_SHADERS] / (int)sizeof( dshader_t ) );
		bool				used[MAX_FLIGHT_SHADERS] = {};
		for ( int i = 0; i < size[LUMP_SURFACES] / (int)sizeof( dsurface_t ); i++ ) {
			const int num = LittleLong( surfaces[i].shaderNum );
			if ( num >= 0 && num < numShaders ) {
				used[num] = true;
			}
		}
		flight.numShaders = flight.nextShader = 0;
		flight.nextEntity = NULL;
		// HDR lightmaps change how the textures are loaded, so with them the textures have to wait for the map
		const bool hdr = FS_ReadFile( va( "maps/%s/lm_0000.hdr", flight.map ), NULL ) > 0;
		for ( int i = 0; i < numShaders; i++ ) {
			if ( used[i] && !hdr ) {
				Q_strncpyz( flight.shaders[flight.numShaders++], shaders[i].shader, MAX_QPATH );
			}
		}
	}
	FS_FreeFile( bsp );
	return good;
}

/*
Doors, lamps and ships are not part of the world, the game normally puts them there
*/
static void CL_MenuMap_ParseEntity( const char **p ) {
	char	classname[MAX_QPATH] = "", model[MAX_QPATH] = "";
	vec3_t	origin = {}, angles = {}, scale = { 1, 1, 1 };
	float	zoffset = 0;
	int		spawnflags = 0;

	while ( 1 ) {
		char key[MAX_TOKEN_CHARS];
		Q_strncpyz( key, COM_ParseExt( p, qtrue ), sizeof( key ) );
		if ( !key[0] || key[0] == '}' ) {
			break;
		}
		const char *value = COM_ParseExt( p, qtrue );
		if ( !Q_stricmp( key, "classname" ) ) Q_strncpyz( classname, value, sizeof( classname ) );
		else if ( !Q_stricmp( key, "model" ) ) Q_strncpyz( model, value, sizeof( model ) );
		else if ( !Q_stricmp( key, "origin" ) ) sscanf( value, "%f %f %f", &origin[0], &origin[1], &origin[2] );
		else if ( !Q_stricmp( key, "angles" ) ) sscanf( value, "%f %f %f", &angles[0], &angles[1], &angles[2] );
		else if ( !Q_stricmp( key, "angle" ) ) angles[YAW] = atof( value );
		else if ( !Q_stricmp( key, "modelscale" ) ) scale[0] = scale[1] = scale[2] = atof( value );
		else if ( !Q_stricmp( key, "modelscale_vec" ) ) sscanf( value, "%f %f %f", &scale[0], &scale[1], &scale[2] );
		else if ( !Q_stricmp( key, "zoffset" ) ) zoffset = atof( value );
		else if ( !Q_stricmp( key, "spawnflags" ) ) spawnflags = atoi( value );
	}

	if ( !Q_stricmp( classname, "misc_skyportal" ) ) {
		VectorCopy( origin, flight.skyOrigin );
		flight.skyPortal = true;
		return;
	}

	const bool brush = model[0] == '*' && !Q_stricmpn( classname, "func_", 5 );
	if ( flight.numModels == MAX_FLIGHT_MODELS ||
		!( brush || !Q_stricmp( classname, "misc_model_static" ) || !Q_stricmp( classname, "misc_model_breakable" ) ) ) {
		return;
	}
	if ( brush ) {
		// 1 is a wall that is not there yet, or a door that is open
		if ( spawnflags & 1 ) {
			return;
		}
		VectorClear( angles );	// for these it is the way they move
	}

	refEntity_t *ent = &flight.models[flight.numModels];
	memset( ent, 0, sizeof( *ent ) );
	ent->hModel = re.RegisterModel( model );
	if ( !ent->hModel ) {
		return;
	}
	ent->reType = RT_MODEL;
	VectorCopy( origin, ent->origin );
	VectorCopy( origin, ent->lightingOrigin );
	if ( !brush ) {
		ent->origin[2] += zoffset;
		ent->lightingOrigin[2] += zoffset;
		ent->renderfx = RF_LIGHTING_ORIGIN;
	}
	VectorCopy( ent->origin, ent->oldorigin );
	AnglesToAxis( angles, ent->axis );
	if ( !brush && ( scale[0] != 1 || scale[1] != 1 || scale[2] != 1 ) ) {
		for ( int i = 0; i < 3; i++ ) {
			VectorScale( ent->axis[i], scale[i], ent->axis[i] );
		}
		ent->nonNormalizedAxes = qtrue;
	}
	VectorSet( ent->modelScale, 1, 1, 1 );
	memset( ent->shaderRGBA, 255, sizeof( ent->shaderRGBA ) );
	flight.numModels++;
}

/*
False after the last one
*/
static bool CL_MenuMap_NextEntity( void ) {
	const char *p = flight.nextEntity;
	COM_BeginParseSession();
	const bool more = COM_ParseExt( &p, qtrue )[0] == '{';
	if ( more ) {
		CL_MenuMap_ParseEntity( &p );
	}
	COM_EndParseSession();
	flight.nextEntity = p ? p : "";	// NULL would load the map again
	return more && p;
}

static bool CL_MenuMap_FindAnim( const char *set, const char *name, int *first, int *frames, int *fps ) {
	char *buffer;
	char file[MAX_QPATH];
	Com_sprintf( file, sizeof( file ), "models/players/%s/animation.cfg", set );
	if ( FS_ReadFile( file, (void **)&buffer ) <= 0 ) {
		return false;
	}
	bool		found = false;
	const char	*p = buffer;
	COM_BeginParseSession();
	while ( !found ) {
		const char *token = COM_ParseExt( &p, qtrue );
		if ( !token[0] ) {
			break;
		}
		if ( !Q_stricmp( token, name ) ) {
			*first = atoi( COM_ParseExt( &p, qfalse ) );
			*frames = atoi( COM_ParseExt( &p, qfalse ) );
			COM_ParseExt( &p, qfalse );
			*fps = atoi( COM_ParseExt( &p, qfalse ) );
			found = *frames > 0;
		}
		SkipRestOfLine( &p );
	}
	COM_EndParseSession();
	FS_FreeFile( buffer );
	return found;
}

/*
A person with an animation that goes on by itself
*/
static void CL_MenuMap_LoadActor( flightActor_t *actor ) {
	const bool parts = Q_stricmp( actor->skin, "default" ) != 0;
	actor->skinHandle = re.RegisterSkin( parts ? va( "models/players/%s/|%s", actor->model, actor->skin ) :
		va( "models/players/%s/model_default.skin", actor->model ) );
	actor->ghoul2 = new CGhoul2Info_v;
	if ( re.G2API_InitGhoul2Model( *actor->ghoul2, va( "models/players/%s/model.glm", actor->model ), 0, 0, 0, 0, 0 ) < 0 ) {
		Com_Printf( S_COLOR_YELLOW "No model %s for the menu\n", actor->model );
		delete actor->ghoul2;
		actor->ghoul2 = NULL;
		return;
	}
	CGhoul2Info *info = &( *actor->ghoul2 )[0];
	re.G2API_SetSkin( info, 0, actor->skinHandle );

	// first the animations made for this map
	int first, frames, fps;
	const char *set = va( "_humanoid_%s", flight.map );
	if ( CL_MenuMap_FindAnim( set, actor->anim, &first, &frames, &fps ) ) {
		const qhandle_t own = re.RegisterModel( va( "models/players/%s/%s.gla", set, set ) );
		const qhandle_t common = re.RegisterModel( "models/players/_humanoid/_humanoid.gla" );
		if ( !own || !common ) {
			return;
		}
		re.G2API_SetAnimIndex( info, own - common );
	} else if ( !CL_MenuMap_FindAnim( "_humanoid", actor->anim, &first, &frames, &fps ) ) {
		Com_Printf( S_COLOR_YELLOW "No animation %s for %s in the menu\n", actor->anim, actor->model );
		return;
	}
	// begins somewhere in the middle, so they do not all move together
	re.G2API_SetBoneAnim( info, "model_root", first, first + frames, BONE_ANIM_OVERRIDE_LOOP, fps / 20.0f, cls.realtime,
		first + ( flight.nextActor * 17 ) % frames, -1 );
}

/*
Loads what the menu asked for, a bit more in every frame. Has to run between frames.
*/
void CL_MenuMap_Load( void ) {
	if ( !flight.wanted ) {
		return;
	}
	flight.wanted = false;

	const int start = Sys_Milliseconds();
	if ( !flight.entities ) {
		if ( !CL_MenuMap_Parse() || !CL_MenuMap_ReadMap() ) {
			Com_Printf( S_COLOR_YELLOW "Bad %s or its map for the menu\n", flight.file );
			flight.failed = true;
			return;
		}
		flight.loadTime = start;
		return;
	}

	// Nearly all the time goes into the textures. They stay in memory, so the map finds them there.
	while ( flight.nextShader < flight.numShaders ) {
		re.RegisterShaderLit( flight.shaders[flight.nextShader++] );
		if ( Sys_Milliseconds() - start >= FLIGHT_LOAD ) {
			return;
		}
	}

	if ( !flight.nextEntity ) {
		flight.failed = true;	// stays set if the map cannot be loaded
		re.LoadWorld( va( "maps/%s.bsp", flight.map ) );
		flight.failed = false;
		flight.nextEntity = flight.entities;
		flight.numModels = 0;
		flight.skyPortal = false;
		flight.worldTime = Sys_Milliseconds() - start;
		return;
	}
	while ( CL_MenuMap_NextEntity() ) {
		if ( Sys_Milliseconds() - start >= FLIGHT_LOAD ) {
			return;
		}
	}
	while ( flight.nextActor < flight.numActors ) {
		CL_MenuMap_LoadActor( &flight.actors[flight.nextActor] );
		flight.nextActor++;
		if ( Sys_Milliseconds() - start >= FLIGHT_LOAD ) {
			return;
		}
	}
	Z_Free( flight.entities );
	flight.entities = NULL;

	flight.loaded = true;
	flight.time = 0;
	flight.lastFrame = -1;
	Com_Printf( "Menu map %s: %d shaders, %d models, %d ms, the map itself %d ms\n",
		flight.map, flight.numShaders, flight.numModels, Sys_Milliseconds() - flight.loadTime, flight.worldTime );
}

/*
Draws the map over the whole screen, false when there is no map yet.
The picture is the one the menu shows until then.
*/
qboolean CL_MenuMap_Draw( const char *file, qhandle_t picture ) {
	if ( !cl_menuMap ) {
		cl_menuMap = Cvar_Get( "cl_menuMap", "1", CVAR_ARCHIVE );
		// holds the camera where it is after so many seconds
		cl_menuMapTime = Cvar_Get( "cl_menuMapTime", "-1", CVAR_TEMP );
	}
	// a game that has just ended still has its own map in the renderer
	if ( !cl_menuMap->integer || cls.state != CA_DISCONNECTED ) {
		return qfalse;
	}
	if ( !flight.loaded ) {
		if ( !flight.failed ) {
			Q_strncpyz( flight.file, file, sizeof( flight.file ) );
			flight.wanted = true;
		}
		return qfalse;
	}

	// stands still while another menu is open, and does not jump after a slow frame
	if ( flight.lastFrame >= 0 ) {
		flight.time += Com_Clampi( 0, 100, cls.realtime - flight.lastFrame );
	}
	flight.lastFrame = cls.realtime;
	float	seconds = flight.time * 0.001f;
	float	fade = 1 - flight.time / (float)FLIGHT_FADE;
	if ( cl_menuMapTime->value >= 0 ) {
		seconds = cl_menuMapTime->value;
		fade = 0;
	}

	const float	turn = fmodf( seconds / flight.turn, 1 );
	const float	angle = flight.start + ( flight.swing ? flight.swing * sinf( turn * 2 * M_PI ) : 360 * turn );
	vec3_t		out;
	refdef_t	refdef;
	memset( &refdef, 0, sizeof( refdef ) );
	refdef.width = cls.glconfig.vidWidth;
	refdef.height = cls.glconfig.vidHeight;
	const float halfY = tanf( DEG2RAD( flight.fov ) * 0.5f ) * 9 / 16;
	refdef.fov_y = RAD2DEG( atanf( halfY ) ) * 2;
	refdef.fov_x = RAD2DEG( atanf( halfY * refdef.width / refdef.height ) ) * 2;
	VectorSet( out, cosf( DEG2RAD( angle ) ), sinf( DEG2RAD( angle ) ), 0 );
	VectorMA( flight.center, flight.radius, out, refdef.vieworg );
	VectorSet( refdef.viewangles, flight.pitch, angle + 180 + flight.aside, 0 );
	AnglesToAxis( refdef.viewangles, refdef.viewaxis );
	refdef.time = cls.realtime;
	refdef.rdflags = RDF_DRAWSKYBOX;

	re.ClearScene();
	if ( flight.skyPortal ) {
		refdef_t sky = refdef;
		VectorCopy( flight.skyOrigin, sky.vieworg );
		sky.rdflags |= RDF_SKYBOXPORTAL;
		re.RenderScene( &sky );
	}
	for ( int i = 0; i < flight.numModels; i++ ) {
		re.AddRefEntityToScene( &flight.models[i] );
	}
	for ( int i = 0; i < flight.numActors; i++ ) {
		const flightActor_t *actor = &flight.actors[i];
		if ( !actor->ghoul2 ) {
			continue;
		}
		refEntity_t	ent;
		vec3_t		angles = { 0, actor->yaw, 0 };
		memset( &ent, 0, sizeof( ent ) );
		ent.reType = RT_MODEL;
		ent.ghoul2 = actor->ghoul2;
		ent.customSkin = actor->skinHandle;
		ent.radius = 64;
		VectorCopy( actor->origin, ent.origin );
		VectorCopy( actor->origin, ent.oldorigin );
		VectorCopy( actor->origin, ent.lightingOrigin );
		ent.renderfx = RF_LIGHTING_ORIGIN;
		AnglesToAxis( angles, ent.axis );
		VectorSet( ent.modelScale, 1, 1, 1 );
		memset( ent.shaderRGBA, 255, sizeof( ent.shaderRGBA ) );
		memcpy( ent.shaderRGBA, actor->color, sizeof( actor->color ) );
		memset( ent.newShaderRGBA, 255, sizeof( ent.newShaderRGBA ) );
		re.AddRefEntityToScene( &ent );
	}
	for ( int i = 0; i < flight.numLights; i++ ) {
		const float *light = flight.lights[i];
		re.AddLightToScene( light, light[3], light[4], light[5], light[6] );
	}
	re.RenderScene( &refdef );

	if ( fade > 0 && picture ) {
		const vec4_t color = { 1, 1, 1, fade * fade * ( 3 - 2 * fade ) };
		re.SetColor( color );
		re.DrawStretchPic( 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0, 0, 1, 1, picture );
		re.SetColor( NULL );
	}
	return qtrue;
}
