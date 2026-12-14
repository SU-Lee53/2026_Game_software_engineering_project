#include "stdafx.h"
#include "StoryWorld.h"
#include "WorldAssets.h"
#include "CityLayout.h"
#include "KoreanText.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace
{
	float Distance(Vec2 first, Vec2 second)
	{
		float x = first.x - second.x;
		float y = first.y - second.y;
		return std::sqrt(x * x + y * y);
	}

	int Limit(int value, int low, int high)
	{
		return (std::max)(low, (std::min)(high, value));
	}

	// Two existing field patrols approach each crossing from opposite ends of the road.
	struct Crossing
	{
		Vec2 m_Center;
		StoryFaction m_Visitor;
	};
	const Crossing* AssignedCrossing(const StoryNpc& npc)
	{
		static const Crossing oldTown = { Vec2(208, 80), StoryFaction::Organization };
		static const Crossing quay = { CityLayout::Landmarks[3].m_Stop, StoryFaction::Smugglers };
		if (!npc.m_Regional || !npc.m_Guard || !npc.m_FieldUnit || (npc.m_DutySlot != 2 && npc.m_DutySlot != 3)) return nullptr;
		if (npc.m_HomeVillage == 0) return &oldTown;
		if (npc.m_HomeVillage == 3) return &quay;
		return nullptr;
	}

	const CityLayout::Duty& AssignedDuty(const StoryNpc& npc)
	{
		int district = Limit(npc.m_HomeVillage, 0, StoryWorld::VillageCount - 1);
		int slot = npc.m_FieldUnit ? Limit(npc.m_DutySlot, 0, 19) : 20 + Limit(npc.m_DutySlot, 0, 3);
		return CityLayout::Duties[district * 24 + slot];
	}
}

const std::vector<const CityLayout::Prop*>& StoryWorld::BusStops()
{
	static const std::vector<const CityLayout::Prop*> stops = []()
	{
		constexpr char busStopPrefix[] = "C_BusStop_";
		std::vector<const CityLayout::Prop*> result;
		for (const CityLayout::Prop& prop : CityLayout::Props)
		{
			if (std::strncmp(prop.m_Model, busStopPrefix, sizeof(busStopPrefix) - 1) == 0)
			{
				result.push_back(&prop);
			}
		}
		return result;
	}();

	return stops;
}

bool StoryWorld::AtBusStop(Vec2 position, Vec2* site) const
{
	for (const CityLayout::Prop* stop : BusStops())
	{
		Vec2 half(stop->m_Size.x * 0.5f, stop->m_Size.y * 0.5f);
		Vec2 face(
			(std::max)(stop->m_Position.x - half.x, (std::min)(position.x, stop->m_Position.x + half.x)),
			(std::max)(stop->m_Position.y - half.y, (std::min)(position.y, stop->m_Position.y + half.y)));
		float distance = Distance(position, face);
		if (distance > 0 && distance < 4)
		{
			if (site)
			{
				*site = face;
			}
			// The shelter itself blocks sight. End the ray just outside its collision box.
			float offset = (std::min)(0.05f / distance, 1.0f);
			Vec2 approach(face.x + (position.x - face.x) * offset, face.y + (position.y - face.y) * offset);
			if (m_Sight(position, approach))
			{
				return true;
			}
		}
	}
	return false;
}

Vec2 StoryWorld::VillageCenter(int index)
{
	return CityLayout::Centers[Limit(index, 0, VillageCount - 1)];
}

const std::vector<StoryBuilding>& StoryWorld::VillageBuildings(int village)
{
	static const std::array<std::vector<StoryBuilding>, VillageCount> layouts = []()
	{
		std::array<std::vector<StoryBuilding>, VillageCount> result;
		auto append = [&](const CityLayout::Lot& lot)
		{
			StoryBuilding building;
			building.m_Position = lot.m_Position;
			building.m_Size = lot.m_Size;
			building.m_Height = lot.m_Height;
			building.m_Style = lot.m_ArtDistrict == 1 || lot.m_ArtDistrict == 3 ? 0 : 1;
			building.m_Name = lot.m_Name;
			building.m_ResourceModel = lot.m_Model;
			building.m_ArtDistrict = lot.m_ArtDistrict;
			building.m_ArtScale = lot.m_Scale;
			building.m_Yaw = lot.m_Yaw;
			result[lot.m_District].push_back(building);
		};
		for (const CityLayout::Lot& lot : CityLayout::LegacyLots)
		{
			append(lot);
		}
		for (const CityLayout::Lot& lot : CityLayout::Lots)
		{
			append(lot);
		}
		return result;
	}();
	return layouts[Limit(village, 0, VillageCount - 1)];
}

Vec2 StoryWorld::BuildingEntrance(int village, int building, int visitor)
{
	const std::vector<StoryBuilding>& buildings = VillageBuildings(village);
	const StoryBuilding& address = buildings[size_t(building) % buildings.size()];
	Obstacle parcel(address.m_Position, address.m_Size, address.m_Height, address.m_Style, address.m_Name.c_str());
	parcel.m_ResourceModel = address.m_ResourceModel;
	parcel.m_ArtDistrict = address.m_ArtDistrict;
	parcel.m_ArtScale = address.m_ArtScale;
	const auto* binding = WorldAssets::Definition(parcel);
	float depth = binding ? binding->m_Depth * WorldAssets::FitScale(parcel) : address.m_Size.y;
	float angle = address.m_Yaw * 0.0174532925f;
	float lateral = (visitor % 3 - 1) * 3.5f;
	float sine = std::sin(angle);
	float cosine = std::cos(angle);
	float exitX = std::abs(sine) > 0.00001f ? (address.m_Size.x * 0.5f + 2 - (sine > 0 ? 1 : -1) * cosine * lateral) / std::abs(sine) : 1e9f;
	float exitY = std::abs(cosine) > 0.00001f ? (address.m_Size.y * 0.5f + 2 - (cosine < 0 ? 1 : -1) * sine * lateral) / std::abs(cosine) : 1e9f;
	// The door direction rotates with the facade, while the arrival point clears
	// the conservative world AABB used by collision for oblique buildings.
	float distance = (std::max)(depth * 0.5f + 4, (std::min)(exitX, exitY)) + visitor / 3 * 3.5f;
	return Vec2(address.m_Position.x + std::sin(angle) * distance + std::cos(angle) * lateral,
		address.m_Position.y - std::cos(angle) * distance + std::sin(angle) * lateral);
}

Vec2 StoryWorld::CourierStop(int village, int courier)
{
	if (village == 0)
	{
		return Vec2(226 + courier % 5 * 4.0f, 86 + courier / 5 * 4.0f);
	}
	Vec2 center = VillageCenter(village);
	return Vec2(center.x + (courier % 2 ? 4.0f : -4.0f), center.y - 16 + courier / 2 * 3.5f);
}

Vec2 StoryWorld::FieldCamp(int village)
{
	return CityLayout::Camps[Limit(village, 0, VillageCount - 1)];
}

Vec2 StoryWorld::FieldPost(int village, int slot)
{
	return CityLayout::Duties[Limit(village, 0, VillageCount - 1) * 24 + (slot % 20 + 20) % 20].m_Post;
}

Vec2 StoryWorld::GarrisonPost(int village, int slot)
{
	return CityLayout::Duties[Limit(village, 0, VillageCount - 1) * 24 + 20 + (slot % 4 + 4) % 4].m_Post;
}

bool StoryWorld::OnRoad(Vec2 position)
{
	return CityLayout::OnRoad(position);
}

