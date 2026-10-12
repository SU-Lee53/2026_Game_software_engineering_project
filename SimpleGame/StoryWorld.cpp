#include "stdafx.h"
#include "StoryWorld.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <queue>
#include <sstream>

namespace
{
	float Distance(Vec2 a, Vec2 b)
	{
		float x = a.x - b.x;
		float y = a.y - b.y;
		return std::sqrt(x * x + y * y);
	}

	Vec2 Direction(Vec2 from, Vec2 to)
	{
		float distance = Distance(from, to);
		return distance > 0.001f ? Vec2((to.x - from.x) / distance, (to.y - from.y) / distance) : Vec2();
	}

	int Limit(int value, int low, int high)
	{
		return (std::max)(low, (std::min)(high, value));
	}

	bool Road(Vec2 p)
	{
		return std::abs(p.x - 208) < 15 || std::abs(p.x - 144) < 10 ||
			std::abs(p.y - 80) < 10 || std::abs(p.y - 184) < 10 ||
			(p.x > 178 && p.y > 172) || (p.x > 130 && p.x < 244 && p.y < 76);
	}

	struct ResidentProfile
	{
		const char* m_Name;
		Vec2 m_Visit;
		int m_ShiftStart;
		int m_ShiftEnd;
		int m_Caution;
		int m_Courage;
		int m_Loyalty;
		char m_Lead;
		const char* m_WorkLine;
		const char* m_RumorLine;
		const char* m_LeadLabel;
		const char* m_LeadLine;
	};

	const ResidentProfile* Profile(int index)
	{
		static const ResidentProfile profiles[25] = {
			{ "Jang Seongho / mechanic", Vec2(236, 89), 7 * 60, 19 * 60, 80, 45, 65, 'b',
				"I repair vehicles. The last driver asked me to keep a bag out of sight.", "Security vehicles have been circling the pump station.", "Ask where the bag was left", "I last saw it at the pump house." },
			{ "Moon Gayeong / shopkeeper", Vec2(188, 92), 7 * 60, 20 * 60, 65, 45, 75, 'n',
				"The shop keeps the village supplied, even when invoices arrive late.", "People are asking for medicine before they ask for food.", "Ask who needs help", "The fisherman needs his medicine." },
			{ "Ko Jaepil / fisherman", Vec2(188, 193), 5 * 60, 15 * 60, 70, 55, 60, 'c',
				"I check the reservoir before the road gets busy.", "The camera watches the road, not the water.", "Ask about the camera", "The control box is beside the southern road." },
			{ "Bae Jeonghui / representative", Vec2(236, 89), 8 * 60, 21 * 60, 65, 75, 90, 'r',
				"I collect notices and names before the company changes its story.", "The residents disagree about leaving, but no one agreed to be watched.", "Ask for a reporter", "Yun Seojin checks documents before she prints them." },
			{ "Kim Daeho / courier", Vec2(290, 222), 6 * 60, 17 * 60, 75, 35, 45, 'b',
				"I take parcels between the garage and the reservoir.", "A driver left a dark bag near the pump house.", "Ask about the parcel route", "I saw a bag by the pump house, then stayed away." },
			{ "Yoon Aeri / clinic aide", Vec2(236, 98), 7 * 60, 19 * 60, 85, 65, 80, 'n',
				"I deliver dressings and keep a list of patients.", "A fight near the houses would fill the clinic before sunset.", "Ask who needs care", "The fisherman is waiting for medicine from the shop." },
			{ "Im Haneul / dock worker", Vec2(188, 92), 8 * 60, 16 * 60, 50, 70, 70, 'l',
				"I came from the docks to compare a cargo receipt.", "The warehouse count does not match the truck manifest.", "Ask about the cargo ledger", "A dock worker is copying the disputed ledger today." },
			{ "Seo Minji / volunteer", Vec2(188, 92), 8 * 60, 18 * 60, 65, 75, 85, 'd',
				"I organize rides for people who cannot leave on foot.", "Someone at the motel keeps checking the southbound bus.", "Ask about the driver", "A nervous driver is staying near the old motel." },
			{ "Park Sunwoo / cafe worker", Vec2(188, 92), 6 * 60, 22 * 60, 45, 40, 60, 'r',
				"The cafe hears more than the council chamber.", "A reporter asked whether the camera reports were reliable.", "Ask for the reporter's contact", "Yun Seojin left a number for anyone with documents." },
			{ "Choi Jin / taxi driver", Vec2(196, 31), 5 * 60, 19 * 60, 70, 55, 45, 'd',
				"I drive the stop, the clinic and the old motel.", "A passenger paid cash and avoided the main road.", "Ask about the passenger", "He got out near the motel and watched the southern exit." },
			{ "Lim Sora / fishing hand", Vec2(160, 202), 5 * 60, 14 * 60, 60, 60, 55, 's',
				"I mend nets and watch the western bank.", "The guards change places, but never leave the pump house alone.", "Ask about patrols", "One guard stays by the gate while another walks the bank." },
			{ "Nam Hyeok / produce seller", Vec2(188, 92), 6 * 60, 15 * 60, 40, 50, 75, 'n',
				"I bring vegetables from the farms every morning.", "The meeting at the hall may decide whether my route survives.", "Ask about the meeting", "Bae Jeonghui is collecting each household's position." },
			{ "Go Eunmi / motel keeper", Vec2(196, 31), 7 * 60, 23 * 60, 80, 50, 55, 'd',
				"I run the motel. Guests pay for a room, not an interrogation.", "One guest has not slept and keeps a bag packed.", "Ask about the nervous guest", "He calls himself Minseok. I will not give you his room." },
			{ "Joo Hyeon / teacher", Vec2(188, 92), 8 * 60, 17 * 60, 65, 65, 85, 'c',
				"I teach in the temporary classroom.", "The camera marked a scarecrow as a person last week.", "Ask for the false report", "Bae Jeonghui kept a copy of the camera complaint." },
			{ "Baek Jisoo / radio technician", Vec2(240, 160), 9 * 60, 19 * 60, 60, 55, 55, 'c',
				"I fix radios when the signal reaches this valley.", "A powered camera still needs a working uplink.", "Ask about the uplink", "The roadside control box can be disabled without a shot." },
			{ "Cho Daeyong / surveyor", Vec2(298, 132), 8 * 60, 18 * 60, 55, 35, 90, 's',
				"I mark plots for the redevelopment contractor.", "The company wants the pump station clear before its announcement.", "Ask who sent security", "The recovery order came from the company, not the village." },
			{},
			{},
			{ "Kang Jieun / parts customer", Vec2(202, 54), 8 * 60, 16 * 60, 50, 45, 50, 's',
				"I need a replacement part from Seongho's shop.", "Security asked about the reservoir before breakfast.", "Ask what she heard", "They mentioned the pump house, but I never saw the bag." },
			{}, {}, {}, {}, {},
			{ "Oh Minseok / driver", Vec2(196, 31), 0, 24 * 60, 95, 25, 85, 'd',
				"I drove the vehicle. I did not choose its cargo.", "Someone from the organization is looking for me.", "Ask about the vehicle", "The car went past the police storehouse and the docks." }
		};
		return index >= 0 && index < 25 && profiles[index].m_Name ? &profiles[index] : nullptr;
	}

	Vec2 PatrolPoint(const StoryNpc& npc)
	{
		bool alternate = npc.m_PatrolStep % 2 != 0;
		switch (npc.m_Role)
		{
		case StoryRole::GateGuard: return alternate ? Vec2(245, 185) : Vec2(265, 213);
		case StoryRole::PumpGuard: return alternate ? Vec2(307, 224) : Vec2(277, 235);
		case StoryRole::TrailGuard: return alternate ? Vec2(238, 204) : Vec2(269, 211);
		case StoryRole::SecurityChief: return alternate ? Vec2(317, 189) : npc.m_Home;
		case StoryRole::RovingGuard: return alternate ? Vec2(216, 158) : Vec2(234, 174);
		case StoryRole::GangCollector: return alternate ? Vec2(104, 96) : Vec2(82, 91);
		case StoryRole::GangLookout: return alternate ? Vec2(145, 82) : Vec2(140, 82);
		case StoryRole::WarehouseEnforcer: return alternate ? Vec2(315, 142) : Vec2(300, 140);
		case StoryRole::WarehouseRunner: return alternate ? Vec2(300, 128) : Vec2(320, 132);
		default: return npc.m_Home;
		}
	}

	Vec2 RetreatPoint(const StoryNpc& npc)
	{
		return npc.m_Faction == StoryFaction::Security ? Vec2(334, 190) :
			npc.m_Faction == StoryFaction::Organization ? Vec2(82, 91) : Vec2(320, 142);
	}

	Vec2 CivilianSafePoint(Vec2 from, Vec2 danger)
	{
		const Vec2 refuges[] = { Vec2(196, 31), Vec2(188, 92), Vec2(236, 89), Vec2(150, 94) };
		Vec2 best = refuges[0];
		float bestScore = -10000;
		for (Vec2 refuge : refuges)
		{
			float score = Distance(refuge, danger) - Distance(refuge, from) * 0.35f;
			if (score > bestScore)
			{
				bestScore = score;
				best = refuge;
			}
		}
		return best;
	}
}

