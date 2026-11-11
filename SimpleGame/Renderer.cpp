#include "stdafx.h"
#include "Renderer.h"
#include "KoreanText.h"
#include "ProfileLog.h"
#include <algorithm>
#include <cmath>

namespace
{
	const float Pi = 3.14159265f;
}

float Renderer::BaseCameraScale() const
{
	return (std::max)(4.0f, m_WindowSizeY / 82.0f);
}

float Renderer::CameraScale() const
{
	return BaseCameraScale() * m_CameraZoom;
}

void Renderer::ZoomCamera(double steps)
{
	if (!std::isfinite(steps))
	{
		return;
	}
	double zoom = m_CameraZoom * std::pow(1.1, steps);
	m_CameraZoom = static_cast<float>((std::max)(double(MinimumZoom), (std::min)(double(MaximumZoom), zoom)));
}

Vec2 Renderer::ScreenToWorld(int x, int y, Vec2 center) const
{
	float scale = CameraScale();
	float horizontal = (x - m_WindowSizeX * 0.5f) / scale;
	float vertical = (m_WindowSizeY * 0.5f - y) / (scale * 0.5373f);
	return Vec2(center.x + (horizontal + vertical) * 0.7071068f, center.y + (vertical - horizontal) * 0.7071068f);
}

void Renderer::UseMaterial(int material)
{
	m_Texture = material < 0 ? 0 : m_Materials[material];
}

void Renderer::Ground(float x, float y, float width, float depth, float r, float g, float b, float alpha, float z)
{
	float left = x - width / 2;
	float right = x + width / 2;
	float front = y - depth / 2;
	float back = y + depth / 2;
	Tint(r, g, b, alpha);
	BeginMesh(Primitive::Quads);
	Uv(left / 6, front / 6);
	Vertex(left, front, z);
	Uv(right / 6, front / 6);
	Vertex(right, front, z);
	Uv(right / 6, back / 6);
	Vertex(right, back, z);
	Uv(left / 6, back / 6);
	Vertex(left, back, z);
	SubmitMesh();
}

void Renderer::Box(float x, float y, float width, float depth, float height, float r, float g, float b, float alpha)
{
	BeginMesh(Primitive::Quads);
	for (int i = 0; i < 20; ++i)
	{
		int face = i / 4;
		float shade = face < 2 ? 0.76f : face < 4 ? 0.9f : 1.0f;
		Tint(r * shade, g * shade, b * shade, alpha);
		float px = m_ModelVertices[i * 3];
		float py = m_ModelVertices[i * 3 + 1];
		float pz = m_ModelVertices[i * 3 + 2];
		float u = face < 2 ? (px + 0.5f) * width / 5 : (py + 0.5f) * depth / 5;
		Uv(face == 4 ? (x + px * width) / 6 : u, face == 4 ? (y + py * depth) / 6 : pz * height / 5);
		Vertex(x + px * width, y + py * depth, pz * height);
	}
	SubmitMesh();
}

void Renderer::Ellipse(float x, float y, float z, float rx, float ry, float r, float g, float b, float alpha)
{
	UseMaterial(-1);
	BeginMesh(Primitive::Fan);
	Tint(r, g, b, alpha);
	Vertex(x, y, z);
	Tint(r, g, b, 0);
	for (int i = 0; i <= 32; ++i)
	{
		Vertex(x + m_ModelVertices[60 + i * 3] * rx, y + m_ModelVertices[61 + i * 3] * ry, z);
	}
	SubmitMesh();
}

void Renderer::Shadow(float x, float y, float width, float depth, float height)
{
	ProfileLog::Get().Count("render.shadow_objects");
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
		Tint(0.025f, 0.045f, 0.06f, layer == 0 ? 0.16f : 0.055f);
		BeginMesh(Primitive::Fan);
		Vertex(left, front, 0.18f);
		Vertex(right, front, 0.18f);
		Vertex(right + dx, front + dy, 0.18f);
		Vertex(right + dx, back + dy, 0.18f);
		Vertex(left + dx, back + dy, 0.18f);
		Vertex(left, back, 0.18f);
		SubmitMesh();
	}
	Ellipse(x, y, 0.19f, width * 0.65f + 0.3f, depth * 0.65f + 0.3f, 0.015f, 0.025f, 0.035f, 0.35f);
	glDepthMask(GL_TRUE);
}

