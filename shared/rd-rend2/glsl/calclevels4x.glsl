/*[Vertex]*/
in vec3 attr_Position;
in vec4 attr_TexCoord0;

uniform mat4 u_ModelViewProjectionMatrix;

out vec2 var_TexCoords;

void main()
{
	gl_Position = u_ModelViewProjectionMatrix * vec4(attr_Position, 1.0);
	var_TexCoords = attr_TexCoord0.st;
}

/*[Fragment]*/
// Eye adaptation. FIRST_PASS: brightness of the scene, then averaged down to one pixel.
// ADAPT moves the exposure slowly from what it was to what that brightness needs.
uniform sampler2D u_TextureMap;
uniform vec2 u_InvTexRes;

in vec2 var_TexCoords;

out vec4 out_Color;

#if defined(ADAPT)
uniform sampler2D u_LevelsMap;     // exposure of the last frame
uniform vec4 u_Color;              // x: seconds since then, y: strength, z: 1 to get there at once
uniform vec2 u_AutoExposureMinMax; // limits of the exposure in stops
uniform vec3 u_ToneMinAvgMaxLinear;

void main()
{
	// x: average of the logarithm of the brightness, y: average of the brightness itself, which
	// notices a bright yard with dark corners, z: how much of the picture is so bright that it
	// turns into a white spot
	vec3 levels = texture(u_TextureMap, vec2(0.5)).xyz;
	float average = mix(levels.x * 20.0 - 10.0, log2(max(levels.y * 4.0, 0.001)), 0.5);

	// Between these two limits nothing has to change. Snow should stay white, so a bright scene is
	// darkened less than it could be
	float wanted = max(-1.9 - average, 0.0) - max(average + 1.1, 0.0) * 0.4 - levels.z * 4.0;
	float limitLow = u_AutoExposureMinMax.x + log2(u_ToneMinAvgMaxLinear.y);
	float limitHigh = u_AutoExposureMinMax.y + log2(u_ToneMinAvgMaxLinear.y);
	wanted = clamp(wanted, limitLow, limitHigh) * u_Color.y;

	float old = texture(u_LevelsMap, vec2(0.5)).r * 8.0 - 4.0;
	// eyes get used to bright light sooner than to the dark
	float seconds = wanted < old ? 1.1 : 2.0;
	float exposure = mix(wanted, old, u_Color.z > 0.0 ? 0.0 : exp(-u_Color.x / seconds));
	out_Color = vec4(vec3(exposure / 8.0 + 0.5), 1.0);
}

#elif defined(FIRST_PASS)
void main()
{
	const vec3 luma = vec3(0.2126, 0.7152, 0.0722);
	float bright = max(dot(luma, texture(u_TextureMap, var_TexCoords).rgb), 0.000001);
	out_Color = vec4(clamp(log2(bright), -10.0, 10.0) * 0.05 + 0.5, min(bright * 0.25, 1.0), clamp(bright - 0.9, 0.0, 1.0), 1.0);
}

#else
void main()
{
	vec3 sum = vec3(0.0);
	for (int y = 0; y < 4; y++)
		for (int x = 0; x < 4; x++)
			sum += texture(u_TextureMap, var_TexCoords + u_InvTexRes * (vec2(x, y) - 1.5)).xyz;
	out_Color = vec4(sum * 0.0625, 1.0);
}
#endif
