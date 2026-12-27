// The SMAA Copyright notice 
/**
 * Copyright (C) 2013 Jorge Jimenez (jorge@iryoku.com)
 * Copyright (C) 2013 Jose I. Echevarria (joseignacioechevarria@gmail.com)
 * Copyright (C) 2013 Belen Masia (bmasia@unizar.es)
 * Copyright (C) 2013 Fernando Navarro (fernandn@microsoft.com)
 * Copyright (C) 2013 Diego Gutierrez (diegog@unizar.es)
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * this software and associated documentation files (the "Software"), to deal in
 * the Software without restriction, including without limitation the rights to
 * use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
 * of the Software, and to permit persons to whom the Software is furnished to
 * do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software. As clarification, there
 * is no requirement that the copyright notice and permission be included in
 * binary distributions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

/*[Vertex]*/
out vec2 var_TexCoords;

#if defined(USE_SMAA)
out vec4 var_offset;

/**
 * Neighborhood Blending Vertex Shader
 */
void SMAANeighborhoodBlendingVS(vec2 texcoord,
                                out vec4 offset) {
    offset = SMAA_RT_METRICS.xyxy * vec4( 1.0, 0.0, 0.0,  1.0) + texcoord.xyxy;
}
#endif

void main()
{
	vec2 position = vec2(2.0 * float(gl_VertexID & 2) - 1.0, 4.0 * float(gl_VertexID & 1) - 1.0);
	gl_Position = vec4(position, 0.0, 1.0);
	var_TexCoords = position * 0.5 + vec2(0.5);
	#if defined(USE_SMAA)
	SMAANeighborhoodBlendingVS(var_TexCoords, var_offset);
	#endif
}

/*[Fragment]*/
uniform sampler2D u_TextureMap;
uniform sampler2D u_LevelsMap;
uniform vec4 u_Color;
uniform vec2 u_AutoExposureMinMax;
uniform vec3 u_ToneMinAvgMaxLinear;

in vec2 var_TexCoords;

#if defined(USE_SMAA)
uniform sampler2D u_BlendMap;
in vec4 var_offset;
#endif

out vec4 out_Color;

#if defined(USE_SMAA)
/**
 * Conditional move:
 */
void SMAAMovc(bvec2 cond, inout vec2 variable, vec2 value) {
    if (cond.x) variable.x = value.x;
    if (cond.y) variable.y = value.y;
}

void SMAAMovc(bvec4 cond, inout vec4 variable, vec4 value) {
    SMAAMovc(cond.xy, variable.xy, value.xy);
    SMAAMovc(cond.zw, variable.zw, value.zw);
}

//-----------------------------------------------------------------------------
// Neighborhood Blending Pixel Shader (Third Pass)

vec4 SMAANeighborhoodBlendingPS(  vec2 texcoord,
                                  vec4 offset,
                                  sampler2D colorTex,
                                  sampler2D blendTex
                                  ) {
    // Fetch the blending weights for current pixel:
    vec4 a;
    a.x = texture(blendTex, offset.xy).a; // Right
    a.y = texture(blendTex, offset.zw).g; // Top
    a.wz = texture(blendTex, texcoord).xz; // Bottom / Left

    // Is there any blending weight with a value greater than 0.0?
    if (dot(a, vec4(1.0, 1.0, 1.0, 1.0)) < 1e-5) {
        vec4 color = textureLod(colorTex, texcoord, 0.0);
        return color;
    } else {
        bool h = max(a.x, a.z) > max(a.y, a.w); // max(horizontal) > max(vertical)

        // Calculate the blending offsets:
        vec4 blendingOffset = vec4(0.0, a.y, 0.0, a.w);
        vec2 blendingWeight = a.yw;
        SMAAMovc(bvec4(h, h, h, h), blendingOffset, vec4(a.x, 0.0, a.z, 0.0));
        SMAAMovc(bvec2(h, h), blendingWeight, a.xz);
        blendingWeight /= dot(blendingWeight, vec2(1.0, 1.0));

        // Calculate the texture coordinates:
        vec4 blendingCoord = blendingOffset * vec4(SMAA_RT_METRICS.xy, -SMAA_RT_METRICS.xy) + texcoord.xyxy;

        // We exploit bilinear filtering to mix current pixel with the chosen
        // neighbor:
        vec4 color = blendingWeight.x * textureLod(colorTex, blendingCoord.xy, 0.0);
        color += blendingWeight.y * textureLod(colorTex, blendingCoord.zw, 0.0);

        return color;
    }
}
#endif

vec3 LinearTosRGB( in vec3 color )
{
	vec3 lo = 12.92 * color;
	vec3 hi = 1.055 * pow(color, vec3(0.4166666)) - 0.055;
	return mix(lo, hi, greaterThanEqual(color, vec3(0.0031308)));
}

vec3 FilmicTonemap(vec3 x)
{
	const float SS  = 0.22; // Shoulder Strength
	const float LS  = 0.30; // Linear Strength
	const float LA  = 0.10; // Linear Angle
	const float TS  = 0.20; // Toe Strength
	const float TAN = 0.01; // Toe Angle Numerator
	const float TAD = 0.30; // Toe Angle Denominator

	vec3 SSxx = SS * x * x;
	vec3 LSx = LS * x;
	vec3 LALSx = LSx * LA;

	return ((SSxx + LALSx + TS * TAN) / (SSxx + LSx + TS * TAD)) - TAN / TAD;

	//return ((x*(SS*x+LA*LS)+TS*TAN)/(x*(SS*x+LS)+TS*TAD)) - TAN/TAD;
}

// The ACES code in this file was originally written by Stephen Hill (@self_shadow), who deserves all
// credit for coming up with this fit and implementing it. Buy him a beer next time you see him. :)

