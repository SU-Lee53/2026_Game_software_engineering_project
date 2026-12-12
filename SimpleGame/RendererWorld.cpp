#include "stdafx.h"
#include "Renderer.h"
#include "StoryGame.h"
#include "CityLayout.h"
#include <cmath>
#include <algorithm>

void Renderer::Terrain(const TutorialGame& game)
{
	int material = Grass;
	QueueGround(material, game.MapWidth() * 0.5f, game.MapHeight() * 0.5f, game.MapWidth(), game.MapHeight(), 0.36f, 0.4f, 0.3f, 1, 0);
	if (game.m_FirstLevel)
	{
		// Paved lots connect to sidewalks; the 24-unit lanes stay clear.
		for (int row = 0; row < 10; ++row)
		{
			for (int column = 0; column < 14; ++column)
			{
				float x = 24.0f + column * 24;
				float y = 24.0f + row * 24;
				QueueGround(Grass, x, y, 20, 20, 0.31f, 0.38f, 0.25f, 1, 0.012f);
			}
		}
		for (const Obstacle& obstacle : game.m_Obstacles)
		{
			if (obstacle.m_Style < 2 || obstacle.m_Style == 7 || obstacle.m_Style == 8)
			{
				QueueGround(Concrete, obstacle.m_Position.x, obstacle.m_Position.y,
					obstacle.m_Size.x + 2, obstacle.m_Size.y + 2, 0.48f, 0.46f, 0.4f, 1, 0.02f);
			}
		}
		for (int column = 0; column < 8; ++column)
		{
			float x = 12.0f + column * 48;
			QueueGround(Concrete, x, 140, 12, 268, 0.52f, 0.51f, 0.46f, 1, 0.025f);
			QueueGround(Asphalt, x, 140, 8, 268, 0.25f, 0.28f, 0.29f, 1, 0.04f);
		}
		for (int row = 0; row < 6; ++row)
		{
			float y = 12.0f + row * 48;
			QueueGround(Concrete, 180, y, 348, 12, 0.52f, 0.51f, 0.46f, 1, 0.026f);
			QueueGround(Asphalt, 180, y, 348, 8, 0.25f, 0.28f, 0.29f, 1, 0.045f);
		}
		for (int column = 0; column < 8; ++column)
		{
			float x = 12.0f + column * 48;
			for (int step = 0; step < 33; ++step)
			{
				float y = 12.0f + step * 8;
				if (step % 6 != 0)
				{
					QueueGround(-1, x, y, 0.2f, 3, 0.85f, 0.73f, 0.42f, 1, 0.06f);
				}
			}
		}
		for (int row = 0; row < 6; ++row)
		{
			float y = 12.0f + row * 48;
			for (int step = 0; step < 43; ++step)
			{
				if (step % 6 != 0)
				{
					QueueGround(-1, 12.0f + step * 8, y, 3, 0.2f, 0.85f, 0.73f, 0.42f, 1, 0.061f);
				}
			}
			for (int column = 1; column < 7; ++column)
			{
				for (int stripe = 0; stripe < 4; ++stripe)
				{
					QueueGround(-1, 9.6f + column * 48 + stripe * 1.6f, y + 6, 0.85f, 2,
						0.81f, 0.81f, 0.72f, 1, 0.062f);
				}
			}
		}
		QueueGround(Concrete, 25, 25, 22, 22, 0.55f, 0.5f, 0.4f, 1, 0.03f);
		return;
	}
	if (game.IsStoryMode())
	{
		// One common urban surface, with block-level changes rather than isolated town pads.
		QueueGround(Concrete, 679, 432, 1342, 848, 0.43f, 0.44f, 0.41f, 1, 0.018f);
		for (const CityLayout::Lot& lot : CityLayout::Lots)
		{
			float shade = lot.m_ArtDistrict == 1 ? 0.40f : lot.m_ArtDistrict == 2 ? 0.49f : 0.45f;
			QueueGround(Concrete, lot.m_Position.x, lot.m_Position.y, lot.m_Footprint.x + 4, lot.m_Footprint.y + 4, shade, shade, shade - 0.035f, 1, 0.022f, lot.m_Yaw);
		}
		for (const CityLayout::Park& park : CityLayout::Parks)
		{
			QueueGround(Grass, park.m_Position.x, park.m_Position.y, park.m_Size.x, park.m_Size.y, 0.35f, 0.44f, 0.30f, 1, 0.024f);
			QueueGround(Concrete, park.m_Position.x, park.m_Position.y, 4, park.m_Size.y, 0.56f, 0.53f, 0.46f, 1, 0.026f);
			QueueGround(Concrete, park.m_Position.x, park.m_Position.y, park.m_Size.x, 4, 0.56f, 0.53f, 0.46f, 1, 0.026f);
		}
		QueueGround(Concrete, 110, 238, 146, 78, 0.54f, 0.53f, 0.46f, 1, 0.024f);
		QueueGround(Concrete, 1340, 440, 20, 804, 0.56f, 0.55f, 0.48f, 1, 0.024f);
		for (const CityLayout::Street& street : CityLayout::Streets)
		{
			float x = (street.m_From.x + street.m_To.x) * 0.5f;
			float y = (street.m_From.y + street.m_To.y) * 0.5f;
			float dx = street.m_To.x - street.m_From.x;
			float dy = street.m_To.y - street.m_From.y;
			float length = std::sqrt(dx * dx + dy * dy);
			float yaw = std::atan2(dy, dx) * 57.2957795f;
			QueueGround(Concrete, x, y, length, street.m_Width + 6, 0.53f, 0.52f, 0.47f, 1, 0.028f, yaw, true);
			// Promenade tiles top out at 0.040. Footways sit below the tiles;
			// asphalt wins at vehicle crossings and remains below the lane paint (0.055).
			const bool footway = street.m_Kind == 3;
			const float streetHeight = footway ? 0.034f : 0.048f;
			QueueGround(footway ? Concrete : Asphalt, x, y, length, street.m_Width,
				footway ? 0.57f : 0.27f, footway ? 0.56f : 0.29f, footway ? 0.49f : 0.30f, 1, streetHeight, yaw, true);
			if (street.m_Width < 12 || footway) continue;
			const Vec2 axis(dx / length, dy / length);
			auto roadMark = [&](float along, float across, float width, float depth, float shade, float z)
			{
				QueueGround(-1, street.m_From.x + axis.x * along - axis.y * across,
					street.m_From.y + axis.y * along + axis.x * across, width, depth,
					shade, shade * 0.98f, shade * 0.90f, 1, z, yaw);
			};
			// Curb stones and inset drain grates lie below intersecting road surfaces.
			for (int side : { -1, 1 })
			{
				const float curb = side * (street.m_Width * 0.5f + 0.22f);
				roadMark(length * 0.5f, curb, length, 0.42f, 0.68f, 0.036f);
				for (float d = 12; d + 2 < length; d += 26)
				{
					const float grate = curb + side * 0.68f;
					roadMark(d, grate, 1.9f, 0.74f, 0.20f, 0.037f);
					for (int bar = -2; bar <= 2; ++bar)
						roadMark(d + bar * 0.32f, grate, 0.10f, 0.68f, 0.43f, 0.038f);
				}
			}
			std::vector<float> crossings;
			for (const CityLayout::Street& other : CityLayout::Streets)
			{
				if (other.m_Width < 12 || other.m_Kind == 3) continue;
				const Vec2 branch(other.m_To.x - other.m_From.x, other.m_To.y - other.m_From.y);
				const float cross = axis.x * branch.y - axis.y * branch.x;
				if (std::abs(cross) < 0.70f * std::hypot(branch.x, branch.y) || std::abs(cross) < 0.001f) continue;
				const Vec2 delta(other.m_From.x - street.m_From.x, other.m_From.y - street.m_From.y);
				const float t = (delta.x * branch.y - delta.y * branch.x) / cross;
				const float u = (delta.x * axis.y - delta.y * axis.x) / cross;
				if (t < -0.01f || t > length + 0.01f || u < -0.001f || u > 1.001f) continue;
				const float margin = other.m_Width * 0.5f * std::hypot(branch.x, branch.y) / std::abs(cross) + 2.2f;
				const float along = t + margin < length - 2 ? t + margin : t - margin;
				if (along < 2 || along > length - 2) continue;
				if (std::any_of(crossings.begin(), crossings.end(), [&](float d) { return std::abs(d - along) < 6; })) continue;
				crossings.push_back(along);
				for (float stripe = 0.85f; stripe < street.m_Width * 0.5f - 0.6f; stripe += 1.7f)
				{
					for (int side : { -1, 1 })
					{
						const float across = side * stripe;
						const float laneOffset = across - side * street.m_Width * 0.25f;
						QueueGround(CrosswalkPaint, street.m_From.x + axis.x * along - axis.y * across,
							street.m_From.y + axis.y * along + axis.x * across, 2.6f, 0.82f,
							0.76f, 0.76f * 0.98f, 0.76f * 0.90f, 1, 0.057f, yaw, false, laneOffset);
					}
				}
			}
			int steps = int(length / 10);
			for (int mark = 1; mark < steps; ++mark)
			{
				float t = float(mark) / steps;
				if (std::any_of(crossings.begin(), crossings.end(), [&](float d) { return std::abs(d - length * t) < 3; })) continue;
				QueueGround(CenterlinePaint, street.m_From.x + dx * t, street.m_From.y + dy * t,
					3, 0.22f, 0.82f, 0.73f, 0.48f, 1, 0.055f, yaw);
			}
		}
		QueueGround(Concrete, 244, 226, 116, 20, 0.41f, 0.43f, 0.40f, 1, 0.029f);
		return;
	}
	// Soil and grass use the same fine-grain atlas with distinct material tints.
	for (int i = 0; i < 55; ++i)
	{
		float x = 18.0f + (i * 71 % 320);
		float y = 16.0f + (i * 43 % 249);
		QueueGround(material, x, y, 9.0f + i % 7, 6.0f + i % 9, 0.37f, 0.35f, 0.27f, 0.3f, 0.015f);
	}
	material = Concrete;
	QueueGround(material, 208, 130, 23, 248, 0.43f, 0.44f, 0.42f, 1, 0.025f);
	QueueGround(material, 180, 80, 224, 19, 0.43f, 0.44f, 0.42f, 1, 0.025f);
	QueueGround(material, 230, 184, 132, 17, 0.43f, 0.44f, 0.42f, 1, 0.025f);
	material = Asphalt;
	QueueGround(material, 208, 130, 17, 248, 0.27f, 0.3f, 0.32f, 1, 0.04f);
	QueueGround(material, 180, 80, 224, 13, 0.27f, 0.3f, 0.32f, 1, 0.045f);
	QueueGround(material, 144, 130, 10, 124, 0.32f, 0.32f, 0.3f, 1, 0.04f);
	QueueGround(material, 230, 184, 132, 11, 0.27f, 0.3f, 0.32f, 1, 0.045f);
	material = Concrete;
	QueueGround(material, 244, 226, 116, 20, 0.37f, 0.4f, 0.37f, 1, 0.03f);
	material = -1;
	for (int i = 0; i < 27; ++i)
	{
		QueueGround(material, 208, 17.0f + i * 9, 0.22f, 3.3f, 0.73f, 0.66f, 0.4f, 0.75f, 0.055f);
	}
	for (int i = 0; i < 7; ++i)
	{
		QueueGround(material, 201.0f + i * 2, 69, 1, 4, 0.67f, 0.69f, 0.64f, 0.7f, 0.058f);
	}
	// Wet patches retain asphalt detail and catch pale sky reflections.
	for (int i = 0; i < 24; ++i)
	{
		QueueEllipse(211 + std::sin(float(i) * 2.3f) * 3, 19.0f + i * 9, 0.065f, 2.8f, 1.7f, 0.53f, 0.64f, 0.69f, 0.35f);
	}
}

