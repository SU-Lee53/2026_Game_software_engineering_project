#include "stdafx.h"
#include "StoryWorld.h"
#include "CityLayout.h"
#include "KoreanText.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iterator>
#include <limits>
#include <queue>
#include <sstream>

namespace
{
	const CargoManifest NightCargo = {{
		{ '5', "배관", 4, 4 },
		{ '6', "펌프 부품", 8, 6 },
		{ '7', "전선", 3, 3 }
	}};

	enum class CargoDocument { Ledger, Receipt };

	std::string CargoCounts(CargoDocument document)
	{
		std::ostringstream text;
		text << (document == CargoDocument::Ledger ? "장부" : "인수표");
		for (const CargoEntry& cargo : NightCargo)
		{
			text << "   " << cargo.m_Name << ' ' << (document == CargoDocument::Ledger ? cargo.m_Ledger : cargo.m_Receipt) << "상자";
		}
		return text.str();
	}

	const Vec2 PumpHouse(290, 222);
	const Vec2 VillageHall(176, 95);
	constexpr char MechanicHidBag[] = "The mechanic hid the bag near the village hall.";
	constexpr char MechanicCollectedBag[] = "The mechanic collected the bag before anyone else.";
	constexpr char SecurityRecoveredBag[] = "Security recovered the evidence bag.";
	constexpr char SecurityFoundEmpty[] = "Security found an empty pump house and began asking witnesses.";
	constexpr char ResidentWarnedMechanic[] = "A resident warned the mechanic about the security search.";
	constexpr char CustomerWarnedMechanic[] = "A customer warned the mechanic that security was watching the pump house.";
	constexpr char SecurityReceivedLead[] = "Security received a lead pointing toward the pump house.";
	constexpr float RunningStepDistance = 4.0f;
	constexpr float FootstepHearingRadius = 10.0f;
	constexpr float CanHearingRadius = 20.0f;
	constexpr int DockWorkerIndex = 6;
	constexpr int ParcelCourierIndex = 4;
	constexpr int ParcelRecipientIndex = 22;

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
		return StoryWorld::OnRoad(p) || (p.x < 360 && p.y < 280 &&
			(std::abs(p.x - 208) < 15 || std::abs(p.x - 144) < 10 ||
			std::abs(p.y - 80) < 10 || std::abs(p.y - 184) < 10 ||
			(p.x > 178 && p.y > 172) || (p.x > 130 && p.x < 244 && p.y < 76)));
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

// Save files identify a pickup by its index. Append future sites at the end.
const std::array<Vec2, 14> StoryWorld::CanSites = {{
	Vec2(197, 32),   // Old Town bus stop
	Vec2(165, 61),   // Cafe side wall
	Vec2(243, 105),  // Store service alley
	Vec2(159, 196),  // Reservoir bench
	Vec2(266, 209),  // Approach to the pump house
	Vec2(246, 296),  // Workshop entrance
	Vec2(78, 523),   // Ironworks workers' canteen
	Vec2(38, 514),   // Ironworks bus shelter
	Vec2(649, 343),  // Central Market cafe
	Vec2(695, 466),  // Market bus shelter
	Vec2(1232, 391), // Harbor fish market
	Vec2(1209, 119), // Harbor dock office
	Vec2(1126, 713), // Highland bus stop
	Vec2(1304, 797)  // Highland cooperative
}};

struct StoryWorld::Navigation
{
	static const int CellSize = 4;
	static const int Width = int(MapWidth) / CellSize;
	static const int Height = int(MapHeight) / CellSize;
	std::vector<unsigned char> m_Open;
	std::vector<unsigned char> m_Road;
	std::vector<signed char> m_Areas;
	mutable std::vector<unsigned char> m_EdgeKnown;
	mutable std::vector<unsigned char> m_EdgeOpen;
	mutable std::vector<unsigned char> m_LocalEdges;
	BlockedQuery m_Blocked;

	void Build(BlockedQuery blocked)
	{
		m_Blocked = blocked;
		m_Open.resize(Width * Height);
		m_Road.resize(Width * Height);
		m_Areas.resize(Width * Height);
		m_EdgeKnown.assign(Width * Height, 0);
		m_EdgeOpen.assign(Width * Height, 0);
		m_LocalEdges.assign(Width * Height, 0);
		for (int y = 0; y < Height; ++y)
		{
			for (int x = 0; x < Width; ++x)
			{
				m_Open[y * Width + x] = !blocked(Center(x, y), 0.8f);
				m_Road[y * Width + x] = Road(Center(x, y));
				m_Areas[y * Width + x] = static_cast<signed char>(CityLayout::DistrictAt(Center(x, y)));
			}
		}
	}

	Vec2 Center(int x, int y) const
	{
		return Vec2((x + 0.5f) * CellSize, (y + 0.5f) * CellSize);
	}

	int Closest(Vec2 point, int territory = -1) const
	{
		int x = Limit(int(point.x / CellSize), 0, Width - 1);
		int y = Limit(int(point.y / CellSize), 0, Height - 1);
		int candidate = y * Width + x;
		if (m_Open[candidate] && (territory < 0 || m_Areas[candidate] == territory) && ClearSegment(point, Center(x, y), territory))
		{
			return candidate;
		}
		float best = (std::numeric_limits<float>::max)();
		int found = -1;
		// Entrances lie on nearby sidewalks; do not scan the entire expanded map.
		for (int dy = -4; dy <= 4; ++dy)
		{
			for (int dx = -4; dx <= 4; ++dx)
			{
				int column = x + dx;
				int row = y + dy;
				if (column < 0 || column >= Width || row < 0 || row >= Height || !m_Open[row * Width + column] ||
					(territory >= 0 && m_Areas[row * Width + column] != territory))
				{
					continue;
				}
				float distance = Distance(point, Center(column, row));
				if (distance < best && ClearSegment(point, Center(column, row), territory))
				{
					best = distance;
					found = row * Width + column;
				}
			}
		}
		return found;
	}

	bool ClearSegment(Vec2 from, Vec2 to, int territory = -1) const
	{
		float distance = Distance(from, to);
		int steps = (std::max)(1, int(std::ceil(distance / 1.5f)));
		for (int step = 1; step <= steps; ++step)
		{
			float t = float(step) / steps;
			Vec2 point(from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t);
			if ((territory >= 0 && CityLayout::DistrictAt(point) != territory) || m_Blocked(point, 0.7f))
			{
				return false;
			}
		}
		return true;
	}

	bool EdgeOpen(int first, int next, int dx, int dy, int territory) const
	{
		int direction = (dy + 1) * 3 + dx + 1;
		if (direction > 4) --direction;
		unsigned char mask = static_cast<unsigned char>(1u << direction);
		unsigned char reverse = static_cast<unsigned char>(1u << (7 - direction));
		if (!(m_EdgeKnown[first] & mask))
		{
			Vec2 from = Center(first % Width, first / Width);
			Vec2 to = Center(next % Width, next / Width);
			m_EdgeKnown[first] |= mask;
			m_EdgeKnown[next] |= reverse;
			// Cell centres can miss narrow lamps and signs. Cache swept edges too,
			// so a blocked movement does not repeatedly choose the same crossing.
			if (ClearSegment(from, to))
			{
				m_EdgeOpen[first] |= mask;
				m_EdgeOpen[next] |= reverse;
				int area = m_Areas[first];
				bool local = area >= 0 && m_Areas[next] == area;
				for (int step = 1; step <= 4 && local; ++step)
				{
					float t = step * 0.25f;
					local = CityLayout::DistrictAt(Vec2(from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t)) == area;
				}
				if (local)
				{
					m_LocalEdges[first] |= mask;
					m_LocalEdges[next] |= reverse;
				}
			}
		}
		return (m_EdgeOpen[first] & mask) && (territory < 0 || (m_LocalEdges[first] & mask));
	}

