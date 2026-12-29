/*[Vertex]*/
out vec2 var_TexCoords;

void main()
{
	vec2 position = vec2(2.0 * float(gl_VertexID & 2) - 1.0, 4.0 * float(gl_VertexID & 1) - 1.0);
	gl_Position = vec4(position, 0.0, 1.0);
	var_TexCoords = position * 0.5 + vec2(0.5);
}

/*[Fragment]*/
// SSR_TRACE and SSR_BLUR work at quarter resolution, SSR_APPLY blends over the scene
uniform sampler2D u_TextureMap;     // SSR_TRACE: scene colour, the others: reflections
uniform sampler2D u_ScreenImageMap; // mask: octahedral normal, linear depth, class + reflectivity
uniform sampler2D u_ScreenDepthMap; // SSR_TRACE: raw scene depth including saber blades, the others: mask.zw of each reflection

uniform sampler2D u_SceneMap;       // the scene without smoke, flashes and sabers: what surfaces themselves look like

uniform sampler2D u_WaterSceneMap;  // SSR_APPLY: the scene with water and glass, but still without what is in front of them
uniform sampler2D u_BlendMap;       // SSR_APPLY: the finished scene

uniform sampler2D u_MaterialMap;    // from material maps: roughness and metal, flat normal in yw. x is 0 without a map

uniform vec4 u_Color;               // x: strength, y: 1 if the target holds negative values, plus 2 if there are u_WaterSceneMap and u_BlendMap, plus 4 if alpha of u_BlendMap is what shows through smoke, z: debug, w: how much material maps count
uniform vec4 u_NormalScale;         // view -> texture coordinates, scale and offset
uniform vec4 u_SpecularScale;       // x: 1 if matte surfaces trace just every other pixel, y: which ones, z: half the width, w: strength of u_RoomMap
uniform vec4 u_FogColorMask;        // SSR_APPLY, w: density of the fog that covers the whole map

layout(std140) uniform Camera
{
	mat4 u_viewProjectionMatrix;
	vec4 u_ViewInfo;                // zfar / znear, zfar
	vec3 u_ViewOrigin;
	vec3 u_ViewForward;
	vec3 u_ViewLeft;
	vec3 u_ViewUp;
};

in vec2 var_TexCoords;

out vec4 out_Color;

// the view can be smaller than the frame buffer (odd window sizes, cg_viewsize)
vec2 ToTexture(vec2 uv)
{
	return clamp(uv, vec2(0.0), vec2(1.0)) * u_NormalScale.xy + u_NormalScale.zw;
}

// never filtered, the class in w must not be blended. The depth in z is negative on scorch marks
vec4 RawMask(vec2 uv)
{
	ivec2 size = textureSize(u_ScreenImageMap, 0);
	return texelFetch(u_ScreenImageMap, clamp(ivec2(ToTexture(uv) * vec2(size)), ivec2(0), size - 1), 0);
}

vec4 Mask(vec2 uv)
{
	vec4 mask = RawMask(uv);
	mask.z = abs(mask.z);
	return mask;
}

vec3 DecodeNormal(vec2 e)
{
	vec3 n = vec3(e, 1.0 - abs(e.x) - abs(e.y));
	if (n.z < 0.0)
		n.xy = (1.0 - abs(n.yx)) * vec2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0);
	return normalize(n);
}

// x: roughness, y: metal, z: 1 if there is any
vec3 Material(vec2 uv, out vec2 flatNormal)
{
	ivec2 size = textureSize(u_MaterialMap, 0);
	vec4 m = texelFetch(u_MaterialMap, clamp(ivec2(ToTexture(uv) * vec2(size)), ivec2(0), size - 1), 0);
	flatNormal = m.yw * 2.0 - 1.0;
	if (m.x <= 0.0)
		return vec3(0.42, 0.0, 0.0);
	return vec3(fract(m.x * 2.0), m.x > 0.5 ? 1.0 : 0.0, 1.0);
}

// 1: smooth enough to be a mirror. Bare metal still is one where paint or stone only shines:
// doors and panels are around 0.25. The slider for the relief is not meant to weaken it.
float Mirror(vec3 material)
{
	vec2 range = material.y > 0.5 ? vec2(0.25, 0.55) : vec2(0.12, 0.40);
	return material.z * min(u_Color.w * 2.0, 1.0) * (1.0 - smoothstep(range.x, range.y, material.x));
}

bool IsCrystal(vec2 uv)
{
	ivec2 size = textureSize(u_MaterialMap, 0);
	return texelFetch(u_MaterialMap, clamp(ivec2(ToTexture(uv) * vec2(size)), ivec2(0), size - 1), 0).z > 0.5;
}

// 1: so smooth that SSR_BLUR must leave it sharp
float Sharp(vec3 material)
{
	return material.z * u_Color.w * (1.0 - smoothstep(0.08, 0.30, material.x));
}

// SSR_BLUR averages 5x5 pixels on matte surfaces anyway, and temporal anti-aliasing averages
// the frames, so every other pixel is enough there and the rest follow in the next frame.
// Neighbouring pixels always run together on the graphics card, skipping some would
// save nothing. So all that are needed move to the left half of the target, the others to
// the right.
ivec2 PixelToSlot(ivec2 p)
{
	if (u_SpecularScale.x == 0.0)
		return p;
	int other = (p.x + p.y + int(u_SpecularScale.y)) & 1;
	return ivec2((p.x >> 1) + other * int(u_SpecularScale.z), p.y);
}

// These mirror sharply enough to need every pixel: water, crystals, almost perfect mirrors.
// On polished floors no difference could be seen.
bool NeedsAll(float surfaceClass, vec3 material, vec2 uv)
{
	return surfaceClass < 0.5 || Sharp(material) > 0.8 || (surfaceClass < 1.5 && IsCrystal(uv));
}

// How much a surface mirrors at this angle
float Fresnel(float surfaceClass, float slab, bool wet, float cosTheta)
{
	bool rough = surfaceClass > 2.5;
	bool ground = surfaceClass > 3.5;
	float f0 = surfaceClass < 0.5 ? 0.30 : (ground ? 0.28 : (rough ? mix(wet ? 0.35 : 0.20, wet ? 0.45 : 0.35, slab) : 0.35));
	return f0 + (1.0 - f0) * pow(1.0 - cosTheta, 3.0);
}

// How much each kind of surface shows: water and stone a lot, plants only a hint
float Gain(float surfaceClass, bool wet, bool object, bool glass)
{
	bool rough = surfaceClass > 2.5;
	bool ground = surfaceClass > 3.5;
	bool textured = surfaceClass > 1.5;
	return surfaceClass < 0.5 ? 3.0 : (ground ? 0.35 : (rough ? (wet ? 4.5 : 3.0) : (object ? 2.0 : (textured ? 1.3 : (glass ? 2.5 : 1.0)))));
}

// The same for something as smooth as a mirror
float MirrorStrength(bool metal, float cosTheta)
{
	float schlick = pow(1.0 - cosTheta, 4.0);
	return min(u_Color.x * 1.3, 1.0) * (metal ? 0.75 + 0.2 * schlick : 0.30 + 0.6 * schlick);
}

