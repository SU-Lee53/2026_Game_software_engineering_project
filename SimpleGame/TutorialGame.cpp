#include "stdafx.h"
#include "TutorialGame.h"
#include "ProfileLog.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
	float Length(Vec2 v)
	{
		return std::sqrt(v.x * v.x + v.y * v.y);
	}
	Vec2 Difference(Vec2 a, Vec2 b)
	{
		return Vec2(a.x - b.x, a.y - b.y);
	}
	Vec2 Unit(Vec2 v)
	{
		float length = Length(v);
		return length > 0.001f ? Vec2(v.x / length, v.y / length) : Vec2(0, -1);
	}
	bool SegmentHitsObstacle(Vec2 start, Vec2 delta, const Obstacle& obstacle)
	{
		float nearTime = 0;
		float farTime = 1;
		const float minimum[2] = {
			obstacle.m_Position.x - obstacle.m_Size.x * 0.5f,
			obstacle.m_Position.y - obstacle.m_Size.y * 0.5f
		};
		const float maximum[2] = {
			obstacle.m_Position.x + obstacle.m_Size.x * 0.5f,
			obstacle.m_Position.y + obstacle.m_Size.y * 0.5f
		};
		const float origin[2] = { start.x, start.y };
		const float direction[2] = { delta.x, delta.y };
		for (int axis = 0; axis < 2; ++axis)
		{
			if (std::abs(direction[axis]) < 0.000001f)
			{
				if (origin[axis] < minimum[axis] || origin[axis] > maximum[axis])
				{
					return false;
				}
				continue;
			}
			float first = (minimum[axis] - origin[axis]) / direction[axis];
			float second = (maximum[axis] - origin[axis]) / direction[axis];
			nearTime = (std::max)(nearTime, (std::min)(first, second));
			farTime = (std::min)(farTime, (std::max)(first, second));
			if (nearTime > farTime)
			{
				return false;
			}
		}
		return true;
	}
}

TutorialGame::TutorialGame()
{
	Reset();
}

void TutorialGame::Reset()
{
	m_ObstacleIndexReady = false;
	m_WorldRoot = Actor();
	m_WorldRoot.m_Name = "World";
	m_TerrainActor = Actor();
	m_TerrainActor.m_Name = "Terrain";
	m_OverlayRoot = Actor();
	m_OverlayRoot.m_Name = "Overlay";
	m_HudActor = Actor();
	m_HudActor.m_Name = "HUD";
	m_CrosshairActor = Actor();
	m_CrosshairActor.m_Name = "Crosshair";
	m_CameraActor = Actor();
	m_CameraActor.m_Name = "Security camera";
	m_CameraActor.m_Position = CameraPosition();
	m_BagActor = Actor();
	m_BagActor.m_Name = "Evidence bag";
	m_BagActor.m_Position = BagPosition();
	m_CampfireActor = Actor();
	m_CampfireActor.m_Name = "Campfire";
	m_CampfireActor.m_Position = Vec2(16, 16);
	m_FirstLevel = false;
	m_Loot.clear();
	BuildWorld();
	++m_WorldVersion;
	m_Effects.clear();
	m_HitMarker = 0;
	m_Quest = m_Medicine = m_Camera = m_Weapon = m_Ammo = m_Reserve = 0;
	m_Heals = 1;
	m_Xp = m_Points = m_Organization = m_ResidentsRep = m_CorporateAlert = m_Defeated = 0;
	m_Level = 1;
	m_Skills[0] = m_Skills[1] = m_Skills[3] = 0;
	m_Skills[2] = 1;
	m_Paused = m_Journal = m_Choice = m_Finished = m_ReportedEvidence = m_Checkpoint = false;
	m_Reload = m_Dodge = m_DodgeCooldown = m_Noise = m_Elapsed = m_TraceTime = 0;
	m_Dialogue.clear();
	m_Message = "WASD: move. Follow the gold marker to the garage.";
}