const char* StoryWorld::RoutineName(StoryRoutine routine)
{
	const char* names[] = { "home", "working", "errand", "socializing", "guard_post", "local_patrol", "courier", "sheltering" };
	return names[Limit(int(routine), 0, 7)];
}

const char* StoryWorld::DutyName(const StoryNpc& npc)
{
	if (npc.m_Role == StoryRole::StreetThug) return "roaming";
	if (!npc.m_Regional) return "story";
	if (!npc.m_Guard) return "civilian";
	const char* names[] = { "street_patrol", "facility_guard", "maintenance", "logistics" };
	return names[AssignedDuty(npc).m_Kind];
}

const char* StoryWorld::VillageName(int index)
{
	return CityLayout::Names[Limit(index, 0, VillageCount - 1)];
}

const char* StoryWorld::FactionLabel(StoryFaction faction)
{
	const char* names[] = { "Residents", "Security", "Organization", "Smugglers", "Rangers", "Union" };
	return faction == StoryFaction::None ? "Unaffiliated" : names[Limit(int(faction), 0, FactionCount - 1)];
}

Vec2 StoryWorld::RelayPosition(int village)
{
	Vec2 center = VillageCenter(village);
	return Vec2(center.x + 9, center.y);
}

Vec2 StoryWorld::RoutePosition(int route)
{
	return CityLayout::Routes[Limit(route, 0, 4)].m_Checkpoint;
}

void StoryWorld::ResetRegion()
{
	for (int village = 0; village < VillageCount; ++village)
	{
		m_Villages[village] = StoryVillage();
		m_Villages[village].m_Name = VillageName(village);
		m_Villages[village].m_Center = VillageCenter(village);
		m_Villages[village].m_Ruler = StoryFaction(village + 1);
	}
	for (int route = 0; route < 5; ++route)
	{
		m_Routes[route] = StoryRoute();
		m_Routes[route].m_From = CityLayout::Routes[route].m_From;
		m_Routes[route].m_To = CityLayout::Routes[route].m_To;
	}
	for (int first = 0; first < FactionCount; ++first)
	{
		m_PlayerRelations[first] = 0;
		for (int second = 0; second < FactionCount; ++second)
		{
			m_FactionRelations[first][second] = first == second ? 100 : 0;
		}
	}
	SetFactionRelation(StoryFaction::Security, StoryFaction::Rangers, 50);
	SetFactionRelation(StoryFaction::Organization, StoryFaction::Smugglers, 50);
	SetFactionRelation(StoryFaction::Security, StoryFaction::Organization, -60);
	SetFactionRelation(StoryFaction::Smugglers, StoryFaction::Rangers, -60);
	m_RumorTimer = m_PhoneTimer = 0;
	m_PlayerVillage = 0;
	m_LoadedLayoutVersion = 10;
}

int StoryWorld::VillageAt(Vec2 position) const
{
	return CityLayout::DistrictAt(position);
}

Vec2 StoryWorld::RestoredPlayerPosition(Vec2 position) const
{
	if (m_LoadedLayoutVersion >= 9) return SafePosition(position);
	if (position.x < 352 && position.y < (m_LoadedLayoutVersion == 8 ? 374 : 277))
	{
		return position;
	}
	const Vec2 compact[] = { Vec2(208, 80), Vec2(376, 80), Vec2(544, 80), Vec2(376, 248), Vec2(544, 248) };
	const Vec2 separated[] = { Vec2(208, 192), Vec2(696, 192), Vec2(1184, 192), Vec2(696, 680), Vec2(1184, 680) };
	const Vec2* oldCenters = m_LoadedLayoutVersion == 8 ? separated : compact;
	int closest = 1;
	for (int district = 2; district < VillageCount; ++district)
	{
		if (Distance(position, oldCenters[district]) < Distance(position, oldCenters[closest])) closest = district;
	}
	Vec2 center = VillageCenter(closest);
	return SafePosition(Vec2(center.x + position.x - oldCenters[closest].x, center.y + position.y - oldCenters[closest].y));
}

int StoryWorld::PlayerRelation(StoryFaction faction) const
{
	if (faction == StoryFaction::None) return 0;
	return Limit(faction == StoryFaction::Security ? m_Security : faction == StoryFaction::Organization ? m_Organization :
		faction == StoryFaction::Residents ? m_Residents : m_PlayerRelations[int(faction)], -100, 100);
}

void StoryWorld::SetPlayerRelation(StoryFaction faction, int relation)
{
	if (faction == StoryFaction::None) return;
	relation = Limit(relation, -100, 100);
	if (faction == StoryFaction::Security)
	{
		m_Security = relation;
	}
	else if (faction == StoryFaction::Organization)
	{
		m_Organization = relation;
	}
	else if (faction == StoryFaction::Residents)
	{
		m_Residents = relation;
	}
	else
	{
		m_PlayerRelations[int(faction)] = relation;
	}
	if (relation >= 30)
	{
		m_Notoriety[int(faction)] = 0;
		m_NotorietyQuietTime[int(faction)] = 0;
		for (StoryNpc& npc : m_Npcs)
		{
			if (npc.m_Faction == faction && npc.m_Health > 0 && !npc.m_Detained)
			{
				npc.m_Alert = StoryAlert::Routine;
				npc.m_SuspicionTime = 0;
				npc.m_SupportRequested = false;
			}
		}
	}
}

void StoryWorld::ChangePlayerRelation(StoryFaction faction, int amount)
{
	SetPlayerRelation(faction, PlayerRelation(faction) + amount);
}

int StoryWorld::FactionRelation(StoryFaction first, StoryFaction second) const
{
	if (first == StoryFaction::None || second == StoryFaction::None) return 0;
	return m_FactionRelations[int(first)][int(second)];
}

void StoryWorld::SetFactionRelation(StoryFaction first, StoryFaction second, int relation)
{
	if (first == second || first == StoryFaction::None || second == StoryFaction::None)
	{
		return;
	}
	m_FactionRelations[int(first)][int(second)] = Limit(relation, -100, 100);
	m_FactionRelations[int(second)][int(first)] = Limit(relation, -100, 100);
	if (relation >= 30)
	{
		for (StoryVillage& village : m_Villages)
		{
			if ((village.m_Ruler == first && village.m_ConflictRival == second) ||
				(village.m_Ruler == second && village.m_ConflictRival == first))
			{
				village.m_ConflictRival = StoryFaction::Residents;
				village.m_Tension = (std::min)(village.m_Tension, 35.0f);
			}
		}
	}
}

Vec2 StoryWorld::SafePosition(Vec2 desired) const
{
	for (int radius = 0; radius <= 40; radius += 2)
	{
		for (int step = 0; step < 16; ++step)
		{
			float angle = step * 0.392699f;
			Vec2 point(desired.x + std::cos(angle) * radius, desired.y + std::sin(angle) * radius);
			if (!m_Blocked(point, 1.0f))
			{
				return point;
			}
		}
	}
	return Vec2(208, 80);
}

void StoryWorld::AssignCrossingPost(StoryNpc& npc)
{
	const Crossing* crossing = AssignedCrossing(npc);
	if (!crossing) return;
	const float side = npc.m_DutySlot == 2 ? -1.0f : 1.0f;
	// Keep the starting posts clear of the other field unit stationed beside the quay.
	npc.m_Home = SafePosition(Vec2(crossing->m_Center.x + side * 28, crossing->m_Center.y));
	npc.m_Visit = Vec2(crossing->m_Center.x + side * 5, crossing->m_Center.y);
	if (npc.m_DutySlot == 3) npc.m_Faction = crossing->m_Visitor;
}