#if defined(SSR_TRACE)

out vec4 out_Glow;                  // linear depth, class + reflectivity

uniform samplerCube u_CubeMap;      // water: the surroundings, rendered from the closest point that has a cube map
uniform samplerCube u_CubeMapOld;   // the one before, while it fades out
uniform vec4 u_CubeMapInfo;         // origin, weight
uniform vec4 u_CubeMapOldInfo;
uniform samplerCube u_RoomMap;      // the same for metal, polish and glass: the room the camera is in
uniform samplerCube u_RoomMapOld;
uniform vec4 u_RoomMapInfo;
uniform vec4 u_RoomMapOldInfo;

#define NUM_STEPS 40
#define NUM_REFINE 5

// What a ray sees there. Blades, their glow and trail are drawn in front of the scene, the
// surface behind them does not look like that: every swing swept through all reflections.
// Only a ray that really hits a blade (saber) gets to see it.
vec3 SeenColor(vec2 uv, bool saber)
{
	vec2 at = ToTexture(uv);
	ivec2 size = textureSize(u_MaterialMap, 0);
	float z = texelFetch(u_MaterialMap, clamp(ivec2(at * vec2(size)), ivec2(0), size - 1), 0).z;
	return !saber && z > 0.01 && z < 0.5 ? textureLod(u_SceneMap, at, 0.0).rgb : textureLod(u_TextureMap, at, 0.0).rgb;
}

float LinearDepth(float d)
{
	return u_ViewInfo.y / mix(u_ViewInfo.x, 1.0, d);
}

float SceneDepth(vec2 uv)
{
	ivec2 size = textureSize(u_ScreenDepthMap, 0);
	return texelFetch(u_ScreenDepthMap, clamp(ivec2(ToTexture(uv) * vec2(size)), ivec2(0), size - 1), 0).r;
}

// x: scene and saber blades, y: the square around a blade, 1.0 where there is none
vec2 SceneDepths(vec2 uv)
{
	ivec2 size = textureSize(u_ScreenDepthMap, 0);
	return texelFetch(u_ScreenDepthMap, clamp(ivec2(ToTexture(uv) * vec2(size)), ivec2(0), size - 1), 0).rg;
}

bool IsBlade(vec2 depths)
{
	return depths.y < 1.0 && depths.x >= depths.y && LinearDepth(depths.x) - LinearDepth(depths.y) < 1.5;
}

// A blade is thin and has a see-through border, so the ray has to cross it exactly at the
// blade. The square around it only tells that one is near.
bool BladeHit(vec3 p0, vec3 delta, float t, float reach, float tMax, float squareDepth, out vec2 uv)
{
	uv = vec2(0.0);
	if (abs(delta.z) < 1e-7)
		return false;
	float at = (squareDepth - p0.z) / delta.z;
	for (int i = 0; i < 2; i++)
	{
		if (at <= 0.0 || at > tMax || abs(at - t) > reach)
			return false;
		uv = p0.xy + delta.xy * at;
		vec2 depths = SceneDepths(uv);
		if (depths.y >= 1.0)
			return false;
		if (i == 1)
			return IsBlade(depths);
		at = (depths.y - p0.z) / delta.z;
	}
	return false;
}

// Three patterns that hold each of 25 values once in every 5x5 pixels: SSR_BLUR always
// averages the full set, so no pattern is left. Interleaved gradient noise showed as vertical stripes at high r_ssrScale.
vec3 Noise(ivec2 p)
{
	int u = (p.x + 2 * p.y) % 5;
	int v = (2 * p.x + p.y) % 5;
	int w = (u + 2 * v) % 5;
	return (vec3(u * 5 + v, v * 5 + u, w * 5 + u) + 0.5) / 25.0;
}

vec3 ScenePosition(vec2 uv)
{
	vec2 ndc = uv * 2.0 - 1.0;
	return (u_ViewForward - u_ViewLeft * ndc.x + u_ViewUp * ndc.y) / u_ViewInfo.y * LinearDepth(SceneDepth(uv));
}

// Does the ray come from behind what the screen shows there? A window mirrors the outer side
// of its frame, and the screen only has the inner one: pieces of it lay on the glass like cards.
bool BackSide(vec2 uv, vec3 dir)
{
	vec2 texel = 1.0 / (vec2(textureSize(u_ScreenDepthMap, 0)) * u_NormalScale.xy);
	vec3 c = ScenePosition(uv);
	vec3 r = ScenePosition(uv + vec2(texel.x, 0.0)) - c;
	vec3 l = c - ScenePosition(uv - vec2(texel.x, 0.0));
	vec3 u = ScenePosition(uv + vec2(0.0, texel.y)) - c;
	vec3 d = c - ScenePosition(uv - vec2(0.0, texel.y));
	vec3 n = cross(dot(r, r) < dot(l, l) ? r : l, dot(u, u) < dot(d, d) ? u : d);
	if (dot(n, c) > 0.0)
		n = -n;
	return dot(n, dir) > 0.05 * length(n);
}

