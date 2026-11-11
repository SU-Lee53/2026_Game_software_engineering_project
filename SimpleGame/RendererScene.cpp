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

void Renderer::QueueGround(int material, float x, float y, float width, float depth, float r, float g, float b, float alpha, float z)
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
	float left = x - width * 0.5f;
	float right = x + width * 0.5f;
	float front = y - depth * 0.5f;
	float back = y + depth * 0.5f;
	batch.m_Bounds.Include(SceneRect(left, front, right, back));
	MeshVertex a = { left, front, z, left / 6, front / 6, r, g, b, alpha };
	MeshVertex bVertex = { right, front, z, right / 6, front / 6, r, g, b, alpha };
	MeshVertex c = { right, back, z, right / 6, back / 6, r, g, b, alpha };
	MeshVertex d = { left, back, z, left / 6, back / 6, r, g, b, alpha };
	batch.m_Vertices.insert(batch.m_Vertices.end(), { a, bVertex, c, a, c, d });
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
	glUniform1i(m_TexturedUniform, m_Texture != 0);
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
			cell.m_MaxHeight = 30;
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
	m_Opacity.assign(game.m_Obstacles.size(), 1);
	m_ObstacleBodies.clear();
	m_ObstacleBodies.reserve(game.m_Obstacles.size());
	// Static bounds must contain fixed-size labels at the widest zoom.
	float minimumScale = BaseCameraScale() * MinimumZoom;
	m_LastSceneTime = game.m_Elapsed;
	for (size_t i = 0; i < game.m_Obstacles.size(); ++i)
	{
		const Obstacle& obstacle = game.m_Obstacles[i];
		Actor& cell = cellFor(obstacle.m_Position);
		Actor& object = cell.AddChild(obstacle);
		// Include foliage, roof overhangs, signs and projected shadows.
		float rx = (std::max)(4.0f, obstacle.m_Size.x * 0.65f + 2);
		float ry = (std::max)(4.0f, obstacle.m_Size.y * 0.65f + 2);
		float labelExtent = m_TextFont.Measure(KoreanLabel(obstacle.m_Name)) / minimumScale;
		rx += labelExtent;
		ry += labelExtent;
		float height = (std::max)(8.0f, obstacle.m_Height + 5);
		SceneRect bounds(-rx, -ry, rx + obstacle.m_Height, ry + obstacle.m_Height);
		float extentX = (std::max)(rx + height, obstacle.m_Style == 2 || obstacle.m_Style == 5 ? 70.0f : 0.0f);
		float extentY = (std::max)(ry + height, obstacle.m_Style == 2 || obstacle.m_Style == 5 ? 40.0f : 0.0f);
		cell.m_Bounds.Include(SceneRect(obstacle.m_Position.x - extentX, obstacle.m_Position.y - extentY,
			obstacle.m_Position.x + extentX, obstacle.m_Position.y + extentY));
		if (obstacle.m_Style == 2)
		{
			AddPart(object, obstacle, bounds, height, ScenePass::Terrain,
				[this, &obstacle, &game]() { Reservoir(obstacle, game.m_Elapsed); });
			m_ObstacleBodies.push_back(nullptr);
		}
		else
		{
			AddPart(object, obstacle, bounds, height, ScenePass::Shadow, [this, &obstacle]()
			{
				Shadow(obstacle.m_Position.x, obstacle.m_Position.y, obstacle.m_Size.x, obstacle.m_Size.y, obstacle.m_Height);
			});
			Actor& body = AddPart(object, obstacle, bounds, height, ScenePass::Opaque,
				[this, &obstacle, i]()
			{
				float alpha = m_Opacity[i];
				if (obstacle.m_Style < 2)
				{
					Building(obstacle, alpha);
				}
				else
				{
					Prop(obstacle, alpha);
				}
			});
			m_ObstacleBodies.push_back(&body);
		}
		if (!game.m_FirstLevel && (obstacle.m_Style == 5 || (obstacle.m_Style < 2 && obstacle.m_Height > 4)))
		{
			SceneRect glow(-rx - 9, -ry - 6, rx + 9, ry + 6);
			AddPart(object, obstacle, glow, 1, ScenePass::Terrain, [this, &obstacle]()
			{
				float x = obstacle.m_Position.x;
				float y = obstacle.m_Position.y;
				if (obstacle.m_Style == 5)
				{
					Ellipse(x - 1, y, 0.08f, 8, 7, 1, 0.6f, 0.23f, 0.26f);
					Ellipse(x - 3, y, 0.085f, 3, 4, 1, 0.7f, 0.32f, 0.2f);
				}
				else
				{
					Ellipse(x, y - obstacle.m_Size.y / 2, 0.07f, obstacle.m_Size.x * 0.65f, 5, 0.96f, 0.57f, 0.24f, 0.18f);
				}
			});
		}
		if ((!game.m_FirstLevel && obstacle.m_Style == 2) || obstacle.m_Style == 5)
		{
			AddPart(object, obstacle, SceneRect(-70, -40, 70, 40), height, ScenePass::Effect,
				[this, &obstacle, &game]() { EnvironmentEffect(obstacle, game.m_FirstLevel, game.m_Elapsed); });
		}
	}
	m_BuiltGame = &game;
	m_BuiltWorldVersion = game.m_WorldVersion;
}

