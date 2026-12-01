#include "stdafx.h"
#include "KoreanText.h"
#include <unordered_map>

std::string KoreanLabel(const std::string& label)
{
	// World and resource identifiers are also used to select models.
	static const std::unordered_map<std::string, const char*> labels = {
		{ "APARTMENTS", "아파트" },
		{ "BAKERY", "빵집" },
		{ "BONDED WAREHOUSE", "보세 창고" },
		{ "CAFE", "카페" },
		{ "CARGO TERMINAL", "화물 터미널" },
		{ "CLINIC", "진료소" },
		{ "CLOSED", "영업 종료" },
		{ "COLD STORAGE", "냉동 창고" },
		{ "COMMUNITY HALL", "주민회관" },
		{ "COOPERATIVE", "협동조합" },
		{ "DISPATCH OFFICE", "배차 사무소" },
		{ "DOCK HOUSING", "부두 숙소" },
		{ "DOCK OFFICE", "부두 사무소" },
		{ "FAMILY HOMES", "단독주택" },
		{ "FIELD QUARTERS", "현장 숙소" },
		{ "FISH MARKET", "수산시장" },
		{ "FISHING POST", "낚시터" },
		{ "FOUNDRY", "주물 공장" },
		{ "GARAGE", "정비소" },
		{ "GROCER", "식료품점" },
		{ "GROCERY", "식료품점" },
		{ "HOUSE", "주택" },
		{ "HOUSING", "주택 단지" },
		{ "LAUNDRY", "세탁소" },
		{ "LIBRARY", "도서관" },
		{ "MACHINE SHOP", "기계 가공소" },
		{ "MARKET", "시장" },
		{ "MARKET HALL", "시장 상가" },
		{ "NEIGHBORHOOD SHOP", "동네 가게" },
		{ "OLD MILL", "옛 방앗간" },
		{ "PHARMACY", "약국" },
		{ "PHONE RELAY [E]", "전화 중계기 [E]" },
		{ "POST OFFICE", "우체국" },
		{ "PUMP HOUSE", "펌프장" },
		{ "REPAIR YARD", "수리 작업장" },
		{ "RESERVOIR", "저수지" },
		{ "ROAD CHECKPOINT [E]", "도로 검문소 [E]" },
		{ "ROW HOUSE", "연립주택" },
		{ "SCHOOL", "학교" },
		{ "SHIP CHANDLER", "선박용품점" },
		{ "SINHANG BAY", "신항만" },
		{ "STORE", "상점" },
		{ "TAILOR", "양복점" },
		{ "TOOL DEPOT", "공구 창고" },
		{ "TRADING HOUSE", "무역 상사" },
		{ "UNION OFFICE", "노동조합 사무소" },
		{ "VACANT", "빈집" },
		{ "VILLAGE HALL", "마을회관" },
		{ "WAREHOUSE", "창고" },
		{ "WATER OFFICE", "상수도 사업소" },
		{ "WORKERS CANTEEN", "노동자 식당" },
		{ "WORKERS HOUSING", "노동자 숙소" },
		{ "WORKSHOP", "작업장" },
		{ "Sinhang Old Town", "구시가지" },
		{ "Ironworks", "제철 지구" },
		{ "Central Market", "중앙시장" },
		{ "Harborfront", "항만" },
		{ "Highland Gardens", "고지 정원" },
		{ "Reservoir Gardens", "저수지 공원" },
		{ "Twin Stack Foundry", "쌍굴뚝 주물 공장" },
		{ "Central Exchange", "중앙 거래소" },
		{ "Cargo Quay", "화물 부두" },
		{ "Civic Green School", "시민공원 학교" },
		{ "Residents", "주민" },
		{ "Security", "경비대" },
		{ "Organization", "조직" },
		{ "Smugglers", "밀수단" },
		{ "Rangers", "순찰대" },
		{ "Union", "노동조합" },
		{ "street patrol", "거리 순찰" },
		{ "facility guard", "시설 경비" },
		{ "maintenance", "시설 관리" },
		{ "logistics", "물류" },
	};
	auto found = labels.find(label);
	return found == labels.end() ? label : std::string(found->second);
}