// returns how much the result in hitUV can be trusted
float Trace(vec3 relPos, float pixelDepth, vec3 normal, vec3 dir, float rayLength, int numSteps, float noise, bool glass, out vec2 hitUV, out bool blade)
{
	hitUV = vec2(0.0);
	blade = false;
	vec3 start = relPos + normal * (0.25 + pixelDepth * 0.002);
	vec3 forward = u_ViewForward / u_ViewInfo.y;

	// keep the end of the ray in front of the camera
	float maxDist = min(rayLength, u_ViewInfo.y * 0.9);
	float startZ = dot(start, forward);
	float dirZ = dot(dir, forward);
	// back to the camera, the fade at the end would throw the result away
	if (dirZ <= -0.45)
		return 0.0;
	if (dirZ < 0.0)
		maxDist = min(maxDist, (startZ - 4.5) / -dirZ);
	if (maxDist <= 1.0)
		return 0.0;

	// depth is linear in screen space, so the ray can be walked there directly
	vec4 clip0 = u_viewProjectionMatrix * vec4(u_ViewOrigin + start, 1.0);
	vec4 clip1 = u_viewProjectionMatrix * vec4(u_ViewOrigin + start + dir * maxDist, 1.0);
	vec3 p0 = clip0.xyz / clip0.w * 0.5 + 0.5;
	vec3 p1 = clip1.xyz / clip1.w * 0.5 + 0.5;
	vec3 delta = p1 - p0;

	// clip to the screen
	float tMax = 1.0;
	if (delta.x > 0.0) tMax = min(tMax, (1.0 - p0.x) / delta.x);
	if (delta.x < 0.0) tMax = min(tMax, -p0.x / delta.x);
	if (delta.y > 0.0) tMax = min(tMax, (1.0 - p0.y) / delta.y);
	if (delta.y < 0.0) tMax = min(tMax, -p0.y / delta.y);
	if (tMax <= 0.0)
		return 0.0;
	bool leavesScreen = tMax < 0.999;

	// something see-through (a saber blade) is in front of this pixel
	float startGap = LinearDepth(p0.z) - LinearDepth(SceneDepth(p0.xy));
	if (startGap > 4.0 + pixelDepth * 0.01)
		return 0.0;

	// only going from in front of a surface to behind it is a hit, rays that
	// pass behind a character have to come out on the other side first
	ivec2 depthSize = textureSize(u_ScreenDepthMap, 0);
	vec2 texel0 = (p0.xy * u_NormalScale.xy + u_NormalScale.zw) * vec2(depthSize);
	vec2 texelDelta = delta.xy * u_NormalScale.xy * vec2(depthSize);
	depthSize -= 1;
	bool inFront = true;
	float tPrev = 0.0;
	float t = 0.0;
	bool hit = false;
	for (int i = 0; i < numSteps; i++)
	{
		// denser near the surface
		float s = (float(i) + 0.35 + noise * 0.65) / float(numSteps);
		t = tMax * mix(s, s * s, 0.6);

		vec3 p = p0 + delta * t;
		vec2 depths = texelFetch(u_ScreenDepthMap, min(ivec2(texel0 + texelDelta * t), depthSize), 0).rg;
		float sceneRaw = depths.x;
		if (depths.y < 1.0 && BladeHit(p0, delta, t, (t - tPrev) * 1.3, tMax, depths.y, hitUV))
		{
			blade = true;
			break;
		}
		if (IsBlade(depths))
		{
			// what is behind the blade is unknown here, go on
		}
		else if (p.z > sceneRaw)
		{
			float rayZ = LinearDepth(p.z);
			float sceneZ = LinearDepth(sceneRaw);
			float prevZ = LinearDepth(p0.z + delta.z * tPrev);
			float thickness = 6.0 + sceneZ * 0.02 + abs(rayZ - prevZ) * 1.2;
			if (inFront && rayZ - sceneZ < thickness)
			{
				hit = true;
				break;
			}
			inFront = false;
		}
		else
		{
			inFront = true;
		}
		tPrev = t;
	}

	float weight = 1.0;

	if (blade)
	{
		// hitUV is exact already
	}
	else if (hit)
	{
		float lo = tPrev;
		float hi = t;
		for (int i = 0; i < NUM_REFINE; i++)
		{
			float mid = (lo + hi) * 0.5;
			vec3 p = p0 + delta * mid;
			if (p.z > SceneDepth(p.xy))
				hi = mid;
			else
				lo = mid;
		}
		vec3 p = p0 + delta * hi;
		hitUV = p.xy;

		// a real crossing ends up close to the surface, a jump behind an object does not
		float rayZ = LinearDepth(p.z);
		float gap = rayZ - LinearDepth(SceneDepth(p.xy));
		weight *= 1.0 - smoothstep(4.0 + rayZ * 0.01, 10.0 + rayZ * 0.03, gap);
		if (glass && BackSide(p.xy, dir))
			return 0.0;
	}
	else
	{
		// the sky the screen shows there is on the other side of the window
		if (glass)
			return 0.0;
		// the ray flew off into the sky
		vec3 p = p0 + delta * tMax;
		hitUV = p.xy;
		if (SceneDepth(clamp(hitUV, vec2(0.002), vec2(0.998))) < 0.99995 || dirZ < 0.0)
			return 0.0;
		if (leavesScreen)
			weight *= 0.8;
	}

	// fade out where the information ends
	vec2 edge = smoothstep(vec2(0.0), vec2(0.10, 0.10), hitUV) * (1.0 - smoothstep(vec2(0.90, 0.72), vec2(1.0), hitUV));
	weight *= edge.x * edge.y;
	// rays coming back to the camera would show the back side of things
	weight *= smoothstep(-0.45, -0.05, dirZ);

	return weight;
}

// What a matte surface sees where the ray finds nothing on the screen: about as
// much light as falls on it, which its own brightness gives away, mostly from above.
// Follows shadows and saber light by itself.
vec3 Surroundings(vec2 uv, vec4 mask, vec3 viewDir, vec3 dir, vec3 flatDir, float shine)
{
	vec2 texel = 1.0 / vec2(textureSize(u_SceneMap, 0));
	vec3 light = textureLod(u_SceneMap, ToTexture(uv), 0.0).rgb;
	float own = dot(light, vec3(0.2126, 0.7152, 0.0722));
	// a scorch mark says nothing about the light, neither here nor next to it: that made
	// dark rings around shots. The mark gets what the floor around it does.
	bool onMark = RawMask(uv).z < 0.0;
	vec3 here = light;
	float total = onMark ? 0.0 : 1.0;
	light *= total;
	for (int i = 0; i < 4; i++)
	{
		float a = float(i) * 1.5707963 + 0.4;
		vec2 tap = uv + vec2(cos(a), sin(a)) * texel * ((i & 1) == 0 ? 7.0 : 15.0) * (onMark ? 3.0 : 1.0);
		vec4 m = RawMask(tap);
		if (floor(m.w) != floor(mask.w) || abs(m.z - mask.z) > mask.z * 0.1 + 8.0)
			continue;
		light += textureLod(u_SceneMap, ToTexture(tap), 0.0).rgb;
		total += 1.0;
	}
	light = total > 0.0 ? light / total : here;
	// leaves shine on top, not in the dark gaps between them
	if (mask.w > 3.0)
	{
		float height = (own + 0.002) / (dot(light, vec3(0.2126, 0.7152, 0.0722)) + 0.002);
		light *= min(height * height, 3.0);
	}
	// saber glow in front of the surface is not light falling on it
	light /= 1.0 + 1.5 * dot(light, vec3(0.2126, 0.7152, 0.0722));
	// most of the texture's own colour goes, the light's tint stays a little
	light = mix(vec3(dot(light, vec3(0.2126, 0.7152, 0.0722))), light, mask.w < 3.0 || shine < 10.0 ? 0.8 : 0.4);
	// its own brightness says too little about the light on a dark stone wall
	if (mask.w > 3.0 && mask.w < 4.0)
		light *= 1.0 + 1.5 * exp(-12.0 * dot(light, vec3(0.2126, 0.7152, 0.0722)));
	float up = dir.z * 0.5 + 0.5;
	// and a bright spot above and ahead, which picks out the bumps that lean towards it
	vec2 ahead = viewDir.xy / max(length(viewDir.xy), 0.001);
	vec3 brightest = normalize(vec3(ahead * 0.7, 1.0));
	// mostly the bumps, or flat stone would get one big bright patch
	bool ground = mask.w > 4.0;
	float sharpness = ground ? 9.0 : 20.0;
	float glint = pow(max(dot(dir, brightest), 0.0), sharpness);
	float flatGlint = pow(max(dot(flatDir, brightest), 0.0), sharpness);
	glint = max(glint - flatGlint, 0.0) + (ground ? 0.10 : 0.35) * min(glint, flatGlint);
	if (mask.w < 3.0)
		return light * (0.2 + 1.2 * up * up + glint);
	return light * (0.1 + 0.6 * up * up + (ground ? 38.0 : shine) * glint);
}

