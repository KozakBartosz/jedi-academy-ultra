/*[Vertex]*/
out vec2 var_TexCoords;

void main()
{
	vec2 position = vec2(2.0 * float(gl_VertexID & 2) - 1.0, 4.0 * float(gl_VertexID & 1) - 1.0);
	gl_Position = vec4(position, 0.0, 1.0);
	var_TexCoords = position * 0.5 + vec2(0.5);
}

/*[Fragment]*/
// Temporal anti-aliasing. Each frame is drawn shifted by part of a pixel, and the last ones
// together make a smooth picture that does not flicker. When the 3D view is smaller than the
// screen, they are joined in the size of the screen: over time every pixel there gets its own detail.
uniform sampler2D u_TextureMap;     // this frame
uniform sampler2D u_ScreenImageMap; // all the frames before
uniform sampler2D u_ScreenDepthMap;

uniform mat4 u_ModelViewProjectionMatrix; // position relative to the camera -> last frame
uniform vec4 u_Color;               // xy: shift of this frame in pixels, z: 1 if there are frames before, w: how many times bigger the result is
uniform vec4 u_NormalScale;         // view -> texture coordinates, scale and offset
uniform vec4 u_OutputBox;           // the view in the result, in pixels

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

// bright pixels must not outweigh all the others
vec3 Compress(vec3 c)
{
	c = max(c, vec3(0.0));
	return c / (1.0 + max(c.r, max(c.g, c.b)));
}

vec3 Expand(vec3 c)
{
	return c / max(1.0 - max(c.r, max(c.g, c.b)), 0.001);
}

vec3 ToYCoCg(vec3 c)
{
	return vec3(dot(c, vec3(0.25, 0.5, 0.25)), dot(c, vec3(0.5, 0.0, -0.5)), dot(c, vec3(-0.25, 0.5, -0.25)));
}

vec3 FromYCoCg(vec3 c)
{
	return vec3(c.x + c.y - c.z, c.x + c.z, c.x - c.y - c.z);
}

// bicubic, plain filtering would blur the picture more with every frame
vec3 History(vec2 position, vec2 size)
{
	vec2 center = floor(position - 0.5) + 0.5;
	vec2 f = position - center;
	vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
	vec2 w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
	vec2 w2 = f * (0.5 + f * (2.0 - 1.5 * f));
	vec2 w3 = f * f * (-0.5 + 0.5 * f);
	vec2 w12 = w1 + w2;
	vec2 p0 = (center - 1.0) / size;
	vec2 p3 = (center + 2.0) / size;
	vec2 p12 = (center + w2 / w12) / size;

	vec4 sum = vec4(0.0);
	sum += vec4(textureLod(u_ScreenImageMap, vec2(p12.x, p0.y), 0.0).rgb, 1.0) * (w12.x * w0.y);
	sum += vec4(textureLod(u_ScreenImageMap, vec2(p0.x, p12.y), 0.0).rgb, 1.0) * (w0.x * w12.y);
	sum += vec4(textureLod(u_ScreenImageMap, p12, 0.0).rgb, 1.0) * (w12.x * w12.y);
	sum += vec4(textureLod(u_ScreenImageMap, vec2(p3.x, p12.y), 0.0).rgb, 1.0) * (w3.x * w12.y);
	sum += vec4(textureLod(u_ScreenImageMap, vec2(p12.x, p3.y), 0.0).rgb, 1.0) * (w12.x * w3.y);
	return max(sum.rgb / sum.a, vec3(0.0));
}

// towards the middle of the box until it is inside
vec3 Clip(vec3 color, vec3 middle, vec3 extent)
{
	vec3 offset = color - middle;
	vec3 units = abs(offset) / max(extent, vec3(0.0001));
	return middle + offset / max(1.0, max(units.x, max(units.y, units.z)));
}

