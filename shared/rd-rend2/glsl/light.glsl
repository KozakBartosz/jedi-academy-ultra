/*[Vertex]*/
out vec2 var_TexCoords;

void main()
{
	vec2 position = vec2(2.0 * float(gl_VertexID & 2) - 1.0, 4.0 * float(gl_VertexID & 1) - 1.0);
	gl_Position = vec4(position, 0.0, 1.0);
	var_TexCoords = position * 0.5 + vec2(0.5);
}

/*[Fragment]*/
// Light bounced off walls and floors (GI_TRACE, GI_APPLY) and light in the air (AIR_TRACE,
// AIR_APPLY). Traced at half resolution, made smooth with LIGHT_BLUR and LIGHT_SPREAD and
// added to the scene.
uniform sampler2D u_TextureMap;     // GI_TRACE: small copy of the scene, the others: light, linear depth
uniform sampler2D u_ScreenImageMap; // GI_APPLY: the scene
uniform sampler2D u_ScreenDepthMap; // raw scene depth
uniform sampler3D u_VolumetricLightMap; // AIR_TRACE: light grid of the map
uniform sampler2DArrayShadow u_ShadowMap; // AIR_TRACE: sun shadows

uniform vec4 u_Color;               // x: strength, AIR_TRACE: scale, y: radius, or step, AIR_TRACE: strength, z: noise offset, w: AIR_TRACE: 1 if the light grid is linear, GI_TRACE: number of slices
uniform vec4 u_BaseColor;           // AIR_TRACE: colour of the sun, w: 1 if it has shadows
uniform vec4 u_NormalScale;         // view -> texture coordinates, scale and offset
uniform vec4 u_FogColorMask;        // GI_APPLY: colour and density of the fog that covers the whole map
uniform vec3 u_LightForward;        // AIR_TRACE: towards the sun
uniform vec3 u_LightGridOrigin;
uniform vec3 u_LightGridCellInverseSize; // here for the whole grid, not for one cell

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

#define PI 3.14159265

vec2 ToTexture(vec2 uv)
{
	return clamp(uv, vec2(0.0), vec2(1.0)) * u_NormalScale.xy + u_NormalScale.zw;
}

float RawDepth(vec2 uv)
{
	ivec2 size = textureSize(u_ScreenDepthMap, 0);
	return texelFetch(u_ScreenDepthMap, clamp(ivec2(ToTexture(uv) * vec2(size)), ivec2(0), size - 1), 0).r;
}

float ViewDepth(vec2 uv)
{
	return u_ViewInfo.y / mix(u_ViewInfo.x, 1.0, RawDepth(uv));
}

// 4x4 pattern, LIGHT_BLUR is just as big and evens it out
float Noise()
{
	ivec2 p = ivec2(gl_FragCoord.xy);
	int a = ((p.x ^ p.y) & 1) * 8 + (p.y & 1) * 4 + (((p.x ^ p.y) >> 1) & 1) * 2 + ((p.y >> 1) & 1);
	return fract((float(a) + 0.5) / 16.0 + u_Color.z);
}

#if defined(GI_TRACE)

#define NUM_STEPS 7

vec2 g_tanHalfFov;

// x right, y up, z forward
vec3 ViewPos(vec2 uv)
{
	vec2 size = vec2(textureSize(u_ScreenDepthMap, 0));
	uv = ((floor(ToTexture(uv) * size) + 0.5) / size - u_NormalScale.zw) / u_NormalScale.xy;
	return vec3((uv * 2.0 - 1.0) * g_tanHalfFov, 1.0) * ViewDepth(uv);
}

float FastAcos(float x)
{
	float a = abs(x);
	float r = (-0.156583 * a + PI * 0.5) * sqrt(1.0 - a);
	return x >= 0.0 ? r : PI - r;
}

vec3 Light(vec2 uv)
{
	vec3 c = textureLod(u_TextureMap, ToTexture(uv), 0.0).rgb;
	// A lamp may light its surroundings, but not like the sun. Each colour on its own:
	// what is so bright that it looks white should give white light.
	return c / (1.0 + 0.7 * c);
}

