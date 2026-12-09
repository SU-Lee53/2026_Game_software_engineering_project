#include "stdafx.h"
#include "StoryGame.h"
#include <algorithm>
#include <cmath>

namespace
{
	// Calibrate the compressed city by treating the existing walk as 5 km/h.
	constexpr float CruiseSpeed = StoryWorld::WalkSpeed * (40.0f / 5.0f);
	constexpr float Acceleration = CruiseSpeed / 4.0f;
	constexpr float Brake = CruiseSpeed / 1.6f;
	constexpr float RollOff = CruiseSpeed / 6.0f;
	constexpr float AxleOffset = 0.98f;
	constexpr float BodyRadius = 0.66f;
	constexpr float PedestrianRadius = 0.65f;
	constexpr float Pi = 3.14159265f;
}

bool StoryGame::ScooterFits(Vec2 center, float heading) const
{
	const float dx = std::cos(heading);
	const float dy = std::sin(heading);
	// Overlapping circles cover the length of the body, including during a turn.
	for (float axle : { -AxleOffset, 0.0f, AxleOffset })
	{
		if (IsBlocked(Vec2(center.x + axle * dx, center.y + axle * dy), BodyRadius)) return false;
	}
	return true;
}

void StoryGame::ParkScooterNearPlayer()
{
	m_Scooter = ScooterState();
	const Vec2 player = m_Player.m_Position;
	for (float radius : { 2.4f, 3.4f, 4.4f, 6.0f, 0.0f })
	{
		for (int i = 0; i < 16; ++i)
		{
			const float angle = i * Pi / 8;
			const Vec2 spot(player.x + std::cos(angle) * radius, player.y + std::sin(angle) * radius);
			if (ScooterFits(spot, angle) && ClearSight(player, spot))
			{
				m_Scooter.m_Position = spot;
				m_Scooter.m_Heading = angle;
				return;
			}
		}
	}
	// The open lane beside the initial spawn also serves legacy saves in tight spaces.
	m_Scooter.m_Position = Vec2(198.4f, 30);
}

bool StoryGame::NearScooter() const
{
	const Vec2 bike = m_Scooter.m_Position;
	return std::hypot(m_Player.m_Position.x - bike.x, m_Player.m_Position.y - bike.y) <= 3.5f &&
		ClearSight(m_Player.m_Position, bike);
}

void StoryGame::ToggleScooter()
{
	if (m_Scooter.m_Ridden)
	{
		m_Scooter.m_Parking = true;
		if (m_Scooter.m_Speed < 0.01f) DismountScooter();
		return;
	}
	if (!NearScooter())
	{
		ShowNotice("스쿠터 옆에서 V를 눌러 탑승하세요. 지도에 주차 위치가 표시됩니다.");
		return;
	}
	m_Scooter.m_Ridden = true;
	m_Player.m_Position = m_Scooter.m_Position;
	m_Player.m_Facing = Vec2(std::cos(m_Scooter.m_Heading), std::sin(m_Scooter.m_Heading));
	m_Dodge = m_ChainWindow = m_BurstTime = m_Reload = 0;
}

void StoryGame::DismountScooter()
{
	const Vec2 bike = m_Scooter.m_Position;
	m_Scooter.m_Speed = 0;
	m_Scooter.m_Parking = false;
	m_Scooter.m_LeanDegrees = 0;
	m_Scooter.m_ImpactTime = 0;
	for (float offset : { Pi * 0.5f, -Pi * 0.5f, Pi, 0.0f })
	{
		const float angle = m_Scooter.m_Heading + offset;
		const float reach = std::abs(offset) == Pi * 0.5f ? 1.35f : 2.4f;
		const Vec2 spot(bike.x + std::cos(angle) * reach, bike.y + std::sin(angle) * reach);
		if (!IsBlocked(spot) && ClearSight(bike, spot))
		{
			m_Player.m_Position = spot;
			m_Player.m_Moving = 0;
			m_Scooter.m_Ridden = false;
			return;
		}
	}
	ShowNotice("내릴 공간이 없습니다. 조금 더 넓은 곳에 세우세요.");
}

