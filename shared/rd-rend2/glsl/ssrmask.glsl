/*[Vertex]*/
in vec3 attr_Position;
in vec3 attr_Normal;
#if defined(USE_ALPHA_TEST) || defined(USE_MATERIAL)
in vec2 attr_TexCoord0;
#endif
#if defined(USE_MATERIAL)
in vec4 attr_Tangent;
#endif

layout(std140) uniform Camera
{
	mat4 u_viewProjectionMatrix;
	vec4 u_ViewInfo;
	vec3 u_ViewOrigin;
	vec3 u_ViewForward;
	vec3 u_ViewLeft;
	vec3 u_ViewUp;
};

layout(std140) uniform Entity
{
	mat4 u_ModelMatrix;
	vec4 u_LocalLightOrigin;
	vec3 u_AmbientLight;
	float u_entityTime;
	vec3 u_DirectedLight;
	float u_FXVolumetricBase;
	vec3 u_ModelLightDir;
	float u_VertexLerp;
};

#if defined(USE_ALPHA_TEST) || defined(USE_MATERIAL)
uniform vec4 u_DiffuseTexMatrix;
uniform vec4 u_DiffuseTexOffTurb;
#endif

out vec3 var_RelPos;
out vec3 var_WorldPos;
out vec3 var_Normal;
#if defined(USE_ALPHA_TEST) || defined(USE_MATERIAL)
out vec2 var_TexCoords;
#endif
#if defined(USE_MATERIAL)
out vec4 var_Tangent;
#endif

void main()
{
	vec4 worldPos = u_ModelMatrix * vec4(attr_Position, 1.0);
	gl_Position = u_viewProjectionMatrix * worldPos;
	var_WorldPos = worldPos.xyz;
#if defined(USE_MATERIAL)
	var_Tangent = vec4(mat3(u_ModelMatrix) * (attr_Tangent.xyz * 2.0 - 1.0), attr_Tangent.w * 2.0 - 1.0);
#endif
#if defined(USE_ALPHA_TEST) || defined(USE_MATERIAL)
	var_TexCoords = mat2(u_DiffuseTexMatrix) * attr_TexCoord0 + u_DiffuseTexOffTurb.xy;
#endif
	var_Normal = mat3(u_ModelMatrix) * (attr_Normal * 2.0 - 1.0);
	var_RelPos = worldPos.xyz - u_ViewOrigin;
}

/*[Fragment]*/
// x: surface class: 0 water, 1 polished, 2 metal, 3 stone, 4 ground, 9 saber blade (writes only its
//    depth), 10 scorch mark (makes the depth negative), 11 glow and trail of a saber
// y: reflectivity. Saber blade: 1 if its picture is additive
// z: time in seconds. Saber blade: how much wider its square is
// w: alpha test, same numbers as AlphaTestType in tr_local.h, -1: a crystal
uniform vec4 u_Color;
#if defined(USE_ALPHA_TEST)
uniform sampler2D u_TextureMap;
#endif

in vec3 var_RelPos;
in vec3 var_WorldPos;
in vec3 var_Normal;
#if defined(USE_ALPHA_TEST) || defined(USE_MATERIAL)
in vec2 var_TexCoords;
#endif
#if defined(USE_MATERIAL)
in vec4 var_Tangent;
uniform sampler2D u_NormalMap;      // a, g: slope, r: how far below the surface
uniform sampler2D u_SpecularMap;    // occlusion, roughness, metal, specular
uniform vec4 u_NormalScale;         // w: parallax depth
uniform vec4 u_SpecularScale;       // metal, specular, occlusion, roughness
#endif

out vec4 out_Color;
// x: 0 without material maps, otherwise roughness, plus 0.5 for metal. y, w: the flat normal.
// z: 1 for crystals. Where a saber is in front, each of its layers adds a little, up to 0.4. Scorch marks write only z
out vec4 out_Glow;

vec2 OctWrap(vec2 v)
{
	return (1.0 - abs(v.yx)) * vec2(v.x >= 0.0 ? 1.0 : -1.0, v.y >= 0.0 ? 1.0 : -1.0);
}

vec2 EncodeNormal(vec3 n)
{
	n /= (abs(n.x) + abs(n.y) + abs(n.z));
	n.xy = n.z >= 0.0 ? n.xy : OctWrap(n.xy);
	return n.xy;
}

