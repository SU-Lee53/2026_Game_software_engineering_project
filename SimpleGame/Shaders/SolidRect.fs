#version 330 core
uniform sampler2D u_Texture;
uniform int u_Textured;
uniform int u_Font;
in vec2 v_Uv;
in vec2 v_SurfacePosition;
in vec4 v_Color;
layout(location = 0) out vec4 FragColor;
float cellHash(vec2 p)
{
	vec3 h = fract(p.xyx * vec3(0.1031, 0.1030, 0.0973));
	h += dot(h, h.yzx + 33.33);
	return fract((h.x + h.y) * h.z);
}

float pavementNoise(vec2 p)
{
	vec2 cell = floor(p);
	vec2 t = smoothstep(vec2(0), vec2(1), fract(p));
	return mix(mix(cellHash(cell), cellHash(cell + vec2(1, 0)), t.x),
		mix(cellHash(cell + vec2(0, 1)), cellHash(cell + vec2(1, 1)), t.x), t.y);
}

void main()
{
	vec4 color = v_Color;
	if (u_Font != 0)
	{
		color.a *= texture(u_Texture, v_Uv).r;
		if (color.a < 0.01) discard;
	}
	else if (u_Textured == 4 || u_Textured == 5)
	{
		// Static terrain vertices are in city coordinates. Let the asphalt show through worn paint.
		vec2 footprint = fwidth(v_SurfacePosition);
		float pixel = max(footprint.x, footprint.y);
		float detail = 1.0 - smoothstep(0.09, 0.34, pixel);
		float chips = smoothstep(0.30, 0.67, pavementNoise(v_SurfacePosition * 3.6));
		if (u_Textured == 4)
		{
			float wheelDistance = abs(abs(v_Uv.y) - 0.82);
			float track = 1.0 - smoothstep(0.16, 0.72, wheelDistance);
			color.a *= 1.0 - track * mix(0.22, 0.20 + 0.78 * chips, detail);
		}
		else
		{
			float edge = max(smoothstep(0.90, 1.0, abs(v_Uv.x)), smoothstep(0.49, 1.0, abs(v_Uv.y)));
			color.a *= 1.0 - edge * chips * detail * 0.85;
		}
	}
	else if (u_Textured != 0)
	{
		color *= texture(u_Texture, v_Uv);
	}
	// Terrain batches carry world-space UVs. Keep joints fixed under camera motion.
	vec2 world = v_Uv * 6.0;
	if (u_Textured == 3)
	{
		vec2 tile = world / vec2(3.6, 2.4);
		tile.x += 0.5 * mod(floor(tile.y), 2.0);
		vec2 edge = (0.5 - abs(fract(tile) - 0.5)) * vec2(3.6, 2.4);
		float aa = max(0.012, 0.60 * max(fwidth(world.x), fwidth(world.y)));
		float joint = 1.0 - smoothstep(0.012, 0.038 + aa, min(edge.x, edge.y));
		float stone = cellHash(floor(tile));
		color.rgb *= (0.89 + 0.19 * stone) * (1.0 - 0.32 * joint);
		color.rgb += vec3(0.024, 0.012, -0.009) * (stone - 0.5);
	}
	else if (u_Textured == 2)
	{
		float weather = pavementNoise(world * 0.17);
		float grit = pavementNoise(world * 2.8);
		float exposed = smoothstep(0.48, 0.81, weather + 0.12 * (grit - 0.5));
		color.rgb *= 0.82 + 0.26 * weather + 0.16 * grit;
		color.rgb += exposed * vec3(0.035, 0.023, 0.010);
	}
	FragColor = color;
}