void StoryWorld::ConfigureRoutine(StoryNpc& npc, bool relocate)
{
	int village = npc.m_HomeVillage;
	int slot = npc.m_DutySlot;
	if (npc.m_Guard)
	{
		const CityLayout::Duty& duty = AssignedDuty(npc);
		npc.m_Home = SafePosition(duty.m_Post);
		npc.m_Visit = SafePosition(duty.m_Work);
		npc.m_Errand = SafePosition(duty.m_Supply);
		npc.m_Social = SafePosition(duty.m_Rest);
		npc.m_PatrolEnd = SafePosition(duty.m_Patrol[0]);
		npc.m_ShiftStart = (6 + slot % 3) * 60;
		npc.m_ShiftEnd = (18 + slot % 3) * 60;
		npc.m_Routine = duty.m_Kind >= 2 ? StoryRoutine::Work : StoryRoutine::GuardPost;
	}
	else
	{
		if (village > 0)
		{
			npc.m_Home = SafePosition(BuildingEntrance(village, 16 + slot, 0));
		}
		npc.m_Visit = SafePosition(BuildingEntrance(village, village == 0 ? slot % 14 : slot * 7 % 16, slot / 16));
		const int localShops[] = { 3, 5, 10, 12 };
		npc.m_Errand = SafePosition(BuildingEntrance(village, village == 0 ? localShops[slot % 4] : 1 + slot % 4, slot / 4));
		Vec2 social(84 + slot % 5 * 19.0f, 196 - slot / 5 * 3.0f);
		if (village > 0)
		{
			for (const CityLayout::Park& park : CityLayout::Parks)
			{
				if (park.m_District == village)
				{
					social = Vec2(park.m_Position.x + (slot % 5 - 2) * 3.0f, park.m_Position.y - 6 + slot / 5 * 4.0f);
					break;
				}
			}
		}
		npc.m_Social = SafePosition(social);
		npc.m_Routine = StoryRoutine::Home;
		npc.m_ShiftStart = (7 + slot % 3) * 60;
		npc.m_ShiftEnd = (17 + slot % 3) * 60;
	}
	AssignCrossingPost(npc);
	if (relocate)
	{
		npc.m_Position = npc.m_Home;
	}
	npc.m_Destination = npc.m_Position;
	npc.m_Path.clear();
	npc.m_PathIndex = 0;
	npc.m_TravelRoute = npc.m_TravelVillage = -1;
	npc.m_TravelTime = 0;
	npc.m_RoutineArrived = true;
	npc.m_RoutineWait = float(5 + npc.m_Id * 7 % 23);
	npc.m_PatrolStep = slot % 6;
	npc.m_CombatGrace = npc.m_Guard ? 12.0f : 0.0f;
	npc.m_FactionContact = 0;
	npc.m_FactionTarget = -1;
}

void StoryWorld::PopulateRegion()
{
	int counts[VillageCount] = {};
	for (StoryNpc& npc : m_Npcs)
	{
		if (npc.m_Guard)
		{
			continue;
		}
		int index = npc.m_VisualIndex;
		npc.m_HomeVillage = index >= 19 && index <= 23 ? 1 : index < 25 ? 0 :
			index < 40 ? 1 : index < 60 ? 2 : index < 80 ? 3 : 4;
		npc.m_DutySlot = counts[npc.m_HomeVillage]++;
		npc.m_Regional = npc.m_Role == StoryRole::Resident;
		npc.m_Courier = (npc.m_HomeVillage > 0 && npc.m_DutySlot < 2) || index == 15 || index == 16;
		if (npc.m_Regional)
		{
			ConfigureRoutine(npc, true);
		}
	}
	int visual = 0;
	for (const StoryNpc& npc : m_Npcs)
	{
		if (npc.m_Guard)
		{
			visual = (std::max)(visual, npc.m_VisualIndex + 1);
		}
	}
	for (int index = 0; index < 120; ++index)
	{
		bool field = index < 100;
		int village = field ? index / 20 : (index - 100) / 4;
		int slot = field ? index % 20 : (index - 100) % 4;
		AddGuard(visual++, SafePosition(field ? FieldPost(village, slot) : GarrisonPost(village, slot)), StoryRole::RovingGuard);
		StoryNpc& npc = m_Npcs.back();
		npc.m_Regional = true;
		npc.m_FieldUnit = field;
		npc.m_HomeVillage = village;
		npc.m_DutySlot = slot;
		npc.m_Faction = m_Villages[village].m_Ruler;
		npc.m_Affinity = 0;
		ConfigureRoutine(npc, true);
	}
	AddRumor(0, RumorSearch);
	Log("Sinhang City has a central market, mixed-use streets and five distinct districts. Factions patrol streets and work at dispersed facilities.");
}

void StoryWorld::EnableFreeRoam(bool newGame)
{
	m_FreeRoam = true;
	int counts[VillageCount] = {};
	int visual = 0;
	for (const StoryNpc& npc : m_Npcs)
	{
		if (!npc.m_Guard)
		{
			++counts[npc.m_HomeVillage];
			visual = (std::max)(visual, npc.m_VisualIndex + 1);
		}
	}
	for (int district = 0; district < VillageCount; ++district)
	{
		int buildings = static_cast<int>(VillageBuildings(district).size());
		for (int slot = counts[district]; slot < ResidentsPerDistrict; ++slot)
		{
			const int address = (slot * 17) % buildings;
			const int entrance = (slot / buildings + slot) % 3;
			AddResident(visual++, SafePosition(BuildingEntrance(district, address, entrance)), StoryRole::Resident);
			StoryNpc& npc = m_Npcs.back();
			npc.m_HomeVillage = district;
			npc.m_DutySlot = slot;
			npc.m_Regional = true;
			const Vec2 start = npc.m_Home;
			ConfigureRoutine(npc, false);
			npc.m_Position = start;
			npc.m_Destination = start;
			npc.m_ShiftStart = (6 + slot % 2) * 60;
			npc.m_RoutineWait = float(slot % 8);
		}
	}
	if (!newGame)
	{
		return;
	}
	m_News.clear();
	m_NewsSerial = 0;
	SetPlayerRelation(StoryFaction::Security, 40);
	SetPlayerRelation(StoryFaction::Organization, -60);
	for (int district : { 0, 3 })
	{
		StoryNpc* first = nullptr;
		StoryNpc* second = nullptr;
		for (StoryNpc& npc : m_Npcs)
		{
			if (npc.m_HomeVillage == district && AssignedCrossing(npc))
			{
				(npc.m_DutySlot == 2 ? first : second) = &npc;
			}
		}
		if (!first || !second)
		{
			continue;
		}
		const Vec2 center = AssignedCrossing(*first)->m_Center;
		// Prefer the bus-stop side of Old Town so the encounter is nearby at spawn.
		const Vec2 approach(district == 0 ? center.x - 4 : center.x, district == 0 ? center.y - 13 : center.y);
		bool placed = false;
		for (Vec2 meeting : { approach, center })
		{
			for (int step = 0; step < 16; ++step)
			{
				const float angle = step * 0.3926991f;
				const Vec2 offset(7 * std::cos(angle), 7 * std::sin(angle));
				const Vec2 a(meeting.x - offset.x, meeting.y - offset.y);
				const Vec2 b(meeting.x + offset.x, meeting.y + offset.y);
				if (!m_Blocked(a, 1) && !m_Blocked(b, 1) && m_Sight(a, b) && m_Sight(b, a))
				{
					first->m_Position = a;
					second->m_Position = b;
					placed = true;
					break;
				}
			}
			if (placed)
			{
				break;
			}
		}
		for (StoryNpc* patrol : { first, second })
		{
			patrol->m_CombatGrace = 0;
			patrol->m_RoutineWait = 12;
			patrol->m_PatrolStep = 1;
			patrol->m_Destination = patrol->m_Position;
		}
	}
}