void TutorialGame::RebuildObstacleIndex()
{
	ProfileLog::Scope profile("collision.index_build");
	for (auto& cell : m_ObstacleGrid)
	{
		cell.clear();
	}
	for (size_t i = 0; i < m_Obstacles.size(); ++i)
	{
		const Obstacle& obstacle = m_Obstacles[i];
		int left = (std::max)(0, (std::min)(ObstacleGridWidth - 1,
			static_cast<int>(std::floor((obstacle.m_Position.x - obstacle.m_Size.x * 0.5f) / ObstacleCellSize))));
		int right = (std::max)(0, (std::min)(ObstacleGridWidth - 1,
			static_cast<int>(std::floor((obstacle.m_Position.x + obstacle.m_Size.x * 0.5f) / ObstacleCellSize))));
		int bottom = (std::max)(0, (std::min)(ObstacleGridHeight - 1,
			static_cast<int>(std::floor((obstacle.m_Position.y - obstacle.m_Size.y * 0.5f) / ObstacleCellSize))));
		int top = (std::max)(0, (std::min)(ObstacleGridHeight - 1,
			static_cast<int>(std::floor((obstacle.m_Position.y + obstacle.m_Size.y * 0.5f) / ObstacleCellSize))));
		for (int y = bottom; y <= top; ++y)
		{
			for (int x = left; x <= right; ++x)
			{
				m_ObstacleGrid[y * ObstacleGridWidth + x].push_back(static_cast<unsigned int>(i));
			}
		}
	}
	m_QueryStamps.assign(m_Obstacles.size(), 0);
	m_QuerySerial = 0;
	m_ObstacleIndexReady = true;
	ProfileLog::Get().Gauge("collision.indexed_obstacles", static_cast<double>(m_Obstacles.size()));
}

bool TutorialGame::IsBlocked(Vec2 point, float radius) const
{
	ProfileLog::Scope profile("collision.point_query");
	ProfileLog::Get().Count("collision.point_queries");
	if (point.x < 3 + radius || point.x > WorldWidth - 3 - radius || point.y < 3 + radius || point.y > WorldHeight - 3 - radius)
	{
		return true;
	}
	unsigned int checks = 0;
	auto overlaps = [&](const Obstacle& obstacle)
	{
		++checks;
		return std::abs(point.x - obstacle.m_Position.x) < obstacle.m_Size.x * 0.5f + radius &&
			std::abs(point.y - obstacle.m_Position.y) < obstacle.m_Size.y * 0.5f + radius;
	};
	if (m_ObstacleIndexReady)
	{
		int left = (std::max)(0, (std::min)(ObstacleGridWidth - 1, int((point.x - radius) / ObstacleCellSize)));
		int right = (std::max)(0, (std::min)(ObstacleGridWidth - 1, int((point.x + radius) / ObstacleCellSize)));
		int bottom = (std::max)(0, (std::min)(ObstacleGridHeight - 1, int((point.y - radius) / ObstacleCellSize)));
		int top = (std::max)(0, (std::min)(ObstacleGridHeight - 1, int((point.y + radius) / ObstacleCellSize)));
		for (int y = bottom; y <= top; ++y)
		{
			for (int x = left; x <= right; ++x)
			{
				for (unsigned int index : m_ObstacleGrid[y * ObstacleGridWidth + x])
				{
					if (overlaps(m_Obstacles[index]))
					{
						ProfileLog::Get().Count("collision.point_candidates", checks);
						return true;
					}
				}
			}
		}
	}
	else
	{
		for (const Obstacle& obstacle : m_Obstacles)
		{
			if (overlaps(obstacle))
			{
				ProfileLog::Get().Count("collision.point_candidates", checks);
				return true;
			}
		}
	}
	ProfileLog::Get().Count("collision.point_candidates", checks);
	return false;
}

