#include "stdafx.h"
#include "Renderer.h"
#include "Dependencies/freeglut.h"
#include <algorithm>
#include <cmath>

namespace
{
	const float Pi = 3.14159265f;
}

Vec2 Renderer::ScreenToWorld(int x, int y, Vec2 center) const
{
	float horizontal = (x - m_WindowSizeX * 0.5f) / m_Scale;
	float vertical = (m_WindowSizeY * 0.5f - y) / (m_Scale * 0.5373f);
	return Vec2(center.x + (horizontal + vertical) * 0.7071068f, center.y + (vertical - horizontal) * 0.7071068f);
}

void Renderer::UseMaterial(int material)
{
	if (material < 0)
	{
		glDisable(GL_TEXTURE_2D);
		return;
	}
	glEnable(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, m_Materials[material]);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
}

void Renderer::Ground(float x, float y, float width, float depth, float r, float g, float b, float alpha, float z)
{
	float left = x - width / 2;
	float right = x + width / 2;
	float front = y - depth / 2;
	float back = y + depth / 2;
	glColor4f(r, g, b, alpha);
	glBegin(GL_QUADS);
	glTexCoord2f(left / 6, front / 6);
	glVertex3f(left, front, z);
	glTexCoord2f(right / 6, front / 6);
	glVertex3f(right, front, z);
	glTexCoord2f(right / 6, back / 6);
	glVertex3f(right, back, z);
	glTexCoord2f(left / 6, back / 6);
	glVertex3f(left, back, z);
	glEnd();
}

void Renderer::Box(float x, float y, float width, float depth, float height, float r, float g, float b, float alpha)
{
	float left = x - width / 2;
	float right = x + width / 2;
	float front = y - depth / 2;
	float back = y + depth / 2;
	glBegin(GL_QUADS);
	glColor4f(r * 0.72f, g * 0.76f, b * 0.8f, alpha);
	glTexCoord2f(0, 0);
	glVertex3f(left, front, 0);
	glTexCoord2f(width / 5, 0);
	glVertex3f(right, front, 0);
	glTexCoord2f(width / 5, height / 5);
	glVertex3f(right, front, height);
	glTexCoord2f(0, height / 5);
	glVertex3f(left, front, height);
	glTexCoord2f(0, 0);
	glVertex3f(right, back, 0);
	glTexCoord2f(width / 5, 0);
	glVertex3f(left, back, 0);
	glTexCoord2f(width / 5, height / 5);
	glVertex3f(left, back, height);
	glTexCoord2f(0, height / 5);
	glVertex3f(right, back, height);
	glColor4f(r * 0.88f, g * 0.9f, b * 0.94f, alpha);
	glTexCoord2f(0, 0);
	glVertex3f(left, back, 0);
	glTexCoord2f(depth / 5, 0);
	glVertex3f(left, front, 0);
	glTexCoord2f(depth / 5, height / 5);
	glVertex3f(left, front, height);
	glTexCoord2f(0, height / 5);
	glVertex3f(left, back, height);
	glTexCoord2f(0, 0);
	glVertex3f(right, front, 0);
	glTexCoord2f(depth / 5, 0);
	glVertex3f(right, back, 0);
	glTexCoord2f(depth / 5, height / 5);
	glVertex3f(right, back, height);
	glTexCoord2f(0, height / 5);
	glVertex3f(right, front, height);
	glEnd();
	Ground(x, y, width, depth, r, g, b, alpha, height);
}

void Renderer::Ellipse(float x, float y, float z, float rx, float ry, float r, float g, float b, float alpha)
{
	UseMaterial(-1);
	glBegin(GL_TRIANGLE_FAN);
	glColor4f(r, g, b, alpha);
	glVertex3f(x, y, z);
	glColor4f(r, g, b, 0);
	for (int i = 0; i <= 32; ++i)
	{
		float angle = i * Pi / 16;
		glVertex3f(x + std::cos(angle) * rx, y + std::sin(angle) * ry, z);
	}
	glEnd();
}