struct StoryWorld::Navigation
{
	static const int Width = 90;
	static const int Height = 70;
	static const int CellSize = 4;
	std::vector<unsigned char> m_Open;
	BlockedQuery m_Blocked;

	void Build(BlockedQuery blocked)
	{
		m_Blocked = blocked;
		m_Open.resize(Width * Height);
		for (int y = 0; y < Height; ++y)
		{
			for (int x = 0; x < Width; ++x)
			{
				m_Open[y * Width + x] = !blocked(Center(x, y), 0.8f);
			}
		}
	}

	Vec2 Center(int x, int y) const
	{
		return Vec2((x + 0.5f) * CellSize, (y + 0.5f) * CellSize);
	}

	int Closest(Vec2 point) const
	{
		int x = Limit(int(point.x / CellSize), 0, Width - 1);
		int y = Limit(int(point.y / CellSize), 0, Height - 1);
		int candidate = y * Width + x;
		if (m_Open[candidate] && ClearSegment(point, Center(x, y)))
		{
			return candidate;
		}
		float best = (std::numeric_limits<float>::max)();
		int found = -1;
		for (int i = 0; i < int(m_Open.size()); ++i)
		{
			if (!m_Open[i])
			{
				continue;
			}
			float distance = Distance(point, Center(i % Width, i / Width));
			if (distance < best && ClearSegment(point, Center(i % Width, i / Width)))
			{
				best = distance;
				found = i;
			}
		}
		return found;
	}

	bool ClearSegment(Vec2 from, Vec2 to) const
	{
		float distance = Distance(from, to);
		int steps = (std::max)(1, int(std::ceil(distance / 1.5f)));
		for (int step = 1; step <= steps; ++step)
		{
			float t = float(step) / steps;
			if (m_Blocked(Vec2(from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t), 0.7f))
			{
				return false;
			}
		}
		return true;
	}

	std::vector<Vec2> Find(Vec2 start, Vec2 destination, bool cautious, bool cameraActive) const
	{
		std::vector<Vec2> path;
		int first = Closest(start);
		int last = Closest(destination);
		if (first < 0 || last < 0 || Distance(destination, Center(last % Width, last / Width)) > 8)
		{
			return path;
		}
		if (Distance(start, destination) < 8 && ClearSegment(start, destination) &&
			(!cautious || !cameraActive || Distance(destination, Vec2(240, 160)) > 28))
		{
			path.push_back(destination);
			return path;
		}
		struct Candidate
		{
			int m_Index;
			float m_Score;
			bool operator<(const Candidate& other) const { return m_Score > other.m_Score; }
		};
		std::priority_queue<Candidate> frontier;
		std::vector<float> cost(m_Open.size(), (std::numeric_limits<float>::max)());
		std::vector<int> previous(m_Open.size(), -1);
		std::vector<unsigned char> closed(m_Open.size(), 0);
		cost[first] = 0;
		frontier.push({ first, 0 });
		while (!frontier.empty())
		{
			int current = frontier.top().m_Index;
			frontier.pop();
			if (closed[current])
			{
				continue;
			}
			if (current == last)
			{
				break;
			}
			closed[current] = 1;
			int cx = current % Width;
			int cy = current / Width;
			for (int dy = -1; dy <= 1; ++dy)
			{
				for (int dx = -1; dx <= 1; ++dx)
				{
					if ((!dx && !dy) || cx + dx < 0 || cx + dx >= Width || cy + dy < 0 || cy + dy >= Height)
					{
						continue;
					}
					int next = (cy + dy) * Width + cx + dx;
					if (!m_Open[next] || closed[next] || (dx && dy &&
						(!m_Open[cy * Width + cx + dx] || !m_Open[(cy + dy) * Width + cx])))
					{
						continue;
					}
					Vec2 point = Center(cx + dx, cy + dy);
					float moveCost = dx && dy ? 1.4142f : 1.0f;
					moveCost *= Road(point) ? 0.82f : 1.1f;
					if (cautious && cameraActive && Distance(point, Vec2(240, 160)) < 24)
					{
						moveCost += 4;
					}
					float possible = cost[current] + moveCost;
					if (possible < cost[next])
					{
						cost[next] = possible;
						previous[next] = current;
						float heuristic = Distance(point, Center(last % Width, last / Width)) / CellSize * 0.75f;
						frontier.push({ next, possible + heuristic });
					}
				}
			}
		}
		if (last != first && previous[last] < 0)
		{
			return path;
		}
		for (int at = last; at != first && at >= 0; at = previous[at])
		{
			path.push_back(Center(at % Width, at / Width));
		}
		std::reverse(path.begin(), path.end());
		if (path.empty() || ClearSegment(path.back(), destination))
		{
			path.push_back(destination);
		}
		return path;
	}
};

StoryWorld::StoryWorld() : m_Navigation(new Navigation())
{
}

StoryWorld::~StoryWorld() = default;

void StoryWorld::Reset(BlockedQuery blocked, SightQuery sight)
{
	m_Blocked = blocked;
	m_Sight = sight;
	m_Navigation->Build(blocked);
	m_Npcs.clear();
	m_Shots.clear();
	m_News.clear();
	m_NewsSerial = 0;
	m_Bag = BagHolder::PumpHouse;
	m_BagPosition = Vec2(290, 222);
	m_GameSeconds = 8 * 60 * 60;
	m_RealSeconds = 0;
	m_Karma = -10;
	m_Organization = 20;
	m_Residents = 0;
	m_Security = -10;
	m_Police = -35;
	m_PlayerKnowsBag = false;
	m_PlayerKnowsMove = false;
	m_PlayerKnowsDriver = false;
	m_PlayerKnowsCamera = false;
	m_PlayerKnowsLedger = false;
	m_MechanicWarned = false;
	m_SecurityKnowsBag = false;
	m_SecurityKnowsMove = false;
	m_SecurityFoundEmpty = false;
	m_ReporterContact = false;
	m_OrganizationHasCopy = false;
	m_PoliceHasCopy = false;
	m_ReporterHasCopy = false;
	m_DebtorSafe = false;
	m_DebtorReportActive = false;
	m_DebtorCaptured = false;
	m_OrganizationAlerted = false;
	m_HarborLedgerCopied = false;
	m_AuditStarted = false;
	m_AnnouncementDelayed = false;
	m_CameraDestroyed = false;
	m_CameraDisabled = false;
	m_SecurityLeadDelivered = false;
	m_GunIssued = false;
	m_MedicineStarted = false;
	m_MedicineDelivered = false;
	Log("The day begins. People are already at work.");
}

void StoryWorld::AddResident(int visualIndex, Vec2 position, StoryRole role)
{
	StoryNpc npc;
	npc.m_Id = visualIndex + 1;
	npc.m_VisualIndex = visualIndex;
	npc.m_Role = role;
	npc.m_Position = npc.m_Home = npc.m_Destination = position;
	npc.m_Visit = position;
	npc.m_Affinity = role == StoryRole::Mechanic ? 10 : role == StoryRole::Debtor ? -10 : 0;
	npc.m_KnowsBag = role == StoryRole::Mechanic;
	const ResidentProfile* profile = Profile(visualIndex);
	if (profile)
	{
		npc.m_Visit = profile->m_Visit;
		npc.m_Caution = profile->m_Caution;
		npc.m_Courage = profile->m_Courage;
		npc.m_Loyalty = profile->m_Loyalty;
		npc.m_ShiftStart = profile->m_ShiftStart;
		npc.m_ShiftEnd = profile->m_ShiftEnd;
		npc.m_KnowsBag = npc.m_KnowsBag || visualIndex == 4;
	}
	m_Npcs.push_back(npc);
}

const char* StoryWorld::ResidentName(int visualIndex)
{
	const ResidentProfile* profile = Profile(visualIndex);
	return profile ? profile->m_Name : nullptr;
}

void StoryWorld::AddGuard(int visualIndex, Vec2 position, StoryRole role)
{
	StoryNpc npc;
	npc.m_Id = 100 + visualIndex;
	npc.m_VisualIndex = visualIndex;
	npc.m_Guard = true;
	npc.m_Role = role;
	npc.m_Position = npc.m_Home = npc.m_Destination = position;
	npc.m_Visit = position;
	npc.m_Faction = role == StoryRole::GangCollector || role == StoryRole::GangLookout ? StoryFaction::Organization :
		role == StoryRole::WarehouseEnforcer || role == StoryRole::WarehouseRunner ? StoryFaction::Smugglers : StoryFaction::Security;
	npc.m_Affinity = npc.m_Faction == StoryFaction::Organization ? 10 :
		role == StoryRole::SecurityChief ? -25 : npc.m_Faction == StoryFaction::Smugglers ? -30 : -15;
	npc.m_Health = role == StoryRole::SecurityChief ? 100 : role == StoryRole::WarehouseEnforcer ? 90 :
		role == StoryRole::WarehouseRunner ? 65 : 75;
	npc.m_Courage = role == StoryRole::SecurityChief ? 80 : role == StoryRole::GangLookout ? 30 :
		role == StoryRole::WarehouseEnforcer ? 70 : role == StoryRole::WarehouseRunner ? 35 : 55;
	npc.m_Loyalty = role == StoryRole::SecurityChief ? 85 : role == StoryRole::GangLookout ? 35 : 60;
	npc.m_Caution = role == StoryRole::GangLookout ? 85 : 55;
	npc.m_KnowsBag = role == StoryRole::PumpGuard;
	m_Npcs.push_back(npc);
}

