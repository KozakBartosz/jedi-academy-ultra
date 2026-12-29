/*[Vertex]*/
out vec2 var_TexCoords;

void main()
{
	vec2 position = vec2(2.0 * float(gl_VertexID & 2) - 1.0, 4.0 * float(gl_VertexID & 1) - 1.0);
	gl_Position = vec4(position, 0.0, 1.0);
	var_TexCoords = position * 0.5 + vec2(0.5);
}

/*[Fragment]*/
// Ground truth ambient occlusion (Jimenez et al. 2016): finds out for each pixel how
// much of the space above it is covered by nearby geometry.
// GTAO_TRACE and GTAO_BLUR work at half resolution, GTAO_APPLY blends over the scene
uniform sampler2D u_TextureMap;     // GTAO_BLUR, GTAO_APPLY: occlusion, linear depth
uniform sampler2D u_ScreenImageMap; // GTAO_BLUR: scene colour
uniform sampler2D u_ScreenDepthMap; // raw scene depth, GTAO_TRACE: at half resolution

uniform vec4 u_Color;               // x: strength, y: radius
uniform vec4 u_NormalScale;         // view -> texture coordinates, scale and offset
uniform vec4 u_SpecularScale;       // x: 1 if only every other pixel is traced, y: which ones
uniform vec4 u_FogColorMask;        // GTAO_BLUR: colour and density of the fog that covers the whole map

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

vec2 ToTexture(vec2 uv)
{
	return clamp(uv, vec2(0.0), vec2(1.0)) * u_NormalScale.xy + u_NormalScale.zw;
}

float ViewDepth(vec2 uv)
{
	ivec2 size = textureSize(u_ScreenDepthMap, 0);
	float d = texelFetch(u_ScreenDepthMap, clamp(ivec2(ToTexture(uv) * vec2(size)), ivec2(0), size - 1), 0).r;
	return u_ViewInfo.y / mix(u_ViewInfo.x, 1.0, d);
}

#if defined(GTAO_TRACE)

#define NUM_SLICES 2
#define NUM_STEPS 6
#define PI 3.14159265

vec2 g_tanHalfFov;
// view coordinates -> pixel of the depth, and from there to the slope of the ray through it
vec2 g_low, g_high;
vec2 g_toRay, g_rayOffset;

// x right, y up, z forward. p: pixel of the depth, the position belongs to its middle,
// anywhere else flat floors get stripes
vec3 PixelPos(vec2 p)
{
	p = floor(clamp(p, g_low, g_high));
	float d = texelFetch(u_ScreenDepthMap, ivec2(p), 0).r;
	return vec3(p * g_toRay + g_rayOffset, 1.0) * (u_ViewInfo.y / mix(u_ViewInfo.x, 1.0, d));
}

float FastAcos(float x)
{
	float a = abs(x);
	float r = (-0.156583 * a + PI * 0.5) * sqrt(1.0 - a);
	return x >= 0.0 ? r : PI - r;
}

