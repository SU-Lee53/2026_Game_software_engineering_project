#include "stdafx.h"
#include "TutorialGame.h"
#include "StoryWorld.h"
#include "CityLayout.h"
#include "KoreanText.h"
#include <algorithm>
#include <cmath>

void TutorialGame::BuildWorld()
{
	m_Player = Character();
	m_Player.m_Position = Vec2(196, 30);
	m_Residents.clear();
	m_Enemies.clear();
	// Styles: 0 concrete, 1 brick, 2 water, 3 tree, 4 rock, 5 lamp, 6 bench.
	m_Obstacles = {
		{ Vec2(224, 52), Vec2(22, 17), 9, 0, "GARAGE" },
		{ Vec2(256, 104), Vec2(20, 17), 10, 1, "STORE" },
		{ Vec2(188, 112), Vec2(25, 18), 12, 1, "VILLAGE HALL" },
		{ Vec2(110, 58), Vec2(20, 17), 10, 0, "VACANT" },
		{ Vec2(110, 108), Vec2(20, 17), 11, 1, "HOUSE" },
		{ Vec2(110, 154), Vec2(20, 14), 9, 0, "HOUSE" },
		{ Vec2(152, 184), Vec2(14, 12), 7, 1, "FISHING POST" },
		{ Vec2(110, 238), Vec2(130, 64), 0, 2, "RESERVOIR" },
		{ Vec2(294, 248), Vec2(26, 16), 11, 0, "PUMP HOUSE" },
		{ Vec2(270, 214), Vec2(7, 3), 2, 0, "" },
		{ Vec2(302, 211), Vec2(7, 3), 2, 0, "" },
		{ Vec2(318, 227), Vec2(3, 9), 2, 0, "" },
		{ Vec2(357, 140), Vec2(3, 280), 3, 0, "" },
		{ Vec2(266, 278), Vec2(180, 4), 6, 4, "" },
		{ Vec2(63, 55), Vec2(19, 15), 9, 1, "CLOSED" },
		{ Vec2(65, 104), Vec2(20, 18), 10, 0, "" },
		{ Vec2(64, 155), Vec2(18, 15), 8, 1, "" },
		{ Vec2(164, 51), Vec2(16, 16), 8, 1, "CAFE" },
		{ Vec2(270, 53), Vec2(21, 17), 9, 0, "WORKSHOP" },
		{ Vec2(317, 55), Vec2(20, 18), 12, 1, "" },
		{ Vec2(314, 106), Vec2(19, 16), 9, 0, "" },
		{ Vec2(275, 151), Vec2(22, 18), 10, 1, "WAREHOUSE" },
		{ Vec2(326, 163), Vec2(18, 14), 8, 0, "" }
	};
	const Vec2 positions[] = {
		{202,54}, {236,98}, {160,202}, {182,88}, {140,74}, {138,134},
		{214,124}, {180,162}, {166,60}, {228,110}, {146,168}, {198,76},
		{90,78}, {86,124}, {90,173}, {150,94}, {180,138}, {218,88},
		{246,76}, {282,90}, {296,130}, {230,143}, {196,166}, {188,193}
	};
	const char* names[] = { "정비공", "상점 주인", "어부", "마을 대표", "주민", "배달원", "노동자", "행인", "흡연자", "손님", "낚시꾼", "농부" };
	for (int i = 0; i < 24; ++i)
	{
		Character actor;
		actor.m_Position = positions[i];
		actor.m_Home = positions[i];
		actor.m_Name = names[i < 12 ? i : 4 + (i % 8)];
		m_Residents.push_back(actor);
	}
	for (int i = 0; i < 3; ++i)
	{
		Character enemy;
		enemy.m_Position = Vec2(264.0f + i * 13, 228.0f + (i % 2) * 5);
		enemy.m_Home = enemy.m_Position;
		enemy.m_Health = 75;
		enemy.m_Name = "경비";
		m_Enemies.push_back(enemy);
	}
	// Deterministic dressing; leave roads and the complete quest corridor unobstructed.
	unsigned int seed = 9137;
	for (int i = 0; i < 420; ++i)
	{
		seed = seed * 1664525u + 1013904223u;
		float x = 12.0f + float(seed % 333);
		seed = seed * 1664525u + 1013904223u;
		float y = 12.0f + float(seed % 254);
		bool road = std::abs(x - 208) < 15 || std::abs(x - 144) < 10 ||
			std::abs(y - 80) < 10 || std::abs(y - 184) < 10 ||
			(x > 178 && y > 172) || (x > 130 && x < 244 && y < 76);
		if (road || IsBlocked(Vec2(x, y), 5))
		{
			continue;
		}
		bool nearActor = false;
		for (const Character& actor : m_Residents)
		{
			float dx = x - actor.m_Home.x;
			float dy = y - actor.m_Home.y;
			nearActor = nearActor || dx * dx + dy * dy < 64;
		}
		if (!nearActor)
		{
			bool tree = i % 4 != 0;
			m_Obstacles.push_back({ Vec2(x, y), tree ? Vec2(1.2f, 1.2f) : Vec2(2.4f, 2), tree ? 6.5f + i % 5 : 1.4f, tree ? 3 : 4, "" });
		}
	}
	for (int i = 0; i < 8; ++i)
	{
		m_Obstacles.push_back({ Vec2(220, 22.0f + i * 22), Vec2(0.7f, 0.7f), 6, 5, "" });
	}
	for (int i = 0; i < 5; ++i)
	{
		m_Obstacles.push_back({ Vec2(84.0f + i * 19, 199), Vec2(3, 1), 1.4f, 6, "" });
	}
	RebuildObstacleIndex();
}

