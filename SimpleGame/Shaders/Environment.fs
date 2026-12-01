#version 330 core
uniform float u_Time;
uniform int u_Fire;
in vec2 v_Uv;
in vec3 v_Position;
layout(location = 0) out vec4 FragColor;
void main()
{
	if (u_Fire == 1)
	{
		float sway = sin(v_Uv.y * 10.0 - u_Time * 7.0) * 0.10 * v_Uv.y;
		float width = (1.0 - v_Uv.y) * 0.45;
		float edge = abs(v_Uv.x - 0.5 + sway);
		float body = 1.0 - smoothstep(width * 0.5, width + 0.03, edge);
		float flicker = 0.8 + 0.1 * sin(u_Time * 13.0 + v_Uv.y * 19.0);
		FragColor = vec4(1.0, 0.25 + 0.65 * (1.0 - v_Uv.y), 0.08, body * flicker * (1.0 - v_Uv.y));
	}
	else
	{
		float swell = sin(dot(v_Position.xy, vec2(0.28, 0.16)) + u_Time * 0.8);
		float phase = dot(v_Position.xy, vec2(0.18, 1.6)) - u_Time * 1.4 + swell;
		float crest = pow(0.5 + 0.5 * sin(phase), 10.0);
		// Fade narrow highlights as they approach the pixel sampling limit.
		float detail = 1.0 - smoothstep(0.45, 1.4, fwidth(phase));
		float glint = crest * detail * (0.18 + 0.14 * swell);
		FragColor = vec4(0.59, 0.80, 0.84, glint);
	}
}