const StoryNpc* StoryWorld::Find(int npcId) const
{
	for (const StoryNpc& npc : m_Npcs)
	{
		if (npc.m_Id == npcId)
		{
			return &npc;
		}
	}
	return nullptr;
}

StoryNpc* StoryWorld::FindMutable(int npcId)
{
	for (StoryNpc& npc : m_Npcs)
	{
		if (npc.m_Id == npcId)
		{
			return &npc;
		}
	}
	return nullptr;
}

StoryNpc* StoryWorld::FindByVisual(bool guard, int visualIndex)
{
	for (StoryNpc& npc : m_Npcs)
	{
		if (npc.m_Guard == guard && npc.m_VisualIndex == visualIndex)
		{
			return &npc;
		}
	}
	return nullptr;
}

int StoryWorld::MinutesOfDay() const
{
	return int(m_GameSeconds / 60) % (24 * 60);
}

void StoryWorld::Log(const std::string& message)
{
	int minute = MinutesOfDay();
	std::ostringstream line;
	line << std::setfill('0') << std::setw(2) << minute / 60 << ':' << std::setw(2) << minute % 60 << "  " << message;
	m_News.push_back(line.str());
	++m_NewsSerial;
	if (m_News.size() > 24)
	{
		m_News.erase(m_News.begin());
	}
}

bool StoryWorld::AtDestination(const StoryNpc& npc, float radius) const
{
	return Distance(npc.m_Position, npc.m_Destination) <= radius;
}

void StoryWorld::SetDestination(StoryNpc& npc, Vec2 destination, StoryTask task, bool cautious)
{
	if (Distance(npc.m_Destination, destination) < 1.2f && npc.m_Task == task)
	{
		return;
	}
	npc.m_Task = task;
	npc.m_Destination = destination;
	npc.m_Path = m_Navigation->Find(npc.m_Position, destination, cautious, !m_CameraDisabled && !m_CameraDestroyed);
	npc.m_PathIndex = 0;
	npc.m_PathRetry = 8;
}

void StoryWorld::Move(StoryNpc& npc, float dt, bool cautious)
{
	if (npc.m_PathIndex >= npc.m_Path.size() && !AtDestination(npc) && npc.m_PathRetry <= 0)
	{
		npc.m_Path = m_Navigation->Find(npc.m_Position, npc.m_Destination, cautious, !m_CameraDisabled && !m_CameraDestroyed);
		npc.m_PathIndex = 0;
		npc.m_PathRetry = 8;
	}
	float speed = npc.m_Task == StoryTask::Pursue ? 6.2f : npc.m_Task == StoryTask::Retreat ? 5.4f :
		npc.m_Task == StoryTask::Flee ? 5.0f : npc.m_Task == StoryTask::Support ? 4.2f :
		npc.m_Guard ? 2.8f : 2.0f;
	float remaining = dt * speed;
	while (remaining > 0 && npc.m_PathIndex < npc.m_Path.size())
	{
		Vec2 target = npc.m_Path[npc.m_PathIndex];
		float distance = Distance(npc.m_Position, target);
		if (distance < 0.3f)
		{
			++npc.m_PathIndex;
			continue;
		}
		float step = (std::min)(distance, remaining);
		Vec2 heading = Direction(npc.m_Position, target);
		Vec2 next(npc.m_Position.x + heading.x * step, npc.m_Position.y + heading.y * step);
		if (m_Blocked(next, 0.65f))
		{
			npc.m_Path.clear();
			npc.m_PathIndex = 0;
			npc.m_PathRetry = 4;
			return;
		}
		npc.m_Position = next;
		remaining -= step;
		if (step + 0.01f >= distance)
		{
			++npc.m_PathIndex;
		}
	}
}

void StoryWorld::Schedule(StoryNpc& npc, Vec2 playerPosition)
{
	if (npc.m_Health <= 0 || npc.m_Detained || npc.m_Departed || npc.m_Alert == StoryAlert::Surrendered)
	{
		return;
	}
	if (!npc.m_Guard && npc.m_Task == StoryTask::Flee && npc.m_TravelTime > 0)
	{
		return;
	}
	int minute = MinutesOfDay();
	if (npc.m_Role == StoryRole::Mechanic)
	{
		if (m_Bag == BagHolder::Mechanic)
		{
			SetDestination(npc, Vec2(176, 95), StoryTask::HideBag, true);
			if (AtDestination(npc))
			{
				m_Bag = BagHolder::Hidden;
				m_BagPosition = npc.m_Position;
				Log("The mechanic hid the bag near the village hall.");
			}
		}
		else if (m_MechanicWarned && m_Bag == BagHolder::PumpHouse)
		{
			SetDestination(npc, m_BagPosition, StoryTask::HideBag, true);
			if (AtDestination(npc))
			{
				m_Bag = BagHolder::Mechanic;
				Log("The mechanic collected the bag before anyone else.");
			}
		}
		else
		{
			bool visiting = minute >= npc.m_ShiftEnd || (minute + npc.m_Id * 11) % 180 > 145;
			SetDestination(npc, visiting ? npc.m_Visit : npc.m_Home,
				visiting ? StoryTask::Visit : StoryTask::Work, npc.m_Caution > 70);
		}
		return;
	}
	if (npc.m_Role == StoryRole::Representative)
	{
		Vec2 visit = minute % 120 < 65 ? npc.m_Home : Vec2(236, 89);
		SetDestination(npc, visit, StoryTask::Visit, false);
		return;
	}
	if (npc.m_Role == StoryRole::Debtor)
	{
		if (m_DebtorSafe)
		{
			return;
		}
		if (npc.m_Task == StoryTask::Flee || minute >= 8 * 60 + 35)
		{
			SetDestination(npc, Vec2(196, 31), StoryTask::Flee, true);
			if (AtDestination(npc))
			{
				m_DebtorSafe = true;
				npc.m_Departed = true;
				Log("The driver escaped the village. His vehicle remains unaccounted for.");
			}
		}
		return;
	}
	if (npc.m_Role == StoryRole::Shopkeeper || npc.m_Role == StoryRole::Fisherman)
	{
		bool visiting = minute < npc.m_ShiftStart || minute >= npc.m_ShiftEnd ||
			(minute + npc.m_Id * 11) % 150 > 125;
		SetDestination(npc, visiting ? npc.m_Visit : npc.m_Home,
			visiting ? StoryTask::Visit : StoryTask::Work, npc.m_Caution > 70);
		return;
	}
	if (npc.m_Role == StoryRole::Resident)
	{
		bool visiting = minute < npc.m_ShiftStart || minute >= npc.m_ShiftEnd ||
			(minute + npc.m_Id * 13) % 130 > 92;
		Vec2 visit = Profile(npc.m_VisualIndex) ? npc.m_Visit : Vec2(188, 92);
		SetDestination(npc, visiting ? visit : npc.m_Home,
			visiting ? StoryTask::Visit : StoryTask::Work, npc.m_Caution > 70 || npc.m_Affinity < 0);
		return;
	}
	if (npc.m_Role == StoryRole::SecurityChief && m_SecurityKnowsBag && BagVisible())
	{
		Vec2 believedPosition = m_Bag == BagHolder::Hidden && !m_SecurityKnowsMove ? Vec2(290, 222) : m_BagPosition;
		SetDestination(npc, believedPosition, StoryTask::RecoverBag, false);
		if (AtDestination(npc) && Distance(npc.m_Position, m_BagPosition) < 3)
		{
			m_Bag = BagHolder::Security;
			Log("Security recovered the evidence bag.");
		}
		else if (AtDestination(npc) && m_Bag == BagHolder::Hidden && !m_SecurityFoundEmpty)
		{
			m_SecurityFoundEmpty = true;
			m_SecurityKnowsBag = false;
			Log("Security found an empty pump house and began asking witnesses.");
		}
		return;
	}
	if (npc.m_Role == StoryRole::GangCollector && m_DebtorReportActive && !m_DebtorSafe && !m_DebtorCaptured)
	{
		const StoryNpc* debtor = Find(25);
		if (debtor && !debtor->m_Departed && debtor->m_Health > 0)
		{
			SetDestination(npc, debtor->m_Position, StoryTask::Pursue, false);
			return;
		}
	}
	if (npc.m_TravelTime > 0 && AtDestination(npc))
	{
		return;
	}
	Vec2 patrol = PatrolPoint(npc);
	if (AtDestination(npc) && Distance(npc.m_Position, patrol) < 2.8f && npc.m_TravelTime <= 0)
	{
		++npc.m_PatrolStep;
		npc.m_TravelTime = 3 + npc.m_VisualIndex;
	}
	if (AtDestination(npc) && npc.m_TravelTime > 0)
	{
		return;
	}
	patrol = PatrolPoint(npc);
	SetDestination(npc, patrol, StoryTask::Patrol, false);
}

