#version 330 core
uniform sampler2D u_Texture;
uniform int u_Textured;
uniform int u_Font;
in vec2 v_Uv;
in vec4 v_Color;
layout(location = 0) out vec4 FragColor;
void main()
{
	vec4 color = v_Color;
	if (u_Font != 0)
	{
		color.a *= texture(u_Texture, v_Uv).r;
		if (color.a < 0.01) discard;
	}
	else if (u_Textured != 0)
	{
		color *= texture(u_Texture, v_Uv);
	}
	FragColor = color;
}