bool TutorialGame::ClearSight(Vec2 start, Vec2 end) const
{
	ProfileLog::Scope profile("collision.line_of_sight");
	ProfileLog::Get().Count("collision.sight_queries");
	Vec2 delta = Difference(end, start);
	if (start.x < 3 || start.x > WorldWidth - 3 || start.y < 3 || start.y > WorldHeight - 3 ||
		end.x < 3 || end.x > WorldWidth - 3 || end.y < 3 || end.y > WorldHeight - 3)
	{
		return false;
	}
	unsigned int checks = 0;
	unsigned int cells = 0;
	auto hits = [&](unsigned int index)
	{
		++checks;
		return SegmentHitsObstacle(start, delta, m_Obstacles[index]);
	};
	if (!m_ObstacleIndexReady)
	{
		for (size_t index = 0; index < m_Obstacles.size(); ++index)
		{
			if (hits(static_cast<unsigned int>(index)))
			{
				ProfileLog::Get().Count("collision.sight_candidates", checks);
				return false;
			}
		}
		ProfileLog::Get().Count("collision.sight_candidates", checks);
		return true;
	}
	if (++m_QuerySerial == 0)
	{
		std::fill(m_QueryStamps.begin(), m_QueryStamps.end(), 0);
		m_QuerySerial = 1;
	}
	auto visit = [&](int x, int y)
	{
		if (x < 0 || x >= ObstacleGridWidth || y < 0 || y >= ObstacleGridHeight)
		{
			return false;
		}
		++cells;
		for (unsigned int index : m_ObstacleGrid[y * ObstacleGridWidth + x])
		{
			if (m_QueryStamps[index] == m_QuerySerial)
			{
				continue;
			}
			m_QueryStamps[index] = m_QuerySerial;
			if (hits(index))
			{
				return true;
			}
		}
		return false;
	};
	int x = int(start.x / ObstacleCellSize);
	int y = int(start.y / ObstacleCellSize);
	int endX = int(end.x / ObstacleCellSize);
	int endY = int(end.y / ObstacleCellSize);
	int stepX = delta.x > 0 ? 1 : delta.x < 0 ? -1 : 0;
	int stepY = delta.y > 0 ? 1 : delta.y < 0 ? -1 : 0;
	float infinity = (std::numeric_limits<float>::infinity)();
	float nextX = stepX > 0 ? float((x + 1) * ObstacleCellSize) : float(x * ObstacleCellSize);
	float nextY = stepY > 0 ? float((y + 1) * ObstacleCellSize) : float(y * ObstacleCellSize);
	float crossX = stepX ? (nextX - start.x) / delta.x : infinity;
	float crossY = stepY ? (nextY - start.y) / delta.y : infinity;
	float advanceX = stepX ? ObstacleCellSize / std::abs(delta.x) : infinity;
	float advanceY = stepY ? ObstacleCellSize / std::abs(delta.y) : infinity;
	bool blocked = false;
	for (;;)
	{
		if (visit(x, y))
		{
			blocked = true;
			break;
		}
		if (x == endX && y == endY)
		{
			break;
		}
		if (crossX < crossY)
		{
			x += stepX;
			crossX += advanceX;
		}
		else if (crossY < crossX)
		{
			y += stepY;
			crossY += advanceY;
		}
		else
		{
			blocked = visit(x + stepX, y) || visit(x, y + stepY);
			if (blocked)
			{
				break;
			}
			x += stepX;
			y += stepY;
			crossX += advanceX;
			crossY += advanceY;
		}
	}
	ProfileLog::Get().Count("collision.sight_cells", cells);
	ProfileLog::Get().Count("collision.sight_candidates", checks);
	return !blocked;
}

void TutorialGame::Move(Character& actor, Vec2 delta)
{
	ProfileLog::Scope profile("game.move");
	Vec2 previous = actor.m_Position;
	Vec2 next(actor.m_Position.x + delta.x, actor.m_Position.y);
	if (!IsBlocked(next))
	{
		actor.m_Position.x = next.x;
	}
	next = Vec2(actor.m_Position.x, actor.m_Position.y + delta.y);
	if (!IsBlocked(next))
	{
		actor.m_Position.y = next.y;
	}
	float traveled = Length(Difference(actor.m_Position, previous));
	actor.m_WalkPhase += traveled * 2.8f;
	actor.m_Moving = traveled > 0.001f ? 1.0f : 0.0f;
	if (traveled > 0.001f)
	{
		actor.m_Facing = Unit(Difference(actor.m_Position, previous));
	}
}

void TutorialGame::Reward(int xp)
{
	m_Xp += xp;
	while (m_Level < 50 && m_Xp >= NextLevelXp())
	{
		++m_Level;
		++m_Points;
		if (m_FirstLevel)
		{
			m_Player.m_Health = (std::min)(MaxHealth(), m_Player.m_Health + 10);
		}
	}
}

int TutorialGame::NearestResident() const
{
	ProfileLog::Scope profile("game.nearest_resident");
	int nearest = -1;
	float distance = 5;
	for (int i = 0; i < static_cast<int>(m_Residents.size()); ++i)
	{
		float candidate = Length(Difference(m_Player.m_Position, m_Residents[i].m_Position));
		if (candidate < distance && ClearSight(m_Player.m_Position, m_Residents[i].m_Position))
		{
			distance = candidate;
			nearest = i;
		}
	}
	return nearest;
}