void main()
{
	g_tanHalfFov = vec2(length(u_ViewLeft), length(u_ViewUp)) / u_ViewInfo.y;

	vec2 size = vec2(textureSize(u_ScreenDepthMap, 0));
	vec2 perView = size * u_NormalScale.xy;
	g_low = u_NormalScale.zw * size;
	g_high = min(g_low + perView, size - 1.0);
	g_toRay = 2.0 / perView * g_tanHalfFov;
	g_rayOffset = ((1.0 - 2.0 * g_low) / perView - 1.0) * g_tanHalfFov;

	ivec2 pixel = ivec2(gl_FragCoord.xy);
	vec2 coords = var_TexCoords;
	if (u_SpecularScale.x > 0.0)
	{
		// the others follow in the next frame. The traced ones are stored side by side
		pixel.x = pixel.x * 2 + ((pixel.y + int(u_SpecularScale.y)) & 1);
		coords.x = (float(pixel.x) + 0.5) / float(u_SpecularScale.z);
	}
	// Start from the middle of a depth pixel. The middle row of a target with an odd height
	// falls right between two of them, there rounding picked the same pixel for the center and
	// its neighbour, which left no normal and drew a dark line across the screen.
	vec2 center = floor(ToTexture(coords) * size + 0.01) + 0.5;
	vec3 pos = PixelPos(center);
	out_Color = vec4(1.0, pos.z, 0.0, 0.0);

	float fade = 1.0 - smoothstep(2000.0, 4000.0, pos.z);
	if (fade <= 0.0)
		return;

	// of the neighbours on both sides take the one on the same surface
	vec3 l = pos - PixelPos(center - vec2(1.0, 0.0));
	vec3 r = PixelPos(center + vec2(1.0, 0.0)) - pos;
	vec3 b = pos - PixelPos(center - vec2(0.0, 1.0));
	vec3 t = PixelPos(center + vec2(0.0, 1.0)) - pos;
	vec3 dx = abs(l.z) < abs(r.z) ? l : r;
	vec3 dy = abs(b.z) < abs(t.z) ? b : t;
	vec3 normal = normalize(cross(dy, dx));
	vec3 view = -normalize(pos);
	if (dot(normal, view) < 0.0)
		normal = -normal;

	float radius = u_Color.y;
	vec2 screenRadius = radius * 0.5 / (pos.z * g_tanHalfFov);
	// close to the camera the samples would get too far apart
	float limit = min(1.0, 0.15 / screenRadius.y);
	screenRadius *= limit;
	radius *= limit;
	screenRadius *= perView;
	if (screenRadius.y < 2.0)
		return;

	// 4x4 pattern, the blur is just as big and evens it out
	ivec2 cell = pixel & 3;
	float sliceNoise = (float((((cell.x ^ cell.y) << 2) | cell.x) & 15) + 0.5) / 16.0;
	float stepNoise = (float((cell.y - cell.x) & 3) + 0.5) / 4.0;

	// the depth buffer is not exact, so start a little in front of the surface
	pos *= 0.999;

	float visibility = 0.0;
	for (int s = 0; s < NUM_SLICES; s++)
	{
		float phi = (float(s) + sliceNoise) * PI / float(NUM_SLICES);
		vec2 omega = vec2(cos(phi), sin(phi));

		vec3 direction = vec3(omega, 0.0);
		vec3 ortho = direction - view * dot(direction, view);
		vec3 axis = normalize(cross(ortho, view));
		vec3 projected = normal - axis * dot(normal, axis);
		float projectedLength = max(length(projected), 0.0001);
		float cosN = clamp(dot(projected, view) / projectedLength, -1.0, 1.0);
		float n = sign(dot(ortho, projected)) * FastAcos(cosN);

		vec2 lowHorizon = vec2(cos(n + PI * 0.5), cos(n - PI * 0.5));
		vec2 horizon = lowHorizon;

		for (int i = 0; i < NUM_STEPS; i++)
		{
			float d = (float(i) + stepNoise) / float(NUM_STEPS);
			vec2 offset = omega * screenRadius * d * d + omega * 1.5;

			vec3 a = PixelPos(center + offset) - pos;
			vec3 c = PixelPos(center - offset) - pos;
			vec2 dist = vec2(length(a), length(c));
			vec2 weight = clamp(1.4 - 1.4 * dist * dist / (radius * radius), 0.0, 1.0);
			vec2 cosH = vec2(dot(a, view), dot(c, view)) / max(dist, vec2(0.0001));
			horizon = max(horizon, mix(lowHorizon, cosH, weight));
		}

		float h0 = -FastAcos(clamp(horizon.y, -1.0, 1.0));
		float h1 = FastAcos(clamp(horizon.x, -1.0, 1.0));
		float sinN = sin(n);
		float arc = (cosN + 2.0 * h0 * sinN - cos(2.0 * h0 - n)) * 0.25 +
					(cosN + 2.0 * h1 * sinN - cos(2.0 * h1 - n)) * 0.25;
		visibility += projectedLength * arc;
	}
	visibility = clamp(visibility / float(NUM_SLICES), 0.03, 1.0);
	out_Color.x = mix(1.0, visibility, fade);
}

#elif defined(GTAO_HALVE_DEPTH)

void main()
{
	// y: no saber blade here, ssrmask.glsl adds them
	out_Color = vec4(texelFetch(u_ScreenDepthMap, ivec2(gl_FragCoord.xy) * int(u_Color.x), 0).r, 1.0, 1.0, 1.0);
}