void Renderer::Reservoir(const Obstacle& lake)
{
	UseMaterial(Concrete);
	Ground(lake.m_Position.x, lake.m_Position.y, lake.m_Size.x + 1, lake.m_Size.y + 1, 0.62f, 0.66f, 0.65f, 1, 0.05f);
	Resource(lake.m_Size.x < 40 ? "N_CanalWater_2x2" : "N_Water_2x2", lake.m_Position.x, lake.m_Position.y,
		0.16f, lake.m_Size.x, lake.m_Size.y, 0.08f);
}

void Renderer::Campfire(Vec2 position, float time)
{
	UseMaterial(-1);
	Resource("N_Log", position.x, position.y, 0.1f, 1.7f, 0.4f, 0.4f, 30);
	Resource("N_Log", position.x, position.y, 0.3f, 1.7f, 0.4f, 0.4f, -30);
	UseShader(m_EnvironmentShader);
	if (m_EnvironmentShader)
	{
		glUniform1f(m_EnvironmentTimeUniform, time);
		glUniform1i(m_EnvironmentEffectUniform, 1);
	}
	Tint(1, 0.5f, 0.1f, 0.7f);
	BeginMesh(Primitive::Quads);
	Uv(0, 0);
	Vertex(position.x - 1, position.y + 1, 0.4f);
	Uv(1, 0);
	Vertex(position.x + 1, position.y - 1, 0.4f);
	Uv(1, 1);
	Vertex(position.x + 1, position.y - 1, 4);
	Uv(0, 1);
	Vertex(position.x - 1, position.y + 1, 4);
	SubmitMesh();
	UseShader(0);
}

