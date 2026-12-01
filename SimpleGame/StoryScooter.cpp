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

void StoryGame::RideScooter(float dt, Vec2 input, bool brake)
{
	const bool throttle = input.x != 0 || input.y != 0;
	const float desired = throttle ? std::atan2(input.y, input.x) : m_Scooter.m_Heading;
	// Fixed maximum travel per collision check also covers low frame rates.
	while (dt > 0.000001f)
	{
		const float step = (std::min)(dt, 0.45f / CruiseSpeed);
		dt -= step;
		const float speed = m_Scooter.m_Speed;
		const float angle = std::remainder(desired - m_Scooter.m_Heading, 2 * Pi);
		const float turn = (4.8f - 3.2f * speed / CruiseSpeed) * step;
		const float heading = m_Scooter.m_Heading + (std::max)(-turn, (std::min)(turn, angle));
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
		m_Scooter.m_Position = position;
		m_Scooter.m_Heading = std::remainder(heading, 2 * Pi);
		m_Scooter.m_Speed = next;
		m_Scooter.m_WheelAngle = std::fmod(m_Scooter.m_WheelAngle + travel / (0.25f * ScooterState::ModelScale), 2 * Pi);
		m_Player.m_Position = position;
		m_Player.m_Facing = facing;
	}
	if (m_Scooter.m_Parking && m_Scooter.m_Speed < 0.01f) DismountScooter();
}
