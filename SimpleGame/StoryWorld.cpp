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
			{ "장성호 / 정비공", Vec2(236, 89), 7 * 60, 19 * 60, 80, 45, 65, 'b',
				"차를 고치는 일을 해. 마지막으로 온 운전사가 가방 하나를 숨겨 달라더군.", "경비 차량들이 펌프장 주변을 맴돌고 있어.", "가방을 어디에 뒀는지 묻기", "마지막으로 본 건 펌프장이야." },
			{ "문가영 / 상점 주인", Vec2(188, 92), 7 * 60, 20 * 60, 65, 45, 75, 'n',
				"청구서가 늦게 와도 가게에선 마을에 필요한 물건을 댑니다.", "요즘은 먹을 것보다 약을 먼저 찾더라고요.", "누가 도움이 필요한지 묻기", "어부에게 약이 필요해요." },
			{ "고재필 / 어부", Vec2(188, 193), 5 * 60, 15 * 60, 70, 55, 60, 'c',
				"길이 붐비기 전에 저수지를 둘러봐요.", "카메라가 보는 건 물가가 아니라 도로예요.", "카메라에 관해 묻기", "제어함은 남쪽 도로 옆에 있어요." },
			{ "배정희 / 마을 대표", Vec2(236, 89), 8 * 60, 21 * 60, 65, 75, 90, 'r',
				"회사가 말을 바꾸기 전에 공지문과 관련자 이름을 모으고 있어요.", "이주를 두고 의견이 갈리지만, 감시에 동의한 주민은 없어요.", "기자를 소개해 달라고 하기", "윤서진 기자는 자료부터 확인하고 기사를 써요." },
			{ "김대호 / 배달원", Vec2(290, 222), 6 * 60, 17 * 60, 75, 35, 45, 'b',
				"정비소에서 저수지까지 소포를 배달해요.", "운전사 한 명이 펌프장 근처에 어두운색 가방을 놓고 갔어요.", "배달 경로에 관해 묻기", "펌프장 옆에서 가방을 봤어요. 이후론 가까이 안 갔고요." },
			{ "윤애리 / 진료소 보조원", Vec2(236, 98), 7 * 60, 19 * 60, 85, 65, 80, 'n',
				"붕대를 배달하고 환자 명단을 관리해요.", "주택가에서 싸움이라도 나면 해 지기 전에 진료소가 꽉 찰 거예요.", "누가 치료가 필요한지 묻기", "어부가 가게에서 보낼 약을 기다리고 있어요." },
			{ "임하늘 / 부두 노동자", Vec2(188, 92), 8 * 60, 16 * 60, 50, 70, 70, 'l',
				"화물 인수증을 대조하러 부두에서 왔어요.", "창고 물량이 트럭 적재 목록과 안 맞아요.", "화물 장부에 관해 묻기", "오늘 부두 직원 한 명이 문제의 장부를 복사하고 있어요." },
			{ "서민지 / 자원봉사자", Vec2(188, 92), 8 * 60, 18 * 60, 65, 75, 85, 'd',
				"걸어서 떠나기 어려운 분들께 차편을 구해 드려요.", "모텔에 있는 누군가가 남쪽행 버스를 계속 확인하더라고요.", "운전사에 관해 묻기", "불안해 보이는 운전사가 오래된 모텔 근처에 묵고 있어요." },
			{ "박선우 / 카페 직원", Vec2(188, 92), 6 * 60, 22 * 60, 45, 40, 60, 'r',
				"카페에서 오가는 얘기가 시의회보다 많죠.", "기자가 카메라 기록을 믿을 만한지 묻더군요.", "기자의 연락처 묻기", "윤서진 기자가 자료 가진 사람은 연락하라고 번호를 남겼어요." },
			{ "최진 / 택시 기사", Vec2(196, 31), 5 * 60, 19 * 60, 70, 55, 45, 'd',
				"정류장이랑 진료소, 오래된 모텔을 오가며 택시를 몰아요.", "어떤 손님이 현금을 내고 큰길은 피해 달라더군요.", "손님에 관해 묻기", "모텔 근처에서 내려 남쪽 출구를 지켜보더라고요." },
			{ "임소라 / 어업 보조원", Vec2(160, 202), 5 * 60, 14 * 60, 60, 60, 55, 's',
				"그물을 손보고 서쪽 둑을 살펴요.", "경비들이 교대해도 펌프장을 비워 두진 않아요.", "순찰에 관해 묻기", "한 명은 정문에 남고 다른 한 명은 둑을 돌아요." },
			{ "남혁 / 채소 상인", Vec2(188, 92), 6 * 60, 15 * 60, 40, 50, 75, 'n',
				"매일 아침 농가에서 채소를 가져와요.", "회관 회의 결과에 따라 납품을 계속할 수 있을지 정해질지도 몰라요.", "회의에 관해 묻기", "배정희 대표가 집집마다 의견을 받고 있어요." },
			{ "고은미 / 모텔 주인", Vec2(196, 31), 7 * 60, 23 * 60, 80, 50, 55, 'd',
				"모텔을 운영해요. 손님은 방값을 내는 거지 심문을 받으러 오는 게 아니잖아요.", "손님 한 분이 잠도 못 자고 짐을 계속 싸 둬요.", "불안해하는 손님에 관해 묻기", "민석이라고 하더군요. 방 번호는 알려 드릴 수 없어요." },
			{ "주현 / 교사", Vec2(188, 92), 8 * 60, 17 * 60, 65, 65, 85, 'c',
				"임시 교실에서 학생들을 가르쳐요.", "지난주엔 카메라가 허수아비를 사람으로 기록했어요.", "잘못된 기록에 관해 묻기", "배정희 대표가 카메라 민원 사본을 보관하고 있어요." },
			{ "백지수 / 무전기 기술자", Vec2(240, 160), 9 * 60, 19 * 60, 60, 55, 55, 'c',
				"이 골짜기까지 신호가 닿는 무전기를 수리해요.", "카메라에 전원이 들어와도 통신이 돼야 영상을 보내죠.", "카메라 통신에 관해 묻기", "길가 제어함은 총을 쏘지 않고도 끌 수 있어요." },
			{ "조대용 / 측량기사", Vec2(298, 132), 8 * 60, 18 * 60, 55, 35, 90, 's',
				"재개발 시공사에서 맡긴 부지 측량을 합니다.", "회사는 재개발 발표 전에 펌프장을 비우려 해요.", "누가 경비를 보냈는지 묻기", "회수 명령은 회사에서 내렸어요. 마을 쪽은 아니고요." },
			{},
			{},
			{ "강지은 / 부품 손님", Vec2(202, 54), 8 * 60, 16 * 60, 50, 45, 50, 's',
				"성호 씨 정비소에서 교체 부품을 받아야 해요.", "아침밥 먹기 전에 경비가 저수지 얘기를 물었어요.", "무슨 말을 들었는지 묻기", "펌프장 얘기는 했지만 가방은 못 봤어요." },
			{}, {}, {}, {}, {},
			{ "오민석 / 운전사", Vec2(196, 31), 0, 24 * 60, 95, 25, 85, 'd',
				"난 운전만 했어요. 무슨 짐을 실을지는 내가 정하지 않았다고요.", "조직에서 누군가 날 찾고 있어요.", "차량에 관해 묻기", "차는 경찰 창고와 부두를 지나갔어요." }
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
		options = { { '1', "가방에 관해 묻기" }, { '2', "수색에 관해 경고하기" },
			{ '3', m_GunIssued ? "새로 알아낸 것이 있는지 묻기" : "권총을 빌려 달라고 하기" }, { '4', "대화 끝내기" } };
		break;
	case StoryRole::Representative:
		options = { { '1', "카메라에 관해 묻기" }, { '2', "경비대에 관해 묻기" },
			{ '3', "기자의 연락처 묻기" }, { '4', "대화 끝내기" } };
		break;
	case StoryRole::Debtor:
		options = { { '1', "사라진 차량에 관해 묻기" }, { '2', "탈출 경로 제안하기" },
			{ '3', "조직에 운전사의 위치 알리기" }, { '4', "대화 끝내기" } };
		break;
	case StoryRole::Shopkeeper:
		options = { { '1', "약 배달에 관해 묻기" }, { '2', "동네 소식 묻기" }, { '4', "대화 끝내기" } };
		break;
	case StoryRole::Fisherman:
		options = { { '1', "눈에 띄지 않는 길 묻기" }, { '2', "약 전달하기" }, { '4', "대화 끝내기" } };
		break;
	case StoryRole::SecurityChief:
		options = { { '1', "누가 수색을 지시했는지 묻기" }, { '2', "물러나겠다고 하기" },
			{ '3', m_Bag == BagHolder::Security ? "가방을 넘겨 달라고 하기" : "증거 가방 보여주기" }, { '4', "대화 끝내기" } };
		break;
	case StoryRole::GateGuard:
	case StoryRole::PumpGuard:
	case StoryRole::TrailGuard:
	case StoryRole::RovingGuard:
		options = { { '1', "여기 온 이유 설명하기" }, { '2', "순찰에 관해 묻기" }, { '4', "대화 끝내기" } };
		break;
	case StoryRole::GangCollector:
		options = { { '1', "사라진 운전사에 관해 묻기" }, { '2', "조직 내 평판에 관해 묻기" },
			{ '3', "조직이 원하는 것 묻기" }, { '4', "대화 끝내기" } };
		break;
	case StoryRole::GangLookout:
		options = { { '1', "무엇을 감시하는지 묻기" }, { '2', "남쪽 도로에 관해 묻기" },
			{ '3', "위험하면 알려 달라고 하기" }, { '4', "대화 끝내기" } };
		break;
	case StoryRole::WarehouseEnforcer:
	case StoryRole::WarehouseRunner:
		options = { { '1', "창고에 관해 묻기" }, { '2', "떠나겠다고 하기" },
			{ '3', "화물에 관해 묻기" }, { '4', "대화 끝내기" } };
		break;
	default:
		{
			const ResidentProfile* profile = Profile(npc->m_VisualIndex);
			options = profile ? std::vector<StoryDialogueOption>{ { '1', "하는 일에 관해 묻기" },
				{ '2', "들은 소문 묻기" }, { '3', profile->m_LeadLabel }, { '4', "대화 끝내기" } } :
				std::vector<StoryDialogueOption>{ { '1', "오늘 무슨 일이 있었는지 묻기" },
				{ '2', "저수지에 관해 묻기" }, { '4', "대화 끝내기" } };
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
		return "아무도 없습니다.";
	}
	if (npc->m_Alert == StoryAlert::Surrendered)
	{
		return "쏘지 마. 무기 내려놓을게.";
	}
	if (!npc->m_Guard && m_Residents < -15)
	{
		return "사람들이 무슨 일이 있었는지 다 봤어요. 내가 왜 당신과 얘기해야 하죠?";
	}
	switch (npc->m_Role)
	{
	case StoryRole::Mechanic:
		return m_Bag == BagHolder::PumpHouse ? "그 가방 때문에 정비소가 곤란해지고 있어." : "가방이 사라졌어. 아는 거 있으면 말해 봐.";
	case StoryRole::Representative:
		return "여긴 사람들이 사는 곳이에요. 시에서는 개발 부지라고 부르지만요.";
	case StoryRole::Debtor:
		return "조직에서 보냈으면 목소리 좀 낮춰요.";
	case StoryRole::SecurityChief:
		return "통제 구역을 수색 중입니다. 여기 무슨 일입니까?";
	case StoryRole::GateGuard:
	case StoryRole::PumpGuard:
	case StoryRole::TrailGuard:
	case StoryRole::RovingGuard:
		return "거기 멈추세요. 용건이 뭡니까?";
	case StoryRole::GangCollector:
		return "조직에서 빚 정리하라고 보냈어. 소란 피우지 마.";
	case StoryRole::GangLookout:
		return "도로를 지켜봐. 질문이 너무 많은 얼굴도 기억하고.";
	case StoryRole::WarehouseEnforcer:
	case StoryRole::WarehouseRunner:
		return "이 창고는 사용 중입니다. 할 말이 있으면 도로에서 하세요.";
	default:
		{
			const ResidentProfile* profile = Profile(npc->m_VisualIndex);
			return profile && profile->m_Caution > 70 ? "일하는 중이에요. 질문은 짧게 해 주세요." :
				profile ? "직접 본 건 말해 줄 수 있어요." : "무슨 일이세요?";
		}
	}
}