void Renderer::DrawCan(Vec2 position, float z)
{
	UseMaterial(-1);
	BeginMesh(Primitive::Strip);
	for (int i = 0; i <= 12; ++i)
	{
		float angle = i * 6.2831853f / 12;
		float x = position.x + 0.34f * std::cos(angle);
		float y = position.y + 0.34f * std::sin(angle);
		Tint(0.55f, 0.18f, 0.08f);
		Vertex(x, y, z);
		Tint(0.96f, 0.57f, 0.24f);
		Vertex(x, y, z + 0.8f);
	}
	SubmitMesh();
	Ellipse(position.x, position.y, z + 0.81f, 0.34f, 0.34f, 0.87f, 0.88f, 0.86f, 1);
	Ellipse(position.x + 0.1f, position.y, z + 0.82f, 0.09f, 0.12f, 0.2f, 0.2f, 0.19f, 1);
}

void Renderer::GroundRing(Vec2 center, float radius, float thickness, float z)
{
	BeginMesh(Primitive::Strip);
	for (int segment = 0; segment <= 32; ++segment)
	{
		float angle = segment * (6.2831853f / 32);
		float x = std::cos(angle);
		float y = std::sin(angle);
		Vertex(center.x + x * radius, center.y + y * radius, z);
		Vertex(center.x + x * (radius - thickness), center.y + y * (radius - thickness), z);
	}
	SubmitMesh();
}

