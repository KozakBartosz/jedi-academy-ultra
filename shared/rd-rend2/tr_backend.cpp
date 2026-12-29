/*
===========================================================================
Copyright (C) 1999-2005 Id Software, Inc.

This file is part of Quake III Arena source code.

Quake III Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

Quake III Arena source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Quake III Arena source code; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/
#include "tr_local.h"
#include "tr_allocator.h"
#include "glext.h"
#include <algorithm>

backEndData_t	*backEndData;
backEndState_t	backEnd;


static float	s_flipMatrix[16] = {
	// convert from our coordinate system (looking down X)
	// to OpenGL's coordinate system (looking down -Z)
	0, 0, -1, 0,
	-1, 0, 0, 0,
	0, 1, 0, 0,
	0, 0, 0, 1
};


/*
** GL_Bind
*/
void GL_Bind( image_t *image ) {
	int texnum;

	if ( !image ) {
		ri.Printf( PRINT_WARNING, "GL_Bind: NULL image\n" );
		texnum = tr.defaultImage->texnum;
	} else {
		texnum = image->texnum;
	}

	if ( r_nobind->integer && tr.dlightImage ) {		// performance evaluation option
		texnum = tr.dlightImage->texnum;
	}

	if ( glState.currenttextures[glState.currenttmu] != texnum ) {
		if ( image ) {
			image->frameUsed = tr.frameCount;
		}
		glState.currenttextures[glState.currenttmu] = texnum;
		if (image && image->flags & IMGFLAG_CUBEMAP)
			qglBindTexture( GL_TEXTURE_CUBE_MAP, texnum );
		else if (image->flags & IMGFLAG_3D)
			qglBindTexture(GL_TEXTURE_3D, texnum);
		else if (image->flags & IMGFLAG_2D_ARRAY)
			qglBindTexture(GL_TEXTURE_2D_ARRAY, texnum);
		else
			qglBindTexture( GL_TEXTURE_2D, texnum );
	}
}

/*
** GL_SelectTexture
*/
void GL_SelectTexture( int unit )
{
	if ( glState.currenttmu == unit )
	{
		return;
	}

	if (!(unit >= 0 && unit <= 31))
		ri.Error( ERR_DROP, "GL_SelectTexture: unit = %i", unit );

	qglActiveTexture( GL_TEXTURE0 + unit );

	glState.currenttmu = unit;
}

/*
** GL_BindToTMU
*/
void GL_BindToTMU( image_t *image, int tmu )
{
	int		texnum;

	if (!image)
		texnum = 0;
	else
		texnum = image->texnum;

	if ( glState.currenttextures[tmu] != texnum ) {
		GL_SelectTexture( tmu );
		if (image)
			image->frameUsed = tr.frameCount;
		glState.currenttextures[tmu] = texnum;

		if (image && (image->flags & IMGFLAG_CUBEMAP))
			qglBindTexture( GL_TEXTURE_CUBE_MAP, texnum );
		else if (image && (image->flags & IMGFLAG_3D))
			qglBindTexture(GL_TEXTURE_3D, texnum);
		else if (image && (image->flags & IMGFLAG_2D_ARRAY))
			qglBindTexture(GL_TEXTURE_2D_ARRAY, texnum);
		else
			qglBindTexture( GL_TEXTURE_2D, texnum );
	}
}

/*
** GL_Cull
*/
void GL_Cull( int cullType ) {
	if ( glState.faceCulling == cullType ) {
		return;
	}

	if ( backEnd.projection2D )
		cullType = CT_TWO_SIDED;

	if ( cullType == CT_TWO_SIDED )
	{
		if ( glState.faceCulling != CT_TWO_SIDED )
			qglDisable( GL_CULL_FACE );
	}
	else
	{
		qboolean cullFront = (qboolean)(cullType == CT_FRONT_SIDED);

		if ( glState.faceCulling == CT_TWO_SIDED )
			qglEnable( GL_CULL_FACE );

		qglCullFace( cullFront ? GL_FRONT : GL_BACK);
	}

	glState.faceCulling = cullType;
}

void GL_DepthRange( float min, float max )
{
	if ( glState.minDepth == min && glState.maxDepth == max )
	{
		return;
	}

	qglDepthRange(min, max);
	glState.minDepth = min;
	glState.maxDepth = max;
}