std::string StoryWorld::Choose(int npcId, char option)
{
	StoryNpc* npc = FindMutable(npcId);
	if (!npc || npc->m_Health <= 0 || npc->m_Detained || npc->m_Departed || npc->m_Alert == StoryAlert::Hostile ||
		npc->m_Alert == StoryAlert::CallingSupport || npc->m_Alert == StoryAlert::Retreating)
	{
		return "더 이상 대화할 수 없습니다.";
	}
	if (option == '4')
	{
		return "대화를 끝냈습니다.";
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
			return m_Bag == BagHolder::PumpHouse ? "펌프장 남쪽 담장에서 마지막으로 봤어. 경비가 오기 전 얘기지만." :
				m_Bag == BagHolder::Hidden ? "마을회관 쪽으로 옮겼어. 저수지에 두기엔 불안해서." :
				"이젠 나한테 없어. 누가 펌프장에 들렀는지 알아봐.";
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
			return "그럼 가방을 거기 둘 수는 없겠군. 손에 닿으면 옮겨 놓을게.";
		}
		if (option == '3')
		{
			if (!m_GunIssued)
			{
				if (m_Residents < -15 || npc->m_Trust < -5)
				{
					return "여기 사람들을 위협했잖아. 총을 내줄 수는 없어.";
				}
				m_GunIssued = true;
				return "여분 권총을 가져가. 집 근처에선 꺼내지 말고.";
			}
			return "어떤 운전사가 가방을 놓고 갔어. 며칠은 못 잔 얼굴이더군.";
		}
		break;
	case StoryRole::Representative:
		if (option == '1')
		{
			return "저 카메라는 주민들을 용의자로 보고해요. 제어함은 도로 옆에 있어요.";
		}
		if (option == '2')
		{
			m_MechanicWarned = true;
			return "그 사람들이 펌프장 주변을 돌고 있어요. 정비공한테 조심하라고 할게요.";
		}
		if (option == '3')
		{
			m_ReporterContact = true;
			return "윤서진 기자예요. 소문만 전하지 말고 자료를 건네세요. 전화기에 번호를 넣어 뒀어요.";
		}
		break;
	case StoryRole::Debtor:
		if (option == '1')
		{
			return "차는 경찰 창고랑 부두를 지나갔어요. 운전은 내가 했지만 짐은 내가 싣지 않았어요.";
		}
		if (option == '2')
		{
			if (npc->m_Trust >= 8 && npc->m_Task == StoryTask::Flee)
			{
				return "난 여전히 남쪽으로 갈 생각이에요. 더는 나한테 이목을 끌지 말아요.";
			}
			npc->m_Task = StoryTask::Flee;
			SetDestination(*npc, Vec2(196, 31), StoryTask::Flee, true);
			npc->m_Trust += 8;
			m_Organization -= 25;
			Log("The player helped the driver evade the organization.");
			return "남쪽 정류장으로 갈게요. 조직에 내가 어디 갔는지 말하지 마요.";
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
			return "내 위치를 넘겼어요? 조직원이 오기 전에 떠나야 해요.";
		}
		break;
	case StoryRole::Shopkeeper:
		if (option == '1')
		{
			m_MedicineStarted = true;
			return "저수지 근처에 있는 어부에게 이 약 좀 전해 주세요.";
		}
		if (option == '2')
		{
			return "오래된 모텔에 운전사 한 명이 묵고 있어요. 오늘 아침 경비가 두 번이나 지나갔고요.";
		}
		break;
	case StoryRole::Fisherman:
		if (option == '1')
		{
			return "서쪽 둑이 펌프장 뒤로 이어져요. 물가에서 떨어져서 가세요.";
		}
		if (option == '2')
		{
			if (m_MedicineStarted && !m_MedicineDelivered)
			{
				m_MedicineDelivered = true;
				m_Residents += 5;
				m_Karma += 2;
				Log("Medicine reached the fisherman.");
				return "고마워요. 가게 주인한테 약 받았다고 전해 주세요. 이 구급약은 가져가세요.";
			}
			return "가게에서 보내 줄 약을 기다리고 있어요.";
		}
		break;
	case StoryRole::SecurityChief:
		if (option == '1')
		{
			return "회사가 물건을 회수하라고 지시했습니다. 중요한 이유는 알려 주지 않았고요.";
		}
		if (option == '2')
		{
			npc->m_Affinity += 2;
			return "통제 구역을 벗어나면 우리 팀은 사격하지 않겠습니다.";
		}
		if (option == '3')
		{
			if (m_Bag == BagHolder::Security && (m_Police > -20 || npc->m_Trust > 10))
			{
				m_Bag = BagHolder::Player;
				m_PlayerKnowsBag = true;
				Log("The security chief released the bag after a formal challenge.");
				return "공식 권한이 확인됐습니다. 인계 사실을 기록하겠습니다.";
			}
			if (m_Bag == BagHolder::Security)
			{
				return "감찰팀 권한을 증명해 주세요. 그전까지는 우리가 가방을 보관합니다.";
			}
			if (m_Bag == BagHolder::Player)
			{
				m_Bag = BagHolder::Security;
				m_Security += 10;
				Log("The player handed the evidence bag to security.");
				return "인계 사실을 기록하겠습니다. 회사에서 더 캐묻기 전에 떠나시죠.";
			}
			return "당신이 가방을 가지고 있는 걸 못 봤습니다. 보여줄 수 있을 때 얘기하시죠.";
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
			return "통행로를 벗어나지 마세요. 펌프장은 출입 금지입니다.";
		}
		if (option == '2')
		{
			return "펌프장과 도로변 카메라를 확인 중입니다. 여기까지만 말씀드리죠.";
		}
		break;
	case StoryRole::GangCollector:
		if (option == '1')
		{
			return m_DebtorCaptured ? "운전사는 잡았어. 차는 아직 못 찾았고." :
				m_DebtorSafe ? "내가 도착하기 전에 떠났어. 누가 도와줬더군." :
				"민석은 조직에 차를 돌려주고 자초지종을 설명해야 해.";
		}
		if (option == '2')
		{
			if (m_Organization < 0)
			{
				return "최근 네 행동 때문에 조직이 손해를 봤어. 말로 해결될 일은 아니야.";
			}
			npc->m_Trust = (std::max)(npc->m_Trust, 2);
			return "여기 사는 가족들을 일에 끌어들이지 않으면 얘기해 보지.";
		}
		if (option == '3')
		{
			return "없어진 차를 찾아. 모텔에서 총질은 하지 말고.";
		}
		break;
	case StoryRole::GangLookout:
		if (option == '1')
		{
			return "카페 앞 도로랑 남쪽행 정류장, 그리고 운전사를 미행하는 사람들을 보고 있어.";
		}
		if (option == '2')
		{
			return "남쪽 도로는 열려 있어. 다만 교차로는 경비 카메라에 잡혀.";
		}
		if (option == '3')
		{
			if (m_Organization < 0)
			{
				return "우리한테 등 돌린 사람까지 챙겨 주진 않아.";
			}
			m_PlayerKnowsDriver = true;
			return "운전사가 모텔이랑 남쪽행 정류장을 계속 살피고 있어.";
		}
		break;
	case StoryRole::WarehouseEnforcer:
	case StoryRole::WarehouseRunner:
		if (option == '1')
		{
			return "민간 화물입니다. 제 일은 하역장을 지키는 거지 주인 장부를 보는 게 아닙니다.";
		}
		if (option == '2')
		{
			npc->m_SuspicionTime = 0;
			npc->m_Alert = StoryAlert::Routine;
			return "그럼 지금 하역장을 나가세요. 일반 도로는 서쪽에 있습니다.";
		}
		if (option == '3')
		{
			return "도착한 상자 번호가 적재 목록과 달랐습니다. 부두 직원한테 물어보세요.";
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
						return "여기 사람들이 다쳤어요. 다른 사람 일까지 당신한테 알려 주지는 않겠어요.";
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
			return "차 한 대가 저수지로 갔다는 얘기는 들었어요. 누가 몰았는지는 못 봤고요.";
		}
		if (option == '2')
		{
			return "도로는 감시 중이에요. 서쪽 골목은 눈에 덜 띄지만 시간이 더 걸려요.";
		}
		break;
	}
	return "그 얘기는 더 할 말이 없어요.";
}

