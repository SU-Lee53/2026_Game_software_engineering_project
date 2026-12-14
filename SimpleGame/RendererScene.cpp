#include "stdafx.h"
#include "Renderer.h"
#include "KoreanText.h"
#include "StoryGame.h"
#include "ProfileLog.h"
#include <algorithm>
#include <cmath>

Actor& Renderer::AddDrawable(Actor& parent, const Actor& source, SceneRect bounds, float height, ScenePass pass, std::function<void()> draw)
{
	Actor actor = source;
	actor.m_Bounds = bounds;
	actor.m_MinHeight = -4;
	actor.m_MaxHeight = height;
	actor.m_Pass = pass;
	// Existing geometry is authored in the source's parent coordinates.
	// Normalize it here so the scene graph can apply inherited transforms.
	Vec2 origin = source.m_Position;
	actor.m_Draw = [this, origin, draw]()
	{
		PushTransform();
		Translate(-origin.x, -origin.y, 0);
		draw();
		PopTransform();
	};
	return parent.AddChild(std::move(actor));
}

Actor& Renderer::AddPart(Actor& parent, const Actor& source, SceneRect bounds, float height, ScenePass pass, std::function<void()> draw)
{
	Actor part;
	part.m_Name = source.m_Name + " geometry";
	Vec2 origin = source.m_Position;
	return AddDrawable(parent, part, bounds, height, pass, [this, origin, draw]()
	{
		PushTransform();
		Translate(-origin.x, -origin.y, 0);
		draw();
		PopTransform();
	});
}

void Renderer::QueueGround(int material, float x, float y, float width, float depth, float r, float g, float b, float alpha, float z, float yaw, bool rounded, float laneOffset)
{
	int cell = width > 40 || depth > 40 ? CellColumns * CellRows :
		(std::max)(0, (std::min)(CellRows - 1, int(y / 40))) * CellColumns +
		(std::max)(0, (std::min)(CellColumns - 1, int(x / 40)));
	int layer = static_cast<int>(std::round(z * 1000));
	auto entry = m_TerrainBatchLookup.emplace(std::make_tuple(layer, cell, material), m_TerrainBatches.size());
	if (entry.second)
	{
		m_TerrainBatches.emplace_back();
	}
	size_t index = entry.first->second;
	TerrainBatch& batch = m_TerrainBatches[index];
	batch.m_Material = material;
	float angle = yaw * 0.0174532925f;
	float cosine = std::cos(angle);
	float sine = std::sin(angle);
	float halfWidth = width * 0.5f + (rounded ? depth * 0.5f : 0);
	float rx = std::abs(cosine) * halfWidth + std::abs(sine) * depth * 0.5f;
	float ry = std::abs(sine) * halfWidth + std::abs(cosine) * depth * 0.5f;
	batch.m_Bounds.Include(SceneRect(x - rx, y - ry, x + rx, y + ry));
	auto emit = [&](float localX, float localY)
	{
		MeshVertex vertex = {};
		vertex.x = x + cosine * localX - sine * localY;
		vertex.y = y + sine * localX + cosine * localY;
		vertex.z = z;
		vertex.u = vertex.x / 6;
		vertex.v = vertex.y / 6;
		if (material == CrosswalkPaint)
		{
			vertex.v = localY + laneOffset;
		}
		else if (material == CenterlinePaint)
		{
			// Signed coordinates from -1 to 1 put all four dash edges at unit distance.
			vertex.u = 2 * localX / width;
			vertex.v = 2 * localY / depth;
		}
		vertex.r = r * (material < 0 ? 1 : m_MaterialScale[material][0]);
		vertex.g = g * (material < 0 ? 1 : m_MaterialScale[material][1]);
		vertex.b = b * (material < 0 ? 1 : m_MaterialScale[material][2]);
		vertex.a = alpha;
		batch.m_Vertices.push_back(vertex);
	};
	for (const MeshVertex& vertex : m_GroundTile)
	{
		emit(vertex.x * width, vertex.y * depth);
	}
	if (rounded)
	{
		for (int side = 0; side < 2; ++side)
		{
			float center = (side ? -1 : 1) * width * 0.5f;
			for (int step = 0; step < 12; ++step)
			{
				float a = (side ? 1.5707963f : -1.5707963f) + step * 3.14159265f / 12;
				float b = a + 3.14159265f / 12;
				emit(center, 0);
				emit(center + std::cos(a) * depth * 0.5f, std::sin(a) * depth * 0.5f);
				emit(center + std::cos(b) * depth * 0.5f, std::sin(b) * depth * 0.5f);
			}
		}
	}
}