void Renderer::Shadow(float x, float y, float width, float depth, float height)
{
	UseMaterial(-1);
	glDepthMask(GL_FALSE);
	// Layered projected silhouettes give the overcast sun a soft penumbra.
	for (int layer = 2; layer >= 0; --layer)
	{
		float spread = 0.25f + layer * 0.33f;
		float dx = height * 0.65f;
		float dy = height * 0.32f;
		float left = x - width / 2 - spread;
		float right = x + width / 2 + spread;
		float front = y - depth / 2 - spread;
		float back = y + depth / 2 + spread;
		glColor4f(0.025f, 0.045f, 0.06f, layer == 0 ? 0.16f : 0.055f);
		glBegin(GL_POLYGON);
		glVertex3f(left, front, 0.18f);
		glVertex3f(right, front, 0.18f);
		glVertex3f(right + dx, front + dy, 0.18f);
		glVertex3f(right + dx, back + dy, 0.18f);
		glVertex3f(left + dx, back + dy, 0.18f);
		glVertex3f(left, back, 0.18f);
		glEnd();
	}
	Ellipse(x, y, 0.19f, width * 0.65f + 0.3f, depth * 0.65f + 0.3f, 0.015f, 0.025f, 0.035f, 0.35f);
	glDepthMask(GL_TRUE);
}

void Renderer::Building(const Obstacle& obstacle, float alpha)
{
	float x = obstacle.m_Position.x;
	float y = obstacle.m_Position.y;
	float width = obstacle.m_Size.x;
	float depth = obstacle.m_Size.y;
	float height = obstacle.m_Height;
	bool brick = obstacle.m_Style == 1;
	UseMaterial(brick ? Brick : Concrete);
	Box(x, y, width, depth, height, brick ? 0.56f : 0.49f, brick ? 0.39f : 0.52f, brick ? 0.3f : 0.52f, alpha);
	if (height < 4)
	{
		return;
	}
	UseMaterial(Roof);
	glPushMatrix();
	glTranslatef(0, 0, height);
	Box(x, y, width + 0.9f, depth + 0.9f, 0.55f, 0.27f, 0.33f, 0.36f, alpha);
	glTranslatef(0, 0, 0.55f);
	Box(x + width * 0.25f, y + depth * 0.2f, 2, 2.5f, 1, 0.36f, 0.39f, 0.4f, alpha);
	glPopMatrix();
	UseMaterial(-1);
	// Window panes, mullions, door and a weathered sign break up each facade.
	for (float offset = -width * 0.5f + 3; offset < width * 0.5f - 1; offset += 4)
	{
		bool lit = static_cast<int>(x + offset) % 3 != 0;
		float paneY = y - depth / 2 - 0.025f;
		glColor4f(lit ? 1.0f : 0.2f, lit ? 0.7f : 0.32f, lit ? 0.33f : 0.39f, alpha);
		glBegin(GL_QUADS);
		glVertex3f(x + offset - 1, paneY, 3);
		glVertex3f(x + offset + 1, paneY, 3);
		glVertex3f(x + offset + 1, paneY, 5.4f);
		glVertex3f(x + offset - 1, paneY, 5.4f);
		glEnd();
		glColor4f(0.13f, 0.17f, 0.19f, alpha);
		glBegin(GL_LINES);
		glVertex3f(x + offset, paneY - 0.01f, 3);
		glVertex3f(x + offset, paneY - 0.01f, 5.4f);
		glVertex3f(x + offset - 1, paneY - 0.01f, 4.2f);
		glVertex3f(x + offset + 1, paneY - 0.01f, 4.2f);
		glEnd();
	}
	UseMaterial(Wood);
	Box(x - width * 0.3f, y - depth / 2 - 0.12f, 1.8f, 0.2f, 2.9f, 0.32f, 0.26f, 0.2f, alpha);
	UseMaterial(-1);
	glColor4f(0.93f, 0.8f, 0.53f, alpha);
	glRasterPos3f(x - width * 0.35f, y - depth / 2 - 0.15f, height - 1);
	for (const char* letter = obstacle.m_Name; *letter; ++letter)
	{
		glutBitmapCharacter(GLUT_BITMAP_8_BY_13, *letter);
	}
}