	std::vector<Vec2> Find(Vec2 start, Vec2 destination, bool cautious, bool cameraActive, int territory = -1) const
	{
		std::vector<Vec2> path;
		if (ClearSegment(start, destination, territory) && (territory < 0 || Distance(start, destination) < 18) &&
			(!cautious || !cameraActive || Distance(destination, Vec2(240, 160)) > 28))
		{
			path.push_back(destination);
			return path;
		}
		int first = Closest(start, territory);
		int last = Closest(destination, territory);
		if (first < 0 || last < 0 || Distance(destination, Center(last % Width, last / Width)) > 8)
		{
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
					if (!m_Open[next] || closed[next] || (territory >= 0 && m_Areas[next] != territory) ||
						(territory >= 0 && dx && dy && (m_Areas[cy * Width + cx + dx] != territory || m_Areas[(cy + dy) * Width + cx] != territory)) || (dx && dy &&
						(!m_Open[cy * Width + cx + dx] || !m_Open[(cy + dy) * Width + cx])))
					{
						continue;
					}
					if (!EdgeOpen(current, next, dx, dy, territory))
					{
						continue;
					}
					Vec2 point = Center(cx + dx, cy + dy);
					float moveCost = dx && dy ? 1.4142f : 1.0f;
					moveCost *= m_Road[next] ? 0.82f : 1.1f;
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
		if (path.empty() || ClearSegment(path.back(), destination, territory))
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
StoryWorld& StoryWorld::operator=(StoryWorld&&) noexcept = default;

void StoryWorld::Reset(BlockedQuery blocked, SightQuery sight)
{
	m_Blocked = blocked;
	m_Sight = sight;
	m_Navigation->Build(blocked);
	m_Npcs.clear();
	m_FreeRoam = false;
	m_Notoriety.fill(0);
	m_NotorietyQuietTime.fill(0);
	m_PlayerSighted.fill(false);
	ResetRegion();
	m_LoadedLayoutVersion = 11;
	m_Shots.clear();
	m_News.clear();
	m_NewsSerial = 0;
	m_Bag = BagHolder::PumpHouse;
	m_BagPosition = PumpHouse;
	m_GameSeconds = 8 * 60 * 60;
	m_RealSeconds = 0;
	m_Karma = -10;
	m_Organization = 20;
	m_Residents = 0;
	m_Security = -10;
	m_Police = -35;
	m_BagLead = BagLead::Unknown;
	m_BagLeadPosition = Vec2();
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
	m_LedgerReport = LedgerReport::AwaitingSource;
	m_DebtorSafe = false;
	m_DebtorReportActive = false;
	m_DebtorCaptured = false;
	m_OrganizationAlerted = false;
	m_HarborLedgerCopied = false;
	m_CargoInquiry = CargoInquiry::NotStarted;
	m_AuditStarted = false;
	m_AnnouncementDelayed = false;
	m_CameraDestroyed = false;
	m_CameraDisabled = false;
	m_SecurityLeadDelivered = false;
	m_GunIssued = false;
	m_CollectedCans = 0;
	m_CarryingCan = false;
	m_CanThrow = CanThrow();
	m_DroppedSupplies.clear();
	m_RunDistanceSinceStep = 0;
	m_ParcelStatus = ParcelStatus::Available;
	m_MedicineStarted = false;
	m_MedicineDelivered = false;
	Log("The day begins. People are already at work.");
}

void StoryWorld::AddResident(int visualIndex, Vec2 position, StoryRole role)
{
	StoryNpc npc;
	npc.m_Id = visualIndex < 25 ? visualIndex + 1 : 10000 + visualIndex;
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
	if (visualIndex == ParcelRecipientIndex)
	{
		return "한유진 / 제철소 직원";
	}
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
	npc.m_Faction = role == StoryRole::StreetThug ? StoryFaction::None :
		role == StoryRole::GangCollector || role == StoryRole::GangLookout ? StoryFaction::Organization :
		role == StoryRole::WarehouseEnforcer || role == StoryRole::WarehouseRunner ? StoryFaction::Smugglers : StoryFaction::Security;
	npc.m_Affinity = npc.m_Faction == StoryFaction::Organization ? 10 :
		role == StoryRole::SecurityChief ? -25 : npc.m_Faction == StoryFaction::Smugglers ? -30 : -15;
	npc.m_Health = role == StoryRole::SecurityChief ? 100 : role == StoryRole::WarehouseEnforcer ? 90 :
		role == StoryRole::WarehouseRunner ? 65 : 75;
	npc.m_Courage = role == StoryRole::SecurityChief ? 80 : role == StoryRole::GangLookout ? 30 :
		role == StoryRole::WarehouseEnforcer ? 70 : role == StoryRole::WarehouseRunner ? 35 : 55;
	npc.m_Loyalty = role == StoryRole::SecurityChief ? 85 : role == StoryRole::GangLookout ? 35 : 60;
	npc.m_Caution = role == StoryRole::GangLookout ? 85 : 55;
	if (role == StoryRole::StreetThug)
	{
		npc.m_Affinity = npc.m_Loyalty = 0;
		npc.m_Task = StoryTask::Patrol;
	}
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
	return const_cast<StoryNpc*>(static_cast<const StoryWorld&>(*this).FindByVisual(guard, visualIndex));
}

const StoryNpc* StoryWorld::FindByVisual(bool guard, int visualIndex) const
{
	for (const StoryNpc& npc : m_Npcs)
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

std::vector<std::string> StoryWorld::RecentPlayerNews(size_t limit, unsigned int newestCount) const
{
	// The monitor retains simulation reports. The journal only shows confirmed bag leads.
	static const char* const privateReports[] = { MechanicHidBag, MechanicCollectedBag, SecurityRecoveredBag,
		SecurityFoundEmpty, ResidentWarnedMechanic, CustomerWarnedMechanic, SecurityReceivedLead };
	std::vector<std::string> result;
	for (auto line = m_News.rbegin(); line != m_News.rend() && newestCount > 0 && result.size() < limit; ++line, --newestCount)
	{
		size_t start = line->find("  ");
		if (start == std::string::npos || std::none_of(std::begin(privateReports), std::end(privateReports),
			[&](const char* report) { return line->compare(start + 2, std::string::npos, report) == 0; }))
		{
			result.push_back(*line);
		}
	}
	std::reverse(result.begin(), result.end());
	return result;
}

void StoryWorld::RememberBagLead(BagLead lead, Vec2 position)
{
	bool changed = lead != m_BagLead;
	m_BagLead = lead;
	m_BagLeadPosition = position;
	if (changed && lead != BagLead::Player)
	{
		Log(Lead());
	}
}

void StoryWorld::ObserveBagTransfer(BagLead lead, Vec2 position, Vec2 playerPosition)
{
	if (Distance(playerPosition, position) < 12 && m_Sight(playerPosition, position))
	{
		RememberBagLead(lead, position);
	}
}

bool StoryWorld::AtDestination(const StoryNpc& npc, float radius) const
{
	return Distance(npc.m_Position, npc.m_Destination) <= (npc.m_Regional ? (std::min)(radius, 1.0f) : radius);
}

void StoryWorld::SetDestination(StoryNpc& npc, Vec2 destination, StoryTask task, bool cautious)
{
	if (Distance(npc.m_Destination, destination) < 1.2f && npc.m_Task == task)
	{
		return;
	}
	npc.m_Task = task;
	npc.m_Destination = destination;
	npc.m_RoutineArrived = false;
	if (npc.m_Regional && task == StoryTask::Flee)
	{
		npc.m_TravelRoute = npc.m_TravelVillage = -1;
		npc.m_Routine = StoryRoutine::Shelter;
		npc.m_RoutineWait = 15;
	}
	PlanPath(npc, cautious);
}

void StoryWorld::PlanPath(StoryNpc& npc, bool cautious)
{
	npc.m_Path.clear();
	npc.m_PathIndex = 0;
	npc.m_PathRetry = 8;
	Vec2 from = npc.m_Position;
	auto append = [&](Vec2 to)
	{
		int territory = npc.m_Regional && npc.m_Guard && VillageAt(npc.m_Position) == npc.m_HomeVillage && (npc.m_Alert == StoryAlert::Routine || npc.m_Alert == StoryAlert::Suspicious) &&
			npc.m_Task != StoryTask::Support && npc.m_Task != StoryTask::Pursue && npc.m_Task != StoryTask::Retreat ? npc.m_HomeVillage : -1;
		std::vector<Vec2> segment = m_Navigation->Find(from, to, cautious, !m_CameraDisabled && !m_CameraDestroyed, territory);
		if (segment.empty() && Distance(from, to) > 1)
		{
			return false;
		}
		npc.m_Path.insert(npc.m_Path.end(), segment.begin(), segment.end());
		from = to;
		return true;
	};
	if (npc.m_Courier && npc.m_Task == StoryTask::Visit && npc.m_TravelRoute >= 0 && npc.m_TravelVillage >= 0)
	{
		const StoryRoute& road = m_Routes[npc.m_TravelRoute];
		const CityLayout::Route& route = CityLayout::Routes[npc.m_TravelRoute];
		bool forward = road.m_To == VillageAt(npc.m_Destination);
		Vec2 points[8];
		int count = route.m_PointCount;
		for (int index = 0; index < count; ++index)
		{
			points[index] = route.m_Points[forward ? index : count - 1 - index];
		}
		// Project onto this street polyline so a path retry does not send a courier
		// back to the first corner. Navigation still resolves each occupied block.
		float nearest = 1e12f;
		float progress = 0;
		float length = 0;
		for (int index = 1; index < count; ++index)
		{
			Vec2 start = points[index - 1];
			Vec2 end = points[index];
			float segment = Distance(start, end);
			float dx = end.x - start.x;
			float dy = end.y - start.y;
			float t = segment > 0 ? ((from.x - start.x) * dx + (from.y - start.y) * dy) / (segment * segment) : 0;
			t = (std::max)(0.0f, (std::min)(1.0f, t));
			float distance = Distance(from, Vec2(start.x + t * dx, start.y + t * dy));
			if (distance < nearest) { nearest = distance; progress = length + t * segment; }
			length += segment;
		}
		length = 0;
		for (int index = 0; index < count; ++index)
		{
			if (index) length += Distance(points[index - 1], points[index]);
			if ((length > progress + 2 || (index == 0 && nearest > 24 && progress < 2)) && !append(points[index]))
			{
				npc.m_Path.clear();
				return;
			}
		}
	}
	if (!append(npc.m_Destination))
	{
		npc.m_Path.clear();
	}
}

void StoryWorld::Move(StoryNpc& npc, float dt, bool cautious)
{
	if (npc.m_TravelRoute >= 0 && !RouteOpenForTravel(npc.m_TravelRoute))
	{
		return;
	}
	if (npc.m_PathIndex >= npc.m_Path.size() && !AtDestination(npc) && npc.m_PathRetry <= 0)
	{
		PlanPath(npc, cautious);
	}
	float speed = npc.m_Task == StoryTask::Pursue ? 6.2f + (m_FreeRoam ? Notoriety(npc.m_Faction) * 0.7f : 0) : npc.m_Task == StoryTask::Retreat ? 5.4f :
		npc.m_Task == StoryTask::Flee ? 5.0f : npc.m_Task == StoryTask::Support ? 4.2f :
		npc.m_Courier ? 3.6f : npc.m_Guard ? 2.8f : 2.0f;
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
	if (npc.m_Task == StoryTask::InspectNoise)
	{
		if (npc.m_TravelTime > 0)
		{
			return;
		}
		SetDestination(npc, npc.m_Home, StoryTask::Return, false);
	}
	if (!npc.m_Guard && npc.m_Task == StoryTask::Flee && npc.m_TravelTime > 0)
	{
		return;
	}
	if (npc.m_Regional)
	{
		ScheduleRegional(npc);
		return;
	}
	int minute = MinutesOfDay();
	if (npc.m_Role == StoryRole::Mechanic)
	{
		if (m_Bag == BagHolder::Mechanic)
		{
			SetDestination(npc, VillageHall, StoryTask::HideBag, true);
			if (AtDestination(npc))
			{
				m_Bag = BagHolder::Hidden;
				m_BagPosition = npc.m_Position;
				Log(MechanicHidBag);
				ObserveBagTransfer(BagLead::VillageHall, npc.m_Position, playerPosition);
			}
		}
		else if (m_MechanicWarned && m_Bag == BagHolder::PumpHouse)
		{
			SetDestination(npc, m_BagPosition, StoryTask::HideBag, true);
			if (AtDestination(npc))
			{
				m_Bag = BagHolder::Mechanic;
				Log(MechanicCollectedBag);
				ObserveBagTransfer(BagLead::Mechanic, npc.m_Position, playerPosition);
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
		Vec2 believedPosition = m_Bag == BagHolder::Hidden && !m_SecurityKnowsMove ? PumpHouse : m_BagPosition;
		SetDestination(npc, believedPosition, StoryTask::RecoverBag, false);
		if (AtDestination(npc) && Distance(npc.m_Position, m_BagPosition) < 3)
		{
			m_Bag = BagHolder::Security;
			Log(SecurityRecoveredBag);
			ObserveBagTransfer(BagLead::Security, npc.m_Position, playerPosition);
		}
		else if (AtDestination(npc) && m_Bag == BagHolder::Hidden && !m_SecurityFoundEmpty)
		{
			m_SecurityFoundEmpty = true;
			m_SecurityKnowsBag = false;
			Log(SecurityFoundEmpty);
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

void StoryWorld::GuardThink(StoryNpc& npc, float dt, Vec2 playerPosition, bool playerArmed, float noise, bool playerPresent)
{
	if (!npc.m_Guard || npc.m_Health <= 0 || npc.m_Detained || npc.m_Alert == StoryAlert::Surrendered)
	{
		return;
	}
	float distance = Distance(npc.m_Position, playerPosition);
	float sightRange = npc.m_Role == StoryRole::GangLookout ? 35.0f : 28.0f;
	bool sees = playerPresent && distance < sightRange && m_Sight(npc.m_Position, playerPosition);
	bool restricted = !npc.m_Regional && (npc.m_Faction == StoryFaction::Security ? playerPosition.x > 248 && playerPosition.y > 195 :
		npc.m_Faction == StoryFaction::Smugglers ? playerPosition.x > 285 && playerPosition.y > 116 && playerPosition.y < 174 :
		playerPosition.x < 115 && playerPosition.y > 65 && playerPosition.y < 112 && m_Organization < 0);
	int standing = PlayerRelation(npc.m_Faction);
	const bool wanted = CanPursuePlayer(npc);
	const bool factionHostile = standing <= -30 || wanted;
	if (wanted && sees)
	{
		m_PlayerSighted[int(npc.m_Faction)] = true;
	}
	if (standing >= 30 && npc.m_Alert != StoryAlert::Hostile && npc.m_Alert != StoryAlert::Retreating)
	{
		return;
	}
	float dutyDistance = (std::min)((std::min)(Distance(playerPosition, npc.m_Home), Distance(playerPosition, npc.m_PatrolEnd)),
		(std::min)(Distance(playerPosition, npc.m_Errand), Distance(playerPosition, npc.m_Social)));
	if (npc.m_Regional && !wanted && dutyDistance > 90 &&
		(npc.m_Alert == StoryAlert::Hostile || npc.m_Alert == StoryAlert::Searching ||
		 npc.m_Alert == StoryAlert::CallingSupport || npc.m_Alert == StoryAlert::Retreating))
	{
		npc.m_Alert = StoryAlert::Routine;
		npc.m_SuspicionTime = npc.m_SearchTime = 0;
		npc.m_SupportRequested = false;
		SetDestination(npc, npc.m_Home, StoryTask::Return, false);
		return;
	}
	if (npc.m_Alert == StoryAlert::CallingSupport)
	{
		if (npc.m_TravelTime <= 0)
		{
			if (!sees && wanted)
			{
				npc.m_SupportRequested = true;
				BeginSearch(npc);
			}
			else
			{
				CallSupport(npc);
				npc.m_Alert = sees ? StoryAlert::Hostile : StoryAlert::Searching;
			}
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
		if (AtDestination(npc) && (!playerPresent || distance > 24))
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
		float relation = float(standing);
		float tolerance = relation < -25 ? 0.6f : relation > 15 ? 1.5f : 1.0f;
		tolerance *= (std::max)(0.65f, 1.0f + npc.m_Affinity * 0.01f);
		float trigger = factionHostile || npc.m_Faction == StoryFaction::Smugglers && restricted ? 0.8f :
			playerArmed ? 1.0f : 3.0f;
		if ((restricted || factionHostile || noise > 0) && npc.m_SuspicionTime > trigger * tolerance &&
			distance < (playerArmed || factionHostile || npc.m_Faction == StoryFaction::Smugglers ? 21.0f : 9.0f))
		{
			npc.m_Alert = StoryAlert::Hostile;
			npc.m_TravelRoute = npc.m_TravelVillage = -1;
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
				SetDestination(npc, npc.m_Regional ? npc.m_Home : RetreatPoint(npc), StoryTask::Retreat, true);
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
				SetDestination(npc, playerPosition, wanted ? StoryTask::Pursue : StoryTask::Search, false);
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
			BeginSearch(npc);
		}
	}
	else if (npc.m_Alert == StoryAlert::Searching)
	{
		if (sees)
		{
			npc.m_Alert = StoryAlert::Hostile;
			if (wanted)
			{
				SetDestination(npc, distance > 13 ? playerPosition : npc.m_Position, StoryTask::Pursue, false);
			}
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

bool StoryWorld::CanAnswerSupport(const StoryNpc& caller, const StoryNpc& other) const
{
	return &other != &caller && other.m_Guard && other.m_Health > 0 && !other.m_Detained && !other.m_Departed &&
		FactionRelation(caller.m_Faction, other.m_Faction) >= 30 && other.m_Alert != StoryAlert::Surrendered &&
		other.m_Alert != StoryAlert::Retreating && other.m_Alert != StoryAlert::CallingSupport &&
		(other.m_Loyalty >= 40 || other.m_Health >= 60) &&
		(!m_FreeRoam || PlayerRelation(other.m_Faction) < 30);
}

bool StoryWorld::AssignSideSearch(const StoryNpc& lead, StoryNpc& partner)
{
	const Vec2 origin = lead.m_LastKnownPlayer;
	const Vec2 approach = Direction(lead.m_Position, origin);
	constexpr float searchDistance = 14;
	constexpr float maxPathLength = 40;
	float shortest = maxPathLength;
	std::vector<Vec2> bestPath;
	for (int direction = 0; direction < 8; ++direction)
	{
		const float angle = direction * 0.7853982f;
		const Vec2 heading(std::cos(angle), std::sin(angle));
		if (std::abs(heading.x * approach.x + heading.y * approach.y) > 0.65f)
		{
			continue;
		}
		const Vec2 point(origin.x + heading.x * searchDistance, origin.y + heading.y * searchDistance);
		if (!Road(point) || m_Blocked(point, 1) || Distance(point, partner.m_Position) > maxPathLength)
		{
			continue;
		}
		std::vector<Vec2> path = m_Navigation->Find(partner.m_Position, point, false, false);
		if (path.empty() || Distance(path.back(), point) > 0.5f)
		{
			continue;
		}
		float length = 0;
		Vec2 previous = partner.m_Position;
		for (Vec2 waypoint : path)
		{
			length += Distance(previous, waypoint);
			previous = waypoint;
		}
		if (length <= shortest)
		{
			shortest = length;
			bestPath.swap(path);
		}
	}
	if (bestPath.empty())
	{
		return false;
	}
	if (!CanPursuePlayer(partner))
	{
		RaiseNotoriety(partner.m_Faction, 10);
	}
	partner.m_Alert = StoryAlert::Searching;
	partner.m_Task = StoryTask::Support;
	partner.m_SearchTime = 0;
	partner.m_TravelRoute = partner.m_TravelVillage = -1;
	partner.m_LastKnownPlayer = origin;
	partner.m_Destination = bestPath.back();
	partner.m_RoutineArrived = false;
	partner.m_Path.swap(bestPath);
	partner.m_PathIndex = 0;
	partner.m_PathRetry = 8;
	Log("순찰대가 마지막 목격 지점과 옆길을 나눠 수색합니다.");
	return true;
}

void StoryWorld::BeginSearch(StoryNpc& npc)
{
	npc.m_Alert = StoryAlert::Searching;
	npc.m_SearchTime = 0;
	SetDestination(npc, npc.m_LastKnownPlayer, StoryTask::Search, false);
	if (!CanPursuePlayer(npc))
	{
		return;
	}

	StoryNpc* closest = nullptr;
	StoryNpc* assignedSupport = nullptr;
	const StoryNpc* lead = nullptr;
	bool sideOccupied = false;
	float nearest = 28;
	for (StoryNpc& other : m_Npcs)
	{
		if (!CanAnswerSupport(npc, other) || other.m_Alert == StoryAlert::Hostile || other.m_FactionTarget >= 0)
		{
			continue;
		}
		const bool sameSearch = other.m_Alert == StoryAlert::Searching &&
			Distance(other.m_LastKnownPlayer, npc.m_LastKnownPlayer) <= 8;
		if (sameSearch && other.m_Task == StoryTask::Search)
		{
			lead = &other;
			continue;
		}
		if (sameSearch && other.m_Task == StoryTask::Support && Distance(other.m_Destination, other.m_LastKnownPlayer) > 4)
		{
			sideOccupied = true;
			continue;
		}
		if (other.m_Alert == StoryAlert::Searching)
		{
			if (sameSearch && other.m_Task == StoryTask::Support)
			{
				assignedSupport = &other;
			}
			continue;
		}
		const float distance = Distance(other.m_Position, npc.m_LastKnownPlayer);
		if (distance < nearest)
		{
			closest = &other;
			nearest = distance;
		}
	}
	if (lead)
	{
		if (sideOccupied || !AssignSideSearch(*lead, npc))
		{
			npc.m_Alert = StoryAlert::Routine;
			SetDestination(npc, npc.m_Home, StoryTask::Return, false);
		}
	}
	else if (!sideOccupied)
	{
		StoryNpc* partner = assignedSupport ? assignedSupport : closest;
		if (partner && !AssignSideSearch(npc, *partner) && assignedSupport)
		{
			// Keep the lead at the sighting if its backup cannot reach an open side street.
			partner->m_Alert = StoryAlert::Routine;
			SetDestination(*partner, partner->m_Home, StoryTask::Return, false);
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
	const bool wanted = CanPursuePlayer(npc);
	auto available = [&](const StoryNpc& other)
	{
		return CanAnswerSupport(npc, other) && other.m_Alert != StoryAlert::Hostile &&
			Distance(other.m_Position, wanted ? npc.m_LastKnownPlayer : npc.m_Position) <= (wanted ? 28.0f : 65.0f);
	};
	StoryNpc* nearest = nullptr;
	if (wanted)
	{
		float bestDistance = 66;
		for (StoryNpc& other : m_Npcs)
		{
			if (available(other))
			{
				if (other.m_Alert == StoryAlert::Searching &&
					Distance(other.m_LastKnownPlayer, npc.m_LastKnownPlayer) <= 8)
				{
					return;
				}
				const float distance = Distance(other.m_Position, npc.m_LastKnownPlayer);
				if (distance < bestDistance)
				{
					bestDistance = distance;
					nearest = &other;
				}
			}
		}
	}
	int responders = 0;
	for (StoryNpc& other : m_Npcs)
	{
		if (wanted ? &other != nearest : !available(other))
		{
			continue;
		}
		if (m_FreeRoam)
		{
			if (other.m_Faction != npc.m_Faction && !wanted)
			{
				continue;
			}
			if (other.m_Faction != npc.m_Faction && !CanPursuePlayer(other))
			{
				RaiseNotoriety(other.m_Faction, 10);
			}
		}
		other.m_TravelRoute = other.m_TravelVillage = -1;
		other.m_LastKnownPlayer = npc.m_LastKnownPlayer;
		other.m_SearchTime = 0;
		other.m_Alert = StoryAlert::Searching;
		SetDestination(other, npc.m_LastKnownPlayer, StoryTask::Support, false);
		++responders;
		if (wanted)
		{
			break;
		}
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
	SetDestination(npc, npc.m_Regional ? npc.m_Home : CivilianSafePoint(npc.m_Position, playerPosition), StoryTask::Flee, true);
}

void StoryWorld::Tick(float dt, Vec2 playerPosition, bool playerArmed, float noise, bool cameraActive, bool playerPresent)
{
	if (dt <= 0)
	{
		return;
	}
	m_RealSeconds += dt;
	m_GameSeconds += dt * GameSecondsPerSecond;
	m_Shots.clear();
	if (m_CanThrow.m_TimeLeft > 0)
	{
		m_CanThrow.m_TimeLeft = (std::max)(0.0f, m_CanThrow.m_TimeLeft - dt);
		if (m_CanThrow.m_TimeLeft == 0)
		{
			InvestigateNoise(m_CanThrow.m_Landing, CanHearingRadius);
		}
	}
	if (!m_FreeRoam)
	{
		RemoteEvents();
	}
	m_PlayerSighted.fill(false);
	TickRegion(dt, playerPosition, playerPresent);
	// Resolve individual encounters before local patrols choose sides, regardless of NPC order.
	bool streetFight = false;
	bool interventionReported = false;
	for (StoryNpc& npc : m_Npcs)
	{
		npc.m_Cooldown = (std::max)(0.0f, npc.m_Cooldown - dt);
		npc.m_TravelTime = (std::max)(0.0f, npc.m_TravelTime - dt);
		npc.m_PathRetry = (std::max)(0.0f, npc.m_PathRetry - dt);
		if (npc.m_Role != StoryRole::StreetThug || npc.m_Departed || npc.m_Detained) continue;
		UpdateStreetThug(npc, dt, playerPosition, playerPresent);
		streetFight = streetFight || npc.m_Alert == StoryAlert::Hostile;
	}
	for (StoryNpc& npc : m_Npcs)
	{
		if (npc.m_Role == StoryRole::StreetThug) continue;
		npc.m_SupportCooldown = (std::max)(0.0f, npc.m_SupportCooldown - dt);
		if (npc.m_SupportCooldown <= 0 && npc.m_Alert == StoryAlert::Routine)
		{
			npc.m_SupportRequested = false;
		}
		if (!npc.m_Guard && npc.m_Task == StoryTask::Flee && npc.m_TravelTime <= 0 && npc.m_Alert == StoryAlert::Suspicious)
		{
			npc.m_Alert = StoryAlert::Routine;
		}
		if (npc.m_Health <= 0 || npc.m_Detained || npc.m_Departed)
		{
			continue;
		}
		ReactResident(npc, playerPosition, playerPresent && playerArmed);
		StoryNpc* streetTarget = streetFight ? WitnessedStreetFight(npc, playerPosition) : nullptr;
		if (streetTarget)
		{
			const bool friendly = PlayerRelation(npc.m_Faction) >= 30;
			const bool joining = friendly ? npc.m_FactionTarget != streetTarget->m_Id : npc.m_Alert != StoryAlert::Hostile;
			if (joining && !interventionReported)
			{
				Log(KoreanLabel(FactionLabel(npc.m_Faction)) +
					(friendly ? " · 순찰대가 깡패를 막아 줍니다." : " · 순찰대가 깡패 편에 섰습니다."));
				interventionReported = true;
			}
			if (!friendly)
			{
				npc.m_Alert = StoryAlert::Hostile;
				npc.m_LastKnownPlayer = playerPosition;
				npc.m_SupportRequested = true;
				streetTarget = nullptr;
			}
		}
		GuardThink(npc, dt, playerPosition, playerArmed, noise, playerPresent);
		FactionCombat(npc, dt, streetTarget);
		if (npc.m_FactionTarget >= 0) continue;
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
				if (npc.m_Regional)
				{
					npc.m_Alert = StoryAlert::Suspicious;
					npc.m_TravelTime = 12;
					npc.m_Routine = StoryRoutine::Shelter;
					npc.m_RoutineWait = 15;
				}
				else
				{
					npc.m_Departed = true;
					Log("An injured resident fled the village.");
				}
			}
		}
	}
	if (m_FreeRoam)
	{
		for (int faction = 0; faction < FactionCount; ++faction)
		{
			if (m_PlayerSighted[faction])
			{
				m_NotorietyQuietTime[faction] = 15;
			}
			else if (m_NotorietyQuietTime[faction] > 0)
			{
				m_NotorietyQuietTime[faction] = (std::max)(0.0f, m_NotorietyQuietTime[faction] - dt);
			}
			else
			{
				m_Notoriety[faction] = (std::max)(0.0f, m_Notoriety[faction] - 2.0f * dt);
			}
		}
		return;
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
		Log(ResidentWarnedMechanic);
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
	if (BagVisible() && Distance(playerPosition, m_BagPosition) < 4 && m_Sight(playerPosition, m_BagPosition))
	{
		BagLead lead = m_Bag == BagHolder::PumpHouse ? BagLead::PumpHouse :
			Distance(m_BagPosition, VillageHall) < 4 ? BagLead::VillageHall : BagLead::Dropped;
		RememberBagLead(lead, m_BagPosition);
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
			Log(CustomerWarnedMechanic);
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
		Log(SecurityReceivedLead);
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

int StoryWorld::NearbyCan(Vec2 position) const
{
	if (!m_CarryingCan)
	{
		for (size_t i = 0; i < CanSites.size(); ++i)
		{
			if (CanAtSite(i) && Distance(position, CanSites[i]) <= 2.8f && m_Sight(position, CanSites[i]))
			{
				return static_cast<int>(i);
			}
		}
	}
	return -1;
}

bool StoryWorld::PickUpCan(Vec2 position)
{
	int site = NearbyCan(position);
	if (site < 0)
	{
		return false;
	}
	m_CollectedCans |= 1u << site;
	m_CarryingCan = true;
	return true;
}

bool StoryWorld::CanCollectSupply(size_t index, Vec2 player) const
{
	if (index >= m_DroppedSupplies.size())
	{
		return false;
	}
	const Vec2 position = m_DroppedSupplies[index].m_Position;
	return Distance(player, position) <= 3 && m_Sight(player, position);
}

bool StoryWorld::CollectSupply(size_t index, Vec2 player)
{
	if (!CanCollectSupply(index, player))
	{
		return false;
	}
	m_DroppedSupplies.erase(m_DroppedSupplies.begin() + index);
	return true;
}

bool StoryWorld::CanLandAt(Vec2 from, Vec2 target, Vec2& landing) const
{
	landing = from;
	if (!m_CarryingCan || m_CanThrow.m_TimeLeft > 0 || !std::isfinite(target.x) || !std::isfinite(target.y))
	{
		return false;
	}
	float range = (std::min)(Distance(from, target), 22.0f);
	Vec2 direction = Direction(from, target);
	landing = Vec2(from.x + direction.x * range, from.y + direction.y * range);
	return range >= 1 && !m_Blocked(landing, 0.8f) && m_Sight(from, landing);
}

bool StoryWorld::ThrowCan(Vec2 from, Vec2 target)
{
	Vec2 landing;
	if (!CanLandAt(from, target, landing))
	{
		return false;
	}
	m_CarryingCan = false;
	m_CanThrow.m_From = from;
	m_CanThrow.m_Landing = landing;
	m_CanThrow.m_TimeLeft = CanThrow::Duration;
	return true;
}

void StoryWorld::ReportRunningMovement(Vec2 from, Vec2 to)
{
	const float distance = Distance(from, to);
	m_RunDistanceSinceStep += distance;
	while (m_RunDistanceSinceStep >= RunningStepDistance)
	{
		m_RunDistanceSinceStep -= RunningStepDistance;
		const float t = 1.0f - m_RunDistanceSinceStep / distance;
		const Vec2 step(from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t);
		// One guard finishes inspecting this spot even if more footsteps follow nearby.
		const bool beingInvestigated = std::any_of(m_Npcs.begin(), m_Npcs.end(), [step](const StoryNpc& npc)
		{
			return npc.m_Guard && npc.m_Health > 0 && !npc.m_Detained && !npc.m_Departed &&
				npc.m_Alert == StoryAlert::Routine && npc.m_Task == StoryTask::InspectNoise &&
				Distance(npc.m_Destination, step) < FootstepHearingRadius;
		});
		if (!beingInvestigated)
		{
			InvestigateNoise(step, FootstepHearingRadius);
		}
	}
}

void StoryWorld::InvestigateNoise(Vec2 position, float radius)
{
	StoryNpc* listener = nullptr;
	std::vector<Vec2> path;
	float nearest = radius;
	for (StoryNpc& npc : m_Npcs)
	{
		if (!npc.m_Guard || npc.m_Health <= 0 || npc.m_Detained || npc.m_Departed ||
			npc.m_Role == StoryRole::StreetThug || npc.m_Alert != StoryAlert::Routine || npc.m_TravelRoute >= 0 ||
			(npc.m_Task != StoryTask::Patrol && npc.m_Task != StoryTask::Work &&
			 npc.m_Task != StoryTask::Return && npc.m_Task != StoryTask::Visit))
		{
			continue;
		}
		float distance = Distance(npc.m_Position, position);
		if (distance >= nearest)
		{
			continue;
		}
		int territory = npc.m_Regional && VillageAt(npc.m_Position) == npc.m_HomeVillage ? npc.m_HomeVillage : -1;
		std::vector<Vec2> route = m_Navigation->Find(npc.m_Position, position, false, false, territory);
		if (!route.empty() && Distance(route.back(), position) <= 1)
		{
			listener = &npc;
			nearest = distance;
			path.swap(route);
		}
	}
	if (listener)
	{
		listener->m_Task = StoryTask::InspectNoise;
		listener->m_Destination = position;
		listener->m_Path.swap(path);
		listener->m_PathIndex = 0;
		listener->m_RoutineArrived = false;
		float walkDistance = 0;
		Vec2 previous = listener->m_Position;
		for (Vec2 waypoint : listener->m_Path)
		{
			walkDistance += Distance(previous, waypoint);
			previous = waypoint;
		}
		listener->m_TravelTime = walkDistance / 2.8f + 4;
	}
}

void StoryWorld::HearGunshot(Vec2 position)
{
	std::array<bool, FactionCount> alerted = {};
	for (StoryNpc& npc : m_Npcs)
	{
		if (npc.m_Guard && npc.m_Health > 0 && !npc.m_Detained && !npc.m_Departed &&
			npc.m_Role != StoryRole::StreetThug && PlayerRelation(npc.m_Faction) < 30 && Distance(npc.m_Position, position) < 46 &&
			(!m_FreeRoam || (VillageAt(npc.m_Position) == VillageAt(position) && m_Sight(npc.m_Position, position))))
		{
			alerted[int(npc.m_Faction)] = true;
			npc.m_Alert = StoryAlert::Hostile;
			npc.m_TravelRoute = npc.m_TravelVillage = -1;
			npc.m_LastKnownPlayer = position;
			npc.m_SearchTime = 0;
		}
		else if (!npc.m_Guard && npc.m_Health > 0 && !npc.m_Departed && npc.m_Courage < 70 &&
			npc.m_Task != StoryTask::Flee && Distance(npc.m_Position, position) < 30)
		{
			npc.m_Alert = StoryAlert::Suspicious;
			npc.m_TravelTime = 12;
			SetDestination(npc, npc.m_Regional ? npc.m_Home : CivilianSafePoint(npc.m_Position, position), StoryTask::Flee, true);
		}
	}
	if (m_FreeRoam)
	{
		for (int faction = 0; faction < FactionCount; ++faction)
		{
			if (alerted[faction])
			{
				RaiseNotoriety(StoryFaction(faction), 6);
			}
		}
	}
	Log("Nearby witnesses heard a gunshot.");
}

void StoryWorld::CameraChanged(bool destroyed)
{
	AddRumor(0, RumorSurveillance);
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
	RememberBagLead(BagLead::Player, playerPosition);
	AddRumor(0, RumorEvidence);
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
	if (npc->m_Role == StoryRole::StreetThug)
	{
		npc->m_LastKnownPlayer = attacker;
		npc->m_CombatGrace = npc->m_TravelTime = npc->m_SearchTime = 0;
		npc->m_Alert = npc->m_Health > 0 ? StoryAlert::Hostile : StoryAlert::Down;
		npc->m_Nonlethal = nonlethal && npc->m_Health <= 0;
		AddRumor(VillageAt(npc->m_Position), RumorViolence);
		return;
	}
	ChangePlayerRelation(npc->m_Faction, guard ? -10 : -15);
	int village = VillageAt(npc->m_Position);
	if (m_FreeRoam)
	{
		const StoryFaction faction = guard ? npc->m_Faction : village >= 0 ? m_Villages[village].m_Ruler : StoryFaction::Security;
		SetPlayerRelation(faction, (std::min)(PlayerRelation(faction), 20));
		RaiseNotoriety(faction, npc->m_Health <= 0 ? 32.0f : 16.0f);
		npc->m_TravelRoute = npc->m_TravelVillage = -1;
	}
	if (village >= 0)
	{
		m_Villages[village].m_Tension = (std::min)(100.0f, m_Villages[village].m_Tension + 15);
	}
	npc->m_Rumors |= RumorViolence;
	AddRumor(village, RumorViolence);
	if (village >= 0)
	{
		npc->m_Incidents[village] = m_Villages[village].m_Incidents[village];
	}
	npc->m_Affinity -= 20;
	npc->m_Alert = npc->m_Health > 0 ? StoryAlert::Hostile : StoryAlert::Down;
	npc->m_LastKnownPlayer = attacker;
	npc->m_Nonlethal = nonlethal && npc->m_Health <= 0;
	if (!guard && npc->m_Health > 0)
	{
		SetDestination(*npc, npc->m_Regional ? npc->m_Home : Vec2(196, 31), StoryTask::Flee, true);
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
		if ((npc->m_Role == StoryRole::Mechanic && m_Bag == BagHolder::Mechanic) ||
			(npc->m_Role == StoryRole::SecurityChief && m_Bag == BagHolder::Security))
		{
			m_Bag = BagHolder::Hidden;
			m_BagPosition = npc->m_Position;
			RememberBagLead(BagLead::Dropped, npc->m_Position);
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
		if (&other != npc && other.m_Role != StoryRole::StreetThug && other.m_Health > 0 && Distance(other.m_Position, npc->m_Position) < 22 &&
			m_Sight(other.m_Position, npc->m_Position))
		{
			witnessed = true;
			other.m_Rumors |= RumorViolence;
			if (village >= 0)
			{
				other.m_Incidents[village] = npc->m_Incidents[village];
			}
			if (other.m_Guard && FactionRelation(other.m_Faction, npc->m_Faction) >= 30)
			{
				other.m_Reported = true;
				other.m_TravelRoute = other.m_TravelVillage = -1;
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
		RememberBagLead(BagLead::Dropped, npc->m_Position);
	}
	m_Karma += 2;
	Log("A surrendering guard was restrained without lethal force.");
	return true;
}

bool StoryWorld::CanRequestLedgerInterview(const StoryNpc& npc) const
{
	return !m_FreeRoam && !npc.m_Guard && npc.m_VisualIndex == DockWorkerIndex && m_ReporterHasCopy &&
		m_PlayerKnowsLedger && m_LedgerReport == LedgerReport::AwaitingSource;
}

bool StoryWorld::CanExchangeParcel(const StoryNpc& npc) const
{
	return !m_FreeRoam && !npc.m_Guard &&
		((npc.m_VisualIndex == ParcelCourierIndex && m_ParcelStatus == ParcelStatus::Available) ||
		 (npc.m_VisualIndex == ParcelRecipientIndex && m_ParcelStatus == ParcelStatus::Carrying));
}

const char* StoryWorld::ParcelJournalEntry() const
{
	switch (m_ParcelStatus)
	{
	case ParcelStatus::Available: return "구시가지 배달원 김대호와 대화";
	case ParcelStatus::Carrying: return "제철 지구의 한유진에게 소포 전달";
	case ParcelStatus::Delivered: return "배달 완료 — 한유진에게 부두 화물 장부 소문을 들음";
	}
	return "";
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
	if (npc->m_Role == StoryRole::StreetThug) return options;
	if (npc->m_Guard && (npc->m_Regional || m_FreeRoam))
	{
		StoryFaction neighbor = StoryFaction((int(npc->m_Faction) % VillageCount) + 1);
		StoryFaction other = StoryFaction(((int(npc->m_Faction) + 1) % VillageCount) + 1);
		return { { '1', "세력에 휴전 제안" }, { '2', "세력에 적대 선언" },
			{ '3', std::string("동맹 주선 — ") + KoreanLabel(FactionLabel(neighbor)) },
			{ '5', std::string("협정 파기 — ") + KoreanLabel(FactionLabel(neighbor)) },
			{ '6', std::string("동맹 주선 — ") + KoreanLabel(FactionLabel(other)) },
			{ '7', std::string("협정 파기 — ") + KoreanLabel(FactionLabel(other)) }, { '4', "대화 끝내기" } };
	}
	if (m_FreeRoam)
	{
		return { { '1', "요즘 동네 분위기 묻기" }, { '4', "대화 끝내기" } };
	}
	if (npc->m_Regional && !npc->m_Guard && npc->m_VisualIndex >= 25)
	{
		return { { '1', "하는 일에 관해 묻기" }, { '2', "이 지구에 퍼진 소문 묻기" }, { '4', "대화 끝내기" } };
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
			{ '3', PlayerHasEvidence() ? "증거 가방 인계하기" : "증거 가방의 행방 묻기" }, { '4', "대화 끝내기" } };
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
			const bool isDockWorker = profile && profile->m_Lead == 'l';
			const bool canCollectLedger = isDockWorker && m_CargoInquiry == CargoInquiry::NotStarted;
			options = profile ? std::vector<StoryDialogueOption>{ { '1', "하는 일에 관해 묻기" },
				{ '2', "들은 소문 묻기" }, { '3', canCollectLedger ? "야간 하역 장부 사본 받기" : profile->m_LeadLabel }, { '4', "대화 끝내기" } } :
				std::vector<StoryDialogueOption>{ { '1', "오늘 무슨 일이 있었는지 묻기" },
				{ '2', "저수지에 관해 묻기" }, { '4', "대화 끝내기" } };
			if (isDockWorker && m_CargoInquiry == CargoInquiry::ReadReceipt)
			{
				for (const CargoEntry& cargo : NightCargo)
				{
					options.push_back({ cargo.m_Key, std::string(cargo.m_Name) + " 수량 차이 보고하기" });
				}
			}
		}
		break;
	}
	if (CanRequestLedgerInterview(*npc))
	{
		options.insert(options.end() - 1, { '8', "장부에서 확인한 차이를 기자에게 증언해 주시겠어요?" });
	}
	if (CanExchangeParcel(*npc))
	{
		options.insert(options.end() - 1, { '5', m_ParcelStatus == ParcelStatus::Available ?
			"제가 한 건 배달할게요" : "김대호가 보낸 소포 건네기" });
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
	if (npc->m_Regional && !npc->m_Guard && npc->m_VisualIndex >= 25)
	{
		return npc->m_Courier ? "지구를 오가며 소포와 소식을 전해요. 검문소가 닫히면 더 못 가죠." :
			std::string("사는 곳은 ") + KoreanLabel(VillageName(npc->m_HomeVillage)) + "입니다. 뭐가 궁금하세요?";
	}
	if (m_FreeRoam)
	{
		return npc->m_Guard ? "이 근처를 맡고 있습니다. 무슨 일이죠?" : "동네 일로 나왔어요. 무슨 일이세요?";
	}
	switch (npc->m_Role)
	{
	case StoryRole::Mechanic:
		return "그 가방 때문에 정비소가 곤란해지고 있어.";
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
	if (npc->m_Role == StoryRole::StreetThug) return "대화할 수 없습니다.";
	if (option == '8' && CanRequestLedgerInterview(*npc))
	{
		m_LedgerReport = LedgerReport::SourceConsented;
		return "제가 인수증이랑 대조했어요. 제철소에 들어간 상자 수가 장부랑 달라요. 윤서진 기자에게 제 번호를 주세요.";
	}
	if (option == '5' && CanExchangeParcel(*npc))
	{
		if (m_ParcelStatus == ParcelStatus::Available)
		{
			m_ParcelStatus = ParcelStatus::Carrying;
			return "마침 잘됐네요. 제철 지구에 사는 한유진 씨에게 이 소포 좀 부탁해요. 안에 주문한 부품이 들었어요.";
		}
		m_ParcelStatus = ParcelStatus::Delivered;
		m_PlayerKnowsLedger = true;
		return "기다리던 부품이에요. 고마워요! 요즘 제철소에 들어오는 상자 수가 장부랑 다르대요. 부두 노동자 임하늘 씨한테 물어보세요.";
	}
	if (option == '4')
	{
		return "대화를 끝냈습니다.";
	}
	if (npc->m_Guard && (npc->m_Regional || m_FreeRoam))
	{
		StoryFaction neighbor = StoryFaction((int(npc->m_Faction) % VillageCount) + 1);
		if (option == '1' || option == '2')
		{
			SetPlayerRelation(npc->m_Faction, option == '1' ? 40 : -60);
			Log(std::string(FactionLabel(npc->m_Faction)) + (option == '1' ? " agreed to a truce with the player." : " is now hostile to the player."));
			return option == '1' ? "우리 순찰대는 물러나겠다. 우리 사람들을 공격하지 마라." : "이 세력은 이제 당신을 적으로 간주합니다.";
		}
		if (option == '3' || option == '5' || option == '6' || option == '7')
		{
			if (option == '6' || option == '7')
			{
				neighbor = StoryFaction(((int(npc->m_Faction) + 1) % VillageCount) + 1);
			}
			bool allied = option == '3' || option == '6';
			SetFactionRelation(npc->m_Faction, neighbor, allied ? 50 : -60);
			Log(std::string(FactionLabel(npc->m_Faction)) + (allied ? " signed an alliance with " : " declared hostility to ") + FactionLabel(neighbor) + ".");
			return allied ? "두 세력이 서로 지원하고 싸움을 멈춥니다." : "협정이 파기됐습니다. 주변 순찰대끼리 충돌할 수 있습니다.";
		}
		return "순찰대가 근무에 복귀합니다.";
	}
	if (m_FreeRoam)
	{
		const int district = VillageAt(npc->m_Position);
		if (district >= 0 && m_Villages[district].m_Tension >= 60)
		{
			return "교전이 이어지고 있어요. 다들 장사 접고 집으로 돌아가고 있어요.";
		}
		return "오늘도 사람들이 일하러 나왔어요. 소란이 일면 다른 구역에도 금방 소문이 돌아요.";
	}
	if (npc->m_Regional && !npc->m_Guard && option == '1' && npc->m_VisualIndex >= 25)
	{
		const char* jobs[] = { "동네 집집마다 필요한 물건이 떨어지지 않게 돕고 있어요.",
			"기계 부품을 건져내요. 주물 공장 근무는 대부분 취소됐어요.",
			"시장에서 물건을 팔아요. 손님들이 다른 지구의 시세와 소식을 전해 주죠.",
			"항만에서 화물을 분류해요. 창고는 문 닫을 때가 없는 것 같아요.",
			"협동조합에서 일해요. 진료소와 정원은 저희가 관리해요." };
		return jobs[npc->m_HomeVillage];
	}
	if (npc->m_Regional && !npc->m_Guard && option == '2')
	{
		std::string rumors;
		if (npc->m_Rumors & RumorViolence)
		{
			rumors += "길에서 폭력 사건이 있었다는 소문이 돌아요. ";
		}
		if (npc->m_Rumors & RumorEvidence)
		{
			rumors += "누가 저수지에서 증거 드라이브를 회수했대요. ";
		}
		if (npc->m_Rumors & RumorSurveillance)
		{
			rumors += "도로변 감시 카메라가 영상을 보내지 않는대요. ";
		}
		if (npc->m_Rumors & RumorAid)
		{
			rumors += "신항의 어부에게 약이 도착했대요. ";
		}
		if (npc->m_Rumors & RumorSearch)
		{
			rumors += "경비대가 펌프장 주변을 수색하고 있어요. ";
		}
		return rumors.empty() ? "아직 들은 소식은 없어요. 여기엔 방문객이나 전화로 소식이 들어와요." : rumors;
	}

	switch (npc->m_Role)
	{
	case StoryRole::Mechanic:
		if (option == '1')
		{
			if (m_Bag == BagHolder::Mechanic)
			{
				RememberBagLead(BagLead::Mechanic, npc->m_Position);
				return "내가 챙겼어. 여기 두긴 어려워서 옮길 참이야.";
			}
			if (m_Bag == BagHolder::Hidden && Distance(m_BagPosition, VillageHall) < 4)
			{
				RememberBagLead(BagLead::VillageHall, VillageHall);
				return "마을회관 쪽으로 옮겼어. 저수지에 두기엔 불안해서.";
			}
			if (!PlayerKnowsBag())
			{
				RememberBagLead(BagLead::PumpHouse, PumpHouse);
			}
			return "펌프장 남쪽 담장부터 알아봐. 지금도 있는지는 모르겠어.";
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
			SetDestination(*npc, npc->m_Regional ? npc->m_Home : Vec2(196, 31), StoryTask::Flee, true);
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
			SetDestination(*npc, npc->m_Regional ? npc->m_Home : Vec2(196, 31), StoryTask::Flee, true);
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
				AddRumor(0, RumorAid);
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
				RememberBagLead(BagLead::Player, npc->m_Position);
				Log("The security chief released the bag after a formal challenge.");
				return "공식 권한이 확인됐습니다. 인계 사실을 기록하겠습니다.";
			}
			if (m_Bag == BagHolder::Security)
			{
				RememberBagLead(BagLead::Security, npc->m_Position);
				return "감찰팀에서 보관 기록을 요청하면 내드리겠습니다.\nC로 연락처를 열고 2번 경찰 감찰팀에 연락하세요.";
			}
			if (m_Bag == BagHolder::Player)
			{
				m_Bag = BagHolder::Security;
				RememberBagLead(BagLead::Security, npc->m_Position);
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
				if (profile->m_Lead == 'l' && m_CargoInquiry == CargoInquiry::ReadReceipt)
				{
					for (const CargoEntry& cargo : NightCargo)
					{
						if (cargo.m_Key == option)
						{
							if (cargo.m_Ledger == cargo.m_Receipt)
							{
								return "그 화물은 두 기록의 수량이 같아요. 일지에서 다른 품목도 대조해 주세요.";
							}
							m_CargoInquiry = CargoInquiry::Reported;
							Log("임하늘이 두 상자의 기록 차이를 근거로 야간 하역조의 임금 재정산을 요청했습니다.");
							return "펌프 부품이군요. 우리가 내린 건 여덟 상자인데 여섯 상자 값만 쳐줬어요. 이 두 기록으로 야간조 임금을 다시 청구할게요.";
						}
					}
				}
				if (option == '1')
				{
					return profile->m_WorkLine;
				}
				if (option == '2')
				{
					if (profile->m_Lead == 'b' && npc->m_KnowsBag && !PlayerKnowsBag())
					{
						RememberBagLead(BagLead::PumpHouse, PumpHouse);
					}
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
					if (profile->m_Lead == 'b' && npc->m_KnowsBag && !PlayerKnowsBag())
					{
						RememberBagLead(BagLead::PumpHouse, PumpHouse);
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
					else if (profile->m_Lead == 'l')
					{
						if (!m_PlayerKnowsLedger)
						{
							m_PlayerKnowsLedger = true;
							Log("A dock worker described a discrepancy in the cargo ledger.");
						}
						if (m_CargoInquiry == CargoInquiry::NotStarted)
						{
							m_HarborLedgerCopied = true;
							m_CargoInquiry = CargoInquiry::HasCopy;
							return "이게 야간조 장부 사본이에요. 항만 동쪽 화물 부두 창고 앞에 있는 인수표와 대조해 주세요.\n" + CargoCounts(CargoDocument::Ledger);
						}
						return CargoJournal();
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
	if (m_FreeRoam)
	{
		return { { '5', "현재 지구의 지배 세력에 전화 / 휴전 협상" }, { '4', "전화기 넣기" } };
	}
	std::vector<StoryDialogueOption> options = {
		{ '1', PlayerHasEvidence() && !m_OrganizationHasCopy ? "조직 연락책에게 증거 사본 보내기" : "조직 연락책에게 전화" },
		{ '2', PlayerHasEvidence() && !m_PoliceHasCopy ? "경찰 감찰팀에 증거 사본 보내기" : "경찰 감찰팀에 연락" }
	};
	if (m_ReporterContact)
	{
		options.push_back({ '3', m_LedgerReport == LedgerReport::SourceConsented ?
			"윤서진에게 취재원 임하늘 연결" : PlayerHasEvidence() && !m_ReporterHasCopy ? "윤서진 기자에게 증거 사본 보내기" : "윤서진 기자에게 연락" });
	}
	options.push_back({ '4', "전화기 넣기" });
	options.push_back({ '5', "현재 지구의 지배 세력에 전화 / 휴전 협상" });
	return options;
}

std::string StoryWorld::Phone(char option)
{
	if (option == '4')
	{
		return "전화기를 넣었습니다.";
	}
	if (!m_Villages[m_PlayerVillage].m_PhoneEnabled)
	{
		return "이 지구의 전화 중계기가 꺼져 있습니다. 다시 켜야 전화를 걸 수 있습니다.";
	}
	if (option == '5')
	{
		const StoryFaction ruler = m_Villages[m_PlayerVillage].m_Ruler;
		if (m_FreeRoam && Notoriety(ruler) > 0)
		{
			return "아직 순찰대가 수색 중입니다. 지명도가 사라진 뒤 휴전을 요청하세요.";
		}
		SetPlayerRelation(ruler, 40);
		Log(m_Villages[m_PlayerVillage].m_Name + " agreed to a player truce by phone.");
		return "휴전이 성사됐습니다. 지역 세력 순찰대가 물러납니다.";
	}
	if (option == '3' && m_LedgerReport == LedgerReport::SourceConsented)
	{
		m_LedgerReport = LedgerReport::Published;
		Log("Follow-up: Ironworks deliveries differ from the dock ledger.");
		return "윤서진: 임하늘 씨 증언을 인수증과 대조했어요. 장부에 적힌 수량과 실제 반입 수량이 달랐습니다. 후속 기사에 실었어요.";
	}
	if (option == '2' && m_Bag == BagHolder::Security && PlayerKnowsBag() && m_Police <= -20)
	{
		m_Police += 20;
		const StoryNpc* chief = Find(103);
		RememberBagLead(BagLead::Security, chief ? chief->m_Home : Vec2(334, 190));
		Log("Internal affairs requested the security team's evidence custody record.");
		return "감찰관: 경비대 초소에서 대장을 찾아 가방을 요청하세요. 증거 보관 기록은 제가 요청해 뒀습니다.";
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
		return "증거 전달 완료\n연락책: 좋아. 사본은 받았어. 이제 다른 놈들이 원본을 찾기 시작하겠군.";
	}
	if (option == '2' && !m_PoliceHasCopy)
	{
		m_PoliceHasCopy = true;
		m_Police += 12;
		Log("Internal affairs received a copy of the police evidence.");
		return "증거 전달 완료\n감찰관: 압수 기록과 대조해 보겠습니다. 원본은 잘 보관하세요.";
	}
	if (option == '3' && m_ReporterContact && !m_ReporterHasCopy)
	{
		m_ReporterHasCopy = true;
		m_Residents += 5;
		Log("A reporter received a copy of the police evidence.");
		return "증거 전달 완료\n윤서진: 사본 받았어요. 부두에서 장부와 인수증을 직접 대조한 사람이 있으면, 제게 얘기해 줄 수 있는지 물어봐 주세요.";
	}
	if (option == '3' && m_ReporterHasCopy)
	{
		return m_LedgerReport == LedgerReport::Published ? "윤서진: 후속 기사는 나갔어요. 취재원 연결해 주셔서 고맙습니다." :
			"윤서진: 부두 장부를 직접 확인한 분을 찾고 있어요. 그분이 동의하면 다시 전화 주세요.";
	}
	return "그 연락처에는 보낼 수 있는 자료를 이미 전달했습니다.";
}

StoryObjective StoryWorld::CurrentObjective() const
{
	auto phoneObjective = [this](const char* instruction) -> StoryObjective
	{
		if (m_Villages[m_PlayerVillage].m_PhoneEnabled)
		{
			return { instruction };
		}
		return { "전화 중계기에서 E로 통신 복구", "전화 중계기", RelayPosition(m_PlayerVillage) };
	};
	if (m_LedgerReport == LedgerReport::SourceConsented)
	{
		return phoneObjective("C 연락처 → 3 윤서진 기자에게 임하늘 연결");
	}
	if (m_OrganizationHasCopy || m_PoliceHasCopy || m_ReporterHasCopy)
	{
		if (m_CargoInquiry == CargoInquiry::Reported)
		{
			return { "증거 전달 · 장부 조사 완료 | J 일지에서 다른 사건 확인" };
		}
		if (m_CargoInquiry == CargoInquiry::HasCopy)
		{
			return { "항만 동쪽 화물 부두에서 E로 인수표 조사", "화물 인수표", CityLayout::Landmarks[3].m_Stop };
		}
		const StoryNpc* worker = Find(DockWorkerIndex + 1);
		if (worker && worker->m_Health > 0 && !worker->m_Departed && !worker->m_Detained)
		{
			if (m_CargoInquiry == CargoInquiry::ReadReceipt)
			{
				return { "임하늘에게 두 기록의 수량 차이 보고", "임하늘", worker->m_Position };
			}
			return { "구시가지 임하늘과 대화 → 3 장부 사본 받기", "임하늘", worker->m_Position };
		}
		return { "증거 전달 완료 | J 일지에서 다른 사건 확인" };
	}
	if (PlayerHasEvidence())
	{
		return phoneObjective("C 연락처 열기 → 증거 사본을 보낼 상대 선택");
	}
	if (m_BagLead == BagLead::Security && m_Bag == BagHolder::Security && m_Police <= -20)
	{
		const StoryNpc* chief = Find(103);
		if (chief && chief->m_Trust <= 10)
		{
			return phoneObjective("C 연락처 → 2 경찰 감찰팀에 가방 보관 기록 요청");
		}
	}
	if (!PlayerKnowsBag())
	{
		const StoryNpc* mechanic = Find(1);
		if (mechanic && mechanic->m_Health > 0 && !mechanic->m_Departed && !mechanic->m_Detained)
		{
			return { "정비공에게 E로 대화 → 1 가방의 행방 묻기", "정비공", mechanic->m_Position };
		}
		return { "저수지 펌프장 주변에서 가방 단서 찾기", "펌프장", PumpHouse };
	}
	return { Lead(true), "마지막 단서", BagLeadPosition() };
}

std::string StoryWorld::Lead(bool brief) const
{
	switch (m_BagLead)
	{
	case BagLead::PumpHouse: return brief ? "펌프장 남쪽 담장 조사 · 가방 근처에서 E로 회수" : "가방의 마지막 단서 · 저수지 펌프장 남쪽 담장";
	case BagLead::VillageHall: return brief ? "마을회관 근처 조사하기" : "가방의 마지막 단서 · 마을회관 근처";
	case BagLead::Mechanic: return brief ? "정비공의 마지막 목격지 조사하기" : "가방의 마지막 단서 · 정비공이 들고 있었습니다.";
	case BagLead::Security: return brief ? "경비대장에게 가방에 관해 묻기" : "가방의 마지막 단서 · 경비대 보관. 경비대장에게 문의하세요.";
	case BagLead::Dropped: return brief ? "마지막 목격지에서 E로 가방 회수" : "가방의 마지막 단서 · 바닥에 떨어진 곳을 지도에 표시했습니다.";
	case BagLead::Player: return brief ? "경찰 증거 드라이브 확보" : "원본 드라이브 보관 중 · C로 연락처 열기";
	default: return brief ? "정비공에게 가방의 행방 묻기" : "정비소에서 가방의 행방을 물어보세요. 실종된 운전사도 근처에 숨어 있습니다.";
	}
}

bool StoryWorld::CanInspectCargoReceipt(Vec2 position) const
{
	const Vec2 quayEntrance = CityLayout::Landmarks[3].m_Stop;
	return !m_FreeRoam && m_CargoInquiry == CargoInquiry::HasCopy && Distance(position, quayEntrance) < 5 &&
		m_Sight(position, quayEntrance);
}

std::string StoryWorld::InspectCargoReceipt(Vec2 position)
{
	if (!CanInspectCargoReceipt(position))
	{
		return {};
	}
	m_CargoInquiry = CargoInquiry::ReadReceipt;
	return "야간 하역 인수표를 일지에 옮겨 적었습니다.\n" + CargoCounts(CargoDocument::Receipt) +
		"\n" + CargoCounts(CargoDocument::Ledger) + "\n임하늘에게 수량이 다른 화물을 알려주세요.";
}

const CargoManifest* StoryWorld::CargoComparison() const
{
	return !m_FreeRoam && m_CargoInquiry == CargoInquiry::ReadReceipt ? &NightCargo : nullptr;
}

std::string StoryWorld::CargoJournal() const
{
	switch (m_CargoInquiry)
	{
	case CargoInquiry::HasCopy:
		return "사라진 두 상자 · 항만 동쪽 화물 부두 창고 앞에서 인수표 조사\n" + CargoCounts(CargoDocument::Ledger);
	case CargoInquiry::ReadReceipt:
		return "사라진 두 상자 · 수량이 다른 화물을 구시가지의 임하늘에게 보고\n" + CargoCounts(CargoDocument::Ledger) +
			"\n" + CargoCounts(CargoDocument::Receipt);
	case CargoInquiry::Reported:
		return "사라진 두 상자 · 완료. 임하늘이 야간 하역조 임금 재정산을 요청했다.";
	default:
		return m_PlayerKnowsLedger ? "사라진 두 상자 · 임하늘에게 장부 사본 받기" : "";
	}
}

std::string StoryWorld::EvidenceJournal() const
{
	std::string entry;
	if (m_OrganizationHasCopy)
	{
		entry = "조직 연락책에게 사본 전달";
	}
	if (m_PoliceHasCopy)
	{
		if (!entry.empty())
		{
			entry += " / ";
		}
		entry += m_AuditStarted ? "경찰 감찰팀 재조사 착수" : "경찰 감찰팀에 사본 전달";
	}
	if (m_ReporterHasCopy)
	{
		if (!entry.empty())
		{
			entry += " / ";
		}
		entry += m_AnnouncementDelayed ? "기자의 자료 요청으로 재개발 발표 연기" : "윤서진 기자에게 사본 전달";
		if (m_LedgerReport == LedgerReport::SourceConsented)
		{
			entry += " · 임하늘 증언 동의";
		}
		else if (m_LedgerReport == LedgerReport::Published)
		{
			entry += " · 임하늘 증언 후속 보도";
		}
	}
	return entry;
}

bool StoryWorld::Save(std::ostream& output) const
{
	output << "STORYWORLD " << (m_FreeRoam ? 20 : 15) << '\n';
	output << m_GameSeconds << ' ' << m_RealSeconds << ' ' << int(m_Bag) << ' ' << m_BagPosition.x << ' ' << m_BagPosition.y << '\n';
	output << m_Karma << ' ' << m_Organization << ' ' << m_Residents << ' ' << m_Security << ' ' << m_Police << '\n';
	output << PlayerKnowsBag() << ' ' << (m_BagLead == BagLead::VillageHall) << ' ' << m_PlayerKnowsDriver << ' '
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
			<< npc.m_Nonlethal << ' ' << npc.m_SupportRequested << ' '
			<< npc.m_HomeVillage << ' ' << npc.m_Regional << ' ' << npc.m_FieldUnit << ' ' << npc.m_Courier << ' '
			<< npc.m_TravelRoute << ' ' << npc.m_TravelVillage << ' ' << npc.m_RespawnTime << ' '
			<< npc.m_Generation << ' ' << npc.m_Rumors << ' ' << int(npc.m_Routine) << ' '
			<< npc.m_Errand.x << ' ' << npc.m_Errand.y << ' ' << npc.m_Social.x << ' ' << npc.m_Social.y << ' '
			<< npc.m_PatrolEnd.x << ' ' << npc.m_PatrolEnd.y << ' ' << npc.m_DutySlot << ' ' << npc.m_RoutineWait << ' '
			<< npc.m_RoutineArrived << ' ' << npc.m_CombatGrace << ' ' << npc.m_FactionContact << ' ' << npc.m_FactionTarget << '\n';
	}
	output << m_RumorTimer << ' ' << m_PhoneTimer << ' ' << m_PlayerVillage << '\n';
	for (const StoryVillage& village : m_Villages)
	{
		output << village.m_PhoneEnabled << ' ' << village.m_Rumors << ' ' << village.m_TravelReports << ' '
			<< village.m_PhoneReports << ' ' << village.m_Tension << '\n';
	}
	for (const StoryRoute& route : m_Routes)
	{
		output << route.m_Blocked << ' ';
	}
	output << '\n';
	for (int first = 0; first < FactionCount; ++first)
	{
		output << PlayerRelation(StoryFaction(first)) << ' ';
		for (int second = 0; second < FactionCount; ++second)
		{
			output << m_FactionRelations[first][second] << ' ';
		}
		output << '\n';
	}
	output << m_NewsSerial << ' ' << m_News.size() << '\n';
	for (const std::string& line : m_News)
	{
		output << line << '\n';
	}
	output << int(m_BagLead) << ' ' << m_BagLeadPosition.x << ' ' << m_BagLeadPosition.y << '\n';
	output << int(m_CargoInquiry) << '\n';
	output << static_cast<int>(m_ParcelStatus) << ' ' << m_CollectedCans << ' ' << m_CarryingCan << ' '
		<< m_CanThrow.m_TimeLeft << ' ' << m_CanThrow.m_From.x << ' ' << m_CanThrow.m_From.y << ' '
		<< m_CanThrow.m_Landing.x << ' ' << m_CanThrow.m_Landing.y << ' ' << static_cast<int>(m_LedgerReport) << '\n';
	if (m_FreeRoam)
	{
		for (int faction = 0; faction < FactionCount; ++faction)
		{
			output << m_Notoriety[faction] << ' ' << m_NotorietyQuietTime[faction] << ' ';
		}
		output << '\n';
		for (const StoryVillage& village : m_Villages)
		{
			output << int(village.m_ConflictRival) << ' ' << village.m_ConflictCenter.x << ' ' << village.m_ConflictCenter.y << '\n';
		}
		output << m_DroppedSupplies.size() << '\n';
		for (const StorySupply& supply : m_DroppedSupplies)
		{
			output << int(supply.m_Kind) << ' ' << supply.m_Position.x << ' ' << supply.m_Position.y << '\n';
		}
		output << "INCIDENTS\n";
		auto saveIncidents = [&](const StoryRumors& source)
		{
			for (int serial : source.m_Incidents)
			{
				output << serial << ' ';
			}
			output << '\n';
		};
		for (const StoryVillage& village : m_Villages)
		{
			output << village.m_LastViolenceTime << ' ';
			saveIncidents(village);
		}
		for (const StoryNpc& npc : m_Npcs)
		{
			saveIncidents(npc);
		}
		const auto precision = output.precision(std::numeric_limits<float>::max_digits10);
		output << "TIMERS " << m_RunDistanceSinceStep << '\n';
		for (const StoryVillage& village : m_Villages)
		{
			output << village.m_ConflictCooldown << '\n';
		}
		for (const StoryNpc& npc : m_Npcs)
		{
			output << npc.m_PathRetry << ' ' << npc.m_PhonePoseTime << '\n';
		}
		output.precision(precision);
	}
	return bool(output);
}

bool StoryWorld::Load(std::istream& input)
{
	std::string title;
	int version = 0;
	if (!(input >> title >> version) || title != "STORYWORLD" || (version < 6 || version > 20))
	{
		return false;
	}
	m_LoadedLayoutVersion = version;
	int holder = 0;
	if (!(input >> m_GameSeconds >> m_RealSeconds >> holder >> m_BagPosition.x >> m_BagPosition.y) || holder < 0 || holder > 4 ||
		!std::isfinite(m_GameSeconds) || !std::isfinite(m_RealSeconds) || m_GameSeconds < 0 || m_RealSeconds < 0 ||
		!std::isfinite(m_BagPosition.x) || !std::isfinite(m_BagPosition.y) ||
		m_BagPosition.x < 3 || m_BagPosition.x > MapWidth - 3 || m_BagPosition.y < 3 || m_BagPosition.y > MapHeight - 3)
	{
		return false;
	}
	m_Bag = BagHolder(holder);
	bool knewBag = false;
	bool knewMove = false;
	if (!(input >> m_Karma >> m_Organization >> m_Residents >> m_Security >> m_Police >> knewBag >> knewMove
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
	if (!(input >> count) || count > 512)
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
			faction < 0 || faction > int(StoryFaction::None) || role < 0 || role > int(StoryRole::StreetThug) ||
			(faction == int(StoryFaction::None)) != (role == int(StoryRole::StreetThug)) ||
			(role == int(StoryRole::StreetThug) && (version < 20 || !npc.m_Guard)) || alert < 0 || alert > 7 ||
			task < 0 || task > static_cast<int>(version >= 13 ? StoryTask::InspectNoise : StoryTask::Pursue) ||
			!std::isfinite(npc.m_Position.x) || !std::isfinite(npc.m_Position.y) ||
			!std::isfinite(npc.m_Visit.x) || !std::isfinite(npc.m_Visit.y) ||
			!std::isfinite(npc.m_Home.x) || !std::isfinite(npc.m_Home.y) ||
			!std::isfinite(npc.m_Destination.x) || !std::isfinite(npc.m_Destination.y) ||
			!std::isfinite(npc.m_LastKnownPlayer.x) || !std::isfinite(npc.m_LastKnownPlayer.y) ||
			npc.m_VisualIndex < 0 || npc.m_VisualIndex >= 512 || npc.m_Id <= 0 ||
			npc.m_Home.x < 3 || npc.m_Home.x > MapWidth - 3 || npc.m_Home.y < 3 || npc.m_Home.y > MapHeight - 3 ||
			npc.m_Destination.x < 3 || npc.m_Destination.x > MapWidth - 3 || npc.m_Destination.y < 3 || npc.m_Destination.y > MapHeight - 3 ||
			!std::isfinite(npc.m_Health) || !std::isfinite(npc.m_SupportCooldown) ||
			npc.m_Health < 0 || npc.m_Health > 100 || npc.m_Position.x < 3 || npc.m_Position.x > MapWidth - 3 ||
			npc.m_Position.y < 3 || npc.m_Position.y > MapHeight - 3 || npc.m_Caution < 0 || npc.m_Caution > 100 ||
			npc.m_Courage < 0 || npc.m_Courage > 100 || npc.m_Loyalty < 0 || npc.m_Loyalty > 100 ||
			npc.m_ShiftStart < 0 || npc.m_ShiftStart > 1440 || npc.m_ShiftEnd < 0 || npc.m_ShiftEnd > 1440)
		{
			return false;
		}
		if (version >= 7)
		{
			if (!(input >> npc.m_HomeVillage >> npc.m_Regional >> npc.m_FieldUnit >> npc.m_Courier
				>> npc.m_TravelRoute >> npc.m_TravelVillage >> npc.m_RespawnTime >> npc.m_Generation >> npc.m_Rumors) ||
				npc.m_HomeVillage < 0 || npc.m_HomeVillage >= VillageCount || npc.m_TravelRoute < -1 || npc.m_TravelRoute >= 5 ||
				npc.m_TravelVillage < -1 || npc.m_TravelVillage >= VillageCount || !std::isfinite(npc.m_RespawnTime) ||
				npc.m_RespawnTime < 0 || npc.m_Generation < 0 || npc.m_Rumors > 31)
			{
				return false;
			}
		}
		else
		{
			for (const StoryNpc& existing : m_Npcs)
			{
				if (existing.m_Id != npc.m_Id)
				{
					continue;
				}
				npc.m_HomeVillage = existing.m_HomeVillage;
				npc.m_Regional = existing.m_Regional;
				npc.m_Courier = existing.m_Courier;
				if (!npc.m_Guard && npc.m_Regional)
				{
					npc.m_Position = npc.m_Home = npc.m_Destination = existing.m_Home;
					npc.m_Visit = existing.m_Visit;
				}
				break;
			}
		}
		if (version >= 8)
		{
			int routine = 0;
			const int slotLimit = role == int(StoryRole::StreetThug) ? StreetThugCount :
				(version >= 16 && !npc.m_Guard ? ResidentsPerDistrict : 20);
			if (!(input >> routine >> npc.m_Errand.x >> npc.m_Errand.y >> npc.m_Social.x >> npc.m_Social.y
				>> npc.m_PatrolEnd.x >> npc.m_PatrolEnd.y >> npc.m_DutySlot >> npc.m_RoutineWait
				>> npc.m_RoutineArrived >> npc.m_CombatGrace >> npc.m_FactionContact >> npc.m_FactionTarget) ||
				routine < 0 || routine > 7 || npc.m_DutySlot < 0 || npc.m_DutySlot >= slotLimit ||
				!std::isfinite(npc.m_RoutineWait) || npc.m_RoutineWait < 0 || npc.m_RoutineWait > 600 ||
				!std::isfinite(npc.m_CombatGrace) || npc.m_CombatGrace < 0 || npc.m_CombatGrace > 60 ||
				!std::isfinite(npc.m_FactionContact) || npc.m_FactionContact < 0 || npc.m_FactionContact > 1e6f ||
				npc.m_FactionTarget < -1)
			{
				return false;
			}
			for (Vec2 point : { npc.m_Errand, npc.m_Social, npc.m_PatrolEnd })
			{
				if (!std::isfinite(point.x) || !std::isfinite(point.y) || point.x < 0 || point.x > MapWidth || point.y < 0 || point.y > MapHeight)
				{
					return false;
				}
			}
			npc.m_Routine = StoryRoutine(routine);
		}
		for (const StoryNpc& other : loaded)
		{
			if (other.m_Id == npc.m_Id || (other.m_Guard == npc.m_Guard && other.m_VisualIndex == npc.m_VisualIndex))
			{
				return false;
			}
		}
		if (role == int(StoryRole::StreetThug) && (npc.m_Regional || npc.m_FieldUnit || npc.m_Courier ||
			npc.m_PatrolStep < 0 || npc.m_TravelRoute >= 0))
		{
			return false;
		}
		npc.m_Faction = StoryFaction(faction);
		npc.m_Role = StoryRole(role);
		npc.m_Task = StoryTask(task);
		npc.m_Alert = StoryAlert(alert);
		if (version < 10)
		{
			for (const StoryNpc& existing : m_Npcs)
			{
				if (existing.m_Id == npc.m_Id)
				{
					npc.m_HomeVillage = existing.m_HomeVillage;
					npc.m_Regional = existing.m_Regional;
					npc.m_FieldUnit = existing.m_FieldUnit;
					npc.m_Courier = existing.m_Courier;
					npc.m_DutySlot = existing.m_DutySlot;
					npc.m_Home = existing.m_Home;
					if (existing.m_Regional && existing.m_Guard)
					{
						npc.m_Faction = existing.m_Faction;
					}
					break;
				}
			}
			if (npc.m_Regional)
			{
				ConfigureRoutine(npc, true);
				npc.m_Alert = npc.m_Health > 0 ? StoryAlert::Routine : StoryAlert::Down;
			}
		}
		if (version == 10)
		{
			// New buildings retain their address indices. Refresh the physical
			// arrival points without changing saved allegiance, health or tasks.
			if (npc.m_Regional)
			{
				StoryNpc refreshed = npc;
				ConfigureRoutine(refreshed, false);
				npc.m_Home = refreshed.m_Home;
				npc.m_Visit = refreshed.m_Visit;
				npc.m_Errand = refreshed.m_Errand;
				npc.m_Social = refreshed.m_Social;
				npc.m_PatrolEnd = refreshed.m_PatrolEnd;
			}
			npc.m_Position = SafePosition(npc.m_Position);
			npc.m_Destination = SafePosition(npc.m_Destination);
			npc.m_RoutineArrived = false;
		}
		AssignCrossingPost(npc);
		if (!npc.m_Regional || !npc.m_RoutineArrived)
		{
			PlanPath(npc, false);
		}
		loaded.push_back(npc);
	}
	if (version >= 7)
	{
		if (!(input >> m_RumorTimer >> m_PhoneTimer >> m_PlayerVillage) || !std::isfinite(m_RumorTimer) ||
			!std::isfinite(m_PhoneTimer) || m_RumorTimer < 0 || m_PhoneTimer < 0 || m_PlayerVillage < 0 || m_PlayerVillage >= VillageCount)
		{
			return false;
		}
		for (StoryVillage& village : m_Villages)
		{
			if (!(input >> village.m_PhoneEnabled >> village.m_Rumors >> village.m_TravelReports >> village.m_PhoneReports >> village.m_Tension) ||
				village.m_Rumors > 31 || village.m_TravelReports < 0 || village.m_PhoneReports < 0 ||
				!std::isfinite(village.m_Tension) || village.m_Tension < 0 || village.m_Tension > 100)
			{
				return false;
			}
		}
		for (StoryRoute& route : m_Routes)
		{
			if (!(input >> route.m_Blocked))
			{
				return false;
			}
		}
		for (int first = 0; first < FactionCount; ++first)
		{
			int relation = 0;
			if (!(input >> relation) || relation < -100 || relation > 100)
			{
				return false;
			}
			m_PlayerRelations[first] = relation;
			for (int second = 0; second < FactionCount; ++second)
			{
				int& value = m_FactionRelations[first][second];
				if (!(input >> value) || value < -100 || value > 100 || (first == second && value != 100))
				{
					return false;
				}
			}
		}
		for (int first = 0; first < FactionCount; ++first)
		{
			for (int second = 0; second < FactionCount; ++second)
			{
				if (m_FactionRelations[first][second] != m_FactionRelations[second][first])
				{
					return false;
				}
			}
		}
	}
	else
	{
		for (const StoryNpc& existing : m_Npcs)
		{
			bool present = false;
			for (const StoryNpc& npc : loaded)
			{
				present = present || npc.m_Id == existing.m_Id;
			}
			if (!present)
			{
				loaded.push_back(existing);
			}
		}
	}
	if (version < 9)
	{
		const int oldEnds[5][2] = { {0, 1}, {1, 2}, {1, 3}, {2, 4}, {3, 4} };
		bool isolated[VillageCount] = {};
		for (int route = 0; route < 5; ++route)
		{
			if (m_Routes[route].m_Blocked)
			{
				isolated[oldEnds[route][0]] = true;
				isolated[oldEnds[route][1]] = true;
			}
		}
		for (StoryRoute& route : m_Routes) route.m_Blocked = isolated[route.m_From] || isolated[route.m_To];
		m_BagPosition = RestoredPlayerPosition(m_BagPosition);
	}
	if (version == 9 || version == 10) m_BagPosition = RestoredPlayerPosition(m_BagPosition);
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
	// Both branches used versions 12 and 13. Only the evidence layout
	// starts its extension with three fields (lead and two coordinates).
	std::string firstLine;
	bool hasLead = version >= 15;
	if (version >= 12)
	{
		if (!std::getline(input, firstLine))
		{
			return false;
		}
		if (version == 12 || version == 13)
		{
			std::istringstream fields(firstLine);
			const auto count = std::distance(std::istream_iterator<std::string>(fields), std::istream_iterator<std::string>());
			hasLead = count == 3;
			if (!hasLead && count != (version == 12 ? 1 : 8))
			{
				return false;
			}
		}
	}
	std::istringstream firstRow(firstLine);
	if (hasLead)
	{
		int lead = 0;
		if (!(firstRow >> lead >> m_BagLeadPosition.x >> m_BagLeadPosition.y) ||
			lead < int(BagLead::Unknown) || lead > int(BagLead::Player) ||
			!std::isfinite(m_BagLeadPosition.x) || !std::isfinite(m_BagLeadPosition.y) ||
			m_BagLeadPosition.x < 0 || m_BagLeadPosition.x > MapWidth ||
			m_BagLeadPosition.y < 0 || m_BagLeadPosition.y > MapHeight ||
			(lead == int(BagLead::Player)) != PlayerHasEvidence())
		{
			return false;
		}
		m_BagLead = BagLead(lead);
	}
	else
	{
		m_BagLead = PlayerHasEvidence() ? BagLead::Player : knewMove ? BagLead::VillageHall :
			knewBag ? BagLead::PumpHouse : BagLead::Unknown;
		m_BagLeadPosition = knewMove ? VillageHall : PumpHouse;
		// Old saves recorded some firsthand confirmations only in the event history.
		if (m_Bag == BagHolder::Security && std::any_of(news.begin(), news.end(), [](const std::string& line)
		{
			return line.find("  The player handed the evidence bag to security.") != std::string::npos ||
				line.find("  Internal affairs requested the security team's evidence custody record.") != std::string::npos;
		}))
		{
			m_BagLead = BagLead::Security;
			m_BagLeadPosition = Vec2(334, 190);
		}
	}
	int cargoStage = int(CargoInquiry::NotStarted);
	if (hasLead && version >= 13 && (!(input >> cargoStage) || cargoStage < int(CargoInquiry::NotStarted) ||
		cargoStage > int(CargoInquiry::Reported) || (cargoStage != int(CargoInquiry::NotStarted) &&
		(!m_PlayerKnowsLedger || !m_HarborLedgerCopied))))
	{
		return false;
	}
	m_CargoInquiry = CargoInquiry(cargoStage);
	const bool hasParcel = version >= 12 && (!hasLead || version >= 15);
	std::istream& parcelRow = version >= 15 ? input : static_cast<std::istream&>(firstRow);
	int parcelStatus = static_cast<int>(ParcelStatus::Available);
	if (hasParcel && (!(parcelRow >> parcelStatus) || parcelStatus < 0 || parcelStatus > static_cast<int>(ParcelStatus::Delivered)))
	{
		return false;
	}
	unsigned int collectedCans = 0;
	bool carryingCan = false;
	CanThrow flight;
	if (hasParcel && version >= 13)
	{
		if (!(parcelRow >> collectedCans >> carryingCan >> flight.m_TimeLeft >> flight.m_From.x >> flight.m_From.y
			>> flight.m_Landing.x >> flight.m_Landing.y) || (collectedCans >> CanSites.size()) != 0 ||
			(!collectedCans && (carryingCan || flight.m_TimeLeft > 0)) ||
			!std::isfinite(flight.m_TimeLeft) || flight.m_TimeLeft < 0 || flight.m_TimeLeft > CanThrow::Duration)
		{
			return false;
		}
		for (Vec2 point : { flight.m_From, flight.m_Landing })
		{
			if (!std::isfinite(point.x) || !std::isfinite(point.y) || point.x < 0 || point.y < 0 ||
				point.x > MapWidth || point.y > MapHeight)
			{
				return false;
			}
		}
	}
	int ledgerReport = static_cast<int>(LedgerReport::AwaitingSource);
	if (version >= 14 && (!(parcelRow >> ledgerReport) || ledgerReport < 0 ||
		ledgerReport > static_cast<int>(LedgerReport::Published) ||
		(ledgerReport != 0 && (!m_PlayerKnowsLedger || !m_ReporterContact || !m_ReporterHasCopy))))
	{
		return false;
	}
	if (version >= 16)
	{
		for (int faction = 0; faction < FactionCount; ++faction)
		{
			float& level = m_Notoriety[faction];
			float& quiet = m_NotorietyQuietTime[faction];
			if (!(input >> level >> quiet) || !std::isfinite(level) || level < 0 || level > 100 ||
				!std::isfinite(quiet) || quiet < 0 || quiet > 15)
			{
				return false;
			}
		}
		for (StoryVillage& village : m_Villages)
		{
			int rival = 0;
			Vec2& point = village.m_ConflictCenter;
			if (!(input >> rival >> point.x >> point.y) || rival < 0 || rival >= FactionCount ||
				rival == int(village.m_Ruler) || !std::isfinite(point.x) || !std::isfinite(point.y) ||
				point.x < 0 || point.x > MapWidth || point.y < 0 || point.y > MapHeight)
			{
				return false;
			}
			village.m_ConflictRival = StoryFaction(rival);
		}
	}
	else
	{
		m_Notoriety.fill(0);
		m_NotorietyQuietTime.fill(0);
	}
	std::vector<StorySupply> supplies;
	if (version >= 17)
	{
		size_t supplyCount = 0;
		if (!(input >> supplyCount) || supplyCount > MaxDroppedSupplies)
		{
			return false;
		}
		for (size_t index = 0; index < supplyCount; ++index)
		{
			int kind = 0;
			Vec2 point;
			if (!(input >> kind >> point.x >> point.y) ||
				(kind != int(StorySupplyKind::PistolAmmo) && kind != int(StorySupplyKind::Medkit)) ||
				!std::isfinite(point.x) || !std::isfinite(point.y) ||
				point.x < 0 || point.x > MapWidth || point.y < 0 || point.y > MapHeight)
			{
				return false;
			}
			supplies.push_back({ point, StorySupplyKind(kind) });
		}
	}
	if (version >= 18)
	{
		std::string marker;
		if (!(input >> marker) || marker != "INCIDENTS")
		{
			return false;
		}
		auto loadIncidents = [&](StoryRumors& source)
		{
			for (int& serial : source.m_Incidents)
			{
				if (!(input >> serial) || serial < 0 || serial > 1000000000)
				{
					return false;
				}
			}
			return true;
		};
		for (StoryVillage& village : m_Villages)
		{
			if (!(input >> village.m_LastViolenceTime) || !std::isfinite(village.m_LastViolenceTime) ||
				village.m_LastViolenceTime > m_RealSeconds || !loadIncidents(village))
			{
				return false;
			}
		}
		for (StoryNpc& npc : loaded)
		{
			if (!loadIncidents(npc))
			{
				return false;
			}
		}
	}
	else
	{
		for (StoryVillage& village : m_Villages)
		{
			village.m_LastViolenceTime = -60;
			village.m_Incidents.fill(0);
		}
	}
	float runDistance = 0;
	if (version >= 19)
	{
		std::string marker;
		if (!(input >> marker >> runDistance) || marker != "TIMERS" || !std::isfinite(runDistance) ||
			runDistance < 0 || runDistance >= RunningStepDistance)
		{
			return false;
		}
		auto readTimer = [&](float& timer, float maximum)
		{
			return (input >> timer) && std::isfinite(timer) && timer >= 0 && timer <= maximum;
		};
		for (StoryVillage& village : m_Villages)
		{
			if (!readTimer(village.m_ConflictCooldown, 4))
			{
				return false;
			}
		}
		for (StoryNpc& npc : loaded)
		{
			if (!readTimer(npc.m_PathRetry, 8) || !readTimer(npc.m_PhonePoseTime, 3))
			{
				return false;
			}
		}
	}
	else
	{
		for (StoryVillage& village : m_Villages)
		{
			village.m_ConflictCooldown = 0;
			if (version < 16)
			{
				village.m_ConflictRival = StoryFaction::Residents;
				village.m_ConflictCenter = Vec2();
			}
		}
	}
	m_DroppedSupplies.swap(supplies);
	m_PlayerSighted.fill(false);
	m_FreeRoam = version >= 16;
	m_LedgerReport = static_cast<LedgerReport>(ledgerReport);
	m_CollectedCans = collectedCans;
	m_CarryingCan = carryingCan;
	m_CanThrow = flight;
	m_RunDistanceSinceStep = runDistance;
	m_ParcelStatus = static_cast<ParcelStatus>(parcelStatus);
	m_Npcs.swap(loaded);
	m_News.swap(news);
	m_Shots.clear();
	return true;
}