void Renderer::UploadTerrainBatches()
{
	ProfileLog::Scope profile("render.terrain_upload");
	std::vector<MeshVertex> vertices;
	for (const auto& entry : m_TerrainBatchLookup)
	{
		size_t index = entry.second;
		TerrainBatch& batch = m_TerrainBatches[index];
		if (batch.m_Vertices.empty())
		{
			continue;
		}
		batch.m_First = static_cast<GLint>(vertices.size());
		batch.m_Count = static_cast<GLsizei>(batch.m_Vertices.size());
		vertices.insert(vertices.end(), batch.m_Vertices.begin(), batch.m_Vertices.end());
		std::vector<MeshVertex>().swap(batch.m_Vertices);
		Actor actor;
		actor.m_Name = "Terrain batch";
		actor.m_Bounds = batch.m_Bounds;
		actor.m_MinHeight = -4;
		actor.m_MaxHeight = 1;
		actor.m_Pass = ScenePass::Terrain;
		actor.m_Draw = [this, index]() { SubmitTerrainBatch(m_TerrainBatches[index]); };
		m_TerrainRoot->AddChild(std::move(actor));
		ProfileLog::Get().Count("render.terrain_batches");
	}
	BindVertexStream(m_StaticVertexArray, m_StaticVertexBuffer);
	glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(MeshVertex), vertices.data(), GL_STATIC_DRAW);
	ProfileLog::Get().Count("render.static_upload_bytes", vertices.size() * sizeof(MeshVertex));
	for (const TerrainEllipse& ellipse : m_TerrainEllipses)
	{
		Actor actor;
		actor.m_Name = "Ground decoration";
		actor.m_Position = Vec2(ellipse.x, ellipse.y);
		AddDrawable(*m_TerrainRoot, actor, SceneRect(-ellipse.rx, -ellipse.ry, ellipse.rx, ellipse.ry), ellipse.z,
			ScenePass::Terrain, [this, ellipse]()
		{
			Ellipse(ellipse.x, ellipse.y, ellipse.z, ellipse.rx, ellipse.ry,
				ellipse.r, ellipse.g, ellipse.b, ellipse.alpha);
		});
	}
	m_TerrainEllipses.clear();
}

void Renderer::SubmitTerrainBatch(const TerrainBatch& batch)
{
	ProfileLog::Get().Count("render.static_batch_draws");
	UseShader(m_SurfaceShader);
	UseMaterial(batch.m_Material);
	Matrix transform = Multiply(m_Projection, m_Transform);
	glUniformMatrix4fv(m_SurfaceMvpUniform, 1, GL_FALSE, transform.data());
	glUniform1i(m_TextureUniform, 0);
	int surface = 0;
	if (batch.m_Material == CrosswalkPaint) surface = 4;
	else if (batch.m_Material == CenterlinePaint) surface = 5;
	else if (m_Texture) surface = batch.m_Material == Asphalt ? 2 : batch.m_Material == Concrete ? 3 : 1;
	glUniform1i(m_TexturedUniform, surface);
	glUniform1i(m_FontUniform, 0);
	BindCurrentTexture();
	BindVertexStream(m_StaticVertexArray, m_StaticVertexBuffer);
	glDrawArrays(GL_TRIANGLES, batch.m_First, batch.m_Count);
	ProfileLog::Get().Count("render.vertices", batch.m_Count);
	++m_DrawCalls;
}

void Renderer::QueueEllipse(float x, float y, float z, float rx, float ry, float r, float g, float b, float alpha)
{
	m_TerrainEllipses.push_back({ x, y, z, rx, ry, r, g, b, alpha });
}