void Renderer::Prop(const Obstacle& obstacle, float alpha)
{
	float x = obstacle.m_Position.x;
	float y = obstacle.m_Position.y;
	float height = obstacle.m_Height;
	if (obstacle.m_Style == 3)
	{
		UseMaterial(Wood);
		Box(x, y, 0.7f, 0.7f, height * 0.7f, 0.37f, 0.28f, 0.2f, alpha);
		UseMaterial(-1);
		for (int layer = 0; layer < 3; ++layer)
		{
			float z = height * 0.4f + layer * 1.4f;
			float radius = 3.1f - layer * 0.55f;
			glBegin(GL_TRIANGLE_FAN);
			glColor4f(0.43f, 0.46f, 0.28f, alpha);
			glVertex3f(x, y, z + 2.7f);
			for (int i = 0; i <= 8; ++i)
			{
				float angle = i * Pi / 4;
				glColor4f(0.26f + (i % 3) * 0.04f, 0.34f + (i % 2) * 0.06f, 0.22f, alpha);
				glVertex3f(x + std::cos(angle) * radius, y + std::sin(angle) * radius, z);
			}
			glEnd();
		}
	}
	else if (obstacle.m_Style == 4)
	{
		UseMaterial(Concrete);
		Box(x, y, obstacle.m_Size.x, obstacle.m_Size.y, height, 0.42f, 0.44f, 0.42f, alpha);
	}
	else if (obstacle.m_Style == 5)
	{
		UseMaterial(-1);
		Box(x, y, 0.35f, 0.35f, height, 0.22f, 0.26f, 0.28f, alpha);
		glPushMatrix();
		glTranslatef(0, 0, height);
		Box(x - 1, y, 2.3f, 0.45f, 0.25f, 0.42f, 0.42f, 0.36f, alpha);
		Ground(x - 1.4f, y, 1, 0.8f, 1, 0.83f, 0.46f, alpha, 0.28f);
		glPopMatrix();
	}
	else
	{
		UseMaterial(Wood);
		glPushMatrix();
		glTranslatef(0, 0, 0.7f);
		Box(x, y, 3, 1, 0.2f, 0.45f, 0.3f, 0.17f, alpha);
		Box(x, y + 0.4f, 3, 0.18f, 0.8f, 0.45f, 0.3f, 0.17f, alpha);
		glPopMatrix();
	}
}

void Renderer::Person(const Actor& actor, float r, float g, float b, int weapon)
{
	UseMaterial(-1);
	if (actor.m_HitFlash > 0)
	{
		r = 1;
		g = 0.8f;
		b = 0.65f;
	}
	glPushMatrix();
	glTranslatef(actor.m_Position.x, actor.m_Position.y, 0.2f);
	glRotatef(std::atan2(actor.m_Facing.y, actor.m_Facing.x) * 180 / Pi + 90, 0, 0, 1);
	if (actor.m_Health <= 0)
	{
		glTranslatef(0, 0, 0.3f);
		glRotatef(90, 1, 0, 0);
	}
	float walk = std::sin(actor.m_WalkPhase) * 28 * actor.m_Moving;
	for (int side = -1; side <= 1; side += 2)
	{
		glPushMatrix();
		glTranslatef(side * 0.28f, 0, 1.15f);
		glRotatef(walk * side, 1, 0, 0);
		glTranslatef(0, 0, -1.05f);
		Box(0, 0, 0.4f, 0.45f, 1.05f, 0.16f, 0.21f, 0.26f);
		Box(0, -0.12f, 0.44f, 0.7f, 0.22f, 0.09f, 0.12f, 0.14f);
		glPopMatrix();
	}
	glPushMatrix();
	glTranslatef(0, 0, 1.15f);
	Box(0, 0, 1.1f, 0.64f, 1.05f, r, g, b);
	Box(0, -0.34f, 0.55f, 0.12f, 0.75f, r * 0.65f, g * 0.65f, b * 0.65f);
	glTranslatef(0, 0, 1.15f);
	Box(0, -0.06f, 0.65f, 0.63f, 0.65f, 0.78f, 0.64f, 0.5f);
	glTranslatef(0, 0, 0.54f);
	Box(0, 0, 0.7f, 0.68f, 0.18f, 0.14f, 0.16f, 0.17f);
	glPopMatrix();
	for (int side = -1; side <= 1; side += 2)
	{
		glPushMatrix();
		glTranslatef(side * 0.7f, 0, 2.05f);
		float attack = weapon == 1 ? -78.0f : actor.m_Cooldown > 0.35f ? -65.0f : -walk * side;
		glRotatef(actor.m_Surrender ? -165.0f : attack, 1, 0, 0);
		glTranslatef(0, 0, -0.9f);
		Box(0, 0, 0.3f, 0.35f, 0.9f, r * 0.9f, g * 0.9f, b * 0.9f);
		Box(0, 0, 0.32f, 0.37f, 0.25f, 0.78f, 0.64f, 0.5f);
		if (side == 1 && weapon > 0 && !actor.m_Surrender)
		{
			Box(0, -0.12f, 0.2f, weapon == 1 ? 0.8f : 1.6f, 0.2f, 0.12f, 0.15f, 0.17f);
		}
		glPopMatrix();
	}
	glPopMatrix();
}

