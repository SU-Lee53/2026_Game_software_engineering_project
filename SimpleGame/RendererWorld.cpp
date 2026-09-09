#include "stdafx.h"
#include "Renderer.h"
#include <cmath>

void Renderer::Terrain(const TutorialGame& game)
{
	UseMaterial(Grass);
	Ground(180, 140, TutorialGame::WorldWidth, TutorialGame::WorldHeight, 0.36f, 0.4f, 0.3f, 1, 0);
	// Soil and grass use the same fine-grain atlas with distinct material tints.
	for (int i = 0; i < 55; ++i)
	{
		float x = 18.0f + (i * 71 % 320);
		float y = 16.0f + (i * 43 % 249);
		Ground(x, y, 9.0f + i % 7, 6.0f + i % 9, 0.37f, 0.35f, 0.27f, 0.3f, 0.015f);
	}
	UseMaterial(Concrete);
	Ground(208, 130, 23, 248, 0.43f, 0.44f, 0.42f, 1, 0.025f);
	Ground(180, 80, 224, 19, 0.43f, 0.44f, 0.42f, 1, 0.025f);
	Ground(230, 184, 132, 17, 0.43f, 0.44f, 0.42f, 1, 0.025f);
	UseMaterial(Asphalt);
	Ground(208, 130, 17, 248, 0.27f, 0.3f, 0.32f, 1, 0.04f);
	Ground(180, 80, 224, 13, 0.27f, 0.3f, 0.32f, 1, 0.045f);
	Ground(144, 130, 10, 124, 0.32f, 0.32f, 0.3f, 1, 0.04f);
	Ground(230, 184, 132, 11, 0.27f, 0.3f, 0.32f, 1, 0.045f);
	UseMaterial(Concrete);
	Ground(244, 226, 116, 20, 0.37f, 0.4f, 0.37f, 1, 0.03f);
	UseMaterial(-1);
	for (int i = 0; i < 27; ++i)
	{
		Ground(208, 17.0f + i * 9, 0.22f, 3.3f, 0.73f, 0.66f, 0.4f, 0.75f, 0.055f);
	}
	for (int i = 0; i < 7; ++i)
	{
		Ground(201.0f + i * 2, 69, 1, 4, 0.67f, 0.69f, 0.64f, 0.7f, 0.058f);
	}
	// Wet patches retain asphalt detail and catch pale sky reflections.
	for (int i = 0; i < 24; ++i)
	{
		Ellipse(211 + std::sin(float(i) * 2.3f) * 3, 19.0f + i * 9, 0.065f, 2.8f, 1.7f, 0.53f, 0.64f, 0.69f, 0.35f);
	}
	for (const Obstacle& obstacle : game.m_Obstacles)
	{
		if (obstacle.m_Style == 2 && Visible(obstacle, game.m_Player.m_Position))
		{
			Reservoir(obstacle, game.m_Elapsed);
		}
		else if (obstacle.m_Style == 5)
		{
			Ellipse(obstacle.m_Position.x - 1, obstacle.m_Position.y, 0.08f, 8, 7, 1, 0.6f, 0.23f, 0.26f);
			Ellipse(obstacle.m_Position.x - 3, obstacle.m_Position.y, 0.085f, 3, 4, 1, 0.7f, 0.32f, 0.2f);
		}
		else if (obstacle.m_Style < 2 && obstacle.m_Height > 4)
		{
			Ellipse(obstacle.m_Position.x, obstacle.m_Position.y - obstacle.m_Size.y / 2, 0.07f, obstacle.m_Size.x * 0.65f, 5, 0.96f, 0.57f, 0.24f, 0.18f);
		}
	}
}

void Renderer::Reservoir(const Obstacle& lake, float time)
{
	float left = lake.m_Position.x - lake.m_Size.x / 2;
	float front = lake.m_Position.y - lake.m_Size.y / 2;
	UseMaterial(Concrete);
	Ground(lake.m_Position.x, lake.m_Position.y, lake.m_Size.x + 7, lake.m_Size.y + 7, 0.42f, 0.45f, 0.41f, 1, 0.05f);
	UseMaterial(Water);
	// A tessellated surface varies tint, UVs and reflected sky highlights together.
	const int columns = 65;
	const int rows = 32;
	float dx = lake.m_Size.x / columns;
	float dy = lake.m_Size.y / rows;
	for (int row = 0; row < rows; ++row)
	{
		glBegin(GL_TRIANGLE_STRIP);
		for (int column = 0; column <= columns; ++column)
		{
			for (int edge = 0; edge < 2; ++edge)
			{
				float x = left + column * dx;
				float y = front + (row + edge) * dy;
				float wave = std::sin(x * 0.8f + y * 0.3f + time * 1.4f);
				float ripple = std::sin(y * 1.7f - time * 1.8f + std::sin(x * 0.25f));
				float shore = float((column < 3 || column > columns - 3 || row < 2 || row > rows - 3) ? 1 : 0);
				float glint = std::pow((wave + 1) * 0.5f, 18) * 0.15f;
				glColor3f(0.095f + shore * 0.07f + glint, 0.25f + shore * 0.1f + glint, 0.3f + shore * 0.1f + glint);
				glTexCoord2f(x * 0.13f + time * 0.015f + ripple * 0.025f, y * 0.13f - time * 0.009f);
				glVertex3f(x, y, 0.16f + wave * 0.025f + ripple * 0.02f);
			}
		}
		glEnd();
	}
	UseMaterial(-1);
	// Reeds and riprap make the reservoir bank read as built shoreline.
	for (int i = 0; i < 65; ++i)
	{
		float x = left + 1 + i * 1.95f;
		float y = front - 0.8f;
		glColor3f(0.49f, 0.46f, 0.27f);
		glBegin(GL_LINES);
		for (int stem = 0; stem < 3; ++stem)
		{
			glVertex3f(x + stem * 0.22f, y, 0.1f);
			glVertex3f(x + stem * 0.22f + std::sin(time + i) * 0.15f, y + 0.2f, 0.9f + (i % 4) * 0.23f);
		}
		glEnd();
	}
}