// A polished floor is no mirror: the further away the reflected thing, the wider the
// area it is averaged over. Otherwise every thin bright edge on a wall becomes a long
// sharp line across the floor.
vec3 PolishedColor(vec2 hitUV, vec3 relPos, vec3 noise, float blur, bool saber)
{
	vec2 size = vec2(textureSize(u_TextureMap, 0));
	float hitDepth = LinearDepth(SceneDepth(hitUV));
	vec2 ndc = hitUV * 2.0 - 1.0;
	vec3 hitPos = (u_ViewForward - u_ViewLeft * ndc.x + u_ViewUp * ndc.y) / u_ViewInfo.y * hitDepth;
	float radius = clamp(distance(hitPos, relPos) / max(hitDepth, 1.0) * 0.022, 0.0, 0.03) * blur;
	vec2 scale = radius * vec2(1.0, size.x / size.y);

	vec3 sum = vec3(0.0);
	float total = 0.0;
	for (int i = 0; i < 16; i++)
	{
		float a = (float(i) + noise.x) * 2.3999632;
		vec2 uv = hitUV + vec2(cos(a), sin(a)) * sqrt((float(i) + noise.y) / 16.0) * scale;
		vec3 c = SeenColor(uv, saber);
		// small lights must not outshine everything around them
		float w = 1.0 / (1.0 + dot(c, vec3(0.2126, 0.7152, 0.0722)));
		sum += c * w;
		total += w;
	}
	return sum / total;
}

// What water mirrors where the ray finds nothing: a cube map rendered at load just above
// the water. Without one an even tone, the average of the top of the picture. Never
// something that changes only from left to right, that draws lines down the whole lake.
vec3 CubeColor(samplerCube cube, vec4 info, vec3 worldPos, vec3 dir, float reach, float lod)
{
	if (info.w <= 0.0)
		return vec3(0.0);
	// as if everything were that far away, so the picture shifts when walking along the shore
	vec3 offset = (worldPos - info.xyz) / reach;
	offset /= max(1.0, length(offset) / 0.5);
	return min(textureLod(cube, dir + offset, lod).rgb, vec3(8.0)) * info.w;
}

vec3 WaterSurroundings(vec3 worldPos, vec3 dir)
{
	// a wave never mirrors what is below the water
	dir = normalize(vec3(dir.xy, max(dir.z, 0.03)));
	if (u_CubeMapInfo.w + u_CubeMapOldInfo.w > 0.5)
		return CubeColor(u_CubeMap, u_CubeMapInfo, worldPos, dir, 1000.0, 2.0) +
			CubeColor(u_CubeMapOld, u_CubeMapOldInfo, worldPos, dir, 1000.0, 2.0);

	vec3 sum = vec3(0.0);
	for (int i = 0; i < 8; i++)
	{
		vec2 uv = vec2(0.08 + 0.28 * float(i & 3), i < 4 ? 0.95 : 0.80);
		sum += min(SeenColor(uv, false), vec3(1.0));
	}
	return sum / 8.0;
}