std::string TutorialGame::Interaction() const
{
	if (m_FirstLevel)
	{
		return "E: collect nearby loot   Tab: stats (1-4)   Q: medkit";
	}
	if (Length(Difference(m_Player.m_Position, m_CameraActor.m_Position)) < 5 && !m_Camera)
	{
		return "E: inspect camera control box (Investigation 1) / shoot to destroy";
	}
	if (m_Quest == 1 && Length(Difference(m_Player.m_Position, m_BagActor.m_Position)) < 4)
	{
		return "E: recover the black bag";
	}
	int resident = NearestResident();
	return resident >= 0 ? std::string("E: talk to ") + m_Residents[resident].m_Name : "";
}

void TutorialGame::Interact()
{
	if (m_FirstLevel)
	{
		CollectLoot();
		return;
	}
	if (!m_Camera && Length(Difference(m_Player.m_Position, m_CameraActor.m_Position)) < 5)
	{
		m_Camera = 1;
		Reward(60 + (m_Skills[2] - 1) * 10);
		m_Dialogue = "Camera disabled. Its last report classified a scarecrow as a fugitive.";
		return;
	}
	if (m_Quest == 1 && Length(Difference(m_Player.m_Position, m_BagActor.m_Position)) < 4)
	{
		m_Quest = 2;
		m_Reserve += 12;
		m_Choice = true;
		m_Message = "Bag recovered: pistol and police evidence drive. Choose 1 or 2.";
		return;
	}
	int resident = NearestResident();
	if (resident < 0)
	{
		return;
	}
	if (resident == 0)
	{
		if (m_Quest == 0)
		{
			m_Quest = 1;
			m_Ammo = 6;
			m_Reserve = 24;
			Reward(20);
			m_Dialogue = "Recover the black bag at the pump house. Pistol issued: press 2. Keep it holstered here.";
			m_Message = "Main road: camera. West alley: villagers and a quiet approach. E: interact.";
		}
		else
		{
			m_Dialogue = "The pump house is northeast, past the camera. The bag is outside the south wall.";
		}
	}
	else if (resident == 1)
	{
		if (m_Medicine == 0)
		{
			m_Medicine = 1;
			m_Dialogue = "Please take this medicine to the fisherman at the reservoir. It is in your journal (Tab).";
		}
		else
		{
			m_Dialogue = m_Medicine == 2 ? "Thank you. At least the delivery service still works." : "The fisherman waits beside the fishing post, northwest of the hall.";
		}
	}
	else if (resident == 2)
	{
		if (m_Medicine == 1)
		{
			m_Medicine = 2;
			m_Heals += 2;
			m_ResidentsRep += 2 + m_Skills[3];
			Reward(50);
			m_Dialogue = "Medicine delivered. Take two first-aid kits. Follow the reservoir's east bank behind the guards.";
		}
		else
		{
			m_Dialogue = "The bank leads to the back of the pump house. Stay west of the camera, then head east.";
		}
	}
	else if (resident == 3)
	{
		m_Dialogue = "That camera reports residents every day. E at its control box disables it quietly; bullets draw attention.";
	}
	else
	{
		const char* lines[] = { "A black van passed toward the pump house. No plates, naturally.", "The western alley avoids corporate surveillance.", "The city calls empty homes an investment opportunity.", "Three security men at the reservoir. They do not look like anglers." };
		m_Dialogue = lines[(resident - 4) % 4];
	}
}

