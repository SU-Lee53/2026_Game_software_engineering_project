#include "stdafx.h"
#include "Renderer.h"
#include "KoreanText.h"
#include "ProfileLog.h"
#include "StoryWorld.h"
#include "WorldAssets.h"
#include "StoryGame.h"
#include "CityLayout.h"
#include <algorithm>
#include <cmath>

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

void Renderer::UpdateAimCamera(bool aiming, int mouseX, int mouseY, float dt)
{
	constexpr float deadZone = 0.30f; // Fraction of the distance from center to the edge.
	constexpr float maxPan = 0.15f;
	Vec2 target;
	if (aiming && m_WindowSizeX > 0 && m_WindowSizeY > 0)
	{
		const float x = 2.0f * mouseX / m_WindowSizeX - 1.0f;
		const float y = 2.0f * mouseY / m_WindowSizeY - 1.0f;
		const float extent = (std::max)(std::abs(x), std::abs(y));
		if (extent > deadZone)
		{
			const float strength = ((std::min)(extent, 1.0f) - deadZone) / (1.0f - deadZone);
			target = Vec2(x / extent * strength * maxPan, y / extent * strength * maxPan);
		}
	}
	const float blend = 1.0f - std::exp(-12.0f * dt);
	m_AimPan.x += (target.x - m_AimPan.x) * blend;
	m_AimPan.y += (target.y - m_AimPan.y) * blend;
}

Vec2 Renderer::GroundOffset(float pixelsX, float pixelsY) const
{
	const float scale = CameraScale();
	const float horizontal = pixelsX / scale;
	const float vertical = -pixelsY / (scale * 0.5372996f);
	return Vec2((horizontal + vertical) * 0.7071068f, (vertical - horizontal) * 0.7071068f);
}

Vec2 Renderer::CameraCenter(Vec2 player) const
{
	const Vec2 offset = GroundOffset(m_AimPan.x * m_WindowSizeX, m_AimPan.y * m_WindowSizeY);
	return Vec2(player.x + offset.x, player.y + offset.y);
}

Vec2 Renderer::ScreenToWorld(int x, int y, Vec2 player) const
{
	const Vec2 center = CameraCenter(player);
	const Vec2 offset = GroundOffset(x - m_WindowSizeX * 0.5f, y - m_WindowSizeY * 0.5f);
	return Vec2(center.x + offset.x, center.y + offset.y);
}

void Renderer::UseMaterial(int material)
{
	m_CurrentMaterial = material;
	m_Texture = material < 0 ? 0 : m_Materials[material];
}

void Renderer::Ground(float x, float y, float width, float depth, float r, float g, float b, float alpha, float z)
{
	m_Triangles.clear();
	for (MeshVertex vertex : m_GroundTile)
	{
		vertex.x = x + vertex.x * width;
		vertex.y = y + vertex.y * depth;
		vertex.z = z;
		vertex.u = vertex.x / 6;
		vertex.v = vertex.y / 6;
		vertex.r = r * (m_CurrentMaterial < 0 ? 1 : m_MaterialScale[m_CurrentMaterial][0]);
		vertex.g = g * (m_CurrentMaterial < 0 ? 1 : m_MaterialScale[m_CurrentMaterial][1]);
		vertex.b = b * (m_CurrentMaterial < 0 ? 1 : m_MaterialScale[m_CurrentMaterial][2]);
		vertex.a = alpha;
		m_Triangles.push_back(vertex);
	}
	SubmitVertices(m_Triangles, Multiply(m_Projection, m_Transform));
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
		Vertex(x + m_CircleVertices[i * 2] * rx, y + m_CircleVertices[i * 2 + 1] * ry, z);
	}
	SubmitMesh();
}

