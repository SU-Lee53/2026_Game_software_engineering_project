#version 330 core
uniform float u_Time;
uniform int u_Effect;
uniform vec4 u_WaterBounds;
in vec2 v_Uv;
in vec3 v_Position;
in vec4 v_Color;
layout(location = 0) out vec4 FragColor;
void main()
{
	if (u_Effect == 2)
	{
		vec2 p = 2.0 * v_Uv - 1.0;
		float contour = dot(p, p) + 0.10 * sin(5.1 * p.x + 2.7 * p.y) * cos(4.2 * p.y);
		float density = 1.0 - smoothstep(0.05, 1.0, contour);
		FragColor = vec4(v_Color.rgb * (0.94 + 0.10 * p.y), v_Color.a * density);
	}
	else if (u_Effect == 1)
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
		vec2 p = v_Position.xy;
		float swell = sin(dot(p, vec2(0.28, 0.16)) + u_Time * 0.8);
		float phase = dot(p, vec2(0.38, 1.72)) - u_Time * 1.45 + swell;
		float chop = sin(dot(p, vec2(1.13, -0.51)) + u_Time * 1.18);
		float crest = pow(0.5 + 0.5 * sin(phase + 0.65 * chop), 9.0);
		float glint = crest * smoothstep(-0.35, 0.88, chop + 0.32 * swell)
			* (1.0 - smoothstep(0.45, 1.4, fwidth(phase)));
		vec2 toBank = u_WaterBounds.zw - abs(p - u_WaterBounds.xy);
		float distanceToBank = max(0.0, min(toBank.x, toBank.y));
		float wash = 0.72 + 0.44 * sin(u_Time * 1.54 + swell) + 0.12 * chop;
		float foamWidth = max(fwidth(distanceToBank), 0.08);
		float foam = (1.0 - smoothstep(0.08, 0.19 + foamWidth, abs(distanceToBank - wash)))
			* (0.52 + 0.30 * chop);
		float highlight = max(glint, foam);
		vec3 water = mix(vec3(0.12, 0.36, 0.42), vec3(0.74, 0.90, 0.87), highlight);
		FragColor = vec4(water, 0.14 + 0.58 * highlight);
	}
}