#elif defined(GTAO_COPY_DEPTH)

void main()
{
	ivec2 size = textureSize(u_ScreenDepthMap, 0);
	gl_FragDepth = texelFetch(u_ScreenDepthMap, clamp(ivec2(ToTexture(var_TexCoords) * vec2(size)), ivec2(0), size - 1), 0).r;
	out_Color = vec4(0.0);
}

#elif defined(GTAO_BLUR)

void main()
{
	ivec2 size = textureSize(u_TextureMap, 0);
	ivec2 center = ivec2(gl_FragCoord.xy);
	bool sparse = u_SpecularScale.x > 0.0;
	float z = texelFetch(u_TextureMap, center, 0).y;
	if (sparse)
	{
		// not every pixel has a depth of its own there. The same as in GTAO_TRACE
		vec2 depthSize = vec2(textureSize(u_ScreenDepthMap, 0));
		float d = texelFetch(u_ScreenDepthMap, ivec2(ToTexture(var_TexCoords) * depthSize + 0.01), 0).r;
		z = u_ViewInfo.y / mix(u_ViewInfo.x, 1.0, d);
	}
	int stride = sparse ? 2 : 1;
	float tolerance = z * 0.01 + 1.0 + min(abs(dFdx(z)) + abs(dFdy(z)), z * 0.02) * 2.0;

	float sum = 0.0;
	float total = 0.0;
	for (int y = -2; y < 2; y++)
	{
		int first = sparse ? (center.x + center.y + y + int(u_SpecularScale.y)) & 1 : 0;
		for (int x = first - 2; x < 2; x += stride)
		{
			ivec2 p = clamp(center + ivec2(x, y), ivec2(0), size - 1);
			if (sparse)
				p.x >>= 1;
			vec2 s = texelFetch(u_TextureMap, p, 0).xy;
			float w = max(0.0, 1.0 - abs(s.y - z) / tolerance) + 0.0001;
			sum += s.x * w;
			total += w;
		}
	}
	float ao = pow(sum / total, 1.6 * u_Color.x);

	// lamps and saber blades give light, they are not lit
	vec3 scene = textureLod(u_ScreenImageMap, ToTexture(var_TexCoords), 0.0).rgb;
	ao = mix(ao, 1.0, smoothstep(0.35, 1.0, max(scene.r, max(scene.g, scene.b))));

	// the scene already has its fog, darken only the part of the colour that is not fog
	if (u_FogColorMask.w > 0.0)
	{
		vec2 slope = (var_TexCoords * 2.0 - 1.0) * vec2(length(u_ViewLeft), length(u_ViewUp)) / u_ViewInfo.y;
		float d = z * length(vec3(slope, 1.0)) * u_FogColorMask.w;
		float clear = exp(-d * d);
		const vec3 luma = vec3(0.2126, 0.7152, 0.0722);
		float fog = dot(u_FogColorMask.rgb, luma) * (1.0 - clear);
		ao = mix(1.0, ao, min(clear, clamp(1.0 - fog / max(dot(scene, luma), 0.0001), 0.0, 1.0)));
	}

	out_Color = vec4(ao, z, 0.0, 0.0);
}

#else

void main()
{
	float z = ViewDepth(var_TexCoords);
	vec2 size = vec2(textureSize(u_TextureMap, 0));
	vec2 p = var_TexCoords * size - 0.5;
	ivec2 base = ivec2(floor(p));
	vec2 f = p - vec2(base);

	float sum = 0.0;
	float total = 0.0;
	for (int i = 0; i < 4; i++)
	{
		ivec2 o = ivec2(i & 1, i >> 1);
		vec2 s = texelFetch(u_TextureMap, clamp(base + o, ivec2(0), ivec2(size) - 1), 0).xy;
		vec2 bilinear = mix(1.0 - f, f, vec2(o));
		float w = (bilinear.x * bilinear.y + 0.001) / (0.02 + abs(s.y - z) / z);
		sum += s.x * w;
		total += w;
	}
	out_Color = vec4(vec3(sum / total), 1.0);
}
#endif