void Renderer::Shadow(Vec2 center, Vec2 size, float height, float yaw, bool person)
{
	ProfileLog::Get().Count("render.shadow_objects");
	UseMaterial(-1);
	glDepthMask(GL_FALSE);
	Vec2 cast(height * m_ShadowCast.x, height * m_ShadowCast.y);
	if (yaw != 0)
	{
		PushTransform();
		Translate(center.x, center.y, 0);
		Rotate(yaw, 0, 0, 1);
		center = Vec2(0, 0);
		// Express the world-space light displacement in the building's frame.
		const float angle = yaw * 0.01745329252f;
		const float c = std::cos(angle);
		const float s = std::sin(angle);
		cast = Vec2(c * cast.x + s * cast.y, -s * cast.x + c * cast.y);
	}

	Vec2 middle(center.x + cast.x * 0.5f, center.y + cast.y * 0.5f);
	Vec2 outline[16];
	int count = 6;
	if (person)
	{
		count = 16;
		const float length = std::hypot(cast.x, cast.y);
		const Vec2 axis = length > 0.001f ? Vec2(cast.x / length, cast.y / length) : Vec2(1, 0);
		for (int i = 0; i < count; ++i)
		{
			const float angle = i * 6.2831853f / count;
			const float along = (0.5f * length + 0.43f) * std::cos(angle);
			const float across = size.x * 0.52f * std::sin(angle);
			outline[i] = Vec2(middle.x + axis.x * along - axis.y * across, middle.y + axis.y * along + axis.x * across);
		}
	}
	else
	{
		const float left = center.x - size.x * 0.5f;
		const float right = center.x + size.x * 0.5f;
		const float front = center.y - size.y * 0.5f;
		const float back = center.y + size.y * 0.5f;
		const Vec2 corners[] = { { left, front }, { right, front }, { right, back }, { left, back } };
		const int start = cast.y >= 0 ? (cast.x >= 0 ? 0 : 1) : (cast.x >= 0 ? 3 : 2);
		const int cornerOrder[] = { 0, 1, 1, 2, 3, 3 };
		for (int i = 0; i < count; ++i)
		{
			const Vec2 corner = corners[(start + cornerOrder[i]) % 4];
			outline[i] = i >= 2 && i <= 4 ? Vec2(corner.x + cast.x, corner.y + cast.y) : corner;
		}
	}
	const float opacity = (person ? 0.38f : 0.28f) * (0.22f + 0.78f * m_Daylight);
	// Fill the hull once. Its adjoining fringe fades continuously to the ground.
	auto shadowVertex = [&](Vec2 p, float alpha)
	{
		Tint(0.045f, 0.065f, 0.105f, alpha);
		Vertex(p.x, p.y, 0.18f);
	};
	Vec2 inner[16];
	for (int i = 0; i < count; ++i)
	{
		const Vec2 delta(outline[i].x - middle.x, outline[i].y - middle.y);
		const float radius = (std::max)(0.001f, std::hypot(delta.x, delta.y));
		const float inset = person ? 0.48f : (std::min)(0.32f, 0.85f / radius);
		inner[i] = Vec2(outline[i].x - delta.x * inset, outline[i].y - delta.y * inset);
	}
	BeginMesh(Primitive::Fan);
	for (int i = 0; i < count; ++i) shadowVertex(inner[i], opacity);
	SubmitMesh();
	BeginMesh(Primitive::Strip);
	for (int i = 0; i <= count; ++i)
	{
		shadowVertex(inner[i % count], opacity);
		shadowVertex(outline[i % count], 0);
	}
	SubmitMesh();
	if (yaw != 0)
	{
		PopTransform();
	}
	glDepthMask(GL_TRUE);
}

const char* Renderer::BuildingModel(const Obstacle& obstacle) const
{
	return WorldAssets::ModelName(obstacle);
}

float Renderer::BuildingScale(const Obstacle& obstacle) const
{
	return WorldAssets::FitScale(obstacle);
}

float Renderer::VisualHeight(const Obstacle& obstacle) const
{
	if (!obstacle.m_ResourceModel.empty())
	{
		const auto* binding = WorldAssets::Definition(obstacle);
		return binding ? binding->m_Height * obstacle.m_ArtScale + obstacle.m_ArtElevation : obstacle.m_Height;
	}
	const char* name = obstacle.m_Style < 2 && obstacle.m_Height >= 4 ? BuildingModel(obstacle) :
		obstacle.m_Style == 10 ? "V_PhoneRelay" : obstacle.m_Style == 11 ? "V_Checkpoint_Barrier" : nullptr;
	const ResourcePack::Model* model = name ? m_Resources.Find(name) : nullptr;
	if (!model || obstacle.m_Name == "FIELD QUARTERS")
	{
		return obstacle.m_Height;
	}
	return obstacle.m_Style < 2 ? model->m_Bounds[5] * BuildingScale(obstacle) : (std::max)(obstacle.m_Height, model->m_Bounds[5] * 1.4f);
}