void main()
{
	out_Color = vec4(0.0);

	ivec2 pixel = ivec2(gl_FragCoord.xy);
	vec2 coords = var_TexCoords;
	bool spare = false;
	if (u_SpecularScale.x > 0.0)
	{
		int middle = int(u_SpecularScale.z);
		spare = pixel.x >= middle;
		int other = spare ? 1 : 0;
		pixel.x = (pixel.x - other * middle) * 2 + ((pixel.y + other + int(u_SpecularScale.y)) & 1);
		coords.x = (float(pixel.x) + 0.5) / (2.0 * u_SpecularScale.z);
	}

	vec4 mask = Mask(coords);
	out_Glow = vec4(mask.zw, 0.0, 0.0);
	if (mask.w <= 0.0)
		return;

	float surfaceClass = floor(mask.w);
	float reflectivity = fract(mask.w);
	if (reflectivity < 0.004)
		return;

	vec2 flatNormal;
	vec3 material = Material(coords, flatNormal);
	if (spare && !NeedsAll(surfaceClass, material, coords))
	{
		// SSR_BLUR leaves it out
		out_Color.a = -1.0;
		return;
	}

	vec3 normal = DecodeNormal(mask.xy);
	vec2 ndc = coords * 2.0 - 1.0;
	vec3 toPixel = (u_ViewForward - u_ViewLeft * ndc.x + u_ViewUp * ndc.y) / u_ViewInfo.y;
	// the mask has only half precision, but that is enough to tell if a saber blade is in front
	float pixelDepth = LinearDepth(SceneDepth(coords));
	if (abs(pixelDepth - mask.z) > mask.z * 0.01 + 0.1)
		pixelDepth = mask.z;
	vec3 relPos = toPixel * pixelDepth;
	vec3 viewDir = normalize(relPos);

	vec3 noise = Noise(pixel);

	bool rough = surfaceClass > 2.5;
	bool ground = surfaceClass > 3.5;
	bool textured = surfaceClass > 1.5;
	bool glass = surfaceClass > 0.5 && surfaceClass < 1.5 && reflectivity > 0.9;
	bool crystal = glass && IsCrystal(coords);
	// nothing averages the noise there, it showed as a grid of dots on doors and polished walls
	noise = mix(noise, vec3(0.5, 0.0, 0.5), smoothstep(0.0, 0.08, Sharp(material)));
	float follow = material.z * u_Color.w;
	// smooth enough to be a mirror
	float mirror = surfaceClass > 0.5 ? Mirror(material) : 0.0;
	vec3 flatDir = reflect(viewDir, material.z > 0.5 ? DecodeNormal(flatNormal) : normal);
	// railings, machines, ships and grates
	bool object = textured && !rough && reflectivity > 0.87;
	// concrete and stone slabs people walk on, tr_shader.cpp marks them by their reflectivity:
	// worn smooth, they mirror what stands on them instead of only catching some light
	float slab = rough && !ground ? smoothstep(0.93, 0.98, reflectivity) * smoothstep(0.7, 0.95, material.z > 0.5 ? DecodeNormal(flatNormal).z : normal.z) : 0.0;
	// WET: rock and floors of the crystal cave, 0.54 in tr_shader.cpp times 1.8 in ssrmask.glsl
	bool wet = rough && !ground && abs(reflectivity - 0.972) < 0.006;

	// no normal maps in the old art, so take the relief from the texture itself:
	// brighter is higher. With a normal map only a little of that is left
	if (textured)
	{
		// the texture is magnified up close, look further apart there
		vec2 px = clamp(450.0 / mask.z, 1.5, 5.0) / vec2(textureSize(u_SceneMap, 0));
		vec2 uv = ToTexture(coords);
		const vec3 luma = vec3(0.2126, 0.7152, 0.0722);
		float hx = log2((dot(textureLod(u_SceneMap, uv + vec2(px.x, 0.0), 0.0).rgb, luma) + 0.004) /
						(dot(textureLod(u_SceneMap, uv - vec2(px.x, 0.0), 0.0).rgb, luma) + 0.004));
		float hy = log2((dot(textureLod(u_SceneMap, uv + vec2(0.0, px.y), 0.0).rgb, luma) + 0.004) /
						(dot(textureLod(u_SceneMap, uv - vec2(0.0, px.y), 0.0).rgb, luma) + 0.004));
		vec3 slope = -normalize(u_ViewLeft) * clamp(hx, -2.0, 2.0) + normalize(u_ViewUp) * clamp(hy, -2.0, 2.0);
		slope -= normal * dot(slope, normal);
		// a black mark is no hole
		vec2 reach = px + 1.0 / vec2(textureSize(u_SceneMap, 0));
		reach /= u_NormalScale.xy;
		if (min(min(RawMask(coords + vec2(reach.x, 0.0)).z, RawMask(coords - vec2(reach.x, 0.0)).z),
				min(min(RawMask(coords + vec2(0.0, reach.y)).z, RawMask(coords - vec2(0.0, reach.y)).z),
				RawMask(coords).z)) < 0.0)
			slope = vec3(0.0);
		normal = normalize(normal - slope * (ground ? 0.60 : (rough ? mix(wet ? 0.28 : 0.25, wet ? 0.18 : 0.10, slab) : 0.10)) * (1.0 - 0.85 * follow) * smoothstep(0.0, 0.35, -dot(viewDir, normal)) / (1.0 + mask.z * 0.0015));
	}
	if (dot(viewDir, normal) > -0.02)
		normal = normalize(normal - viewDir * (dot(viewDir, normal) + 0.02));

	vec3 sheenDir = reflect(viewDir, normal);

	// everything but water and polish scatters the ray
	if (textured)
	{
		float a = noise.x * 6.2831853;
		// at a flat angle a small tilt already throws the ray far off
		float r = noise.y * smoothstep(-0.05, 0.35, -dot(viewDir, normal));
		vec3 t = normalize(cross(normal, abs(normal.z) < 0.9 ? vec3(0.0, 0.0, 1.0) : vec3(1.0, 0.0, 0.0)));
		vec3 b = cross(normal, t);
		normal = normalize(normal + (t * cos(a) + b * sin(a)) * r * (ground ? 0.10 : (rough ? mix(wet ? 0.04 : 0.07, 0.020, slab) : 0.035)) *
			mix(1.0, clamp((material.x - 0.06) / 0.36, 0.0, 2.0), follow) *
			// a thin bright saber blade would break up into single dots
			(1.0 - 0.9 * mirror));
	}

	vec3 dir = reflect(viewDir, normal);

	float cosTheta = clamp(-dot(viewDir, normal), 0.0, 1.0);
	float fresnel = Fresnel(surfaceClass, slab, wet, cosTheta);
	float gain = Gain(surfaceClass, wet, object, glass);

	vec2 hitUV;
	bool saber;
	if (fresnel * reflectivity * gain * u_Color.x < 0.004)
		return;
	float weight = Trace(relPos, pixelDepth, normal, dir, rough && slab < 0.5 ? 1500.0 : 4000.0, textured && slab < 0.5 && mirror < 0.3 ? 24 : NUM_STEPS, noise.z, glass && !crystal, hitUV, saber);
	vec3 color;
	if (((surfaceClass > 0.5 && surfaceClass < 1.5 && !crystal) || slab > 0.5 || mirror > 0.3) && weight > 0.0)
		color = PolishedColor(hitUV, relPos, noise, (glass ? 0.3 : 1.0) * mix(1.0, clamp((material.x - 0.06) / 0.36, 0.0, 1.5), follow), saber);
	else
		color = min(SeenColor(hitUV, saber), vec3(8.0));

	float hit = weight;
	vec3 hitColor = color;
	if (textured)
	{
		color = mix(min(Surroundings(coords, mask, viewDir, sheenDir, flatDir,
			// wet rock mirrors a lot already, more would turn its floors white
			wet ? mix(6.0, 1.5, slab) : 16.0), vec3(4.0)), color, weight);
		weight = 1.0;
	}
	else if (surfaceClass < 0.5)
	{
		color = mix(WaterSurroundings(u_ViewOrigin + relPos, dir), color, weight);
		// lights and lit walls stand out on the dark water
		float luma = dot(color, vec3(0.2126, 0.7152, 0.0722));
		color *= (1.5 + 1.5 * smoothstep(0.02, 0.30, luma)) / (1.0 + 2.5 * luma);
		weight = 1.0;
	}

	else if (crystal)
	{
		// facets that look back at the camera mirror what is behind it, only the cube map knows that
		vec3 worldPos = u_ViewOrigin + relPos;
		vec3 room = u_CubeMapInfo.w + u_CubeMapOldInfo.w > 0.5 ?
			CubeColor(u_CubeMap, u_CubeMapInfo, worldPos, dir, 500.0, 0.0) +
			CubeColor(u_CubeMapOld, u_CubeMapOldInfo, worldPos, dir, 500.0, 0.0) :
			WaterSurroundings(worldPos, dir);
		color = mix(room, color, weight);
		weight = 1.0;
	}

	// The screen has nothing to mirror here: take it from the cube map of the room
	bool polish = surfaceClass > 0.5 && surfaceClass < 1.5 && !crystal;
	float roomWeight = min(u_SpecularScale.w, 1.0) * (1.0 - hit) * (u_RoomMapInfo.w + u_RoomMapOldInfo.w);
	if ((polish || mirror > 0.0) && roomWeight > 0.0)
	{
		vec3 worldPos = u_ViewOrigin + relPos;
		// blurred: next to what the ray did find, a sharp picture taken from another point
		// lies on the floor like pieces of paper
		float lod = mix(3.0, clamp(material.x * 10.0, 3.0, 5.0), material.z);
		vec3 room = (CubeColor(u_RoomMap, u_RoomMapInfo, worldPos, dir, 500.0, lod) +
			CubeColor(u_RoomMapOld, u_RoomMapOldInfo, worldPos, dir, 500.0, lod)) /
			(u_RoomMapInfo.w + u_RoomMapOldInfo.w);
		// and no lit wall much brighter than the room is
		vec3 average = (CubeColor(u_RoomMap, u_RoomMapInfo, worldPos, dir, 500.0, 8.0) +
			CubeColor(u_RoomMapOld, u_RoomMapOldInfo, worldPos, dir, 500.0, 8.0)) /
			(u_RoomMapInfo.w + u_RoomMapOldInfo.w);
		const vec3 luma = vec3(0.2126, 0.7152, 0.0722);
		room *= min(1.0, (dot(average, luma) * 1.5 + 0.002) / (dot(room, luma) + 0.002)) * max(u_SpecularScale.w, 1.0);
		// looking straight at a window it would lie on it like a poster
		if (glass)
			roomWeight *= 0.5;
		hitColor = (hitColor * hit + room * roomWeight) / (hit + roomWeight);
		hit += roomWeight;
		if (polish)
		{
			color = hitColor;
			weight = hit;
		}
	}

	// metal colours what it mirrors
	if (follow * material.y > 0.0)
	{
		vec3 own = textureLod(u_SceneMap, ToTexture(coords), 0.0).rgb + 0.002;
		vec3 tint = mix(vec3(1.0), min(own / dot(own, vec3(0.2126, 0.7152, 0.0722)), vec3(2.0)), 0.7 * follow);
		color *= tint;
		hitColor *= mix(tint, vec3(1.0), 0.5);
		gain *= 1.0 + 0.6 * follow;
	}

	float alpha = clamp(weight * fresnel * reflectivity * gain * u_Color.x, 0.0,
		// more would hide the detail painted on a model
		surfaceClass < 0.5 ? 0.92 : (object ? 0.22 + 0.18 * follow * material.y : 1.0));
	// A mirror shows what the ray found and hides the blurry cube map reflection below. Where
	// the ray found nothing the cube map stays as it is.
	float cover = rough ? mix(0.25, 0.75, slab) : (textured ? 0.7 : (glass ? 0.5 : 1.0));
	if (mirror > 0.0)
	{
		float full = hit * MirrorStrength(material.y > 0.5, cosTheta);
		float mixed = mix(alpha, full, mirror);
		color = mix(color * alpha, hitColor * full, mirror) / max(mixed, 0.0001);
		alpha = mixed;
		cover = mix(cover, 1.0, mirror);
	}
	// almost a mirror, a bit of the crystal's own light shines through
	if (crystal)
	{
		alpha = min(u_Color.x * 1.6, 1.0) * (0.60 + 0.35 * pow(1.0 - cosTheta, 3.0));
		cover = 0.9;
	}
	// dark smoke in front hides the reflection as well
	if (surfaceClass > 0.5 && !glass)
	{
		const vec3 luma = vec3(0.2126, 0.7152, 0.0722);
		vec2 uv = ToTexture(coords);
		alpha *= min((dot(textureLod(u_TextureMap, uv, 0.0).rgb, luma) + 0.0005) /
			(dot(textureLod(u_SceneMap, uv, 0.0).rgb, luma) + 0.0005), 1.0);
	}
	// on matte surfaces the sheen adds to the texture instead of hiding it
	out_Color = vec4(color * alpha, alpha * cover);
}