void Renderer::BeginPuffs()
{
	UseShader(m_EnvironmentShader);
	glUniform1i(m_EnvironmentEffectUniform, 2);
	BeginMesh(Primitive::Quads);
}

void Renderer::Puff(Vec2 center, float z, float width, float height)
{
	// The view rotation is fixed. These world-space axes keep the soft sprites facing the camera.
	float side = width * 0.7071068f;
	float up = height * 0.37993f;
	float rise = height * 0.84339f;
	Uv(0, 0); Vertex(center.x - side - up, center.y + side - up, z - rise);
	Uv(1, 0); Vertex(center.x + side - up, center.y - side - up, z - rise);
	Uv(1, 1); Vertex(center.x + side + up, center.y - side + up, z + rise);
	Uv(0, 1); Vertex(center.x - side + up, center.y + side + up, z + rise);
}

void Renderer::Effect(const CombatEffect& effect)
{
	UseMaterial(-1);
	float progress = effect.m_Age / effect.m_Lifetime;
	float alpha = 1 - progress;
	if (effect.m_Kind == EffectKind::Dust)
	{
		float seed = effect.m_Position.x * 0.87f + effect.m_Position.y * 0.51f;
		BeginPuffs();
		for (int i = 0; i < 4; ++i)
		{
			float angle = seed + i * 2.40f;
			float spread = 0.16f + progress * (0.65f + i * 0.11f);
			Vec2 p(effect.m_Position.x + spread * std::cos(angle) + progress * 0.45f,
				effect.m_Position.y + spread * std::sin(angle));
			float size = 0.22f + progress * 0.68f;
			Tint(0.76f, 0.69f, 0.56f, 0.42f * alpha * alpha);
			Puff(p, 0.21f + progress * (0.45f + i * 0.09f), size, size * 0.67f);
		}
		SubmitMesh();
		UseShader(0);
	}
	else if (effect.m_Kind == EffectKind::DashTrail)
	{
		float dx = effect.m_End.x - effect.m_Position.x;
		float dy = effect.m_End.y - effect.m_Position.y;
		float width = 0.42f * alpha / (std::max)(0.01f, std::hypot(dx, dy));
		float x = -dy * width;
		float y = dx * width;
		BeginMesh(Primitive::Quads);
		Tint(0.07f, 0.63f, 0.72f, alpha * 0.65f);
		Vertex(effect.m_Position.x - x, effect.m_Position.y - y, 0.35f);
		Vertex(effect.m_Position.x + x, effect.m_Position.y + y, 0.35f);
		Tint(0.62f, 1, 0.91f, alpha);
		Vertex(effect.m_End.x + x, effect.m_End.y + y, 0.35f);
		Vertex(effect.m_End.x - x, effect.m_End.y - y, 0.35f);
		SubmitMesh();
	}
	else if (effect.m_Kind == EffectKind::Shot || effect.m_Kind == EffectKind::ScatterBlast || effect.m_Kind == EffectKind::Pellet)
	{
		const bool pellet = effect.m_Kind == EffectKind::Pellet;
		const bool blast = effect.m_Kind == EffectKind::ScatterBlast;
		Vec2 aim(effect.m_End.x - effect.m_Position.x, effect.m_End.y - effect.m_Position.y);
		const float length = (std::max)(0.001f, std::hypot(aim.x, aim.y));
		aim = Vec2(aim.x / length, aim.y / length);
		const float muzzle = (std::min)(1.0f, length * 0.35f);
		const Vec2 base(effect.m_Position.x + aim.x * muzzle, effect.m_Position.y + aim.y * muzzle);
		const float tail = (std::min)(1.0f, (std::max)(0.0f, progress * 1.35f - 0.22f));
		glBlendFunc(GL_SRC_ALPHA, GL_ONE);
		StrokeWidth(pellet ? 1.15f : 2.0f);
		BeginMesh(Primitive::Lines);
		Tint(1, 0.79f, 0.34f, alpha * (pellet ? 0.58f : 0.78f));
		Vertex(base.x + (effect.m_End.x - base.x) * tail, base.y + (effect.m_End.y - base.y) * tail, 1.9f);
		Tint(1, 0.94f, 0.71f, alpha);
		Vertex(effect.m_End.x, effect.m_End.y, 1.9f);
		SubmitMesh();
		float flash = (std::max)(0.0f, 1 - progress * (blast ? 2.6f : 3.4f));
		if (!pellet && flash > 0)
		{
			BeginMesh(Primitive::Fan);
			Tint(1, 0.96f, 0.76f, flash);
			Vertex(base.x, base.y, 1.9f);
			Tint(1, 0.52f, 0.09f, flash * 0.85f);
			for (int i = 0; i <= 8; ++i)
			{
				float angle = i * 0.7853982f;
				float side = std::sin(angle) * (i % 2 ? 0.16f : 0.46f) * (blast ? 2.6f : 1.0f) * flash;
				float forward = std::cos(angle) * (i % 2 ? 0.3f : 1.22f) * (blast ? 1.8f : 1.0f) * flash;
				Vertex(base.x + aim.x * forward - aim.y * side, base.y + aim.y * forward + aim.x * side, 1.9f);
			}
			SubmitMesh();
		}
		if (!pellet && flash > 0)
		{
			const float radius = blast ? 4.3f : 2.6f;
			Ellipse(base.x, base.y, 0.2f, radius, radius, 1, 0.58f, 0.17f, flash * 0.24f);
		}
		if (blast)
		{
			BeginPuffs();
			Tint(0.74f, 0.72f, 0.67f, alpha * 0.40f);
			Puff(Vec2(base.x + aim.x * progress * 2, base.y + aim.y * progress * 2),
				2.0f + progress * 0.65f, 0.35f + progress * 1.05f, 0.32f + progress);
			SubmitMesh();
			UseShader(0);
		}
	}
	else if (effect.m_Kind == EffectKind::Swing)
	{
		glBlendFunc(GL_SRC_ALPHA, GL_ONE);
		float direction = std::atan2(effect.m_End.y - effect.m_Position.y, effect.m_End.x - effect.m_Position.x);
		float lead = direction - 0.7f + 1.85f * (1 - alpha * alpha);
		float reach = (std::max)(1.0f, (std::min)(3.1f,
			std::hypot(effect.m_End.x - effect.m_Position.x, effect.m_End.y - effect.m_Position.y)));
		BeginMesh(Primitive::Strip);
		for (int i = 0; i <= 18; ++i)
		{
			float t = i / 18.0f;
			float angle = lead - (1 - t) * (0.55f + 1.3f * alpha);
			float z = 1.06f + 0.84f * t;
			float inner = reach - 0.48f * std::sin(3.14159f * t);
			Tint(0.77f, 0.92f, 1, alpha * t);
			Vertex(effect.m_Position.x + std::cos(angle) * reach, effect.m_Position.y + std::sin(angle) * reach, z);
			Tint(0.34f, 0.61f, 0.91f, 0);
			Vertex(effect.m_Position.x + std::cos(angle) * inner, effect.m_Position.y + std::sin(angle) * inner, z - 0.14f);
		}
		SubmitMesh();
	}
	else if (effect.m_Kind == EffectKind::Impact)
	{
		const float seed = effect.m_Position.x * 1.35f + effect.m_Position.y * 0.81f;
		BeginPuffs();
		Tint(0.72f, 0.69f, 0.62f, alpha * 0.58f);
		Puff(effect.m_Position, 1.65f + progress * 0.82f, 0.28f + progress, 0.4f + progress);
		SubmitMesh();
		UseShader(0);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE);
		StrokeWidth(2);
		BeginMesh(Primitive::Lines);
		for (int i = 0; i < 11; ++i)
		{
			float angle = seed + i * 2.4f;
			float travel = 1.0f + (i % 4) * 0.55f;
			float dx = std::cos(angle) * travel;
			float dy = std::sin(angle) * travel;
			float rise = 1.2f + (i % 3) * 0.8f;
			float tail = (std::max)(0.0f, progress - 0.16f);
			Tint(1, 0.36f, 0.08f, alpha * 0.35f);
			Vertex(effect.m_Position.x + dx * tail, effect.m_Position.y + dy * tail, 1.65f + tail * (rise - 2.7f * tail));
			Tint(1, 0.85f, 0.49f, alpha);
			Vertex(effect.m_Position.x + dx * progress, effect.m_Position.y + dy * progress, 1.65f + progress * (rise - 2.7f * progress));
		}
		SubmitMesh();
	}
	else
	{
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		StrokeWidth(2);
		Tint(1, 0.34f, 0.3f, alpha);
		BeginMesh(Primitive::Lines);
		for (int i = 0; i < 10; ++i)
		{
			float angle = i * 0.6283f;
			float radius = 0.3f + progress * (1.4f + (i % 3) * 0.5f);
			float x = effect.m_Position.x + std::cos(angle) * radius;
			float y = effect.m_Position.y + std::sin(angle) * radius;
			float z = 1.4f + std::sin(progress * 3.14f) * (i % 3) * 0.5f;
			Vertex(x, y, z);
			Vertex(x + std::cos(angle) * 0.4f, y + std::sin(angle) * 0.4f, z + 0.2f);
		}
		SubmitMesh();
	}
	StrokeWidth(1);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