bool Renderer::Visible(const Obstacle& obstacle, Vec2 player) const
{
	float dx = obstacle.m_Position.x - player.x;
	float dy = obstacle.m_Position.y - player.y;
	float extent = (obstacle.m_Size.x + obstacle.m_Size.y) * 0.71f + obstacle.m_Height + 15;
	return std::abs((dx - dy) * 0.7071f) < m_WindowSizeX / (2 * m_Scale) + extent &&
		std::abs((dx + dy) * 0.38f) < m_WindowSizeY / (2 * m_Scale) + extent;
}

bool Renderer::OccludesPlayer(const Obstacle& obstacle, Vec2 player) const
{
	if (obstacle.m_Height < 4)
	{
		return false;
	}
	float dx = obstacle.m_Position.x - player.x;
	float dy = obstacle.m_Position.y - player.y;
	float width = obstacle.m_Style == 3 ? 7 : obstacle.m_Size.x + obstacle.m_Size.y;
	float horizontal = (dx - dy) * 0.7071f;
	float vertical = (dx + dy) * 0.38f;
	float extent = width * 0.19f;
	return dx + dy < width * 0.5f && std::abs(horizontal) < width * 0.36f + 1.5f &&
		vertical - extent < 2.7f && vertical + extent + obstacle.m_Height * 0.843f > 0.2f;
}