#elif defined(SSR_BLUR)

void main()
{
	out_Color = vec4(0.0);

	ivec2 size = textureSize(u_TextureMap, 0);
	ivec2 center = ivec2(gl_FragCoord.xy);
	vec2 mask = texelFetch(u_ScreenDepthMap, PixelToSlot(center), 0).xy;
	if (mask.y <= 0.0)
		return;

	float surfaceClass = floor(mask.y);
	// water stays the clearest
	float falloff = surfaceClass < 0.5 ? 0.45 : (surfaceClass < 1.5 ? 0.30 : 0.16);

	// at a higher r_ssrScale the pixels are smaller: weigh them all alike, which evens out
	// the noise completely
	float scale = float(size.x) / float(textureSize(u_ScreenImageMap, 0).x);
	if (surfaceClass > 0.5)
		falloff *= 1.0 - 0.9 * smoothstep(0.25, 0.75, scale);
	// a mirror has no noise to hide
	vec2 flatNormal;
	vec3 material = Material(var_TexCoords, flatNormal);
	if (surfaceClass > 0.5 && surfaceClass < 1.5 && IsCrystal(var_TexCoords))
		falloff = 2.0;
	falloff = mix(falloff, 5.0, Sharp(material));

	// on matte surfaces every other pixel is empty
	int stride = u_SpecularScale.x > 0.0 && !NeedsAll(surfaceClass, material, var_TexCoords) ? 2 : 1;
	int first = stride == 2 ? (center.x + center.y + int(u_SpecularScale.y)) & 1 : 0;

	vec4 sum = vec4(0.0);
	float total = 0.0;
	for (int y = -2; y <= 2; y++)
	{
		for (int x = -2 + (stride == 2 ? (first + y) & 1 : 0); x <= 2; x += stride)
		{
			ivec2 p = center + ivec2(x, y);
			if (any(lessThan(p, ivec2(0))) || any(greaterThanEqual(p, size)))
				continue;
			p = PixelToSlot(p);
			vec2 m = texelFetch(u_ScreenDepthMap, p, 0).xy;
			if (m.y <= 0.0 || floor(m.y) != surfaceClass || abs(m.x - mask.x) > mask.x * 0.2 + 8.0)
				continue;
			vec4 c = texelFetch(u_TextureMap, p, 0);
			if (c.a < 0.0)
				continue;
			float w = exp(-float(x * x + y * y) * falloff);
			sum += c * w;
			total += w;
		}
	}
	out_Color = sum / max(total, 0.0001);
}

#else

uniform sampler2D u_SceneDepthMap;  // raw scene depth without saber blades

#define MAX_SABERS 16
uniform vec4 u_SaberBlades[MAX_SABERS * 3]; // base and radius of the core, tip and radius of the glow, colour. Relative to the camera
uniform vec4 u_SaberInfo;           // x: how many, y: how soft

// Keeps the part of the line where distance grows above zero. False: nothing is left
bool ClipLine(inout vec3 a, inout vec3 b, float distanceA, float distanceB)
{
	if (max(distanceA, distanceB) <= 0.0)
		return false;
	if (distanceA < 0.0)
		a = mix(b, a, distanceB / (distanceB - distanceA));
	else if (distanceB < 0.0)
		b = mix(a, b, distanceA / (distanceA - distanceB));
	return true;
}

// Light from a bright line seen by a surface that scatters its reflection. All sizes are
// angles, the reflected ray is at (0, 0). blur: how far the surface scatters in x and y.
float LineLight(vec2 a, vec2 b, vec2 blur, float radius)
{
	vec2 sigma = sqrt(blur * blur + radius * radius * 0.5);
	vec2 p = a / sigma;
	vec2 along = b / sigma - p;
	float len = max(length(along), 0.0001);
	along /= len;
	float start = dot(p, along);
	float side = p.x * along.y - p.y * along.x;
	// the wider it is scattered, the weaker it gets
	float width = 2.0 * radius * max(length(b - a), radius) / (max(len, radius / max(sigma.x, sigma.y)) * sigma.x * sigma.y);
	// tanh is close to the integral of the bell curve. Above about 40 the graphics card
	// returns no number at all, which made black holes in the picture
	vec2 ends = tanh(clamp(0.85 * vec2(start, start + len), -8.0, 8.0));
	return min(width * 0.4, 1.0) * exp(-0.5 * min(side * side, 100.0)) * 0.5 * (ends.y - ends.x);
}

// 0: something stands between the surface and the blade
float SaberVisible(vec3 from, vec3 to, float noise)
{
	const int STEPS = 10;
	vec2 size = vec2(textureSize(u_SceneDepthMap, 0));
	float stepLength = distance(from, to) / float(STEPS);
	float visible = 1.0;
	for (int i = 1; i <= STEPS; i++)
	{
		// the last one is the blade itself
		bool last = i == STEPS;
		vec3 p = mix(from, to, last ? 1.0 : (float(i) - noise) / float(STEPS));
		float z = dot(p, u_ViewForward) / u_ViewInfo.y;
		if (z < 1.0)
			continue;
		vec2 uv = vec2(-dot(p, u_ViewLeft) / dot(u_ViewLeft, u_ViewLeft), dot(p, u_ViewUp) / dot(u_ViewUp, u_ViewUp)) * u_ViewInfo.y / z * 0.5 + 0.5;
		if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0))))
			continue;
		float raw = texelFetch(u_SceneDepthMap, min(ivec2(ToTexture(uv) * size), ivec2(size) - 1), 0).r;
		float behind = z - u_ViewInfo.y / mix(u_ViewInfo.x, 1.0, raw);
		// Hidden behind its owner it still shines on the floor. That far behind something it
		// is in another room.
		if (last)
			visible *= 1.0 - smoothstep(50.0, 100.0, behind);
		else if (behind > 1.0 + z * 0.01 && behind < 12.0 + stepLength)
			return 0.0;
	}
	return visible;
}