void TutorialGame::Attack(bool nonlethal)
{
	ProfileLog::Scope profile("game.attack");
	if (m_Player.m_Cooldown > 0 || m_Reload > 0)
	{
		return;
	}
	bool pistol = m_Weapon == 1 && !nonlethal;
	if (pistol && m_Ammo == 0)
	{
		m_Message = "Empty magazine. R: reload / 1: fists / F: subdue.";
		return;
	}
	m_Player.m_Cooldown = pistol ? 0.42f : 0.65f;
	float range = pistol ? 36.0f : 3.5f;
	if (pistol)
	{
		--m_Ammo;
		m_Noise = 3;
		m_TraceTime = 0.12f;
	}
	Vec2 direction = Unit(Difference(m_Input.m_Target, m_Player.m_Position));
	float wallDistance = range;
	for (float distance = 0.5f; distance < range; distance += 0.5f)
	{
		if (IsBlocked(Vec2(m_Player.m_Position.x + direction.x * distance, m_Player.m_Position.y + direction.y * distance), 0))
		{
			wallDistance = distance;
			break;
		}
	}
	int hit = -1;
	float nearest = wallDistance;
	for (int i = 0; i < static_cast<int>(m_Enemies.size()); ++i)
	{
		Character& enemy = m_Enemies[i];
		Vec2 delta = Difference(enemy.m_Position, m_Player.m_Position);
		float along = delta.x * direction.x + delta.y * direction.y;
		float across = std::abs(delta.x * direction.y - delta.y * direction.x);
		bool inRange = pistol ? along > 0 && along < nearest && across < (m_Input.m_Aim ? 1.3f : 0.9f) : Length(delta) < nearest;
		if (enemy.m_Health > 0 && inRange && ClearSight(m_Player.m_Position, enemy.m_Position))
		{
			hit = i;
			nearest = pistol ? along : Length(delta);
		}
	}
	Vec2 cameraDelta = Difference(m_CameraActor.m_Position, m_Player.m_Position);
	float cameraAlong = cameraDelta.x * direction.x + cameraDelta.y * direction.y;
	if (pistol && !m_Camera && cameraAlong > 0 && cameraAlong < nearest && std::abs(cameraDelta.x * direction.y - cameraDelta.y * direction.x) < 2)
	{
		m_Camera = 2;
		m_CorporateAlert += 2;
		Reward(25);
		m_Message = "Camera destroyed. Corporate alert +2. Nearby guards heard the shot.";
		nearest = cameraAlong;
		hit = -1;
	}
	m_TraceEnd = Vec2(m_Player.m_Position.x + direction.x * nearest, m_Player.m_Position.y + direction.y * nearest);
	AddEffect(pistol ? EffectKind::Shot : EffectKind::Swing, m_Player.m_Position, m_TraceEnd, pistol ? 0.18f : 0.28f);
	if (pistol && nearest < range && hit < 0)
	{
		AddEffect(EffectKind::Impact, m_TraceEnd, m_TraceEnd, 0.4f);
	}
	if (hit >= 0)
	{
		Character& enemy = m_Enemies[hit];
		bool surrendered = enemy.m_Surrender;
		enemy.m_HitFlash = 0.2f;
		m_HitMarker = 0.2f;
		AddEffect(EffectKind::Hit, enemy.m_Position, enemy.m_Position, 0.4f);
		enemy.m_Health -= nonlethal && surrendered ? 100 : pistol ? 28 + m_Skills[0] * 4 : (m_Weapon == 2 && !nonlethal ? 32 : 24) + m_Skills[1] * 5;
		enemy.m_Health -= DamageBonus();
		enemy.m_Alert = true;
		if (enemy.m_Health <= 0)
		{
			++m_Defeated;
			Reward(m_FirstLevel ? 40 : nonlethal ? 45 : 30);
			if (m_FirstLevel)
			{
				m_Loot.push_back({ enemy.m_Position, static_cast<LootKind>(m_Defeated % 3) });
			}
			if (surrendered)
			{
				m_Organization += nonlethal ? 0 : 1;
				m_ResidentsRep += nonlethal ? 1 : -2;
			}
			m_Message = nonlethal ? "Guard subdued. Nonlethal reward granted." : "Guard down.";
		}
	}
}

void TutorialGame::SaveCheckpoint()
{
	m_Checkpoint = true;
	m_SavedPosition = m_Player.m_Position;
	m_SavedEnemies = m_Enemies;
	m_SavedResidents = m_Residents;
	m_SavedMedicine = m_Medicine;
	m_SavedCamera = m_Camera;
	m_SavedDefeated = m_Defeated;
	m_SavedAmmo = m_Ammo;
	m_SavedReserve = m_Reserve;
	m_SavedHeals = m_Heals;
	m_SavedXp = m_Xp;
	m_SavedLevel = m_Level;
	m_SavedPoints = m_Points;
	for (int i = 0; i < 4; ++i)
	{
		m_SavedSkills[i] = m_Skills[i];
	}
	m_SavedOrganization = m_Organization;
	m_SavedResidentsRep = m_ResidentsRep;
	m_SavedAlert = m_CorporateAlert;
	m_Message = "Checkpoint saved. LMB: attack, RMB: precise aim, R: reload, F: subdue, Q: heal.";
}

