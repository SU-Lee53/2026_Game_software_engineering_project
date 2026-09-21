#include "stdafx.h"
#include "TutorialGame.h"
#include <algorithm>
#include <cmath>
#include <random>

int TutorialGame::MaxHealth() const
{
	return m_FirstLevel ? 100 + (m_Level - 1) * 10 + m_Skills[2] * 15 : 100;
}

int TutorialGame::NextLevelXp() const
{
	return m_FirstLevel ? 50 * m_Level * (m_Level + 1) : m_Level * 100;
}

int TutorialGame::DamageBonus() const
{
	return m_FirstLevel ? (m_Level - 1) * 2 : 0;
}

void TutorialGame::StartLevel()
{
	Reset();
	m_FirstLevel = true;
	m_MapSeed = std::random_device()();
	std::mt19937 random(m_MapSeed);
	m_Residents.clear();
	m_Enemies.clear();
	m_Obstacles.clear();
	m_Player = Actor();
	m_Player.m_Position = Vec2(16, 16);
	m_Player.m_Home = m_Player.m_Position;
	m_Quest = 1;
	m_Camera = 1;
	m_Weapon = 2;
	m_Ammo = 6;
	m_Reserve = 36;
	m_Heals = 3;
	m_Skills[2] = 0;
	m_Wave = 1;
	m_SpentPoints = 0;
	m_WaveDelay = 0;
	// One inset obstacle per 24-unit cell. Even after actor-radius expansion,
	// each rectangle is isolated by >= 10 units of connected walkable space.
	// No obstacle touches the boundary, so no placement can enclose a pocket.
	for (int row = 0; row < 10; ++row)
	{
		for (int column = 0; column < 14; ++column)
		{
			if ((column < 2 && row < 2) || random() % 4 == 0)
			{
				continue;
			}
			float x = 24.0f + column * 24 + static_cast<int>(random() % 5) - 2;
			float y = 24.0f + row * 24 + static_cast<int>(random() % 5) - 2;
			int style = static_cast<int>(random() % 5);
			float size = style == 3 ? 2.0f : 6.0f + random() % 3;
			float height = style == 2 ? 0.0f : style == 3 ? 7.0f : style == 4 ? 2.0f : 6.0f;
			m_Obstacles.push_back({ Vec2(x, y), Vec2(size, size), height, style, "" });
		}
	}
	m_Loot.push_back({ Vec2(20, 16), LootKind::Crystal });
	m_Loot.push_back({ Vec2(16, 21), LootKind::Medicine });
	SpawnWave();
	m_Message = "Hunt, collect loot with E, then allocate stats with Tab. WASD / Shift / Space.";
}

void TutorialGame::SpawnWave()
{
	m_Enemies.clear();
	std::mt19937 random(m_MapSeed + m_Wave * 7919u);
	// Grid intersections are outside every obstacle footprint, including radius.
	// A finite candidate list guarantees spawning terminates without retries.
	std::vector<Vec2> positions;
	for (int row = 0; row < 10; ++row)
	{
		for (int column = 0; column < 14; ++column)
		{
			Vec2 point(12.0f + column * 24, 12.0f + row * 24);
			float dx = point.x - m_Player.m_Position.x;
			float dy = point.y - m_Player.m_Position.y;
			if (dx * dx + dy * dy >= 32 * 32 && (m_Wave > 1 || dx * dx + dy * dy < 110 * 110) && !IsBlocked(point))
			{
				positions.push_back(point);
			}
		}
	}
	std::shuffle(positions.begin(), positions.end(), random);
	int count = (std::min)(8, static_cast<int>(positions.size()));
	for (int i = 0; i < count; ++i)
	{
		Actor enemy;
		enemy.m_Position = positions[i];
		enemy.m_Home = positions[i];
		enemy.m_Health = 65 + (std::min)(m_Wave - 1, 5) * 5;
		enemy.m_Name = "Raider";
		m_Enemies.push_back(enemy);
	}
	m_Message = "New hunting wave. Gold marker points to the nearest enemy.";
}

void TutorialGame::CollectLoot()
{
	for (auto item = m_Loot.begin(); item != m_Loot.end();)
	{
		float dx = item->m_Position.x - m_Player.m_Position.x;
		float dy = item->m_Position.y - m_Player.m_Position.y;
		if (dx * dx + dy * dy > 16 || !ClearSight(m_Player.m_Position, item->m_Position))
		{
			++item;
			continue;
		}
		if (item->m_Kind == LootKind::Medicine)
		{
			m_Heals = (std::min)(99, m_Heals + 1);
			m_Message = "Medkit acquired (+10 XP). Q: restore 45 HP.";
		}
		else if (item->m_Kind == LootKind::Ammunition)
		{
			m_Reserve = (std::min)(999, m_Reserve + 18);
			m_Message = "18 rounds acquired (+10 XP). R: reload.";
		}
		else
		{
			m_Message = "Experience crystal acquired (+30 XP). Tab: allocate stats.";
		}
		Reward(item->m_Kind == LootKind::Crystal ? 30 : 10);
		item = m_Loot.erase(item);
	}
}

void TutorialGame::UpdateLevel(float dt)
{
	int alive = 0;
	for (Actor& enemy : m_Enemies)
	{
		if (enemy.m_Health <= 0)
		{
			continue;
		}
		++alive;
		float dx = m_Player.m_Position.x - enemy.m_Position.x;
		float dy = m_Player.m_Position.y - enemy.m_Position.y;
		float distance = std::sqrt(dx * dx + dy * dy);
		bool sight = ClearSight(enemy.m_Position, m_Player.m_Position);
		enemy.m_Alert = (distance < 25 && sight) || (enemy.m_Alert && distance < 45);
		enemy.m_Cooldown = (std::max)(0.0f, enemy.m_Cooldown - dt);
		if (!enemy.m_Alert || distance < 0.001f)
		{
			continue;
		}
		enemy.m_Facing = Vec2(dx / distance, dy / distance);
		if (distance > 2.4f && sight)
		{
			Move(enemy, Vec2(dx / distance * dt * 5, dy / distance * dt * 5));
		}
		if (distance < 3 && sight && enemy.m_Cooldown <= 0)
		{
			enemy.m_Cooldown = 1.1f;
			AddEffect(EffectKind::Swing, enemy.m_Position, m_Player.m_Position, 0.28f);
			if (m_Dodge <= 0)
			{
				m_Player.m_Health -= (std::max)(2, 12 - m_Skills[1]);
				m_Player.m_HitFlash = 0.3f;
			}
		}
	}
	if (alive == 0)
	{
		m_WaveDelay += dt;
		m_Message = "Wave cleared. Collect loot; another wave arrives in 8 seconds.";
		if (m_WaveDelay >= 8)
		{
			m_WaveDelay = 0;
			++m_Wave;
			// Bound unclaimed loot during indefinite sessions.
			if (m_Loot.size() > 128)
			{
				m_Loot.erase(m_Loot.begin(), m_Loot.end() - 128);
			}
			SpawnWave();
		}
	}
	if (m_Player.m_Health <= 0)
	{
		Respawn();
	}
}
