#include "stdafx.h"
#include "Renderer.h"
#include <cmath>

void Renderer::Terrain(const TutorialGame& game)
{
	UseMaterial(Grass);
	Ground(180, 140, TutorialGame::WorldWidth, TutorialGame::WorldHeight, 0.36f, 0.4f, 0.3f, 1, 0);
	if (game.m_FirstLevel)
	{
		UseMaterial(Concrete);
		Ground(16, 16, 10, 10, 0.45f, 0.4f, 0.3f, 1, 0.03f);
		for (const Obstacle& obstacle : game.m_Obstacles)
		{
			if (obstacle.m_Style == 2 && Visible(obstacle, game.m_Player.m_Position))
			{
				Reservoir(obstacle, game.m_Elapsed);
			}
		}
		return;
	}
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
	UseMaterial(Concrete);
	Ground(lake.m_Position.x, lake.m_Position.y, lake.m_Size.x + 1, lake.m_Size.y + 1, 0.42f, 0.45f, 0.41f, 1, 0.05f);
	UseMaterial(-1);
	glUseProgram(m_EnvironmentShader);
	if (m_EnvironmentShader)
	{
		glUniform1f(glGetUniformLocation(m_EnvironmentShader, "u_Time"), time);
		glUniform1i(glGetUniformLocation(m_EnvironmentShader, "u_Fire"), 0);
	}
	Ground(lake.m_Position.x, lake.m_Position.y, lake.m_Size.x, lake.m_Size.y, 0.1f, 0.28f, 0.36f, 1, 0.16f);
	glUseProgram(0);
}

void Renderer::Effects(const TutorialGame& game)
{
	UseMaterial(-1);
	glDepthMask(GL_FALSE);
	if (game.m_FirstLevel)
	{
		Box(16, 16, 1.2f, 1.2f, 0.4f, 0.3f, 0.2f, 0.1f);
		glUseProgram(m_EnvironmentShader);
		if (m_EnvironmentShader)
		{
			glUniform1f(glGetUniformLocation(m_EnvironmentShader, "u_Time"), game.m_Elapsed);
			glUniform1i(glGetUniformLocation(m_EnvironmentShader, "u_Fire"), 1);
		}
		glColor4f(1, 0.5f, 0.1f, 0.7f);
		glBegin(GL_QUADS);
		glTexCoord2f(0, 0);
		glVertex3f(15, 17, 0.4f);
		glTexCoord2f(1, 0);
		glVertex3f(17, 15, 0.4f);
		glTexCoord2f(1, 1);
		glVertex3f(17, 15, 4);
		glTexCoord2f(0, 1);
		glVertex3f(15, 17, 4);
		glEnd();
		glUseProgram(0);
	}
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
		if (!game.m_FirstLevel && obstacle.m_Style == 2 && Visible(obstacle, game.m_Player.m_Position))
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
