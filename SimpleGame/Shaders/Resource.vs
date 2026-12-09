#version 330 core
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec3 a_Normal;
layout(location = 2) in vec2 a_Uv;
layout(location = 3) in vec4 a_Color;
layout(location = 4) in float a_Layer;
layout(location = 5) in vec4 a_Joints;
layout(location = 6) in vec4 a_Weights;
uniform mat4 u_Mvp;
uniform mat3 u_NormalMatrix;
uniform mat4 u_LampModelView;
uniform vec4 u_CharacterLamps[2];
uniform mat4 u_Bones[32];
uniform int u_Skinned;
out vec2 v_Uv;
out vec4 v_Color;
out vec3 v_Normal;
out vec3 v_LampViewPosition;
flat out float v_Layer;
out vec2 v_FacadeUv;
void main()
{
	mat4 skin = mat4(1.0);
	if (u_Skinned != 0)
	{
		skin = u_Bones[int(a_Joints.x)] * a_Weights.x
			+ u_Bones[int(a_Joints.y)] * a_Weights.y
			+ u_Bones[int(a_Joints.z)] * a_Weights.z
			+ u_Bones[int(a_Joints.w)] * a_Weights.w;
	}
	v_Uv = a_Uv;
	v_Color = a_Color;
	v_Layer = a_Layer;
	// Baked facade maps span local X [-8,8], Z [-1,15] metres.
	v_FacadeUv = (a_Position.xz + vec2(8.0, 1.0)) / 16.0;
	v_Normal = u_NormalMatrix * mat3(skin) * a_Normal;
	vec4 posed = skin * vec4(a_Position, 1.0);
	v_LampViewPosition = u_CharacterLamps[0].w > 0.0 ? (u_LampModelView * posed).xyz : vec3(0.0);
	gl_Position = u_Mvp * posed;
}