void StoryWorld::GuardThink(StoryNpc& npc, float dt, Vec2 playerPosition, bool playerArmed, float noise)
{
	if (!npc.m_Guard || npc.m_Health <= 0 || npc.m_Detained || npc.m_Alert == StoryAlert::Surrendered)
	{
		return;
	}
	float distance = Distance(npc.m_Position, playerPosition);
	float sightRange = npc.m_Role == StoryRole::GangLookout ? 35.0f : 28.0f;
	bool sees = distance < sightRange && m_Sight(npc.m_Position, playerPosition);
	bool restricted = npc.m_Faction == StoryFaction::Security ? playerPosition.x > 248 && playerPosition.y > 195 :
		npc.m_Faction == StoryFaction::Smugglers ? playerPosition.x > 285 && playerPosition.y > 116 && playerPosition.y < 174 :
		playerPosition.x < 115 && playerPosition.y > 65 && playerPosition.y < 112 && m_Organization < 0;
	bool factionHostile = npc.m_Faction == StoryFaction::Security ? m_Security < -30 :
		npc.m_Faction == StoryFaction::Organization ? m_Organization < 0 && m_OrganizationAlerted : false;
	if (npc.m_Alert == StoryAlert::CallingSupport)
	{
		if (npc.m_TravelTime <= 0)
		{
			CallSupport(npc);
			npc.m_Alert = sees ? StoryAlert::Hostile : StoryAlert::Searching;
		}
		return;
	}
	if (npc.m_Alert == StoryAlert::Retreating)
	{
		if (sees && distance < 18 && npc.m_Cooldown <= 0)
		{
			npc.m_Cooldown = 2.4f;
			m_Shots.push_back({ npc.m_VisualIndex, npc.m_Position, playerPosition });
		}
		if (AtDestination(npc) && distance > 24)
		{
			npc.m_Alert = StoryAlert::Routine;
			npc.m_SearchTime = 0;
			npc.m_SuspicionTime = 0;
			if (npc.m_SupportCooldown <= 0)
			{
				npc.m_SupportRequested = false;
			}
		}
		return;
	}
	if (sees && (playerArmed || restricted || factionHostile || (noise > 0 && distance < 18)))
	{
		npc.m_LastKnownPlayer = playerPosition;
		npc.m_SuspicionTime += dt;
		if (npc.m_Alert == StoryAlert::Routine)
		{
			npc.m_Alert = StoryAlert::Suspicious;
		}
		float relation = npc.m_Faction == StoryFaction::Security ? float(m_Security) :
			npc.m_Faction == StoryFaction::Organization ? float(m_Organization) : -10.0f;
		float tolerance = relation < -25 ? 0.6f : relation > 15 ? 1.5f : 1.0f;
		tolerance *= (std::max)(0.65f, 1.0f + npc.m_Affinity * 0.01f);
		float trigger = factionHostile || npc.m_Faction == StoryFaction::Smugglers && restricted ? 0.8f :
			playerArmed ? 1.0f : 3.0f;
		if (npc.m_SuspicionTime > trigger * tolerance &&
			distance < (playerArmed || factionHostile || npc.m_Faction == StoryFaction::Smugglers ? 21.0f : 9.0f))
		{
			npc.m_Alert = StoryAlert::Hostile;
		}
	}
	else if (npc.m_Alert == StoryAlert::Suspicious)
	{
		npc.m_SuspicionTime = (std::max)(0.0f, npc.m_SuspicionTime - dt);
		if (npc.m_SuspicionTime <= 0)
		{
			npc.m_Alert = StoryAlert::Routine;
		}
	}
	if (npc.m_Alert == StoryAlert::Hostile)
	{
		if (sees)
		{
			npc.m_LastKnownPlayer = playerPosition;
			npc.m_SearchTime = 0;
			float retreatThreshold = 25.0f + (70 - npc.m_Courage) * 0.35f;
			if (npc.m_Health < retreatThreshold)
			{
				npc.m_Alert = StoryAlert::Retreating;
				SetDestination(npc, RetreatPoint(npc), StoryTask::Retreat, true);
				Log("A wounded field combatant fell back toward an allied post.");
				return;
			}
			if (!npc.m_SupportRequested && npc.m_SupportCooldown <= 0 && distance < 20)
			{
				npc.m_Alert = StoryAlert::CallingSupport;
				npc.m_TravelTime = npc.m_Role == StoryRole::GangLookout ? 0.7f : 1.4f;
				npc.m_SupportCooldown = 35;
				return;
			}
			if (distance > 13 && (npc.m_PathIndex >= npc.m_Path.size() || Distance(npc.m_Destination, playerPosition) > 6))
			{
				SetDestination(npc, playerPosition, StoryTask::Search, false);
			}
			float attackRange = npc.m_Faction == StoryFaction::Smugglers ? 20.0f :
				npc.m_Faction == StoryFaction::Organization ? 23.0f : 27.0f;
			if (distance < attackRange && npc.m_Cooldown <= 0)
			{
				npc.m_Cooldown = npc.m_Role == StoryRole::SecurityChief ? 1.3f :
					npc.m_Role == StoryRole::GangLookout ? 2.1f : 1.7f;
				m_Shots.push_back({ npc.m_VisualIndex, npc.m_Position, playerPosition });
			}
		}
		else
		{
			npc.m_Alert = StoryAlert::Searching;
			npc.m_SearchTime = 0;
			SetDestination(npc, npc.m_LastKnownPlayer, StoryTask::Search, false);
		}
	}
	else if (npc.m_Alert == StoryAlert::Searching)
	{
		if (sees)
		{
			npc.m_Alert = StoryAlert::Hostile;
		}
		else
		{
			npc.m_SearchTime += dt;
			if (npc.m_SearchTime > 12)
			{
				npc.m_Alert = StoryAlert::Routine;
				npc.m_SuspicionTime = 0;
				if (npc.m_SupportCooldown <= 0)
				{
					npc.m_SupportRequested = false;
				}
				SetDestination(npc, npc.m_Home, StoryTask::Return, false);
			}
		}
	}
}

void StoryWorld::CallSupport(StoryNpc& npc)
{
	npc.m_SupportRequested = true;
	if (npc.m_Faction == StoryFaction::Organization)
	{
		m_OrganizationAlerted = true;
	}
	int responders = 0;
	for (StoryNpc& other : m_Npcs)
	{
		if (&other == &npc || other.m_Faction != npc.m_Faction || !other.m_Guard || other.m_Health <= 0 ||
			other.m_Detained || other.m_Departed || other.m_Alert == StoryAlert::Surrendered ||
			other.m_Alert == StoryAlert::Retreating || other.m_Alert == StoryAlert::Hostile ||
			other.m_Alert == StoryAlert::CallingSupport ||
			(other.m_Loyalty < 40 && other.m_Health < 60) || Distance(other.m_Position, npc.m_Position) > 65)
		{
			continue;
		}
		other.m_LastKnownPlayer = npc.m_LastKnownPlayer;
		other.m_SearchTime = 0;
		other.m_Alert = StoryAlert::Searching;
		SetDestination(other, npc.m_LastKnownPlayer, StoryTask::Support, false);
		++responders;
	}
	Log(responders > 0 ? "A field unit called nearby allies to the last known position." :
		"A field unit called for support, but no ally was close enough to answer.");
}

void StoryWorld::ReactResident(StoryNpc& npc, Vec2 playerPosition, bool playerArmed)
{
	if (npc.m_Guard || npc.m_Health <= 0 || npc.m_Departed || npc.m_Detained || !playerArmed ||
		npc.m_Caution < 65 || npc.m_Task == StoryTask::Flee ||
		Distance(npc.m_Position, playerPosition) > 9 || !m_Sight(npc.m_Position, playerPosition))
	{
		return;
	}
	npc.m_TravelTime = 12;
	npc.m_Alert = StoryAlert::Suspicious;
	SetDestination(npc, CivilianSafePoint(npc.m_Position, playerPosition), StoryTask::Flee, true);
}

