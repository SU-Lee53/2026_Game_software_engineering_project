#include "stdafx.h"
#include "Renderer.h"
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
	Actor actor;
	actor.m_Name = "Ground";
	actor.m_Position = Vec2(x, y);
	AddDrawable(*m_TerrainRoot, actor, SceneRect(-width / 2, -depth / 2, width / 2, depth / 2), z,
		ScenePass::Terrain, [=]()
	{
		UseMaterial(material);
		Ground(x, y, width, depth, r, g, b, alpha, z);
	});
}

void Renderer::QueueEllipse(float x, float y, float z, float rx, float ry, float r, float g, float b, float alpha)
{
	Actor actor;
	actor.m_Name = "Ground decoration";
	actor.m_Position = Vec2(x, y);
	AddDrawable(*m_TerrainRoot, actor, SceneRect(-rx, -ry, rx, ry), z, ScenePass::Terrain,
		[=]() { Ellipse(x, y, z, rx, ry, r, g, b, alpha); });
}

void Renderer::RenderScene(SceneGraph& scene, const SceneView& view)
{
	const std::vector<SceneEntry>& entries = scene.Collect(view);
	glEnable(GL_SCISSOR_TEST);
	for (const SceneEntry& entry : entries)
	{
		int left = (std::max)(0, static_cast<int>(std::floor(entry.m_Clip.m_Left)));
		int bottom = (std::max)(0, static_cast<int>(std::floor(entry.m_Clip.m_Bottom)));
		int right = (std::min)(view.m_Width, static_cast<int>(std::ceil(entry.m_Clip.m_Right)));
		int top = (std::min)(view.m_Height, static_cast<int>(std::ceil(entry.m_Clip.m_Top)));
		glScissor(left, bottom, (std::max)(0, right - left), (std::max)(0, top - bottom));
		ScenePass pass = entry.m_Actor->m_Pass;
		glDepthMask(pass == ScenePass::Transparent || pass == ScenePass::Effect || pass == ScenePass::Overlay ? GL_FALSE : GL_TRUE);
		PushTransform();
		Translate(entry.m_Position.x, entry.m_Position.y, entry.m_Elevation);
		entry.m_Actor->m_Draw();
		PopTransform();
	}
	glDisable(GL_SCISSOR_TEST);
	glDepthMask(GL_TRUE);
}

