#version 330 core
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec2 a_Uv;
uniform mat4 u_Mvp;
out vec2 v_Uv;
out vec3 v_Position;
void main()
{
	v_Uv = a_Uv;
	v_Position = a_Position;
	gl_Position = u_Mvp * vec4(a_Position, 1.0);
}