std::vector<StoryDialogueOption> StoryWorld::PhoneOptions() const
{
	std::vector<StoryDialogueOption> options = { { '1', "조직 연락책에게 전화" }, { '2', "경찰 감찰팀에 연락" } };
	if (m_ReporterContact)
	{
		options.push_back({ '3', "윤서진 기자에게 연락" });
	}
	options.push_back({ '4', "전화기 넣기" });
	return options;
}

std::string StoryWorld::Phone(char option)
{
	if (option == '4')
	{
		return "전화기를 넣었습니다.";
	}
	if (option == '2' && m_Bag == BagHolder::Security && m_PlayerKnowsBag && m_Police <= -20)
	{
		m_Police += 20;
		Log("Internal affairs requested the security team's evidence custody record.");
		return "감찰관: 경비대장에게 가방을 달라고 하세요. 증거 보관 기록은 제가 요청해 뒀습니다.";
	}
	if (m_Bag != BagHolder::Player)
	{
		return "전화는 할 수 있지만 보낼 증거 드라이브가 없습니다. 말만으로 움직일 사람은 없습니다.";
	}
	if (option == '1' && !m_OrganizationHasCopy)
	{
		m_OrganizationHasCopy = true;
		m_Organization += 10;
		Log("The organization received a copy of the police evidence.");
		return "연락책: 좋아. 사본은 받았어. 이제 다른 놈들이 원본을 찾기 시작하겠군.";
	}
	if (option == '2' && !m_PoliceHasCopy)
	{
		m_PoliceHasCopy = true;
		m_Police += 12;
		Log("Internal affairs received a copy of the police evidence.");
		return "감찰관: 압수 기록과 대조해 보겠습니다. 원본은 잘 보관하세요.";
	}
	if (option == '3' && m_ReporterContact && !m_ReporterHasCopy)
	{
		m_ReporterHasCopy = true;
		m_Residents += 5;
		Log("A reporter received a copy of the police evidence.");
		return "기자: 기사를 내기 전에 다른 취재원이 필요해요. 결말은 아직 장담하지 마세요.";
	}
	return "그 연락처에는 보낼 수 있는 자료를 이미 전달했습니다.";
}

std::string StoryWorld::Lead() const
{
	if (m_Bag == BagHolder::Player)
	{
		return "증거를 확보했습니다. C로 세력에 연락하거나 주변 사람과 대화하세요.";
	}
	if (m_Bag == BagHolder::Security)
	{
		return "경비대가 가방을 가지고 있습니다. 경비대장에게 묻거나 빈 펌프장을 조사하세요.";
	}
	if (m_Bag == BagHolder::Mechanic)
	{
		return "정비공이 가방을 옮겼습니다. 수색대보다 먼저 정비공을 찾으세요.";
	}
	if (m_PlayerKnowsBag)
	{
		return m_Bag == BagHolder::Hidden && m_PlayerKnowsMove ? "가방이 마을회관 쪽으로 옮겨졌습니다." :
			"마지막으로 확인된 단서: 저수지 옆 펌프장.";
	}
	return "주변에 물어보세요. 정비공이 가방에 대해 알고 있고, 운전사 한 명이 근처에 숨어 있습니다.";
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
