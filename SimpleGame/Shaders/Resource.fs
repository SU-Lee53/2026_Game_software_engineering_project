#version 330 core
uniform sampler2DArray u_Atlas;
uniform vec4 u_Tint;
uniform vec4 u_Sun;
uniform vec4 u_CharacterLamps[2];
uniform vec3 u_SkyUp;
uniform float u_HitFlash;
uniform vec4 u_PlayerCutaway;
in vec2 v_Uv;
in vec4 v_Color;
in vec3 v_Normal;
in vec3 v_LampViewPosition;
flat in float v_Layer;
in vec2 v_FacadeUv;
flat in float v_WindowLight;
layout(location = 0) out vec4 FragColor;
// Filter the two glass spans on each axis over the pixel footprint in atlas texels.
vec2 glassCoverage(vec2 texel, vec2 span)
{
	vec2 lo = texel - 0.5 * span;
	vec2 hi = texel + 0.5 * span;
	vec2 first = max(vec2(0.0), min(hi, 30.0) - max(lo, 7.0));
	vec2 second = max(vec2(0.0), min(hi, 57.0) - max(lo, 34.0));
	return (first + second) / span;
}

void main()
{
	vec4 color = texture(u_Atlas, vec3(v_Uv, floor(v_Layer))) * v_Color;
	float tag = fract(v_Layer);
	vec2 facadeDx = dFdx(v_FacadeUv);
	vec2 facadeDy = dFdy(v_FacadeUv);
	vec2 texel = v_Uv * 256.0;
	vec2 texelSpan = max(fwidth(texel), vec2(1.0));
	float visibility = 1.0;
	if (tag >= 0.5)
	{
		float aoLayer = round((tag - 0.5) * 128.0);
		visibility = textureGrad(u_Atlas, vec3(v_FacadeUv, aoLayer), facadeDx, facadeDy).a;
	}
	else if (tag > 0.125)
	{
		float luminance = dot(color.rgb, vec3(0.2126, 0.7152, 0.0722));
		color.rgb = mix(color.rgb, luminance * u_Tint.rgb * 2.4, 0.8);
	}
	vec3 n = v_Normal * inversesqrt(max(dot(v_Normal, v_Normal), 0.00001));
	float sky = clamp(0.5 + 0.5 * dot(n, u_SkyUp), 0.0, 1.0);
	vec3 ambient = mix(vec3(0.25, 0.21, 0.19), vec3(0.54, 0.65, 0.81), sky);
	float direct = max(0.0, dot(n, normalize(u_Sun.xyz)));
	float highSun = clamp(dot(normalize(u_Sun.xyz), u_SkyUp), 0.0, 1.0);
	vec3 sun = mix(vec3(0.88, 0.50, 0.28), vec3(0.68, 0.64, 0.53), smoothstep(0.69, 0.97, highSun));
	vec3 key = mix(vec3(0.16, 0.23, 0.38), sun, u_Sun.w);
	vec3 lighting = ambient * visibility * mix(0.78, 1.0, u_Sun.w) + direct * key;
	for (int i = 0; i < 2; ++i)
	{
		if (u_CharacterLamps[i].w <= 0.0) break;
		vec3 toLamp = u_CharacterLamps[i].xyz - v_LampViewPosition;
		float d2 = max(dot(toLamp, toLamp), 0.0001);
		float diffuse = max(dot(n, toLamp * inversesqrt(d2)), 0.0);
		lighting += vec3(1.0, 0.61, 0.25) * (diffuse * u_CharacterLamps[i].w / (1.0 + 0.025 * d2));
	}
	color.rgb *= lighting;
	if (v_WindowLight > 0.0)
	{
		vec2 pane = glassCoverage(texel, texelSpan);
		color.rgb += vec3(0.92, 0.49, 0.19) * (v_WindowLight * pane.x * pane.y);
	}
	float rim = 1.0 - min(abs(n.z), 1.0);
	color.rgb += vec3(0.95, 0.37, 0.13) * u_HitFlash * (0.18 + 0.82 * rim * rim);
	color.rgb = pow(max(color.rgb, vec3(0.0)), vec3(1.0 / 2.2));
	if (u_PlayerCutaway.z > 0.0)
	{
		vec2 offset = (gl_FragCoord.xy - u_PlayerCutaway.xy) * u_PlayerCutaway.zw;
		float coverage = mix(u_Tint.a, 1.0, smoothstep(0.65, 1.0, length(offset)));
		// Screen-aligned coverage keeps overlapping walls from filling each other's holes.
		vec2 pixel = floor(gl_FragCoord.xy);
		float threshold = fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715))));
		if (threshold >= coverage) discard;
	}
	else
	{
		color.a *= u_Tint.a;
	}
	if (color.a < 0.01) discard;
	FragColor = color;
}