float Hash(vec2 p)
{
	vec3 q = fract(vec3(p.xyx) * 0.1031);
	q += dot(q, q.yzx + 33.33);
	return fract((q.x + q.y) * q.z);
}

// slope of smooth random bumps
vec2 NoiseSlope(vec2 p)
{
	vec2 i = floor(p);
	vec2 f = p - i;
	vec2 u = f * f * (3.0 - 2.0 * f);
	vec2 du = 6.0 * f * (1.0 - f);
	float a = Hash(i);
	float b = Hash(i + vec2(1.0, 0.0));
	float c = Hash(i + vec2(0.0, 1.0));
	float d = Hash(i + vec2(1.0, 1.0));
	return du * vec2(mix(b - a, d - c, u.y), mix(c - a, d - b, u.x));
}

// Slope of the big waves, xy world units. Random too: crossing sines look like a grid from
// above. Each layer is turned differently and moves its own way, so nothing repeats.
vec2 WaterSlope(vec2 p, float t)
{
	p = mod(p, 16384.0);
	mat2 r1 = mat2(0.80, 0.60, -0.60, 0.80);
	mat2 r2 = mat2(-0.28, 0.96, -0.96, -0.28);
	return NoiseSlope(p * 0.0085 + vec2(0.16, 0.10) * t) * 0.60
		+ NoiseSlope(r1 * p * 0.019 + vec2(-0.22, 0.17) * t + 19.0) * r1 * 0.50
		+ NoiseSlope(r2 * p * 0.043 + vec2(0.30, -0.36) * t + 53.0) * r2 * 0.40;
}

// ripples that only matter up close, random because sines showed as a grid
vec2 RippleSlope(vec2 p, float t)
{
	// wrapped so the hash stays exact on big maps
	p = mod(p, 4096.0);
	vec2 q = mat2(0.80, 0.60, -0.60, 0.80) * p;
	return NoiseSlope(p * 0.11 + vec2(0.55, 0.30) * t) * 0.35
		+ NoiseSlope(q * 0.19 + vec2(-0.60, 0.45) * t + 37.0) * 0.30
		+ NoiseSlope(p * 0.37 + vec2(0.35, -0.90) * t + 71.0) * 0.20;
}

#if defined(USE_MATERIAL)
// How far the texture slides from the top of the relief to its bottom, for the view ray that hits this pixel.
// Measured on the flat triangle. The smooth normals of terrain are far off on steep slopes and
// pulled the leaves there into long threads.
vec2 ParallaxSlide(in vec2 texCoords, in vec3 viewDir)
{
	vec3 px = dFdx(viewDir);
	vec3 py = dFdy(viewDir);
	vec2 tx = dFdx(texCoords);
	vec2 ty = dFdy(texCoords);
	vec3 n = cross(px, py);
	float area = dot(n, n);
	if (area <= 0.0)
		return vec2(0.0);

	// how the texture runs along the surface
	vec3 rx = cross(py, n) / area;
	vec3 ry = cross(n, px) / area;
	vec3 u = rx * tx.x + ry * ty.x;
	vec3 v = rx * tx.y + ry * ty.y;

	// the depth follows the smaller side of a texel, because some textures are stretched
	vec2 size = vec2(textureSize(u_NormalMap, 0));
	float depth = u_NormalScale.a * max(size.x, size.y) / max(max(length(u) * size.x, length(v) * size.y), 1e-6);

	// flatter when seen from the side, there are not enough steps for a long way
	vec3 dir = normalize(viewDir);
	float facing = max(abs(dot(dir, n)) / sqrt(area), 0.3);
	return vec2(dot(u, dir), dot(v, dir)) * -depth / facing;
}
#endif