void Renderer::Effects(const TutorialGame& game)
{
	UseMaterial(-1);
	glDepthMask(GL_FALSE);
	for (const CombatEffect& effect : game.m_Effects)
	{
		float progress = effect.m_Age / effect.m_Lifetime;
		float alpha = 1 - progress;
		if (effect.m_Kind == EffectKind::Shot)
		{
			glBlendFunc(GL_SRC_ALPHA, GL_ONE);
			glLineWidth(2);
			glColor4f(1, 0.72f, 0.3f, alpha);
			glBegin(GL_LINES);
			glVertex3f(effect.m_Start.x, effect.m_Start.y, 1.9f);
			glVertex3f(effect.m_End.x, effect.m_End.y, 1.9f);
			glEnd();
			Ellipse(effect.m_Start.x, effect.m_Start.y, 2, 1.4f * alpha, 1.4f * alpha, 1, 0.72f, 0.28f, alpha);
			Ellipse(effect.m_Start.x, effect.m_Start.y, 0.2f, 3, 3, 1, 0.58f, 0.17f, alpha * 0.22f);
		}
		else if (effect.m_Kind == EffectKind::Swing)
		{
			glBlendFunc(GL_SRC_ALPHA, GL_ONE);
			float direction = std::atan2(effect.m_End.y - effect.m_Start.y, effect.m_End.x - effect.m_Start.x);
			glBegin(GL_TRIANGLE_STRIP);
			for (int i = 0; i <= 18; ++i)
			{
				float angle = direction - 1.1f + i * 0.085f + progress;
				glColor4f(0.65f, 0.84f, 1, alpha * i / 18);
				glVertex3f(effect.m_Start.x + std::cos(angle) * 3.1f, effect.m_Start.y + std::sin(angle) * 3.1f, 1.5f);
				glColor4f(0.5f, 0.7f, 1, 0);
				glVertex3f(effect.m_Start.x + std::cos(angle) * 2.1f, effect.m_Start.y + std::sin(angle) * 2.1f, 1.5f);
			}
			glEnd();
		}
		else
		{
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			glLineWidth(2);
			glColor4f(1, effect.m_Kind == EffectKind::Hit ? 0.34f : 0.78f, 0.3f, alpha);
			glBegin(GL_LINES);
			for (int i = 0; i < 10; ++i)
			{
				float angle = i * 0.6283f;
				float radius = 0.3f + progress * (1.4f + (i % 3) * 0.5f);
				float x = effect.m_Start.x + std::cos(angle) * radius;
				float y = effect.m_Start.y + std::sin(angle) * radius;
				float z = 1.4f + std::sin(progress * 3.14f) * (i % 3) * 0.5f;
				glVertex3f(x, y, z);
				glVertex3f(x + std::cos(angle) * 0.4f, y + std::sin(angle) * 0.4f, z + 0.2f);
			}
			glEnd();
		}
	}
	glLineWidth(1);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	for (const Obstacle& obstacle : game.m_Obstacles)
	{
		if (obstacle.m_Style == 2 && Visible(obstacle, game.m_Player.m_Position))
		{
			for (int i = 0; i < 7; ++i)
			{
				Ellipse(obstacle.m_Position.x + std::sin(game.m_Elapsed * 0.12f + i) * 11, obstacle.m_Position.y - 25 + i * 8, 1.5f + i * 0.1f, 55, 9, 0.62f, 0.71f, 0.73f, 0.11f);
			}
		}
		if (obstacle.m_Style == 5 && Visible(obstacle, game.m_Player.m_Position))
		{
			glBlendFunc(GL_SRC_ALPHA, GL_ONE);
			Ellipse(obstacle.m_Position.x - 1.4f, obstacle.m_Position.y, obstacle.m_Height + 0.3f, 2, 2, 1, 0.7f, 0.3f, 0.26f);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		}
	}
}