void Renderer::BuildScene(const TutorialGame& game)
{
	m_Scene.Clear();
	m_Scene.Root() = game.m_WorldRoot;
	Actor group;
	m_TerrainRoot = &m_Scene.Root().AddChild(game.m_TerrainActor);
	Terrain(game);
	m_TerrainRoot = nullptr;
	group.m_Name = "World";
	Actor& world = m_Scene.Root().AddChild(group);
	// Spatial groups allow collection to skip entire off-screen regions.
	Actor* cells[8][10] = {};
	for (int y = 0; y < 8; ++y)
	{
		for (int x = 0; x < 10; ++x)
		{
			group.m_Name = "World cell " + std::to_string(x) + "," + std::to_string(y);
			cells[y][x] = &world.AddChild(group);
		}
	}
	auto cellFor = [&](Vec2 position) -> Actor&
	{
		int x = (std::max)(0, (std::min)(9, int(position.x / 40)));
		int y = (std::max)(0, (std::min)(7, int(position.y / 40)));
		return *cells[y][x];
	};
	if (m_Opacity.size() != game.m_Obstacles.size() || game.m_Elapsed < m_LastSceneTime)
	{
		m_Opacity.assign(game.m_Obstacles.size(), 1);
	}
	float fadeStep = (std::min)(0.1f, (std::max)(0.0f, game.m_Elapsed - m_LastSceneTime)) * 4;
	m_LastSceneTime = game.m_Elapsed;
	for (size_t i = 0; i < game.m_Obstacles.size(); ++i)
	{
		const Obstacle& obstacle = game.m_Obstacles[i];
		Actor& object = cellFor(obstacle.m_Position).AddChild(obstacle);
		// Include foliage, roof overhangs, signs and projected shadows.
		float rx = (std::max)(4.0f, obstacle.m_Size.x * 0.65f + 2);
		float ry = (std::max)(4.0f, obstacle.m_Size.y * 0.65f + 2);
		float labelExtent = float(obstacle.m_Name.size() * 8) / m_Scale;
		rx += labelExtent;
		ry += labelExtent;
		float height = (std::max)(8.0f, obstacle.m_Height + 5);
		SceneRect bounds(-rx, -ry, rx + obstacle.m_Height, ry + obstacle.m_Height);
		float target = OccludesPlayer(obstacle, game.m_Player.m_Position) ? 0.23f : 1;
		m_Opacity[i] += (std::max)(-fadeStep, (std::min)(fadeStep, target - m_Opacity[i]));
		float alpha = m_Opacity[i];
		if (obstacle.m_Style == 2)
		{
			AddPart(object, obstacle, bounds, height, ScenePass::Terrain,
				[this, &obstacle, &game]() { Reservoir(obstacle, game.m_Elapsed); });
		}
		else
		{
			AddPart(object, obstacle, bounds, height, ScenePass::Shadow, [this, &obstacle]()
			{
				Shadow(obstacle.m_Position.x, obstacle.m_Position.y, obstacle.m_Size.x, obstacle.m_Size.y, obstacle.m_Height);
			});
			AddPart(object, obstacle, bounds, height, alpha < 0.995f ? ScenePass::Transparent : ScenePass::Opaque,
				[this, &obstacle, alpha]()
			{
				if (obstacle.m_Style < 2)
				{
					Building(obstacle, alpha);
				}
				else
				{
					Prop(obstacle, alpha);
				}
			});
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
	auto person = [&](const Character& character, float r, float g, float b, int weapon, bool label)
	{
		Actor& object = cellFor(character.m_Position).AddChild(character);
		float labelExtent = 100.0f / m_Scale;
		SceneRect bounds(-5 - labelExtent, -5 - labelExtent, 10 + labelExtent, 6 + labelExtent);
		AddPart(object, character, bounds, 6, ScenePass::Shadow, [this, &character]()
		{
			Shadow(character.m_Position.x, character.m_Position.y, 1, 0.8f, 2.9f);
		});
		AddPart(object, character, bounds, 6, ScenePass::Opaque, [this, &character, r, g, b, weapon, label]()
		{
			Person(character, r, g, b, weapon);
			if (label && character.m_Health > 0)
			{
				Tint(1, 0.73f, 0.35f);
				const char* text = character.m_Surrender ? "F: SUBDUE" : character.m_Alert ? "!" : "PATROL";
				DrawLabel(character.m_Position.x, character.m_Position.y, 4, text);
			}
		});
	};
	for (size_t i = 0; i < game.m_Residents.size(); ++i)
	{
		person(game.m_Residents[i], 0.32f + (i % 3) * 0.1f, 0.4f + (i % 4) * 0.06f, 0.36f + (i % 5) * 0.05f, 0, false);
	}
	for (const Character& enemy : game.m_Enemies)
	{
		person(enemy, enemy.m_Surrender ? 0.7f : 0.55f, enemy.m_Surrender ? 0.62f : 0.26f, 0.22f, game.m_FirstLevel ? 2 : 1, true);
	}
	person(game.m_Player, 0.23f, 0.56f, 0.73f, game.m_Weapon, false);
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
		bag.m_Visible = bag.m_Visible && game.m_Quest < 2;
		AddDrawable(cellFor(bag.m_Position), bag, SceneRect(-1, -1, 1, 1), 1, ScenePass::Opaque, [this, &game]()
		{
			Vec2 position = game.m_BagActor.m_Position;
			UseMaterial(-1);
			Box(position.x, position.y, 1.8f, 1.1f, 0.8f, 0.07f, 0.09f, 0.12f);
			Ground(position.x, position.y, 0.15f, 1.12f, 0.85f, 0.66f, 0.31f, 1, 0.82f);
		});
	}
}