void Renderer::Building(const Obstacle& obstacle, float alpha)
{
	ProfileLog::Get().Count("render.building_objects");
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
	PushTransform();
	Translate(0, 0, height);
	Box(x, y, width + 0.9f, depth + 0.9f, 0.55f, 0.27f, 0.33f, 0.36f, alpha);
	Translate(0, 0, 0.55f);
	Box(x + width * 0.25f, y + depth * 0.2f, 2, 2.5f, 1, 0.36f, 0.39f, 0.4f, alpha);
	PopTransform();
	UseMaterial(-1);
	// Window panes, mullions, door and a weathered sign break up each facade.
	for (float offset = -width * 0.5f + 3; offset < width * 0.5f - 1; offset += 4)
	{
		bool lit = static_cast<int>(x + offset) % 3 != 0;
		float paneY = y - depth / 2 - 0.025f;
		Tint(lit ? 1.0f : 0.2f, lit ? 0.7f : 0.32f, lit ? 0.33f : 0.39f, alpha);
		BeginMesh(Primitive::Quads);
		Vertex(x + offset - 1, paneY, 3);
		Vertex(x + offset + 1, paneY, 3);
		Vertex(x + offset + 1, paneY, 5.4f);
		Vertex(x + offset - 1, paneY, 5.4f);
		SubmitMesh();
		Tint(0.13f, 0.17f, 0.19f, alpha);
		BeginMesh(Primitive::Lines);
		Vertex(x + offset, paneY - 0.01f, 3);
		Vertex(x + offset, paneY - 0.01f, 5.4f);
		Vertex(x + offset - 1, paneY - 0.01f, 4.2f);
		Vertex(x + offset + 1, paneY - 0.01f, 4.2f);
		SubmitMesh();
	}
	UseMaterial(Wood);
	Box(x - width * 0.3f, y - depth / 2 - 0.12f, 1.8f, 0.2f, 2.9f, 0.32f, 0.26f, 0.2f, alpha);
	UseMaterial(-1);
	Tint(0.93f, 0.8f, 0.53f, alpha);
	DrawLabel(x - width * 0.35f, y - depth / 2 - 0.15f, height - 1, KoreanLabel(obstacle.m_Name));
}

void Renderer::Prop(const Obstacle& obstacle, float alpha)
{
	ProfileLog::Get().Count("render.prop_objects");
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
			BeginMesh(Primitive::Fan);
			Tint(0.43f, 0.46f, 0.28f, alpha);
			Vertex(x, y, z + 2.7f);
			for (int i = 0; i <= 8; ++i)
			{

				Tint(0.26f + (i % 3) * 0.04f, 0.34f + (i % 2) * 0.06f, 0.22f, alpha);
				Vertex(x + m_ModelVertices[60 + i * 12] * radius, y + m_ModelVertices[61 + i * 12] * radius, z);
			}
			SubmitMesh();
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
		PushTransform();
		Translate(0, 0, height);
		Box(x - 1, y, 2.3f, 0.45f, 0.25f, 0.42f, 0.42f, 0.36f, alpha);
		Ground(x - 1.4f, y, 1, 0.8f, 1, 0.83f, 0.46f, alpha, 0.28f);
		PopTransform();
	}
	else if (obstacle.m_Style == 7)
	{
		UseMaterial(Wood);
		Box(x, y, obstacle.m_Size.x, obstacle.m_Size.y, height, 0.53f, 0.36f, 0.2f, alpha);
		UseMaterial(-1);
		for (int side = -1; side <= 1; side += 2)
		{
			Ground(x + side * obstacle.m_Size.x * 0.3f, y, 0.18f, obstacle.m_Size.y,
				0.22f, 0.25f, 0.24f, alpha, height + 0.02f);
		}
	}
	else if (obstacle.m_Style == 8)
	{
		UseMaterial(-1);
		float tint = std::fmod(std::abs(x + y), 3.0f) * 0.06f;
		Box(x, y, 4.5f, 2, 0.95f, 0.24f + tint, 0.36f, 0.4f, alpha);
		PushTransform();
		Translate(0, 0, 0.95f);
		Box(x - 0.25f, y, 2.3f, 1.75f, 0.75f, 0.16f, 0.24f, 0.28f, alpha);
		Ground(x - 0.25f, y, 1.6f, 1.5f, 0.38f, 0.49f, 0.51f, alpha, 0.77f);
		PopTransform();
		for (int side = -1; side <= 1; side += 2)
		{
			Box(x - 1.35f, y + side * 0.9f, 0.8f, 0.25f, 0.6f, 0.09f, 0.1f, 0.11f, alpha);
			Box(x + 1.35f, y + side * 0.9f, 0.8f, 0.25f, 0.6f, 0.09f, 0.1f, 0.11f, alpha);
		}
	}
	else if (obstacle.m_Style == 9)
	{
		UseMaterial(Brick);
		Box(x, y, obstacle.m_Size.x, obstacle.m_Size.y, 0.65f, 0.48f, 0.35f, 0.28f, alpha);
		UseMaterial(-1);
		PushTransform();
		Translate(0, 0, 0.65f);
		Box(x, y, obstacle.m_Size.x - 0.3f, obstacle.m_Size.y - 0.3f, height - 0.65f,
			0.26f, 0.42f, 0.22f, alpha);
		PopTransform();
		for (int flower = 0; flower < 5; ++flower)
		{
			Ellipse(x - obstacle.m_Size.x * 0.35f + flower * obstacle.m_Size.x * 0.175f,
				y, height + 0.03f, 0.22f, 0.22f, 0.88f, 0.59f, 0.3f, alpha);
		}
	}
	else
	{
		UseMaterial(Wood);
		PushTransform();
		Translate(0, 0, 0.7f);
		Box(x, y, 3, 1, 0.2f, 0.45f, 0.3f, 0.17f, alpha);
		Box(x, y + 0.4f, 3, 0.18f, 0.8f, 0.45f, 0.3f, 0.17f, alpha);
		PopTransform();
	}
}