int StoryWorld::Notoriety(StoryFaction faction) const
{
	if (faction == StoryFaction::None) return 0;
	return static_cast<int>(std::ceil(m_Notoriety[int(faction)] / 20.0f));
}

void StoryWorld::RaiseNotoriety(StoryFaction faction, float amount)
{
	if (faction == StoryFaction::None) return;
	const int index = int(faction);
	m_Notoriety[index] = (std::min)(100.0f, m_Notoriety[index] + amount);
	m_NotorietyQuietTime[index] = 15;
}

bool StoryWorld::CanPursuePlayer(const StoryNpc& npc) const
{
	return m_FreeRoam && Notoriety(npc.m_Faction) > 0 && PlayerRelation(npc.m_Faction) < 30;
}

void StoryWorld::ReportFactionFight(int district, StoryFaction rival, Vec2 position)
{
	if (district < 0)
	{
		return;
	}
	StoryVillage& village = m_Villages[district];
	if (village.m_ConflictCooldown > 0 ||
		(village.m_Tension >= 60 && village.m_ConflictRival != StoryFaction::Residents && village.m_ConflictRival != rival))
	{
		return;
	}
	const bool wasAtWar = village.m_Tension >= 60 && village.m_ConflictRival == rival;
	village.m_ConflictCooldown = 4;
	village.m_ConflictRival = rival;
	village.m_ConflictCenter = position;
	village.m_Tension = (std::min)(100.0f, village.m_Tension + 22);
	SetFactionRelation(village.m_Ruler, rival, FactionRelation(village.m_Ruler, rival) - 12);
	AddRumor(district, RumorViolence);
	if (!wasAtWar && village.m_Tension >= 60)
	{
		Log(std::string("구역전 발생 · ") + KoreanLabel(VillageName(district)) + " · " +
			KoreanLabel(FactionLabel(village.m_Ruler)) + " 대 " + KoreanLabel(FactionLabel(rival)));
		for (const StoryRoute& road : m_Routes)
		{
			int neighbor = road.m_From == district ? road.m_To : road.m_To == district ? road.m_From : -1;
			if (neighbor >= 0)
			{
				StoryVillage& adjacent = m_Villages[neighbor];
				adjacent.m_Tension = (std::min)(100.0f, adjacent.m_Tension + 20);
				StoryRumors news;
				news.m_Rumors = RumorViolence;
				news.m_Incidents[district] = village.m_Incidents[district];
				ShareLocalNews(neighbor, news);
			}
		}
	}
}

void StoryWorld::UpdateTerritoryConflict(Vec2 playerPosition)
{
	const int district = VillageAt(playerPosition);
	if (district < 0)
	{
		return;
	}
	StoryVillage& village = m_Villages[district];
	if (PlayerRelation(village.m_Ruler) < 30)
	{
		return;
	}
	for (const StoryNpc& npc : m_Npcs)
	{
		if (!npc.m_Guard || npc.m_Faction == village.m_Ruler || npc.m_Health <= 0 || npc.m_Detained ||
			npc.m_Departed || npc.m_Alert != StoryAlert::Hostile || !CanPursuePlayer(npc) ||
			VillageAt(npc.m_Position) != district || Distance(npc.m_Position, playerPosition) > 28)
		{
			continue;
		}
		// Incursions designate a rival. Continued fighting raises local tension.
		if (village.m_ConflictCooldown <= 0 && village.m_ConflictRival == StoryFaction::Residents)
		{
			Log(std::string("아군 엄호 · ") + KoreanLabel(FactionLabel(village.m_Ruler)) + "이 추격대를 막으러 나섭니다.");
			ReportFactionFight(district, npc.m_Faction, npc.m_Position);
		}
		break;
	}
}

void StoryWorld::BeginRoutine(StoryNpc& npc, Vec2 destination, StoryTask task, StoryRoutine routine, float dwell)
{
	npc.m_Routine = routine;
	npc.m_RoutineWait = dwell;
	npc.m_RoutineArrived = false;
	SetDestination(npc, destination, task, false);
	if (Distance(npc.m_Position, destination) <= 1)
	{
		npc.m_RoutineArrived = true;
		npc.m_Path.clear();
		npc.m_PathIndex = 0;
	}
}

bool StoryWorld::RouteOpenForTravel(int route) const
{
	if (route < 0 || route >= int(m_Routes.size()))
	{
		return false;
	}
	const StoryRoute& road = m_Routes[route];
	if (road.m_Blocked)
	{
		return false;
	}
	return !m_FreeRoam || (!m_Villages[road.m_From].AtWar() && !m_Villages[road.m_To].AtWar());
}

int StoryWorld::CourierRoute(int current, int goal, int sequence) const
{
	if (current != goal)
	{
		int queue[VillageCount] = {};
		int distance[VillageCount];
		std::fill(distance, distance + VillageCount, -1);
		int begin = 0;
		int end = 1;
		queue[0] = goal;
		distance[goal] = 0;
		while (begin < end)
		{
			int at = queue[begin++];
			for (int route = 0; route < int(m_Routes.size()); ++route)
			{
				const StoryRoute& road = m_Routes[route];
				if (!RouteOpenForTravel(route) || (road.m_From != at && road.m_To != at))
				{
					continue;
				}
				int next = road.m_From == at ? road.m_To : road.m_From;
				if (distance[next] < 0)
				{
					distance[next] = distance[at] + 1;
					queue[end++] = next;
				}
			}
		}
		for (int route = 0; route < 5; ++route)
		{
			const StoryRoute& road = m_Routes[route];
			if (!RouteOpenForTravel(route) || (road.m_From != current && road.m_To != current))
			{
				continue;
			}
			int next = road.m_From == current ? road.m_To : road.m_From;
			if (distance[next] >= 0 && distance[current] == distance[next] + 1)
			{
				return route;
			}
		}
		return -1;
	}
	for (int offset = 0; offset < 5; ++offset)
	{
		int route = (sequence + offset) % 5;
		const StoryRoute& road = m_Routes[route];
		if (RouteOpenForTravel(route) && (road.m_From == current || road.m_To == current))
		{
			return route;
		}
	}
	return -1;
}

void StoryWorld::ScheduleCourier(StoryNpc& npc)
{
	const int current = VillageAt(npc.m_Position);
	const int courier = npc.m_HomeVillage * 2 + npc.m_DutySlot % 2;
	if (current < 0)
	{
		// Outside the districts, keep the current leg until its road opens again.
		npc.m_TravelTime = 2;
		if (npc.m_TravelRoute < 0)
		{
			BeginRoutine(npc, npc.m_Home, StoryTask::Return, StoryRoutine::Home, 20);
		}
		return;
	}
	if (npc.m_TravelRoute >= 0 && VillageAt(npc.m_Destination) == current)
	{
		// Already across the border. Finish the local leg without using the closed road.
		npc.m_TravelRoute = -1;
		if (npc.m_TravelVillage == current)
		{
			npc.m_TravelVillage = -1;
		}
		PlanPath(npc, false);
		return;
	}
	const bool offShift = MinutesOfDay() < npc.m_ShiftStart || MinutesOfDay() >= npc.m_ShiftEnd;
	if (npc.m_TravelVillage < 0 && current == npc.m_HomeVillage && offShift)
	{
		BeginRoutine(npc, npc.m_Home, StoryTask::Return, StoryRoutine::Home, 90);
		return;
	}
	const int goal = npc.m_TravelVillage >= 0 ? npc.m_TravelVillage : npc.m_HomeVillage;
	const int route = CourierRoute(current, goal, npc.m_Id + npc.m_PatrolStep);
	if (route < 0)
	{
		npc.m_TravelTime = 2;
		return;
	}
	const StoryRoute& road = m_Routes[route];
	const int next = road.m_From == current ? road.m_To : road.m_From;
	if (npc.m_TravelVillage < 0)
	{
		npc.m_TravelVillage = current == goal ? next : goal;
		++npc.m_PatrolStep;
	}
	npc.m_TravelRoute = route;
	const float dwell = next == npc.m_TravelVillage ? float(25 + npc.m_Id % 20) : 0.0f;
	BeginRoutine(npc, CourierStop(next, courier), StoryTask::Visit, StoryRoutine::Courier, dwell);
}

