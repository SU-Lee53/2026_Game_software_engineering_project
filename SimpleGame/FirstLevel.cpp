#include "stdafx.h"
#include "TutorialGame.h"
#include "ProfileLog.h"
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
	m_ObstacleIndexReady = false;
	m_Player = Character();
	m_Player.m_Position = Vec2(16, 16);
	m_Player.m_Home = m_Player.m_Position;
	m_Quest = 1;
	m_Camera = 1;
	EquipWeapon(Weapon::Bat);
	GrantFirearms(36);
	m_Heals = 3;
	m_Skills[2] = 0;
	m_Wave = 1;
	m_SpentPoints = 0;
	m_WaveDelay = 0;
	// Keep all dressing inside each cell's 18-unit inset. The remaining
	// connected lanes include the spawn intersections at (12 + 24n).
	m_Obstacles.reserve(800);
	for (int row = 0; row < 10; ++row)
	{
		for (int column = 0; column < 14; ++column)
		{
			float x = 24.0f + column * 24;
			float y = 24.0f + row * 24;
			if (column < 2 && row < 2)
			{
				// Open arrival plaza around the player, campfire and supplies.
				m_Obstacles.push_back({ Vec2(x + 7, y + 7), Vec2(1, 1), 6, 5, "" });
				m_Obstacles.push_back({ Vec2(x, y + 7), Vec2(3, 1), 1.5f, 6, "" });
				continue;
			}
			int district = static_cast<int>(random() % 10);
			if (district < 6)
			{
				float width = 9.0f + random() % 4;
				float depth = 8.0f + random() % 3;
				float height = 6.0f + random() % 6;
				int style = (row + column) % 2;
				const char* name = district == 0 ? "MARKET" : district == 1 ? "WORKSHOP" : "";
				m_Obstacles.push_back({ Vec2(x, y), Vec2(width, depth), height, style, name });
				m_Obstacles.push_back({ Vec2(x - 6, y + 7), Vec2(2, 2), 1.6f, 7, "" });
				m_Obstacles.push_back({ Vec2(x + 5, y + 7), Vec2(4, 1.6f), 1.3f, 9, "" });
				if ((row + column) % 3 == 0)
				{
					m_Obstacles.push_back({ Vec2(x, y - 7), Vec2(4.5f, 2), 1.7f, 8, "" });
				}
			}
			else if (district < 9)
			{
				// Small groves with a central clearing and seating.
				m_Obstacles.push_back({ Vec2(x - 5, y - 4), Vec2(1.2f, 1.2f), 7.0f + random() % 3, 3, "" });
				m_Obstacles.push_back({ Vec2(x + 5, y + 4), Vec2(1.2f, 1.2f), 8, 3, "" });
				m_Obstacles.push_back({ Vec2(x - 5, y + 5), Vec2(1.2f, 1.2f), 6.5f, 3, "" });
				m_Obstacles.push_back({ Vec2(x + 4, y - 5), Vec2(3, 1), 1.5f, 6, "" });
				m_Obstacles.push_back({ Vec2(x, y + 6), Vec2(2, 1.6f), 1, 4, "" });
			}
			else
			{
				m_Obstacles.push_back({ Vec2(x - 4, y), Vec2(4.5f, 2), 1.7f, 8, "" });
				m_Obstacles.push_back({ Vec2(x + 3, y + 3), Vec2(3, 3), 2.5f, 7, "" });
				m_Obstacles.push_back({ Vec2(x + 5, y - 3), Vec2(2, 2), 1.5f, 7, "" });
				m_Obstacles.push_back({ Vec2(x - 4, y + 6), Vec2(4, 1.6f), 1.3f, 9, "" });
			}
			if ((row + column) % 2 == 0)
			{
				m_Obstacles.push_back({ Vec2(x + 8, y - 8), Vec2(0.7f, 0.7f), 6, 5, "" });
			}
		}
	}
	// Trees sit between the northbound roads, leaving the perimeter open.
	for (int i = 0; i < 14; ++i)
	{
		m_Obstacles.push_back({ Vec2(24.0f + i * 24, 268), Vec2(1.2f, 1.2f), 7.0f + i % 4, 3, "" });
	}
	RebuildObstacleIndex();
	++m_WorldVersion;
	m_Loot.push_back({ Vec2(20, 16), LootKind::Crystal });
	m_Loot.push_back({ Vec2(16, 21), LootKind::Medicine });
	SpawnWave();
	m_Message = "적을 사냥하고 E로 전리품을 주운 뒤 J에서 능력치를 올리세요. 이동 WASD / 달리기 Shift / 회피 Space.";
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
		Character enemy;
		enemy.m_Position = positions[i];
		enemy.m_Home = positions[i];
		enemy.m_Health = 65 + (std::min)(m_Wave - 1, 5) * 5;
		enemy.m_Name = "Raider";
		m_Enemies.push_back(enemy);
	}
	m_Message = "새 웨이브가 시작됐습니다. 금색 표식이 가장 가까운 적을 가리킵니다.";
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
			m_Message = "구급약 획득 (경험치 +10). Q를 떼면 체력 +45, 1.2초간 누르면 +65.";
		}
		else if (item->m_Kind == LootKind::Ammunition)
		{
			const Weapon weapon = IsFirearm(m_Weapon) ? m_Weapon : Weapon::Pistol;
			AddReserveAmmo(weapon, 18);
			m_Message = std::string(GetWeaponInfo(weapon).m_Name) + " 탄약 18발 획득 (경험치 +10). R: 재장전.";
		}
		else
		{
			m_Message = "경험치 결정 획득 (경험치 +30). J: 능력치 배분.";
		}
		Reward(item->m_Kind == LootKind::Crystal ? 30 : 10);
		item = m_Loot.erase(item);
	}
}

void TutorialGame::UpdateLevel(float dt)
{
	ProfileLog::Scope profile("game.enemy_ai");
	int alive = 0;
	for (Character& enemy : m_Enemies)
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
		m_Message = "웨이브를 막아냈습니다. 전리품을 주우세요. 8초 뒤 다음 웨이브가 시작됩니다.";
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
