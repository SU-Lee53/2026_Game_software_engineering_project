#include "stdafx.h"
#include "TutorialGame.h"
#include "ProfileLog.h"
#include "WorldAssets.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace
{
	constexpr WeaponInfo Weapons[WeaponCount] = {
		// Name, magazine, reserve, damage, range, cooldown, reload, hip width, aim width, spread, falloff.
		{ "맨손", 0, 0, 24, 3.5f, 0.65f, 0, 0, 0, 0, 0 },
		{ "권총", 6, 24, 28, 36, 0.42f, 1.5f, 0.9f, 1.3f, 0, 0 },
		{ "야구방망이", 0, 0, 32, 3.5f, 0.65f, 0, 0, 0, 0, 0 },
		{ "SMG", 24, 72, 13, 29, 0.105f, 1.7f, 0.7f, 1.05f, 0, 0 },
		{ "AR", 30, 90, 21, 52, 0.17f, 2.1f, 0.65f, 1.2f, 0, 0 },
		{ "샷건", 5, 20, 75, 21, 0.8f, 2.4f, 0.75f, 0.95f, 0.16f, 0.65f }
	};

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

const WeaponInfo& GetWeaponInfo(Weapon weapon)
{
	return Weapons[static_cast<int>(weapon)];
}

bool IsFirearm(Weapon weapon)
{
	return GetWeaponInfo(weapon).m_MagazineSize > 0;
}

bool TutorialGame::ModalOpen() const
{
	return m_Paused || m_Journal || m_Choice || m_Finished || !m_Dialogue.empty();
}

namespace
{
	constexpr std::chrono::milliseconds HealHoldTime(1200);
}

void TutorialGame::BeginHealing()
{
	if (!IsHealing() && m_Heals > 0 && m_Player.m_Health > 0 && m_Player.m_Health < MaxHealth())
	{
		m_HealDeadline = std::chrono::steady_clock::now() + HealHoldTime;
	}
}

float TutorialGame::HealingProgress() const
{
	if (!IsHealing())
	{
		return 0;
	}
	const auto remaining = m_HealDeadline - std::chrono::steady_clock::now();
	return 1.0f - (std::max)(0.0f, std::chrono::duration<float>(remaining) / HealHoldTime);
}

void TutorialGame::UpdateHealing(bool released)
{
	if (!IsHealing())
	{
		return;
	}
	if (ModalOpen() || WeaponWheelOpen() || m_Player.m_Health <= 0 || m_Player.m_Health >= MaxHealth() || m_Heals <= 0)
	{
		CancelHealing();
		return;
	}
	const bool fullTreatment = std::chrono::steady_clock::now() >= m_HealDeadline;
	if (!released && !fullTreatment)
	{
		return;
	}

	CancelHealing();
	const int restored = (std::min)(fullTreatment ? 65 : 45, MaxHealth() - m_Player.m_Health);
	m_Player.m_Health += restored;
	--m_Heals;
	ShowNotice(std::string(fullTreatment ? "집중 치료 완료" : "빠른 치료 완료") + " · 체력 +" + std::to_string(restored));
}

bool TutorialGame::OpenWeaponWheel()
{
	if (ModalOpen() || m_WeaponWheelOpen)
	{
		return false;
	}
	CancelHealing();
	m_WeaponWheelOpen = true;
	m_WeaponWheelSelection = m_Weapon;
	return true;
}

void TutorialGame::PointWeaponWheel(float x, float y, float viewportSize)
{
	const float deadZone = viewportSize * WeaponWheelOuterScale * WeaponWheelInnerRatio;
	if (x * x + y * y < deadZone * deadZone)
	{
		m_WeaponWheelSelection = m_Weapon;
		return;
	}
	const float angle = std::atan2(x, -y);
	const int slot = static_cast<int>(std::round(angle / WeaponSlotAngle));
	m_WeaponWheelSelection = static_cast<Weapon>((slot + WeaponCount) % WeaponCount);
}

void TutorialGame::CloseWeaponWheel(bool equip)
{
	if (m_WeaponWheelOpen && equip)
	{
		EquipWeapon(m_WeaponWheelSelection);
	}
	m_WeaponWheelOpen = false;
}

void TutorialGame::EquipPreviousWeapon()
{
	EquipWeapon(m_PreviousWeapon);
}

bool TutorialGame::EquipWeapon(Weapon weapon)
{
	if (!AmmoFor(weapon).m_Owned)
	{
		return false;
	}
	if (m_Weapon != weapon)
	{
		m_Reload = 0;
		m_PreviousWeapon = m_Weapon;
		m_Weapon = weapon;
	}
	return true;
}

void TutorialGame::ShowNotice(std::string message)
{
	m_Message = std::move(message);
}

void TutorialGame::SelectWeaponShortcut(unsigned char key)
{
	if (!EquipWeapon(static_cast<Weapon>(key - '1')))
	{
		ShowNotice("아직 획득하지 않은 무기입니다. 정비공에게 부탁하거나 가방을 회수하세요.");
	}
}

void TutorialGame::GrantFirearms(int pistolReserve)
{
	for (int i = 0; i < WeaponCount; ++i)
	{
		const Weapon weapon = static_cast<Weapon>(i);
		const WeaponInfo& info = GetWeaponInfo(weapon);
		if (IsFirearm(weapon) && !m_Weapons[i].m_Owned)
		{
			m_Weapons[i] = { true, info.m_MagazineSize, weapon == Weapon::Pistol ? pistolReserve : info.m_StartingReserve };
		}
	}
}

void TutorialGame::AddReserveAmmo(Weapon weapon, int rounds)
{
	WeaponAmmo& ammo = m_Weapons[static_cast<int>(weapon)];
	ammo.m_Reserve += (std::min)(rounds, (std::max)(0, 999 - ammo.m_Reserve));
}

void TutorialGame::BeginReload()
{
	const WeaponAmmo& ammo = AmmoFor(m_Weapon);
	const WeaponInfo& info = GetWeaponInfo(m_Weapon);
	if (ammo.m_Loaded < info.m_MagazineSize && ammo.m_Reserve > 0 && m_Reload <= 0)
	{
		m_Reload = info.m_ReloadTime / (1 + m_Skills[0] * 0.15f);
	}
}

void TutorialGame::UpdateReload(float dt)
{
	if (m_Reload <= 0)
	{
		return;
	}
	m_Reload -= dt;
	if (m_Reload <= 0)
	{
		WeaponAmmo& ammo = m_Weapons[static_cast<int>(m_Weapon)];
		int rounds = (std::min)(GetWeaponInfo(m_Weapon).m_MagazineSize - ammo.m_Loaded, ammo.m_Reserve);
		ammo.m_Loaded += rounds;
		ammo.m_Reserve -= rounds;
		m_Reload = 0;
	}
}

bool TutorialGame::BeginAttack(Weapon weapon)
{
	if (IsHealing() || m_Player.m_Cooldown > 0 || m_Reload > 0)
	{
		return false;
	}
	if (IsFirearm(weapon))
	{
		WeaponAmmo& ammo = m_Weapons[static_cast<int>(weapon)];
		if (ammo.m_Loaded == 0)
		{
			ShowNotice(ammo.m_Reserve > 0 ? "탄창이 비었습니다. R: 재장전." : "탄약이 없습니다. Tab 또는 1~6: 무기 변경.");
			return false;
		}
		--ammo.m_Loaded;
		if (m_PlayShotSound) m_PlayShotSound(weapon);
		m_Noise = 3;
		m_TraceTime = 0.12f;
	}
	m_Player.m_Cooldown = GetWeaponInfo(weapon).m_Cooldown;
	return true;
}

TutorialGame::AttackResult TutorialGame::ResolveAttack(Weapon weapon, Vec2 direction, bool aiming, bool story)
{
	AttackResult result;
	const WeaponInfo& info = GetWeaponInfo(weapon);
	const bool firearm = IsFirearm(weapon);
	const bool scatter = weapon == Weapon::Shotgun;
	const int pelletCount = scatter ? 7 : 1;
	const Vec2 origin = m_Player.m_Position;
	for (int pellet = 0; pellet < pelletCount; ++pellet)
	{
		const float offset = scatter ? (pellet - 3) / 3.0f * info.m_Spread * (aiming ? 0.63f : 1.0f) : 0;
		const Vec2 ray = Unit(Vec2(direction.x - offset * direction.y, direction.y + offset * direction.x));
		auto point = [&](float distance) { return Vec2(origin.x + ray.x * distance, origin.y + ray.y * distance); };
		float nearest = info.m_Range;
		// The segment query also catches cover thinner than a simulation step.
		const bool blocked = !ClearSight(origin, point(nearest));
		if (blocked)
		{
			float clear = 0;
			for (int step = 0; step < 10; ++step)
			{
				const float middle = (clear + nearest) * 0.5f;
				if (ClearSight(origin, point(middle))) clear = middle;
				else nearest = middle;
			}
			nearest = clear;
		}
		int hit = -1;
		bool guard = true;
		for (int group = 0; group < (story ? 2 : 1); ++group)
		{
			const auto& people = group == 0 ? m_Enemies : m_Residents;
			for (int i = 0; i < static_cast<int>(people.size()); ++i)
			{
				const Character& person = people[i];
				if (person.m_Health <= 0 || !person.m_Visible) continue;
				const Vec2 delta = Difference(person.m_Position, origin);
				const float along = delta.x * ray.x + delta.y * ray.y;
				const float across = std::abs(delta.x * ray.y - delta.y * ray.x);
				const float reach = firearm ? along : Length(delta);
				const float width = scatter ? 0.58f : aiming ? info.m_AimWidth : info.m_HipWidth;
				if (reach >= nearest || ((firearm || story) && along <= 0) || (firearm && across >= width)) continue;
				if (!ClearSight(origin, person.m_Position)) continue;
				nearest = reach;
				hit = i;
				guard = group == 0;
			}
		}
		const Vec2 camera = Difference(m_CameraActor.m_Position, origin);
		const float cameraAlong = camera.x * ray.x + camera.y * ray.y;
		if (firearm && m_Camera == 0 && cameraAlong > 0 && cameraAlong < nearest &&
			std::abs(camera.x * ray.y - camera.y * ray.x) < (scatter ? 0.6f : 2.0f))
		{
			nearest = cameraAlong;
			result.m_HitCamera = true;
			hit = -1;
		}
		const Vec2 end = point(nearest);
		const bool center = pellet == pelletCount / 2;
		if (center) m_TraceEnd = end;
		const EffectKind trace = scatter ? (center ? EffectKind::ScatterBlast : EffectKind::Pellet) :
			(firearm ? EffectKind::Shot : EffectKind::Swing);
		AddEffect(trace, origin, end, firearm ? 0.18f : 0.28f);
		if (firearm && hit < 0 && nearest < info.m_Range)
		{
			AddEffect(EffectKind::Impact, end, end, scatter ? 0.23f : 0.4f);
		}
		if (hit < 0) continue;
		const float damage = float(AttackDamage(weapon, nearest) + (story ? 0 : DamageBonus())) / pelletCount;
		auto previous = std::find_if(result.m_Hits.begin(), result.m_Hits.end(), [&](const AttackHit& target)
		{
			return target.m_Index == hit && target.m_Guard == guard;
		});
		if (previous == result.m_Hits.end()) result.m_Hits.push_back({ hit, guard, damage });
		else previous->m_Damage += damage;
	}
	return result;
}

int TutorialGame::AttackDamage(Weapon weapon, float distance) const
{
	const WeaponInfo& info = GetWeaponInfo(weapon);
	const float falloff = info.m_DamageFalloff * (std::min)(1.0f, distance / info.m_Range);
	return static_cast<int>(info.m_Damage * (1 - falloff)) + (IsFirearm(weapon) ? m_Skills[0] * 4 : m_Skills[1] * 5);
}

TutorialGame::TutorialGame()
{
	Reset();
}

void TutorialGame::Reset()
{
	CancelHealing();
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
	m_Quest = m_Medicine = m_Camera = 0;
	m_Weapon = Weapon::Unarmed;
	m_PreviousWeapon = m_Weapon;
	m_Weapons = {};
	m_Weapons[static_cast<int>(Weapon::Unarmed)].m_Owned = true;
	m_Weapons[static_cast<int>(Weapon::Bat)].m_Owned = true;
	CloseWeaponWheel(false);
	m_Heals = 1;
	m_Xp = m_Points = m_Organization = m_ResidentsRep = m_CorporateAlert = m_Defeated = 0;
	m_Level = 1;
	m_Skills[0] = m_Skills[1] = m_Skills[3] = 0;
	m_Skills[2] = 1;
	m_Paused = m_Journal = m_Choice = m_Finished = m_ReportedEvidence = m_Checkpoint = false;
	m_Reload = m_Dodge = m_DodgeCooldown = m_Noise = m_Elapsed = m_TraceTime = 0;
	m_Dialogue.clear();
	m_Message = "WASD로 이동합니다. 금색 표식을 따라 정비소로 가세요.";
}

void TutorialGame::RebuildObstacleIndex()
{
	ProfileLog::Scope profile("collision.index_build");
	for (Obstacle& obstacle : m_Obstacles)
	{
		if (obstacle.m_Style < 2 && obstacle.m_Height >= 4 && obstacle.m_ArtScale <= 0)
		{
			const auto* binding = WorldAssets::Definition(obstacle);
			if (binding)
			{
				obstacle.m_ArtScale = WorldAssets::FitScale(obstacle);
				obstacle.m_Size = Vec2(binding->m_Width * obstacle.m_ArtScale, binding->m_Depth * obstacle.m_ArtScale);
				obstacle.m_Height = binding->m_Height * obstacle.m_ArtScale;
			}
		}
	}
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
	if (point.x < 3 + radius || point.x > MapWidth() - 3 - radius || point.y < 3 + radius || point.y > MapHeight() - 3 - radius)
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
	if (start.x < 3 || start.x > MapWidth() - 3 || start.y < 3 || start.y > MapHeight() - 3 ||
		end.x < 3 || end.x > MapWidth() - 3 || end.y < 3 || end.y > MapHeight() - 3)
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
		return "E: 전리품 줍기   J: 능력치 (1~4)   Q: 구급약";
	}
	if (Length(Difference(m_Player.m_Position, m_CameraActor.m_Position)) < 5 && !m_Camera)
	{
		return "E: 카메라 제어함 조사 (수사 1) / 총으로 파괴 가능";
	}
	if (m_Quest == 1 && Length(Difference(m_Player.m_Position, m_BagActor.m_Position)) < 4)
	{
		return "E: 검은 가방 회수";
	}
	int resident = NearestResident();
	return resident >= 0 ? std::string("E: 대화 — ") + m_Residents[resident].m_Name : "";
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
		m_Dialogue = "카메라를 껐습니다. 마지막 기록에는 허수아비가 도주범으로 등록돼 있습니다.";
		return;
	}
	if (m_Quest == 1 && Length(Difference(m_Player.m_Position, m_BagActor.m_Position)) < 4)
	{
		m_Quest = 2;
		AddReserveAmmo(Weapon::Pistol, 12);
		m_Choice = true;
		m_Message = "가방에서 탄약과 경찰 증거 드라이브를 찾았습니다. 1 또는 2를 선택하세요.";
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
			GrantFirearms(GetWeaponInfo(Weapon::Pistol).m_StartingReserve);
			Reward(20);
			m_Dialogue = "펌프장에 있는 검은 가방을 가져와. 무기는 Tab을 누른 채 고르거나 1~6으로 꺼내. 여기선 넣어 두고.";
			m_Message = "큰길에는 카메라가 있습니다. 서쪽 골목에는 주민이 있고 눈에 띄지 않게 접근할 수 있습니다. E: 상호작용.";
		}
		else
		{
			m_Dialogue = "펌프장은 카메라를 지나 북동쪽이야. 가방은 남쪽 담장 밖에 있어.";
		}
	}
	else if (resident == 1)
	{
		if (m_Medicine == 0)
		{
			m_Medicine = 1;
			m_Dialogue = "이 약을 저수지에 있는 어부에게 전해 주세요. 일지(J)에서 확인할 수 있어요.";
		}
		else
		{
			m_Dialogue = m_Medicine == 2 ? "고마워요. 그래도 배달은 아직 되는군요." : "어부는 마을회관 북서쪽 낚시터에서 기다리고 있어요.";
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
			m_Dialogue = "약을 받았으니 구급약 두 개 챙겨 가요. 저수지 동쪽 둑을 따라가면 경비 뒤로 돌아갈 수 있어요.";
		}
		else
		{
			m_Dialogue = "둑길로 가면 펌프장 뒤편이 나와요. 카메라 서쪽으로 돌아 동쪽으로 가세요.";
		}
	}
	else if (resident == 3)
	{
		m_Dialogue = "저 카메라는 매일 주민을 감시해요. 제어함에서 E를 누르면 조용히 끌 수 있어요. 총을 쏘면 들켜요.";
	}
	else
	{
		const char* lines[] = { "검은 승합차가 펌프장 쪽으로 갔어요. 당연히 번호판은 없었고요.", "서쪽 골목으로 가면 회사 감시를 피할 수 있어요.", "시에서는 빈집을 투자 기회라고 부르더군요.", "저수지에 경비가 셋 있어요. 낚시하러 온 사람들 같진 않던데요." };
		m_Dialogue = lines[(resident - 4) % 4];
	}
}

