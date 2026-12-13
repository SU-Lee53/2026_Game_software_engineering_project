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
uniform vec4 u_Sun;
uniform vec3 u_RowHouseWindows; // Lot position and shared atlas layer; layer zero disables windows.
out vec2 v_Uv;
out vec4 v_Color;
out vec3 v_Normal;
out vec3 v_LampViewPosition;
flat out float v_Layer;
out vec2 v_FacadeUv;
flat out float v_WindowLight;

float windowLight()
{
	if (u_RowHouseWindows.z <= 0.0 || a_Layer != u_RowHouseWindows.z || any(greaterThanEqual(a_Uv, vec2(0.25))))
		return 0.0;

	// The Window tile spans texels [3,61] on each 1.5 m wide panel in both LODs.
	vec2 right = vec2(-a_Normal.y, a_Normal.x);
	vec2 center = a_Position.xy - right * (a_Uv.x * 256.0 - 32.0) * (1.5 / 58.0);
	ivec2 lot = ivec2(floor(u_RowHouseWindows.xy + 0.5));
	ivec2 panel = ivec2(floor(center + 0.5));
	uint storey = uint(floor(a_Position.z / 3.0));
	uint key = uint(lot.x) * 73856093u ^ uint(lot.y) * 19349663u
		^ uint(panel.x) * 83492791u ^ uint(panel.y) * 2654435761u ^ storey * 2246822519u;
	key ^= key >> 16u;
	key *= 0x7feb352du;
	key ^= key >> 15u;
	if ((key & 255u) >= 112u) return 0.0;
	float start = float((key >> 8u) & 255u) / 510.0;
	float intensity = 0.55 + 0.35 * float((key >> 16u) & 255u) / 255.0;
	return intensity * smoothstep(start, start + 0.46, 1.0 - u_Sun.w);
}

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
	v_WindowLight = windowLight();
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