/*
** GL_State
**
** This routine is responsible for setting the most commonly changed state
** in Q3.
*/
void GL_State( uint32_t stateBits )
{
	uint32_t diff = stateBits ^ glState.glStateBits;

	if ( !diff )
	{
		return;
	}

	//
	// check depthFunc bits
	//
	if ( diff & GLS_DEPTHFUNC_BITS )
	{
		if ( stateBits & GLS_DEPTHFUNC_EQUAL )
		{
			qglDepthFunc( GL_EQUAL );
		}
		else if ( stateBits & GLS_DEPTHFUNC_GREATER )
		{
			qglDepthFunc( GL_GREATER );
		}
		else if ( stateBits & GLS_DEPTHFUNC_LESS )
		{
			qglDepthFunc( GL_LESS );
		}
		else
		{
			qglDepthFunc( GL_LEQUAL );
		}
	}

	//
	// check blend bits
	//
	if ( diff & ( GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS ) )
	{
		GLenum srcFactor = GL_ONE, dstFactor = GL_ONE;

		if ( stateBits & ( GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS ) )
		{
			switch ( stateBits & GLS_SRCBLEND_BITS )
			{
			case GLS_SRCBLEND_ZERO:
				srcFactor = GL_ZERO;
				break;
			case GLS_SRCBLEND_ONE:
				srcFactor = GL_ONE;
				break;
			case GLS_SRCBLEND_DST_COLOR:
				srcFactor = GL_DST_COLOR;
				break;
			case GLS_SRCBLEND_ONE_MINUS_DST_COLOR:
				srcFactor = GL_ONE_MINUS_DST_COLOR;
				break;
			case GLS_SRCBLEND_SRC_ALPHA:
				srcFactor = GL_SRC_ALPHA;
				break;
			case GLS_SRCBLEND_ONE_MINUS_SRC_ALPHA:
				srcFactor = GL_ONE_MINUS_SRC_ALPHA;
				break;
			case GLS_SRCBLEND_DST_ALPHA:
				srcFactor = GL_DST_ALPHA;
				break;
			case GLS_SRCBLEND_ONE_MINUS_DST_ALPHA:
				srcFactor = GL_ONE_MINUS_DST_ALPHA;
				break;
			case GLS_SRCBLEND_ALPHA_SATURATE:
				srcFactor = GL_SRC_ALPHA_SATURATE;
				break;
			default:
				ri.Error( ERR_DROP, "GL_State: invalid src blend state bits" );
				break;
			}

			switch ( stateBits & GLS_DSTBLEND_BITS )
			{
			case GLS_DSTBLEND_ZERO:
				dstFactor = GL_ZERO;
				break;
			case GLS_DSTBLEND_ONE:
				dstFactor = GL_ONE;
				break;
			case GLS_DSTBLEND_SRC_COLOR:
				dstFactor = GL_SRC_COLOR;
				break;
			case GLS_DSTBLEND_ONE_MINUS_SRC_COLOR:
				dstFactor = GL_ONE_MINUS_SRC_COLOR;
				break;
			case GLS_DSTBLEND_SRC_ALPHA:
				dstFactor = GL_SRC_ALPHA;
				break;
			case GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA:
				dstFactor = GL_ONE_MINUS_SRC_ALPHA;
				break;
			case GLS_DSTBLEND_DST_ALPHA:
				dstFactor = GL_DST_ALPHA;
				break;
			case GLS_DSTBLEND_ONE_MINUS_DST_ALPHA:
				dstFactor = GL_ONE_MINUS_DST_ALPHA;
				break;
			default:
				ri.Error( ERR_DROP, "GL_State: invalid dst blend state bits" );
				break;
			}

			if (!glState.blend)
			{
				qglEnable(GL_BLEND);
				glState.blend = true;
			}
			if ( backEnd.alphaIsCover )
			{
				const bool covers = srcFactor == GL_SRC_ALPHA && dstFactor == GL_ONE_MINUS_SRC_ALPHA;
				qglBlendFuncSeparate( srcFactor, dstFactor, GL_ZERO, covers ? GL_ONE_MINUS_SRC_ALPHA : GL_ONE );
			}
			else
			{
				qglBlendFunc( srcFactor, dstFactor );
			}
		}
		else
		{
			if (glState.blend)
			{
				qglDisable(GL_BLEND);
				glState.blend = false;
			}
		}
	}

	//
	// check colormasks
	//
	if ( diff & (GLS_COLORMASK_BITS | GLS_COLORMASK_BUF1))
	{
		if ( stateBits & GLS_COLORMASK_BITS )
		{
			qglColorMask( GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE );
		}
		else if ( stateBits & GLS_COLORMASK_BUF1 )
		{
			qglColorMaski(0, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
			qglColorMaski(1, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
		}
		else
		{
			qglColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
		}
	}

	//
	// check stenciltest
	//
	if (diff & GLS_STENCILTEST_ENABLE)
	{
		if (stateBits & GLS_STENCILTEST_ENABLE)
		{
			qglEnable(GL_STENCIL_TEST);
		}
		else
		{
			qglDisable(GL_STENCIL_TEST);
		}
	}

	//
	// check depthmask
	//
	if ( diff & GLS_DEPTHMASK_TRUE )
	{
		if ( stateBits & GLS_DEPTHMASK_TRUE )
		{
			qglDepthMask( GL_TRUE );
		}
		else
		{
			qglDepthMask( GL_FALSE );
		}
	}

	if ( diff & GLS_DEPTH_CLAMP )
	{
		if ( stateBits & GLS_DEPTH_CLAMP )
		{
			qglEnable(GL_DEPTH_CLAMP);
		}
		else
		{
			qglDisable(GL_DEPTH_CLAMP);
		}
	}

	//
	// fill/line mode
	//
	if ( diff & GLS_POLYMODE_LINE )
	{
		if ( stateBits & GLS_POLYMODE_LINE )
		{
			qglPolygonMode( GL_FRONT_AND_BACK, GL_LINE );
		}
		else
		{
			qglPolygonMode( GL_FRONT_AND_BACK, GL_FILL );
		}
	}

	//
	// depthtest
	//
	if ( diff & GLS_DEPTHTEST_DISABLE )
	{
		if ( stateBits & GLS_DEPTHTEST_DISABLE )
		{
			qglDisable( GL_DEPTH_TEST );
		}
		else
		{
			qglEnable( GL_DEPTH_TEST );
		}
	}

	if ( diff & GLS_POLYGON_OFFSET_FILL )
	{
		if ( stateBits & GLS_POLYGON_OFFSET_FILL )
		{
			qglEnable( GL_POLYGON_OFFSET_FILL );
		}
		else
		{
			qglDisable( GL_POLYGON_OFFSET_FILL );
		}
	}

	glState.glStateBits = stateBits;
}

void GL_VertexAttribPointers(
		size_t numAttributes,
		vertexAttribute_t *attributes )
{
	assert(attributes != nullptr || numAttributes == 0);

	uint32_t newAttribs = 0;
	bool attribsChanged = false;
	for ( size_t i = 0; i < numAttributes; i++ )
	{
		vertexAttribute_t& attrib = attributes[i];
		vertexAttribute_t& currentAttrib = glState.currentVaoAttribs[attrib.index];

		newAttribs |= (1 << attrib.index);
		if (memcmp(&currentAttrib, &attrib, sizeof(currentAttrib)) == 0)
		{
			// No change
			continue;
		}

		attribsChanged = true;
		R_BindVBO(attrib.vbo);
		if ( attrib.integerAttribute )
		{
			qglVertexAttribIPointer(attrib.index,
				attrib.numComponents,
				attrib.type,
				attrib.stride,
				BUFFER_OFFSET(attrib.offset));
		}
		else
		{
			qglVertexAttribPointer(attrib.index,
				attrib.numComponents,
				attrib.type,
				attrib.normalize,
				attrib.stride,
				BUFFER_OFFSET(attrib.offset));
		}

		if (currentAttrib.stepRate != attrib.stepRate)
			qglVertexAttribDivisor(attrib.index, attrib.stepRate);

		currentAttrib = attrib;
	}

	uint32_t diff = newAttribs ^ glState.vertexAttribsState;
	if ( diff )
	{
		for ( int i = 0, j = 1; i < ATTR_INDEX_MAX; i++, j <<= 1 )
		{
			// FIXME: Use BitScanForward?
			if (diff & j)
			{
				if(newAttribs & j)
					qglEnableVertexAttribArray(i);
				else
					qglDisableVertexAttribArray(i);
			}
		}

		glState.vertexAttribsState = newAttribs;
		attribsChanged = true;
	}

	// macOS GL runs on Metal, where vertex and uniform buffers share the same
	// buffer slots. After a vertex attribute change the driver can leave stale
	// uniform buffers bound while still reporting the old bindings, so make the
	// next draw re-issue its uniform block bindings.
	if ( attribsChanged )
	{
		memset(glState.currentUBOs, 0, sizeof(glState.currentUBOs));
	}
}

void GL_DrawIndexed(
		GLenum primitiveType,
		int numIndices,
		GLenum indexType,
		size_t offset,
		int numInstances,
		int baseVertex)
{
	assert(numInstances > 0);
	qglDrawElementsInstancedBaseVertex(
			primitiveType,
			numIndices,
			indexType,
			BUFFER_OFFSET(offset),
			numInstances,
			baseVertex);
}

void GL_MultiDrawIndexed(
		GLenum primitiveType,
		int *numIndices,
		glIndex_t **offsets,
		int numDraws)
{
	assert(numDraws > 0);
	qglMultiDrawElements(
			primitiveType,
			numIndices,
			GL_INDEX_TYPE,
			(const GLvoid **)offsets,
			numDraws);
}

void GL_Draw( GLenum primitiveType, int firstVertex, int numVertices, int numInstances )
{
	assert(numInstances > 0);
	qglDrawArraysInstanced(primitiveType, firstVertex, numVertices, numInstances);
}

void GL_SetProjectionMatrix(matrix_t matrix)
{
	Matrix16Copy(matrix, glState.projection);
	Matrix16Multiply(glState.projection, glState.modelview, glState.modelviewProjection);
}

void GL_SetModelviewMatrix(matrix_t matrix)
{
	Matrix16Copy(matrix, glState.modelview);
	Matrix16Multiply(glState.projection, glState.modelview, glState.modelviewProjection);
}

void GL_SetViewportAndScissor(int viewportX, int viewportY, int viewportWidth, int viewportHeight)
{
	if (glState.viewportOrigin[0] == viewportX &&
		glState.viewportOrigin[1] == viewportY &&
		glState.viewportSize[0] == viewportWidth &&
		glState.viewportSize[1] == viewportHeight)
		return;

	qglViewport(viewportX, viewportY, viewportWidth, viewportHeight);
	qglScissor(viewportX, viewportY, viewportWidth, viewportHeight);

	glState.viewportOrigin[0] = viewportX;
	glState.viewportOrigin[1] = viewportY;
	glState.viewportSize[0] = viewportWidth;
	glState.viewportSize[1] = viewportHeight;
}

/*
================
RB_Hyperspace

A player has predicted a teleport, but hasn't arrived yet
================
*/
static void RB_Hyperspace( void ) {
	float c = ( backEnd.refdef.time & 255 ) / 255.0f;
	vec4_t v = { c, c, c, 1.0f };
	qglClearBufferfv( GL_COLOR, 0, v );
}


static void SetViewportAndScissor( void ) {
	GL_SetProjectionMatrix( backEnd.viewParms.projectionMatrix );

	// set the window clipping
	GL_SetViewportAndScissor(backEnd.viewParms.viewportX, backEnd.viewParms.viewportY,
		backEnd.viewParms.viewportWidth, backEnd.viewParms.viewportHeight);
}

/*
With a scaled 3D view everything 2D goes straight to the screen, so it keeps the full resolution
*/
bool RB_Draw2DToScreen( void )
{
	return !tr.renderFbo || backEnd.framePostProcessed || tr.renderWidth != glConfig.vidWidth;
}

/*
=================
RB_BeginDrawingView

Any mirrored or portaled views have already been drawn, so prepare
to actually render the visible surfaces for this view
=================
*/
void RB_BeginDrawingView (void) {
	int clearBits = 0;

	// we will need to change the projection matrix before drawing
	// 2D images again
	backEnd.projection2D = qfalse;

	// FIXME: HUGE HACK: render to the screen fbo if we've already postprocessed the frame and aren't drawing more world
	// drawing more world check is in case of double renders, such as skyportals
	FBO_t *targetFBO = backEnd.viewParms.targetFbo;
	if (backEnd.viewParms.targetFbo == NULL &&
		tr.renderFbo &&
		!(RB_Draw2DToScreen() && (backEnd.refdef.rdflags & RDF_NOWORLDMODEL)))
	{
		targetFBO = tr.renderFbo;
	}
	FBO_Bind(targetFBO);

	//
	// set the modelview matrix for the viewer
	//
	SetViewportAndScissor();

	// ensures that depth writes are enabled for the depth clear
	GL_State( GLS_DEFAULT );
	// clear relevant buffers
	clearBits = GL_DEPTH_BUFFER_BIT;

	if ( r_clear->integer )
	{
		clearBits |= GL_COLOR_BUFFER_BIT;
	}

	if ( r_measureOverdraw->integer || r_shadows->integer == 2 )
	{
		clearBits |= GL_STENCIL_BUFFER_BIT;
	}

	if ( r_fastsky->integer && !( backEnd.refdef.rdflags & RDF_NOWORLDMODEL ) )
	{
		clearBits |= GL_COLOR_BUFFER_BIT;	// FIXME: only if sky shaders have been used
#ifdef _DEBUG
		qglClearColor( 0.8f, 0.7f, 0.4f, 1.0f );	// FIXME: get color of sky
#else
		qglClearColor( 0.0f, 0.0f, 0.0f, 1.0f );	// FIXME: get color of sky
#endif
	}

	if (
#ifndef REND2_SP
		tr.refdef.rdflags & RDF_AUTOMAP ||
#endif
		(!(backEnd.refdef.rdflags & RDF_NOWORLDMODEL)))
	{
		if (tr.world && tr.world->globalFog)
		{
			const fog_t		*fog = tr.world->globalFog;

			clearBits |= GL_COLOR_BUFFER_BIT;
			qglClearColor(fog->parms.color[0], fog->parms.color[1], fog->parms.color[2], 1.0f);
		}
	}

	// dont clear color if we have a skyportal and it has been rendered
	if (tr.world && tr.world->skyboxportal == 1 && !(tr.viewParms.isSkyPortal))
		clearBits &= ~GL_COLOR_BUFFER_BIT;

	if (clearBits > 0 && !(backEnd.viewParms.flags & VPF_NOCLEAR))
		qglClear( clearBits );

	if (backEnd.viewParms.targetFbo == NULL)
	{
		// Clear the glow target
		qglClearBufferfv (GL_COLOR, 1, colorBlack);
	}

	if ( ( backEnd.refdef.rdflags & RDF_HYPERSPACE ) )
	{
		RB_Hyperspace();
		return;
	}

	if (clearBits &&
		!(backEnd.viewParms.flags & VPF_NOCLEAR) &&
		!(backEnd.viewParms.flags & VPF_DEPTHSHADOW) &&
		tr.depthVelocityFbo != nullptr)
	{
		FBO_Bind(tr.depthVelocityFbo);
		qglClearBufferfv(GL_COLOR, 0, colorBlack);
	}

	FBO_Bind(targetFBO);

	// we will only draw a sun if there was sky rendered in this view
	backEnd.skyRenderedThisView = qfalse;
	backEnd.skyNumber = 1;

	// clip to the plane of the portal
	if ( backEnd.viewParms.isPortal ) {
#if 0
		float	plane[4];
		double	plane2[4];

		plane[0] = backEnd.viewParms.portalPlane.normal[0];
		plane[1] = backEnd.viewParms.portalPlane.normal[1];
		plane[2] = backEnd.viewParms.portalPlane.normal[2];
		plane[3] = backEnd.viewParms.portalPlane.dist;

		plane2[0] = DotProduct (backEnd.viewParms.ori.axis[0], plane);
		plane2[1] = DotProduct (backEnd.viewParms.ori.axis[1], plane);
		plane2[2] = DotProduct (backEnd.viewParms.ori.axis[2], plane);
		plane2[3] = DotProduct (plane, backEnd.viewParms.ori.origin) - plane[3];
#endif
		GL_SetModelviewMatrix( s_flipMatrix );
	}

	if (backEnd.viewParms.flags & VPF_POINTSHADOW)
		qglPolygonOffset(r_shadowOffsetFactor->value, r_shadowOffsetUnits->value);
	else
		qglPolygonOffset(r_offsetFactor->value, r_offsetUnits->value);
}


#define	MAC_EVENT_PUMP_MSEC		5

void DrawItemSetVertexAttributes(
	DrawItem& drawItem,
	const vertexAttribute_t *attributes,
	uint32_t count,
	Allocator& allocator)
{
	drawItem.numAttributes = count;
	drawItem.attributes = ojkAllocArray<vertexAttribute_t>(allocator, count);
	memcpy(
		drawItem.attributes, attributes, sizeof(*drawItem.attributes) * count);
}

void DrawItemSetSamplerBindings(
	DrawItem& drawItem,
	const SamplerBinding *bindings,
	uint32_t count,
	Allocator& allocator)
{
	drawItem.numSamplerBindings = count;
	drawItem.samplerBindings = ojkAllocArray<SamplerBinding>(allocator, count);
	memcpy(
		drawItem.samplerBindings,
		bindings,
		sizeof(*drawItem.samplerBindings) * count);
}

void DrawItemSetUniformBlockBindings(
	DrawItem& drawItem,
	const UniformBlockBinding *bindings,
	uint32_t count,
	Allocator& allocator)
{
	drawItem.numUniformBlockBindings = count;
	drawItem.uniformBlockBindings = ojkAllocArray<UniformBlockBinding>(
		allocator, count);
	memcpy(
		drawItem.uniformBlockBindings,
		bindings,
		sizeof(*drawItem.uniformBlockBindings) * count);
}

UniformDataWriter::UniformDataWriter()
	: failed(false)
	, shaderProgram(nullptr)
	, scratch(scratchBuffer, sizeof(scratchBuffer), 1)
{
}

void UniformDataWriter::Start( shaderProgram_t *sp )
{
	shaderProgram = sp;
}

UniformDataWriter& UniformDataWriter::SetUniformInt( uniform_t uniform, int value )
{
	if ( shaderProgram->uniforms[uniform] == -1 )
		return *this;

	void *memory = scratch.Alloc(sizeof(UniformData) + sizeof(int));
	if ( !memory )
	{
		failed = true;
		return *this;
	}

	UniformData *header = static_cast<UniformData *>(memory);
	header->index = uniform;
	header->numElements = 1;

	int *data = reinterpret_cast<int *>(header + 1);
	*data = value;

	return *this;
}

UniformDataWriter& UniformDataWriter::SetUniformFloat( uniform_t uniform, float value )
{
	return SetUniformFloat(uniform, &value, 1);
}

UniformDataWriter& UniformDataWriter::SetUniformFloat( uniform_t uniform, float *values, size_t count )
{
	if ( shaderProgram->uniforms[uniform] == -1 )
		return *this;

	void *memory = scratch.Alloc(sizeof(UniformData) + sizeof(float)*count);
	if ( !memory )
	{
		failed = true;
		return *this;
	}

	UniformData *header = static_cast<UniformData *>(memory);
	header->index = uniform;
	header->numElements = count;
	memcpy(header + 1, values, sizeof(float) * count);

	return *this;
}

UniformDataWriter& UniformDataWriter::SetUniformVec2( uniform_t uniform, float x, float y )
{
	vec2_t values = {x, y};
	return SetUniformVec2(uniform, values);
}

UniformDataWriter& UniformDataWriter::SetUniformVec2( uniform_t uniform, const float *values, size_t count )
{
	if ( shaderProgram->uniforms[uniform] == -1 )
		return *this;

	void *memory = scratch.Alloc(sizeof(UniformData) + sizeof(vec2_t)*count);
	if ( !memory )
	{
		failed = true;
		return *this;
	}

	UniformData *header = static_cast<UniformData *>(memory);
	header->index = uniform;
	header->numElements = count;
	memcpy(header + 1, values, sizeof(vec2_t) * count);

	return *this;
}

UniformDataWriter& UniformDataWriter::SetUniformVec3( uniform_t uniform, float x, float y, float z )
{
	vec3_t values = {x, y, z};
	return SetUniformVec3(uniform, values);
}

UniformDataWriter& UniformDataWriter::SetUniformVec3( uniform_t uniform, const float *values, size_t count )
{
	if ( shaderProgram->uniforms[uniform] == -1 )
		return *this;

	void *memory = scratch.Alloc(sizeof(UniformData) + sizeof(vec3_t)*count);
	if ( !memory )
	{
		failed = true;
		return *this;
	}

	UniformData *header = static_cast<UniformData *>(memory);
	header->index = uniform;
	header->numElements = count;
	memcpy(header + 1, values, sizeof(vec3_t) * count);

	return *this;
}

UniformDataWriter& UniformDataWriter::SetUniformVec4( uniform_t uniform, float x, float y, float z, float w )
{
	vec4_t values = {x, y, z, w};
	return SetUniformVec4(uniform, values);
}

UniformDataWriter& UniformDataWriter::SetUniformVec4( uniform_t uniform, const float *values, size_t count )
{
	if ( shaderProgram->uniforms[uniform] == -1 )
		return *this;

	void *memory = scratch.Alloc(sizeof(UniformData) + sizeof(vec4_t)*count);
	if ( !memory )
	{
		failed = true;
		return *this;
	}

	UniformData *header = static_cast<UniformData *>(memory);
	header->index = uniform;
	header->numElements = count;
	memcpy(header + 1, values, sizeof(vec4_t) * count);

	return *this;
}

UniformDataWriter& UniformDataWriter::SetUniformMatrix4x3( uniform_t uniform, const float *matrix, size_t count )
{
	if ( shaderProgram->uniforms[uniform] == -1 )
		return *this;

	void *memory = scratch.Alloc(sizeof(UniformData) + sizeof(float)*12*count);
	if ( !memory )
	{
		failed = true;
		return *this;
	}

	UniformData *header = static_cast<UniformData *>(memory);
	header->index = uniform;
	header->numElements = count;
	memcpy(header + 1, matrix, sizeof(float) * 12 * count);

	return *this;
}

UniformDataWriter& UniformDataWriter::SetUniformMatrix4x4( uniform_t uniform, const float *matrix, size_t count )
{
	if ( shaderProgram->uniforms[uniform] == -1 )
		return *this;

	void *memory = scratch.Alloc(sizeof(UniformData) + sizeof(float)*16*count);
	if ( !memory )
	{
		failed = true;
		return *this;
	}

	UniformData *header = static_cast<UniformData *>(memory);
	header->index = uniform;
	header->numElements = count;
	memcpy(header + 1, matrix, sizeof(float) * 16 * count);

	return *this;
}

UniformData *UniformDataWriter::Finish( Allocator& destHeap )
{
	UniformData *endSentinel = ojkAlloc<UniformData>(scratch);
	if ( failed || !endSentinel )
	{
		return nullptr;
	}

	endSentinel->index = UNIFORM_COUNT;

	int uniformDataSize = (char *)scratch.Mark() - (char *)scratch.Base();

	// Copy scratch buffer to per-frame heap
	void *finalMemory = destHeap.Alloc(uniformDataSize);
	UniformData *result = static_cast<UniformData *>(finalMemory);
	memcpy(finalMemory, scratch.Base(), uniformDataSize);
	scratch.Reset();

	failed = false;
	shaderProgram = nullptr;

	return result;
}

SamplerBindingsWriter::SamplerBindingsWriter()
	: failed(false)
	, count(0)
{
}

SamplerBindingsWriter& SamplerBindingsWriter::AddStaticImage( image_t *image, int unit )
{
	SamplerBinding *binding = &scratch[count];
	if ( !binding )
	{
		failed = true;
		return *this;
	}

	binding->image = image;
	binding->slot = unit;
	binding->videoMapHandle = NULL_HANDLE;
	++count;

	return *this;
}

SamplerBindingsWriter& SamplerBindingsWriter::AddAnimatedImage( textureBundle_t *bundle, int unit )
{
	int index;

	if ((r_fullbright->integer
		|| tr.refdef.doLAGoggles
		|| tr.refdef.doFullbright)
		&& bundle->isLightmap)
	{
		return AddStaticImage(tr.whiteImage, unit);
	}

	if ( bundle->isVideoMap )
	{
		SamplerBinding *binding = &scratch[count];
		if ( !binding )
		{
			failed = true;
			return *this;
		}

		binding->image = nullptr;
		binding->slot = unit;
		binding->videoMapHandle = bundle->videoMapHandle + 1;
		++count;

		return *this;
	}

	if ( bundle->numImageAnimations <= 1 )
	{
		return AddStaticImage(bundle->image[0], unit);
	}

	if (backEnd.currentEntity->e.renderfx & RF_SETANIMINDEX )
	{
		index = backEnd.currentEntity->e.skinNum;
	}
	else
	{
		// it is necessary to do this messy calc to make sure animations line up
		// exactly with waveforms of the same frequency
		index = Q_ftol( tess.shaderTime * bundle->imageAnimationSpeed * FUNCTABLE_SIZE );
		index = Q_max(0, index >> FUNCTABLE_SIZE2);
	}

	if ( bundle->oneShotAnimMap )
	{
		index = Q_min(index, bundle->numImageAnimations - 1);
	}
	else
	{
		// loop
		index %= bundle->numImageAnimations;
	}

	return AddStaticImage(bundle->image[ index ], unit);
}

SamplerBinding *SamplerBindingsWriter::Finish( Allocator& destHeap, uint32_t* numBindings )
{
	if ( failed )
	{
		return nullptr;
	}

	SamplerBinding *result = ojkAllocArray<SamplerBinding>(destHeap, count);

	if ( numBindings )
	{
		*numBindings = count;
	}

	memcpy(result, scratch, sizeof(SamplerBinding)*count);
	failed = false;
	count = 0;
	return result;
}

struct Pass
{
	int maxDrawItems;
	int numDrawItems;
	DrawItem *drawItems;
	uint32_t *sortKeys;
};

static void RB_BindTextures( size_t numBindings, const SamplerBinding *bindings )
{
	for ( size_t i = 0; i < numBindings; ++i )
	{
		const SamplerBinding& binding = bindings[i];
		if ( binding.videoMapHandle )
		{
			int oldtmu = glState.currenttmu;
			GL_SelectTexture(binding.slot);
			ri.CIN_RunCinematic(binding.videoMapHandle - 1);
			ri.CIN_UploadCinematic(binding.videoMapHandle - 1);
			GL_SelectTexture(oldtmu);
		}
		else
		{
			GL_BindToTMU(binding.image, binding.slot);
		}
	}
}

static void RB_BindUniformBlocks(
	size_t numBindings,
	const UniformBlockBinding *bindings)
{
	for (size_t i = 0; i < numBindings; ++i)
	{
		const UniformBlockBinding& binding = bindings[i];
		RB_BindUniformBlock(binding.ubo, binding.block, binding.offset);
	}
}

static void RB_SetRenderState(const RenderState& renderState)
{
	GL_Cull(renderState.cullType);
	GL_State(renderState.stateBits);
	GL_DepthRange(
		renderState.depthRange.minDepth,
		renderState.depthRange.maxDepth);

	if (renderState.transformFeedback)
	{
		qglEnable(GL_RASTERIZER_DISCARD);
		qglBeginTransformFeedback(GL_POINTS);
	}
}

static void RB_BindTransformFeedbackBuffer(const bufferBinding_t& binding)
{
	if (memcmp(&glState.currentXFBBO, &binding, sizeof(binding)) != 0)
	{
		if (binding.buffer != 0)
			qglBindBufferRange(
				GL_TRANSFORM_FEEDBACK_BUFFER,
				0,
				binding.buffer,
				binding.offset,
				binding.size);
		else
			qglBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, 0);

		glState.currentXFBBO = binding;
	}
}

static void RB_DrawItems(
	int numDrawItems,
	const DrawItem *drawItems,
	uint32_t *drawOrder)
{
	for ( int i = 0; i < numDrawItems; ++i )
	{
		const DrawItem& drawItem = drawItems[drawOrder[i]];

		if (drawItem.ibo != nullptr)
			R_BindIBO(drawItem.ibo);

		GLSL_BindProgram(drawItem.program);

		GL_VertexAttribPointers(drawItem.numAttributes, drawItem.attributes);
		RB_BindTextures(drawItem.numSamplerBindings, drawItem.samplerBindings);
		RB_BindUniformBlocks(
			drawItem.numUniformBlockBindings,
			drawItem.uniformBlockBindings);
		RB_BindTransformFeedbackBuffer(drawItem.transformFeedbackBuffer);

		GLSL_SetUniforms(drawItem.program, drawItem.uniformData);

		RB_SetRenderState(drawItem.renderState);

		switch ( drawItem.draw.type )
		{
			case DRAW_COMMAND_MULTI_INDEXED:
			{
				GL_MultiDrawIndexed(drawItem.draw.primitiveType,
					drawItem.draw.params.multiIndexed.numIndices,
					drawItem.draw.params.multiIndexed.firstIndices,
					drawItem.draw.params.multiIndexed.numDraws);
				break;
			}

			case DRAW_COMMAND_INDEXED:
			{
				GL_DrawIndexed(drawItem.draw.primitiveType,
					drawItem.draw.params.indexed.numIndices,
					drawItem.draw.params.indexed.indexType,
					drawItem.draw.params.indexed.firstIndex,
					drawItem.draw.numInstances,
					drawItem.draw.params.indexed.baseVertex);
				break;
			}

			case DRAW_COMMAND_ARRAYS:
			{
				GL_Draw(
					drawItem.draw.primitiveType,
					drawItem.draw.params.arrays.firstVertex,
					drawItem.draw.params.arrays.numVertices,
					drawItem.draw.numInstances);
				break;
			}

			default:
			{
				assert(!"Invalid or unhandled draw type");
				break;
			}
		}

		if (drawItem.renderState.transformFeedback)
		{
			qglEndTransformFeedback();
			qglDisable(GL_RASTERIZER_DISCARD);
		}
	}
}

void RB_AddDrawItem( Pass *pass, uint32_t sortKey, const DrawItem& drawItem )
{
	// There will be no pass if we are drawing a 2D object.
	if ( pass )
	{
		if ( pass->numDrawItems >= pass->maxDrawItems )
		{
			assert(!"Ran out of space for pass");
			return;
		}

		pass->sortKeys[pass->numDrawItems] = sortKey;
		pass->drawItems[pass->numDrawItems++] = drawItem;
	}
	else
	{
		uint32_t drawOrder[] = {0};
		RB_DrawItems(1, &drawItem, drawOrder);
	}
}

static Pass *RB_CreatePass( Allocator& allocator, int capacity )
{
	Pass *pass = ojkAlloc<Pass>(*backEndData->perFrameMemory);
	*pass = {};
	pass->maxDrawItems = capacity;
	pass->drawItems = ojkAllocArray<DrawItem>(allocator, pass->maxDrawItems);
	pass->sortKeys = ojkAllocArray<uint32_t>(allocator, pass->maxDrawItems);
	return pass;
}

static void RB_PrepareForEntity( int entityNum, float originalTime )
{
	if ( entityNum != REFENTITYNUM_WORLD )
	{
		backEnd.currentEntity = &backEnd.refdef.entities[entityNum];

		backEnd.refdef.floatTime = originalTime - backEnd.currentEntity->e.shaderTime;
	}
	else
	{
		backEnd.currentEntity = &tr.worldEntity;

		backEnd.refdef.floatTime = originalTime;
	}

	// we have to reset the shaderTime as well otherwise image animations on
	// the world (like water) continue with the wrong frame
	tess.shaderTime = backEnd.refdef.floatTime - tess.shader->timeOffset;
}

static void RB_SubmitDrawSurfsForDepthFill(
	drawSurf_t *drawSurfs,
	int numDrawSurfs,
	float originalTime )
{
	shader_t *oldShader = nullptr;
	int oldEntityNum = -1;
	CBoneCache *oldBoneCache = nullptr;

	drawSurf_t *drawSurf = drawSurfs;
	for ( int i = 0; i < numDrawSurfs; i++, drawSurf++ )
	{
		shader_t *shader;
		int cubemapIndex;
		int postRender;
		int entityNum;

		R_DecomposeSort(drawSurf->sort, &entityNum, &shader, &cubemapIndex, &postRender);
		assert(shader != nullptr);

		if (shader->sort != SS_OPAQUE || shader->useDistortion || shader->depthPrepass == DEPTHPREPASS_SKIP)
		{
			// Don't draw yet, let's see what's to come
			continue;
		}

		if (shader->depthPrepass == DEPTHPREPASS_SIMPLE)
			shader = tr.defaultShader;

		if (*drawSurf->surface == SF_MDX)
		{
			if (((CRenderableSurface*)drawSurf->surface)->boneCache != oldBoneCache)
			{
				RB_EndSurface();
				RB_BeginSurface(shader, 0, 0);
				oldBoneCache = ((CRenderableSurface*)drawSurf->surface)->boneCache;
				tr.animationBoneUboOffset = RB_GetBoneUboOffset((CRenderableSurface*)drawSurf->surface);
				tr.previousAnimationBoneUboOffset = RB_GetPreviousBoneUboOffset((CRenderableSurface*)drawSurf->surface);
			}
		}

		if ( shader == oldShader &&	entityNum == oldEntityNum )
		{
			// fast path, same as previous sort
			rb_surfaceTable[*drawSurf->surface](drawSurf->surface);
			continue;
		}

		// change the tess parameters if needed
		// a "entityMergable" shader is a shader that can have surfaces from
		// seperate entities merged into a single batch, like smoke and blood
		// puff sprites
		if ( shader != oldShader ||
				(entityNum != oldEntityNum && !tess.entityMergable) )
		{
			if ( oldShader != nullptr )
			{
				RB_EndSurface();
			}

			RB_BeginSurface(shader, 0, 0);
			backEnd.pc.c_surfBatches++;
			oldShader = shader;
		}

		// change the modelview matrix if needed
		if ( entityNum != oldEntityNum )
		{
			RB_PrepareForEntity(entityNum, originalTime);
			oldEntityNum = entityNum;
		}

		// add the triangles for this surface
		assert(drawSurf->surface != nullptr);
		rb_surfaceTable[*drawSurf->surface](drawSurf->surface);
	}

	// draw the contents of the last shader batch
	if ( oldShader != nullptr )
	{
		RB_EndSurface();
	}
}

/*
=============
RB_IsSoftSprite

Smoke, fire and flashes that always face the camera. Flat marks on walls would fade out
completely, and sprites in the hands of the first person view are not in the world.
=============
*/
static bool RB_IsSoftSprite( const drawSurf_t *drawSurf, const shader_t *shader, int entityNum )
{
	if (!backEnd.softSprites || *drawSurf->surface != SF_ENTITY ||
		entityNum < 0 || entityNum >= backEnd.refdef.num_entities)
		return false;

	const refEntity_t *e = &backEnd.refdef.entities[entityNum].e;
	return e->reType == RT_SPRITE &&
		!(e->renderfx & (RF_FIRST_PERSON | RF_DEPTHHACK | RF_NODEPTH)) &&
		shader->sort > SS_SEE_THROUGH && !shader->polygonOffset && !shader->useDistortion &&
		shader->stages[0] &&
		!(shader->stages[0]->stateBits & (GLS_DEPTHMASK_TRUE | GLS_DEPTHTEST_DISABLE));
}

static void RB_SubmitDrawSurfs(
	drawSurf_t *drawSurfs,
	int numDrawSurfs,
	float originalTime )
{
	shader_t *oldShader = nullptr;
	int oldEntityNum = -1;
	int oldFogNum = -1;
	int oldDlighted = 0;
	int oldPostRender = 0;
	int oldCubemapIndex = -1;
	bool oldSoft = false;
	CBoneCache *oldBoneCache = nullptr;

	drawSurf_t *drawSurf = drawSurfs;
	for ( int i = 0; i < numDrawSurfs; i++, drawSurf++ )
	{
		shader_t *shader;
		int cubemapIndex;
		int postRender;
		int entityNum;
		int fogNum;
		int dlighted;

		R_DecomposeSort(drawSurf->sort, &entityNum, &shader, &cubemapIndex, &postRender);
		assert(shader != nullptr);
		fogNum = drawSurf->fogIndex;
		dlighted = drawSurf->dlightBits;
		const bool soft = RB_IsSoftSprite(drawSurf, shader, entityNum);

		if (*drawSurf->surface == SF_MDX)
		{
			if (((CRenderableSurface*)drawSurf->surface)->boneCache != oldBoneCache)
			{
				RB_EndSurface();
				RB_BeginSurface(shader, fogNum, cubemapIndex);
				tess.dlightBits = dlighted;
				oldBoneCache = ((CRenderableSurface*)drawSurf->surface)->boneCache;
				tr.animationBoneUboOffset = RB_GetBoneUboOffset((CRenderableSurface*)drawSurf->surface);
				tr.previousAnimationBoneUboOffset = RB_GetPreviousBoneUboOffset((CRenderableSurface*)drawSurf->surface);
			}
		}

		if (    shader == oldShader &&
				fogNum == oldFogNum &&
				postRender == oldPostRender &&
				cubemapIndex == oldCubemapIndex &&
				entityNum == oldEntityNum &&
				dlighted == oldDlighted &&
				soft == oldSoft &&
				backEnd.refractionFill == shader->useDistortion )
		{
			// fast path, same as previous sort
			rb_surfaceTable[*drawSurf->surface](drawSurf->surface);
			continue;
		}

		//
		// change the tess parameters if needed
		// a "entityMergable" shader is a shader that can have surfaces from seperate
		// entities merged into a single batch, like smoke and blood puff sprites
		if ( (shader != oldShader ||
				fogNum != oldFogNum ||
				dlighted != oldDlighted ||
				postRender != oldPostRender ||
				soft != oldSoft ||
				cubemapIndex != oldCubemapIndex ||
				(entityNum != oldEntityNum && !tess.entityMergable)) )
		{
			if ( oldShader != nullptr )
			{
				RB_EndSurface();
			}

			RB_BeginSurface(shader, fogNum, cubemapIndex);
			backEnd.pc.c_surfBatches++;
			oldShader = shader;
			oldFogNum = fogNum;
			oldDlighted = dlighted;
			oldSoft = soft;
			tess.softSprites = soft;
			oldPostRender = postRender;
			oldCubemapIndex = cubemapIndex;
			tess.dlightBits = dlighted;
		}

		if ( entityNum != oldEntityNum )
		{
			RB_PrepareForEntity(entityNum, originalTime);
			oldEntityNum = entityNum;
		}

		qboolean isDistortionShader = (qboolean)
			((shader->useDistortion == qtrue) || (backEnd.currentEntity && backEnd.currentEntity->e.renderfx & RF_DISTORTION));

		if (backEnd.refractionFill != isDistortionShader)
			continue;

		// add the triangles for this surface
		rb_surfaceTable[*drawSurf->surface](drawSurf->surface);
	}

	// draw the contents of the last shader batch
	if ( oldShader != nullptr )
	{
		RB_EndSurface();
	}
	tess.softSprites = false;
}

static void RB_SubmitDrawSurfsForSSR(
	drawSurf_t *drawSurfs,
	int numDrawSurfs,
	float originalTime )
{
	const bool lines = backEnd.ssrFill == SSRFILL_LINES;
	shader_t *oldShader = nullptr;
	int oldEntityNum = -1;

	drawSurf_t *drawSurf = drawSurfs;
	for ( int i = 0; i < numDrawSurfs; i++, drawSurf++ )
	{
		const surfaceType_t surfaceType = *drawSurf->surface;
		if (lines)
		{
			if (surfaceType != SF_ENTITY)
				continue;
		}
		else if (surfaceType != SF_FACE && surfaceType != SF_GRID &&
				surfaceType != SF_TRIANGLES && surfaceType != SF_VBO_MESH &&
				surfaceType != SF_MDV && surfaceType != SF_VBO_MDVMESH &&
				surfaceType != SF_POLY && surfaceType != SF_ENTITY)
		{
			continue;
		}

		shader_t *shader;
		int cubemapIndex;
		int postRender;
		int entityNum;
		R_DecomposeSort(drawSurf->sort, &entityNum, &shader, &cubemapIndex, &postRender);

		if (lines)
		{
			if (entityNum == REFENTITYNUM_WORLD ||
				backEnd.refdef.entities[entityNum].e.reType != RT_LINE ||
				// blaster bolts are lines too, but wide: their whole square became solid
				!Q_stristr(shader->name, "saber"))
				continue;
		}
		else if (surfaceType == SF_ENTITY ? !R_SSRSaber(shader) :
			(surfaceType == SF_POLY ? !R_SSRMarkStage(shader) && !R_SSRSaber(shader) : shader->ssrReflectivity <= 0.0f))
		{
			continue;
		}

		if ( shader != oldShader || entityNum != oldEntityNum )
		{
			if ( oldShader != nullptr )
				RB_EndSurface();

			RB_BeginSurface(shader, 0, 0);
			oldShader = shader;
		}

		if ( entityNum != oldEntityNum )
		{
			RB_PrepareForEntity(entityNum, originalTime);
			oldEntityNum = entityNum;
		}

		rb_surfaceTable[surfaceType](drawSurf->surface);
	}

	if ( oldShader != nullptr )
		RB_EndSurface();
}

static void RB_SubmitRenderPass(
	Pass& renderPass,
	Allocator& allocator )
{
	uint32_t *drawOrder = ojkAllocArray<uint32_t>(
		allocator, renderPass.numDrawItems);

	uint32_t numDrawItems = renderPass.numDrawItems;
	for ( uint32_t i = 0; i < numDrawItems; ++i )
		drawOrder[i] = i;

	uint32_t *sortKeys = renderPass.sortKeys;
	std::sort(drawOrder, drawOrder + numDrawItems, [sortKeys]( uint32_t a, uint32_t b )
	{
		return sortKeys[a] < sortKeys[b];
	});

	RB_DrawItems(renderPass.numDrawItems, renderPass.drawItems, drawOrder);
}

/*
==================
RB_RenderDrawSurfList
==================
*/
static void RB_RenderDrawSurfList( drawSurf_t *drawSurfs, int numDrawSurfs )
{
	/*
	merging surfaces together that share the same shader (e.g. polys, patches)
	upload per frame data - but this might be the same between render passes?

	how about:
		tr.refdef.entities[]

		and .... entityCullInfo_t tr.refdef.entityCullInfo[]
		struct visibleEntity_t
		{
			uint32_t frustumMask; // bitfield of frustums which intersect
			EntityId entityId;
		};

		foreach ghoul2 model:
			transform bones

		foreach visibleEntity:
			upload per frame data

		for polygons:
			merge them, create new surface and upload data

		for patch meshes:
			merge them, create new surface and upload data


	each surface corresponds to something which has all of its gpu data uploaded
	*/

	int estimatedNumShaderStages = (backEnd.viewParms.flags & VPF_DEPTHSHADOW) ? 1 : 4;

	// Prepare memory for the current render pass
	void *allocMark = backEndData->perFrameMemory->Mark();
	assert(backEndData->currentPass == nullptr);
	backEndData->currentPass = RB_CreatePass(
		*backEndData->perFrameMemory, numDrawSurfs * estimatedNumShaderStages);

	// save original time for entity shader offsets
	float originalTime = backEnd.refdef.floatTime;
	FBO_t *fbo = glState.currentFBO;

	backEnd.currentEntity = &tr.worldEntity;
	backEnd.pc.c_surfaces += numDrawSurfs;

	if ( backEnd.ssrFill )
	{
		R_PushDebugGroup(AL_STAGE, "SSR fill");
		RB_SubmitDrawSurfsForSSR(drawSurfs, numDrawSurfs, originalTime);
	}
	else if ( backEnd.depthFill )
	{
		R_PushDebugGroup(AL_STAGE, "Depthpass");
		RB_SubmitDrawSurfsForDepthFill(drawSurfs, numDrawSurfs, originalTime);
	}
	else
	{
		R_PushDebugGroup(AL_STAGE, "Mainpass");
		RB_SubmitDrawSurfs(drawSurfs, numDrawSurfs, originalTime);

		// TODO: Find a better place to add the fog cap surface
		if (r_volumetricFog->integer 
			&& !(backEnd.viewParms.flags & VPF_DEPTHSHADOW)
			&& !(backEnd.refdef.rdflags & RDF_NOWORLDMODEL)
			&& !(backEnd.viewParms.isSkyPortal)
			&& tr.world->globalFog
			&& backEnd.framePostProcessed == qfalse
			)
		{
			RB_EndSurface();

			backEnd.currentEntity = &tr.worldEntity;
			RB_BeginSurface(tr.volumetricFogCapShader, tr.world->globalFogIndex, 0);
			vec3_t origin, left, up;
			vec4_t color;
			VectorCopy4(tr.world->globalFog->color, color);

			float depthToRenderTo = tr.world->globalFog->parms.depthForOpaque;

			const float ymax = depthToRenderTo * tanf(backEnd.viewParms.fovY * M_PI / 360.0f);
			const float xmax = depthToRenderTo * tanf(backEnd.viewParms.fovX * M_PI / 360.0f);

			VectorNormalize(backEnd.viewParms.ori.axis[0]);
			VectorNormalize(backEnd.viewParms.ori.axis[1]);
			VectorNormalize(backEnd.viewParms.ori.axis[2]);

			VectorScale(backEnd.viewParms.ori.axis[1], xmax, left);
			VectorScale(backEnd.viewParms.ori.axis[2], ymax, up);

			VectorMA(
				backEnd.viewParms.ori.origin,
				depthToRenderTo,
				backEnd.viewParms.ori.axis[0],
				origin);

			RB_AddQuadStamp(origin, left, up, colorWhite);
			RB_EndSurface();
		}
	}

	// Do the drawing and release memory
	RB_SubmitRenderPass(
		*backEndData->currentPass,
		*backEndData->perFrameMemory);

	backEndData->perFrameMemory->ResetTo(allocMark);
	backEndData->currentPass = nullptr;

	// Reset things to how they were
	backEnd.refdef.floatTime = originalTime;
	FBO_Bind(fbo);
	GL_SetModelviewMatrix(backEnd.viewParms.world.modelViewMatrix);

	if (backEnd.viewParms.viewParmType == VPT_PORTAL || backEnd.viewParms.viewParmType == VPT_SKYPORTAL)
		tr.portalRenderedThisFrame = qtrue;
}


/*
============================================================================

RENDER BACK END FUNCTIONS

============================================================================
*/

/*
================
RB_SetGL2D

================
*/
void	RB_SetGL2D (void) {
	matrix_t matrix;
	int width, height;

	if (backEnd.projection2D && backEnd.last2DFBO == glState.currentFBO)
		return;

	backEnd.projection2D = qtrue;
	backEnd.last2DFBO = glState.currentFBO;

	if (glState.currentFBO)
	{
		width = glState.currentFBO->width;
		height = glState.currentFBO->height;
	}
	else
	{
		width = glConfig.vidWidth;
		height = glConfig.vidHeight;
	}

	// set 2D virtual screen size
	GL_SetViewportAndScissor(0, 0, width, height);

	Matrix16Ortho(0, 640, 480, 0, 0, 1, matrix);
	GL_SetProjectionMatrix(matrix);
	Matrix16Identity(matrix);
	GL_SetModelviewMatrix(matrix);

	GL_State( GLS_DEPTHTEST_DISABLE |
			  GLS_SRCBLEND_SRC_ALPHA |
			  GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA );

	GL_Cull(CT_TWO_SIDED);

	// set time for 2D shaders
	backEnd.refdef.time = ri.Milliseconds();
	backEnd.refdef.floatTime = backEnd.refdef.time * 0.001f;

	// reset color scaling
	backEnd.refdef.colorScale = 1.0f;
}


/*
=============
RE_StretchRaw

FIXME: not exactly backend
Stretches a raw 32 bit power of 2 bitmap image over the given screen rectangle.
Used for cinematics.
=============
*/
void RE_StretchRaw (int x, int y, int w, int h, int cols, int rows, const byte *data, int client, qboolean dirty) {
	int			i, j;
	int			start, end;
	vec4_t quadVerts[4];
	vec2_t texCoords[4];

	if ( !tr.registered ) {
		return;
	}
	R_IssuePendingRenderCommands();

	if ( tess.numIndexes ) {
		RB_EndSurface();
	}

	// we definately want to sync every frame for the cinematics
	qglFinish();

	start = 0;
	if ( r_speeds->integer ) {
		start = ri.Milliseconds();
	}

	// make sure rows and cols are powers of 2
	for ( i = 0 ; ( 1 << i ) < cols ; i++ ) {
	}
	for ( j = 0 ; ( 1 << j ) < rows ; j++ ) {
	}
	if ( ( 1 << i ) != cols || ( 1 << j ) != rows) {
		ri.Error (ERR_DROP, "Draw_StretchRaw: size not a power of 2: %i by %i", cols, rows);
	}

	RE_UploadCinematic (cols, rows, data, client, dirty);

	if ( r_speeds->integer ) {
		end = ri.Milliseconds();
		ri.Printf( PRINT_ALL, "qglTexSubImage2D %i, %i: %i msec\n", cols, rows, end - start );
	}

	// FIXME: HUGE hack
	if (RB_Draw2DToScreen())
	{
		FBO_Bind(NULL);
	}
	else
	{
		FBO_Bind(tr.renderFbo);
	}

	RB_SetGL2D();

	VectorSet4(quadVerts[0], x,     y,     0.0f, 1.0f);
	VectorSet4(quadVerts[1], x + w, y,     0.0f, 1.0f);
	VectorSet4(quadVerts[2], x + w, y + h, 0.0f, 1.0f);
	VectorSet4(quadVerts[3], x,     y + h, 0.0f, 1.0f);

	VectorSet2(texCoords[0], 0.5f / cols,          0.5f / rows);
	VectorSet2(texCoords[1], (cols - 0.5f) / cols, 0.5f / rows);
	VectorSet2(texCoords[2], (cols - 0.5f) / cols, (rows - 0.5f) / rows);
	VectorSet2(texCoords[3], 0.5f / cols,          (rows - 0.5f) / rows);

	GLSL_BindProgram(&tr.textureColorShader[TEXCOLORDEF_USE_VERTICES]);

	GLSL_SetUniformMatrix4x4(&tr.textureColorShader[TEXCOLORDEF_USE_VERTICES], UNIFORM_MODELVIEWPROJECTIONMATRIX, glState.modelviewProjection);
	GLSL_SetUniformVec4(&tr.textureColorShader[TEXCOLORDEF_USE_VERTICES], UNIFORM_COLOR, colorWhite);

	RB_InstantQuad2(quadVerts, texCoords);
}

void RE_UploadCinematic (int cols, int rows, const byte *data, int client, qboolean dirty) {

	GL_Bind( tr.scratchImage[client] );

	// if the scratchImage isn't in the format we want, specify it as a new texture
	if ( cols != tr.scratchImage[client]->width || rows != tr.scratchImage[client]->height ) {
		tr.scratchImage[client]->width = tr.scratchImage[client]->uploadWidth = cols;
		tr.scratchImage[client]->height = tr.scratchImage[client]->uploadHeight = rows;
		qglTexImage2D( GL_TEXTURE_2D, 0, GL_RGB8, cols, rows, 0, GL_RGBA, GL_UNSIGNED_BYTE, data );
		qglTexParameterf( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
		qglTexParameterf( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
		qglTexParameterf( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
		qglTexParameterf( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
	} else {
		if (dirty) {
			// otherwise, just subimage upload it so that drivers can tell we are going to be changing
			// it and don't try and do a texture compression
			qglTexSubImage2D( GL_TEXTURE_2D, 0, 0, 0, cols, rows, GL_RGBA, GL_UNSIGNED_BYTE, data );
		}
	}
}


/*
=============
RB_SetColor

=============
*/
static const void	*RB_SetColor( const void *data ) {
	const setColorCommand_t	*cmd;

	cmd = (const setColorCommand_t *)data;

	backEnd.color2D[0] = cmd->color[0];
	backEnd.color2D[1] = cmd->color[1];
	backEnd.color2D[2] = cmd->color[2];
	backEnd.color2D[3] = cmd->color[3];

	return (const void *)(cmd + 1);
}

/*
=============
RB_StretchPic
=============
*/
static const void *RB_StretchPic ( const void *data ) {
	const stretchPicCommand_t	*cmd;
	shader_t *shader;

	cmd = (const stretchPicCommand_t *)data;

	// FIXME: HUGE hack
	if (RB_Draw2DToScreen())
	{
		FBO_Bind(NULL);
	}
	else
	{
		FBO_Bind(tr.renderFbo);
	}

	RB_SetGL2D();

	shader = cmd->shader;
	shader = (shader->remappedShader) ? shader->remappedShader : shader;
	if ( shader != tess.shader ) {
		if ( tess.numIndexes ) {
			RB_EndSurface();
		}
		backEnd.currentEntity = &backEnd.entity2D;
		RB_BeginSurface( shader, 0, 0 );
	}

	RB_CHECKOVERFLOW( 4, 6 );
	int numVerts = tess.numVertexes;
	int numIndexes = tess.numIndexes;

	tess.numVertexes += 4;
	tess.numIndexes += 6;

	tess.indexes[ numIndexes ] = numVerts + 3;
	tess.indexes[ numIndexes + 1 ] = numVerts + 0;
	tess.indexes[ numIndexes + 2 ] = numVerts + 2;
	tess.indexes[ numIndexes + 3 ] = numVerts + 2;
	tess.indexes[ numIndexes + 4 ] = numVerts + 0;
	tess.indexes[ numIndexes + 5 ] = numVerts + 1;

	VectorCopy4(backEnd.color2D, tess.vertexColors[ numVerts ]);
	VectorCopy4(backEnd.color2D, tess.vertexColors[ numVerts + 1 ]);
	VectorCopy4(backEnd.color2D, tess.vertexColors[ numVerts + 2 ]);
	VectorCopy4(backEnd.color2D, tess.vertexColors[ numVerts + 3 ]);

	tess.xyz[ numVerts ][0] = cmd->x;
	tess.xyz[ numVerts ][1] = cmd->y;
	tess.xyz[ numVerts ][2] = 0;

	tess.texCoords[ numVerts ][0][0] = cmd->s1;
	tess.texCoords[ numVerts ][0][1] = cmd->t1;

	tess.xyz[ numVerts + 1 ][0] = cmd->x + cmd->w;
	tess.xyz[ numVerts + 1 ][1] = cmd->y;
	tess.xyz[ numVerts + 1 ][2] = 0;

	tess.texCoords[ numVerts + 1 ][0][0] = cmd->s2;
	tess.texCoords[ numVerts + 1 ][0][1] = cmd->t1;

	tess.xyz[ numVerts + 2 ][0] = cmd->x + cmd->w;
	tess.xyz[ numVerts + 2 ][1] = cmd->y + cmd->h;
	tess.xyz[ numVerts + 2 ][2] = 0;

	tess.texCoords[ numVerts + 2 ][0][0] = cmd->s2;
	tess.texCoords[ numVerts + 2 ][0][1] = cmd->t2;

	tess.xyz[ numVerts + 3 ][0] = cmd->x;
	tess.xyz[ numVerts + 3 ][1] = cmd->y + cmd->h;
	tess.xyz[ numVerts + 3 ][2] = 0;

	tess.texCoords[ numVerts + 3 ][0][0] = cmd->s1;
	tess.texCoords[ numVerts + 3 ][0][1] = cmd->t2;

	return (const void *)(cmd + 1);
}

/*
=============
RB_DrawRotatePic
=============
*/
static const void *RB_RotatePic ( const void *data )
{
	const rotatePicCommand_t	*cmd;
	shader_t *shader;

	cmd = (const rotatePicCommand_t *)data;

	// FIXME: HUGE hack
	if (RB_Draw2DToScreen())
	{
		FBO_Bind(NULL);
	}
	else
	{
		FBO_Bind(tr.renderFbo);
	}

	RB_SetGL2D();

	shader = cmd->shader;
	shader = (shader->remappedShader) ? shader->remappedShader : shader;
	if ( shader != tess.shader ) {
		if ( tess.numIndexes ) {
			RB_EndSurface();
		}
		backEnd.currentEntity = &backEnd.entity2D;
		RB_BeginSurface( shader, 0, 0 );
	}

	RB_CHECKOVERFLOW( 4, 6 );
	int numVerts = tess.numVertexes;
	int numIndexes = tess.numIndexes;

	float angle = DEG2RAD( cmd->a );
	float s = sinf( angle );
	float c = cosf( angle );

	matrix3_t m = {
		{ c * cmd->ratio, s, 0.0f },
		{ -s * cmd->ratio, c, 0.0f },
		{ cmd->x + cmd->w, cmd->y, 1.0f }
	};

	tess.numVertexes += 4;
	tess.numIndexes += 6;

	tess.indexes[ numIndexes ] = numVerts + 3;
	tess.indexes[ numIndexes + 1 ] = numVerts + 0;
	tess.indexes[ numIndexes + 2 ] = numVerts + 2;
	tess.indexes[ numIndexes + 3 ] = numVerts + 2;
	tess.indexes[ numIndexes + 4 ] = numVerts + 0;
	tess.indexes[ numIndexes + 5 ] = numVerts + 1;

	VectorCopy4(backEnd.color2D, tess.vertexColors[ numVerts ]);
	VectorCopy4(backEnd.color2D, tess.vertexColors[ numVerts + 1]);
	VectorCopy4(backEnd.color2D, tess.vertexColors[ numVerts + 2]);
	VectorCopy4(backEnd.color2D, tess.vertexColors[ numVerts + 3 ]);

	tess.xyz[ numVerts ][0] = m[0][0] * (-cmd->w) + m[2][0];
	tess.xyz[ numVerts ][1] = m[0][1] * (-cmd->w) + m[2][1];
	tess.xyz[ numVerts ][2] = 0;

	tess.texCoords[ numVerts ][0][0] = cmd->s1;
	tess.texCoords[ numVerts ][0][1] = cmd->t1;

	tess.xyz[ numVerts + 1 ][0] = m[2][0];
	tess.xyz[ numVerts + 1 ][1] = m[2][1];
	tess.xyz[ numVerts + 1 ][2] = 0;

	tess.texCoords[ numVerts + 1 ][0][0] = cmd->s2;
	tess.texCoords[ numVerts + 1 ][0][1] = cmd->t1;

	tess.xyz[ numVerts + 2 ][0] = m[1][0] * (cmd->h) + m[2][0];
	tess.xyz[ numVerts + 2 ][1] = m[1][1] * (cmd->h) + m[2][1];
	tess.xyz[ numVerts + 2 ][2] = 0;

	tess.texCoords[ numVerts + 2 ][0][0] = cmd->s2;
	tess.texCoords[ numVerts + 2 ][0][1] = cmd->t2;

	tess.xyz[ numVerts + 3 ][0] = m[0][0] * (-cmd->w) + m[1][0] * (cmd->h) + m[2][0];
	tess.xyz[ numVerts + 3 ][1] = m[0][1] * (-cmd->w) + m[1][1] * (cmd->h) + m[2][1];
	tess.xyz[ numVerts + 3 ][2] = 0;

	tess.texCoords[ numVerts + 3 ][0][0] = cmd->s1;
	tess.texCoords[ numVerts + 3 ][0][1] = cmd->t2;

	return (const void *)(cmd + 1);
}

/*
=============
RB_DrawRotatePic2
=============
*/
static const void *RB_RotatePic2 ( const void *data )
{
	const rotatePicCommand_t	*cmd;
	shader_t *shader;

	cmd = (const rotatePicCommand_t *)data;

	// FIXME: HUGE hack
	if (RB_Draw2DToScreen())
	{
		FBO_Bind(NULL);
	}
	else
	{
		FBO_Bind(tr.renderFbo);
	}

	RB_SetGL2D();

	shader = cmd->shader;
	shader = (shader->remappedShader) ? shader->remappedShader : shader;
	if ( shader != tess.shader ) {
		if ( tess.numIndexes ) {
			RB_EndSurface();
		}
		backEnd.currentEntity = &backEnd.entity2D;
		RB_BeginSurface( shader, 0, 0 );
	}

	RB_CHECKOVERFLOW( 4, 6 );
	int numVerts = tess.numVertexes;
	int numIndexes = tess.numIndexes;

	float angle = DEG2RAD( cmd->a );
	float s = sinf( angle );
	float c = cosf( angle );

	matrix3_t m = {
		{ c * cmd->ratio, s, 0.0f },
		{ -s * cmd->ratio, c, 0.0f },
		{ cmd->x, cmd->y, 1.0f }
	};

	tess.numVertexes += 4;
	tess.numIndexes += 6;

	tess.indexes[ numIndexes ] = numVerts + 3;
	tess.indexes[ numIndexes + 1 ] = numVerts + 0;
	tess.indexes[ numIndexes + 2 ] = numVerts + 2;
	tess.indexes[ numIndexes + 3 ] = numVerts + 2;
	tess.indexes[ numIndexes + 4 ] = numVerts + 0;
	tess.indexes[ numIndexes + 5 ] = numVerts + 1;

	VectorCopy4(backEnd.color2D, tess.vertexColors[ numVerts ]);
	VectorCopy4(backEnd.color2D, tess.vertexColors[ numVerts + 1]);
	VectorCopy4(backEnd.color2D, tess.vertexColors[ numVerts + 2]);
	VectorCopy4(backEnd.color2D, tess.vertexColors[ numVerts + 3 ]);

	tess.xyz[ numVerts ][0] = m[0][0] * (-cmd->w * 0.5f) + m[1][0] * (-cmd->h * 0.5f) + m[2][0];
	tess.xyz[ numVerts ][1] = m[0][1] * (-cmd->w * 0.5f) + m[1][1] * (-cmd->h * 0.5f) + m[2][1];
	tess.xyz[ numVerts ][2] = 0;

	tess.texCoords[ numVerts ][0][0] = cmd->s1;
	tess.texCoords[ numVerts ][0][1] = cmd->t1;

	tess.xyz[ numVerts + 1 ][0] = m[0][0] * (cmd->w * 0.5f) + m[1][0] * (-cmd->h * 0.5f) + m[2][0];
	tess.xyz[ numVerts + 1 ][1] = m[0][1] * (cmd->w * 0.5f) + m[1][1] * (-cmd->h * 0.5f) + m[2][1];
	tess.xyz[ numVerts + 1 ][2] = 0;

	tess.texCoords[ numVerts + 1 ][0][0] = cmd->s2;
	tess.texCoords[ numVerts + 1 ][0][1] = cmd->t1;

	tess.xyz[ numVerts + 2 ][0] = m[0][0] * (cmd->w * 0.5f) + m[1][0] * (cmd->h * 0.5f) + m[2][0];
	tess.xyz[ numVerts + 2 ][1] = m[0][1] * (cmd->w * 0.5f) + m[1][1] * (cmd->h * 0.5f) + m[2][1];
	tess.xyz[ numVerts + 2 ][2] = 0;

	tess.texCoords[ numVerts + 2 ][0][0] = cmd->s2;
	tess.texCoords[ numVerts + 2 ][0][1] = cmd->t2;

	tess.xyz[ numVerts + 3 ][0] = m[0][0] * (-cmd->w * 0.5f) + m[1][0] * (cmd->h * 0.5f) + m[2][0];
	tess.xyz[ numVerts + 3 ][1] = m[0][1] * (-cmd->w * 0.5f) + m[1][1] * (cmd->h * 0.5f) + m[2][1];
	tess.xyz[ numVerts + 3 ][2] = 0;

	tess.texCoords[ numVerts + 3 ][0][0] = cmd->s1;
	tess.texCoords[ numVerts + 3 ][0][1] = cmd->t2;

	return (const void *)(cmd + 1);
}

#ifdef REND2_SP
/*
=============
RB_ScissorPic
=============
*/
const void *RB_Scissor(const void *data)
{
	const scissorCommand_t	*cmd;

	cmd = (const scissorCommand_t *)data;

	if (!backEnd.projection2D)
	{
		RB_SetGL2D();
	}

	if (cmd->x >= 0)
	{
		qglScissor(cmd->x, (glConfig.vidHeight - cmd->y - cmd->h), cmd->w, cmd->h);
	}
	else
	{
		qglScissor(0, 0, glConfig.vidWidth, glConfig.vidHeight);
	}

	return (const void *)(cmd + 1);
}
#endif

/*
=============
RB_PrefilterEnvMap
=============
*/

static const void *RB_PrefilterEnvMap(const void *data) {

	const convolveCubemapCommand_t *cmd = (const convolveCubemapCommand_t *)data;

	// finish any 2D drawing if needed
	if (tess.numIndexes)
		RB_EndSurface();

	RB_SetGL2D();

	qglBindTexture(GL_TEXTURE_CUBE_MAP, tr.renderCubeImage->texnum);
	qglGenerateMipmap(GL_TEXTURE_CUBE_MAP);
	qglBindTexture(GL_TEXTURE_CUBE_MAP, 0);

	if (!cmd->cubemap->image)
	{
		GLenum cubemapFormat = GL_RGBA8;
		if (r_hdr->integer)
		{
			cubemapFormat = GL_RGBA16F;
		}
		// FIX ME: Only allocate needed mip level!
		cmd->cubemap->image = R_CreateImage(
			va("*cubeMap%d", cmd->cubemapId),
			NULL,
			CUBE_MAP_SIZE,
			CUBE_MAP_SIZE,
			IMGTYPE_COLORALPHA,
			IMGFLAG_NO_COMPRESSION |
			IMGFLAG_CLAMPTOEDGE |
			IMGFLAG_MIPMAP |
			IMGFLAG_CUBEMAP,
			cubemapFormat);
	}
	assert(cmd->cubemap->image);

	if (!r_cubeMapping->integer)
	{
		// only for the water: no need for a filter per roughness, mip maps are blurred enough
		qglEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
		GL_SelectTexture(0);
		for (int i = 0; i < 6; i++)
		{
			FBO_Bind(tr.renderCubeFbo[i]);
			qglBindTexture(GL_TEXTURE_CUBE_MAP, cmd->cubemap->image->texnum);
			qglCopyTexSubImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, 0, 0, 0, 0,
				CUBE_MAP_SIZE, CUBE_MAP_SIZE);
		}
		qglGenerateMipmap(GL_TEXTURE_CUBE_MAP);
		qglBindTexture(GL_TEXTURE_CUBE_MAP, 0);
		return (const void *)(cmd + 1);
	}

	int width = cmd->cubemap->image->width;
	int height = cmd->cubemap->image->height;
	float roughnessMips = (float)CUBE_MAP_ROUGHNESS_MIPS;

	GL_State(GLS_DEPTHTEST_DISABLE);
	GL_Cull(CT_TWO_SIDED);

	vec3_t directLight, ambientLight, direction;
	R_LightForPoint(cmd->cubemap->origin, ambientLight, directLight, direction);
	VectorScale(directLight, 1.0f / 255.0f / r_directedScale->value, directLight);
	VectorScale(ambientLight, 1.0f / 255.0f / r_ambientScale->value, ambientLight);
	const vec3_t lumaVec = { 0.2126f, 0.7152f, 0.0722f };
	float maxLuma = MAX(0.0001f, MAX(DotProduct(directLight, lumaVec), DotProduct(ambientLight, lumaVec)));

	for (int level = 0; level <= CUBE_MAP_ROUGHNESS_MIPS; level++)
	{
		FBO_Bind(tr.filterCubeFbo);
		qglFramebufferTexture(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, cmd->cubemap->image->texnum, level);
		GL_BindToTMU(tr.renderCubeImage, TB_CUBEMAP);
		GLSL_BindProgram(&tr.prefilterEnvMapShader);

		GL_SetViewportAndScissor(0, 0, width, height);

		vec4_t viewInfo;
		VectorSet4(viewInfo, maxLuma, level, roughnessMips, level / roughnessMips);
		GLSL_SetUniformVec4(&tr.prefilterEnvMapShader, UNIFORM_VIEWINFO, viewInfo);
		RB_InstantTriangle();
		width = width / 2;
		height = height / 2;
	}

	return (const void *)(cmd + 1);
}


static void RB_RenderSSAO()
{
	const float zmax = backEnd.viewParms.zFar;
	const float zmin = r_znear->value;
	const vec4_t viewInfo = { zmax / zmin, zmax, 0.0f, 0.0f };

	FBO_Bind(tr.quarterFbo[0]);

	GL_SetViewportAndScissor(0, 0, tr.quarterFbo[0]->width, tr.quarterFbo[0]->height);

	GL_State( GLS_DEPTHTEST_DISABLE );

	GLSL_BindProgram(&tr.ssaoShader);

	GL_BindToTMU(tr.hdrDepthImage, TB_COLORMAP);
	GLSL_SetUniformVec4(&tr.ssaoShader, UNIFORM_VIEWINFO, viewInfo);

	RB_InstantTriangle();

	FBO_Bind(tr.quarterFbo[1]);

	GL_SetViewportAndScissor(0, 0, tr.quarterFbo[1]->width, tr.quarterFbo[1]->height);

	GLSL_BindProgram(&tr.depthBlurShader[0]);

	GL_BindToTMU(tr.quarterImage[0],  TB_COLORMAP);
	GL_BindToTMU(tr.hdrDepthImage, TB_LIGHTMAP);
	GLSL_SetUniformVec4(&tr.depthBlurShader[0], UNIFORM_VIEWINFO, viewInfo);

	RB_InstantTriangle();

	FBO_Bind(tr.screenSsaoFbo);

	GL_SetViewportAndScissor(0, 0, tr.screenSsaoFbo->width, tr.screenSsaoFbo->height);

	GLSL_BindProgram(&tr.depthBlurShader[1]);

	GL_BindToTMU(tr.quarterImage[1],  TB_COLORMAP);
	GL_BindToTMU(tr.hdrDepthImage, TB_LIGHTMAP);
	GLSL_SetUniformVec4(&tr.depthBlurShader[1], UNIFORM_VIEWINFO, viewInfo);

	RB_InstantTriangle();
}

/*
=============
RB_HalveDepth

Half resolution copy of the scene depth. Takes every other pixel as it is: a mix of
near and far would be a surface that is not there.
=============
*/
static void RB_HalveDepth()
{
	FBO_Bind(tr.ssrDepthFbo);
	GL_SetViewportAndScissor(0, 0, tr.ssrDepthFbo->width, tr.ssrDepthFbo->height);
	GL_DepthRange(0.0f, 1.0f);
	GL_State(GLS_DEPTHTEST_DISABLE);
	GL_Cull(CT_TWO_SIDED);
	GLSL_BindProgram(&tr.gtaoShader[3]);
	GL_BindToTMU(tr.renderDepthImage, 2);
	// every other pixel, or all of them when an effect runs at more than half resolution
	const vec4_t parms = { tr.ssrDepthPercent == 100 ? 1.0f : 2.0f, 0.0f, 0.0f, 0.0f };
	GLSL_SetUniformVec4(&tr.gtaoShader[3], UNIFORM_COLOR, parms);
	RB_InstantTriangle();
}

// The effects that read the finished picture need all of it, and only make sense in the main view
static bool RB_CanUseScene()
{
	return tr.renderFbo && !tr.msaaResolveFbo &&
		!backEnd.framePostProcessed &&
		glState.currentFBO == tr.renderFbo &&
		backEnd.viewParms.viewParmType == VPT_MAIN &&
		!backEnd.viewParms.isSkyPortal &&
		!(backEnd.viewParms.flags & VPF_DEPTHSHADOW) &&
		!(backEnd.refdef.rdflags & RDF_NOWORLDMODEL);
}

// Where the view is in the frame buffer, it can be smaller (odd window sizes, cg_viewsize)
static void RB_GetViewToTexture(vec4_t viewToTexture)
{
	const float width = tr.renderFbo->width;
	const float height = tr.renderFbo->height;
	VectorSet4(viewToTexture,
		backEnd.viewParms.viewportWidth / width,
		backEnd.viewParms.viewportHeight / height,
		backEnd.viewParms.viewportX / width,
		backEnd.viewParms.viewportY / height);
}

static void RB_BindCameraBlock()
{
	const gpuFrame_t *frame = backEndData->currentFrame;
	RB_BindUniformBlock(
		frame->ubo[frame->currentScene],
		UNIFORM_BLOCK_CAMERA,
		tr.cameraUboOffsets[backEnd.viewParms.currentViewParm]);
}

// Fog that covers the whole map: colour and density, as fogpass.glsl uses them. The effects are
// drawn over the finished scene and have to get weaker with it. Zero without such fog.
static void RB_GetGlobalFog(vec4_t fogInfo)
{
	VectorSet4(fogInfo, 0.0f, 0.0f, 0.0f, 0.0f);
	if (!tr.world || !tr.world->globalFog || !r_drawfog->integer || r_volumetricFog->integer)
		return;
	const fog_t *fog = tr.world->globalFog;
	VectorCopy(fog->color, fogInfo);
	fogInfo[3] = sqrtf(-logf(1.0f / 255.0f)) / fog->parms.depthForOpaque;
}

/*
=================
RB_RenderGTAO

Ambient occlusion from the finished depth buffer. The old r_ssao only darkens the
ambient part of lightall surfaces a few units around edges, which hardly shows, so
it now runs only for its debug view (r_ssao 2).
=================
*/
static bool RB_RenderGTAO()
{
	if (!r_ao->integer || !RB_CanUseScene())
		return false;

	const vec4_t parms = {
		Q_max(r_aoStrength->value, 0.0f), Q_max(r_aoRadius->value, 1.0f), 0.0f, 0.0f };
	const gpuFrame_t *frame = backEndData->currentFrame;
	const float fboWidth = tr.renderFbo->width;
	const float fboHeight = tr.renderFbo->height;
	const vec4_t viewToTexture = {
		backEnd.viewParms.viewportWidth / fboWidth,
		backEnd.viewParms.viewportHeight / fboHeight,
		backEnd.viewParms.viewportX / fboWidth,
		backEnd.viewParms.viewportY / fboHeight
	};

	vec4_t fogInfo;
	RB_GetGlobalFog(fogInfo);

	// See PixelToSlot in ssr.glsl, here there are no mirrors. The half width needs whole pixels
	const int width = tr.gtaoFbo[0]->width;
	const bool half = r_taa->integer && r_smaa->integer != 2 && tr.aoPercent >= 50 && !(width & 1);
	const vec4_t halfInfo = { half ? 1.0f : 0.0f, (float)(backEndData->realFrameNumber & 1), (float)width, 0.0f };

	RB_HalveDepth();
	GL_DepthRange(0.0f, 1.0f);
	RB_BindUniformBlock(
		frame->ubo[frame->currentScene],
		UNIFORM_BLOCK_CAMERA,
		tr.cameraUboOffsets[backEnd.viewParms.currentViewParm]);

	for (int i = 0; i < 2; i++)
	{
		FBO_Bind(tr.gtaoFbo[i]);
		GL_SetViewportAndScissor(0, 0, half && i == 0 ? width / 2 : width, tr.gtaoFbo[i]->height);
		GL_State(GLS_DEPTHTEST_DISABLE);
		GL_Cull(CT_TWO_SIDED);
		GLSL_BindProgram(&tr.gtaoShader[i]);
		GL_BindToTMU(i == 0 ? tr.whiteImage : tr.gtaoImage[0], 0);
		GL_BindToTMU(i == 1 ? tr.renderImage : tr.whiteImage, 1);
		GL_BindToTMU(tr.ssrDepthImage, 2);
		GLSL_SetUniformVec4(&tr.gtaoShader[i], UNIFORM_COLOR, parms);
		GLSL_SetUniformVec4(&tr.gtaoShader[i], UNIFORM_NORMALSCALE, viewToTexture);
		GLSL_SetUniformVec4(&tr.gtaoShader[i], UNIFORM_SPECULARSCALE, halfInfo);
		GLSL_SetUniformVec4(&tr.gtaoShader[i], UNIFORM_FOGCOLORMASK, fogInfo);
		RB_InstantTriangle();
	}
	FBO_Bind(tr.renderFbo);

	return true;
}

/*
=================
RB_RenderSSR

Screen space reflections on water and smooth floors. Everything here works on
the finished main view, before bloom, anti-aliasing and tone mapping.
=================
*/
// Picks the closest of the cube maps from first to last (not included) and fades over when it
// changes. Returns how far the fade is.
static float RB_UpdateCubemap( cubemapFade_t *fade, int first, int last, bool sameRoom )
{
	const int fadeTime = 700;
	const int now = backEnd.refdef.time;
	const float *eye = backEnd.viewParms.ori.origin;

	auto distanceTo = [&](int index) -> float
	{
		const cubemap_t *cubemap = &tr.cubemaps[index - 1];
		if (!cubemap->image)
			return 1e9f;
		// one in another room would show the wrong walls
		if (R_inPVS(eye, cubemap->origin, NULL))
			return Distance(eye, cubemap->origin);
		return sameRoom ? 1e9f : Distance(eye, cubemap->origin) + 1e6f;
	};

	const int elapsed = now - fade->time;
	if (elapsed >= 0 && elapsed < fadeTime)
		return elapsed / (float)fadeTime;

	int best = 0;
	float bestDistance = 1e8f;
	for (int i = first + 1; i <= last; i++)
	{
		const float distance = distanceTo(i);
		if (distance < bestDistance)
		{
			bestDistance = distance;
			best = i;
		}
	}
	if (best == fade->current || (!best && !sameRoom))
		return 1.0f;
	// not back and forth halfway between two
	if (best && fade->current && bestDistance >= distanceTo(fade->current) * 0.85f)
		return 1.0f;

	// water shows its first one at once, a room without any has nothing to fade from
	fade->old = fade->current || sameRoom ? fade->current : best;
	fade->current = best;
	fade->time = now;
	return 0.0f;
}

// Binds both cube maps of a fade and writes their origin and weight to info. Without a cube map
// the weight is 0, and the shader decides what to show.
static void RB_BindCubemapFade( const cubemapFade_t *fade, float progress, int tmu, vec4_t info[2] )
{
	const int index[2] = { fade->current, fade->old };
	for (int i = 0; i < 2; i++)
	{
		VectorSet4(info[i], 0.0f, 0.0f, 0.0f, 0.0f);
		if (!index[i])
			continue;
		const cubemap_t *cubemap = &tr.cubemaps[index[i] - 1];
		VectorCopy(cubemap->origin, info[i]);
		info[i][3] = i == 0 ? progress : 1.0f - progress;
		GL_BindToTMU(cubemap->image, tmu + i);
	}
}

static bool RB_SSRWanted( drawSurf_t *drawSurfs, int numDrawSurfs )
{
	if (!r_ssr->integer || !RB_CanUseScene())
		return false;

	for (int i = 0; i < numDrawSurfs; i++)
	{
		shader_t *shader;
		int entityNum, cubemapIndex, postRender;
		R_DecomposeSort(drawSurfs[i].sort, &entityNum, &shader, &cubemapIndex, &postRender);
		if (shader->ssrReflectivity > 0.0f)
			return true;
	}
	return false;
}

// With temporal anti-aliasing matte surfaces trace every other pixel in turn, see PixelToSlot
// in ssr.glsl. At a low resolution that would show.
static void RB_GetSSRHalf( vec4_t half )
{
	const int width = tr.ssrImage[0]->width;
	const bool on = r_taa->integer && r_smaa->integer != 2 && tr.ssrPercent >= 50 && !(width & 1);
	VectorSet4(half, on ? 1.0f : 0.0f, (float)(backEndData->realFrameNumber & 1), (float)(width / 2), 0.0f);
}

// Fills blades with what ssr.glsl needs to draw the reflections of saber blades, three vectors for
// each: base and core radius, tip and glow radius, colour. Positions are relative to the camera.
// Returns how many there are, the closest ones if there are too many.
static int RB_GetSaberBlades( vec4_t *blades )
{
	const trRefEntity_t *found[MAX_SSR_SABERS];
	float distances[MAX_SSR_SABERS];
	int count = 0;

	for (int i = 0; i < backEnd.refdef.num_entities; i++)
	{
		const trRefEntity_t *ent = &backEnd.refdef.entities[i];
		if (ent->e.reType != RT_LINE || !(ent->e.renderfx & RF_SABER_BLADE) || (ent->e.renderfx & RF_THIRD_PERSON))
			continue;

		const float distance = DistanceSquared(ent->e.origin, backEnd.viewParms.ori.origin);
		int at = count;
		while (at > 0 && distances[at - 1] > distance)
			at--;
		if (at == MAX_SSR_SABERS)
			continue;
		if (count < MAX_SSR_SABERS)
			count++;
		for (int j = count - 1; j > at; j--)
		{
			found[j] = found[j - 1];
			distances[j] = distances[j - 1];
		}
		found[at] = ent;
		distances[at] = distance;
	}

	for (int i = 0; i < count; i++)
	{
		const refEntity_t *e = &found[i]->e;
		vec4_t *blade = blades + i * 3;
		VectorSubtract(e->oldorigin, backEnd.viewParms.ori.origin, blade[0]);
		blade[0][3] = e->radius;
		VectorSubtract(e->origin, backEnd.viewParms.ori.origin, blade[1]);
		blade[1][3] = e->axis[1][0];
		VectorCopy(e->axis[0], blade[2]);
		blade[2][3] = 0.0f;
	}
	return count;
}

// depthCopied: RB_RenderGTAO has already filled tr.ssrDepthFbo
static bool RB_RenderSSR( drawSurf_t *drawSurfs, int numDrawSurfs, bool depthCopied )
{
	if (!RB_SSRWanted(drawSurfs, numDrawSurfs))
		return false;

	// which pixels reflect, and how
	FBO_Bind(tr.ssrMaskFbo);
	SetViewportAndScissor();
	// Clearing obeys the colour mask. The last thing drawn may have one (taspir2 has such
	// dust), then the reflections of all the places seen before piled up on the screen.
	GL_State(GLS_DEFAULT);
	const vec4_t noReflection = { 0.0f, 0.0f, 0.0f, -1.0f };
	qglClearBufferfv(GL_COLOR, 0, noReflection);
	const vec4_t noMaterial = { 0.0f, 0.0f, 0.0f, 0.0f };
	qglClearBufferfv(GL_COLOR, 1, noMaterial);
	backEnd.ssrFill = SSRFILL_MASK;
	RB_RenderDrawSurfList(drawSurfs, numDrawSurfs);

	// half resolution scene depth plus saber blades, which never write depth themselves. With
	// r_ssrSabers the rays go through the blades and SSR_APPLY draws them
	if (!depthCopied)
		RB_HalveDepth();
	if (!r_ssrSabers->integer)
	{
		FBO_Bind(tr.ssrDepthFbo);
		const int depthStep = tr.ssrDepthPercent == 100 ? 1 : 2;
		GL_SetViewportAndScissor(
			backEnd.viewParms.viewportX / depthStep, backEnd.viewParms.viewportY / depthStep,
			backEnd.viewParms.viewportWidth / depthStep, backEnd.viewParms.viewportHeight / depthStep);
		qglBlendEquation(GL_MIN);
		backEnd.ssrFill = SSRFILL_LINES;
		RB_RenderDrawSurfList(drawSurfs, numDrawSurfs);
		qglBlendEquation(GL_FUNC_ADD);
	}
	backEnd.ssrFill = SSRFILL_NONE;

	const vec4_t parms = { r_ssrStrength->value, 0.0f, (float)r_ssrDebug->integer, Com_Clamp(0.0f, 1.0f, r_ssrMaterial->value) };
	const gpuFrame_t *frame = backEndData->currentFrame;
	const float fboWidth = tr.renderFbo->width;
	const float fboHeight = tr.renderFbo->height;
	// the small targets cover just the view, the others the whole frame
	const vec4_t viewToTexture = {
		backEnd.viewParms.viewportWidth / fboWidth,
		backEnd.viewParms.viewportHeight / fboHeight,
		backEnd.viewParms.viewportX / fboWidth,
		backEnd.viewParms.viewportY / fboHeight
	};

	// trace and blur at r_ssrScale resolution
	RB_BindUniformBlock(
		frame->ubo[frame->currentScene],
		UNIFORM_BLOCK_CAMERA,
		tr.cameraUboOffsets[backEnd.viewParms.currentViewParm]);

	vec4_t half;
	vec4_t waterInfo[2], roomInfo[2];
	// the ones placed right above water, if the map has any
	const bool ownWater = tr.firstWaterCubemap < tr.numCubemaps;
	const float waterFade = RB_UpdateCubemap(&tr.waterCubemap, ownWater ? tr.firstWaterCubemap : 0, tr.numCubemaps, false);
	RB_BindCubemapFade(&tr.waterCubemap, waterFade, 3, waterInfo);
	const float roomFade = RB_UpdateCubemap(&tr.roomCubemap, 0, tr.firstWaterCubemap, true);
	RB_BindCubemapFade(&tr.roomCubemap, roomFade, 7, roomInfo);
	GL_BindToTMU(tr.ssrSceneImage, 5);
	GL_BindToTMU(tr.ssrMaterialImage, 6);
	GLSL_BindProgram(&tr.ssrShader[0]);
	GLSL_SetUniformVec4(&tr.ssrShader[0], UNIFORM_CUBEMAPINFO, waterInfo[0]);
	GLSL_SetUniformVec4(&tr.ssrShader[0], UNIFORM_CUBEMAPOLDINFO, waterInfo[1]);
	GLSL_SetUniformVec4(&tr.ssrShader[0], UNIFORM_ROOMMAPINFO, roomInfo[0]);
	GLSL_SetUniformVec4(&tr.ssrShader[0], UNIFORM_ROOMMAPOLDINFO, roomInfo[1]);

	RB_GetSSRHalf(half);
	// with r_cubeMapping the surfaces have the room in them already
	half[3] = r_cubeMapping->integer ? 0.0f : r_cubeMapStrength->value;
	for (int i = 0; i < 2; i++)
	{
		FBO_Bind(tr.ssrFbo[i]);
		GL_SetViewportAndScissor(0, 0, tr.ssrFbo[i]->width, tr.ssrFbo[i]->height);
		GL_DepthRange(0.0f, 1.0f);
		GL_State(GLS_DEPTHTEST_DISABLE);
		GL_Cull(CT_TWO_SIDED);
		GLSL_BindProgram(&tr.ssrShader[i]);
		GL_BindToTMU(i == 0 ? tr.renderImage : tr.ssrImage[0], 0);
		GL_BindToTMU(tr.ssrMaskImage, 1);
		GL_BindToTMU(i == 0 ? tr.ssrDepthImage : tr.ssrInfoImage, 2);
		GLSL_SetUniformVec4(&tr.ssrShader[i], UNIFORM_COLOR, parms);
		GLSL_SetUniformVec4(&tr.ssrShader[i], UNIFORM_NORMALSCALE, viewToTexture);
		GLSL_SetUniformVec4(&tr.ssrShader[i], UNIFORM_SPECULARSCALE, half);
		RB_InstantTriangle();
	}
	FBO_Bind(tr.renderFbo);

	return true;
}

/*
=============
RB_ApplyScreenSpaceEffects

Blends the results of RB_RenderGTAO and RB_RenderSSR over the scene, into the colour
buffer alone: on tile based GPUs all that is attached has to be loaded and stored.
waterScene: tr.ssrWaterSceneImage belongs to this view, see RB_RenderSeeThrough.
smokeCover: see RB_StartSmokeCover
=============
*/
static void RB_ApplyScreenSpaceEffects( bool ao, bool ssr, bool waterScene, bool smokeCover )
{
	if (!ao && !ssr)
		return;

	const gpuFrame_t *frame = backEndData->currentFrame;
	const float fboWidth = tr.renderFbo->width;
	const float fboHeight = tr.renderFbo->height;
	const vec4_t viewToTexture = {
		backEnd.viewParms.viewportWidth / fboWidth,
		backEnd.viewParms.viewportHeight / fboHeight,
		backEnd.viewParms.viewportX / fboWidth,
		backEnd.viewParms.viewportY / fboHeight
	};

	FBO_Bind(tr.sceneColorFbo);
	SetViewportAndScissor();
	GL_DepthRange(0.0f, 1.0f);
	GL_Cull(CT_TWO_SIDED);
	RB_BindUniformBlock(
		frame->ubo[frame->currentScene],
		UNIFORM_BLOCK_CAMERA,
		tr.cameraUboOffsets[backEnd.viewParms.currentViewParm]);

	if (ao)
	{
		GL_State(GLS_DEPTHTEST_DISABLE | (r_ao->integer == 2 ?
			0 : (GLS_SRCBLEND_DST_COLOR | GLS_DSTBLEND_ZERO)));
		GLSL_BindProgram(&tr.gtaoShader[2]);
		GL_BindToTMU(tr.gtaoImage[1], 0);
		GL_BindToTMU(tr.whiteImage, 1);
		GL_BindToTMU(tr.renderDepthImage, 2);
		GLSL_SetUniformVec4(&tr.gtaoShader[2], UNIFORM_NORMALSCALE, viewToTexture);
		RB_InstantTriangle();
	}

	if (ssr)
	{
		if (waterScene || smokeCover)
		{
			// the shader can't read what it draws to
			FBO_FastBlit(tr.sceneColorFbo, NULL, tr.ssrWaterCopyFbo, NULL, GL_COLOR_BUFFER_BIT, GL_NEAREST);
			FBO_Bind(tr.sceneColorFbo);
			SetViewportAndScissor();
			GL_BindToTMU(tr.ssrWaterSceneImage, 7);
			GL_BindToTMU(tr.ssrWaterCopyImage, 8);
		}
		// SSR_APPLY uses negative values where it can, and only an HDR target can hold them
		const vec4_t parms = { r_ssrStrength->value,
			(tr.renderImage->internalFormat == GL_RGBA16F ? 1.0f : 0.0f) + (waterScene ? 2.0f : 0.0f) + (smokeCover ? 4.0f : 0.0f), (float)r_ssrDebug->integer, Com_Clamp(0.0f, 1.0f, r_ssrMaterial->value) };
		GL_BindToTMU(tr.ssrSceneImage, 5);
		GL_BindToTMU(tr.ssrMaterialImage, 6);
		GL_State(GLS_DEPTHTEST_DISABLE | GLS_SRCBLEND_ONE | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA);
		GLSL_BindProgram(&tr.ssrShader[2]);
		GL_BindToTMU(tr.ssrImage[1], 0);
		GL_BindToTMU(tr.ssrMaskImage, 1);
		GL_BindToTMU(tr.ssrInfoImage, 2);
		GLSL_SetUniformVec4(&tr.ssrShader[2], UNIFORM_COLOR, parms);
		GLSL_SetUniformVec4(&tr.ssrShader[2], UNIFORM_NORMALSCALE, viewToTexture);
		vec4_t half;
		RB_GetSSRHalf(half);
		GLSL_SetUniformVec4(&tr.ssrShader[2], UNIFORM_SPECULARSCALE, half);
		vec4_t fogInfo;
		RB_GetGlobalFog(fogInfo);
		GLSL_SetUniformVec4(&tr.ssrShader[2], UNIFORM_FOGCOLORMASK, fogInfo);

		vec4_t blades[MAX_SSR_SABERS * 3];
		const int numBlades = r_ssrSabers->integer ? RB_GetSaberBlades(blades) : 0;
		const vec4_t saberInfo = { (float)numBlades, Com_Clamp(0.0f, 3.0f, r_ssrSaberBlur->value), 0.0f, 0.0f };
		GLSL_SetUniformVec4(&tr.ssrShader[2], UNIFORM_SABERINFO, saberInfo);
		if (numBlades)
		{
			GLSL_SetUniformVec4N(&tr.ssrShader[2], UNIFORM_SABERBLADES, blades[0], numBlades * 3);
			GL_BindToTMU(tr.ssrDepthImage, 3);
		}
		RB_InstantTriangle();
	}

	FBO_Bind(tr.renderFbo);
	SetViewportAndScissor();
}

static void RB_LightPass( FBO_t *fbo, lightProgram_t program, image_t *image, const vec4_t parms )
{
	vec4_t viewToTexture;
	RB_GetViewToTexture(viewToTexture);

	FBO_Bind(fbo);
	GL_SetViewportAndScissor(0, 0, fbo->width, fbo->height);
	GL_DepthRange(0.0f, 1.0f);
	GL_State(GLS_DEPTHTEST_DISABLE);
	GL_Cull(CT_TWO_SIDED);
	GLSL_BindProgram(&tr.lightShader[program]);
	GL_BindToTMU(image, 0);
	GLSL_SetUniformVec4(&tr.lightShader[program], UNIFORM_COLOR, parms);
	GLSL_SetUniformVec4(&tr.lightShader[program], UNIFORM_NORMALSCALE, viewToTexture);
	RB_InstantTriangle();
}

// Evens out the noise of what is in lightFbo[0] and adds it to the scene
static void RB_ApplyLight( lightProgram_t program, int spread, float strength )
{
	const vec4_t none = { 0.0f, 0.0f, 0.0f, 0.0f };
	RB_LightPass(tr.lightFbo[1], LIGHT_BLUR, tr.lightImage[0], none);
	int source = 1;
	for (int i = 0; i < spread; i++)
	{
		const vec4_t parms = { 0.0f, (float)(2 << i), 0.0f, 0.0f };
		RB_LightPass(tr.lightFbo[source ^ 1], LIGHT_SPREAD, tr.lightImage[source], parms);
		source ^= 1;
	}

	vec4_t viewToTexture, fogInfo;
	RB_GetViewToTexture(viewToTexture);
	RB_GetGlobalFog(fogInfo);
	const vec4_t parms = { strength, 0.0f, 0.0f, 0.0f };

	FBO_Bind(tr.sceneColorFbo);
	SetViewportAndScissor();
	GL_State(GLS_DEPTHTEST_DISABLE | GLS_SRCBLEND_ONE | GLS_DSTBLEND_ONE);
	GLSL_BindProgram(&tr.lightShader[program]);
	GL_BindToTMU(tr.lightImage[source], 0);
	GL_BindToTMU(tr.ssrSceneImage, 1);
	GL_BindToTMU(tr.renderDepthImage, 2);
	GLSL_SetUniformVec4(&tr.lightShader[program], UNIFORM_COLOR, parms);
	GLSL_SetUniformVec4(&tr.lightShader[program], UNIFORM_NORMALSCALE, viewToTexture);
	GLSL_SetUniformVec4(&tr.lightShader[program], UNIFORM_FOGCOLORMASK, fogInfo);
	RB_InstantTriangle();

	FBO_Bind(tr.renderFbo);
	SetViewportAndScissor();
}

// With temporal anti-aliasing the noise changes, so the frames together have less of it
static float RB_LightNoise()
{
	return r_taa->integer ? (backEndData->realFrameNumber & 7) * 0.618034f : 0.0f;
}

/*
=================
RB_RenderBouncedLight

What light the surfaces on the screen throw on each other. Belongs to the solid world,
before smoke and flashes. Returns false if there is none.
=================
*/
static bool RB_RenderBouncedLight( bool depthCopied )
{
	if (r_gi->value <= 0.0f || !RB_CanUseScene())
		return false;

	if (!depthCopied)
		RB_HalveDepth();
	RB_BindCameraBlock();
	GL_Cull(CT_TWO_SIDED);
	RB_BloomDownscale(tr.renderImage, tr.lightSourceFbo);

	// temporal anti-aliasing joins several frames, each traced in other directions
	const vec4_t parms = { 1.0f, 320.0f, RB_LightNoise(), r_taa->integer ? 1.0f : 2.0f };
	GL_BindToTMU(tr.ssrDepthImage, 2);
	RB_LightPass(tr.lightFbo[0], LIGHT_GI_TRACE, tr.lightSourceImage, parms);

	// copying obeys the scissor box, which is still that of the small target
	GL_SetViewportAndScissor(0, 0, tr.ssrSceneFbo->width, tr.ssrSceneFbo->height);
	FBO_FastBlit(tr.sceneColorFbo, NULL, tr.ssrSceneFbo, NULL, GL_COLOR_BUFFER_BIT, GL_NEAREST);
	RB_ApplyLight(LIGHT_GI_APPLY, 2, Com_Clamp(0.0f, 2.0f, r_gi->value));
	return true;
}

/*
=================
RB_RenderAirLight

Lamps, windows, the sun and sabers light up the dust in the air.
=================
*/
static void RB_RenderAirLight()
{
	if (r_airLight->value <= 0.0f || !tr.world || !RB_CanUseScene())
		return;

	const world_t *world = tr.world;
	image_t *grid = world->lightGridData ? world->volumetricLightMaps[0] : NULL;
	// no light grid: put it so far away that nothing is inside
	vec3_t gridOrigin = { 1e6f, 1e6f, 1e6f };
	vec3_t gridInverseSize = { 1.0f, 1.0f, 1.0f };
	if (grid)
	{
		VectorMA(world->lightGridOrigin, -0.5f, world->lightGridSize, gridOrigin);
		for (int i = 0; i < 3; i++)
			gridInverseSize[i] = world->lightGridInverseSize[i] / world->lightGridBounds[i];
	}

	vec4_t sun = { 0.0f, 0.0f, 0.0f, 0.0f };
	if ((backEnd.viewParms.flags & VPF_USESUNLIGHT) && tr.sunShadowArrayImage)
	{
		const float brightest = Q_max(tr.sunLight[0], Q_max(tr.sunLight[1], tr.sunLight[2]));
		if (brightest > 0.0f)
		{
			VectorScale(tr.sunLight, 1.0f / brightest, sun);
			sun[3] = 1.0f;
		}
	}

	const gpuFrame_t *frame = backEndData->currentFrame;
	RB_BindCameraBlock();
	if (tr.lightsUboOffset == -1)
		RB_BindUniformBlock(tr.staticUbo, UNIFORM_BLOCK_LIGHTS, tr.defaultLightsUboOffset);
	else
		RB_BindUniformBlock(frame->ubo[frame->currentScene], UNIFORM_BLOCK_LIGHTS, tr.lightsUboOffset);

	shaderProgram_t *program = &tr.lightShader[LIGHT_AIR_TRACE];
	GL_BindToTMU(tr.renderDepthImage, 2);
	GL_BindToTMU(grid ? grid : tr.whiteImage3D, 3);
	GL_BindToTMU(tr.sunShadowArrayImage, 4);
	GLSL_BindProgram(program);
	GLSL_SetUniformVec4(program, UNIFORM_BASECOLOR, sun);
	GLSL_SetUniformVec3(program, UNIFORM_LIGHTFORWARD, backEnd.refdef.sunDir);
	GLSL_SetUniformVec3(program, UNIFORM_LIGHTGRIDORIGIN, gridOrigin);
	GLSL_SetUniformVec3(program, UNIFORM_LIGHTGRIDCELLINVERSESIZE, gridInverseSize);

	const vec4_t parms = {
		1.0f / 1500.0f, Com_Clamp(0.0f, 2.0f, r_airLight->value), RB_LightNoise(),
		world->hdrLightGrid ? 1.0f : 0.0f };
	RB_LightPass(tr.lightFbo[0], LIGHT_AIR_TRACE, tr.whiteImage, parms);
	RB_ApplyLight(LIGHT_AIR_APPLY, 1, 1.0f);
}

/*
=================
RB_RenderTAA

Joins the new frame with the ones before, which were each drawn shifted by a different
part of a pixel (R_GatherFrameViews). When upscaling, the result has the size of the screen
and stays in taaFbo, returns true then. Otherwise it goes back to where the frame was.
=================
*/
static bool RB_RenderTAA( const vec4i_t screenBox )
{
	const viewParms_t *view = &backEnd.viewParms;
	if (!r_taa->integer || r_smaa->integer == 2 || !tr.renderFbo || tr.msaaResolveFbo ||
		view->viewParmType != VPT_MAIN || view->isSkyPortal ||
		(backEnd.refdef.rdflags & RDF_NOWORLDMODEL))
	{
		if (!r_taa->integer)
			tr.taa.world = NULL;
		return false;
	}

	const bool upscale = tr.taa.upscale;
	const int frame = backEndData->realFrameNumber;
	const vec4_t parms = {
		view->projectionMatrix[8] * -0.5f * tr.renderFbo->width,
		view->projectionMatrix[9] * -0.5f * tr.renderFbo->height,
		tr.world && tr.taa.world == tr.world && frame - tr.taa.frame <= 2 &&
			Distance(tr.taa.eye, view->ori.origin) < 256.0f ? 1.0f : 0.0f,
		upscale ? screenBox[3] / (float)view->viewportHeight : 1.0f };

	// positions are relative to the eye, so far from the middle of the map nothing shakes
	matrix_t reproject;
	Com_Memcpy(reproject, tr.taa.viewProjection, sizeof(reproject));
	vec3_t moved;
	VectorSubtract(view->ori.origin, tr.taa.eye, moved);
	for (int i = 0; i < 4; i++)
		reproject[12 + i] += reproject[i] * moved[0] + reproject[4 + i] * moved[1] + reproject[8 + i] * moved[2];

	vec4_t viewToTexture;
	RB_GetViewToTexture(viewToTexture);

	const int target = tr.taa.current ^ 1;
	RB_BindCameraBlock();
	FBO_Bind(tr.taaFbo[target]);
	vec4i_t box = { view->viewportX, view->viewportY, view->viewportWidth, view->viewportHeight };
	if (upscale)
		VectorSet4(box, screenBox[0], screenBox[1], screenBox[2], screenBox[3]);
	const vec4_t output = { (float)box[0], (float)box[1], (float)box[2], (float)box[3] };
	GL_SetViewportAndScissor(box[0], box[1], box[2], box[3]);
	GL_DepthRange(0.0f, 1.0f);
	GL_State(GLS_DEPTHTEST_DISABLE);
	GL_Cull(CT_TWO_SIDED);
	GLSL_BindProgram(&tr.taaShader);
	GL_BindToTMU(tr.renderImage, 0);
	GL_BindToTMU(tr.taaImage[tr.taa.current], 1);
	GL_BindToTMU(tr.renderDepthImage, 2);
	GLSL_SetUniformVec4(&tr.taaShader, UNIFORM_COLOR, parms);
	GLSL_SetUniformVec4(&tr.taaShader, UNIFORM_NORMALSCALE, viewToTexture);
	GLSL_SetUniformVec4(&tr.taaShader, UNIFORM_OUTPUTBOX, output);
	GLSL_SetUniformMatrix4x4(&tr.taaShader, UNIFORM_MODELVIEWPROJECTIONMATRIX, reproject);
	RB_InstantTriangle();

	if (!upscale)
		FBO_FastBlit(tr.taaFbo[target], box, tr.sceneColorFbo, box, GL_COLOR_BUFFER_BIT, GL_NEAREST);

	// for the next frame: the turned but not moved view, without the shift
	matrix_t projection, turned;
	Com_Memcpy(projection, view->projectionMatrix, sizeof(projection));
	projection[8] = projection[9] = 0.0f;
	Com_Memcpy(turned, view->world.modelViewMatrix, sizeof(turned));
	turned[12] = turned[13] = turned[14] = 0.0f;
	Matrix16Multiply(projection, turned, tr.taa.viewProjection);
	VectorCopy(view->ori.origin, tr.taa.eye);
	tr.taa.world = tr.world;
	tr.taa.frame = frame;
	tr.taa.current = target;
	return upscale;
}

static void RB_RenderDepthOnly( drawSurf_t *drawSurfs, int numDrawSurfs )
{
	backEnd.depthFill = qtrue;

	bool needVelocityBuffer = 
		!(backEnd.viewParms.flags & VPF_DEPTHSHADOW) &&
		tr.depthVelocityFbo != nullptr;
	FBO_t *oldFbo = glState.currentFBO;
	if (needVelocityBuffer)
	{
		FBO_Bind(tr.depthVelocityFbo);
	}
	else 
	{
		qglColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
	}
	RB_RenderDrawSurfList(drawSurfs, numDrawSurfs);
	if (needVelocityBuffer)
		FBO_Bind(oldFbo);

	qglColorMask(
		!backEnd.colorMask[0],
		!backEnd.colorMask[1],
		!backEnd.colorMask[2],
		!backEnd.colorMask[3]);
	backEnd.depthFill = qfalse;

	if (tr.msaaResolveVelocityFbo && needVelocityBuffer)
	{
		FBO_FastBlit(
			tr.depthVelocityFbo, NULL,
			tr.msaaResolveVelocityFbo, NULL,
			GL_COLOR_BUFFER_BIT,
			GL_NEAREST);
	}

	// Only resolve the main pass depth
	if (tr.msaaResolveFbo && backEnd.viewParms.targetFbo == tr.renderFbo)
	{
		FBO_FastBlit(
			tr.renderFbo, NULL,
			tr.msaaResolveFbo, NULL,
			GL_DEPTH_BUFFER_BIT,
			GL_NEAREST);
	}
	else if (tr.renderFbo == NULL)
	{
		// If we're rendering directly to the screen, copy the depth to a texture
		GL_BindToTMU(tr.renderDepthImage, 0);
		qglCopyTexImage2D(
			GL_TEXTURE_2D, 0,
			GL_DEPTH_COMPONENT24, 0,
			0, glConfig.vidWidth,
			glConfig.vidHeight, 0);
	}

	if (r_ssao->integer > 1 &&
		!(backEnd.viewParms.flags & VPF_DEPTHSHADOW) &&
		!(tr.viewParms.isSkyPortal))
	{
		// need the depth in a texture we can do GL_LINEAR sampling on, so
		// copy it to an HDR image
		FBO_t *oldFbo = glState.currentFBO;
		FBO_FastBlitFromTexture(tr.renderDepthImage, tr.hdrDepthFbo, NULL, NULL, 0);
		FBO_Bind(oldFbo);
	}
}

static shader_t *RB_DrawSurfShader( const drawSurf_t& drawSurf )
{
	shader_t *shader;
	int entityNum, cubemapIndex, postRender;
	R_DecomposeSort(drawSurf.sort, &entityNum, &shader, &cubemapIndex, &postRender);
	return shader;
}

/*
=================
RB_RenderSeeThrough

Smoke, flashes, sabers and everything else after the solid world. The reflections of water
and glass are laid over the finished scene and hide nearly everything there, even a saber in
front of the water. So this keeps a copy of the scene right after the water, and ssr.glsl can
then tell what came in front. Returns true if it did, the copy is in tr.ssrWaterSceneImage.
=================
*/
static bool RB_RenderSeeThrough( drawSurf_t *drawSurfs, int numDrawSurfs, bool solidWater )
{
	bool wanted = solidWater;
	for (int i = 0; i < numDrawSurfs && !wanted; i++)
		wanted = RB_DrawSurfShader(drawSurfs[i])->ssrReflectivity > 0.0f;

	if (!wanted)
	{
		if (numDrawSurfs)
			RB_RenderDrawSurfList(drawSurfs, numDrawSurfs);
		return false;
	}

	drawSurf_t *end = drawSurfs + numDrawSurfs;
	drawSurf_t *front = drawSurfs;
	for (drawSurf_t *drawSurf = drawSurfs; drawSurf != end; drawSurf++)
	{
		const shader_t *shader = RB_DrawSurfShader(*drawSurf);
		if (shader->ssrReflectivity > 0.0f && shader->sort <= SS_BLEND0)
			front = drawSurf + 1;
	}
	// panes that only add light go before all other lights, for adding light the order makes no difference
	front = std::stable_partition(front, end, []( const drawSurf_t& drawSurf )
		{ return RB_DrawSurfShader(drawSurf)->ssrReflectivity > 0.0f; });

	if (front != drawSurfs)
		RB_RenderDrawSurfList(drawSurfs, front - drawSurfs);

	FBO_FastBlit(tr.sceneColorFbo, NULL, tr.ssrWaterSceneFbo, NULL, GL_COLOR_BUFFER_BIT, GL_NEAREST);
	FBO_Bind(tr.renderFbo);
	SetViewportAndScissor();

	if (front != end)
		RB_RenderDrawSurfList(front, end - front);
	return true;
}

/*
=============
RB_StartSmokeCover

Reflections are added after everything else. Without this they would shine through smoke and a
floor under it would be much brighter than the wall behind it. So while the see-through surfaces
are drawn, alpha of the picture goes from 1 to 0 with everything that covers what is behind it.
=============
*/
static bool RB_StartSmokeCover( drawSurf_t *drawSurfs, int numDrawSurfs )
{
	const uint32_t smoke = GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA;

	for (int i = 0; i < numDrawSurfs; i++)
	{
		const shader_t *shader = RB_DrawSurfShader(drawSurfs[i]);
		if (*drawSurfs[i].surface == SF_ENTITY && shader->stages[0] &&
			(shader->stages[0]->stateBits & (GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS)) == smoke)
		{
			const vec4_t clear = { 0.0f, 0.0f, 0.0f, 1.0f };
			GL_State(0);	// so the blending is set again
			qglColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_TRUE);
			qglClearBufferfv(GL_COLOR, 0, clear);
			qglColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
			return true;
		}
	}
	return false;
}

// depthCopied: tr.ssrDepthFbo has the depth of the scene, waterScene: see RB_RenderSeeThrough
// smokeCover: see RB_StartSmokeCover
static void RB_RenderMainPass( drawSurf_t *drawSurfs, int numDrawSurfs, bool& depthCopied, bool& waterScene, bool& smokeCover )
{
	if ( backEnd.viewParms.flags & VPF_DEPTHSHADOW )
	{
		return;
	}

	// ambient occlusion belongs to the solid world, smoke and flashes are drawn over it
	int numSolid = 0;
	bool solidWater = false;
	for (; numSolid < numDrawSurfs; numSolid++)
	{
		const shader_t *shader = RB_DrawSurfShader(drawSurfs[numSolid]);
		if (shader->sort > SS_SEE_THROUGH)
			break;
		solidWater |= shader->ssrReflectivity > 0.0f &&
			(shader->ssrClass == SSRCLASS_WATER || shader->ssrReflectivity > 0.9f);
	}

	RB_RenderDrawSurfList(drawSurfs, numSolid);

	depthCopied = RB_RenderGTAO();
	RB_ApplyScreenSpaceEffects(depthCopied, false, false, false);
	if (RB_RenderBouncedLight(depthCopied))
		depthCopied = true;

	// soft sprites read the depth from a copy, they cannot read the one they are tested against
	if (r_softParticles->integer && numSolid < numDrawSurfs && RB_CanUseScene())
	{
		if (!depthCopied)
		{
			RB_HalveDepth();
			depthCopied = true;
			FBO_Bind(tr.renderFbo);
			SetViewportAndScissor();
		}
		backEnd.softSprites = true;
	}

	// reflections belong to the solid world too, but should show the flashes and sabers.
	// So they are done last and need to know what the surfaces look like without them.
	const bool ssr = RB_SSRWanted(drawSurfs, numDrawSurfs);
	if (ssr)
	{
		FBO_FastBlit(tr.sceneColorFbo, NULL, tr.ssrSceneFbo, NULL, GL_COLOR_BUFFER_BIT, GL_NEAREST);
		FBO_Bind(tr.renderFbo);
		SetViewportAndScissor();
	}

	// without HDR the alpha has too few steps
	if (ssr && r_softParticles->integer && tr.renderImage->internalFormat == GL_RGBA16F)
		smokeCover = RB_StartSmokeCover(drawSurfs + numSolid, numDrawSurfs - numSolid);
	backEnd.alphaIsCover = smokeCover;

	if (ssr)
		waterScene = RB_RenderSeeThrough(drawSurfs + numSolid, numDrawSurfs - numSolid, solidWater);
	else if (numSolid < numDrawSurfs)
		RB_RenderDrawSurfList(drawSurfs + numSolid, numDrawSurfs - numSolid);
	backEnd.softSprites = false;
	if (smokeCover)
	{
		backEnd.alphaIsCover = false;
		GL_State(0);
	}

	if (r_drawSun->integer)
	{
		RB_DrawSun(0.1f, tr.sunShader);
	}

	if (r_drawSunRays->integer)
	{
		FBO_t *oldFbo = glState.currentFBO;
		FBO_Bind(tr.sunRaysFbo);

		qglClearColor( 0.0f, 0.0f, 0.0f, 1.0f );
		qglClear( GL_COLOR_BUFFER_BIT );

		tr.sunFlareQueryActive[tr.sunFlareQueryIndex] = qtrue;
		qglBeginQuery(GL_SAMPLES_PASSED, tr.sunFlareQuery[tr.sunFlareQueryIndex]);

		RB_DrawSun(0.3f, tr.sunFlareShader);

		qglEndQuery(GL_SAMPLES_PASSED);

		FBO_Bind(oldFbo);
	}

	// darken down any stencil shadows
	RB_ShadowFinish();

	RB_RenderFlares();
}

static void RB_RenderAllDepthRelatedPasses( drawSurf_t *drawSurfs, int numDrawSurfs )
{
	if ( backEnd.refdef.rdflags & RDF_NOWORLDMODEL )
	{
		return;
	}

	if ( !r_depthPrepass->integer && !(backEnd.viewParms.flags & VPF_DEPTHSHADOW) )
	{
		return;
	}

	FBO_t *oldFbo = glState.currentFBO;

	if (backEnd.viewParms.flags & VPF_DEPTHCLAMP)
	{
		qglEnable(GL_DEPTH_CLAMP);
	}

	RB_RenderDepthOnly(drawSurfs, numDrawSurfs);

	if (r_ssao->integer > 1 &&
		!(backEnd.viewParms.flags & VPF_DEPTHSHADOW) &&
		!(tr.viewParms.isSkyPortal))
	{
		RB_RenderSSAO();
	}

	// reset viewport and scissor
	FBO_Bind(oldFbo);
	SetViewportAndScissor();

	if (backEnd.viewParms.flags & VPF_DEPTHCLAMP)
	{
		qglDisable(GL_DEPTH_CLAMP);
	}
}

static void RB_UpdateCameraConstants(gpuFrame_t *frame)
{
	for (int i = 0; i < tr.numCachedViewParms; i++)
	{
		backEnd.viewParms = tr.cachedViewParms[i];
		const float zmax = tr.cachedViewParms[i].zFar;
		const float zmin = tr.cachedViewParms[i].zNear;

		const float ymax = zmax * tanf(backEnd.viewParms.fovY * M_PI / 360.0f);
		const float xmax = zmax * tanf(backEnd.viewParms.fovX * M_PI / 360.0f);

		vec3_t viewBasis[3];

		VectorNormalize(tr.cachedViewParms[i].ori.axis[0]);
		VectorNormalize(tr.cachedViewParms[i].ori.axis[1]);
		VectorNormalize(tr.cachedViewParms[i].ori.axis[2]);

		VectorScale(tr.cachedViewParms[i].ori.axis[0], zmax, viewBasis[0]);
		VectorScale(tr.cachedViewParms[i].ori.axis[1], xmax, viewBasis[1]);
		VectorScale(tr.cachedViewParms[i].ori.axis[2], ymax, viewBasis[2]);

		CameraBlock cameraBlock = {};
		Matrix16Multiply(
			tr.cachedViewParms[i].projectionMatrix,
			tr.cachedViewParms[i].world.modelViewMatrix,
			cameraBlock.viewProjectionMatrix);
		VectorSet4(cameraBlock.viewInfo, zmax / zmin, zmax, 0.0f, 0.0f);
		VectorCopy(viewBasis[0], cameraBlock.viewForward);
		VectorCopy(viewBasis[1], cameraBlock.viewLeft);
		VectorCopy(viewBasis[2], cameraBlock.viewUp);
		VectorCopy(tr.cachedViewParms[i].ori.origin, cameraBlock.viewOrigin);

		if (backEnd.viewParms.viewParmType == VPT_MAIN && frame->currentScene == 0)
			memcpy(frame->viewProjectionMatrix, cameraBlock.viewProjectionMatrix, sizeof(matrix_t));

		tr.cameraUboOffsets[tr.cachedViewParms[i].currentViewParm] = RB_AppendConstantsData(
			frame, &cameraBlock, sizeof(cameraBlock));
	}
}

static void RB_UpdateTemporalConstants(gpuFrame_t *frame, gpuFrame_t *previousFrame)
{
	if (tr.depthVelocityFbo == nullptr || !frame || !previousFrame)
	{
		tr.temporalInfoUboOffset = -1;
		return;
	}

	TemporalBlock tempBlock = {};
	memcpy(tempBlock.previousViewProjectionMatrix, previousFrame->viewProjectionMatrix, sizeof(matrix_t));
	tempBlock.previousTime = previousFrame->time;

	if (r_smaa->integer == 2)
	{
		const vec2_t jitterPos[2] =
		{
			{0.25f, -.25f},
			{-.25f, 0.25f}
		};
		VectorCopy2(jitterPos[backEndData->realFrameNumber % 2], tempBlock.currentJitter);
		VectorCopy2(jitterPos[(backEndData->realFrameNumber + 1) % 2], tempBlock.previousJitter);
	}
	tr.temporalInfoUboOffset = RB_AppendConstantsData(
		frame, &tempBlock, sizeof(tempBlock));
}

static void RB_UpdateSceneConstants(gpuFrame_t *frame, const trRefdef_t *refdef)
{
	SceneBlock sceneBlock = {};
	VectorCopy4(refdef->sunDir, sceneBlock.primaryLightOrigin);
	VectorCopy(refdef->sunAmbCol, sceneBlock.primaryLightAmbient);
	VectorCopy(refdef->sunCol, sceneBlock.primaryLightColor);
	if (tr.world != nullptr)
		sceneBlock.globalFogIndex = tr.world->globalFogIndex - 1;
	else
		sceneBlock.globalFogIndex = -1;
	sceneBlock.currentTime = refdef->floatTime;
	sceneBlock.frameTime = refdef->frameTime;
	frame->time = refdef->floatTime;

	tr.sceneUboOffset = RB_AppendConstantsData(
		frame, &sceneBlock, sizeof(sceneBlock));
}

static void RB_UpdateLightsConstants(gpuFrame_t *frame, const trRefdef_t *refdef)
{
	LightsBlock lightsBlock = {};

	memcpy(lightsBlock.shadowVP1, refdef->sunShadowMvp[0], sizeof(matrix_t));
	memcpy(lightsBlock.shadowVP2, refdef->sunShadowMvp[1], sizeof(matrix_t));
	memcpy(lightsBlock.shadowVP3, refdef->sunShadowMvp[2], sizeof(matrix_t));

	lightsBlock.numLights = MIN(refdef->num_dlights, MAX_DLIGHTS);
	for (int i = 0; i < lightsBlock.numLights; ++i)
	{
		const dlight_t *dlight = refdef->dlights + i;
		LightsBlock::Light *lightData = lightsBlock.lights + i;

		VectorSet4(
			lightData->origin,
			dlight->origin[0],
			dlight->origin[1],
			dlight->origin[2],
			dlight->castShadows ? dlight->power : -dlight->power);
		VectorCopy(dlight->color, lightData->color);
		lightData->radius = dlight->radius;
	}
	// TODO: Add pshadow data

	tr.lightsUboOffset = RB_AppendConstantsData(
		frame, &lightsBlock, sizeof(lightsBlock));
}

static void RB_UpdateFogsConstants(gpuFrame_t *frame)
{
	FogsBlock fogsBlock = {};
	if (tr.world == nullptr)
	{
		fogsBlock.numFogs = 0;
	}
	else
	{
		fogsBlock.numFogs = tr.world->numfogs - 1; // Don't reserve fog 0 as 'null'
	}

	if (fogsBlock.numFogs > MAX_GPU_FOGS)
	{
		ri.Printf(PRINT_DEVELOPER, "Too many fogs in current map. Increase MAX_GPU_FOGS\n");
		fogsBlock.numFogs = MAX_GPU_FOGS;
	}

	for (int i = 0; i < fogsBlock.numFogs; ++i)
	{
		const fog_t *fog = tr.world->fogs + i + 1;
		FogsBlock::Fog *fogData = fogsBlock.fogs + i;

		VectorCopy4(fog->surface, fogData->plane);
		VectorCopy4(fog->color, fogData->color);
		if (r_volumetricFog->integer)
		{
			fogData->depthToOpaque = (-logf(1.5f / 255.0f)) / fog->parms.depthForOpaque * tr.volumetricFogScale * r_volumetricFogScale->value;
		}
		else
		{
			fogData->depthToOpaque = sqrtf(-logf(1.0f / 255.0f)) / fog->parms.depthForOpaque;
		}
		
		fogData->hasPlane = fog->hasSurface;
	}
	if (tr.refdef.doLAGoggles && fogsBlock.numFogs+1 <= MAX_GPU_FOGS)
	{
		FogsBlock::Fog *fogData = fogsBlock.fogs + fogsBlock.numFogs;

		vec4_t color = {
			0.75f,
			0.42f + Q_flrand(0.0f, 1.0f) * 0.025f,
			0.07f,
			1.0f
		};
		const float depthForOpaque = (
			r_volumetricFog->integer ? 
			(-logf(1.0f / 255.0f)) / 700.f :
			sqrtf(-logf(1.0f / 255.0f)) / 700.f);

		VectorCopy4(color, fogData->color);
		fogData->depthToOpaque = depthForOpaque;
		fogData->hasPlane = 0;
		fogsBlock.numFogs++;
	}
	tr.fogsUboOffset = RB_AppendConstantsData(
		frame, &fogsBlock, sizeof(fogsBlock));
}

static void RB_UpdateEntityLightConstants(
	EntityBlock& entityBlock,
	const trRefEntity_t *refEntity)
{
	static const float normalizeFactor = 1.0f / 255.0f;

	VectorScale(refEntity->ambientLight, normalizeFactor, entityBlock.ambientLight);
	VectorScale(refEntity->directedLight, normalizeFactor, entityBlock.directedLight);
	VectorCopy(refEntity->lightDir, entityBlock.lightOrigin);

	vec3_t lightDir;
	float lightRadius;
	VectorCopy(refEntity->modelLightDir, lightDir);
	lightRadius = 300.0f;
	if (r_shadows->integer == 2)
	{
		lightDir[2] = 0.0f;
		VectorNormalize(lightDir);
		VectorSet(lightDir, lightDir[0] * 0.3f, lightDir[1] * 0.3f, 1.0f);
		lightRadius = refEntity->e.lightingOrigin[2] - refEntity->e.shadowPlane + 64.0f;
	}

	VectorCopy(lightDir, entityBlock.modelLightDir);
	entityBlock.lightOrigin[3] = lightRadius;
}

static void RB_UpdateEntityMatrixConstants(
	EntityBlock& entityBlock,
	const trRefEntity_t *refEntity)
{
	orientationr_t ori;
	R_RotateForEntity(refEntity, &backEnd.viewParms, &ori);
	Matrix16Copy(ori.modelMatrix, entityBlock.modelMatrix);
}

static void RB_UpdateEntityModelConstants(
	EntityBlock& entityBlock,
	const trRefEntity_t *refEntity)
{
	static const float normalizeFactor = 1.0f / 255.0f;

	entityBlock.fxVolumetricBase = -1.0f;
	if (refEntity->e.renderfx & RF_VOLUMETRIC)
		entityBlock.fxVolumetricBase = refEntity->e.shaderRGBA[0] * normalizeFactor;

	entityBlock.vertexLerp = 0.0f;
	if (refEntity->e.oldframe || refEntity->e.frame)
		if (refEntity->e.oldframe != refEntity->e.frame)
			entityBlock.vertexLerp = refEntity->e.backlerp;

	entityBlock.entityTime = 0.0f;
	if (refEntity != &tr.worldEntity)
		entityBlock.entityTime = -refEntity->e.shaderTime;
}

static void RB_UpdateSkyEntityConstants(gpuFrame_t *frame, const trRefdef_t *refdef)
{
	EntityBlock skyEntityBlock = {};
	skyEntityBlock.fxVolumetricBase = -1.0f;

	if (tr.world && tr.world->skyboxportal)
		Matrix16Translation(tr.skyPortalParms.ori.origin, skyEntityBlock.modelMatrix);
	else
		Matrix16Translation(refdef->vieworg, skyEntityBlock.modelMatrix);
	tr.skyEntityUboOffset = RB_AppendConstantsData(
		frame, &skyEntityBlock, sizeof(skyEntityBlock));
}

static void ComputeDeformValues(
	//const trRefEntity_t *refEntity,
	const shader_t *shader,
	deform_t *type,
	genFunc_t *waveFunc,
	vec4_t deformParams0,
	vec4_t deformParams1)
{
	// u_DeformGen
	*type = DEFORM_NONE;
	*waveFunc = GF_NONE;

	// Handled via the CGEN_DISINTEGRATION_2 color gen, as both just happen at the same time
	/*if (refEntity->e.renderfx & RF_DISINTEGRATE2)
	{
		*type = DEFORM_DISINTEGRATION;
		return;
	}*/

	if (!ShaderRequiresCPUDeforms(shader))
	{
		// only support the first one
		const deformStage_t  *ds = &shader->deforms[0];

		switch (ds->deformation)
		{
		case DEFORM_WAVE:
			*type = DEFORM_WAVE;
			*waveFunc = ds->deformationWave.func;

			deformParams0[0] = ds->deformationWave.base;
			deformParams0[1] = ds->deformationWave.amplitude;
			deformParams0[2] = ds->deformationWave.phase;
			deformParams0[3] = ds->deformationWave.frequency;
			deformParams1[0] = ds->deformationSpread;
			deformParams1[1] = 0.0f;
			deformParams1[2] = 0.0f;
			break;

		case DEFORM_BULGE:
			*type = DEFORM_BULGE;

			deformParams0[0] = 0.0f;
			deformParams0[1] = ds->bulgeHeight; // amplitude
			deformParams0[2] = ds->bulgeWidth;  // phase
			deformParams0[3] = ds->bulgeSpeed * 0.1f;  // frequency
			deformParams1[0] = 0.0f;
			deformParams1[1] = 0.0f;
			deformParams1[2] = 0.0f;

			if (ds->bulgeSpeed == 0.0f && ds->bulgeWidth == 0.0f)
				*type = DEFORM_BULGE_UNIFORM;

			break;

		case DEFORM_MOVE:
			*type = DEFORM_MOVE;
			*waveFunc = ds->deformationWave.func;

			deformParams0[0] = ds->deformationWave.base;
			deformParams0[1] = ds->deformationWave.amplitude;
			deformParams0[2] = ds->deformationWave.phase;
			deformParams0[3] = ds->deformationWave.frequency;
			deformParams1[0] = ds->moveVector[0];
			deformParams1[1] = ds->moveVector[1];
			deformParams1[2] = ds->moveVector[2];

			break;

		case DEFORM_NORMALS:
			*type = DEFORM_NORMALS;

			deformParams0[0] = 0.0f;
			deformParams0[1] = ds->deformationWave.amplitude; // amplitude
			deformParams0[2] = 0.0f;  // phase
			deformParams0[3] = ds->deformationWave.frequency;  // frequency
			deformParams1[0] = 0.0f;
			deformParams1[1] = 0.0f;
			deformParams1[2] = 0.0f;
			break;

		case DEFORM_PROJECTION_SHADOW:
			*type = DEFORM_PROJECTION_SHADOW;
			/*
			deformParams0[0] = backEnd.ori.axis[0][2];
			deformParams0[1] = backEnd.ori.axis[1][2];
			deformParams0[2] = backEnd.ori.axis[2][2];
			deformParams0[3] = backEnd.ori.origin[2] - refEntity->e.shadowPlane;

			vec3_t lightDir;
			VectorCopy(refEntity->modelLightDir, lightDir);
			lightDir[2] = 0.0f;
			VectorNormalize(lightDir);
			VectorSet(lightDir, lightDir[0] * 0.3f, lightDir[1] * 0.3f, 1.0f);

			deformParams1[0] = lightDir[0];
			deformParams1[1] = lightDir[1];
			deformParams1[2] = lightDir[2];*/
			break;

		default:
			break;
		}
	}
}

void RB_AddShaderToShaderInstanceUBO(shader_t *shader)
{
	if (shader->numDeforms != 1 && !shader->portalRange && !shader->timeOffset)
	{
		shader->ShaderInstanceUboOffset = -1;
		return;
	}

	ShaderInstanceBlock shaderInstanceBlock = {};
	ComputeDeformValues(
		shader,
		(deform_t *)&shaderInstanceBlock.deformType,
		(genFunc_t *)&shaderInstanceBlock.deformFunc,
		shaderInstanceBlock.deformParams0,
		shaderInstanceBlock.deformParams1);
	shaderInstanceBlock.portalRange = shader->portalRange;
	shaderInstanceBlock.time = -shader->timeOffset;

	shader->ShaderInstanceUboOffset = RB_AddShaderInstanceBlock((void*)&shaderInstanceBlock);
}

static void RB_UpdateEntityConstants(
	gpuFrame_t *frame, const trRefdef_t *refdef)
{
	memset(tr.entityUboOffsets, 0, sizeof(tr.entityUboOffsets));
	memset(tr.previousEntityUboOffsets, 0, sizeof(tr.previousEntityUboOffsets));

	trRefEntity_t *ent = &tr.worldEntity;
	R_SetupEntityLighting(refdef, ent);

	EntityBlock worldEntityBlock = {};
	RB_UpdateEntityLightConstants(worldEntityBlock, ent);
	RB_UpdateEntityMatrixConstants(worldEntityBlock, ent);
	RB_UpdateEntityModelConstants(worldEntityBlock, ent);

	tr.entityUboOffsets[REFENTITYNUM_WORLD] = RB_AppendConstantsData(
		frame, &worldEntityBlock, sizeof(worldEntityBlock));

	for (int i = 0; i < refdef->num_entities; i++)
	{
		ent = &refdef->entities[i];

		if (ent->e.reType != RT_MODEL 
			&& ent->e.shaderTime == -worldEntityBlock.entityTime
			&& !(ent->e.renderfx & RF_VOLUMETRIC))
		{
			tr.entityUboOffsets[i] = tr.entityUboOffsets[REFENTITYNUM_WORLD];
			tr.previousEntityUboOffsets[i] = -1;
			continue;
		}

		R_SetupEntityLighting(refdef, ent);

		EntityBlock entityBlock = {};
		RB_UpdateEntityLightConstants(entityBlock, ent);
		RB_UpdateEntityMatrixConstants(entityBlock, ent);
		RB_UpdateEntityModelConstants(entityBlock, ent);

		if (entityBlock == worldEntityBlock)
			tr.entityUboOffsets[i] = tr.entityUboOffsets[REFENTITYNUM_WORLD];
		else
			tr.entityUboOffsets[i] = RB_AppendConstantsData(
				frame, &entityBlock, sizeof(entityBlock));
		tr.previousEntityUboOffsets[i] = -1;

		if (!backEndData->cachePreviousFrameUbos)
			continue;

		// We only want to track models as these might have different model matrices across frames
		if (ent->e.reType != RT_MODEL)
			continue;

		model_t *model = R_GetModelByHandle(ent->e.hModel);
		if (!model)
			continue;

		if (frame->numCachedModelUboOffsets >= MAX_REFENTITIES)
		{
			ri.Printf(PRINT_DEVELOPER, "Too many models to cache, skipping now.\n");
		}
		else
		{
			frame->cachedModelUboOffsets[frame->numCachedModelUboOffsets].type = model->type;
			frame->cachedModelUboOffsets[frame->numCachedModelUboOffsets].hModel = ent->e.hModel;
			if ((model->type == MOD_MDXM || model->type == MOD_BAD) && ent->e.ghoul2)
				frame->cachedModelUboOffsets[frame->numCachedModelUboOffsets].ghoulPointer = ent->e.ghoul2;
			else
				frame->cachedModelUboOffsets[frame->numCachedModelUboOffsets].ghoulPointer = nullptr;

			VectorCopy(ent->e.origin, frame->cachedModelUboOffsets[frame->numCachedModelUboOffsets].origin);
			VectorClear(frame->cachedModelUboOffsets[frame->numCachedModelUboOffsets].velocity);
			frame->cachedModelUboOffsets[frame->numCachedModelUboOffsets].modelUboOffset = tr.entityUboOffsets[i];
			frame->numCachedModelUboOffsets++;
		}

		if (!backEndData->previousFrame)
			continue;

		float shortestDistance = 9999999.0f;
		int foundCache = -1;
		for (int j = 0; j < backEndData->previousFrame->numCachedModelUboOffsets; j++)
		{
			modelUboCache_t *currentCache = &backEndData->previousFrame->cachedModelUboOffsets[j];
			if (currentCache->type != model->type)
				continue;

			// ghoul2 models have a unique pointer, so no need to guess later
			if ((model->type == MOD_MDXM || model->type == MOD_BAD) && currentCache->ghoulPointer == ent->e.ghoul2)
			{
				shortestDistance = 0;
				foundCache = j;
				break;
			}
			if (currentCache->hModel != ent->e.hModel)
				continue;
			
			// shortest path, model hasn't moved between frames
			if (VectorCompare(currentCache->origin, ent->e.origin))
			{
				foundCache = j;
				shortestDistance = 0.f;
				break;
			}

			// use the predicted position for matching models
			vec3_t predictedOrigin;
			VectorAdd(currentCache->origin, currentCache->velocity, predictedOrigin);
			float sqrDist = DistanceSquared(predictedOrigin, ent->e.origin);
			if (sqrDist < shortestDistance)
			{
				foundCache = j;
				shortestDistance = sqrDist;
			}
		}

		if (foundCache == -1)
			continue;

		if (frame->numCachedModelUboOffsets <= MAX_REFENTITIES)
			VectorSubtract(
				ent->e.origin,
				backEndData->previousFrame->cachedModelUboOffsets[foundCache].origin,
				frame->cachedModelUboOffsets[frame->numCachedModelUboOffsets-1].velocity);

		tr.previousEntityUboOffsets[i] = backEndData->previousFrame->cachedModelUboOffsets[foundCache].modelUboOffset;
	}

	RB_UpdateSkyEntityConstants(frame, refdef);
}

static void RB_UpdateGhoul2Constants(gpuFrame_t *frame, const trRefdef_t *refdef)
{
	for (int i = 0; i < refdef->num_entities; i++)
	{
		const trRefEntity_t *ent = &refdef->entities[i];
		if (ent->e.reType != RT_MODEL)
			continue;

		model_t *model = R_GetModelByHandle(ent->e.hModel);
		if (!model)
			continue;

		switch (model->type)
		{
		case MOD_MDXM:
		case MOD_BAD:
		{
			// Transform Bones and upload them
			RB_TransformBones(ent, refdef, backEndData->realFrameNumber, frame);
		}
		break;

		default:
			break;
		}
	}
}

void RB_UpdateConstants(const trRefdef_t *refdef)
{
	gpuFrame_t *frame = backEndData->currentFrame;
	RB_BeginConstantsUpdate(frame);

	RB_UpdateCameraConstants(frame);
	RB_UpdateSceneConstants(frame, refdef);
	RB_UpdateTemporalConstants(frame, backEndData->previousFrame);
	RB_UpdateLightsConstants(frame, refdef);
	RB_UpdateFogsConstants(frame);
	RB_UpdateGhoul2Constants(frame, refdef);
	RB_UpdateEntityConstants(frame, refdef);

	RB_EndConstantsUpdate(frame);
}

/*
=============
RB_DrawBuffer

=============
*/
static const void	*RB_DrawBuffer( const void *data ) {
	const drawBufferCommand_t	*cmd;

	cmd = (const drawBufferCommand_t *)data;

	// finish any 2D drawing if needed
	if(tess.numIndexes)
		RB_EndSurface();

	return (const void *)(cmd + 1);
}

/*
===============
RB_ShowImages

Draw all the images to the screen, on top of whatever
was there.  This is used to test for texture thrashing.

Also called by RE_EndRegistration
===============
*/
void RB_ShowImages( void ) {
	int		i;
	image_t	*image;
	float	x, y, w, h;
	int		start, end;

	RB_SetGL2D();

	qglClear( GL_COLOR_BUFFER_BIT );

	qglFinish();

	start = ri.Milliseconds();

	image = tr.images;
	for ( i=0 ; i < tr.numImages; i++, image = image->poolNext ) {
		w = glConfig.vidWidth / 20;
		h = glConfig.vidHeight / 15;
		x = i % 20 * w;
		y = i / 20 * h;

		// show in proportional size in mode 2
		if ( r_showImages->integer == 2 ) {
			w *= image->uploadWidth / 512.0f;
			h *= image->uploadHeight / 512.0f;
		}

		{
			vec4_t quadVerts[4];

			GL_Bind(image);

			VectorSet4(quadVerts[0], x, y, 0, 1);
			VectorSet4(quadVerts[1], x + w, y, 0, 1);
			VectorSet4(quadVerts[2], x + w, y + h, 0, 1);
			VectorSet4(quadVerts[3], x, y + h, 0, 1);

			RB_InstantQuad(quadVerts);
		}
	}

	qglFinish();

	end = ri.Milliseconds();
	ri.Printf( PRINT_ALL, "%i msec to draw all images\n", end - start );

}

/*
=============
RB_ColorMask

=============
*/
static const void *RB_ColorMask(const void *data)
{
	const colorMaskCommand_t *cmd = (colorMaskCommand_t *)data;

	// finish any 2D drawing if needed
	RB_EndSurface();

	// reverse color mask, so 0 0 0 0 is the default
	backEnd.colorMask[0] = (qboolean)(!cmd->rgba[0]);
	backEnd.colorMask[1] = (qboolean)(!cmd->rgba[1]);
	backEnd.colorMask[2] = (qboolean)(!cmd->rgba[2]);
	backEnd.colorMask[3] = (qboolean)(!cmd->rgba[3]);

	qglColorMask(cmd->rgba[0], cmd->rgba[1], cmd->rgba[2], cmd->rgba[3]);

	return (const void *)(cmd + 1);
}

/*
=============
RB_ClearDepth

=============
*/
static const void *RB_ClearDepth(const void *data)
{
	const clearDepthCommand_t *cmd = (clearDepthCommand_t *)data;

	// finish any 2D drawing if needed
	if(tess.numIndexes)
		RB_EndSurface();

	// texture swapping test
	if (r_showImages->integer)
		RB_ShowImages();

	if (RB_Draw2DToScreen())
	{
		FBO_Bind(NULL);
	}
	else
	{
		FBO_Bind(tr.renderFbo);
	}

	qglClear(GL_DEPTH_BUFFER_BIT);

	// if we're doing MSAA, clear the depth texture for the resolve buffer
	if (tr.msaaResolveFbo)
	{
		FBO_Bind(tr.msaaResolveFbo);
		qglClear(GL_DEPTH_BUFFER_BIT);
	}


	return (const void *)(cmd + 1);
}


/*
=============
RB_SwapBuffers

=============
*/
static const void	*RB_SwapBuffers( const void *data ) {
	const swapBuffersCommand_t	*cmd;

	// finish any 2D drawing if needed
	if ( tess.numIndexes ) {
		RB_EndSurface();
	}

	ResetGhoul2RenderableSurfaceHeap();

	// texture swapping test
	if ( r_showImages->integer ) {
		RB_ShowImages();
	}

	cmd = (const swapBuffersCommand_t *)data;

	// we measure overdraw by reading back the stencil buffer and
	// counting up the number of increments that have happened
	if ( r_measureOverdraw->integer ) {
		int i;
		long sum = 0;
		unsigned char *stencilReadback;

		stencilReadback = (unsigned char *)Hunk_AllocateTempMemory( glConfig.vidWidth * glConfig.vidHeight );
		qglReadPixels( 0, 0, glConfig.vidWidth, glConfig.vidHeight, GL_STENCIL_INDEX, GL_UNSIGNED_BYTE, stencilReadback );

		for ( i = 0; i < glConfig.vidWidth * glConfig.vidHeight; i++ ) {
			sum += stencilReadback[i];
		}

		backEnd.pc.c_overDraw += sum;
		Hunk_FreeTempMemory( stencilReadback );
	}

	if (!RB_Draw2DToScreen())
	{
		if (tr.msaaResolveFbo && r_hdr->integer)
		{
			// Resolving an RGB16F MSAA FBO to the screen messes with the brightness, so resolve to an RGB16F FBO first
			FBO_FastBlit(tr.renderFbo, NULL, tr.msaaResolveFbo, NULL, GL_COLOR_BUFFER_BIT, GL_NEAREST);
			FBO_FastBlit(tr.msaaResolveFbo, NULL, NULL, NULL, GL_COLOR_BUFFER_BIT, GL_NEAREST);
		}
		else if (tr.renderFbo)
		{
			FBO_FastBlit(tr.renderFbo, NULL, NULL, NULL, GL_COLOR_BUFFER_BIT, GL_NEAREST);
		}
	}

	if ( tr.numFramesToCapture > 0 )
	{
		tr.numFramesToCapture--;
		if ( !tr.numFramesToCapture )
		{
			ri.Printf( PRINT_ALL, "Frames captured\n" );
			ri.FS_FCloseFile(tr.debugFile);
			tr.debugFile = 0;
		}
	}

	R_NewFrameSync();

	GLimp_LogComment( "***************** RB_SwapBuffers *****************\n\n\n" );

	R_PushDebugGroup(AL_NONE, "Done with frame");

	ri.WIN_Present( &window );

	return (const void *)(cmd + 1);
}

// Is there anything that bends the picture behind it, like the wave of a force push?
static bool RB_HasRefraction( const drawSurf_t *drawSurfs, int numDrawSurfs )
{
	for (int i = 0; i < numDrawSurfs; i++)
	{
		shader_t *shader;
		int entityNum, cubemapIndex, postRender;
		R_DecomposeSort(drawSurfs[i].sort, &entityNum, &shader, &cubemapIndex, &postRender);
		if (shader->useDistortion || (entityNum < backEnd.refdef.num_entities &&
				(backEnd.refdef.entities[entityNum].e.renderfx & RF_DISTORTION)))
			return true;
	}
	return false;
}

// The depth of the scene for what is drawn over the finished picture. glBlitFramebuffer
// took 3 to 4 ms for it on a Mac
static void RB_CopyDepthToScreen( const vec4i_t box )
{
	vec4_t viewToTexture;
	RB_GetViewToTexture(viewToTexture);

	FBO_Bind(NULL);
	GL_SetViewportAndScissor(box[0], box[1], box[2], box[3]);
	GL_DepthRange(0.0f, 1.0f);
	GL_State(GLS_DEFAULT | GLS_COLORMASK_BITS);
	GL_Cull(CT_TWO_SIDED);
	qglDepthFunc(GL_ALWAYS);
	GLSL_BindProgram(&tr.gtaoShader[4]);
	GL_BindToTMU(tr.renderDepthImage, 2);
	GLSL_SetUniformVec4(&tr.gtaoShader[4], UNIFORM_NORMALSCALE, viewToTexture);
	RB_InstantTriangle();
	qglDepthFunc(GL_LEQUAL);
}

/*
=============
RB_PostProcess

=============
*/
const void *RB_PostProcess(const void *data)
{
	const postProcessCommand_t *cmd = (const postProcessCommand_t *)data;
	FBO_t *srcFbo;
	vec4i_t srcBox, dstBox;
	qboolean autoExposure;

	// finish any 2D drawing if needed
	if(tess.numIndexes)
		RB_EndSurface();

	if (cmd)
	{
		backEnd.refdef = cmd->refdef;
		backEnd.viewParms = cmd->viewParms;
	}

	const bool refraction = RB_HasRefraction(
		backEnd.refdef.drawSurfs + backEnd.refdef.fistDrawSurf,
		backEnd.refdef.numDrawSurfs - tr.refdef.fistDrawSurf);

	srcFbo = tr.renderFbo;
	if (tr.msaaResolveFbo)
	{
		// Resolve the MSAA before anything else
		// Can't resolve just part of the MSAA FBO, so multiple views will suffer a performance hit here
		FBO_FastBlit(tr.renderFbo, NULL, tr.msaaResolveFbo, NULL, GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT, GL_NEAREST);
		srcFbo = tr.msaaResolveFbo;

		if ( r_dynamicGlow->integer )
		{
			FBO_FastBlitIndexed(tr.renderFbo, tr.msaaResolveFbo, 1, 1, GL_COLOR_BUFFER_BIT, GL_NEAREST);
		}
	}

	// the view on the screen, srcBox is the same view in the render buffer
	dstBox[0] = backEnd.refdef.x;
	dstBox[1] = backEnd.refdef.y;
	dstBox[2] = backEnd.refdef.width;
	dstBox[3] = backEnd.refdef.height;

#if 0
	if (r_ssao->integer)
	{
		srcBox[0] = backEnd.viewParms.viewportX      * tr.screenSsaoImage->width  / (float)glConfig.vidWidth;
		srcBox[1] = backEnd.viewParms.viewportY      * tr.screenSsaoImage->height / (float)glConfig.vidHeight;
		srcBox[2] = backEnd.viewParms.viewportWidth  * tr.screenSsaoImage->width  / (float)glConfig.vidWidth;
		srcBox[3] = backEnd.viewParms.viewportHeight * tr.screenSsaoImage->height / (float)glConfig.vidHeight;

		//FBO_BlitFromTexture(tr.screenSsaoImage, srcBox, NULL, srcFbo, dstBox, NULL, NULL, GLS_SRCBLEND_DST_COLOR | GLS_DSTBLEND_ZERO);
		srcBox[1] = tr.screenSsaoImage->height - srcBox[1];
		srcBox[3] = -srcBox[3];

		int blendMode = GLS_SRCBLEND_DST_COLOR | GLS_DSTBLEND_ZERO;
		if (r_ssao->integer == 2)
			blendMode = GLS_SRCBLEND_ONE | GLS_DSTBLEND_ZERO;

		FBO_Blit(tr.screenSsaoFbo, srcBox, NULL, srcFbo, dstBox, NULL, NULL, blendMode);
	}
#endif

	srcBox[0] = backEnd.viewParms.viewportX;
	srcBox[1] = backEnd.viewParms.viewportY;
	srcBox[2] = backEnd.viewParms.viewportWidth;
	srcBox[3] = backEnd.viewParms.viewportHeight;

	tr.finalSceneImage = tr.renderImage;
	if (RB_RenderTAA(dstBox))
	{
		srcFbo = tr.taaFbo[tr.taa.current];
		tr.finalSceneImage = tr.taaImage[tr.taa.current];
		VectorCopy4(dstBox, srcBox);
	}
	const vec4_t smaaMetrics = {
		1.0f / tr.finalSceneImage->width, 1.0f / tr.finalSceneImage->height,
		(float)tr.finalSceneImage->width, (float)tr.finalSceneImage->height
	};

	if (r_dynamicGlow->integer || r_bloom->value > 0.0f)
	{
		GL_Cull(CT_TWO_SIDED);
		if (r_dynamicGlow->integer)
			RB_BloomDownscale(tr.glowImage, tr.glowFboScaled[0]);

		if (r_bloom->value > 0.0f)
		{
			FBO_Bind(tr.glowFboScaled[0]);
			GL_State(GLS_DEPTHTEST_DISABLE | (r_dynamicGlow->integer ?
				(GLS_SRCBLEND_ONE | GLS_DSTBLEND_ONE) : 0));
			GL_SetViewportAndScissor(0, 0, tr.renderFbo->width, tr.renderFbo->height);

			GLSL_BindProgram(&tr.highpassShader);
			GL_BindToTMU(tr.finalSceneImage, 0);
			GL_BindToTMU(r_hdr->integer && r_toneMap->integer && r_autoExposure->value > 0.0f ?
				tr.calcLevelsImage[tr.currentLevels] : tr.fixedLevelsImage, TB_LEVELSMAP);
			GLSL_SetUniformFloat(&tr.highpassShader, UNIFORM_BLOOMSTRENGTH, Com_Clamp(0.0f, 2.0f, r_bloom->value) * 0.4f);

			// Draw fullscreen triangle
			qglDrawArrays(GL_TRIANGLES, 0, 3);
		}

		int numPasses = Com_Clampi(1, ARRAY_LEN(tr.glowFboScaled), r_dynamicGlowPasses->integer);
		for ( int i = 1; i < numPasses; i++ )
			RB_BloomDownscale(tr.glowFboScaled[i - 1], tr.glowFboScaled[i]);

		for ( int i = numPasses - 2; i >= 0; i-- )
			RB_BloomUpscale(tr.glowFboScaled[i + 1], tr.glowFboScaled[i]);
	}

	if (r_smaa->integer)
	{
		GL_Cull(CT_TWO_SIDED);
		GL_State(GLS_DEPTHTEST_DISABLE);
		
		FBO_Bind(tr.smaaEdgeFbo);
		GL_SetViewportAndScissor(0, 0, tr.smaaEdgeFbo->width, tr.smaaEdgeFbo->height);
		qglClearBufferfv(GL_COLOR, 0, colorBlack);
		GLSL_BindProgram(&tr.smaaEdgeShader);
		GLSL_SetUniformVec4(&tr.smaaEdgeShader, UNIFORM_SMAAMETRICS, smaaMetrics);
		GL_BindToTMU(tr.finalSceneImage, 0);
		qglDrawArrays(GL_TRIANGLES, 0, 3);

		FBO_Bind(tr.smaaBlendFbo);
		GL_SetViewportAndScissor(0, 0, tr.smaaBlendFbo->width, tr.smaaBlendFbo->height);
		qglClearBufferfv(GL_COLOR, 0, colorBlack);
		GLSL_BindProgram(&tr.smaaBlendShader);
		GLSL_SetUniformVec4(&tr.smaaBlendShader, UNIFORM_SMAAMETRICS, smaaMetrics);
		vec4_t subsamplesIndices;
		if (r_smaa->integer == 1 || r_smaa->integer == 3)
			VectorSet4(subsamplesIndices, 0.f, 0.f, 0.f, 0.f);
		else if (r_smaa->integer == 2)
		{
			if (backEndData->realFrameNumber % 2 == 0)
				VectorSet4(subsamplesIndices, 1.f, 1.f, 1.f, 0.f);
			else
				VectorSet4(subsamplesIndices, 2.f, 2.f, 2.f, 0.f);
		}
		GLSL_SetUniformVec4(&tr.smaaBlendShader, UNIFORM_VIEWINFO, subsamplesIndices);
		GL_BindToTMU(tr.smaaEdgeImage, 0);
		GL_BindToTMU(tr.smaaAreaImage, 1);
		GL_BindToTMU(tr.smaaSearchImage, 2);
		qglDrawArrays(GL_TRIANGLES, 0, 3);

		if (r_smaa->integer == 2)
		{
			FBO_Bind(tr.smaaResolveFbo);
			GL_SetViewportAndScissor(0, 0, tr.smaaResolveFbo->width, tr.smaaResolveFbo->height);
			GLSL_BindProgram(&tr.smaaResolveShader);
			GLSL_SetUniformVec4(&tr.smaaResolveShader, UNIFORM_SMAAMETRICS, smaaMetrics);
			GL_BindToTMU(tr.finalSceneImage, 0);
			GL_BindToTMU(tr.smaaBlendImage, 1);
			GL_BindToTMU(tr.velocityImage, 2);
			GLSL_SetUniformVec4(&tr.smaaResolveShader, UNIFORM_COLOR, colorWhite);
			qglDrawArrays(GL_TRIANGLES, 0, 3);

			FBO_Bind(srcFbo);
			GL_SetViewportAndScissor(0, 0, srcFbo->width, srcFbo->height);
			GLSL_BindProgram(&tr.smaaTemporalResolveShader);
			GL_BindToTMU(tr.smaaResolveImage, 0);
			GL_BindToTMU(tr.historyImage, 1);
			GL_BindToTMU(tr.velocityImage, 2);
			GLSL_SetUniformVec4(&tr.smaaResolveShader, UNIFORM_COLOR, colorWhite);
			qglDrawArrays(GL_TRIANGLES, 0, 3);

			FBO_FastBlitFromTexture(tr.renderImage, tr.historyFbo, srcBox, NULL, 0);
		}
	}

	float exposure = r_cameraExposure->value + tr.overbrightBits;

	if (srcFbo)
	{
		if (r_hdr->integer && (r_toneMap->integer || r_forceToneMap->integer))
		{
			autoExposure = (qboolean)(r_autoExposure->value > 0.0f || r_forceAutoExposure->integer);
			RB_ToneMap(srcFbo, srcBox, NULL, dstBox, autoExposure);
		}
		else if (r_smaa->integer == 1)
		{
			FBO_Bind(NULL);
			GL_SetViewportAndScissor(dstBox[0], dstBox[1], dstBox[2], dstBox[3]);
			GLSL_BindProgram(&tr.smaaResolveShader);
			GLSL_SetUniformVec4(&tr.smaaResolveShader, UNIFORM_SMAAMETRICS, smaaMetrics);
			GL_BindToTMU(tr.finalSceneImage, 0);
			GL_BindToTMU(tr.smaaBlendImage, 1);
			GL_BindToTMU(tr.velocityImage, 2);
			if (exposure == 0.0f)
			{
				GLSL_SetUniformVec4(&tr.smaaResolveShader, UNIFORM_COLOR, colorWhite);
			}
			else
			{
				vec4_t color;
				color[0] =
				color[1] =
				color[2] = pow(2, exposure);
				color[3] = 1.0f;
				GLSL_SetUniformVec4(&tr.smaaResolveShader, UNIFORM_COLOR, color);
			}
			qglDrawArrays(GL_TRIANGLES, 0, 3);
		}
		else if (exposure == 0.0f)
		{
			FBO_FastBlit(srcFbo, srcBox, NULL, dstBox, GL_COLOR_BUFFER_BIT, GL_LINEAR);
		}
		else
		{
			vec4_t color;

			color[0] =
			color[1] =
			color[2] = pow(2, exposure);
			color[3] = 1.0f;

			FBO_FastBlitFromTexture(srcFbo->colorImage[0], NULL, dstBox, color, 0);
		}

		// Copy depth buffer to the backbuffer for depth culling refractive surfaces
		if (refraction)
		{
			if (tr.msaaResolveFbo)
				FBO_FastBlit(srcFbo, srcBox, NULL, dstBox, GL_DEPTH_BUFFER_BIT, GL_NEAREST);
			else
				RB_CopyDepthToScreen(dstBox);
		}
	}

	if (r_drawSunRays->integer)
		RB_SunRays(NULL, dstBox, NULL, dstBox);

#if 0
	if (backEnd.refdef.blurFactor > 0.0f)
		RB_BokehBlur(NULL, srcBox, NULL, dstBox, backEnd.refdef.blurFactor);
#endif

	if (r_debugWeather->integer == 2)
	{
		FBO_BlitFromTexture(tr.weatherDepthImage, NULL, NULL, NULL, nullptr, NULL, NULL, 0);
	}

	if (r_ssao->integer == 2)
	{
		vec4i_t dstBox;
		VectorSet4(dstBox, 0, glConfig.vidHeight, 512, -512);
		FBO_BlitFromTexture(tr.screenSsaoImage, NULL, NULL, NULL, dstBox, NULL, NULL, 0);
		VectorSet4(dstBox, 512, glConfig.vidHeight, 512, -512);
		FBO_BlitFromTexture(tr.quarterImage[0], NULL, NULL, NULL, dstBox, NULL, NULL, 0);
		VectorSet4(dstBox, 1024, glConfig.vidHeight, 512, -512);
		FBO_BlitFromTexture(tr.quarterImage[1], NULL, NULL, NULL, dstBox, NULL, NULL, 0);
	}

	if (0)
	{
		vec4i_t dstBox;
		VectorSet4(dstBox, 256, glConfig.vidHeight - 256, 256, 256);
		FBO_BlitFromTexture(tr.sunRaysImage, NULL, NULL, NULL, dstBox, NULL, NULL, 0);
	}

#if 0
	if (r_cubeMapping->integer && tr.numCubemaps)
	{
		vec4i_t dstBox;
		int cubemapIndex = R_CubemapForPoint( backEnd.viewParms.ori.origin );

		if (cubemapIndex)
		{
			VectorSet4(dstBox, 0, glConfig.vidHeight - 256, 256, 256);
			//FBO_BlitFromTexture(tr.renderCubeImage, NULL, NULL, NULL, dstBox, &tr.testcubeShader, NULL, 0);
			FBO_BlitFromTexture(tr.cubemaps[cubemapIndex - 1], NULL, NULL, NULL, dstBox, &tr.testcubeShader, NULL, 0);
		}
	}
#endif

	if (r_dynamicGlow->integer || r_bloom->value > 0.0f)
	{
		// Composite the glow/bloom texture
		int blendFunc = 0;
		vec4_t color;
		color[0] =
		color[1] =
		color[2] = pow(2, exposure);
		color[3] = 1.0f;

		if ( r_dynamicGlow->integer == 2 )
		{
			// Debug output
			blendFunc = GLS_SRCBLEND_ONE | GLS_DSTBLEND_ZERO;
		}
		else if ( r_dynamicGlowSoft->integer )
		{
			blendFunc = GLS_SRCBLEND_ONE | GLS_DSTBLEND_ONE_MINUS_SRC_COLOR;
			color[0] = color[1] = color[2] = r_dynamicGlowIntensity->value;
		}
		else
		{
			blendFunc = GLS_SRCBLEND_ONE | GLS_DSTBLEND_ONE;
			color[0] = color[1] = color[2] = r_dynamicGlowIntensity->value;
		}

		FBO_FastBlitFromTexture(tr.glowFboScaled[0]->colorImage[0], NULL, dstBox, color, blendFunc);
	}

	backEnd.framePostProcessed = qtrue;
	FBO_Bind(NULL);
	GL_SetViewportAndScissor(dstBox[0], dstBox[1], dstBox[2], dstBox[3]);
	if (refraction)
	{
		backEnd.refractionFill = qtrue;
		RB_RenderDrawSurfList(
			backEnd.refdef.drawSurfs + backEnd.refdef.fistDrawSurf,
			backEnd.refdef.numDrawSurfs - tr.refdef.fistDrawSurf);
		backEnd.refractionFill = qfalse;
	}

	return (const void *)(cmd + 1);
}

static const void *RB_BeginTimedBlock( const void *data )
{
	const beginTimedBlockCommand_t *cmd = (const beginTimedBlockCommand_t *)data;
	// on macOS every timestamp makes the CPU wait for the GPU, so only when somebody looks
	if ( glRefConfig.timerQuery && r_speeds->integer == 100 )
	{
		gpuFrame_t *currentFrame = &backEndData->frames[backEndData->realFrameNumber % MAX_FRAMES];
		gpuTimer_t *timer = currentFrame->timers + currentFrame->numTimers++;

		if ( cmd->timerHandle >= 0 && currentFrame->numTimers <= MAX_GPU_TIMERS )
		{
			gpuTimedBlock_t *timedBlock = currentFrame->timedBlocks + cmd->timerHandle;
			timedBlock->beginTimer = timer->queryName;
			timedBlock->name = cmd->name;

			currentFrame->numTimedBlocks++;

			qglQueryCounter( timer->queryName, GL_TIMESTAMP );
		}
	}

	return (const void *)(cmd + 1);
}

static const void *RB_EndTimedBlock( const void *data )
{
	const endTimedBlockCommand_t *cmd = (const endTimedBlockCommand_t *)data;
	// on macOS every timestamp makes the CPU wait for the GPU, so only when somebody looks
	if ( glRefConfig.timerQuery && r_speeds->integer == 100 )
	{
		gpuFrame_t *currentFrame = &backEndData->frames[backEndData->realFrameNumber % MAX_FRAMES];
		gpuTimer_t *timer = currentFrame->timers + currentFrame->numTimers++;

		if ( cmd->timerHandle >= 0 && currentFrame->numTimers <= MAX_GPU_TIMERS )
		{
			gpuTimedBlock_t *timedBlock = currentFrame->timedBlocks + cmd->timerHandle;
			timedBlock->endTimer = timer->queryName;

			qglQueryCounter( timer->queryName, GL_TIMESTAMP );
		}
	}

	return (const void *)(cmd + 1);
}


/*
=============
RB_DrawSurfs

=============
*/
static const void *RB_DrawSurfs(const void *data) {
	const drawSurfsCommand_t	*cmd;

	// finish any 2D drawing if needed
	if (tess.numIndexes) {
		RB_EndSurface();
	}

	cmd = (const drawSurfsCommand_t *)data;

	backEnd.refdef = cmd->refdef;
	backEnd.viewParms = cmd->viewParms;

	// clear the z buffer, set the modelview, etc
	RB_BeginDrawingView();

	if (cmd->numDrawSurfs > 0)
	{
		RB_RenderAllDepthRelatedPasses(cmd->drawSurfs, cmd->numDrawSurfs);

		bool depthCopied = false, waterScene = false, smokeCover = false;
		RB_RenderMainPass(cmd->drawSurfs, cmd->numDrawSurfs, depthCopied, waterScene, smokeCover);
		const bool ssr = RB_RenderSSR(cmd->drawSurfs, cmd->numDrawSurfs, depthCopied);
		RB_ApplyScreenSpaceEffects(false, ssr, waterScene, smokeCover);
		RB_RenderAirLight();
	}

	return (const void *)(cmd + 1);
}


/*
====================
RB_ExecuteRenderCommands
====================
*/
void RB_ExecuteRenderCommands( const void *data ) {
	int		t1, t2;

	t1 = ri.Milliseconds ();

	while ( 1 ) {
		data = PADP(data, sizeof(void *));

		switch ( *(const int *)data ) {
		case RC_SET_COLOR:
			data = RB_SetColor( data );
			break;
		case RC_STRETCH_PIC:
			data = RB_StretchPic( data );
			break;
		case RC_ROTATE_PIC:
			data = RB_RotatePic( data );
			break;
		case RC_ROTATE_PIC2:
			data = RB_RotatePic2( data );
			break;
#ifdef REND2_SP
		case RC_SCISSOR:
			data = RB_Scissor(data);
			break;
#endif
		case RC_DRAW_SURFS:
			data = RB_DrawSurfs( data );
			break;
		case RC_DRAW_BUFFER:
			data = RB_DrawBuffer( data );
			break;
		case RC_SWAP_BUFFERS:
			data = RB_SwapBuffers( data );
			break;
		case RC_SCREENSHOT:
			data = RB_TakeScreenshotCmd( data );
			break;
		case RC_VIDEOFRAME:
			data = RB_TakeVideoFrameCmd( data );
			break;
		case RC_COLORMASK:
			data = RB_ColorMask(data);
			break;
		case RC_CLEARDEPTH:
			data = RB_ClearDepth(data);
			break;
		case RC_CONVOLVECUBEMAP:
			data = RB_PrefilterEnvMap( data );
			break;
		case RC_POSTPROCESS:
			data = RB_PostProcess(data);
			break;
		case RC_BEGIN_TIMED_BLOCK:
			data = RB_BeginTimedBlock(data);
			break;
		case RC_END_TIMED_BLOCK:
			data = RB_EndTimedBlock(data);
			break;
		case RC_END_OF_LIST:
		default:
			// finish any 2D drawing if needed
			if(tess.numIndexes)
				RB_EndSurface();

			// stop rendering
			t2 = ri.Milliseconds ();
			backEnd.pc.msec = t2 - t1;
			return;
		}
	}

}