void TutorialGame::Respawn()
{
	if (m_FirstLevel)
	{
		m_Player.m_Position = Vec2(16, 16);
		m_Player.m_Health = MaxHealth();
		m_Player.m_Cooldown = 0;
		m_Reload = m_Dodge = m_DodgeCooldown = m_Noise = 0;
		m_Effects.clear();
		for (Character& enemy : m_Enemies)
		{
			enemy.m_Position = enemy.m_Home;
			enemy.m_Alert = false;
		}
		m_Message = "Returned to camp. Experience and collected items retained.";
		return;
	}
	if (!m_Checkpoint)
	{
		Reset();
		return;
	}
	m_Effects.clear();
	m_HitMarker = 0;
	m_Player.m_HitFlash = 0;
	m_Player.m_Health = 100;
	m_Player.m_Position = m_SavedPosition;
	m_Player.m_Cooldown = 0;
	m_Enemies = m_SavedEnemies;
	m_Residents = m_SavedResidents;
	m_Medicine = m_SavedMedicine;
	m_Camera = m_SavedCamera;
	m_Ammo = m_SavedAmmo;
	m_Reserve = m_SavedReserve;
	m_Heals = m_SavedHeals;
	m_Xp = m_SavedXp;
	m_Level = m_SavedLevel;
	m_Points = m_SavedPoints;
	for (int i = 0; i < 4; ++i)
	{
		m_Skills[i] = m_SavedSkills[i];
	}
	m_Organization = m_SavedOrganization;
	m_ResidentsRep = m_SavedResidentsRep;
	m_CorporateAlert = m_SavedAlert;
	m_Defeated = m_SavedDefeated;
	m_Reload = m_Noise = m_Dodge = m_DodgeCooldown = 0;
	m_Message = "Checkpoint restored. Use cover or approach from the reservoir bank.";
}

void TutorialGame::Press(unsigned char key)
{
	if (m_Finished)
	{
		if (key == 13)
		{
			StartLevel();
		}
		return;
	}
	if (key == 27)
	{
		m_Paused = !m_Paused;
		return;
	}
	if (m_Paused)
	{
		if (key == 't')
		{
			Reset();
		}
		else if (key == 'n')
		{
			StartLevel();
		}
		return;
	}
	if (m_Choice)
	{
		if (key == '1' || key == '2')
		{
			m_ReportedEvidence = key == '1';
			m_Organization += m_ReportedEvidence ? 3 + m_Skills[3] : -1;
			Reward(m_ReportedEvidence ? 100 : 120);
			m_Finished = true;
			m_Choice = false;
			m_Quest = 3;
			m_Message = m_ReportedEvidence ? "Handler: Good. You never saw that police serial number." : "Handler: Just a pistol? Fine. Keep the receipt. (Evidence retained.)";
		}
		return;
	}
	if (!m_Dialogue.empty())
	{
		if (key == 'e' || key == 13)
		{
			m_Dialogue.clear();
		}
		return;
	}
	if (key == 9)
	{
		m_Journal = !m_Journal;
		return;
	}
	if (m_Journal)
	{
		if (key >= '1' && key <= '4' && m_Points > 0)
		{
			++m_Skills[key - '1'];
			if (m_FirstLevel)
			{
				++m_SpentPoints;
				if (key == '3')
				{
					m_Player.m_Health += 15;
				}
			}
			--m_Points;
		}
		return;
	}
	if (key == 'e')
	{
		Interact();
	}
	else if (key == 'f')
	{
		Attack(true);
	}
	else if (key == 'r' && m_Ammo < 6 && m_Reserve > 0 && m_Reload <= 0)
	{
		m_Reload = 1.5f / (1 + m_Skills[0] * 0.15f);
	}
	else if (key == 'q' && m_Heals > 0 && m_Player.m_Health < MaxHealth())
	{
		--m_Heals;
		m_Player.m_Health = (std::min)(MaxHealth(), m_Player.m_Health + 45);
	}
	else if (key >= '1' && key <= '3')
	{
		m_Weapon = key == '2' && m_Quest > 0 ? 1 : key == '3' ? 2 : 0;
	}
	else if (key == ' ' && m_DodgeCooldown <= 0)
	{
		m_Dodge = 0.23f;
		m_DodgeCooldown = 1.5f;
	}
}