void StoryWorld::Tick(float dt, Vec2 playerPosition, bool playerArmed, float noise, bool cameraActive)
{
	if (dt <= 0)
	{
		return;
	}
	m_RealSeconds += dt;
	m_GameSeconds += dt * 10;
	m_Shots.clear();
	RemoteEvents();
	for (StoryNpc& npc : m_Npcs)
	{
		npc.m_Cooldown = (std::max)(0.0f, npc.m_Cooldown - dt);
		npc.m_TravelTime = (std::max)(0.0f, npc.m_TravelTime - dt);
		npc.m_PathRetry = (std::max)(0.0f, npc.m_PathRetry - dt);
		npc.m_SupportCooldown = (std::max)(0.0f, npc.m_SupportCooldown - dt);
		if (npc.m_SupportCooldown <= 0 && npc.m_Alert == StoryAlert::Routine)
		{
			npc.m_SupportRequested = false;
		}
		if (!npc.m_Guard && npc.m_Task == StoryTask::Flee && npc.m_TravelTime <= 0 && npc.m_Alert == StoryAlert::Suspicious)
		{
			npc.m_Alert = StoryAlert::Routine;
		}
		ReactResident(npc, playerPosition, playerArmed);
		GuardThink(npc, dt, playerPosition, playerArmed, noise);
		if (npc.m_Alert != StoryAlert::Hostile && npc.m_Alert != StoryAlert::Searching &&
			npc.m_Alert != StoryAlert::CallingSupport && npc.m_Alert != StoryAlert::Retreating)
		{
			Schedule(npc, playerPosition);
		}
		if (npc.m_Health > 0 && !npc.m_Detained && !npc.m_Departed && npc.m_Alert != StoryAlert::Surrendered &&
			npc.m_Alert != StoryAlert::CallingSupport)
		{
			Move(npc, dt, npc.m_Role == StoryRole::Mechanic || npc.m_Role == StoryRole::Debtor);
			if (!npc.m_Guard && npc.m_Alert == StoryAlert::Hostile && npc.m_Task == StoryTask::Flee && AtDestination(npc))
			{
				npc.m_Departed = true;
				Log("An injured resident fled the village.");
			}
		}
	}
	StoryNpc* debtor = FindMutable(25);
	StoryNpc* collector = FindMutable(105);
	if (debtor && collector && collector->m_Health > 0 && !collector->m_Detained && m_DebtorReportActive &&
		!debtor->m_Departed && !m_DebtorSafe && debtor->m_TravelTime <= 0 &&
		Distance(debtor->m_Position, collector->m_Position) < 3.5f)
	{
		debtor->m_Departed = true;
		debtor->m_Detained = true;
		m_DebtorCaptured = true;
		Log("The organization caught the driver before he could leave.");
	}
	StoryNpc* mechanic = FindMutable(1);
	StoryNpc* representative = FindMutable(4);
	StoryNpc* chief = FindMutable(103);
	if (!m_MechanicWarned && mechanic && representative && chief && m_SecurityKnowsBag &&
		Distance(representative->m_Position, chief->m_Position) < 15 &&
		Distance(representative->m_Position, mechanic->m_Position) < 45)
	{
		m_MechanicWarned = true;
		Log("A resident warned the mechanic about the security search.");
	}
	if (mechanic && chief && m_Bag == BagHolder::Mechanic && m_SecurityKnowsBag &&
		Distance(mechanic->m_Position, chief->m_Position) < 18 && m_Sight(chief->m_Position, mechanic->m_Position))
	{
		m_SecurityKnowsMove = true;
	}
	if (m_Bag == BagHolder::Mechanic && mechanic)
	{
		m_BagPosition = mechanic->m_Position;
	}
	if (cameraActive && Distance(playerPosition, Vec2(240, 160)) < 14 && m_Sight(Vec2(240, 160), playerPosition))
	{
		StoryNpc* gate = FindMutable(100);
		if (gate && gate->m_Alert == StoryAlert::Routine && playerArmed)
		{
			gate->m_Alert = StoryAlert::Suspicious;
			gate->m_LastKnownPlayer = playerPosition;
		}
	}
}

void StoryWorld::RemoteEvents()
{
	int minute = MinutesOfDay();
	if (!m_OrganizationAlerted && m_DebtorSafe && m_Organization < 0 && minute >= 8 * 60 + 12)
	{
		m_OrganizationAlerted = true;
		Log("The organization learned that the driver left by the southbound road.");
	}
	if (!m_MechanicWarned && minute >= 8 * 60 + 4)
	{
		StoryNpc* mechanic = FindMutable(1);
		StoryNpc* customer = FindMutable(19);
		if (mechanic && mechanic->m_Health > 0 && customer && customer->m_Health > 0 &&
			!customer->m_Departed && Distance(mechanic->m_Position, customer->m_Position) < 55)
		{
			m_MechanicWarned = true;
			customer->m_Reported = true;
			Log("A customer warned the mechanic that security was watching the pump house.");
		}
	}
	if (!m_SecurityLeadDelivered && minute >= 8 * 60 + 18)
	{
		m_SecurityLeadDelivered = true;
		m_SecurityKnowsBag = true;
		StoryNpc* chief = FindMutable(103);
		if (chief)
		{
			chief->m_KnowsBag = true;
		}
		Log("Security received a lead pointing toward the pump house.");
	}
	if (!m_HarborLedgerCopied && minute >= 9 * 60)
	{
		m_HarborLedgerCopied = true;
		Log("A dock worker copied a disputed cargo ledger.");
	}
	if (!m_AuditStarted && m_PoliceHasCopy && minute >= 9 * 60 + 15)
	{
		m_AuditStarted = true;
		Log("Internal affairs opened a new review of the seized weapons.");
	}
	if (!m_AnnouncementDelayed && m_ReporterHasCopy && minute >= 10 * 60)
	{
		m_AnnouncementDelayed = true;
		Log("The redevelopment announcement was delayed after a reporter asked for records.");
	}
}

void StoryWorld::HearGunshot(Vec2 position)
{
	for (StoryNpc& npc : m_Npcs)
	{
		if (npc.m_Guard && npc.m_Health > 0 && Distance(npc.m_Position, position) < 46)
		{
			npc.m_Alert = StoryAlert::Hostile;
			npc.m_LastKnownPlayer = position;
			npc.m_SearchTime = 0;
		}
		else if (!npc.m_Guard && npc.m_Health > 0 && !npc.m_Departed && npc.m_Courage < 70 &&
			npc.m_Task != StoryTask::Flee && Distance(npc.m_Position, position) < 30)
		{
			npc.m_Alert = StoryAlert::Suspicious;
			npc.m_TravelTime = 12;
			SetDestination(npc, CivilianSafePoint(npc.m_Position, position), StoryTask::Flee, true);
		}
	}
	Log("A shot was heard near the reservoir.");
}

void StoryWorld::CameraChanged(bool destroyed)
{
	if (destroyed)
	{
		m_CameraDestroyed = true;
		m_Security -= 3;
		Log("The roadside camera was destroyed.");
	}
	else
	{
		m_CameraDisabled = true;
		Log("The roadside camera stopped reporting.");
	}
}

bool StoryWorld::TakeBag(Vec2 playerPosition)
{
	if (!BagVisible() || Distance(playerPosition, m_BagPosition) > 4)
	{
		return false;
	}
	m_Bag = BagHolder::Player;
	m_PlayerKnowsBag = true;
	Log("The player took the evidence bag.");
	return true;
}

void StoryWorld::HitPerson(bool guard, int visualIndex, int damage, bool nonlethal, Vec2 attacker)
{
	StoryNpc* npc = FindByVisual(guard, visualIndex);
	if (!npc || npc->m_Health <= 0 || npc->m_Detained || npc->m_Departed)
	{
		return;
	}
	bool selfDefense = guard && (npc->m_Alert == StoryAlert::Hostile || npc->m_Alert == StoryAlert::Searching ||
		npc->m_Alert == StoryAlert::CallingSupport || npc->m_Alert == StoryAlert::Retreating);
	npc->m_Health = (std::max)(0.0f, npc->m_Health - damage);
	npc->m_Affinity -= 20;
	npc->m_Alert = npc->m_Health > 0 ? StoryAlert::Hostile : StoryAlert::Down;
	npc->m_LastKnownPlayer = attacker;
	npc->m_Nonlethal = nonlethal && npc->m_Health <= 0;
	if (!guard && npc->m_Health > 0)
	{
		SetDestination(*npc, Vec2(196, 31), StoryTask::Flee, true);
	}
	if (npc->m_Health > 0 && npc->m_Health <= 35 && guard && npc->m_Faction == StoryFaction::Security)
	{
		int allies = 0;
		for (const StoryNpc& other : m_Npcs)
		{
			if (&other != npc && other.m_Guard && other.m_Faction == npc->m_Faction && other.m_Health > 0 &&
				Distance(other.m_Position, npc->m_Position) < 20)
			{
				++allies;
			}
		}
		if (allies == 0)
		{
			npc->m_Alert = StoryAlert::Surrendered;
			Log("An isolated guard surrendered.");
		}
	}
	if (npc->m_Health <= 0)
	{
		if (npc->m_Role == StoryRole::Mechanic && m_Bag == BagHolder::Mechanic)
		{
			m_Bag = BagHolder::Hidden;
			m_BagPosition = npc->m_Position;
		}
		if (npc->m_Role == StoryRole::SecurityChief && m_Bag == BagHolder::Security)
		{
			m_Bag = BagHolder::Hidden;
			m_BagPosition = npc->m_Position;
		}
		Log(guard ? (nonlethal ? "A field combatant was incapacitated." : "A field combatant was killed.") :
			"A resident was injured or killed.");
	}
	m_Karma += selfDefense ? (nonlethal ? 1 : 0) : guard ? (nonlethal ? -1 : -4) : -15;
	bool witnessed = false;
	bool securityInformed = false;
	bool organizationInformed = false;
	for (StoryNpc& other : m_Npcs)
	{
		if (&other != npc && other.m_Health > 0 && Distance(other.m_Position, npc->m_Position) < 22 &&
			m_Sight(other.m_Position, npc->m_Position))
		{
			witnessed = true;
			if (other.m_Guard)
			{
				other.m_Reported = true;
				other.m_Alert = StoryAlert::Hostile;
				other.m_LastKnownPlayer = attacker;
				securityInformed = securityInformed || other.m_Faction == StoryFaction::Security;
				organizationInformed = organizationInformed || other.m_Faction == StoryFaction::Organization;
				if (other.m_Faction == StoryFaction::Organization)
				{
					m_OrganizationAlerted = true;
				}
			}
			else
			{
				if (!guard)
				{
					other.m_Affinity -= 5;
				}
				if (other.m_Loyalty >= 70)
				{
					other.m_Reported = true;
					securityInformed = true;
				}
			}
		}
	}
	if (witnessed)
	{
		m_Residents -= guard ? 0 : 20;
		if (securityInformed && (!guard || npc->m_Faction == StoryFaction::Security))
		{
			m_Security -= guard ? 8 : 2;
		}
		if (guard && npc->m_Faction == StoryFaction::Organization && organizationInformed)
		{
			m_Organization -= 8;
		}
	}
}