void StoryWorld::ScheduleRegional(StoryNpc& npc)
{
	if (npc.m_Task == StoryTask::Flee && npc.m_TravelTime > 0)
	{
		return;
	}
	if (m_FreeRoam)
	{
		const int district = VillageAt(npc.m_Position);
		if (district >= 0)
		{
			const StoryVillage& village = m_Villages[district];
			if (!npc.m_Guard && village.AtWar() &&
				Distance(npc.m_Position, village.m_ConflictCenter) < 55)
			{
				if (npc.m_Routine != StoryRoutine::Shelter)
				{
					npc.m_TravelRoute = npc.m_TravelVillage = -1;
					BeginRoutine(npc, npc.m_Home, StoryTask::Flee, StoryRoutine::Shelter, 15);
				}
				return;
			}
		}
		if (npc.m_FieldUnit && npc.m_DutySlot >= 4 && npc.m_DutySlot <= 7)
		{
			const StoryVillage* front = nullptr;
			float nearest = 110;
			for (const StoryVillage& village : m_Villages)
			{
				const bool defender = npc.m_Faction == village.m_Ruler && village.m_Tension >= 20;
				const bool attacker = npc.m_Faction == village.m_ConflictRival && village.m_Tension >= 60;
				if (village.m_ConflictRival != StoryFaction::Residents && (defender || attacker))
				{
					const float distance = Distance(npc.m_Position, village.m_ConflictCenter);
					if (distance < nearest)
					{
						front = &village;
						nearest = distance;
					}
				}
			}
			if (front)
			{
				SetDestination(npc, front->m_ConflictCenter, StoryTask::Support, false);
				return;
			}
			if (npc.m_Task == StoryTask::Support)
			{
				BeginRoutine(npc, npc.m_Home, StoryTask::Return, StoryRoutine::Patrol, 5);
				return;
			}
		}
	}
	if (npc.m_Courier && npc.m_TravelRoute >= 0 && !RouteOpenForTravel(npc.m_TravelRoute))
	{
		if (npc.m_TravelTime <= 0)
		{
			ScheduleCourier(npc);
		}
		return;
	}
	if (!npc.m_RoutineArrived)
	{
		if (Distance(npc.m_Position, npc.m_Destination) > 1)
		{
			return;
		}
		npc.m_RoutineArrived = true;
		npc.m_Path.clear();
		npc.m_PathIndex = 0;
		if (npc.m_Courier && npc.m_TravelRoute >= 0)
		{
			npc.m_TravelRoute = -1;
			if (VillageAt(npc.m_Position) == npc.m_TravelVillage)
			{
				npc.m_TravelVillage = -1;
			}
		}
		return;
	}
	if (npc.m_RoutineWait > 0)
	{
		return;
	}
	if (npc.m_Courier)
	{
		if (npc.m_TravelTime <= 0)
		{
			ScheduleCourier(npc);
		}
		return;
	}
	if (npc.m_Guard)
	{
		if (AssignedCrossing(npc))
		{
			const bool approaching = npc.m_PatrolStep++ % 2 == 0;
			npc.m_PatrolEnd = approaching ? npc.m_Visit : npc.m_Home;
			BeginRoutine(npc, npc.m_PatrolEnd, StoryTask::Patrol, StoryRoutine::Patrol, approaching ? 12.0f : 5.0f);
			return;
		}
		const CityLayout::Duty& duty = AssignedDuty(npc);
		int phase = (npc.m_PatrolStep++ + npc.m_DutySlot) % 6;
		float stagger = float(npc.m_Id % 17);
		bool offShift = MinutesOfDay() < npc.m_ShiftStart || MinutesOfDay() >= npc.m_ShiftEnd;
		if (duty.m_Kind >= 2 && offShift)
		{
			BeginRoutine(npc, npc.m_Social, StoryTask::Return, StoryRoutine::Home, 70 + stagger);
		}
		else if (phase == 5)
		{
			BeginRoutine(npc, npc.m_Social, StoryTask::Visit, StoryRoutine::Social, 25 + stagger);
		}
		else if (duty.m_Kind == 0 && (phase == 0 || phase == 1 || phase == 3))
		{
			int corner = phase == 3 ? 2 : phase;
			npc.m_PatrolEnd = SafePosition(duty.m_Patrol[corner]);
			BeginRoutine(npc, npc.m_PatrolEnd, StoryTask::Patrol, StoryRoutine::Patrol, 8 + stagger);
		}
		else if (duty.m_Kind == 1 && phase == 2)
		{
			npc.m_PatrolEnd = SafePosition(duty.m_Patrol[1]);
			BeginRoutine(npc, npc.m_PatrolEnd, StoryTask::Patrol, StoryRoutine::Patrol, 12 + stagger);
		}
		else if (phase == 4 || duty.m_Kind >= 2 && phase == 1)
		{
			BeginRoutine(npc, npc.m_Errand, StoryTask::Visit,
				duty.m_Kind == 3 ? StoryRoutine::Courier : StoryRoutine::Errand, 14 + stagger);
		}
		else
		{
			BeginRoutine(npc, npc.m_Visit, StoryTask::Work,
				duty.m_Kind >= 2 ? StoryRoutine::Work : StoryRoutine::GuardPost, 30 + stagger);
		}
		return;
	}
	bool offShift = MinutesOfDay() < npc.m_ShiftStart || MinutesOfDay() >= npc.m_ShiftEnd;
	if (offShift)
	{
		BeginRoutine(npc, npc.m_Home, StoryTask::Return, StoryRoutine::Home, 90 + npc.m_Id % 60);
		return;
	}
	int stop = (npc.m_PatrolStep++ + npc.m_DutySlot) % 6;
	if (stop == 1)
	{
		BeginRoutine(npc, npc.m_Errand, StoryTask::Visit, StoryRoutine::Errand, 22 + npc.m_Id % 25);
	}
	else if (stop == 4)
	{
		BeginRoutine(npc, npc.m_Social, StoryTask::Visit, StoryRoutine::Social, 25 + npc.m_Id % 40);
	}
	else if (stop == 5)
	{
		BeginRoutine(npc, npc.m_Home, StoryTask::Return, StoryRoutine::Home, 35 + npc.m_Id % 45);
	}
	else
	{
		BeginRoutine(npc, npc.m_Visit, StoryTask::Work, StoryRoutine::Work, 45 + npc.m_Id % 50);
	}
}

