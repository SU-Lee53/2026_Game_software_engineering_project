#pragma once

#include "TutorialGame.h"
#include "StoryWorld.h"
#include "ResourceBindings.h"
#include "CityLayout.h"
#include <algorithm>
#include <cmath>

// Asset metadata shared by rendering, collision and NPC arrival positions.
namespace WorldAssets
{
	static inline const char* ModelName(const Obstacle& obstacle)
	{
		if (obstacle.m_Name == "FIELD QUARTERS")
		{
			return "G_FieldQuarters";
		}
		if (!obstacle.m_ResourceModel.empty())
		{
			return obstacle.m_ResourceModel.c_str();
		}
		int district = obstacle.m_ArtDistrict >= 0 ? obstacle.m_ArtDistrict : CityLayout::DistrictAt(obstacle.m_Position);
		if (district < 0) district = 0;
		for (const auto& binding : DistrictResources::Buildings)
		{
			if (binding.m_District == district && obstacle.m_Name == binding.m_Label)
			{
				return binding.m_Model;
			}
		}
		// The original story map predates exact-label district assets.
		if (district == 0)
		{
			if (obstacle.m_Name == "GARAGE" || obstacle.m_Name == "WORKSHOP")
			{
				return "V_Sinhang_Workshop";
			}
			if (obstacle.m_Name == "STORE")
			{
				return "V_Sinhang_Grocery";
			}
			if (obstacle.m_Name == "VILLAGE HALL")
			{
				return "V_Sinhang_CommunityHall";
			}
			if (obstacle.m_Name == "PUMP HOUSE")
			{
				return "V_Sinhang_WaterOffice";
			}
			if (obstacle.m_Name == "FISHING POST")
			{
				return "V_Sinhang_WaterOffice";
			}
			if (obstacle.m_Name == "CAFE")
			{
				return "V_Market_Cafe";
			}
			if (obstacle.m_Name == "WAREHOUSE")
			{
				return "V_Ironworks_ToolDepot";
			}
		}
		const char* defaults[] = { "V_Sinhang_RowHouse", "V_Ironworks_WorkersHousing", "V_Market_Apartments",
			"V_Harbor_DockHousing", "V_Highland_FamilyHomes" };
		return defaults[district];
	}

	static inline const DistrictResources::Building* Definition(const Obstacle& obstacle)
	{
		std::string name = ModelName(obstacle);
		for (const auto& binding : DistrictResources::Buildings)
		{
			if (name == binding.m_Model)
			{
				return &binding;
			}
		}
		for (const auto& binding : DistrictResources::CityModels)
		{
			if (name == binding.m_Model)
			{
				return &binding;
			}
		}
		return nullptr;
	}

	static inline float FitScale(const Obstacle& obstacle)
	{
		if (obstacle.m_ArtScale > 0)
		{
			return obstacle.m_ArtScale;
		}
		const auto* binding = Definition(obstacle);
		return binding ? (std::min)(1.65f, (std::min)(obstacle.m_Size.x / binding->m_Width, obstacle.m_Size.y / binding->m_Depth)) : 1;
	}
}