bool StoryWorld::SubdueGuard(int visualIndex)
{
	StoryNpc* npc = FindByVisual(true, visualIndex);
	if (!npc || npc->m_Alert != StoryAlert::Surrendered)
	{
		return false;
	}
	npc->m_Detained = true;
	npc->m_Nonlethal = true;
	npc->m_Health = 0;
	npc->m_Alert = StoryAlert::Down;
	if (npc->m_Role == StoryRole::SecurityChief && m_Bag == BagHolder::Security)
	{
		m_Bag = BagHolder::Hidden;
		m_BagPosition = npc->m_Position;
	}
	m_Karma += 2;
	Log("A surrendering guard was restrained without lethal force.");
	return true;
}

std::vector<StoryDialogueOption> StoryWorld::Options(int npcId) const
{
	std::vector<StoryDialogueOption> options;
	const StoryNpc* npc = Find(npcId);
	if (!npc || npc->m_Health <= 0 || npc->m_Detained || npc->m_Departed || npc->m_Alert == StoryAlert::Hostile ||
		npc->m_Alert == StoryAlert::CallingSupport || npc->m_Alert == StoryAlert::Retreating)
	{
		return options;
	}
	switch (npc->m_Role)
	{
	case StoryRole::Mechanic:
		options = { { '1', "Ask about the bag" }, { '2', "Warn him about the search" },
			{ '3', m_GunIssued ? "Ask what he knows now" : "Ask to borrow a pistol" }, { '4', "Leave" } };
		break;
	case StoryRole::Representative:
		options = { { '1', "Ask about the camera" }, { '2', "Discuss the security team" },
			{ '3', "Ask for a reporter contact" }, { '4', "Leave" } };
		break;
	case StoryRole::Debtor:
		options = { { '1', "Ask about the missing vehicle" }, { '2', "Offer a way out" },
			{ '3', "Tell the organization where he is" }, { '4', "Leave" } };
		break;
	case StoryRole::Shopkeeper:
		options = { { '1', "Ask about a medicine delivery" }, { '2', "Ask for local news" }, { '4', "Leave" } };
		break;
	case StoryRole::Fisherman:
		options = { { '1', "Ask for a quiet route" }, { '2', "Deliver the medicine" }, { '4', "Leave" } };
		break;
	case StoryRole::SecurityChief:
		options = { { '1', "Ask who ordered the search" }, { '2', "Offer to withdraw" },
			{ '3', m_Bag == BagHolder::Security ? "Ask to take the bag" : "Show the evidence bag" }, { '4', "Leave" } };
		break;
	case StoryRole::GateGuard:
	case StoryRole::PumpGuard:
	case StoryRole::TrailGuard:
	case StoryRole::RovingGuard:
		options = { { '1', "Explain your presence" }, { '2', "Ask about the patrol" }, { '4', "Leave" } };
		break;
	case StoryRole::GangCollector:
		options = { { '1', "Ask about the missing driver" }, { '2', "Discuss your standing" },
			{ '3', "Ask what the organization wants" }, { '4', "Leave" } };
		break;
	case StoryRole::GangLookout:
		options = { { '1', "Ask what he watches" }, { '2', "Ask about the south road" },
			{ '3', "Ask for a warning" }, { '4', "Leave" } };
		break;
	case StoryRole::WarehouseEnforcer:
	case StoryRole::WarehouseRunner:
		options = { { '1', "Ask about the warehouse" }, { '2', "Offer to leave" },
			{ '3', "Ask about the cargo" }, { '4', "Leave" } };
		break;
	default:
		{
			const ResidentProfile* profile = Profile(npc->m_VisualIndex);
			options = profile ? std::vector<StoryDialogueOption>{ { '1', "Ask about their work" },
				{ '2', "Ask what they have heard" }, { '3', profile->m_LeadLabel }, { '4', "Leave" } } :
				std::vector<StoryDialogueOption>{ { '1', "Ask what happened today" },
				{ '2', "Ask about the reservoir" }, { '4', "Leave" } };
		}
		break;
	}
	return options;
}

std::string StoryWorld::Greeting(int npcId) const
{
	const StoryNpc* npc = Find(npcId);
	if (!npc)
	{
		return "No one is here.";
	}
	if (npc->m_Alert == StoryAlert::Surrendered)
	{
		return "Do not shoot. I am putting my weapon down.";
	}
	if (!npc->m_Guard && m_Residents < -15)
	{
		return "People saw what happened. Give me a reason to speak with you.";
	}
	switch (npc->m_Role)
	{
	case StoryRole::Mechanic:
		return m_Bag == BagHolder::PumpHouse ? "That bag is becoming a problem for this shop." : "The bag is gone. Tell me what you know.";
	case StoryRole::Representative:
		return "People here have homes. The city calls them development sites.";
	case StoryRole::Debtor:
		return "If the organization sent you, keep your voice down.";
	case StoryRole::SecurityChief:
		return "This is a controlled search. What are you doing here?";
	case StoryRole::GateGuard:
	case StoryRole::PumpGuard:
	case StoryRole::TrailGuard:
	case StoryRole::RovingGuard:
		return "Stop there. State your business.";
	case StoryRole::GangCollector:
		return "The organization sent me to settle a debt. Do not make this loud.";
	case StoryRole::GangLookout:
		return "I watch the road. I also remember who asks too many questions.";
	case StoryRole::WarehouseEnforcer:
	case StoryRole::WarehouseRunner:
		return "This warehouse is occupied. Talk from the public road.";
	default:
		{
			const ResidentProfile* profile = Profile(npc->m_VisualIndex);
			return profile && profile->m_Caution > 70 ? "I am working. Keep your questions brief." :
				profile ? "I can tell you what I actually saw." : "What do you need?";
		}
	}
}