void main()
{
	vec2 size = vec2(textureSize(u_TextureMap, 0));
	ivec2 low = ivec2(u_NormalScale.zw * size + 0.5);
	ivec2 high = low + ivec2(u_NormalScale.xy * size + 0.5) - 1;
	vec2 here = (u_NormalScale.zw + (gl_FragCoord.xy - u_OutputBox.xy) / u_OutputBox.zw * u_NormalScale.xy) * size;
	ivec2 pixel = ivec2(here);
	vec2 inside = here - vec2(pixel) - 0.5;
	float sharpness = 2.3 * u_Color.w * u_Color.w;

	// soft: as wide as the pixels of this frame. sharp: only as wide as those of the result
	vec3 soft = vec3(0.0);
	vec3 sharp = vec3(0.0);
	float softTotal = 0.0;
	float sharpTotal = 0.0;
	vec3 mean = vec3(0.0);
	vec3 square = vec3(0.0);
	float depth = 2.0;
	ivec2 closest = ivec2(0);
	for (int y = -1; y <= 1; y++)
	{
		for (int x = -1; x <= 1; x++)
		{
			ivec2 o = ivec2(x, y);
			ivec2 p = clamp(pixel + o, low, high);
			vec3 c = ToYCoCg(Compress(texelFetch(u_TextureMap, p, 0).rgb));
			vec2 d = vec2(o) - u_Color.xy - inside;
			float w = exp(-2.3 * dot(d, d));
			soft += c * w;
			softTotal += w;
			w = exp(-sharpness * dot(d, d));
			sharp += c * w;
			sharpTotal += w;
			mean += c;
			square += c * c;

			float z = texelFetch(u_ScreenDepthMap, p, 0).r;
			if (z < depth)
			{
				depth = z;
				closest = o;
			}
		}
	}
	soft /= softTotal;
	sharp /= sharpTotal;
	mean /= 9.0;
	vec3 extent = sqrt(max(square / 9.0 - mean * mean, vec3(0.0))) * 1.25;

	out_Color = vec4(Expand(FromYCoCg(soft)), 1.0);
	if (u_Color.z == 0.0)
		return;

	// where this was in the last frame. The weapon in front of the eyes moves along with them
	vec2 motion = vec2(0.0);
	if (depth >= 0.3)
	{
		vec2 uv = ((vec2(pixel + closest) + 0.5) / size - u_NormalScale.zw) / u_NormalScale.xy;
		vec2 ndc = uv * 2.0 - 1.0;
		float z = 1.0 / mix(u_ViewInfo.x, 1.0, depth);
		vec4 last = u_ModelViewProjectionMatrix *
			vec4((u_ViewForward - u_ViewLeft * ndc.x + u_ViewUp * ndc.y) * z, 1.0);
		if (last.w <= 0.0)
			return;
		motion = (last.xy / last.w * 0.5 + 0.5 - uv) * u_OutputBox.zw;
	}

	vec2 position = gl_FragCoord.xy + motion;
	if (any(lessThan(position, u_OutputBox.xy)) || any(greaterThan(position, u_OutputBox.xy + u_OutputBox.zw)))
		return;

	vec3 history = ToYCoCg(Compress(History(position, vec2(textureSize(u_ScreenImageMap, 0)))));
	vec3 clipped = Clip(history, mean, extent);
	float change = distance(history, clipped);

	// Whoever the camera follows stays in place while the world moves behind them
	if (dot(motion, motion) > 0.25)
	{
		vec3 still = ToYCoCg(Compress(texelFetch(u_ScreenImageMap, ivec2(gl_FragCoord.xy), 0).rgb));
		vec3 stillClipped = Clip(still, mean, extent);
		float stillChange = distance(still, stillClipped);
		if (stillChange < change * 0.5)
		{
			clipped = stillClipped;
			change = stillChange;
		}
	}

	// A small pixel counts little in the frames that saw nothing close to its middle,
	// unless what was there before is gone
	change = clamp(change * 8.0, 0.0, 1.0);
	float seen = u_Color.w > 1.0 ? mix(min(sharpTotal, 1.0), 1.0, change) : 1.0;
	vec3 result = mix(clipped, mix(sharp, soft, change), (0.09 + 0.16 * change) * seen);
	result = Expand(max(FromYCoCg(result), vec3(0.0)));
	// one broken pixel would spread and never go away
	if (all(lessThan(result, vec3(1000.0))))
		out_Color.rgb = result;
}