// sRGB => XYZ => D65_2_D60 => AP1 => RRT_SAT
const mat3 ACESInputMat = mat3
(
    vec3(0.59719, 0.35458, 0.04823),
    vec3(0.07600, 0.90834, 0.01566),
    vec3(0.02840, 0.13383, 0.83777)
);

// ODT_SAT => XYZ => D60_2_D65 => sRGB
const mat3 ACESOutputMat = mat3
(
    vec3( 1.60475, -0.53108, -0.07367),
    vec3(-0.10208,  1.10813, -0.00605),
    vec3(-0.00327, -0.07276,  1.07602)
);

vec3 RRTAndODTFit(vec3 v)
{
    vec3 a = v * (v + 0.0245786f) - 0.000090537f;
    vec3 b = v * (0.983729f * v + 0.4329510f) + 0.238081f;
    return a / b;
}

vec3 ACESFitted(vec3 color)
{
    color = color * ACESInputMat;

    // Apply RRT and ODT
    color = RRTAndODTFit(color);

    color = color * ACESOutputMat;

    // Clamp to [0, 1]
    color = clamp(color, 0.0, 1.0);

    return color;
}


#if defined(POSTFX_STYLE)
// standalone version for a stock renderer: settings are fixed
const vec4 u_PostFX = vec4(POSTFX_STYLE, 1.0, 1.0, 1.0);
#else
uniform vec4 u_PostFX; // style, grading strength, vignette, sharpening
#endif

// contrast limited sharpening on the scene colour
vec3 PostFX_Sharpen(vec3 center)
{
	vec3 n = textureLodOffset(u_TextureMap, var_TexCoords, 0.0, ivec2( 0,  1)).rgb;
	vec3 s = textureLodOffset(u_TextureMap, var_TexCoords, 0.0, ivec2( 0, -1)).rgb;
	vec3 e = textureLodOffset(u_TextureMap, var_TexCoords, 0.0, ivec2( 1,  0)).rgb;
	vec3 w = textureLodOffset(u_TextureMap, var_TexCoords, 0.0, ivec2(-1,  0)).rgb;
	vec3 lo = min(center, min(min(n, s), min(e, w)));
	vec3 hi = max(center, max(max(n, s), max(e, w)));
	// little on hard edges, so no halos
	vec3 amount = 0.55 * u_PostFX.w * (1.0 - clamp((hi - lo) / max(hi, vec3(0.001)), 0.0, 1.0));
	return clamp(center + (center - (n + s + e + w) * 0.25) * amount, lo * 0.85, hi * 1.15);
}

vec3 PostFX_Grade(vec3 c)
{
	const vec3 luma = vec3(0.2126, 0.7152, 0.0722);
	vec3 src = c;
	float l = dot(c, luma);
	float vignette = 0.0;

	if (u_PostFX.x < 1.5)
	{
		// cinematic: cool shadows, warm highlights, more contrast
		c = mix(c, c * c * (3.0 - 2.0 * c), 0.28);
		c = mix(vec3(dot(c, luma)), c, 1.12);
		c *= mix(vec3(0.94, 1.00, 1.08), vec3(1.06, 1.00, 0.93), smoothstep(0.02, 0.60, l));
		c *= 1.08;
		vignette = 0.30;
	}
	else if (u_PostFX.x < 2.5)
	{
		// dark: washed out, cold, deep shadows
		c = mix(c, c * c * (3.0 - 2.0 * c), 0.45);
		c = mix(vec3(dot(c, luma)), c, 0.78);
		c *= vec3(0.90, 0.96, 1.05);
		c *= 0.90;
		vignette = 0.60;
	}
	else
	{
		vignette = 0.16;
	}
	c = mix(src, c, u_PostFX.y);

	vec2 d = (var_TexCoords - 0.5) * vec2(1.05, 1.0);
	c *= 1.0 - vignette * u_PostFX.z * smoothstep(0.12, 0.62, dot(d, d) * 1.25);

	// hide banding
	float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
	return c + (noise - 0.5) / 255.0;
}

void main()
{
	#if defined(USE_SMAA)
	vec4 color = SMAANeighborhoodBlendingPS(var_TexCoords,
											var_offset,
											u_TextureMap,
											u_BlendMap) * u_Color;
	#else
	vec4 color = texture(u_TextureMap, var_TexCoords) * u_Color;
	#endif

	if (u_PostFX.x > 0.5 && u_PostFX.w > 0.0)
		color.rgb = PostFX_Sharpen(color.rgb / u_Color.rgb) * u_Color.rgb;

	vec3 minAvgMax = texture(u_LevelsMap, var_TexCoords).rgb;
	vec3 logMinAvgMaxLum = clamp(minAvgMax * 20.0 - 10.0, -u_AutoExposureMinMax.y, -u_AutoExposureMinMax.x);

	float avgLum = exp2(logMinAvgMaxLum.y);
	//float maxLum = exp2(logMinAvgMaxLum.z);

	color.rgb *= u_ToneMinAvgMaxLinear.y / avgLum;
	color.rgb = max(vec3(0.0), color.rgb - vec3(u_ToneMinAvgMaxLinear.x));

	vec3 fWhite = 1.0 / FilmicTonemap(vec3(u_ToneMinAvgMaxLinear.z - u_ToneMinAvgMaxLinear.x));
	color.rgb = FilmicTonemap(color.rgb) * fWhite;

	#if defined(USE_LINEAR_LIGHT)
		color.rgb = LinearTosRGB(color.rgb);
	#endif

	color.rgb = clamp(color.rgb, 0.0, 1.0);
	if (u_PostFX.x > 0.5)
		color.rgb = PostFX_Grade(color.rgb);

	out_Color = clamp(color, 0.0, 1.0);
}