void Renderer::Building(const Obstacle& obstacle, float alpha)
{
	ProfileLog::Get().Count("render.building_objects");
	float x = obstacle.m_Position.x;
	float y = obstacle.m_Position.y;
	if (obstacle.m_Height < 4)
	{
		Resource("P_ConcreteBarrier", x, y, 0, obstacle.m_Size.x, obstacle.m_Size.y, obstacle.m_Height, 0, alpha);
		return;
	}
	if (obstacle.m_Name == "FIELD QUARTERS")
	{
		Resource("G_FieldQuarters", x, y, 0, obstacle.m_Size.x, obstacle.m_Size.y, obstacle.m_Height, 0, alpha);
		return;
	}
	const ResourcePack::Model* model = CityModel(BuildingModel(obstacle), BuildingScale(obstacle));
	if (!model)
	{
		return;
	}
	float yaw = obstacle.m_Yaw;
	// Preserve the author's origin and door centre. Include asymmetric awnings,
	// outside crates and signs in the parcel envelope, without recentering them.
	float scale = BuildingScale(obstacle);
	float height = VisualHeight(obstacle);
	PushTransform();
	Translate(x, y, 0);
	Rotate(yaw, 0, 0, 1);
	Scale(scale, scale, scale);
	const std::string& name = obstacle.m_ResourceModel;
	const bool rowHouse = name == "C_RowHouse_A" || name == "C_RowHouse_B" || name == "C_RowHouse_C";
	SubmitResource(*model, nullptr, alpha, 1, 1, 1, 0, nullptr, rowHouse ? &obstacle.m_Position : nullptr);
	PopTransform();
	UseMaterial(-1);
	Tint(0.93f, 0.8f, 0.53f, alpha);
	const auto* binding = WorldAssets::Definition(obstacle);
	float depth = binding ? binding->m_Depth * scale : obstacle.m_Size.y;
	float angle = yaw * 0.0174532925f;
	// The faded sign is alpha-blended text in the building's opaque pass.
	if (alpha < 1)
	{
		glDepthMask(GL_FALSE);
	}
	DrawLabel(x + std::sin(angle) * (depth * 0.5f + 0.1f),
		y - std::cos(angle) * (depth * 0.5f + 0.1f), height * 0.7f, KoreanLabel(obstacle.m_Name));
	if (alpha < 1)
	{
		glDepthMask(GL_TRUE);
	}
}

void Renderer::Prop(const Obstacle& obstacle, float alpha, const TutorialGame& game)
{
	ProfileLog::Get().Count("render.prop_objects");
	float x = obstacle.m_Position.x;
	float y = obstacle.m_Position.y;
	float width = obstacle.m_Size.x;
	float depth = obstacle.m_Size.y;
	float height = obstacle.m_Height;
	if (!obstacle.m_ResourceModel.empty())
	{
		const auto* model = CityModel(obstacle.m_ResourceModel, obstacle.m_ArtScale);
		if (model)
		{
			PushTransform();
			Translate(x, y, obstacle.m_ArtElevation);
			Rotate(obstacle.m_Yaw, 0, 0, 1);
			Scale(obstacle.m_ArtScale, obstacle.m_ArtScale, obstacle.m_ArtScale);
			SubmitResource(*model, nullptr, alpha);
			PopTransform();
		}
		return;
	}
	if (obstacle.m_Style == 10 || obstacle.m_Style == 11)
	{
		bool open = false;
		float yaw = 0;
		if (game.IsStoryMode())
		{
			const StoryWorld& world = static_cast<const StoryGame&>(game).World();
			if (obstacle.m_Style == 10)
			{
				for (int town = 0; town < StoryWorld::VillageCount; ++town)
				{
					Vec2 point = StoryWorld::RelayPosition(town);
					if (std::abs(x - point.x) < 1 && std::abs(y - point.y) < 1)
					{
						open = !world.Villages()[town].m_PhoneEnabled;
					}
				}
			}
			else
			{
				for (size_t route = 0; route < world.Routes().size(); ++route)
				{
					Vec2 point = StoryWorld::RoutePosition(static_cast<int>(route));
					if (std::abs(x - point.x - 10) < 1 && std::abs(y - point.y - 10) < 1)
					{
						const StoryRoute& road = world.Routes()[route];
						open = !road.m_Blocked;
						const CityLayout::Route& path = CityLayout::Routes[route];
						float nearest = 1e12f;
						for (int i = 1; i < path.m_PointCount; ++i)
						{
							Vec2 a = path.m_Points[i - 1];
							Vec2 b = path.m_Points[i];
							float dx = b.x - a.x;
							float dy = b.y - a.y;
							float t = ((point.x - a.x) * dx + (point.y - a.y) * dy) / (dx * dx + dy * dy);
							t = (std::max)(0.0f, (std::min)(1.0f, t));
							float ex = point.x - a.x - t * dx;
							float ey = point.y - a.y - t * dy;
							if (ex * ex + ey * ey < nearest)
							{
								nearest = ex * ex + ey * ey;
								yaw = std::atan2(dy, dx) * 57.2957795f - 90;
							}
						}
					}
				}
			}
		}
		Mechanism(obstacle, open, yaw, alpha);
		UseMaterial(-1);
		Tint(open ? 0.7f : 0.95f, open ? 0.85f : 0.65f, 0.45f, alpha);
		DrawLabel(x, y, VisualHeight(obstacle) + 1, KoreanLabel(obstacle.m_Name));
		return;
	}
	int variation = static_cast<int>(std::abs(x * 17 + y * 7)) % 3;
	std::string model;
	switch (obstacle.m_Style)
	{
	case 3:
		model = variation == 0 ? "N_AshTree" : variation == 1 ? "N_PineTree" : "N_DeadTree";
		width = height * (variation == 1 ? 0.48f : 0.65f);
		depth = width;
		break;
	case 4:
		model = height > 10 && width < 10 ? "G_Chimney" : width > 20 || depth > 20 ? "G_Wall" :
			"N_Rock_" + std::to_string(variation + 1);
		break;
	case 5:
		model = "P_Streetlight";
		width = 0.5f;
		depth = 1.5f;
		break;
	case 7:
		model = width > 4 ? "G_Cargo" : "P_Crate_Wood";
		break;
	case 8:
		model = "G_Car";
		break;
	case 9:
		model = "G_Planter";
		break;
	default:
		model = "G_Bench";
		break;
	}
	Resource(model, x, y, 0, width, depth, height, 0, alpha, x * 0.173f + y * 0.071f);

}