Renderer::StreetlightHead Renderer::LampHead(const Obstacle& obstacle)
{
	return { Vec2(obstacle.m_Position.x, obstacle.m_Position.y - 1.25f), obstacle.m_Height * 0.97f };
}

void Renderer::EnvironmentEffect(const Obstacle& obstacle, float time)
{
	UseMaterial(-1);
	if (obstacle.m_Style == 2)
	{
		UseShader(m_EnvironmentShader);
		glUniform1i(m_EnvironmentEffectUniform, 0);
		glUniform1f(m_EnvironmentTimeUniform, time);
		glUniform4f(m_WaterBoundsUniform, obstacle.m_Position.x, obstacle.m_Position.y,
			obstacle.m_Size.x * 0.5f, obstacle.m_Size.y * 0.5f);
		// Place the highlights just above the water mesh (base 0.16, height 0.08).
		Ground(obstacle.m_Position.x, obstacle.m_Position.y, obstacle.m_Size.x, obstacle.m_Size.y, 1, 1, 1, 1, 0.26f);
		UseShader(0);
	}
	else if (obstacle.m_Style == 5 && m_StreetlightIntensity > 0)
	{
		glBlendFunc(GL_SRC_ALPHA, GL_ONE);
		float lamps = m_StreetlightIntensity;
		const StreetlightHead head = LampHead(obstacle);
		BeginPuffs();
		Tint(1, 0.61f, 0.25f, 0.32f * lamps);
		Puff(head.position, head.height, 2.2f, 1.8f);
		Tint(1, 0.89f, 0.64f, lamps);
		Puff(head.position, head.height, 0.54f, 0.42f);
		SubmitMesh();
		UseShader(0);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	}
	else if (obstacle.m_ResourceModel == "C_Ironworks_Stack")
	{
		BeginPuffs();
		for (int i = 0; i < 9; ++i)
		{
			float age = std::fmod(time * 0.15f + obstacle.m_Position.y * 0.13f + i / 9.0f, 1.0f);
			float drift = age * age;
			float size = 0.7f + 3.1f * age;
			float density = (std::min)(1.0f, age * 12) * (1 - age);
			Vec2 position(obstacle.m_Position.x + 8 * drift, obstacle.m_Position.y + 3 * drift + age * std::sin(i * 2.4f));
			Tint(0.57f + 0.16f * age, 0.59f + 0.14f * age, 0.61f + 0.11f * age, 0.46f * density);
			Puff(position, obstacle.m_ArtElevation + obstacle.m_Height + age * 10, size, size * 0.83f);
		}
		SubmitMesh();
		UseShader(0);
	}
	else if (obstacle.m_Style == 3)
	{
		BeginMesh(Primitive::Quads);
		for (int i = 0; i < 3; ++i)
		{
			float seed = obstacle.m_Position.x * 0.17f + obstacle.m_Position.y * 0.07f + i * 2.37f;
			float age = std::fmod(time * 0.24f + seed, 1.0f);
			float flutter = time * 3.4f + seed;
			float x = obstacle.m_Position.x + 6 * age + 0.85f * std::sin(flutter);
			float y = obstacle.m_Position.y + 2 * age + 0.65f * std::cos(flutter * 0.82f);
			float z = 0.24f + obstacle.m_Height * 0.69f * (1 - age);
			float fade = (std::min)(1.0f, (std::min)(age, 1 - age) * 9);
			float roll = 0.16f * std::cos(flutter * 1.8f);
			Tint(0.66f, 0.53f, 0.24f, fade);
			Vertex(x - 0.31f, y - 0.13f, z);
			Vertex(x + 0.05f, y - 0.12f, z + roll);
			Tint(0.88f, 0.71f, 0.33f, fade);
			Vertex(x + 0.31f, y + 0.13f, z);
			Vertex(x - 0.05f, y + 0.12f, z - roll);
		}
		SubmitMesh();
	}
}