void Renderer::Draw(const TutorialGame& game, bool aiming, int mouseX, int mouseY)
{
	glBindFramebuffer(GL_FRAMEBUFFER, m_PostReady ? m_Framebuffer : 0);
	glViewport(0, 0, m_WindowSizeX, m_WindowSizeY);
	glClearColor(0.19f, 0.24f, 0.27f, 1);
	glDepthMask(GL_TRUE);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	glUseProgram(0);
	glEnable(GL_DEPTH_TEST);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glOrtho(-m_WindowSizeX / (2 * m_Scale), m_WindowSizeX / (2 * m_Scale), -m_WindowSizeY / (2 * m_Scale), m_WindowSizeY / (2 * m_Scale), -800, 800);
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();
	glRotatef(-57.5f, 1, 0, 0);
	glRotatef(45, 0, 0, 1);
	glTranslatef(-game.m_Player.m_Position.x, -game.m_Player.m_Position.y, 0);
	Terrain(game);
	for (const Obstacle& obstacle : game.m_Obstacles)
	{
		if (obstacle.m_Style != 2 && Visible(obstacle, game.m_Player.m_Position))
		{
			Shadow(obstacle.m_Position.x, obstacle.m_Position.y, obstacle.m_Size.x, obstacle.m_Size.y, obstacle.m_Height);
		}
	}
	for (const Actor& actor : game.m_Residents)
	{
		Shadow(actor.m_Position.x, actor.m_Position.y, 1, 0.8f, 2.9f);
	}
	for (const Actor& actor : game.m_Enemies)
	{
		Shadow(actor.m_Position.x, actor.m_Position.y, 1, 0.8f, 2.9f);
	}
	Shadow(game.m_Player.m_Position.x, game.m_Player.m_Position.y, 1, 0.8f, 2.9f);
	if (m_Opacity.size() != game.m_Obstacles.size() || game.m_Elapsed < m_LastSceneTime)
	{
		m_Opacity.assign(game.m_Obstacles.size(), 1);
	}
	float fadeStep = (std::min)(0.1f, (std::max)(0.0f, game.m_Elapsed - m_LastSceneTime)) * 4;
	m_LastSceneTime = game.m_Elapsed;
	std::vector<size_t> transparent;
	for (size_t i = 0; i < game.m_Obstacles.size(); ++i)
	{
		const Obstacle& obstacle = game.m_Obstacles[i];
		float target = OccludesPlayer(obstacle, game.m_Player.m_Position) ? 0.23f : 1;
		m_Opacity[i] += (std::max)(-fadeStep, (std::min)(fadeStep, target - m_Opacity[i]));
		if (obstacle.m_Style == 2 || !Visible(obstacle, game.m_Player.m_Position))
		{
			continue;
		}
		if (m_Opacity[i] < 0.995f)
		{
			transparent.push_back(i);
		}
		else if (obstacle.m_Style < 2)
		{
			Building(obstacle, 1);
		}
		else
		{
			Prop(obstacle, 1);
		}
	}
	UseMaterial(-1);
	Vec2 camera = TutorialGame::CameraPosition();
	Box(camera.x, camera.y, 0.5f, 0.5f, 5, 0.5f, 0.56f, 0.59f);
	Ground(camera.x, camera.y, 1.5f, 1, game.m_Camera ? 0.2f : 1, game.m_Camera ? 0.8f : 0.12f, 0.16f, 1, 5.2f);
	if (game.m_Quest < 2)
	{
		Vec2 bag = TutorialGame::BagPosition();
		Box(bag.x, bag.y, 1.8f, 1.1f, 0.8f, 0.07f, 0.09f, 0.12f);
		Ground(bag.x, bag.y, 0.15f, 1.12f, 0.85f, 0.66f, 0.31f, 1, 0.82f);
	}
	for (size_t i = 0; i < game.m_Residents.size(); ++i)
	{
		Person(game.m_Residents[i], 0.32f + (i % 3) * 0.1f, 0.4f + (i % 4) * 0.06f, 0.36f + (i % 5) * 0.05f);
	}
	for (const Actor& enemy : game.m_Enemies)
	{
		Person(enemy, enemy.m_Surrender ? 0.7f : 0.55f, enemy.m_Surrender ? 0.62f : 0.26f, 0.22f, 1);
		if (enemy.m_Health > 0)
		{
			glColor3f(1, 0.73f, 0.35f);
			glRasterPos3f(enemy.m_Position.x, enemy.m_Position.y, 4);
			const char* label = enemy.m_Surrender ? "F: SUBDUE" : enemy.m_Alert ? "!" : "PATROL";
			while (*label)
			{
				glutBitmapCharacter(GLUT_BITMAP_8_BY_13, *label++);
			}
		}
	}
	Person(game.m_Player, 0.23f, 0.56f, 0.73f, game.m_Weapon);
	std::sort(transparent.begin(), transparent.end(), [&](size_t a, size_t b)
	{
		const Vec2& first = game.m_Obstacles[a].m_Position;
		const Vec2& second = game.m_Obstacles[b].m_Position;
		return first.x + first.y > second.x + second.y;
	});
	glDepthMask(GL_FALSE);
	for (size_t index : transparent)
	{
		const Obstacle& obstacle = game.m_Obstacles[index];
		if (obstacle.m_Style < 2)
		{
			Building(obstacle, m_Opacity[index]);
		}
		else
		{
			Prop(obstacle, m_Opacity[index]);
		}
	}
	Effects(game);
	glDepthMask(GL_TRUE);
	UseMaterial(-1);
	if (m_PostReady)
	{
		PostProcess(game.m_Player.m_HitFlash);
	}
	Hud(game, aiming);
	Crosshair(game, aiming, mouseX, mouseY);
}