bool Renderer::OccludesPlayer(const Obstacle& obstacle, Vec2 player) const
{
	if (VisualHeight(obstacle) < 4)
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
		vertical - extent < 2.7f && vertical + extent + VisualHeight(obstacle) * 0.843f > 0.2f;
}

void Renderer::UpdateSunlight(int minutesOfDay)
{
	float angle = (minutesOfDay - 360) * (6.2831853f / 1440);
	float elevation = std::sin(angle);
	float twilight = (std::max)(0.0f, (std::min)(1.0f, 0.45f + elevation * 1.8f));
	m_Daylight = twilight * twilight * (3 - 2 * twilight);
	m_ShadowCast = Vec2(0.98f * std::cos(angle), 0.56f - 0.32f * (std::max)(0.0f, elevation));
	// Resource normals are in view space. Transform the shared sky and sun into that basis.
	const Matrix& view = m_Transform;
	float x = -m_ShadowCast.x;
	float y = -m_ShadowCast.y;
	UseShader(m_ResourceShader);
	glUniform4f(m_SunUniform, view[0] * x + view[4] * y + view[8],
		view[1] * x + view[5] * y + view[9], view[2] * x + view[6] * y + view[10], m_Daylight);
	glUniform3f(m_SkyUpUniform, view[8], view[9], view[10]);
	UseShader(0);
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
	m_ResourceDelta = (std::max)(0.0f, (std::min)(0.1f, game.m_Elapsed - m_ResourceTime));
	m_ResourceTime = game.m_Elapsed;
	glActiveTexture(GL_TEXTURE0);
	glBindFramebuffer(GL_FRAMEBUFFER, m_MultisampleFramebuffer ? m_MultisampleFramebuffer : m_Framebuffer);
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
	const Vec2 center = CameraCenter(game.m_Player.m_Position);
	Translate(-center.x, -center.y, 0);
	const int minutesOfDay = game.IsStoryMode() ? static_cast<const StoryGame&>(game).World().MinutesOfDay() : 12 * 60;
	UpdateSunlight(minutesOfDay);
	m_StreetlightIntensity = game.IsStoryMode() ? 1.0f - m_Daylight : 1.0f;
	auto sectionStart = std::chrono::steady_clock::now();
	const StoryGame::ActionHint hint = game.IsStoryMode() ? static_cast<const StoryGame&>(game).NearbyAction() : StoryGame::ActionHint{};
	BuildScene(game, hint.m_Speaker);
	m_FrameTimings.buildSceneMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - sectionStart).count();
	SceneView view;
	view.m_Center = center;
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
		PostProcess(game.m_Player.m_HitFlash, minutesOfDay);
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
		[this, &game, aiming, hint]()
		{
			Translate(game.m_HudActor.m_Position.x, game.m_HudActor.m_Position.y, 0);
			Hud(game, aiming, hint);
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