void Renderer::RenderScene(SceneGraph& scene, const SceneView& view)
{
	auto sectionStart = std::chrono::steady_clock::now();
	const std::vector<SceneEntry>& entries = scene.Collect(view);
	if (&scene == &m_Scene)
	{
		m_FrameTimings.collectMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - sectionStart).count();
		m_FrameTimings.worldEntries = entries.size();
		ProfileLog::Get().Gauge("scene.prepared_nodes", static_cast<double>(scene.PreparedCount()));
		ProfileLog::Get().Gauge("scene.visited_nodes", static_cast<double>(scene.VisitedCount()));
		ProfileLog::Get().Gauge("scene.culled_nodes", static_cast<double>(scene.CulledCount()));
		ProfileLog::Get().Gauge("scene.early_culled_groups", static_cast<double>(scene.EarlyCulledCount()));
	}
	sectionStart = std::chrono::steady_clock::now();
	GpuSection gpuSection = &scene == &m_Scene ? GpuWorld : GpuOverlay;
	bool gpuTiming = BeginGpuTimer(gpuSection);
	bool scissorEnabled = false;
	bool depthWrite = true;
	int currentLeft = -1;
	int currentBottom = -1;
	int currentWidth = -1;
	int currentHeight = -1;
	unsigned int scissorChanges = 0;
	unsigned int depthChanges = 0;
	for (const SceneEntry& entry : entries)
	{
		int left = (std::max)(0, static_cast<int>(std::floor(entry.m_Clip.m_Left)));
		int bottom = (std::max)(0, static_cast<int>(std::floor(entry.m_Clip.m_Bottom)));
		int right = (std::min)(view.m_Width, static_cast<int>(std::ceil(entry.m_Clip.m_Right)));
		int top = (std::min)(view.m_Height, static_cast<int>(std::ceil(entry.m_Clip.m_Top)));
		int width = (std::max)(0, right - left);
		int height = (std::max)(0, top - bottom);
		bool clipped = left != 0 || bottom != 0 || width != view.m_Width || height != view.m_Height;
		if (clipped && !scissorEnabled)
		{
			glEnable(GL_SCISSOR_TEST);
			scissorEnabled = true;
		}
		else if (!clipped && scissorEnabled)
		{
			glDisable(GL_SCISSOR_TEST);
			scissorEnabled = false;
		}
		if (clipped && (left != currentLeft || bottom != currentBottom || width != currentWidth || height != currentHeight))
		{
			glScissor(left, bottom, width, height);
			currentLeft = left;
			currentBottom = bottom;
			currentWidth = width;
			currentHeight = height;
			++scissorChanges;
		}
		ScenePass pass = entry.m_Actor->m_Pass;
		bool desiredDepthWrite = pass != ScenePass::Transparent && pass != ScenePass::Effect && pass != ScenePass::Overlay;
		if (depthWrite != desiredDepthWrite)
		{
			glDepthMask(desiredDepthWrite ? GL_TRUE : GL_FALSE);
			depthWrite = desiredDepthWrite;
			++depthChanges;
		}
		PushTransform();
		Translate(entry.m_Position.x, entry.m_Position.y, entry.m_Elevation);
		entry.m_Actor->m_Draw();
		PopTransform();
	}
	if (scissorEnabled)
	{
		glDisable(GL_SCISSOR_TEST);
	}
	glDepthMask(GL_TRUE);
	if (gpuTiming)
	{
		EndGpuTimer(gpuSection);
	}
	ProfileLog::Get().Count("render.scissor_changes", scissorChanges);
	ProfileLog::Get().Count("render.depth_mask_changes", depthChanges);
	if (&scene == &m_Scene)
	{
		m_FrameTimings.worldDrawMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - sectionStart).count();
	}
}

