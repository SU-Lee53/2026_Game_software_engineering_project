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
		float flicker = 0.8 + 0.2 * sin(u_Time * 13.0 + v_Uv.y * 19.0);
		FragColor = vec4(1.0, 0.25 + 0.65 * (1.0 - v_Uv.y), 0.08, body * flicker * (1.0 - v_Uv.y));
	}
	else
	{
		float wave = sin(v_Position.x * 1.5 + v_Position.y * 0.6 + u_Time * 1.8);
		float ripple = sin(v_Position.y * 3.0 - u_Time * 2.2 + wave);
		float glint = pow(0.5 + 0.5 * ripple, 14.0);
		FragColor = vec4(vec3(0.08, 0.27, 0.35) + wave * 0.025 + glint * vec3(0.22, 0.28, 0.3), 1.0);
	}
}