void main()
{
	g_tanHalfFov = vec2(length(u_ViewLeft), length(u_ViewUp)) / u_ViewInfo.y;

	vec2 size = vec2(textureSize(u_ScreenDepthMap, 0));
	vec2 px = 1.0 / (size * u_NormalScale.xy);
	vec2 center = ((floor(ToTexture(var_TexCoords) * size + 0.01) + 0.5) / size - u_NormalScale.zw) / u_NormalScale.xy;
	vec3 pos = ViewPos(center);
	out_Color = vec4(0.0, 0.0, 0.0, pos.z);

	float fade = 1.0 - smoothstep(2500.0, 4000.0, pos.z);
	if (fade <= 0.0)
		return;

	// of the neighbours on both sides take the one on the same surface
	vec3 l = pos - ViewPos(center - vec2(px.x, 0.0));
	vec3 r = ViewPos(center + vec2(px.x, 0.0)) - pos;
	vec3 b = pos - ViewPos(center - vec2(0.0, px.y));
	vec3 t = ViewPos(center + vec2(0.0, px.y)) - pos;
	vec3 dx = abs(l.z) < abs(r.z) ? l : r;
	vec3 dy = abs(b.z) < abs(t.z) ? b : t;
	vec3 normal = normalize(cross(dy, dx));
	vec3 view = -normalize(pos);
	if (dot(normal, view) < 0.0)
		normal = -normal;

	float radius = u_Color.y;
	vec2 screenRadius = radius * 0.5 / (pos.z * g_tanHalfFov);
	screenRadius *= min(1.0, 0.45 / screenRadius.y);
	if (screenRadius.y < px.y * 3.0)
		return;

	float sliceNoise = Noise();
	float stepNoise = fract(sliceNoise * 4.0 + 0.125);

	pos *= 0.999;

	vec3 light = vec3(0.0);
	int slices = int(u_Color.w);
	for (int s = 0; s < slices; s++)
	{
		float phi = (float(s) + sliceNoise) * PI / float(slices);
		vec2 omega = vec2(cos(phi), sin(phi));

		vec3 direction = vec3(omega, 0.0);
		vec3 ortho = direction - view * dot(direction, view);
		vec3 axis = normalize(cross(ortho, view));
		vec3 projected = normal - axis * dot(normal, axis);
		float projectedLength = max(length(projected), 0.0001);
		float cosN = clamp(dot(projected, view) / projectedLength, -1.0, 1.0);
		float n = sign(dot(ortho, projected)) * FastAcos(cosN);
		float sinN = sin(n);

		for (int side = 0; side < 2; side++)
		{
			float sgn = side == 0 ? 1.0 : -1.0;
			float low = cos(n + sgn * PI * 0.5);
			float horizon = low;
			float h = sgn * FastAcos(clamp(horizon, -1.0, 1.0));
			float open = 2.0 * h * sinN - cos(2.0 * h - n);

			// what covers more of the space above sends its light from there
			for (int i = 0; i < NUM_STEPS; i++)
			{
				float d = (float(i) + stepNoise) / float(NUM_STEPS);
				vec2 uv = center + sgn * (omega * screenRadius * d * d + omega * px * 1.5);
				if (any(notEqual(clamp(uv, 0.0, 1.0), uv)))
					break;

				vec3 a = ViewPos(uv) - pos;
				float dist = length(a);
				float weight = clamp(1.4 - 1.4 * dist * dist / (radius * radius), 0.0, 1.0);
				float cosH = mix(low, dot(a, view) / max(dist, 0.0001), weight);
				if (cosH <= horizon)
					continue;

				horizon = cosH;
				h = sgn * FastAcos(clamp(horizon, -1.0, 1.0));
				float left = 2.0 * h * sinN - cos(2.0 * h - n);
				light += Light(uv) * max(open - left, 0.0) * 0.25 * projectedLength;
				open = left;
			}
		}
	}
	out_Color.rgb = min(light / float(slices), vec3(2.0)) * fade;
}

#elif defined(AIR_TRACE)

#define NUM_STEPS 20
#define MAX_DISTANCE 2200.0

struct Light
{
	vec4 origin;
	vec3 color;
	float radius;
};

layout(std140) uniform Lights
{
	mat4 u_ShadowMvp;
	mat4 u_ShadowMvp2;
	mat4 u_ShadowMvp3;
	int u_NumLights;
	Light u_Lights[32];
};

