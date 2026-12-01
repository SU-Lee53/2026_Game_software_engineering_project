#version 330 core
uniform sampler2D u_Scene;
uniform vec2 u_Texel;
uniform float u_Damage;
in vec2 v_UV;
flat in vec3 v_TimeTint;
flat in float v_Saturation;
layout(location = 0) out vec4 FragColor;

vec3 Bright(vec2 uv)
{
	vec3 color = texture(u_Scene, uv).rgb;
	return max(color - vec3(0.68), vec3(0.0));
}

void main()
{
	vec3 center = texture(u_Scene, v_UV).rgb;
	vec3 north = texture(u_Scene, v_UV + vec2(0.0, u_Texel.y)).rgb;
	vec3 south = texture(u_Scene, v_UV - vec2(0.0, u_Texel.y)).rgb;
	vec3 east = texture(u_Scene, v_UV + vec2(u_Texel.x, 0.0)).rgb;
	vec3 west = texture(u_Scene, v_UV - vec2(u_Texel.x, 0.0)).rgb;
	float edge = length(north - south) + length(east - west);
	vec3 color = mix(center, (center * 4.0 + north + south + east + west) / 8.0, smoothstep(0.2, 0.9, edge) * 0.7);
	vec3 bloom = max(center - vec3(0.68), vec3(0.0)) * 0.2;
	for (int i = 1; i <= 2; ++i)
	{
		vec2 offset = u_Texel * float(i) * 2.5;
		bloom += (Bright(v_UV + offset) + Bright(v_UV - offset) + Bright(v_UV + vec2(offset.x, -offset.y)) + Bright(v_UV + vec2(-offset.x, offset.y))) * 0.099;
	}
	color += bloom * 0.65;
	color = pow(max(color, vec3(0.0)), vec3(0.91));
	float luminance = dot(color, vec3(0.2126, 0.7152, 0.0722));
	color = mix(vec3(luminance), color, v_Saturation);
	color = color * vec3(0.97, 1.015, 1.045) + vec3(0.008, 0.006, 0.003);
	color *= v_TimeTint;
	vec2 position = v_UV * 2.0 - 1.0;
	float edgeShade = smoothstep(0.3, 1.55, dot(position, position));
	color *= 1.0 - edgeShade * 0.2;
	color = mix(color, vec3(0.65, 0.06, 0.035), edgeShade * u_Damage * 0.48);
	FragColor = vec4(color, 1.0);
}