void StoryWorld::Respawn(StoryNpc& npc, Vec2 playerPosition)
{
	for (int attempt = 0; attempt < 40; ++attempt)
	{
		int slot = (npc.m_DutySlot + (npc.m_Generation + 1) * 7 + attempt) % 20;
		int entry = npc.m_HomeVillage * 24 + (npc.m_FieldUnit ? slot : 20 + slot % 4);
		Vec2 point = CityLayout::Duties[entry].m_Entry;
		point = SafePosition(point);
		if (Distance(point, npc.m_Position) < 24 || Distance(point, playerPosition) < 32 ||
			VillageAt(point) != npc.m_HomeVillage)
		{
			continue;
		}
		bool occupied = false;
		for (const StoryNpc& other : m_Npcs)
		{
			occupied = occupied || (&other != &npc && other.m_Health > 0 && !other.m_Detained && !other.m_Departed &&
				Distance(point, other.m_Position) < 3);
		}
		if (occupied)
		{
			continue;
		}
		npc.m_Position = point;
		// Keep the assigned duty after entering through a different local post.
		ConfigureRoutine(npc, false);
		npc.m_Health = 75;
		npc.m_Detained = npc.m_Departed = npc.m_Nonlethal = false;
		npc.m_Alert = StoryAlert::Routine;
		npc.m_Task = StoryTask::Work;
		npc.m_Cooldown = 1;
		npc.m_SearchTime = npc.m_SuspicionTime = npc.m_SupportCooldown = 0;
		npc.m_SupportRequested = false;
		npc.m_Path.clear();
		npc.m_PathIndex = 0;
		npc.m_PathRetry = 0;
		npc.m_TravelRoute = npc.m_TravelVillage = -1;
		npc.m_Rumors = 0;
		npc.m_Incidents.fill(0);
		npc.m_RespawnTime = 0;
		npc.m_RoutineArrived = true;
		npc.m_RoutineWait = float(3 + npc.m_Id % 5);
		npc.m_CombatGrace = 12;
		npc.m_FactionContact = 0;
		npc.m_FactionTarget = -1;
		++npc.m_Generation;
		return;
	}
	npc.m_RespawnTime = 1;
}

void StoryWorld::PopulateStreetThugs()
{
	int visual = 0;
	int count = 0;
	for (const StoryNpc& npc : m_Npcs)
	{
		if (npc.m_Guard)
		{
			visual = (std::max)(visual, npc.m_VisualIndex + 1);
		}
		if (npc.m_Role == StoryRole::StreetThug) ++count;
	}
	for (int slot = count; slot < StreetThugCount; ++slot)
	{
		const int district = slot % VillageCount;
		Vec2 start = slot == 0 ? Vec2(230, 33) : CityLayout::Duties[district * 24 + (district * 7 + 1 + (slot / VillageCount) * 3) % 20].m_Entry;
		AddGuard(visual++, SafePosition(start), StoryRole::StreetThug);
		StoryNpc& npc = m_Npcs.back();
		npc.m_HomeVillage = district;
		npc.m_DutySlot = slot;
		npc.m_PatrolStep = slot;
		npc.m_Task = StoryTask::Patrol;
		npc.m_CombatGrace = 3;
		npc.m_TravelTime = 4 + slot % 10;
	}
}

void StoryWorld::UpdateStreetThug(StoryNpc& npc, float dt, Vec2 playerPosition, bool playerPresent)
{
	if (npc.m_Health <= 0)
	{
		if (npc.m_RespawnTime <= 0) npc.m_RespawnTime = 35;
		npc.m_RespawnTime -= dt;
		if (npc.m_RespawnTime > 0) return;
		for (int offset = 0; offset < VillageCount; ++offset)
		{
			const int district = (npc.m_DutySlot + npc.m_Generation + 1 + offset) % VillageCount;
			const Vec2 start = SafePosition(CityLayout::Duties[district * 24 + (npc.m_DutySlot % VillageCount + 7 + (npc.m_DutySlot / VillageCount) * 3) % 20].m_Entry);
			if (Distance(start, playerPosition) < 55 || Distance(start, npc.m_Position) < 35) continue;
			npc.m_Position = npc.m_Home = npc.m_Destination = start;
			npc.m_HomeVillage = district;
			npc.m_Health = 75;
			npc.m_Alert = StoryAlert::Routine;
			npc.m_Task = StoryTask::Patrol;
			npc.m_RespawnTime = npc.m_SearchTime = npc.m_TravelTime = npc.m_Cooldown = 0;
			npc.m_CombatGrace = 3;
			npc.m_Nonlethal = npc.m_InScooterContact = false;
			npc.m_Path.clear();
			npc.m_PathIndex = 0;
			npc.m_Rumors = 0;
			npc.m_Incidents.fill(0);
			++npc.m_Generation;
			return;
		}
		npc.m_RespawnTime = 2;
		return;
	}
	const float distance = Distance(npc.m_Position, playerPosition);
	const bool chasing = npc.m_Alert == StoryAlert::Hostile || npc.m_Alert == StoryAlert::Searching;
	if (playerPresent && npc.m_CombatGrace <= 0 && distance < (chasing ? 38 : 28) && m_Sight(npc.m_Position, playerPosition))
	{
		if (!chasing) Log("거리의 깡패가 시비를 걸어옵니다.");
		npc.m_Alert = StoryAlert::Hostile;
		npc.m_LastKnownPlayer = playerPosition;
		npc.m_SearchTime = 0;
		npc.m_TravelTime = 0;
		if (distance <= 3)
		{
			npc.m_Task = StoryTask::Pursue;
			npc.m_Destination = npc.m_Position;
			npc.m_Path.clear();
			npc.m_PathIndex = 0;
			if (npc.m_Cooldown <= 0)
			{
				m_Shots.push_back({ npc.m_VisualIndex, npc.m_Position, playerPosition });
				npc.m_Cooldown = 1.3f;
				AddRumor(VillageAt(npc.m_Position), RumorViolence);
			}
			return;
		}
		if (npc.m_Task != StoryTask::Pursue || Distance(npc.m_Destination, playerPosition) > 2 || npc.m_Path.empty())
		{
			SetDestination(npc, playerPosition, StoryTask::Pursue, false);
		}
	}
	else if (chasing && playerPresent && npc.m_SearchTime < 6)
	{
		npc.m_Alert = StoryAlert::Searching;
		npc.m_SearchTime += dt;
		SetDestination(npc, npc.m_LastKnownPlayer, StoryTask::Search, false);
	}
	else
	{
		npc.m_Alert = StoryAlert::Routine;
		if (npc.m_TravelTime > 0) return;
		if (npc.m_Task != StoryTask::Patrol || AtDestination(npc) || (npc.m_Path.empty() && npc.m_PathRetry <= 0))
		{
			npc.m_PatrolStep = (npc.m_PatrolStep % 20 + 1) % 20;
			const int step = npc.m_PatrolStep;
			const int district = (step + npc.m_DutySlot * 2) % VillageCount;
			const int post = (step * 7 + npc.m_DutySlot * 3) % 20;
			SetDestination(npc, SafePosition(FieldPost(district, post)), StoryTask::Patrol, false);
		}
	}
	Move(npc, dt, false);
}