bool InCascade(mat4 mvp, vec4 position, out vec3 coords)
{
	vec4 p = mvp * position;
	coords = p.xyz / p.w * 0.5 + 0.5;
	return all(lessThan(abs(coords - vec3(0.5)), vec3(0.49)));
}

float Sun(vec3 position)
{
	vec4 p = vec4(position, 1.0);
	vec3 c;
	if (InCascade(u_ShadowMvp, p, c))
		return texture(u_ShadowMap, vec4(c.xy, 0.0, c.z));
	if (InCascade(u_ShadowMvp2, p, c))
		return texture(u_ShadowMap, vec4(c.xy, 1.0, c.z));
	if (InCascade(u_ShadowMvp3, p, c))
	{
		vec2 edge = smoothstep(vec2(0.35), vec2(0.49), abs(c.xy - 0.5));
		return texture(u_ShadowMap, vec4(c.xy, 2.0, c.z)) * (1.0 - max(edge.x, edge.y));
	}
	return 0.0;
}

// integral of (a - s^2 / r^2)^2
float Falloff(float a, float r2, float s)
{
	float s2 = s * s / r2;
	return s * (a * a + s2 * (-2.0 / 3.0 * a + 0.2 * s2));
}

void main()
{
	vec2 ndc = var_TexCoords * 2.0 - 1.0;
	vec3 ray = (u_ViewForward - u_ViewLeft * ndc.x + u_ViewUp * ndc.y) / u_ViewInfo.y;
	float z = ViewDepth(var_TexCoords);
	float scale = length(ray);
	vec3 direction = ray / scale;
	float end = z * scale;
	float range = min(end, MAX_DISTANCE);
	float noise = Noise();

	vec3 sun = u_BaseColor.rgb;
	if (u_BaseColor.a > 0.0)
	{
		// brighter towards the sun
		const float g = 0.7;
		float d = 1.0 + g * g - 2.0 * g * dot(direction, u_LightForward);
		sun *= 0.2 + 0.06 * (1.0 - g * g) / (d * sqrt(d));
	}

	vec3 light = vec3(0.0);
	for (int i = 0; i < NUM_STEPS; i++)
	{
		// close together near the camera
		float f = (float(i) + noise) / float(NUM_STEPS);
		float t = range * f * f;
		vec3 p = u_ViewOrigin + direction * t;

		vec3 cell = (p - u_LightGridOrigin) * u_LightGridCellInverseSize;
		vec4 grid = vec4(0.0);
		if (all(equal(clamp(cell, 0.0, 1.0), cell)))
			grid = texture(u_VolumetricLightMap, cell);
		// what is brighter than its surroundings glows, the same haze everywhere would just look washed out
		vec3 c = grid.rgb * (0.1 + 0.9 * grid.a);
		if (u_Color.w == 0.0)
			c *= grid.rgb;
		if (u_BaseColor.a > 0.0)
			c += sun * Sun(p);

		light += c * f * exp(-t / 1200.0);
	}
	light *= 2.0 * range / float(NUM_STEPS) * u_Color.x;
	// a little light in all of the air is only a grey veil that takes away the dark, keep
	// what stands out: the air around lamps and fires, windows, rays of the sun
	float most = max(light.r, max(light.g, light.b));
	light *= most / (most + 0.22);

	// moving lights: sabers, shots and explosions
	vec3 moving = vec3(0.0);
	for (int i = 0; i < min(u_NumLights, 32); i++)
	{
		vec3 toLight = u_Lights[i].origin.xyz - u_ViewOrigin;
		float middle = dot(toLight, direction);
		// lightsabers (power above 1) reach across the room, the glow stays around the blade
		float r = u_Lights[i].radius * (abs(u_Lights[i].origin.w) > 1.0 ? 0.16 : 0.7);
		float r2 = r * r;
		float a = 1.0 - (dot(toLight, toLight) - middle * middle) / r2;
		if (a <= 0.0)
			continue;
		float extent = r * sqrt(a);
		float from = max(-middle, -extent);
		float to = min(end - middle, extent);
		if (to > from)
			moving += u_Lights[i].color * (Falloff(a, r2, to) - Falloff(a, r2, from));
	}

	light = (light + moving * 1.2 * u_Color.x) * u_Color.y;
	// never a white wall, what is behind stays visible
	light /= 1.0 + max(light.r, max(light.g, light.b)) * 3.5;
	out_Color = vec4(light, z);
}