void TutorialGame::BuildRegionWorld()
{
	m_Obstacles.erase(std::remove_if(m_Obstacles.begin(), m_Obstacles.end(), [](const Obstacle& obstacle)
	{
		if (obstacle.m_Position.x == 357 || obstacle.m_Position.y == 278)
		{
			return true;
		}
		if (obstacle.m_Style == 3 || obstacle.m_Style == 4)
		{
			if (CityLayout::OnRoad(obstacle.m_Position)) return true;
			for (const StoryBuilding& building : StoryWorld::VillageBuildings(0))
			{
				if (std::abs(obstacle.m_Position.x - building.m_Position.x) < building.m_Size.x * 0.5f + 8 &&
					std::abs(obstacle.m_Position.y - building.m_Position.y) < building.m_Size.y * 0.5f + 8)
				{
					return true;
				}
			}
		}
		return false;
	}), m_Obstacles.end());
	for (int district = 0; district < StoryWorld::VillageCount; ++district)
	{
		for (const StoryBuilding& building : StoryWorld::VillageBuildings(district))
		{
			Obstacle parcel(building.m_Position, building.m_Size, building.m_Height, building.m_Style, building.m_Name.c_str());
			parcel.m_ResourceModel = building.m_ResourceModel;
			parcel.m_ArtScale = building.m_ArtScale;
			parcel.m_ArtDistrict = building.m_ArtDistrict;
			parcel.m_Yaw = building.m_Yaw;
			m_Obstacles.push_back(parcel);
		}
		m_Obstacles.push_back({ StoryWorld::RelayPosition(district), Vec2(2, 2), 5, 10, "PHONE RELAY [E]" });

	}
	m_Obstacles.push_back({ Vec2(1375, 440), Vec2(50, 880), 0, 2, "SINHANG BAY" });
	for (const CityLayout::Prop& prop : CityLayout::Props)
	{
		Obstacle object(prop.m_Position, prop.m_Size, prop.m_Height, prop.m_Style, "");
		object.m_ResourceModel = prop.m_Model;
		object.m_ArtScale = prop.m_Scale;
		object.m_Yaw = prop.m_Yaw;
		object.m_ArtElevation = prop.m_Z;
		m_Obstacles.push_back(std::move(object));
	}
	for (int route = 0; route < 5; ++route)
	{
		Vec2 point = StoryWorld::RoutePosition(route);
		m_Obstacles.push_back({ Vec2(point.x + 10, point.y + 10), Vec2(2, 2), 4, 11, "ROAD CHECKPOINT [E]" });
	}
	for (int index = 19; index < 24; ++index)
	{
		m_Residents[index].m_Position = StoryWorld::BuildingEntrance(1, 16 + index - 19, 0);
		m_Residents[index].m_Home = m_Residents[index].m_Position;
	}
	for (int village = 1; village < StoryWorld::VillageCount; ++village)
	{
		for (int slot = village == 1 ? 5 : 0; slot < 20; ++slot)
		{
			Character resident;
			resident.m_Position = resident.m_Home = StoryWorld::BuildingEntrance(village, 16 + slot, 0);
			resident.m_Name = KoreanLabel(StoryWorld::VillageName(village)) + " 주민 " + std::to_string(slot + 1);
			m_Residents.push_back(resident);
		}
	}
	RebuildObstacleIndex();
}