void TutorialGame::Attack(bool nonlethal)
{
	ProfileLog::Scope profile("game.attack");
	const Weapon weapon = nonlethal ? Weapon::Unarmed : m_Weapon;
	if (!BeginAttack(weapon))
	{
		return;
	}
	const Vec2 direction = Unit(Difference(m_Input.m_Target, m_Player.m_Position));
	const AttackResult result = ResolveAttack(weapon, direction, m_Input.m_Aim, false);
	if (result.m_HitCamera)
	{
		m_Camera = 2;
		m_CorporateAlert += 2;
		Reward(25);
		m_Message = "카메라가 파괴됐습니다. 기업 경계도 +2. 주변 경비가 총성을 들었습니다.";
	}
	for (const AttackHit& hit : result.m_Hits)
	{
		Character& enemy = m_Enemies[hit.m_Index];
		bool surrendered = enemy.m_Surrender;
		enemy.m_HitFlash = 0.2f;
		m_HitMarker = 0.2f;
		AddEffect(EffectKind::Hit, enemy.m_Position, enemy.m_Position, 0.4f);
		enemy.m_Health -= nonlethal && surrendered ? 100 + DamageBonus() : static_cast<int>(std::round(hit.m_Damage));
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
			m_Message = nonlethal ? "경비를 제압했습니다. 비살상 보상을 받았습니다." : "경비가 쓰러졌습니다.";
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
	m_SavedWeapon = m_Weapon;
	m_SavedPreviousWeapon = m_PreviousWeapon;
	m_SavedWeapons = m_Weapons;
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
	m_Message = "체크포인트 저장. 왼쪽 클릭: 공격, 오른쪽 클릭: 정밀 조준, R: 재장전, F: 제압, Q: 치료.";
}

void TutorialGame::Respawn()
{
	CancelHealing();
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
		m_Message = "야영지로 돌아왔습니다. 경험치와 획득한 물품은 유지됩니다.";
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
	m_Weapon = m_SavedWeapon;
	m_PreviousWeapon = m_SavedPreviousWeapon;
	m_Weapons = m_SavedWeapons;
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
	m_Message = "체크포인트에서 다시 시작합니다. 엄폐하거나 저수지 둑으로 접근하세요.";
}

void TutorialGame::Press(unsigned char key)
{
	if (m_WeaponWheelOpen)
	{
		return;
	}
	if (key == ' ' && IsHealing())
	{
		UpdateHealing();
		CancelHealing();
	}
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
		CancelHealing();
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
			m_Message = m_ReportedEvidence ? "연락책: 좋아. 그 경찰 일련번호는 못 본 거야." : "연락책: 권총뿐이라고? 좋아. 영수증은 네가 갖고 있어. (증거 보관)";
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
	if (key == 'j')
	{
		CancelHealing();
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
	else if (key == 'r')
	{
		BeginReload();
	}
	else if (key == 'q')
	{
		BeginHealing();
	}
	else if (key >= '1' && key < '1' + WeaponCount)
	{
		SelectWeaponShortcut(key);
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
	UpdateHealing();
	if (ModalOpen() || m_WeaponWheelOpen)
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
	UpdateReload(dt);
	float horizontal = float(input.m_Keys['d']) - float(input.m_Keys['a']);
	float vertical = float(input.m_Keys['w']) - float(input.m_Keys['s']);
	Vec2 movement(horizontal + vertical, vertical - horizontal);
	if (Length(movement) > 0)
	{
		movement = Unit(movement);
		float speed = m_Dodge > 0 ? 25.0f : input.m_Aim ? 4.8f : (input.m_Run && !IsHealing()) ? 14.0f : 8.4f;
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
		m_Message = "카메라에 발각돼 순찰대가 경계합니다. 제어함에서 E를 눌러 감시를 끌 수 있습니다.";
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
			m_Message = "마지막 경비가 항복했습니다. 가까이서 F를 눌러 비살상 제압하세요.";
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
		bool scared = distance < 16 && (IsFirearm(m_Weapon) || m_Noise > 0);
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
		return m_Xp >= 300 && m_SpentPoints > 0 ? "레벨 1 / 성장 목표 달성. 자유롭게 사냥을 계속할 수 있습니다." : "레벨 1 / 경험치 300을 얻고 J에서 능력치 포인트를 사용하세요.";
	}
	return m_Quest == 0 ? "01 / 정비소의 정비공과 대화" : m_Quest == 1 ? "02 / 펌프장의 검은 가방 회수" : m_Quest == 2 ? "03 / 경찰 증거 처리 방법 결정" : "튜토리얼 완료";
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
