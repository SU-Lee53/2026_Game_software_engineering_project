#version 330 core
uniform sampler2DArray u_Atlas;
uniform vec4 u_Tint;
in vec2 v_Uv;
in vec4 v_Color;
in vec3 v_Normal;
flat in float v_Layer;
layout(location = 0) out vec4 FragColor;
void main()
{
	vec4 color = texture(u_Atlas, vec3(v_Uv, floor(v_Layer))) * v_Color;
	if (fract(v_Layer) > 0.125)
	{
		float luminance = dot(color.rgb, vec3(0.2126, 0.7152, 0.0722));
		color.rgb = mix(color.rgb, luminance * u_Tint.rgb * 2.4, 0.8);
	}
	float light = 0.58 + 0.42 * max(0.0, dot(normalize(v_Normal), normalize(vec3(-0.3, 0.4, 1.0))));
	color.rgb *= light;
	color.rgb = pow(max(color.rgb, vec3(0.0)), vec3(1.0 / 2.2));
	color.a *= u_Tint.a;
	if (color.a < 0.01) discard;
	FragColor = color;
}