void Renderer::BuildScene(const TutorialGame& game)
{
	if (m_BuiltGame != &game || m_BuiltWorldVersion != game.m_WorldVersion)
	{
		BuildStaticScene(game);
	}
	ProfileLog::Scope profile("render.dynamic_scene_build");
	if (game.m_Elapsed < m_LastSceneTime)
	{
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
			m_ObstacleBodies[i]->m_Pass = m_Opacity[i] < 0.995f ? ScenePass::Transparent : ScenePass::Opaque;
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
	auto person = [&](const Character& character, float r, float g, float b, int weapon, bool label, const char* idleLabel)
	{
		Actor& object = cellFor(character.m_Position).AddChild(character);
		float labelExtent = 100.0f / CameraScale();
		SceneRect bounds(-5 - labelExtent, -5 - labelExtent, 10 + labelExtent, 6 + labelExtent);
		AddPart(object, character, bounds, 6, ScenePass::Shadow, [this, &character]()
		{
			Shadow(character.m_Position.x, character.m_Position.y, 1, 0.8f, 2.9f);
		});
		AddPart(object, character, bounds, 6, ScenePass::Opaque, [this, &character, r, g, b, weapon, label, idleLabel]()
		{
			Person(character, r, g, b, weapon);
			if (label && character.m_Health > 0)
			{
				Tint(1, 0.73f, 0.35f);
				std::string text = character.m_Surrender ? "F: 제압" : character.m_Alert ? "!" : KoreanLabel(idleLabel);
				DrawLabel(character.m_Position.x, character.m_Position.y, 4, text);
			}
		});
	};
	for (size_t i = 0; i < game.m_Residents.size(); ++i)
	{
		person(game.m_Residents[i], 0.32f + (i % 3) * 0.1f, 0.4f + (i % 4) * 0.06f, 0.36f + (i % 5) * 0.05f, 0, false, "");
	}
	for (size_t index = 0; index < game.m_Enemies.size(); ++index)
	{
		const Character& enemy = game.m_Enemies[index];
		const StoryNpc* npc = game.IsStoryMode() ? static_cast<const StoryGame&>(game).World().Find(100 + int(index)) : nullptr;
		bool organization = npc && npc->m_Faction == StoryFaction::Organization;
		bool smugglers = npc && npc->m_Faction == StoryFaction::Smugglers;
		float red = enemy.m_Surrender ? 0.7f : smugglers ? 0.72f : organization ? 0.45f : 0.55f;
		float green = enemy.m_Surrender ? 0.62f : smugglers ? 0.51f : organization ? 0.27f : 0.26f;
		float blue = smugglers ? 0.17f : organization ? 0.45f : 0.22f;
		const char* label = npc && npc->m_Role == StoryRole::GangCollector ? "수금원" :
			npc && npc->m_Role == StoryRole::GangLookout ? "망보기" : smugglers ? "창고" : "경비";
		person(enemy, red, green, blue, game.m_FirstLevel ? 2 : 1, true, label);
	}
	person(game.m_Player, 0.23f, 0.56f, 0.73f, game.m_Weapon, false, "");
	for (const Loot& item : game.m_Loot)
	{
		Actor& object = cellFor(item.m_Position).AddChild(item);
		AddPart(object, item, SceneRect(-2, -2, 2, 2), 1, ScenePass::Opaque, [this, &item]()
		{
			bool medicine = item.m_Kind == LootKind::Medicine;
			bool crystal = item.m_Kind == LootKind::Crystal;
			Ellipse(item.m_Position.x, item.m_Position.y, 0.2f, 2, 2, crystal ? 0.3f : 1, medicine ? 0.3f : 0.8f, crystal ? 1 : 0.2f, 0.7f);
			Box(item.m_Position.x, item.m_Position.y, 0.8f, 0.8f, 0.9f, crystal ? 0.3f : 1, medicine ? 0.2f : 0.8f, crystal ? 1 : 0.2f);
		});
	}
	for (const CombatEffect& effect : game.m_Effects)
	{
		float dx = effect.m_End.x - effect.m_Position.x;
		float dy = effect.m_End.y - effect.m_Position.y;
		SceneRect bounds((std::min)(0.0f, dx) - 4, (std::min)(0.0f, dy) - 4,
			(std::max)(0.0f, dx) + 4, (std::max)(0.0f, dy) + 4);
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
			Box(position.x, position.y, 0.5f, 0.5f, 5, 0.5f, 0.56f, 0.59f);
			Ground(position.x, position.y, 1.5f, 1, game.m_Camera ? 0.2f : 1, game.m_Camera ? 0.8f : 0.12f, 0.16f, 1, 5.2f);
		});
		Actor bag = game.m_BagActor;
		bag.m_Visible = bag.m_Visible && (game.IsStoryMode() || game.m_Quest < 2);
		AddDrawable(cellFor(bag.m_Position), bag, SceneRect(-1, -1, 1, 1), 1, ScenePass::Opaque, [this, &game]()
		{
			Vec2 position = game.m_BagActor.m_Position;
			UseMaterial(-1);
			Box(position.x, position.y, 1.8f, 1.1f, 0.8f, 0.07f, 0.09f, 0.12f);
			Ground(position.x, position.y, 0.15f, 1.12f, 0.85f, 0.66f, 0.31f, 1, 0.82f);
		});
	}
}