std::string StoryWorld::Choose(int npcId, char option)
{
	StoryNpc* npc = FindMutable(npcId);
	if (!npc || npc->m_Health <= 0 || npc->m_Detained || npc->m_Departed || npc->m_Alert == StoryAlert::Hostile ||
		npc->m_Alert == StoryAlert::CallingSupport || npc->m_Alert == StoryAlert::Retreating)
	{
		return "The conversation is no longer possible.";
	}
	if (option == '4')
	{
		return "You end the conversation.";
	}
	switch (npc->m_Role)
	{
	case StoryRole::Mechanic:
		if (option == '1')
		{
			m_PlayerKnowsBag = true;
			if (m_Bag == BagHolder::Hidden)
			{
				m_PlayerKnowsMove = true;
			}
			return m_Bag == BagHolder::PumpHouse ? "I last saw it by the pump house, south wall. That was before the guards arrived." :
				m_Bag == BagHolder::Hidden ? "I moved it toward the village hall. I did not want it at the reservoir." :
				"I no longer have it. Find out who came through the pump house.";
		}
		if (option == '2')
		{
			if (!m_MechanicWarned)
			{
				m_MechanicWarned = true;
				npc->m_Trust += 4;
				m_Residents += 2;
				Log("The mechanic was warned about the security search.");
			}
			return "Then I cannot leave the bag out there. I will move it if I can reach it.";
		}
		if (option == '3')
		{
			if (!m_GunIssued)
			{
				if (m_Residents < -15 || npc->m_Trust < -5)
				{
					return "You threatened people here. I cannot hand you a gun.";
				}
				m_GunIssued = true;
				return "Take my spare pistol. Please keep it holstered near the houses.";
			}
			return "A driver left the bag. He looked like he had not slept in days.";
		}
		break;
	case StoryRole::Representative:
		if (option == '1')
		{
			return "That camera reports residents as suspects. The control box is beside the road.";
		}
		if (option == '2')
		{
			m_MechanicWarned = true;
			return "They have been circling the pump house. I will tell the mechanic to be careful.";
		}
		if (option == '3')
		{
			m_ReporterContact = true;
			return "The reporter is Yun Seojin. Give her a document, not just a rumor. Her number is in your phone.";
		}
		break;
	case StoryRole::Debtor:
		if (option == '1')
		{
			return "The car went past the police storehouse and the docks. I drove it. I did not load it.";
		}
		if (option == '2')
		{
			if (npc->m_Trust >= 8 && npc->m_Task == StoryTask::Flee)
			{
				return "The southern route is still my plan. Stop drawing attention to me.";
			}
			npc->m_Task = StoryTask::Flee;
			SetDestination(*npc, Vec2(196, 31), StoryTask::Flee, true);
			npc->m_Trust += 8;
			m_Organization -= 25;
			Log("The player helped the driver evade the organization.");
			return "I will take the southern stop. Do not tell the organization where I went.";
		}
		if (option == '3')
		{
			if (!m_DebtorReportActive)
			{
				m_Organization += 5;
				m_DebtorReportActive = true;
				npc->m_TravelTime = 6;
			}
			SetDestination(*npc, Vec2(196, 31), StoryTask::Flee, true);
			Log("The driver's location was given to the organization.");
			return "You gave them my location? I have to leave before their people arrive.";
		}
		break;
	case StoryRole::Shopkeeper:
		if (option == '1')
		{
			m_MedicineStarted = true;
			return "Please take this medicine to the fisherman near the reservoir.";
		}
		if (option == '2')
		{
			return "A driver has been sleeping in the old motel. Security passed twice this morning.";
		}
		break;
	case StoryRole::Fisherman:
		if (option == '1')
		{
			return "The western bank connects to the back of the pump house. Keep clear of the water.";
		}
		if (option == '2')
		{
			if (m_MedicineStarted && !m_MedicineDelivered)
			{
				m_MedicineDelivered = true;
				m_Residents += 5;
				m_Karma += 2;
				Log("Medicine reached the fisherman.");
				return "Thank you. Tell the shopkeeper I got it. Take these first-aid supplies.";
			}
			return "I am waiting for medicine from the shop.";
		}
		break;
	case StoryRole::SecurityChief:
		if (option == '1')
		{
			return "The company ordered a recovery. They did not tell me why the item matters.";
		}
		if (option == '2')
		{
			npc->m_Affinity += 2;
			return "Leave the restricted area and my team will hold fire.";
		}
		if (option == '3')
		{
			if (m_Bag == BagHolder::Security && (m_Police > -20 || npc->m_Trust > 10))
			{
				m_Bag = BagHolder::Player;
				m_PlayerKnowsBag = true;
				Log("The security chief released the bag after a formal challenge.");
				return "You have enough official backing. I will record this handover.";
			}
			if (m_Bag == BagHolder::Security)
			{
				return "Show me authority from internal affairs, or the bag stays with my team.";
			}
			if (m_Bag == BagHolder::Player)
			{
				m_Bag = BagHolder::Security;
				m_Security += 10;
				Log("The player handed the evidence bag to security.");
				return "I will log the handover. You should leave before my employer asks more questions.";
			}
			return "I have not seen you with the bag. Do not claim what you cannot show.";
		}
		break;
	case StoryRole::GateGuard:
	case StoryRole::PumpGuard:
	case StoryRole::TrailGuard:
	case StoryRole::RovingGuard:
		if (option == '1')
		{
			npc->m_SuspicionTime = 0;
			npc->m_Alert = StoryAlert::Routine;
			return "Stay on the public path. The pump house is restricted.";
		}
		if (option == '2')
		{
			return "We are checking the pump station and the road camera. That is all I can say.";
		}
		break;
	case StoryRole::GangCollector:
		if (option == '1')
		{
			return m_DebtorCaptured ? "We have the driver. His car is still missing." :
				m_DebtorSafe ? "He left before I reached him. Somebody helped." :
				"Minseok owes the organization a vehicle and an explanation.";
		}
		if (option == '2')
		{
			if (m_Organization < 0)
			{
				return "Your recent choices cost the organization. Words will not erase that.";
			}
			npc->m_Trust = (std::max)(npc->m_Trust, 2);
			return "Keep business away from the families here and we can talk.";
		}
		if (option == '3')
		{
			return "Find the missing vehicle. Do not start a gunfight at the motel.";
		}
		break;
	case StoryRole::GangLookout:
		if (option == '1')
		{
			return "The cafe road, the southbound stop and anyone following the driver.";
		}
		if (option == '2')
		{
			return "The southern road is open, but the security camera sees its junction.";
		}
		if (option == '3')
		{
			if (m_Organization < 0)
			{
				return "I do not warn people who work against us.";
			}
			m_PlayerKnowsDriver = true;
			return "The driver keeps checking the motel and the southbound stop.";
		}
		break;
	case StoryRole::WarehouseEnforcer:
	case StoryRole::WarehouseRunner:
		if (option == '1')
		{
			return "Private cargo. I guard the loading side, not the owner's books.";
		}
		if (option == '2')
		{
			npc->m_SuspicionTime = 0;
			npc->m_Alert = StoryAlert::Routine;
			return "Then leave the loading yard now. The public road is west.";
		}
		if (option == '3')
		{
			return "The boxes arrived with different numbers from the manifest. Ask a dock worker.";
		}
		break;
	default:
		{
			const ResidentProfile* profile = Profile(npc->m_VisualIndex);
			if (profile)
			{
				if (option == '1')
				{
					return profile->m_WorkLine;
				}
				if (option == '2')
				{
					return profile->m_RumorLine;
				}
				if (option == '3')
				{
					if (m_Residents < -15 && npc->m_Caution >= 70)
					{
						return "People here were hurt. I will not give you another person's business.";
					}
					if (npc->m_Trust < 2)
					{
						npc->m_Trust += 2;
					}
					if (profile->m_Lead == 'b' && npc->m_KnowsBag && !m_PlayerKnowsBag)
					{
						m_PlayerKnowsBag = true;
						Log("A local witness gave the player a pump house lead.");
					}
					else if (profile->m_Lead == 'd' && !m_PlayerKnowsDriver)
					{
						m_PlayerKnowsDriver = true;
						Log("The player learned where the missing driver was last seen.");
					}
					else if (profile->m_Lead == 'c' && !m_PlayerKnowsCamera)
					{
						m_PlayerKnowsCamera = true;
						Log("A resident described the roadside camera and its faulty reports.");
					}
					else if (profile->m_Lead == 'l' && !m_PlayerKnowsLedger)
					{
						m_PlayerKnowsLedger = true;
						Log("A dock worker described a discrepancy in the cargo ledger.");
					}
					else if (profile->m_Lead == 'r' && !m_ReporterContact)
					{
						m_ReporterContact = true;
						Log("The player received the reporter's contact from a resident.");
					}
					return profile->m_LeadLine;
				}
			}
		}
		if (option == '1')
		{
			return "I heard a vehicle went toward the reservoir. I did not see who drove it.";
		}
		if (option == '2')
		{
			return "The road is watched. The western alley is quieter but takes longer.";
		}
		break;
	}
	return "There is nothing more to say about that.";
}

std::vector<StoryDialogueOption> StoryWorld::PhoneOptions() const
{
	std::vector<StoryDialogueOption> options = { { '1', "Call organization handler" }, { '2', "Contact internal affairs" } };
	if (m_ReporterContact)
	{
		options.push_back({ '3', "Contact reporter Yun Seojin" });
	}
	options.push_back({ '4', "Put away phone" });
	return options;
}

std::string StoryWorld::Phone(char option)
{
	if (option == '4')
	{
		return "You put away the phone.";
	}
	if (option == '2' && m_Bag == BagHolder::Security && m_PlayerKnowsBag && m_Police <= -20)
	{
		m_Police += 20;
		Log("Internal affairs requested the security team's evidence custody record.");
		return "Inspector: Ask the chief for the bag. I have requested the custody record.";
	}
	if (m_Bag != BagHolder::Player)
	{
		return "You can call, but you have no evidence drive to send. No one acts on a claim alone.";
	}
	if (option == '1' && !m_OrganizationHasCopy)
	{
		m_OrganizationHasCopy = true;
		m_Organization += 10;
		Log("The organization received a copy of the police evidence.");
		return "Handler: Good. We have a copy. Others will start looking for the original.";
	}
	if (option == '2' && !m_PoliceHasCopy)
	{
		m_PoliceHasCopy = true;
		m_Police += 12;
		Log("Internal affairs received a copy of the police evidence.");
		return "Inspector: I will compare this with the seizure records. Keep the original safe.";
	}
	if (option == '3' && m_ReporterContact && !m_ReporterHasCopy)
	{
		m_ReporterHasCopy = true;
		m_Residents += 5;
		Log("A reporter received a copy of the police evidence.");
		return "Reporter: I need another source before publishing. Do not promise me an ending.";
	}
	return "That contact already has what you can send.";
}

