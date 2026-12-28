/*[Vertex]*/
out vec2 var_ScreenTex;

void main()
{
	vec2 position = vec2(2.0 * float(gl_VertexID & 2) - 1.0, 4.0 * float(gl_VertexID & 1) - 1.0);
	gl_Position = vec4(position, 0.0, 1.0);
	var_ScreenTex = position * 0.5 + vec2(0.5);
}

/*[Fragment]*/
// What is bright enough to glow: lamps, windows, sabers and shots
uniform sampler2D u_ScreenImageMap;
uniform sampler2D u_LevelsMap;    // exposure, see ADAPT in calclevels4x.glsl
uniform float u_BloomStrength;

in vec2 var_ScreenTex;

out vec4 out_Color;

void main()
{
	vec3 color = max(textureLod(u_ScreenImageMap, var_ScreenTex, 0.0).rgb, vec3(0.0));
	// what looks bright to eyes used to the place
	color *= exp2(texture(u_LevelsMap, vec2(0.5)).r * 8.0 - 4.0);
	float brightness = max(color.r, max(color.g, color.b));

	// starts softly, so nothing pops in and out
	const float threshold = 0.7;
	const float knee = 0.25;
	float soft = clamp(brightness - threshold + knee, 0.0, 2.0 * knee);
	float over = max(soft * soft / (4.0 * knee), brightness - threshold);

	// a tiny very bright spot would flicker
	color *= over / max(brightness, 0.0001);
	color /= max(1.0, max(color.r, max(color.g, color.b)) * 0.5);

	out_Color = vec4(color * u_BloomStrength, 1.0);
}
