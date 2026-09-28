#include "stdafx.h"
#include "TutorialGame.h"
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
	const char* names[] = { "Mechanic", "Shopkeeper", "Fisherman", "Village representative", "Resident", "Courier", "Worker", "Walker", "Smoker", "Customer", "Angler", "Farmer" };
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
		enemy.m_Name = "Security";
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