// The rays of SSR_TRACE lose something as thin as a blade: it broke up into dots, and was gone
// outside of the screen. Where a blade is and how a surface scatters is known, so its
// reflection needs no search and has no noise.
vec3 SaberReflections(vec4 mask)
{
	float surfaceClass = floor(mask.w);
	float reflectivity = fract(mask.w);
	if (reflectivity < 0.004)
		return vec3(0.0);

	vec2 flatEncoded;
	vec3 material = Material(var_TexCoords, flatEncoded);
	vec3 normal = DecodeNormal(mask.xy);
	vec3 flatNormal = material.z > 0.5 ? DecodeNormal(flatEncoded) : normal;
	vec2 ndc = var_TexCoords * 2.0 - 1.0;
	vec3 pos = (u_ViewForward - u_ViewLeft * ndc.x + u_ViewUp * ndc.y) / u_ViewInfo.y * mask.z;
	vec3 viewDir = normalize(pos);

	// the same kinds of surfaces as in SSR_TRACE
	bool rough = surfaceClass > 2.5;
	bool ground = surfaceClass > 3.5;
	bool textured = surfaceClass > 1.5;
	bool water = surfaceClass < 0.5;
	bool glass = !textured && !water && reflectivity > 0.9;
	bool crystal = glass && IsCrystal(var_TexCoords);
	bool object = textured && !rough && reflectivity > 0.87;
	float slab = rough && !ground ? smoothstep(0.93, 0.98, reflectivity) * smoothstep(0.7, 0.95, flatNormal.z) : 0.0;
	bool wet = rough && !ground && abs(reflectivity - 0.972) < 0.006;
	float follow = material.z * u_Color.w;
	float mirror = water ? 0.0 : Mirror(material);

	// small bumps are part of the blur, or they would cut the line into pieces
	// (on water some of them stay, so it still ripples)
	normal = normalize(mix(normal, flatNormal, water ? 0.6 : 0.85));
	if (dot(viewDir, normal) > -0.02)
		normal = normalize(normal - viewDir * (dot(viewDir, normal) + 0.02));
	float cosTheta = clamp(-dot(viewDir, normal), 0.0, 1.0);

	float strength = min(Fresnel(surfaceClass, slab, wet, cosTheta) * reflectivity * Gain(surfaceClass, wet, object, glass) * u_Color.x,
		water ? 0.92 : (object ? 0.40 : 1.0));
	strength = mix(strength, MirrorStrength(material.y > 0.5, cosTheta), mirror);
	if (crystal)
		strength = min(u_Color.x * 1.6, 1.0) * 0.6;
	if (strength < 0.002)
		return vec3(0.0);

	float scatter = water ? 0.05 : (ground ? 0.30 : (rough ? mix(0.18, 0.09, slab) : (textured ? 0.11 : (glass ? 0.02 : 0.05))));
	scatter = mix(scatter, 0.02 + 0.30 * material.x, follow);
	// stone and dirt never get as clear as a polished floor, whatever their maps say
	if (rough && !wet)
		scatter = max(scatter, 0.14);
	float clear = 1.0 - smoothstep(0.06, 0.14, scatter);
	strength *= mix(rough ? 0.35 : 0.7, 1.0, clear);
	scatter *= u_SaberInfo.y;

	vec3 dir = reflect(viewDir, normal);
	vec3 side = normalize(cross(dir, normal));
	vec3 up = cross(side, dir);
	// at a flat angle a reflection is drawn out towards the viewer, not to the sides
	vec2 blur = scatter * vec2(max(cosTheta, 0.3), 1.0);

	ivec2 pixel = ivec2(gl_FragCoord.xy);
	// changes every frame, temporal anti-aliasing evens it out
	float noise = fract((float((pixel.x + 2 * pixel.y) % 5) + 0.5) / 5.0 + u_SpecularScale.y * 0.5);

	vec3 sum = vec3(0.0);
	int count = min(int(u_SaberInfo.x), MAX_SABERS);
	for (int i = 0; i < count; i++)
	{
		vec4 base = u_SaberBlades[i * 3];
		vec4 tip = u_SaberBlades[i * 3 + 1];
		vec3 a = base.xyz - pos;
		vec3 b = tip.xyz - pos;
		// only what is in front of the surface and ahead of the ray
		if (!ClipLine(a, b, dot(a, flatNormal), dot(b, flatNormal)) || !ClipLine(a, b, dot(a, dir) - 0.5, dot(b, dir) - 0.5))
			continue;

		vec2 inverse = 1.0 / max(vec2(dot(a, dir), dot(b, dir)), 0.25);
		vec2 a2 = vec2(dot(a, side), dot(a, up)) * inverse.x;
		vec2 b2 = vec2(dot(b, side), dot(b, up)) * inverse.y;
		vec2 line = (b2 - a2) / (blur + 0.001);
		float t = clamp(-dot(a2 / (blur + 0.001), line) / max(dot(line, line), 0.000001), 0.0, 1.0);
		float closest = mix(inverse.x, inverse.y, t);

		// On clear surfaces the white core stays narrower than physics wants, or the glow
		// around it would swallow it
		vec3 light = vec3(mix(1.0, 3.5, clear)) * LineLight(a2, b2, blur * mix(1.0, 0.4, clear), base.w * 0.8 * closest) +
			u_SaberBlades[i * 3 + 2].rgb * LineLight(a2, b2, blur, tip.w * 0.6 * closest);
		if (max(light.r, max(light.g, light.b)) * strength < 0.002)
			continue;

		// the point on the blade, t is measured on the screen of the surface
		float at = t * inverse.y / closest;
		sum += light * SaberVisible(pos + flatNormal * 0.5, pos + mix(a, b, at), noise);
	}

	// metal colours what it mirrors
	if (follow * material.y > 0.0)
	{
		vec3 own = textureLod(u_SceneMap, ToTexture(var_TexCoords), 0.0).rgb + 0.002;
		sum *= mix(vec3(1.0), min(own / dot(own, vec3(0.2126, 0.7152, 0.0722)), vec3(2.0)), 0.5 * follow);
	}
	return sum * strength;
}