#elif defined(LIGHT_BLUR) || defined(LIGHT_SPREAD)

void main()
{
	ivec2 size = textureSize(u_TextureMap, 0);
	ivec2 center = ivec2(gl_FragCoord.xy);
	float z = texelFetch(u_TextureMap, center, 0).a;
	float slope = min(abs(dFdx(z)) + abs(dFdy(z)), z * 0.02) * 2.0;

	vec3 sum = vec3(0.0);
	float total = 0.0;
#if defined(LIGHT_BLUR)
	float tolerance = z * 0.02 + 1.0 + slope;
	for (int y = -2; y < 2; y++)
	{
		for (int x = -2; x < 2; x++)
		{
			vec4 s = texelFetch(u_TextureMap, clamp(center + ivec2(x, y), ivec2(0), size - 1), 0);
			float w = max(0.0, 1.0 - abs(s.a - z) / tolerance) + 0.0001;
#else
	int distance = int(u_Color.y);
	float tolerance = z * 0.02 + 1.0 + slope * u_Color.y;
	for (int y = -1; y <= 1; y++)
	{
		for (int x = -1; x <= 1; x++)
		{
			vec4 s = texelFetch(u_TextureMap, clamp(center + ivec2(x, y) * distance, ivec2(0), size - 1), 0);
			float w = max(0.0, 1.0 - abs(s.a - z) / tolerance) + 0.0001;
			w *= (x == 0 ? 2.0 : 1.0) * (y == 0 ? 2.0 : 1.0);
#endif
			sum += s.rgb * w;
			total += w;
		}
	}
	out_Color = vec4(sum / total, z);
}

#else

// full resolution, does not mix near and far
vec3 Upsample(float z)
{
	ivec2 size = textureSize(u_TextureMap, 0);
	vec2 p = var_TexCoords * vec2(size) - 0.5;
	ivec2 base = ivec2(floor(p));
	vec2 f = p - vec2(base);

	vec3 sum = vec3(0.0);
	float total = 0.0;
	for (int i = 0; i < 4; i++)
	{
		ivec2 o = ivec2(i & 1, i >> 1);
		vec4 s = texelFetch(u_TextureMap, clamp(base + o, ivec2(0), size - 1), 0);
		vec2 bilinear = mix(1.0 - f, f, vec2(o));
		float w = (bilinear.x * bilinear.y + 0.001) / (0.02 + abs(s.a - z) / z);
		sum += s.rgb * w;
		total += w;
	}
	return sum / total;
}

void main()
{
	float z = ViewDepth(var_TexCoords);
	vec3 light = Upsample(z);

#if defined(GI_APPLY)
	if (RawDepth(var_TexCoords) >= 1.0)
	{
		out_Color = vec4(0.0);
		return;
	}

	// The light of the map already has plain grey light from everywhere, more of it would
	// only make the picture brighter. Colours are what it lacks.
	light -= min(light.r, min(light.g, light.b)) * 0.6;

	// Nobody knows the colour of the paint, only how it looks lit: half of the colour may be
	// that of the lamp. A dark spot is taken for one in shadow, where bounced light shows.
	const vec3 luma = vec3(0.2126, 0.7152, 0.0722);
	vec3 scene = max(texelFetch(u_ScreenImageMap, ivec2(gl_FragCoord.xy), 0).rgb, vec3(0.0));
	float bright = dot(scene, luma);
	vec3 paint = (mix(scene, vec3(bright), 0.5) + 0.01) / (bright + 0.3);
	light *= paint * u_Color.x * 3.0;
	// all channels alike, to keep the colour
	light /= 1.0 + max(light.r, max(light.g, light.b));
	// lamps are not lit
	light *= 1.0 - smoothstep(0.5, 1.2, bright);

	if (u_FogColorMask.w > 0.0)
	{
		vec2 slope = (var_TexCoords * 2.0 - 1.0) * vec2(length(u_ViewLeft), length(u_ViewUp)) / u_ViewInfo.y;
		float d = z * length(vec3(slope, 1.0)) * u_FogColorMask.w;
		light *= exp(-d * d);
	}
#endif

	out_Color = vec4(light, 0.0);
}
#endif
