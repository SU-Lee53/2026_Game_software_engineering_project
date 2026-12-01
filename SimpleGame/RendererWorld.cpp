#include "stdafx.h"
#include "Renderer.h"
#include "StoryGame.h"
#include "CityLayout.h"
#include <cmath>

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
			bool footway = street.m_Kind == 3;
			QueueGround(footway ? Concrete : Asphalt, x, y, length, street.m_Width,
				footway ? 0.57f : 0.27f, footway ? 0.56f : 0.29f, footway ? 0.49f : 0.30f, 1, 0.04f, yaw, true);
			if (street.m_Width < 12 || footway) continue;
			int steps = int(length / 10);
			for (int mark = 1; mark < steps; ++mark)
			{
				float t = float(mark) / steps;
				QueueGround(-1, street.m_From.x + dx * t, street.m_From.y + dy * t,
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
		glUniform1i(m_EnvironmentFireUniform, 1);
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

void Renderer::Effect(const CombatEffect& effect)
{
	UseMaterial(-1);
	float progress = effect.m_Age / effect.m_Lifetime;
	float alpha = 1 - progress;
	if (effect.m_Kind == EffectKind::Shot)
	{
		glBlendFunc(GL_SRC_ALPHA, GL_ONE);
		StrokeWidth(2);
		Tint(1, 0.72f, 0.3f, alpha);
		BeginMesh(Primitive::Lines);
		Vertex(effect.m_Position.x, effect.m_Position.y, 1.9f);
		Vertex(effect.m_End.x, effect.m_End.y, 1.9f);
		SubmitMesh();
		Ellipse(effect.m_Position.x, effect.m_Position.y, 2, 1.4f * alpha, 1.4f * alpha, 1, 0.72f, 0.28f, alpha);
		Ellipse(effect.m_Position.x, effect.m_Position.y, 0.2f, 3, 3, 1, 0.58f, 0.17f, alpha * 0.22f);
	}
	else if (effect.m_Kind == EffectKind::Swing)
	{
		glBlendFunc(GL_SRC_ALPHA, GL_ONE);
		float direction = std::atan2(effect.m_End.y - effect.m_Position.y, effect.m_End.x - effect.m_Position.x);
		BeginMesh(Primitive::Strip);
		for (int i = 0; i <= 18; ++i)
		{
			float angle = direction - 1.1f + i * 0.085f + progress;
			Tint(0.65f, 0.84f, 1, alpha * i / 18);
			Vertex(effect.m_Position.x + std::cos(angle) * 3.1f, effect.m_Position.y + std::sin(angle) * 3.1f, 1.5f);
			Tint(0.5f, 0.7f, 1, 0);
			Vertex(effect.m_Position.x + std::cos(angle) * 2.1f, effect.m_Position.y + std::sin(angle) * 2.1f, 1.5f);
		}
		SubmitMesh();
	}
	else
	{
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		StrokeWidth(2);
		Tint(1, effect.m_Kind == EffectKind::Hit ? 0.34f : 0.78f, 0.3f, alpha);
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

void Renderer::EnvironmentEffect(const Obstacle& obstacle, float time)
{
	UseMaterial(-1);
	if (obstacle.m_Style == 2)
	{
		UseShader(m_EnvironmentShader);
		glUniform1i(m_EnvironmentFireUniform, 0);
		glUniform1f(m_EnvironmentTimeUniform, time);
		// Place the highlights just above the water mesh (base 0.16, height 0.08).
		Ground(obstacle.m_Position.x, obstacle.m_Position.y, obstacle.m_Size.x, obstacle.m_Size.y, 1, 1, 1, 1, 0.26f);
		UseShader(0);
	}
	else if (obstacle.m_Style == 5)
	{
		glBlendFunc(GL_SRC_ALPHA, GL_ONE);
		Ellipse(obstacle.m_Position.x, obstacle.m_Position.y - 1.25f, obstacle.m_Height * 0.97f, 2, 2, 1, 0.7f, 0.3f, 0.26f);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	}
}