void TutorialGame::Update(float dt, const GameInput& input)
{
	m_Input = input;
	if (m_Paused || m_Journal || m_Choice || m_Finished || !m_Dialogue.empty())
	{
		return;
	}
	m_Elapsed += dt;
	m_HitMarker = (std::max)(0.0f, m_HitMarker - dt);
	m_Player.m_Moving = 0;
	m_Player.m_HitFlash = (std::max)(0.0f, m_Player.m_HitFlash - dt);
	for (Character& actor : m_Enemies)
	{
		actor.m_Moving = 0;
		actor.m_HitFlash = (std::max)(0.0f, actor.m_HitFlash - dt);
	}
	for (Character& actor : m_Residents)
	{
		actor.m_Moving = 0;
	}
	for (CombatEffect& effect : m_Effects)
	{
		effect.m_Age += dt;
	}
	m_Effects.erase(std::remove_if(m_Effects.begin(), m_Effects.end(), [](const CombatEffect& effect)
	{
		return effect.m_Age >= effect.m_Lifetime;
	}), m_Effects.end());
	m_Player.m_Cooldown = (std::max)(0.0f, m_Player.m_Cooldown - dt);
	m_Dodge = (std::max)(0.0f, m_Dodge - dt);
	m_DodgeCooldown = (std::max)(0.0f, m_DodgeCooldown - dt);
	m_Noise = (std::max)(0.0f, m_Noise - dt);
	m_TraceTime = (std::max)(0.0f, m_TraceTime - dt);
	if (m_Reload > 0)
	{
		m_Reload -= dt;
		if (m_Reload <= 0)
		{
			int rounds = (std::min)(6 - m_Ammo, m_Reserve);
			m_Ammo += rounds;
			m_Reserve -= rounds;
		}
	}
	float horizontal = float(input.m_Keys['d']) - float(input.m_Keys['a']);
	float vertical = float(input.m_Keys['w']) - float(input.m_Keys['s']);
	Vec2 movement(horizontal + vertical, vertical - horizontal);
	if (Length(movement) > 0)
	{
		movement = Unit(movement);
		float speed = m_Dodge > 0 ? 25.0f : input.m_Aim ? 4.8f : input.m_Run ? 14.0f : 8.4f;
		speed *= m_FirstLevel ? 1 + m_Skills[3] * 0.04f : 1;
		Move(m_Player, Vec2(movement.x * speed * dt, movement.y * speed * dt));
	}
	m_Player.m_Facing = Unit(Difference(input.m_Target, m_Player.m_Position));
	if (!m_FirstLevel && !m_Checkpoint && m_Quest == 1 && (m_Player.m_Position.y > 176 || input.m_Fire || m_Noise > 0))
	{
		SaveCheckpoint();
	}
	if (input.m_Fire)
	{
		Attack(false);
	}
	if (m_FirstLevel)
	{
		UpdateLevel(dt);
		return;
	}
	ProfileLog::Scope tutorialAi("game.tutorial_ai");
	if (!m_Camera && m_Quest > 0 && Length(Difference(m_Player.m_Position, m_CameraActor.m_Position)) < 13 && ClearSight(m_CameraActor.m_Position, m_Player.m_Position))
	{
		if (!m_Checkpoint)
		{
			SaveCheckpoint();
		}
		m_Enemies[0].m_Alert = true;
		m_Message = "Camera spotted you. The patrol is alerted. E at the control box disables surveillance.";
	}
	int alive = 0;
	for (const Character& enemy : m_Enemies)
	{
		alive += enemy.m_Health > 0 ? 1 : 0;
	}
	for (Character& enemy : m_Enemies)
	{
		if (enemy.m_Health <= 0)
		{
			continue;
		}
		if (alive == 1 && enemy.m_Health <= 35)
		{
			enemy.m_Surrender = true;
			m_Message = "Last guard surrenders. Approach and press F to subdue without killing.";
			continue;
		}
		Vec2 delta = Difference(m_Player.m_Position, enemy.m_Position);
		float distance = Length(delta);
		Vec2 facing = Unit(delta);
		bool sight = ClearSight(enemy.m_Position, m_Player.m_Position);
		if (m_Quest > 0 && ((distance < 23 && sight && (distance < 6 || facing.x * enemy.m_Facing.x + facing.y * enemy.m_Facing.y > 0.5f)) || (m_Noise > 0 && distance < 45)))
		{
			if (!m_Checkpoint)
			{
				SaveCheckpoint();
			}
			enemy.m_Alert = true;
		}
		enemy.m_Cooldown -= dt;
		if (enemy.m_Alert)
		{
			enemy.m_Facing = facing;
			if (distance > 12 || !sight)
			{
				Move(enemy, Vec2(facing.x * dt * 4, facing.y * dt * 4));
			}
			if (distance < 27 && sight && enemy.m_Cooldown <= 0)
			{
				enemy.m_Cooldown = 1.6f;
				AddEffect(EffectKind::Shot, enemy.m_Position, m_Player.m_Position, 0.18f);
				if (m_Dodge <= 0)
				{
					m_Player.m_Health -= (std::max)(4, 9 - m_Skills[1]);
					m_Player.m_HitFlash = 0.3f;
					AddEffect(EffectKind::Hit, m_Player.m_Position, m_Player.m_Position, 0.4f);
				}
			}
		}
		else if (&enemy == &m_Enemies[0])
		{
			Vec2 destination(enemy.m_Home.x + std::sin(m_Elapsed * 0.25f) * 7, enemy.m_Home.y);
			Vec2 step = Unit(Difference(destination, enemy.m_Position));
			enemy.m_Facing = step;
			Move(enemy, Vec2(step.x * dt * 2, step.y * dt * 2));
		}
	}
	for (int i = 0; i < static_cast<int>(m_Residents.size()); ++i)
	{
		Character& resident = m_Residents[i];
		Vec2 away = Difference(resident.m_Position, m_Player.m_Position);
		float distance = Length(away);
		bool scared = distance < 16 && (m_Weapon == 1 || m_Noise > 0);
		resident.m_Alert = scared;
		if (scared && m_Noise > 0 && !resident.m_Reported)
		{
			resident.m_Reported = true;
			++m_CorporateAlert;
			--m_ResidentsRep;
		}
		Vec2 goal = resident.m_Home;
		if (i >= 8)
		{
			goal.x += std::sin(m_Elapsed * 0.4f + i) * 3;
		}
		Vec2 delta = scared ? Unit(away) : Difference(goal, resident.m_Position);
		if (Length(delta) > 0.3f)
		{
			delta = Unit(delta);
			Move(resident, Vec2(delta.x * dt * (scared ? 5 : 1.5f), delta.y * dt * (scared ? 5 : 1.5f)));
		}
	}
	if (m_Player.m_Health <= 0)
	{
		Respawn();
	}
}