void Renderer::Person(const Character& actor, float r, float g, float b, int weapon)
{
	ProfileLog::Get().Count("render.character_objects");
	UseMaterial(-1);
	if (actor.m_HitFlash > 0)
	{
		r = 1;
		g = 0.8f;
		b = 0.65f;
	}
	PushTransform();
	Translate(actor.m_Position.x, actor.m_Position.y, 0.2f);
	Rotate(std::atan2(actor.m_Facing.y, actor.m_Facing.x) * 180 / Pi + 90, 0, 0, 1);
	if (actor.m_Health <= 0)
	{
		Translate(0, 0, 0.3f);
		Rotate(90, 1, 0, 0);
	}
	float walk = std::sin(actor.m_WalkPhase) * 28 * actor.m_Moving;
	for (int side = -1; side <= 1; side += 2)
	{
		PushTransform();
		Translate(side * 0.28f, 0, 1.15f);
		Rotate(walk * side, 1, 0, 0);
		Translate(0, 0, -1.05f);
		Box(0, 0, 0.4f, 0.45f, 1.05f, 0.16f, 0.21f, 0.26f);
		Box(0, -0.12f, 0.44f, 0.7f, 0.22f, 0.09f, 0.12f, 0.14f);
		PopTransform();
	}
	PushTransform();
	Translate(0, 0, 1.15f);
	Box(0, 0, 1.1f, 0.64f, 1.05f, r, g, b);
	Box(0, -0.34f, 0.55f, 0.12f, 0.75f, r * 0.65f, g * 0.65f, b * 0.65f);
	Translate(0, 0, 1.15f);
	Box(0, -0.06f, 0.65f, 0.63f, 0.65f, 0.78f, 0.64f, 0.5f);
	Translate(0, 0, 0.54f);
	Box(0, 0, 0.7f, 0.68f, 0.18f, 0.14f, 0.16f, 0.17f);
	PopTransform();
	for (int side = -1; side <= 1; side += 2)
	{
		PushTransform();
		Translate(side * 0.7f, 0, 2.05f);
		float attack = weapon == 1 ? -78.0f : actor.m_Cooldown > 0.35f ? -65.0f : -walk * side;
		Rotate(actor.m_Surrender ? -165.0f : attack, 1, 0, 0);
		Translate(0, 0, -0.9f);
		Box(0, 0, 0.3f, 0.35f, 0.9f, r * 0.9f, g * 0.9f, b * 0.9f);
		Box(0, 0, 0.32f, 0.37f, 0.25f, 0.78f, 0.64f, 0.5f);
		if (side == 1 && weapon > 0 && !actor.m_Surrender)
		{
			Box(0, -0.12f, 0.2f, weapon == 1 ? 0.8f : 1.6f, 0.2f, 0.12f, 0.15f, 0.17f);
		}
		PopTransform();
	}
	PopTransform();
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
	auto now = std::chrono::steady_clock::now();
	PollGpuTimers();
	m_FrameTimings = FrameTimings();
	if (!m_HasFrame)
	{
		m_FpsStart = now;
	}
	else
	{
		// Frame-start intervals include buffer swap and event-loop waiting.
		++m_FpsFrames;
		double seconds = std::chrono::duration<double>(now - m_FpsStart).count();
		if (seconds >= 0.5)
		{
			m_Fps = m_FpsFrames / seconds;
			m_FpsFrames = 0;
			m_FpsStart = now;
		}
	}
	m_DrawCalls = 0;
	m_TextDrawCalls = 0;
	m_StreamUsedBytes = 0;
	glActiveTexture(GL_TEXTURE0);
	glBindFramebuffer(GL_FRAMEBUFFER, m_PostReady ? m_Framebuffer : 0);
	glViewport(0, 0, m_WindowSizeX, m_WindowSizeY);
	glClearColor(0.19f, 0.24f, 0.27f, 1);
	glDepthMask(GL_TRUE);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	UseShader(0);
	glEnable(GL_DEPTH_TEST);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	float scale = CameraScale();
	float halfWidth = m_WindowSizeX / (2 * scale);
	float halfHeight = m_WindowSizeY / (2 * scale);
	SetProjection(-halfWidth, halfWidth, -halfHeight, halfHeight, -800, 800);
	ResetTransform();
	Rotate(-57.5f, 1, 0, 0);
	Rotate(45, 0, 0, 1);
	Translate(-game.m_Player.m_Position.x, -game.m_Player.m_Position.y, 0);
	auto sectionStart = std::chrono::steady_clock::now();
	BuildScene(game);
	m_FrameTimings.buildSceneMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - sectionStart).count();
	SceneView view;
	view.m_Center = game.m_Player.m_Position;
	view.m_Scale = scale;
	view.m_Width = m_WindowSizeX;
	view.m_Height = m_WindowSizeY;
	RenderScene(m_Scene, view);
	glDepthMask(GL_TRUE);
	UseMaterial(-1);
	if (m_PostReady)
	{
		sectionStart = std::chrono::steady_clock::now();
		bool gpuTiming = BeginGpuTimer(GpuPost);
		PostProcess(game.m_Player.m_HitFlash);
		if (gpuTiming)
		{
			EndGpuTimer(GpuPost);
		}
		m_FrameTimings.postProcessMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - sectionStart).count();
	}
	sectionStart = std::chrono::steady_clock::now();
	glDisable(GL_DEPTH_TEST);
	SetProjection(0, m_WindowSizeX, m_WindowSizeY, 0, -1, 1);
	ResetTransform();
	m_Overlay.Clear();
	m_Overlay.Root() = game.m_OverlayRoot;
	SceneRect screen(0, 0, float(m_WindowSizeX), float(m_WindowSizeY));
	AddDrawable(m_Overlay.Root(), game.m_HudActor, screen, 0, ScenePass::Overlay,
		[this, &game, aiming]()
		{
			Translate(game.m_HudActor.m_Position.x, game.m_HudActor.m_Position.y, 0);
			Hud(game, aiming);
		});
	AddDrawable(m_Overlay.Root(), game.m_CrosshairActor, screen, 0, ScenePass::Overlay,
		[this, &game, aiming, mouseX, mouseY]()
		{
			Translate(game.m_CrosshairActor.m_Position.x, game.m_CrosshairActor.m_Position.y, 0);
			Crosshair(game, aiming, mouseX, mouseY);
		});
	view.m_ScreenSpace = true;
	RenderScene(m_Overlay, view);
	m_FrameTimings.overlayMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - sectionStart).count();
	// Snapshot after all passes, including the HUD and crosshair. Display this
	// completed frame next time so the statistics also include their own text.
	m_LastDrawCalls = m_DrawCalls;
	m_LastTextDrawCalls = m_TextDrawCalls;
	m_HasFrame = true;
	// Dynamic callbacks borrow the game only for this synchronous draw.
	sectionStart = std::chrono::steady_clock::now();
	for (Actor* cell : m_DynamicCells)
	{
		if (cell)
		{
			cell->ClearChildren();
		}
	}
	m_Overlay.Clear();
	m_FrameTimings.cleanupMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - sectionStart).count();
	++m_GpuFrame;
}
