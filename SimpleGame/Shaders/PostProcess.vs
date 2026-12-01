#version 330 core
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec2 a_Uv;
uniform vec2 u_SolarTime;
uniform mat4 u_WorldToClip;
out vec2 v_UV;
flat out vec3 v_TimeTint;
flat out float v_Saturation;
out vec3 v_WorldMidplane;
flat out vec3 v_DepthAxis;
flat out vec2 v_UnitUV;
flat out float v_Daylight;
void main()
{
	gl_Position = vec4(a_Position, 1.0);
	v_UV = a_Uv;
	// Orthographic projection has an affine inverse, shared by the entire screen quad.
	mat4 clipToWorld = inverse(u_WorldToClip);
	v_WorldMidplane = (clipToWorld * vec4(a_Position.xy, 0.0, 1.0)).xyz;
	v_DepthAxis = 2.0 * clipToWorld[2].xyz;
	v_UnitUV = 0.5 / vec2(length(clipToWorld[0].xyz), length(clipToWorld[1].xyz));

	v_Daylight = u_SolarTime.y;
	float night = 1.0 - v_Daylight;
	float dusk = smoothstep(15.5, 18.0, u_SolarTime.x) * v_Daylight;
	v_TimeTint = vec3(1.0) + dusk * vec3(0.09, -0.04, -0.18) + night * vec3(-0.36, -0.26, -0.10);
	v_Saturation = mix(0.88, 0.62, night);
}