std::string TutorialGame::Objective() const
{
	if (m_FirstLevel)
	{
		return m_Xp >= 300 && m_SpentPoints > 0 ? "LEVEL 1 / Growth goal complete. Keep hunting freely." : "LEVEL 1 / Earn 300 XP and spend a stat point in Tab.";
	}
	return m_Quest == 0 ? "01 / Speak to the mechanic at the garage" : m_Quest == 1 ? "02 / Recover the black bag at the pump house" : m_Quest == 2 ? "03 / Decide what to do with the police evidence" : "TUTORIAL COMPLETE";
}

Vec2 TutorialGame::Target() const
{
	if (m_FirstLevel)
	{
		Vec2 target(16, 16);
		float nearest = 10000;
		for (const Character& enemy : m_Enemies)
		{
			float distance = Length(Difference(enemy.m_Position, m_Player.m_Position));
			if (enemy.m_Health > 0 && distance < nearest)
			{
				target = enemy.m_Position;
				nearest = distance;
			}
		}
		return target;
	}
	return m_Quest == 0 ? m_Residents[0].m_Position : m_BagActor.m_Position;
}

void TutorialGame::AddEffect(EffectKind kind, Vec2 start, Vec2 end, float lifetime)
{
	if (m_Effects.size() >= 128)
	{
		m_Effects.erase(m_Effects.begin());
	}
	CombatEffect effect;
	effect.m_Kind = kind;
	effect.m_Position = start;
	effect.m_End = end;
	effect.m_Lifetime = lifetime;
	m_Effects.push_back(effect);
}