std::string KoreanEvent(const std::string& event)
{
	// Saved journals store English event text, optionally prefixed by the time.
	const bool timed = event.size() >= 7 && event[2] == ':' && event.compare(5, 2, "  ") == 0;
	const size_t start = timed ? 7 : 0;
	const std::string prefix = event.substr(0, start);
	const std::string message = event.substr(start);
	static const std::unordered_map<std::string, const char*> messages = {
		{ "The day begins. People are already at work.", "하루가 시작됐습니다. 사람들은 이미 일하고 있습니다." },
		{ "The mechanic hid the bag near the village hall.", "정비공이 마을회관 근처에 가방을 숨겼습니다." },
		{ "The mechanic collected the bag before anyone else.", "정비공이 누구보다 먼저 가방을 챙겼습니다." },
		{ "The driver escaped the village. His vehicle remains unaccounted for.", "운전사는 마을을 빠져나갔습니다. 차량은 아직 찾지 못했습니다." },
		{ "Security recovered the evidence bag.", "경비대가 증거 가방을 회수했습니다." },
		{ "Security found an empty pump house and began asking witnesses.", "경비대가 빈 펌프장을 발견하고 목격자들에게 묻기 시작했습니다." },
		{ "A wounded field combatant fell back toward an allied post.", "부상당한 현장 요원이 아군 초소로 후퇴했습니다." },
		{ "A field unit called nearby allies to the last known position.", "현장 요원이 마지막으로 확인한 위치에 주변 아군을 불렀습니다." },
		{ "A field unit called for support, but no ally was close enough to answer.", "현장 요원이 지원을 요청했지만 응답할 수 있는 아군이 근처에 없었습니다." },
		{ "An injured resident fled the village.", "부상당한 주민이 마을에서 달아났습니다." },
		{ "The organization caught the driver before he could leave.", "조직이 떠나려던 운전사를 붙잡았습니다." },
		{ "A resident warned the mechanic about the security search.", "주민이 정비공에게 경비대의 수색을 알렸습니다." },
		{ "The organization learned that the driver left by the southbound road.", "조직이 운전사가 남쪽 도로로 떠났다는 사실을 알게 됐습니다." },
		{ "A customer warned the mechanic that security was watching the pump house.", "손님이 정비공에게 경비대가 펌프장을 감시 중이라고 알렸습니다." },
		{ "Security received a lead pointing toward the pump house.", "경비대가 펌프장에 관한 단서를 입수했습니다." },
		{ "A dock worker copied a disputed cargo ledger.", "부두 노동자가 문제의 화물 장부를 복사했습니다." },
		{ "Internal affairs opened a new review of the seized weapons.", "경찰 감찰팀이 압수된 무기를 다시 조사하기 시작했습니다." },
		{ "The redevelopment announcement was delayed after a reporter asked for records.", "기자의 기록 공개 요청으로 재개발 발표가 연기됐습니다." },
		{ "Nearby witnesses heard a gunshot.", "주변 목격자들이 총성을 들었습니다." },
		{ "The roadside camera was destroyed.", "도로변 카메라가 파괴됐습니다." },
		{ "The roadside camera stopped reporting.", "도로변 카메라가 영상 전송을 중단했습니다." },
		{ "The player took the evidence bag.", "증거 가방을 확보했습니다." },
		{ "An isolated guard surrendered.", "고립된 경비가 항복했습니다." },
		{ "A field combatant was incapacitated.", "현장 요원이 제압됐습니다." },
		{ "A field combatant was killed.", "현장 요원이 사망했습니다." },
		{ "A resident was injured or killed.", "주민이 다치거나 사망했습니다." },
		{ "A surrendering guard was restrained without lethal force.", "항복한 경비가 살아 있는 채로 구속됐습니다." },
		{ "The mechanic was warned about the security search.", "정비공에게 경비대의 수색을 알렸습니다." },
		{ "The player helped the driver evade the organization.", "운전사가 조직을 피해 달아나도록 도왔습니다." },
		{ "The driver's location was given to the organization.", "조직에 운전사의 위치를 알렸습니다." },
		{ "Medicine reached the fisherman.", "어부에게 약이 도착했습니다." },
		{ "The security chief released the bag after a formal challenge.", "공식 이의 제기를 받은 경비대장이 가방을 넘겼습니다." },
		{ "The player handed the evidence bag to security.", "경비대에 증거 가방을 넘겼습니다." },
		{ "A local witness gave the player a pump house lead.", "지역 목격자에게서 펌프장 단서를 얻었습니다." },
		{ "The player learned where the missing driver was last seen.", "실종된 운전사가 마지막으로 목격된 장소를 알아냈습니다." },
		{ "A resident described the roadside camera and its faulty reports.", "주민이 도로변 카메라의 오인 기록을 알려 줬습니다." },
		{ "A dock worker described a discrepancy in the cargo ledger.", "부두 노동자가 화물 장부의 불일치를 알려 줬습니다." },
		{ "The player received the reporter's contact from a resident.", "주민에게서 기자 연락처를 받았습니다." },
		{ "Internal affairs requested the security team's evidence custody record.", "경찰 감찰팀이 경비대에 증거 보관 기록을 요청했습니다." },
		{ "The organization received a copy of the police evidence.", "조직이 경찰 증거 사본을 받았습니다." },
		{ "Internal affairs received a copy of the police evidence.", "경찰 감찰팀이 증거 사본을 받았습니다." },
		{ "Follow-up: Ironworks deliveries differ from the dock ledger.", "후속 보도 「제철소 반입 수량, 부두 장부와 달랐다」" },
		{ "A reporter received a copy of the police evidence.", "기자가 경찰 증거 사본을 받았습니다." },
		{ "Sinhang City has a central market, mixed-use streets and five distinct districts. Factions patrol streets and work at dispersed facilities.", "신항의 다섯 지구에는 시장과 주거·상업 구역이 있습니다. 여러 세력이 거리를 순찰하고 곳곳의 시설에서 일합니다." },
		{ "Checkpoint closed. Traveling NPCs stop; phone relays still carry news.", "검문소를 닫았습니다. 통행은 중단되지만 전화로는 소식이 전해집니다." },
		{ "Checkpoint reopened. Traveling NPCs can continue.", "검문소를 열었습니다. 다시 통행할 수 있습니다." },
	};
	auto found = messages.find(message);
	if (found != messages.end())
	{
		return prefix + found->second;
	}

	struct Translation
	{
		std::string m_English;
		const char* m_Korean;
	};
	static const Translation suffixes[] = {
		{ " received news carried by a traveler.", ": 여행객이 소식을 전했습니다." },
		{ " received a phone report.", ": 전화로 소식을 받았습니다." },
		{ ": phone relay restored.", ": 전화 중계기를 복구했습니다." },
		{ ": phone rumors blocked. Roads still carry news.", ": 전화로 소문이 퍼지지 않습니다. 통행을 통해서는 계속 전해집니다." },
		{ " agreed to a player truce by phone.", ": 전화로 휴전에 합의했습니다." },
		{ " agreed to a truce with the player.", ": 플레이어와 휴전에 합의했습니다." },
		{ " is now hostile to the player.", ": 플레이어를 적으로 간주합니다." },
	};
	for (const Translation& suffix : suffixes)
	{
		if (message.size() > suffix.m_English.size())
		{
			size_t split = message.size() - suffix.m_English.size();
			if (message.compare(split, suffix.m_English.size(), suffix.m_English) == 0)
			{
				return prefix + KoreanLabel(message.substr(0, split)) + suffix.m_Korean;
			}
		}
	}

	static const Translation treaties[] = {
		{ " signed an alliance with ", "동맹 체결" },
		{ " declared hostility to ", "적대 선언" },
	};
	for (const Translation& treaty : treaties)
	{
		size_t split = message.find(treaty.m_English);
		if (split != std::string::npos && message.back() == '.')
		{
			size_t second = split + treaty.m_English.size();
			return prefix + KoreanLabel(message.substr(0, split)) + " → " +
				KoreanLabel(message.substr(second, message.size() - second - 1)) + ": " + treaty.m_Korean;
		}
	}
	return event;
}