void Renderer::BuildStaticScene(const TutorialGame& game)
{
	m_PersonPoses.clear();
	m_MechanismPoses.clear();
	ProfileLog::Scope profile("render.static_scene_build");
	m_Scene.Clear();
	m_Scene.Root() = game.m_WorldRoot;
	Actor group;
	m_TerrainRoot = &m_Scene.Root().AddChild(game.m_TerrainActor);
	m_TerrainBatches.clear();
	m_TerrainBatchLookup.clear();
	m_TerrainEllipses.clear();
	Terrain(game);
	UploadTerrainBatches();
	m_TerrainRoot = nullptr;
	group.m_Name = "Static world";
	Actor& world = m_Scene.Root().AddChild(group);
	group.m_Name = "Dynamic world";
	Actor& dynamicWorld = m_Scene.Root().AddChild(group);
	for (int y = 0; y < CellRows; ++y)
	{
		for (int x = 0; x < CellColumns; ++x)
		{
			Actor cell;
			cell.m_Name = "World cell " + std::to_string(x) + "," + std::to_string(y);
			cell.m_CullChildren = true;
			cell.m_MinHeight = -4;
			cell.m_MaxHeight = 48;
			m_StaticCells[y * CellColumns + x] = &world.AddChild(cell);
			m_DynamicCells[y * CellColumns + x] = &dynamicWorld.AddChild(std::move(cell));
		}
	}
	auto cellFor = [&](Vec2 position) -> Actor&
	{
		int x = (std::max)(0, (std::min)(CellColumns - 1, int(position.x / 40)));
		int y = (std::max)(0, (std::min)(CellRows - 1, int(position.y / 40)));
		return *m_StaticCells[y * CellColumns + x];
	};
	if (game.IsStoryMode())
	{
		for (const std::string& name : m_CityDetailModels)
		{
			const auto* model = m_Resources.Find(name);
			if (!model) continue;
			const auto& bounds = model->m_Bounds;
			Actor detail;
			detail.m_Name = name;
			detail.m_Bounds = SceneRect(bounds[0], bounds[1], bounds[3], bounds[4]);
			detail.m_MinHeight = bounds[2];
			detail.m_MaxHeight = bounds[5];
			detail.m_Pass = ScenePass::Opaque;
			detail.m_Draw = [this, model]() { SubmitResource(*model); };
			Actor& cell = cellFor(Vec2((bounds[0] + bounds[3]) * 0.5f, (bounds[1] + bounds[4]) * 0.5f));
			cell.m_Bounds.Include(detail.m_Bounds);
			cell.AddChild(std::move(detail));
		}
	}
	m_Opacity.assign(game.m_Obstacles.size(), 1);
	m_ObstacleBodies.clear();
	m_StreetlightHeads.clear();
	m_ObstacleBodies.reserve(game.m_Obstacles.size());
	// Static bounds must contain fixed-size labels at the widest zoom.
	float minimumScale = BaseCameraScale() * MinimumZoom;
	m_LastSceneTime = game.m_Elapsed;
	for (size_t i = 0; i < game.m_Obstacles.size(); ++i)
	{
		const Obstacle& obstacle = game.m_Obstacles[i];
		if (game.IsStoryMode() && obstacle.m_Style == 5)
		{
			m_StreetlightHeads.push_back(LampHead(obstacle));
		}
		Actor& cell = cellFor(obstacle.m_Position);
		Actor& object = cell.AddChild(obstacle);
		// Include foliage, roof overhangs, signs and projected shadows.
		float rx = (std::max)(4.0f, obstacle.m_Size.x * 0.65f + 2);
		float ry = (std::max)(4.0f, obstacle.m_Size.y * 0.65f + 2);
		Vec2 shadowCenter = obstacle.m_Position;
		Vec2 shadowSize = obstacle.m_Size;
		float shadowYaw = 0;
		if (obstacle.m_Style < 2 && obstacle.m_Height >= 4 && obstacle.m_Name != "FIELD QUARTERS")
		{
			const auto* model = m_Resources.Find(BuildingModel(obstacle));
			if (model)
			{
				// The collision size is already axis-aligned in world space. Start from model bounds.
				const auto& box = model->m_Bounds;
				const float scale = BuildingScale(obstacle);
				shadowSize = Vec2((box[3] - box[0]) * scale, (box[4] - box[1]) * scale);
				const Vec2 localCenter((box[0] + box[3]) * 0.5f * scale, (box[1] + box[4]) * 0.5f * scale);
				shadowYaw = obstacle.m_Yaw;
				const float angle = shadowYaw * 0.01745329252f;
				const float c = std::cos(angle);
				const float s = std::sin(angle);
				const Vec2 offset(c * localCenter.x - s * localCenter.y, s * localCenter.x + c * localCenter.y);
				shadowCenter = Vec2(shadowCenter.x + offset.x, shadowCenter.y + offset.y);
				const float worldWidth = std::abs(c) * shadowSize.x + std::abs(s) * shadowSize.y;
				const float worldDepth = std::abs(s) * shadowSize.x + std::abs(c) * shadowSize.y;
				rx = (std::max)(rx, std::abs(offset.x) + 0.65f * worldWidth + 2);
				ry = (std::max)(ry, std::abs(offset.y) + 0.65f * worldDepth + 2);
			}
		}
		float labelExtent = m_TextFont.Measure(KoreanLabel(obstacle.m_Name)) / minimumScale;
		rx += labelExtent;
		ry += labelExtent;
		float visualHeight = VisualHeight(obstacle);
		float height = (std::max)(8.0f, visualHeight + 5);
		SceneRect bounds(-rx, -ry, rx + visualHeight, ry + visualHeight);
		float extentX = (std::max)(rx + height, obstacle.m_Style == 2 || obstacle.m_Style == 5 ? 70.0f : 0.0f);
		float extentY = (std::max)(ry + height, obstacle.m_Style == 2 || obstacle.m_Style == 5 ? 40.0f : 0.0f);
		cell.m_Bounds.Include(SceneRect(obstacle.m_Position.x - extentX, obstacle.m_Position.y - extentY,
			obstacle.m_Position.x + extentX, obstacle.m_Position.y + extentY));
		if (obstacle.m_Style == 2)
		{
			AddPart(object, obstacle, bounds, height, ScenePass::Terrain,
				[this, &obstacle]() { Reservoir(obstacle); });
			m_ObstacleBodies.push_back(nullptr);
		}
		else
		{
			SceneRect shadowBounds(-rx - visualHeight, -ry, rx + visualHeight, ry + visualHeight);
			AddPart(object, obstacle, shadowBounds, height, ScenePass::Shadow, [this, shadowCenter, shadowSize, visualHeight, shadowYaw]()
			{
				Shadow(shadowCenter, shadowSize, visualHeight, shadowYaw);
			});
			Actor& body = AddPart(object, obstacle, bounds, height, ScenePass::Opaque,
				[this, &obstacle, &game, i]()
			{
				float alpha = m_Opacity[i];
				if (obstacle.m_Style < 2)
				{
					if (alpha >= 1)
					{
						Building(obstacle, alpha);
						return;
					}
					// The camera centers the player's feet. Offset the ellipse toward the torso
					// in framebuffer pixels (+Y points up), scaling both radii with zoom.
					const float scale = CameraScale();
					UseShader(m_ResourceShader);
					glUniform4f(m_PlayerCutawayUniform, m_WindowSizeX * 0.5f, m_WindowSizeY * 0.5f + 1.7f * scale,
						1.0f / (2.3f * scale), 1.0f / (3.2f * scale));
					Building(obstacle, alpha);
					UseShader(m_ResourceShader);
					glUniform4f(m_PlayerCutawayUniform, 0, 0, 0, 0);
					UseShader(0);
				}
				else
				{
					Prop(obstacle, alpha, game);
				}
			});
			m_ObstacleBodies.push_back(&body);
		}
		if (!game.m_FirstLevel && (obstacle.m_Style == 5 || (obstacle.m_Style < 2 && obstacle.m_Height > 4)))
		{
			SceneRect glow(-rx - 9, -ry - 6, rx + 9, ry + 6);
			AddPart(object, obstacle, glow, 1, ScenePass::Terrain, [this, &obstacle, shadowCenter, shadowSize, shadowYaw]()
			{
				float lamps = obstacle.m_Style == 5 ? m_StreetlightIntensity : 1.0f - m_Daylight;
				if (lamps <= 0)
				{
					return;
				}
				float x = obstacle.m_Position.x;
				float y = obstacle.m_Position.y;
				if (obstacle.m_Style == 5)
				{
					Ellipse(x, y - 1.2f, 0.08f, 8, 7, 1, 0.62f, 0.25f, 0.50f * lamps);
					Ellipse(x, y - 2, 0.085f, 3, 4, 1, 0.8f, 0.48f, 0.32f * lamps);
				}
				else
				{
					PushTransform();
					Translate(shadowCenter.x, shadowCenter.y, 0);
					Rotate(shadowYaw, 0, 0, 1);
					Ellipse(0, -shadowSize.y / 2, 0.07f, shadowSize.x * 0.65f, 5, 0.96f, 0.57f, 0.24f, 0.24f * lamps);
					PopTransform();
				}
			});
		}
		const bool leafyTree = obstacle.m_Style == 3 && (int(std::abs(obstacle.m_Position.x * 17 + obstacle.m_Position.y * 7)) % 3 == 0);
		const bool chimney = obstacle.m_ResourceModel == "C_Ironworks_Stack";
		if (leafyTree || chimney || (!game.m_FirstLevel && obstacle.m_Style == 2) || obstacle.m_Style == 5)
		{
			const SceneRect effectBounds = obstacle.m_Style == 2 ? bounds : SceneRect(-8, -8, 16, 10);
			const float effectHeight = chimney ? height + 11 : height;
			cell.m_MaxHeight = (std::max)(cell.m_MaxHeight, effectHeight);
			cell.m_Bounds.Include(SceneRect(obstacle.m_Position.x + effectBounds.m_Left, obstacle.m_Position.y + effectBounds.m_Bottom,
				obstacle.m_Position.x + effectBounds.m_Right, obstacle.m_Position.y + effectBounds.m_Top));
			AddPart(object, obstacle, effectBounds, effectHeight, ScenePass::Effect,
				[this, &obstacle, &game]() { EnvironmentEffect(obstacle, game.m_Elapsed); });
		}
	}
	m_BuiltGame = &game;
	m_BuiltWorldVersion = game.m_WorldVersion;
}