void StoryWorld::ResolveScooterContacts(Vec2 center, Vec2 forward, float speedFraction, std::vector<ScooterImpact>& impacts)
{
	impacts.clear();
	constexpr float reach = BodyRadius + PedestrianRadius;
	for (StoryNpc& npc : m_Npcs)
	{
		const float dx = npc.m_Position.x - center.x;
		const float dy = npc.m_Position.y - center.y;
		// Keep a contact latched beyond the initial shove so it cannot deal damage twice.
		if (npc.m_InScooterContact)
		{
			if (dx * dx + dy * dy <= 25.0f) continue;
			npc.m_InScooterContact = false;
		}
		if (speedFraction <= 0 || npc.m_Departed || npc.m_Detained || npc.m_Health <= 0 ||
			std::abs(dx) > AxleOffset + reach || std::abs(dy) > AxleOffset + reach) continue;

		const float along = dx * forward.x + dy * forward.y;
		const float side = dy * forward.x - dx * forward.y;
		const float beyondAxle = (std::max)(0.0f, std::abs(along) - AxleOffset);
		if (beyondAxle * beyondAxle + side * side > reach * reach || !m_Sight(center, npc.m_Position)) continue;

		npc.m_InScooterContact = true;
		const float sign = side < 0 || (side == 0 && npc.m_Id % 2) ? -1.0f : 1.0f;
		const float sideways = sign * (reach - std::abs(side) + 0.15f);
		const float ahead = 1.5f * speedFraction;
		const Vec2 shove(forward.x * ahead - forward.y * sideways, forward.y * ahead + forward.x * sideways);
		const Vec2 contact = npc.m_Position;
		const int steps = static_cast<int>(std::ceil(std::hypot(shove.x, shove.y) / 0.2f));
		for (int i = 1; i <= steps; ++i)
		{
			const float fraction = float(i) / steps;
			const Vec2 spot(contact.x + shove.x * fraction, contact.y + shove.y * fraction);
			if (m_Blocked(spot, PedestrianRadius)) break;
			npc.m_Position = spot;
		}
		// At walking pace the pedestrian steps aside without triggering a crime.
		if (speedFraction < 0.2f) continue;
		const float alignment = 1.0f - 0.5f * std::abs(side) / reach;
		const int damage = static_cast<int>(std::round(130.0f * speedFraction * speedFraction * alignment));
		HitPerson(npc.m_Guard, npc.m_VisualIndex, damage, false, center);
		impacts.push_back({ contact, npc.m_Health <= 0 });
	}
}

void StoryGame::RideScooter(float dt, Vec2 input, bool brake)
{
	m_Scooter.m_ImpactTime = (std::max)(0.0f, m_Scooter.m_ImpactTime - dt);
	const bool throttle = input.x != 0 || input.y != 0;
	const float desired = throttle ? std::atan2(input.y, input.x) : m_Scooter.m_Heading;
	std::vector<ScooterImpact> impacts;
	bool sounded = false;
	float remaining = dt;
	float leanTime = 0;
	// Fixed maximum travel per collision check also covers low frame rates.
	while (remaining > 0.000001f)
	{
		const float step = (std::min)(remaining, 0.45f / CruiseSpeed);
		remaining -= step;
		const float speed = m_Scooter.m_Speed;
		const float angle = std::remainder(desired - m_Scooter.m_Heading, 2 * Pi);
		const float turn = (4.8f - 3.2f * speed / CruiseSpeed) * step;
		const float headingChange = (std::max)(-turn, (std::min)(turn, angle));
		const float heading = m_Scooter.m_Heading + headingChange;
		const bool stopping = brake || m_Scooter.m_Parking;
		const float target = throttle && !stopping ? CruiseSpeed * (std::max)(0.0f, std::cos(angle)) : 0;
		const float rate = target > speed ? Acceleration : stopping || throttle ? Brake : RollOff;
		const float next = speed + (std::max)(-rate * step, (std::min)(rate * step, target - speed));
		const float travel = 0.5f * (speed + next) * step;
		if (travel == 0 && heading == m_Scooter.m_Heading) break;
		const Vec2 facing(std::cos(heading), std::sin(heading));
		const Vec2 position(m_Scooter.m_Position.x + facing.x * travel, m_Scooter.m_Position.y + facing.y * travel);
		if (!ScooterFits(position, heading))
		{
			m_Scooter.m_Speed = 0;
			if (heading != m_Scooter.m_Heading && ScooterFits(m_Scooter.m_Position, heading))
			{
				m_Scooter.m_Heading = std::remainder(heading, 2 * Pi);
				m_Player.m_Facing = facing;
				continue;
			}
			break;
		}
		// Only accepted motion contributes. The signed turn fraction is in [-1, 1].
		const float turnFraction = headingChange / turn;
		leanTime += turnFraction * (travel / CruiseSpeed);
		m_Scooter.m_Position = position;
		m_Scooter.m_Heading = std::remainder(heading, 2 * Pi);
		m_Scooter.m_Speed = next;
		m_Scooter.m_WheelAngle = std::fmod(m_Scooter.m_WheelAngle + travel / (0.25f * ScooterState::ModelScale), 2 * Pi);
		m_Player.m_Position = position;
		m_Player.m_Facing = facing;
		if (travel > 0)
		{
			m_World.ResolveScooterContacts(position, facing, next / CruiseSpeed, impacts);
			for (const ScooterImpact& hit : impacts)
			{
				m_Scooter.m_Speed *= 0.70f;
				m_Scooter.m_ImpactTime = ScooterState::ImpactDuration;
				m_HitMarker = 0.2f;
				if (hit.m_Downed) ++m_Defeated;
				AddEffect(EffectKind::Hit, hit.m_Position, hit.m_Position, 0.32f);
				AddEffect(EffectKind::Dust, hit.m_Position, hit.m_Position, 0.48f);
			}
			if (!sounded && !impacts.empty() && m_PlayScooterImpact)
			{
				m_PlayScooterImpact();
				sounded = true;
			}
		}
	}
	if (dt > 0)
	{
		constexpr float maxLeanDegrees = 18.0f;
		const float targetLean = maxLeanDegrees * (leanTime / dt);
		const float blend = 1.0f - std::exp(-dt / 0.14f);
		m_Scooter.m_LeanDegrees += (targetLean - m_Scooter.m_LeanDegrees) * blend;
	}
	if (m_Scooter.m_Parking && m_Scooter.m_Speed < 0.01f) DismountScooter();
}