StoryNpc* StoryWorld::WitnessedStreetFight(const StoryNpc& guard, Vec2 playerPosition)
{
	if (!guard.m_Guard || guard.m_Alert == StoryAlert::Surrendered || guard.m_Alert == StoryAlert::Retreating ||
		Distance(guard.m_Position, playerPosition) >= 28 || std::abs(PlayerRelation(guard.m_Faction)) < 30)
	{
		return nullptr;
	}
	const int district = VillageAt(playerPosition);
	if (district < 0 || m_Villages[district].m_Ruler != guard.m_Faction || VillageAt(guard.m_Position) != district)
	{
		return nullptr;
	}
	for (StoryNpc& other : m_Npcs)
	{
		if (other.m_Role == StoryRole::StreetThug && other.m_Health > 0 && !other.m_Departed && !other.m_Detained &&
			other.m_Alert == StoryAlert::Hostile &&
			Distance(other.m_Position, playerPosition) <= 18 && Distance(guard.m_Position, other.m_Position) <= 25 &&
			m_Sight(guard.m_Position, other.m_Position) && m_Sight(guard.m_Position, playerPosition))
		{
			return &other;
		}
	}
	return nullptr;
}

void StoryWorld::FactionCombat(StoryNpc& npc, float dt, StoryNpc* streetTarget)
{
	if (!npc.m_Guard)
	{
		return;
	}
	const Crossing* crossing = AssignedCrossing(npc);
	const bool onApproach = crossing && Distance(npc.m_Position, crossing->m_Center) <= 25;
	const bool inYard = CityLayout::ServiceArea(npc.m_Position);
	const int district = m_FreeRoam ? VillageAt(npc.m_Position) : -1;
	const StoryVillage* zone = district >= 0 ? &m_Villages[district] : nullptr;
	const bool localConflict = zone && zone->m_Tension >= 15 &&
		zone->m_ConflictRival != StoryFaction::Residents &&
		(npc.m_Faction == zone->m_Ruler || npc.m_Faction == zone->m_ConflictRival);
	if ((npc.m_CombatGrace > 0 && !localConflict && !streetTarget) || npc.m_Alert == StoryAlert::Surrendered ||
		npc.m_Alert == StoryAlert::Hostile || npc.m_Alert == StoryAlert::Searching ||
		npc.m_Alert == StoryAlert::CallingSupport || npc.m_Alert == StoryAlert::Retreating || (!onApproach && !inYard && !localConflict && !streetTarget))
	{
		npc.m_FactionContact = 0;
		npc.m_FactionTarget = -1;
		return;
	}
	StoryNpc* target = streetTarget;
	float nearest = 20;
	for (StoryNpc& other : m_Npcs)
	{
		if (streetTarget) break;
		if (!other.m_Guard || other.m_Health <= 0 || other.m_Detained || other.m_Departed ||
			(other.m_CombatGrace > 0 && !localConflict) || other.m_Alert == StoryAlert::Surrendered)
		{
			continue;
		}
		float distance = Distance(npc.m_Position, other.m_Position);
		if (distance >= nearest) continue;
		const bool opposingLocals = localConflict && npc.m_Faction != other.m_Faction &&
			(other.m_Faction == zone->m_Ruler || other.m_Faction == zone->m_ConflictRival) &&
			VillageAt(other.m_Position) == district;
		if (!opposingLocals && FactionRelation(npc.m_Faction, other.m_Faction) > -30)
		{
			continue;
		}
		const bool sameCrossing = onApproach && AssignedCrossing(other) == crossing && Distance(other.m_Position, crossing->m_Center) <= 25;
		if ((opposingLocals || sameCrossing || (inYard && CityLayout::ServiceArea(other.m_Position))) && m_Sight(npc.m_Position, other.m_Position))
		{
			target = &other;
			nearest = distance;
		}
	}
	if (!target)
	{
		npc.m_FactionContact = 0;
		npc.m_FactionTarget = -1;
		return;
	}
	if (npc.m_FactionTarget != target->m_Id)
	{
		npc.m_FactionTarget = target->m_Id;
		npc.m_FactionContact = 0;
	}
	npc.m_FactionContact += dt;
	if (npc.m_FactionContact < (m_FreeRoam ? 0.8f : 3.0f) || npc.m_Cooldown > 0)
	{
		return;
	}
	npc.m_Rumors |= RumorViolence;
	target->m_Rumors |= RumorViolence;
	if (!streetTarget && zone && (npc.m_Faction == zone->m_Ruler || target->m_Faction == zone->m_Ruler))
	{
		const StoryFaction rival = npc.m_Faction == zone->m_Ruler ? target->m_Faction : npc.m_Faction;
		ReportFactionFight(district, rival, npc.m_Position);
		npc.m_Incidents[district] = zone->m_Incidents[district];
		target->m_Incidents[district] = zone->m_Incidents[district];
	}
	npc.m_Cooldown = 2.5f;
	m_Shots.push_back({ npc.m_VisualIndex, npc.m_Position, target->m_Position, target->m_Id });
	target->m_Health = (std::max)(0.0f, target->m_Health - 12);
	if (target->m_Health <= 0)
	{
		target->m_Alert = StoryAlert::Down;
		if (m_FreeRoam)
		{
			if (m_DroppedSupplies.size() == MaxDroppedSupplies)
			{
				m_DroppedSupplies.erase(m_DroppedSupplies.begin());
			}
			const bool medkit = (target->m_Id + static_cast<unsigned int>(target->m_Generation)) % 3 == 0;
			m_DroppedSupplies.push_back({ target->m_Position, medkit ? StorySupplyKind::Medkit : StorySupplyKind::PistolAmmo });
		}
	}
}

void StoryWorld::TickRegion(float dt, Vec2 playerPosition, bool playerPresent)
{
	int current = VillageAt(playerPosition);
	if (current >= 0)
	{
		m_PlayerVillage = current;
	}
	for (StoryVillage& village : m_Villages)
	{
		village.m_Tension = (std::max)(0.0f, village.m_Tension - dt * 0.25f);
		village.m_ConflictCooldown = (std::max)(0.0f, village.m_ConflictCooldown - dt);
		if (village.m_Tension < 15)
		{
			village.m_ConflictRival = StoryFaction::Residents;
		}
	}
	if (m_FreeRoam && playerPresent)
	{
		UpdateTerritoryConflict(playerPosition);
	}
	for (StoryNpc& npc : m_Npcs)
	{
		npc.m_CombatGrace = (std::max)(0.0f, npc.m_CombatGrace - dt);
		npc.m_PhonePoseTime = (std::max)(0.0f, npc.m_PhonePoseTime - dt);
		if (npc.m_RoutineArrived && npc.m_Health > 0 && !npc.m_Detained && !npc.m_Departed)
		{
			npc.m_RoutineWait = (std::max)(0.0f, npc.m_RoutineWait - dt);
		}
		if (!npc.m_Regional || !npc.m_Guard || npc.m_Health > 0)
		{
			continue;
		}
		if (npc.m_RespawnTime <= 0)
		{
			npc.m_RespawnTime = 3;
		}
		npc.m_RespawnTime -= dt;
		if (npc.m_RespawnTime <= 0)
		{
			Respawn(npc, playerPosition);
		}
	}
	m_RumorTimer += dt;
	m_PhoneTimer += dt;
	if (m_RumorTimer >= 1)
	{
		m_RumorTimer = 0;
		SpreadRumors();
	}
}

StoryRumors StoryRumors::NewFor(const StoryRumors& recipient) const
{
	StoryRumors news;
	news.m_Rumors = m_Rumors & ~recipient.m_Rumors;
	for (int district = 0; district < DistrictCount; ++district)
	{
		if (m_Incidents[district] > recipient.m_Incidents[district])
		{
			news.m_Rumors |= StoryWorld::RumorViolence;
			news.m_Incidents[district] = m_Incidents[district];
		}
	}
	return news;
}

void StoryRumors::Learn(const StoryRumors& news)
{
	m_Rumors |= news.m_Rumors;
	for (int district = 0; district < DistrictCount; ++district)
	{
		m_Incidents[district] = (std::max)(m_Incidents[district], news.m_Incidents[district]);
	}
}