void main()
{
	out_Glow = vec4(0.0);
	if (u_Color.x > 10.5)
	{
		out_Color = vec4(0.0);
		// three steps of 8 bits. The glow is a row of overlapping sprites: with 0.03 the middle
		// of the blade reached 0.5, counted as crystal, and showed up in reflections again
		out_Glow.z = 0.012;
		return;
	}
#if defined(USE_ALPHA_TEST)
	if (u_Color.x > 9.5)
	{
		if (texture(u_TextureMap, var_TexCoords).a < 0.03)
			discard;
		out_Color = vec4(0.0, 0.0, -1.0 / gl_FragCoord.w, 0.0);
		return;
	}
	if (u_Color.x > 8.5)
	{
		// x: depth of the blade itself, y: of its whole square, see BladeHit in ssr.glsl.
		// The square is u_Color.z times wider than the one drawn on the screen.
		vec2 uv = vec2((var_TexCoords.x - 0.5) * u_Color.z + 0.5, var_TexCoords.y);
		vec4 blade = textureLod(u_TextureMap, clamp(uv, 0.0, 1.0), 0.0);
		float solid = u_Color.y > 0.5 ? max(blade.r, max(blade.g, blade.b)) : blade.a;
		out_Color = vec4(uv.x > 0.0 && uv.x < 1.0 && solid > 0.45 ? gl_FragCoord.z : 1.0, gl_FragCoord.z, 1.0, 1.0);
		return;
	}
#endif

	vec3 n = normalize(cross(dFdx(var_RelPos), dFdy(var_RelPos)));
	if (dot(n, var_RelPos) > 0.0)
		n = -n;
	if (abs(n.z) > 0.999)
		n = vec3(0.0, 0.0, sign(n.z));

	// rounded terrain and boulders
	if (u_Color.x > 1.5 && dot(var_Normal, var_Normal) > 0.25)
	{
		vec3 smoothNormal = normalize(var_Normal);
		if (dot(smoothNormal, n) > 0.5)
			n = smoothNormal;
	}

	float k = u_Color.y;

	// worn smooth and wet where people walk, metal walls stay duller
	if (u_Color.x > 1.5 && u_Color.x < 3.5)
		k *= 1.0 + 0.8 * (u_Color.x > 2.5 ? 1.0 : smoothstep(0.4, 0.8, n.z));
	if (u_Color.x < 0.5)
	{
		// no reflections on waterfalls or on the surface seen from below
		k *= smoothstep(0.6, 0.9, n.z);
		float dist = length(var_RelPos);
		// waves smaller than a pixel only make noise
		float fade = 1.0 / (1.0 + dist * 0.0015);
		vec2 slope = WaterSlope(var_WorldPos.xy, u_Color.z) * 0.12 * fade;
		slope += RippleSlope(var_WorldPos.xy, u_Color.z) * 0.09 * (1.0 - smoothstep(250.0, 1100.0, dist));
		n = normalize(n + vec3(slope, 0.0));
	}

#if defined(USE_MATERIAL)
	{
		vec3 normal = normalize(var_Normal);
		vec3 tangent = normalize(var_Tangent.xyz);
		vec3 bitangent = cross(normal, tangent) * var_Tangent.w;
		vec2 uv = var_TexCoords;
		if (u_NormalScale.w > 0.0)
		{
			// a few steps are enough here, lightall.glsl does it properly
			vec2 slide = ParallaxSlide(uv, -var_RelPos);
			float depth = 0.0;
			for (int i = 0; i < 3; i++)
				depth = mix(depth, texture(u_NormalMap, uv + slide * depth).r, 0.7);
			uv += slide * depth;
		}
		vec4 orms = texture(u_SpecularMap, uv) * u_SpecularScale.zwxy;
		out_Glow.x = clamp(orms.y, 0.02, 0.98) * 0.5 + (orms.z > 0.5 ? 0.5 : 0.0);
		out_Glow.yw = EncodeNormal(n) * 0.5 + 0.5;

		vec2 slope = (texture(u_NormalMap, uv).ag - 0.5) * u_NormalScale.xy * 2.0;
		slope /= max(1.0, length(slope) / 0.95);
		if (dot(normal, n) > 0.5)
			n = normalize(tangent * slope.x + bitangent * slope.y + n * sqrt(1.0 - dot(slope, slope)));
	}
#endif

	if (u_Color.w < -0.5)
		out_Glow.z = 1.0;

	// last, the slopes above need the neighbouring pixels
#if defined(USE_ALPHA_TEST)
	if (u_Color.w > 0.5)
	{
		float alpha = texture(u_TextureMap, var_TexCoords).a;
		int test = int(u_Color.w + 0.5);
		if ((test == 1 && alpha == 0.0) || (test == 2 && alpha >= 0.5) || (test == 3 && alpha < 0.5) ||
			(test == 4 && alpha < 0.75) || (test == 5 && alpha < 1.0))
			discard;
	}

#endif
	out_Color = vec4(EncodeNormal(n), 1.0 / gl_FragCoord.w, floor(u_Color.x + 0.5) + clamp(k, 0.0, 0.99));
}