std::string StoryWorld::Lead() const
{
	if (m_Bag == BagHolder::Player)
	{
		return "Evidence in hand. C: contact a faction, or speak to people here.";
	}
	if (m_Bag == BagHolder::Security)
	{
		return "Security has the bag. Ask its chief or investigate the empty station.";
	}
	if (m_Bag == BagHolder::Mechanic)
	{
		return "The mechanic has moved the bag. Find him before the search team does.";
	}
	if (m_PlayerKnowsBag)
	{
		return m_Bag == BagHolder::Hidden && m_PlayerKnowsMove ? "The bag moved toward the village hall." :
			"Last confirmed lead: the pump house by the reservoir.";
	}
	return "Ask around: the mechanic knows about a bag; a driver is hiding nearby.";
}

bool StoryWorld::Save(std::ostream& output) const
{
	output << "STORYWORLD 6\n";
	output << m_GameSeconds << ' ' << m_RealSeconds << ' ' << int(m_Bag) << ' ' << m_BagPosition.x << ' ' << m_BagPosition.y << '\n';
	output << m_Karma << ' ' << m_Organization << ' ' << m_Residents << ' ' << m_Security << ' ' << m_Police << '\n';
	output << m_PlayerKnowsBag << ' ' << m_PlayerKnowsMove << ' ' << m_PlayerKnowsDriver << ' '
		<< m_PlayerKnowsCamera << ' ' << m_PlayerKnowsLedger << ' ' << m_MechanicWarned << ' ' << m_SecurityKnowsBag << ' '
		<< m_SecurityKnowsMove << ' ' << m_SecurityFoundEmpty << ' ' << m_ReporterContact << ' '
		<< m_OrganizationHasCopy << ' ' << m_PoliceHasCopy << ' ' << m_ReporterHasCopy << ' ' << m_DebtorSafe << ' '
		<< m_DebtorReportActive << ' '
		<< m_DebtorCaptured << ' ' << m_OrganizationAlerted << ' ' << m_HarborLedgerCopied << ' ' << m_AuditStarted << ' ' << m_AnnouncementDelayed << ' '
		<< m_CameraDestroyed << ' ' << m_CameraDisabled << ' ' << m_SecurityLeadDelivered << ' ' << m_GunIssued << ' '
		<< m_MedicineStarted << ' ' << m_MedicineDelivered << '\n';
	output << m_Npcs.size() << '\n';
	for (const StoryNpc& npc : m_Npcs)
	{
		output << npc.m_Id << ' ' << npc.m_VisualIndex << ' ' << npc.m_Guard << ' ' << int(npc.m_Faction) << ' ' << int(npc.m_Role) << ' '
			<< int(npc.m_Task) << ' ' << int(npc.m_Alert) << ' ' << npc.m_Position.x << ' ' << npc.m_Position.y << ' '
			<< npc.m_Home.x << ' ' << npc.m_Home.y << ' ' << npc.m_Destination.x << ' ' << npc.m_Destination.y << ' '
			<< npc.m_Visit.x << ' ' << npc.m_Visit.y << ' '
			<< npc.m_LastKnownPlayer.x << ' ' << npc.m_LastKnownPlayer.y << ' ' << npc.m_Health << ' ' << npc.m_Cooldown << ' '
			<< npc.m_SearchTime << ' ' << npc.m_SuspicionTime << ' ' << npc.m_TravelTime << ' ' << npc.m_SupportCooldown << ' '
			<< npc.m_Affinity << ' ' << npc.m_Trust << ' ' << npc.m_Caution << ' ' << npc.m_Courage << ' '
			<< npc.m_Loyalty << ' ' << npc.m_ShiftStart << ' ' << npc.m_ShiftEnd << ' ' << npc.m_PatrolStep << ' '
			<< npc.m_KnowsBag << ' ' << npc.m_Reported << ' ' << npc.m_Detained << ' ' << npc.m_Departed << ' '
			<< npc.m_Nonlethal << ' ' << npc.m_SupportRequested << '\n';
	}
	output << m_NewsSerial << ' ' << m_News.size() << '\n';
	for (const std::string& line : m_News)
	{
		output << line << '\n';
	}
	return bool(output);
}

bool StoryWorld::Load(std::istream& input)
{
	std::string title;
	int version = 0;
	if (!(input >> title >> version) || title != "STORYWORLD" || version != 6)
	{
		return false;
	}
	int holder = 0;
	if (!(input >> m_GameSeconds >> m_RealSeconds >> holder >> m_BagPosition.x >> m_BagPosition.y) || holder < 0 || holder > 4 ||
		!std::isfinite(m_GameSeconds) || !std::isfinite(m_RealSeconds) || m_GameSeconds < 0 || m_RealSeconds < 0 ||
		!std::isfinite(m_BagPosition.x) || !std::isfinite(m_BagPosition.y) ||
		m_BagPosition.x < 3 || m_BagPosition.x > 357 || m_BagPosition.y < 3 || m_BagPosition.y > 277)
	{
		return false;
	}
	m_Bag = BagHolder(holder);
	if (!(input >> m_Karma >> m_Organization >> m_Residents >> m_Security >> m_Police >> m_PlayerKnowsBag >> m_PlayerKnowsMove
		>> m_PlayerKnowsDriver >> m_PlayerKnowsCamera >> m_PlayerKnowsLedger
		>> m_MechanicWarned >> m_SecurityKnowsBag >> m_SecurityKnowsMove >> m_SecurityFoundEmpty
		>> m_ReporterContact >> m_OrganizationHasCopy >> m_PoliceHasCopy >> m_ReporterHasCopy
		>> m_DebtorSafe >> m_DebtorReportActive >> m_DebtorCaptured >> m_OrganizationAlerted
		>> m_HarborLedgerCopied >> m_AuditStarted >> m_AnnouncementDelayed
		>> m_CameraDestroyed >> m_CameraDisabled >> m_SecurityLeadDelivered >> m_GunIssued >> m_MedicineStarted >> m_MedicineDelivered))
	{
		return false;
	}
	size_t count = 0;
	if (!(input >> count) || count > 128)
	{
		return false;
	}
	std::vector<StoryNpc> loaded;
	for (size_t i = 0; i < count; ++i)
	{
		StoryNpc npc;
		int faction = 0;
		int role = 0;
		int task = 0;
		int alert = 0;
		if (!(input >> npc.m_Id >> npc.m_VisualIndex >> npc.m_Guard >> faction >> role >> task >> alert
			>> npc.m_Position.x >> npc.m_Position.y >> npc.m_Home.x >> npc.m_Home.y
			>> npc.m_Destination.x >> npc.m_Destination.y >> npc.m_Visit.x >> npc.m_Visit.y
			>> npc.m_LastKnownPlayer.x >> npc.m_LastKnownPlayer.y
			>> npc.m_Health >> npc.m_Cooldown >> npc.m_SearchTime >> npc.m_SuspicionTime >> npc.m_TravelTime
			>> npc.m_SupportCooldown >> npc.m_Affinity >> npc.m_Trust >> npc.m_Caution >> npc.m_Courage
			>> npc.m_Loyalty >> npc.m_ShiftStart >> npc.m_ShiftEnd >> npc.m_PatrolStep >> npc.m_KnowsBag >> npc.m_Reported
			>> npc.m_Detained >> npc.m_Departed >> npc.m_Nonlethal >> npc.m_SupportRequested) ||
			faction < 0 || faction > 3 || role < 0 || role > 14 || task < 0 || task > 10 || alert < 0 || alert > 7 ||
			!std::isfinite(npc.m_Position.x) || !std::isfinite(npc.m_Position.y) ||
			!std::isfinite(npc.m_Visit.x) || !std::isfinite(npc.m_Visit.y) ||
			!std::isfinite(npc.m_Health) || !std::isfinite(npc.m_SupportCooldown) ||
			npc.m_Health < 0 || npc.m_Health > 100 || npc.m_Position.x < 3 || npc.m_Position.x > 357 ||
			npc.m_Position.y < 3 || npc.m_Position.y > 277 || npc.m_Caution < 0 || npc.m_Caution > 100 ||
			npc.m_Courage < 0 || npc.m_Courage > 100 || npc.m_Loyalty < 0 || npc.m_Loyalty > 100 ||
			npc.m_ShiftStart < 0 || npc.m_ShiftStart > 1440 || npc.m_ShiftEnd < 0 || npc.m_ShiftEnd > 1440)
		{
			return false;
		}
		npc.m_Faction = StoryFaction(faction);
		npc.m_Role = StoryRole(role);
		npc.m_Task = StoryTask(task);
		npc.m_Alert = StoryAlert(alert);
		npc.m_Path = m_Navigation->Find(npc.m_Position, npc.m_Destination, false, !m_CameraDisabled && !m_CameraDestroyed);
		loaded.push_back(npc);
	}
	size_t newsCount = 0;
	if (!(input >> m_NewsSerial >> newsCount) || newsCount > 24)
	{
		return false;
	}
	input.ignore((std::numeric_limits<std::streamsize>::max)(), '\n');
	std::vector<std::string> news;
	for (size_t i = 0; i < newsCount; ++i)
	{
		std::string line;
		if (!std::getline(input, line))
		{
			return false;
		}
		news.push_back(line);
	}
	m_Npcs.swap(loaded);
	m_News.swap(news);
	m_Shots.clear();
	return true;
}