void Renderer::BuildScene(const TutorialGame& game, const Character* speaker)
{
	if (m_BuiltGame != &game || m_BuiltWorldVersion != game.m_WorldVersion)
	{
		BuildStaticScene(game);
	}
	ProfileLog::Scope profile("render.dynamic_scene_build");
	if (game.m_Elapsed < m_LastSceneTime)
	{
		m_PersonPoses.clear();
		m_MechanismPoses.clear();
		m_Opacity.assign(game.m_Obstacles.size(), 1);
	}
	float fadeStep = (std::min)(0.1f, (std::max)(0.0f, game.m_Elapsed - m_LastSceneTime)) * 4;
	m_LastSceneTime = game.m_Elapsed;
	for (size_t i = 0; i < game.m_Obstacles.size(); ++i)
	{
		float target = OccludesPlayer(game.m_Obstacles[i], game.m_Player.m_Position) ? 0.23f : 1;
		m_Opacity[i] += (std::max)(-fadeStep, (std::min)(fadeStep, target - m_Opacity[i]));
		if (m_ObstacleBodies[i])
		{
			const bool fadeWholeProp = game.m_Obstacles[i].m_Style >= 2 && m_Opacity[i] < 0.995f;
			m_ObstacleBodies[i]->m_Pass = fadeWholeProp ? ScenePass::Transparent : ScenePass::Opaque;
		}
	}
	for (Actor* cell : m_DynamicCells)
	{
		cell->ClearChildren();
		cell->m_Bounds = SceneRect();
	}
	auto cellFor = [&](Vec2 position) -> Actor&
	{
		int x = (std::max)(0, (std::min)(CellColumns - 1, int(position.x / 40)));
		int y = (std::max)(0, (std::min)(CellRows - 1, int(position.y / 40)));
		Actor& cell = *m_DynamicCells[y * CellColumns + x];
		cell.m_Bounds.Include(SceneRect(position.x - 50, position.y - 50, position.x + 50, position.y + 50));
		return cell;
	};
	auto routineFor = [](const StoryNpc* npc, const Character& character) -> std::string
	{
		if (character.m_PhoneCall && character.m_Moving < 0.5f && !character.m_Alert)
		{
			return "H_PhoneCall";
		}
		if (!npc)
		{
			return "H_Idle";
		}
		if (npc->m_Routine == StoryRoutine::Shelter && character.m_Moving < 0.5f)
		{
			return "H_Shelter";
		}
		if (character.m_Alert)
		{
			return "H_Idle";
		}
		if ((npc->m_Routine == StoryRoutine::Errand && !npc->m_Guard) ||
			(npc->m_Guard && std::string(StoryWorld::DutyName(*npc)) == "logistics" &&
			(npc->m_Routine == StoryRoutine::Errand || npc->m_Routine == StoryRoutine::Courier)))
		{
			return character.m_Moving > 0.5f ? "H_CarryWalk" : "H_WorkIdle";
		}
		if (!npc->m_RoutineArrived)
		{
			return "H_Idle";
		}
		switch (npc->m_Routine)
		{
		case StoryRoutine::Work: return "H_WorkIdle";
		case StoryRoutine::Social: return "H_Talk";
		case StoryRoutine::GuardPost: return "H_GuardIdle";
		default: return "H_Idle";
		}
	};
	auto person = [&](const Character& character, float r, float g, float b, Weapon weapon, bool label, const char* idleLabel, const std::string& model, const std::string& routine)
	{
		Actor& object = cellFor(character.m_Position).AddChild(character);
		float labelExtent = 100.0f / CameraScale();
		SceneRect bounds(-5 - labelExtent, -5 - labelExtent, 10 + labelExtent, 6 + labelExtent);
		AddPart(object, character, bounds, 6, ScenePass::Shadow, [this, &character]()
		{
			Shadow(character.m_Position, Vec2(1, 0.8f), 2.9f, 0, true);
		});
		const bool showTalkKey = &character == speaker;
		AddPart(object, character, bounds, 6, ScenePass::Opaque, [this, &character, showTalkKey, r, g, b, weapon, label, idleLabel, model, routine]()
		{
			Person(character, r, g, b, weapon, model, routine);
			if (showTalkKey || (label && character.m_Health > 0))
			{
				Tint(1, 0.73f, 0.35f);
				std::string text = character.m_Surrender ? "F: 제압" : character.m_Alert ? "!" : KoreanLabel(idleLabel);
				if (character.m_Alert && label && std::string(idleLabel) == "깡패") text = "깡패 !";
				if (showTalkKey)
				{
					text = label ? "E · " + text : "E";
				}
				DrawLabel(character.m_Position.x, character.m_Position.y, 4, text);
			}
		});
	};
	for (size_t i = 0; i < game.m_Residents.size(); ++i)
	{
		const StoryNpc* npc = game.IsStoryMode() ? static_cast<const StoryGame&>(game).World().FindByVisual(false, int(i)) : nullptr;
		std::string model = "H_Civilian";
		if (npc)
		{
			// Keep simulation slots intact. Reuse outfits without courier satchels for extra residents.
			int slot = npc->m_DutySlot;
			if (slot >= 20)
			{
				const int outfit = (slot - 20) % 18;
				const int firstCourier = npc->m_HomeVillage == 0 ? 15 : 0;
				slot = outfit < firstCourier ? outfit : outfit + 2;
			}
			std::string resident = "R_Resident_" + std::to_string(npc->m_HomeVillage) + "_" + std::to_string(slot);
			if (m_Resources.Find(resident))
			{
				model = resident;
			}
		}
		if (npc && npc->m_Role == StoryRole::Mechanic)
		{
			model = "NPC_Ironworks_Mechanic";
		}
		if (npc && npc->m_Role == StoryRole::Shopkeeper)
		{
			model = "NPC_Market_Shopkeeper";
		}
		if (npc && npc->m_Role == StoryRole::Fisherman)
		{
			model = "NPC_Harbor_Fisher";
		}
		person(game.m_Residents[i], 0.32f + (i % 3) * 0.1f, 0.4f + (i % 4) * 0.06f, 0.36f + (i % 5) * 0.05f,
			Weapon::Unarmed, false, "", model, routineFor(npc, game.m_Residents[i]));
	}
	for (size_t index = 0; index < game.m_Enemies.size(); ++index)
	{
		const Character& enemy = game.m_Enemies[index];
		const StoryNpc* npc = game.IsStoryMode() ? static_cast<const StoryGame&>(game).World().FindByVisual(true, int(index)) : nullptr;
		const float colors[6][3] = { {0.4f, 0.5f, 0.4f}, {0.55f, 0.26f, 0.22f}, {0.45f, 0.27f, 0.45f},
			{0.72f, 0.51f, 0.17f}, {0.25f, 0.46f, 0.3f}, {0.3f, 0.47f, 0.67f} };
		if (npc && npc->m_Role == StoryRole::StreetThug)
		{
			const std::string model = "R_Resident_" + std::to_string(npc->m_DutySlot % 5) + "_" + std::to_string(3 + npc->m_DutySlot % 17);
			person(enemy, 0.9f, 0.27f, 0.12f, Weapon::Unarmed, true, "깡패",
				m_Resources.Find(model) ? model : "H_Civilian", routineFor(npc, enemy));
			continue;
		}
		int faction = npc ? int(npc->m_Faction) : 1;
		float red = enemy.m_Surrender ? 0.7f : colors[faction][0];
		float green = enemy.m_Surrender ? 0.62f : colors[faction][1];
		float blue = colors[faction][2];
		const char* label = npc ? StoryWorld::FactionLabel(npc->m_Faction) : "경비";
		if (npc && npc->m_Task == StoryTask::InspectNoise)
		{
			label = "소리 확인 중";
		}
		int appearance = npc ? npc->m_FieldUnit ? npc->m_DutySlot % 6 : npc->m_Regional ? npc->m_DutySlot % 4 : int(index) % 4 : 0;
		std::string model = std::string(npc && npc->m_FieldUnit ? "R_Field_" : "R_Garrison_") +
			std::to_string((std::max)(1, (std::min)(5, faction))) + "_" + std::to_string(appearance);
		if (npc && npc->m_FieldUnit)
		{
			const char* maintenance[] = { "NPC_Ironworks_Mechanic", "NPC_Ironworks_FoundryWorker", "NPC_Market_Shopkeeper", "NPC_Harbor_Dockworker", "NPC_Highland_CooperativeWorker" };
			const char* logistics[] = { "NPC_Sinhang_Courier", "NPC_Ironworks_Mechanic", "NPC_Market_Vendor", "NPC_Harbor_Dockworker", "NPC_Highland_CooperativeWorker" };
			std::string duty = StoryWorld::DutyName(*npc);
			if (duty == "maintenance") model = maintenance[npc->m_HomeVillage];
			else if (duty == "logistics") model = logistics[npc->m_HomeVillage];
		}
		bool holstered = npc && npc->m_Regional && !enemy.m_Alert &&
			(npc->m_Routine == StoryRoutine::Home || npc->m_Routine == StoryRoutine::Social ||
			 npc->m_Routine == StoryRoutine::Work && (std::string(StoryWorld::DutyName(*npc)) == "maintenance" ||
			 std::string(StoryWorld::DutyName(*npc)) == "logistics"));
		bool showLabel = !game.IsStoryMode() || (enemy.m_Alert && !enemy.m_Surrender && (!npc || npc->m_FactionTarget < 0));
		person(enemy, red, green, blue, game.m_FirstLevel ? Weapon::Bat : holstered ? Weapon::Unarmed : Weapon::Pistol, showLabel, label, model, routineFor(npc, enemy));
	}
	const ScooterState* scooter = game.IsStoryMode() ? &static_cast<const StoryGame&>(game).Scooter() : nullptr;
	if (scooter)
	{
		Actor vehicle;
		vehicle.m_Position = scooter->m_Position;
		const SceneRect bounds(-4, -4, 4, 4);
		Actor& object = cellFor(vehicle.m_Position).AddChild(vehicle);
		AddPart(object, vehicle, bounds, 4, ScenePass::Shadow, [this, scooter]()
		{
			Shadow(scooter->m_Position, Vec2(1.08f, 2.9f), scooter->m_Ridden ? 2.7f : 1.65f,
				scooter->m_Heading * 57.2957795f + 90);
		});
		AddPart(object, vehicle, bounds, 4, ScenePass::Opaque, [this, scooter]() { DrawScooter(*scooter); });
	}
	if (!scooter || !scooter->m_Ridden)
	{
		person(game.m_Player, 0.23f, 0.56f, 0.73f, game.EquippedWeapon(), false, "", "H_Survivor", "H_Idle");
	}
	auto addLoot = [&](const Loot& item)
	{
		const Vec2 position = item.m_Position;
		const LootKind kind = item.m_Kind;
		Actor& object = cellFor(position).AddChild(item);
		AddPart(object, item, SceneRect(-2, -2, 2, 2), 1, ScenePass::Opaque, [this, position, kind]()
		{
			const bool medicine = kind == LootKind::Medicine;
			const bool crystal = kind == LootKind::Crystal;
			Ellipse(position.x, position.y, 0.2f, 2, 2, crystal ? 0.3f : 1, medicine ? 0.3f : 0.8f, crystal ? 1 : 0.2f, 0.7f);
			Resource(medicine ? "G_Medicine" : crystal ? "G_Crystal" : "G_Ammunition",
				position.x, position.y, 0.22f, 0.9f, 0.7f, crystal ? 1.1f : 0.8f);
		});
	};
	for (const Loot& item : game.m_Loot)
	{
		addLoot(item);
	}
	if (game.IsStoryMode())
	{
		const StoryGame& story = static_cast<const StoryGame&>(game);
		const StoryWorld& world = story.World();
		for (const StorySupply& supply : world.DroppedSupplies())
		{
			addLoot({ supply.m_Position, supply.m_Kind == StorySupplyKind::Medkit ? LootKind::Medicine : LootKind::Ammunition });
		}
		if (story.CanChainDash())
		{
			Vec2 position = story.m_Player.m_Position;
			AddDrawable(cellFor(position), story.m_Player, SceneRect(-2, -2, 2, 2), 1, ScenePass::Effect, [this, position]()
			{
				UseMaterial(-1);
				Tint(0.30f, 1.0f, 0.88f);
				GroundRing(position, 1.65f, 0.24f, 0.27f);
			});
		}
		auto addCan = [&](Vec2 position, float height)
		{
			Actor can;
			can.m_Position = position;
			AddDrawable(cellFor(position), can, SceneRect(-1, -1, 1, 1), height + 1, ScenePass::Opaque,
				[this, position, height]() { DrawCan(position, height); });
		};
		for (size_t i = 0; i < StoryWorld::CanSites.size(); ++i)
		{
			if (world.CanAtSite(i))
			{
				addCan(StoryWorld::CanSites[i], 0.06f);
			}
		}
		const CanThrow& flight = world.ThrownCan();
		if (flight.m_TimeLeft > 0)
		{
			float t = 1 - flight.m_TimeLeft / CanThrow::Duration;
			Vec2 position(flight.m_From.x + (flight.m_Landing.x - flight.m_From.x) * t,
				flight.m_From.y + (flight.m_Landing.y - flight.m_From.y) * t);
			addCan(position, (1 - t) * (1.3f + 10 * t));
		}
	}
	for (const CombatEffect& effect : game.m_Effects)
	{
		float dx = effect.m_End.x - effect.m_Position.x;
		float dy = effect.m_End.y - effect.m_Position.y;
		const float extent = 4.0f;
		SceneRect bounds((std::min)(0.0f, dx) - extent, (std::min)(0.0f, dy) - extent,
			(std::max)(0.0f, dx) + extent, (std::max)(0.0f, dy) + extent);
		Actor& object = cellFor(effect.m_Position).AddChild(effect);
		AddPart(object, effect, bounds, 4, ScenePass::Effect,
			[this, &effect]() { Effect(effect); });
	}
	if (game.m_FirstLevel)
	{
		const Actor& fire = game.m_CampfireActor;
		AddDrawable(cellFor(fire.m_Position), fire, SceneRect(-2, -2, 2, 2), 4, ScenePass::Effect,
			[this, &game]() { Campfire(game.m_CampfireActor.m_Position, game.m_Elapsed); });
	}
	else
	{
		const Actor& camera = game.m_CameraActor;
		AddDrawable(cellFor(camera.m_Position), camera, SceneRect(-1, -1, 1, 1), 6, ScenePass::Opaque,
			[this, &game]()
		{
			Vec2 position = game.m_CameraActor.m_Position;
			UseMaterial(-1);
			Resource("G_Camera", position.x, position.y, 0, 0.7f, 1.1f, 5.5f);
			Ground(position.x, position.y, 1.5f, 1, game.m_Camera ? 0.2f : 1, game.m_Camera ? 0.8f : 0.12f, 0.16f, 1, 5.2f);
		});
		Actor bag = game.m_BagActor;
		bag.m_Visible = bag.m_Visible && (game.IsStoryMode() || game.m_Quest < 2);
		AddDrawable(cellFor(bag.m_Position), bag, SceneRect(-1, -1, 1, 1), 1, ScenePass::Opaque, [this, &game]()
		{
			Vec2 position = game.m_BagActor.m_Position;
			UseMaterial(-1);
			Resource("G_Bag", position.x, position.y, 0.05f, 1.8f, 1.1f, 0.8f);
		});
	}
}
