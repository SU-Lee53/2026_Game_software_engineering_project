#version 330 core
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec2 a_Uv;
layout(location = 2) in vec4 a_Color;
uniform mat4 u_Mvp;
out vec2 v_Uv;
out vec2 v_SurfacePosition;
out vec4 v_Color;
void main()
{
	v_Uv = a_Uv;
	v_SurfacePosition = a_Position.xy;
	v_Color = a_Color;
	gl_Position = u_Mvp * vec4(a_Position, 1.0);
}
