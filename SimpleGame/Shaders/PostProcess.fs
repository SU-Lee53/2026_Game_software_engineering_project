#version 330 core
uniform sampler2D u_Scene;
uniform sampler2D u_Depth;
uniform bool u_FilterEdges;
uniform float u_CloudTime;
uniform vec2 u_Texel;
uniform float u_Damage;
in vec2 v_UV;
flat in vec3 v_TimeTint;
flat in float v_Saturation;
in vec3 v_WorldMidplane;
flat in vec3 v_DepthAxis;
flat in vec2 v_UnitUV;
flat in float v_Daylight;
layout(location = 0) out vec4 FragColor;

vec3 Bright(vec2 uv)
{
	vec3 color = texture(u_Scene, uv).rgb;
	return max(color - vec3(0.68), vec3(0.0));
}

float CellNoise(vec2 cell)
{
	vec3 p = fract(vec3(cell.xyx) * vec3(0.1031, 0.11369, 0.13787));
	p += dot(p, p.yzx + 19.19);
	return fract((p.x + p.y) * p.z);
}

float CloudNoise(vec2 p)
{
	vec2 cell = floor(p);
	vec2 t = fract(p);
	t = t * t * (3.0 - 2.0 * t);
	return mix(mix(CellNoise(cell), CellNoise(cell + vec2(1, 0)), t.x),
		mix(CellNoise(cell + vec2(0, 1)), CellNoise(cell + 1.0), t.x), t.y);
}

float Horizon(float centerDepth, vec2 offset, float depthSpan, float radius)
{
	float dz = (centerDepth - texture(u_Depth, v_UV + offset).r) * depthSpan;
	return dz * inversesqrt(radius * radius + dz * dz) * (1.0 - smoothstep(radius, 3.0 * radius, abs(dz)));
}

float ContactShade(float depth)
{
	// Opposite slopes cancel on a flat street or sloping roof. A nearby wall breaks the symmetry.
	const float radius = 1.15;
	vec2 stepUV = radius * v_UnitUV;
	float span = length(v_DepthAxis);
	vec2 horizontal = vec2(stepUV.x, 0.0);
	vec2 vertical = vec2(0.0, stepUV.y);
	float x = Horizon(depth, horizontal, span, radius) + Horizon(depth, -horizontal, span, radius);
	float y = Horizon(depth, vertical, span, radius) + Horizon(depth, -vertical, span, radius);
	vec2 edgeFade = smoothstep(stepUV, 2.0 * stepUV, min(v_UV, 1.0 - v_UV));
	return clamp(dot(max(vec2(x, y) - 0.08, 0.0), edgeFade), 0.0, 1.0);
}

void main()
{
	vec3 center = texture(u_Scene, v_UV).rgb;
	vec3 color = center;
	if (u_FilterEdges)
	{
		vec3 north = texture(u_Scene, v_UV + vec2(0.0, u_Texel.y)).rgb;
		vec3 south = texture(u_Scene, v_UV - vec2(0.0, u_Texel.y)).rgb;
		vec3 east = texture(u_Scene, v_UV + vec2(u_Texel.x, 0.0)).rgb;
		vec3 west = texture(u_Scene, v_UV - vec2(u_Texel.x, 0.0)).rgb;
		float edge = length(north - south) + length(east - west);
		color = mix(center, (center * 4.0 + north + south + east + west) / 8.0, smoothstep(0.2, 0.9, edge) * 0.7);
	}
	float depth = texture(u_Depth, v_UV).r;
	if (depth < 1.0)
	{
		vec3 world = v_WorldMidplane + (depth - 0.5) * v_DepthAxis;
		vec2 p = world.xy * 0.023 - u_CloudTime * vec2(0.027, 0.011);
		float cover = 0.72 * CloudNoise(p) + 0.28 * CloudNoise(p * 2.17 + vec2(5.7, 11.4));
		float shadow = smoothstep(0.32, 0.72, cover) * v_Daylight;
		color *= mix(vec3(1.0), vec3(0.80, 0.85, 0.93), shadow);
		color *= 1.0 - ContactShade(depth) * vec3(0.25, 0.23, 0.19);
	}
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