void main()
{
	out_Color = vec4(0.0);

	vec4 mask = Mask(var_TexCoords);
	if (mask.w <= 0.0)
		return;

	float surfaceClass = floor(mask.w);
	vec2 size = vec2(textureSize(u_TextureMap, 0));
	vec2 p = var_TexCoords * size - 0.5;
	ivec2 base = ivec2(floor(p));
	vec2 f = p - vec2(base);

	// smooth, but never across the edge of the surface
	vec4 sum = vec4(0.0);
	float total = 0.0;
	for (int i = 0; i < 4; i++)
	{
		ivec2 o = ivec2(i & 1, i >> 1);
		ivec2 q = clamp(base + o, ivec2(0), ivec2(size) - 1);
		vec2 m = texelFetch(u_ScreenDepthMap, PixelToSlot(q), 0).xy;
		if (m.y <= 0.0 || floor(m.y) != surfaceClass)
			continue;
		vec2 bilinear = mix(1.0 - f, f, vec2(o));
		float w = (bilinear.x * bilinear.y + 0.001) / (0.05 + abs(m.x - mask.z) / mask.z);
		sum += texelFetch(u_TextureMap, q, 0) * w;
		total += w;
	}
	if (total > 0.0)
		out_Color = sum / total;

	// Smooth spots shine, rough ones don't. Here and not in SSR_TRACE, to keep every scratch sharp
	vec2 flatNormal;
	vec3 material = Material(var_TexCoords, flatNormal);
	float follow = material.z * u_Color.w;
	if (follow > 0.0)
	{
		float shine = mix(1.0, clamp(exp2((0.42 - material.x) * 3.5), 0.2, 1.9), follow);
		// a mirror already is as strong as it should be
		shine = mix(shine, 1.0, Mirror(material));
		out_Color *= min(shine, 0.97 / max(out_Color.a, 0.001));
	}

	if (u_SaberInfo.x > 0.0)
		out_Color.rgb += SaberReflections(mask);

	// Glitter where a wave tips towards the light above and ahead. Done here because it
	// needs the full resolution. As bright as what the water mirrors, so none in the dark.
	if (surfaceClass < 0.5 && out_Color.a > 0.001)
	{
		vec3 normal = DecodeNormal(mask.xy);
		vec2 ndc = var_TexCoords * 2.0 - 1.0;
		vec3 viewDir = normalize(u_ViewForward - u_ViewLeft * ndc.x + u_ViewUp * ndc.y);
		vec2 ahead = viewDir.xy / max(length(viewDir.xy), 0.001);
		vec3 dir = reflect(viewDir, normal);
		vec3 flatDir = reflect(viewDir, vec3(0.0, 0.0, 1.0));
		// the light is always a bit higher than the mirrored view, or steep views would get none
		vec3 light = normalize(vec3(ahead, 0.0) * length(flatDir.xy) + vec3(0.0, 0.0, flatDir.z + 0.17));
		float glint = pow(max(dot(dir, light), 0.0), 500.0);
		// looking down, every flat spot would light up: a grid of bright patches
		glint *= 1.0 - smoothstep(0.25, 0.60, flatDir.z);
		vec3 mirrored = out_Color.rgb / out_Color.a;
		out_Color.rgb += (mirrored * 4.0 + vec3(0.10, 0.12, 0.13)) * glint * min(u_Color.x * 2.0, 1.0);
	}

	// The reflections are soft and cover the texture, so they get its fine detail back: as
	// much brighter or darker as this pixel is next to those around it. Exactly as much on
	// stone, the texture keeps its contrast then, with reflections or without.
	if (surfaceClass > 1.5 && mask.z > 0.0)
	{
		const vec3 luma = vec3(0.2126, 0.7152, 0.0722);
		vec2 uv = ToTexture(var_TexCoords);
		vec2 px = clamp(1500.0 / mask.z, 2.0, 8.0) / vec2(textureSize(u_SceneMap, 0));
		float own = dot(textureLod(u_SceneMap, uv, 0.0).rgb, luma);
		float around = own;
		for (int i = 0; i < 8; i++)
		{
			float a = float(i) * 0.7853982;
			around += dot(textureLod(u_SceneMap, uv + vec2(cos(a), sin(a)) * px * ((i & 1) == 0 ? 1.0 : 0.5), 0.0).rgb, luma);
		}
		around /= 9.0;
		// not around scorch marks, that would draw a ring
		vec2 reach = px / u_NormalScale.xy;
		if (min(min(RawMask(var_TexCoords + vec2(reach.x, 0.0)).z, RawMask(var_TexCoords - vec2(reach.x, 0.0)).z),
				min(min(RawMask(var_TexCoords + vec2(0.0, reach.y)).z, RawMask(var_TexCoords - vec2(0.0, reach.y)).z),
				RawMask(var_TexCoords).z)) >= 0.0)
		{
			float detail = (own + 0.002) / (around + 0.002);
			detail = surfaceClass > 2.5 ? clamp(detail, 0.45, 1.7) : clamp(sqrt(detail), 0.65, 1.25);
			// a mirror shows the room, not its own texture
			out_Color.rgb *= mix(detail, 1.0, 0.8 * Mirror(material));
		}
	}

	// fog in front of the surface hides its reflections too
	if (u_FogColorMask.w > 0.0)
	{
		vec2 slope = (var_TexCoords * 2.0 - 1.0) * vec2(length(u_ViewLeft), length(u_ViewUp)) / u_ViewInfo.y;
		float d = mask.z * length(vec3(slope, 1.0)) * u_FogColorMask.w;
		out_Color *= exp(-d * d);
	}

	// It covers the surface, not the flashes and sparks in front, so take away only from the
	// surface. Water and glass are see-through themselves and not in u_SceneMap.
	bool seeThrough = surfaceClass < 0.5 || (surfaceClass < 1.5 && fract(mask.w) > 0.9);
	if (!seeThrough && mod(u_Color.y, 2.0) > 0.5)
	{
		out_Color.rgb -= out_Color.a * textureLod(u_SceneMap, ToTexture(var_TexCoords), 0.0).rgb;
		out_Color.a = 0.0;
		if (u_Color.y > 3.5)
			out_Color.rgb *= clamp(textureLod(u_BlendMap, ToTexture(var_TexCoords), 0.0).a, 0.0, 1.0);
	}
	// Water mirrors nearly everything away, so put back what is in front of it. The scene got
	// brighter there from sabers and sparks, darker behind smoke. A blade also outshines the
	// water, or both together would be a wide white bar.
	else if (seeThrough && mod(u_Color.y, 4.0) > 1.5 && u_Color.z < 0.5 && out_Color.a > 0.0)
	{
		vec2 uv = ToTexture(var_TexCoords);
		vec3 water = textureLod(u_WaterSceneMap, uv, 0.0).rgb;
		vec3 now = textureLod(u_BlendMap, uv, 0.0).rgb;
		vec3 light = max(now - water, vec3(0.0));
		vec3 dim = min((now + 0.002) / (water + 0.002), vec3(1.0));
		float outshine = out_Color.a * min(max(light.r, max(light.g, light.b)), 1.0);
		out_Color = vec4((out_Color.rgb + water * (1.0 - out_Color.a)) * dim * (1.0 - outshine) + light, 1.0);
	}

	if (u_Color.z > 1.5)
	{
		out_Color = vec4(out_Color.rgb * 4.0, 1.0);
	}
	else if (u_Color.z > 0.5)
	{
		// water blue, polished white, metal purple, stone orange, ground green
		vec3 c = surfaceClass < 0.5 ? vec3(0.0, 0.4, 1.0) : (surfaceClass < 1.5 ? vec3(1.0) :
			(surfaceClass < 2.5 ? vec3(0.7, 0.0, 1.0) : (surfaceClass < 3.5 ? vec3(1.0, 0.5, 0.0) : vec3(0.0, 1.0, 0.0))));
		out_Color = vec4(c * fract(mask.w) + out_Color.rgb, 1.0);
	}
}
#endif
