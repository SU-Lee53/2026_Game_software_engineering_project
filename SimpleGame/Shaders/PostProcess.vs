#version 330 core
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec2 a_Uv;
uniform vec2 u_DuskNight;
out vec2 v_UV;
flat out vec3 v_TimeTint;
flat out float v_Saturation;
void main()
{
	gl_Position = vec4(a_Position, 1.0);
	v_UV = a_Uv;

	float dusk = u_DuskNight.x;
	float night = u_DuskNight.y;
	v_TimeTint = vec3(1.0) + dusk * vec3(0.09, -0.04, -0.18) + night * vec3(-0.36, -0.26, -0.10);
	v_Saturation = mix(0.88, 0.62, night);
}