void StoryWorld::AddRumor(int village, std::uint32_t rumor)
{
	if (village < 0 || village >= VillageCount)
	{
		return;
	}
	StoryRumors news;
	news.m_Rumors = rumor;
	if (m_FreeRoam && (rumor & RumorViolence))
	{
		// Group repeated reports from one fight until a minute passes without violence.
		StoryVillage& origin = m_Villages[village];
		int& incident = origin.m_Incidents[village];
		if (incident == 0 || m_RealSeconds - origin.m_LastViolenceTime >= 60)
		{
			++incident;
		}
		origin.m_LastViolenceTime = m_RealSeconds;
		news.m_Incidents[village] = incident;
	}
	ShareLocalNews(village, news);
}

void StoryWorld::ShareLocalNews(int village, const StoryRumors& news)
{
	m_Villages[village].Learn(news);
	for (StoryNpc& npc : m_Npcs)
	{
		if (npc.m_Health > 0 && !npc.m_Detained && !npc.m_Departed && VillageAt(npc.m_Position) == village)
		{
			npc.Learn(news);
			break;
		}
	}
}

void StoryWorld::SpreadRumors()
{
	std::vector<StoryRumors> known;
	known.reserve(m_Npcs.size());
	for (const StoryNpc& npc : m_Npcs)
	{
		known.push_back(npc);
	}
	for (size_t index = 0; index < m_Npcs.size(); ++index)
	{
		StoryNpc& npc = m_Npcs[index];
		if (npc.m_Health <= 0 || npc.m_Detained || npc.m_Departed)
		{
			continue;
		}
		int village = VillageAt(npc.m_Position);
		StoryRumors delivery;
		if (village >= 0 && npc.m_Courier)
		{
			delivery = known[index].NewFor(m_Villages[village]);
		}
		if (delivery.m_Rumors)
		{
			m_Villages[village].Learn(delivery);
			++m_Villages[village].m_TravelReports;
			if (delivery.m_Rumors & RumorViolence)
			{
				m_Villages[village].m_Tension = (std::min)(100.0f, m_Villages[village].m_Tension + 20);
			}
			Log(m_Villages[village].m_Name + " received news carried by a traveler.");
		}
		for (size_t other = 0; other < m_Npcs.size(); ++other)
		{
			StoryNpc& listener = m_Npcs[other];
			if (listener.m_Health <= 0 || listener.m_Detained || listener.m_Departed || !known[index].m_Rumors ||
				Distance(npc.m_Position, listener.m_Position) > 12 || !known[index].NewFor(listener).m_Rumors)
			{
				continue;
			}
			int destination = VillageAt(listener.m_Position);
			// Inter-district delivery needs an arriving traveler or a phone call.
			bool local = village >= 0 && village == destination;
			bool roadside = village < 0 && destination < 0 &&
				(npc.m_Courier || listener.m_Courier || npc.m_HomeVillage == listener.m_HomeVillage);
			if ((local || roadside) && m_Sight(npc.m_Position, listener.m_Position))
			{
				listener.Learn(known[index]);
			}
		}
	}
	if (m_PhoneTimer < 8)
	{
		return;
	}
	m_PhoneTimer = 0;
	// A call transfers one hop per interval; both ends need a working relay and a live person.
	std::array<StoryRumors, VillageCount> outgoing = {};
	for (const StoryNpc& npc : m_Npcs)
	{
		int village = VillageAt(npc.m_Position);
		if (village >= 0 && npc.m_Health > 0 && !npc.m_Detained && !npc.m_Departed)
		{
			outgoing[village].Learn(npc);
		}
	}
	for (const StoryRoute& route : m_Routes)
	{
		for (int direction = 0; direction < 2; ++direction)
		{
			int from = direction ? route.m_To : route.m_From;
			int to = direction ? route.m_From : route.m_To;
			if (!m_Villages[from].m_PhoneEnabled || !m_Villages[to].m_PhoneEnabled)
			{
				continue;
			}
			const StoryRumors news = outgoing[from].NewFor(m_Villages[to]);
			if (!news.m_Rumors)
			{
				continue;
			}
			for (StoryNpc& receiver : m_Npcs)
			{
				if (receiver.m_Health > 0 && !receiver.m_Detained && !receiver.m_Departed && VillageAt(receiver.m_Position) == to)
				{
					receiver.Learn(news);
					receiver.m_PhonePoseTime = 3;
					for (StoryNpc& sender : m_Npcs)
					{
						if (sender.m_Health > 0 && !sender.m_Detained && !sender.m_Departed &&
							VillageAt(sender.m_Position) == from && sender.NewFor(m_Villages[to]).m_Rumors)
						{
							sender.m_PhonePoseTime = 3;
							break;
						}
					}
					m_Villages[to].Learn(news);
					++m_Villages[to].m_PhoneReports;
					if (news.m_Rumors & RumorViolence)
					{
						m_Villages[to].m_Tension = (std::min)(100.0f, m_Villages[to].m_Tension + 20);
					}
					Log(m_Villages[to].m_Name + " received a phone report.");
					break;
				}
			}
		}
	}
}

std::string StoryWorld::NetworkPrompt(Vec2 position, Vec2* site) const
{
	for (int village = 0; village < VillageCount; ++village)
	{
		Vec2 point = RelayPosition(village);
		if (Distance(position, point) < 6)
		{
			if (site)
			{
				*site = point;
			}
			return m_Villages[village].m_PhoneEnabled ? "전화 중계기 끄기" : "전화 중계기 복구";
		}
	}
	for (int route = 0; route < 5; ++route)
	{
		Vec2 point = RoutePosition(route);
		Vec2 checkpoint(point.x + 10, point.y + 10);
		if (Distance(position, checkpoint) < 6)
		{
			if (site)
			{
				*site = checkpoint;
			}
			return m_Routes[route].m_Blocked ? "도로 개방" : "검문소 폐쇄";
		}
	}
	return std::string();
}

bool StoryWorld::InteractNetwork(Vec2 position, std::string& message)
{
	for (int village = 0; village < VillageCount; ++village)
	{
		if (Distance(position, RelayPosition(village)) >= 6)
		{
			continue;
		}
		m_Villages[village].m_PhoneEnabled = !m_Villages[village].m_PhoneEnabled;
		message = m_Villages[village].m_Name + (m_Villages[village].m_PhoneEnabled ? ": phone relay restored." : ": phone rumors blocked. Roads still carry news.");
		Log(message);
		return true;
	}
	for (int route = 0; route < 5; ++route)
	{
		Vec2 point = RoutePosition(route);
		if (Distance(position, Vec2(point.x + 10, point.y + 10)) >= 6)
		{
			continue;
		}
		m_Routes[route].m_Blocked = !m_Routes[route].m_Blocked;
		message = m_Routes[route].m_Blocked ? "Checkpoint closed. Traveling NPCs stop; phone relays still carry news." : "Checkpoint reopened. Traveling NPCs can continue.";
		Log(message);
		return true;
	}
	return false;
}

const char* StoryWorld::VillageMood(int village) const
{
	const StoryVillage& state = m_Villages[village];
	if (state.m_Tension >= 60)
	{
		return "fearful";
	}
	if (state.m_Tension >= 25 || PlayerRelation(state.m_Ruler) <= -30)
	{
		return "tense";
	}
	if (!state.m_PhoneEnabled)
	{
		return "isolated";
	}
	return PlayerRelation(state.m_Ruler) >= 30 ? "welcoming" : "calm";
}
