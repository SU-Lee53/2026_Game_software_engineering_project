#include "stdafx.h"
#include "WorldMonitor.h"
#include "StoryGame.h"
#include "CityLayout.h"
#include <Windows.h>
#include <shellapi.h>
#include <winhttp.h>
#include <objbase.h>
#include <cmath>
#include <cstdio>
#include <iomanip>
#include <locale>
#include <sstream>
#include <stdexcept>

#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")

namespace
{
	const size_t MaxSnapshotBytes = 1024 * 1024;
	const size_t MaxEntities = 4096;
	const size_t MaxNameCharacters = 128;
	const size_t MaxNewsCharacters = 512;
	const size_t MaxNewsItems = 24;

	class InternetHandle
	{
	public:
		explicit InternetHandle(HINTERNET value) : m_Value(value) {}
		~InternetHandle()
		{
			if (m_Value)
			{
				WinHttpCloseHandle(m_Value);
			}
		}
		InternetHandle(const InternetHandle&) = delete;
		InternetHandle& operator=(const InternetHandle&) = delete;
		HINTERNET Get() const { return m_Value; }

	private:
		HINTERNET m_Value;
	};

	std::wstring Environment(const wchar_t* name, bool* valid = nullptr)
	{
		if (valid)
		{
			*valid = true;
		}
		wchar_t buffer[513] = {};
		DWORD length = GetEnvironmentVariableW(name, buffer, DWORD(sizeof(buffer) / sizeof(buffer[0])));
		if (length >= sizeof(buffer) / sizeof(buffer[0]))
		{
			if (valid)
			{
				*valid = false;
			}
			std::fprintf(stderr, "[Monitor] Ignoring an oversized environment setting.\n");
			return std::wstring();
		}
		return std::wstring(buffer, length);
	}

	std::string Utf8(const std::wstring& value)
	{
		if (value.empty())
		{
			return std::string();
		}
		int length = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(), int(value.size()), nullptr, 0, nullptr, nullptr);
		if (length <= 0)
		{
			return std::string();
		}
		std::string result(size_t(length), '\0');
		if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(), int(value.size()), &result[0], length, nullptr, nullptr))
		{
			return std::string();
		}
		return result;
	}

	bool ValidWorldId(const std::wstring& value)
	{
		if (value.empty() || value.size() > 128)
		{
			return false;
		}
		for (wchar_t c : value)
		{
			if (!((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') ||
				(c >= L'0' && c <= L'9') || c == L'_' || c == L'-' || c == L'.' || c == L':'))
			{
				return false;
			}
		}
		return true;
	}

	std::string NewSessionId()
	{
		GUID guid;
		if (FAILED(CoCreateGuid(&guid)))
		{
			return std::string();
		}
		wchar_t buffer[40] = {};
		if (!StringFromGUID2(guid, buffer, int(sizeof(buffer) / sizeof(buffer[0]))))
		{
			return std::string();
		}
		return Utf8(std::wstring(buffer + 1, 36));
	}

	// Escape controls and repair invalid UTF-8 without splitting a code point.
	void JsonString(std::ostream& output, const std::string& value, size_t maxCharacters)
	{
		static const char digits[] = "0123456789abcdef";
		output << '"';
		size_t characters = 0;
		for (size_t index = 0; index < value.size() && characters < maxCharacters; ++characters)
		{
			unsigned char c = static_cast<unsigned char>(value[index]);
			if (c < 0x80)
			{
				if (c == '"' || c == '\\')
				{
					output << '\\' << char(c);
				}
				else if (c < 0x20)
				{
					if (c == '\t' || c == '\n' || c == '\r')
					{
						output << "\\u00" << digits[c >> 4] << digits[c & 15];
					}
					else
					{
						output << "\\ufffd";
					}
				}
				else
				{
					output << char(c);
				}
				++index;
				continue;
			}
			size_t width = c >= 0xc2 && c <= 0xdf ? 2 : c >= 0xe0 && c <= 0xef ? 3 : c >= 0xf0 && c <= 0xf4 ? 4 : 0;
			unsigned int codepoint = width == 2 ? c & 0x1f : width == 3 ? c & 0x0f : c & 0x07;
			bool valid = width != 0 && width <= value.size() - index;
			for (size_t part = 1; valid && part < width; ++part)
			{
				unsigned char next = static_cast<unsigned char>(value[index + part]);
				valid = (next & 0xc0) == 0x80;
				codepoint = (codepoint << 6) | (next & 0x3f);
			}
			valid = valid && !(width == 3 && codepoint < 0x800) && !(width == 4 && codepoint < 0x10000) &&
				codepoint <= 0x10ffff && !(codepoint >= 0xd800 && codepoint <= 0xdfff);
			if (valid)
			{
				output.write(value.data() + index, std::streamsize(width));
				index += width;
			}
			else
			{
				output << "\\ufffd";
				++index;
			}
		}
		output << '"';
	}

	const char* RoleName(StoryRole role)
	{
		switch (role)
		{
		case StoryRole::Mechanic: return "mechanic";
		case StoryRole::Shopkeeper: return "shopkeeper";
		case StoryRole::Fisherman: return "fisherman";
		case StoryRole::Representative: return "representative";
		case StoryRole::Resident: return "resident";
		case StoryRole::Debtor: return "debtor";
		case StoryRole::GateGuard: return "gate_guard";
		case StoryRole::PumpGuard: return "pump_guard";
		case StoryRole::TrailGuard: return "trail_guard";
		case StoryRole::SecurityChief: return "security_chief";
		case StoryRole::RovingGuard: return "roving_guard";
		case StoryRole::GangCollector: return "gang_collector";
		case StoryRole::GangLookout: return "gang_lookout";
		case StoryRole::WarehouseEnforcer: return "warehouse_enforcer";
		case StoryRole::WarehouseRunner: return "warehouse_runner";
		case StoryRole::StreetThug: return "street_thug";
		default: return "unknown";
		}
	}

	const char* FactionName(StoryFaction faction)
	{
		switch (faction)
		{
		case StoryFaction::Residents: return "residents";
		case StoryFaction::Security: return "security";
		case StoryFaction::Organization: return "organization";
		case StoryFaction::Smugglers: return "smugglers";
		case StoryFaction::Rangers: return "rangers";
		case StoryFaction::Union: return "union";
		case StoryFaction::None: return "unaffiliated";
		default: return "unknown";
		}
	}

	const char* TaskName(StoryTask task)
	{
		switch (task)
		{
		case StoryTask::Work: return "work";
		case StoryTask::Visit: return "visit";
		case StoryTask::Patrol: return "patrol";
		case StoryTask::HideBag: return "hide_bag";
		case StoryTask::RecoverBag: return "recover_bag";
		case StoryTask::Search: return "search";
		case StoryTask::Flee: return "flee";
		case StoryTask::Return: return "return";
		case StoryTask::Support: return "support";
		case StoryTask::Retreat: return "retreat";
		case StoryTask::Pursue: return "pursue";
		case StoryTask::InspectNoise: return "inspect_noise";
		default: return "unknown";
		}
	}

	const char* AlertName(StoryAlert alert)
	{
		switch (alert)
		{
		case StoryAlert::Routine: return "routine";
		case StoryAlert::Suspicious: return "suspicious";
		case StoryAlert::Hostile: return "hostile";
		case StoryAlert::Searching: return "searching";
		case StoryAlert::Surrendered: return "surrendered";
		case StoryAlert::Down: return "down";
		case StoryAlert::CallingSupport: return "calling_support";
		case StoryAlert::Retreating: return "retreating";
		default: return "unknown";
		}
	}

	int InitialHealth(const StoryNpc& npc)
	{
		// StoryNpc has no max-health field; mirror StoryWorld::AddGuard here.
		if (!npc.m_Guard || npc.m_Role == StoryRole::SecurityChief)
		{
			return 100;
		}
		return npc.m_Role == StoryRole::WarehouseEnforcer ? 90 : npc.m_Role == StoryRole::WarehouseRunner ? 65 : 75;
	}

	float Finite(float value)
	{
		return std::isfinite(value) ? value : 0.0f;
	}

	std::wstring ParentDirectory(const std::wstring& path)
	{
		size_t slash = path.find_last_of(L"\\/");
		return slash == std::wstring::npos ? std::wstring() : path.substr(0, slash);
	}

	bool IsFile(const std::wstring& path)
	{
		DWORD attributes = GetFileAttributesW(path.c_str());
		return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
	}

	std::wstring ServerScript()
	{
		wchar_t buffer[32768] = {};
		DWORD length = GetModuleFileNameW(nullptr, buffer, DWORD(sizeof(buffer) / sizeof(buffer[0])));
		if (length && length < sizeof(buffer) / sizeof(buffer[0]))
		{
			std::wstring directory = ParentDirectory(std::wstring(buffer, length));
			for (int level = 0; level < 3 && !directory.empty(); ++level)
			{
				std::wstring script = directory + L"\\monitoring\\server.py";
				if (IsFile(script))
				{
					return script;
				}
				directory = ParentDirectory(directory);
			}
		}
		length = GetCurrentDirectoryW(DWORD(sizeof(buffer) / sizeof(buffer[0])), buffer);
		if (length && length < sizeof(buffer) / sizeof(buffer[0]))
		{
			std::wstring directory(buffer, length);
			for (int level = 0; level < 2 && !directory.empty(); ++level)
			{
				std::wstring script = directory + L"\\monitoring\\server.py";
				if (IsFile(script))
				{
					return script;
				}
				directory = ParentDirectory(directory);
			}
		}
		return std::wstring();
	}

	std::wstring FindPython(const wchar_t* name)
	{
		wchar_t buffer[32768] = {};
		DWORD length = SearchPathW(nullptr, name, nullptr, DWORD(sizeof(buffer) / sizeof(buffer[0])), buffer, nullptr);
		if (!length || length >= sizeof(buffer) / sizeof(buffer[0]))
		{
			return std::wstring();
		}
		std::wstring result(buffer, length);
		// Avoid opening the Store installation alias as a background helper.
		if (result.find(L"\\WindowsApps\\") != std::wstring::npos)
		{
			return std::wstring();
		}
		return result;
	}

	bool StartReceiver(unsigned short port)
	{
		std::wstring script = ServerScript();
		if (script.empty())
		{
			std::fprintf(stderr, "[Monitor] Cannot find monitoring/server.py; rebuild to copy the monitor assets.\n");
			return false;
		}
		bool valid = true;
		std::wstring configured = Environment(L"SIMPLEGAME_MONITOR_PYTHON", &valid);
		if (!valid || (!configured.empty() && !IsFile(configured)))
		{
			std::fprintf(stderr, "[Monitor] SIMPLEGAME_MONITOR_PYTHON must be a Python executable path.\n");
			return false;
		}
		for (int attempt = 0; attempt < (configured.empty() ? 2 : 1); ++attempt)
		{
			std::wstring executable = configured.empty() ? FindPython(attempt == 0 ? L"python.exe" : L"py.exe") : configured;
			if (executable.empty())
			{
				continue;
			}
			std::wstring command = L"\"" + executable + L"\"";
			if (configured.empty() && attempt == 1)
			{
				command += L" -3";
			}
			command += L" -B \"" + script + L"\" --port " + std::to_wstring(port) + L" --idle-timeout 10";
			STARTUPINFOW startup = {};
			startup.cb = sizeof(startup);
			PROCESS_INFORMATION process = {};
			std::wstring directory = ParentDirectory(script);
			if (CreateProcessW(executable.c_str(), &command[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
				nullptr, directory.c_str(), &startup, &process))
			{
				CloseHandle(process.hThread);
				CloseHandle(process.hProcess);
				return true;
			}
		}
		std::fprintf(stderr, "[Monitor] Cannot start Python. Install Python 3.10+ or set SIMPLEGAME_MONITOR_PYTHON.\n");
		return false;
	}

	bool PostSnapshot(unsigned short port, std::string& body, DWORD& error, DWORD& status)
	{
		InternetHandle session(WinHttpOpen(L"SimpleGameMonitor/1", WINHTTP_ACCESS_TYPE_NO_PROXY,
			WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
		if (!session.Get() || !WinHttpSetTimeouts(session.Get(), 500, 500, 500, 500))
		{
			error = GetLastError();
			return false;
		}
		DWORD connectAttempts = 1;
		if (!WinHttpSetOption(session.Get(), WINHTTP_OPTION_CONNECT_RETRIES, &connectAttempts, sizeof(connectAttempts)))
		{
			error = GetLastError();
			return false;
		}
		InternetHandle connection(WinHttpConnect(session.Get(), L"127.0.0.1", port, 0));
		if (!connection.Get())
		{
			error = GetLastError();
			return false;
		}
		InternetHandle request(WinHttpOpenRequest(connection.Get(), L"POST", L"/api/snapshots", nullptr,
			WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, 0));
		if (!request.Get())
		{
			error = GetLastError();
			return false;
		}
		DWORD redirectPolicy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
		DWORD disabledFeatures = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION;
		DWORD maxHeaderBytes = 16 * 1024;
		DWORD responseTimeout = 500;
		if (!WinHttpSetOption(request.Get(), WINHTTP_OPTION_REDIRECT_POLICY, &redirectPolicy, sizeof(redirectPolicy)) ||
			!WinHttpSetOption(request.Get(), WINHTTP_OPTION_DISABLE_FEATURE, &disabledFeatures, sizeof(disabledFeatures)) ||
			!WinHttpSetOption(request.Get(), WINHTTP_OPTION_MAX_RESPONSE_HEADER_SIZE, &maxHeaderBytes, sizeof(maxHeaderBytes)) ||
			!WinHttpSetOption(request.Get(), WINHTTP_OPTION_RECEIVE_RESPONSE_TIMEOUT, &responseTimeout, sizeof(responseTimeout)))
		{
			error = GetLastError();
			return false;
		}
		const wchar_t headers[] = L"Content-Type: application/json; charset=utf-8\r\n";
		if (!WinHttpSendRequest(request.Get(), headers, DWORD(-1), &body[0], DWORD(body.size()), DWORD(body.size()), 0) ||
			!WinHttpReceiveResponse(request.Get(), nullptr))
		{
			error = GetLastError();
			return false;
		}
		DWORD statusBytes = sizeof(status);
		if (!WinHttpQueryHeaders(request.Get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
			WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusBytes, WINHTTP_NO_HEADER_INDEX))
		{
			error = GetLastError();
			return false;
		}
		return status >= 200 && status < 300;
	}
}

WorldMonitor::~WorldMonitor()
{
	Stop();
}

void WorldMonitor::Start()
{
	if (m_Running || m_Worker.joinable())
	{
		return;
	}
	if (Environment(L"SIMPLEGAME_MONITOR_ENABLED") == L"0")
	{
		return;
	}
	m_Port = 8765;
	bool validSetting = true;
	std::wstring portSetting = Environment(L"SIMPLEGAME_MONITOR_PORT", &validSetting);
	if (!validSetting)
	{
		std::fprintf(stderr, "[Monitor] Invalid SIMPLEGAME_MONITOR_PORT; monitoring disabled.\n");
		return;
	}
	if (!portSetting.empty())
	{
		unsigned int port = 0;
		bool valid = portSetting.size() <= 5;
		for (wchar_t c : portSetting)
		{
			if (c < L'0' || c > L'9' || !valid)
			{
				valid = false;
				break;
			}
			port = port * 10 + static_cast<unsigned int>(c - L'0');
		}
		if (!valid || port == 0 || port > 65535)
		{
			std::fprintf(stderr, "[Monitor] Invalid SIMPLEGAME_MONITOR_PORT; monitoring disabled.\n");
			return;
		}
		m_Port = static_cast<unsigned short>(port);
	}
	m_WorldId = "sinhang";
	std::wstring worldSetting = Environment(L"SIMPLEGAME_WORLD_ID", &validSetting);
	if (!validSetting)
	{
		std::fprintf(stderr, "[Monitor] Invalid SIMPLEGAME_WORLD_ID; monitoring disabled.\n");
		return;
	}
	if (!worldSetting.empty())
	{
		if (!ValidWorldId(worldSetting))
		{
			std::fprintf(stderr, "[Monitor] Invalid SIMPLEGAME_WORLD_ID; monitoring disabled.\n");
			return;
		}
		m_WorldId = Utf8(worldSetting);
	}
	m_WorldName = Utf8(Environment(L"SIMPLEGAME_WORLD_NAME"));
	if (m_WorldName.empty())
	{
		m_WorldName = "Sinhang City";
	}
	m_SessionId = NewSessionId();
	if (m_SessionId.empty())
	{
		std::fprintf(stderr, "[Monitor] Could not create a session ID; monitoring disabled.\n");
		return;
	}
	m_Sequence = 0;
	m_SnapshotErrorLogged = false;
	m_NextPublish = std::chrono::steady_clock::now();
	m_StopRequested = false;
	m_OpenDashboardRequested = false;
	m_Pending.clear();
	try
	{
		m_Worker = std::thread(&WorldMonitor::Run, this);
		m_Running = true;
	}
	catch (const std::exception&)
	{
		std::fprintf(stderr, "[Monitor] Could not start sender; monitoring disabled.\n");
	}
}

void WorldMonitor::RequestOpenDashboard()
{
	if (m_Running)
	{
		m_OpenDashboardRequested = true;
	}
	else
	{
		std::fprintf(stderr, "[Monitor] Monitoring is disabled.\n");
	}
}

void WorldMonitor::Tick(const StoryGame& game)
{
	if (!m_Running)
	{
		return;
	}
	auto now = std::chrono::steady_clock::now();
	if (now < m_NextPublish)
	{
		return;
	}
	m_NextPublish = now + std::chrono::seconds(1);
	++m_Sequence;
	try
	{
		std::string snapshot = BuildSnapshot(game);
		if (snapshot.empty())
		{
			throw std::length_error("snapshot exceeds monitoring limits");
		}
		{
			std::lock_guard<std::mutex> lock(m_Mutex);
			m_Pending.swap(snapshot);
		}
		m_SnapshotErrorLogged = false;
		m_Ready.notify_one();
	}
	catch (const std::exception&)
	{
		if (!m_SnapshotErrorLogged)
		{
			std::fprintf(stderr, "[Monitor] Snapshot could not be serialized within monitoring limits.\n");
			m_SnapshotErrorLogged = true;
		}
	}
}

void WorldMonitor::Stop()
{
	m_Running = false;
	if (!m_Worker.joinable())
	{
		return;
	}
	{
		std::lock_guard<std::mutex> lock(m_Mutex);
		m_StopRequested = true;
		m_Pending.clear();
	}
	m_Ready.notify_one();
	m_Worker.join();
}

std::string WorldMonitor::BuildSnapshot(const StoryGame& game) const
{
	const StoryWorld& world = game.World();
	if (world.Npcs().size() > MaxEntities)
	{
		return std::string();
	}
	std::ostringstream output;
	output.imbue(std::locale::classic());
	output << std::setprecision(7) << std::boolalpha;
	auto sentAt = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
	int minute = (world.MinutesOfDay() % 1440 + 1440) % 1440;
	const bool paused = game.SimulationPaused();
	output << "{\"schema_version\":1,\"type\":\"world.snapshot\",\"world\":{\"id\":";
	JsonString(output, m_WorldId, 128);
	output << ",\"name\":";
	JsonString(output, m_WorldName, MaxNameCharacters);
	output << "},\"session_id\":";
	JsonString(output, m_SessionId, 128);
	output << ",\"sequence\":" << m_Sequence << ",\"sent_at_ms\":" << (sentAt < 0 ? 0 : sentAt);
	output << ",\"simulation\":{\"minutes_of_day\":" << minute << ",\"paused\":" << paused << '}';
	output << ",\"villages\":[";
	for (int index = 0; index < StoryWorld::VillageCount; ++index)
	{
		if (index)
		{
			output << ',';
		}
		const StoryVillage& village = world.Villages()[index];
		int registered = 0;
		int buildings = 0;
		int mixedUse = 0;
		int rumors = 0;
		int closed = 0;
		int checkpoints = 0;
		int roads = 0;
		for (const StoryNpc& npc : world.Npcs())
		{
			if (!npc.m_Guard && npc.m_HomeVillage == index)
			{
				++registered;
			}
		}
		for (const Obstacle& obstacle : game.m_Obstacles)
		{
			if (obstacle.m_Style < 2 && obstacle.m_Height >= 4 && obstacle.m_Size.x >= 8 && obstacle.m_Size.y >= 8 &&
				world.VillageAt(obstacle.m_Position) == index)
			{
				++buildings;
				if (obstacle.m_ArtDistrict >= 0 && obstacle.m_ArtDistrict != index) ++mixedUse;
			}
		}
		for (std::uint32_t bits = village.m_Rumors; bits; bits >>= 1)
		{
			rumors += bits & 1;
		}
		for (int road = 0; road < int(world.Routes().size()); ++road)
		{
			const StoryRoute& route = world.Routes()[road];
			if (route.m_From != index && route.m_To != index)
			{
				continue;
			}
			++roads;
			if (route.m_Blocked)
			{
				++checkpoints;
			}
			if (!world.RouteOpenForTravel(road))
			{
				++closed;
			}
		}
		output << "{\"id\":\"village-" << index << "\",\"name\":";
		JsonString(output, village.m_Name, MaxNameCharacters);
		output << ",\"area_kind\":\"district\",\"ruler\":\"" << FactionName(village.m_Ruler);
		output << "\",\"mood\":\"" << world.VillageMood(index) << "\",\"tension\":" << Finite(village.m_Tension);
		output << ",\"notoriety\":" << world.Notoriety(village.m_Ruler);
		output << ",\"at_war\":" << village.AtWar() << ",\"closed_checkpoints\":" << checkpoints;
		if (village.m_ConflictRival != StoryFaction::Residents)
		{
			output << ",\"conflict_rival\":\"" << FactionName(village.m_ConflictRival) << '"';
			output << ",\"conflict_center\":{\"x\":" << Finite(village.m_ConflictCenter.x)
				<< ",\"y\":" << Finite(village.m_ConflictCenter.y) << '}';
		}
		output << ",\"phone_enabled\":" << village.m_PhoneEnabled << ",\"rumor_count\":" << rumors;
		output << ",\"travel_reports\":" << village.m_TravelReports << ",\"phone_reports\":" << village.m_PhoneReports;
		output << ",\"landmark\":";
		JsonString(output, CityLayout::Landmarks[index].m_Name, MaxNameCharacters);
		output << ",\"mixed_use_buildings\":" << mixedUse;
		output << ",\"building_count\":" << buildings << ",\"registered_residents\":" << registered << ",\"roads\":" << roads << ",\"closed_roads\":" << closed << '}';
	}
	output << ",{\"id\":\"wilderness\",\"name\":\"City edge and bay\",\"area_kind\":\"wilderness\"}],\"entities\":[";
	bool first = true;
	for (const StoryNpc& npc : world.Npcs())
	{
		if (!first)
		{
			output << ',';
		}
		first = false;
		const std::vector<Character>& visuals = npc.m_Guard ? game.m_Enemies : game.m_Residents;
		std::string fallback = std::string(npc.m_Guard ? "Guard " : "Resident ") + std::to_string(npc.m_Id);
		const std::string& name = npc.m_VisualIndex >= 0 && size_t(npc.m_VisualIndex) < visuals.size() &&
			!visuals[size_t(npc.m_VisualIndex)].m_Name.empty() ? visuals[size_t(npc.m_VisualIndex)].m_Name : fallback;
		float health = Finite(npc.m_Health);
		if (health < 0)
		{
			health = 0;
		}
		bool active = health > 0 && !npc.m_Detained && !npc.m_Departed && npc.m_Alert != StoryAlert::Down;
		int village = world.VillageAt(npc.m_Position);
		output << "{\"id\":\"person-" << npc.m_Id << "\",\"village_id\":";
		JsonString(output, village >= 0 ? "village-" + std::to_string(village) : "wilderness", 128);
		output << ",\"name\":";
		JsonString(output, name, MaxNameCharacters);
		output << ",\"kind\":\"" << (npc.m_Guard ? "mob" : "npc") << "\",\"role\":\"" << RoleName(npc.m_Role);
		output << "\",\"faction\":\"" << FactionName(npc.m_Faction) << "\",\"task\":\"" << TaskName(npc.m_Task);
		output << "\",\"alert\":\"" << AlertName(npc.m_Alert) << "\",\"health\":" << health << ",\"max_health\":" << InitialHealth(npc);
		output << ",\"position\":{\"x\":" << Finite(npc.m_Position.x) << ",\"y\":" << Finite(npc.m_Position.y) << '}';
		output << ",\"destination\":{\"x\":" << Finite(npc.m_Destination.x) << ",\"y\":" << Finite(npc.m_Destination.y) << '}';
		output << ",\"active\":" << active << ",\"detained\":" << npc.m_Detained << ",\"departed\":" << npc.m_Departed;
		if (active && npc.m_FactionTarget >= 0)
		{
			const StoryNpc* target = world.Find(npc.m_FactionTarget);
			if (target && target != &npc && target->m_Health > 0 && !target->m_Detained && !target->m_Departed &&
				target->m_Alert != StoryAlert::Down && target->m_Alert != StoryAlert::Surrendered)
			{
				output << ",\"faction_target\":\"person-" << target->m_Id << '"';
			}
		}
		output << ",\"affinity\":" << npc.m_Affinity << ",\"trust\":" << npc.m_Trust;
		if (npc.m_Role != StoryRole::StreetThug)
		{
			output << ",\"home_village_id\":\"village-" << npc.m_HomeVillage << '"';
		}
		output << ",\"field_unit\":" << npc.m_FieldUnit;
		output << ",\"courier\":" << npc.m_Courier << ",\"generation\":" << npc.m_Generation;
		output << ",\"respawn_seconds\":" << Finite(npc.m_RespawnTime) << ",\"rumors\":" << npc.m_Rumors;
		output << ",\"duty\":\"" << StoryWorld::DutyName(npc) << '"';
		output << ",\"routine\":\"" << (npc.m_Regional ? StoryWorld::RoutineName(npc.m_Routine) : TaskName(npc.m_Task));
		output << "\",\"routine_wait_seconds\":" << Finite(npc.m_RoutineWait) << ",\"activity_arrived\":" << npc.m_RoutineArrived;
		output << ",\"home_position\":{\"x\":" << Finite(npc.m_Home.x) << ",\"y\":" << Finite(npc.m_Home.y) << '}';
		output << ",\"work_position\":{\"x\":" << Finite(npc.m_Visit.x) << ",\"y\":" << Finite(npc.m_Visit.y) << "}}";
		if (output.tellp() > std::streampos(MaxSnapshotBytes))
		{
			return std::string();
		}
	}
	output << "],\"relations\":{\"karma\":" << world.Karma() << ",\"organization\":" << world.Organization();
	output << ",\"residents\":" << world.Residents() << ",\"security\":" << world.Security() << ",\"police\":" << world.Police();
	output << ",\"smugglers\":" << world.PlayerRelation(StoryFaction::Smugglers);
	output << ",\"rangers\":" << world.PlayerRelation(StoryFaction::Rangers) << ",\"union\":" << world.PlayerRelation(StoryFaction::Union);
	output << "},\"faction_relations\":[";
	bool firstPair = true;
	for (int from = 1; from < StoryWorld::FactionCount; ++from)
	{
		for (int to = from + 1; to < StoryWorld::FactionCount; ++to)
		{
			if (!firstPair)
			{
				output << ',';
			}
			firstPair = false;
			output << "{\"from\":\"" << FactionName(StoryFaction(from)) << "\",\"to\":\"" << FactionName(StoryFaction(to));
			output << "\",\"value\":" << world.FactionRelation(StoryFaction(from), StoryFaction(to)) << '}';
		}
	}
	output << "],\"news\":[";
	const std::vector<std::string>& news = world.News();
	size_t begin = news.size() > MaxNewsItems ? news.size() - MaxNewsItems : 0;
	bool firstNews = true;
	for (size_t index = begin; index < news.size(); ++index)
	{
		if (news[index].empty())
		{
			continue;
		}
		if (!firstNews)
		{
			output << ',';
		}
		firstNews = false;
		JsonString(output, news[index], MaxNewsCharacters);
	}
	output << "]}";
	std::string result = output.str();
	return result.size() <= MaxSnapshotBytes ? result : std::string();
}

void WorldMonitor::Run()
{
	bool previousSuccess = false;
	bool hasResult = false;
	bool autoStart = Environment(L"SIMPLEGAME_MONITOR_AUTOSTART") != L"0";
	auto nextStart = std::chrono::steady_clock::time_point();
	for (;;)
	{
		std::string snapshot;
		{
			std::unique_lock<std::mutex> lock(m_Mutex);
			m_Ready.wait(lock, [this] { return m_StopRequested || !m_Pending.empty(); });
			if (m_StopRequested)
			{
				return;
			}
			snapshot.swap(m_Pending);
		}
		DWORD error = 0;
		DWORD status = 0;
		bool success = PostSnapshot(m_Port, snapshot, error, status);
		if (!success && autoStart && error == ERROR_WINHTTP_CANNOT_CONNECT && std::chrono::steady_clock::now() >= nextStart)
		{
			{
				std::lock_guard<std::mutex> lock(m_Mutex);
				if (m_StopRequested)
				{
					return;
				}
			}
			StartReceiver(m_Port);
			nextStart = std::chrono::steady_clock::now() + std::chrono::seconds(30);
		}
		// A response confirms the server is listening, including during a session conflict.
		if (status != 0 && m_OpenDashboardRequested.exchange(false))
		{
			std::wstring url = L"http://127.0.0.1:" + std::to_wstring(m_Port) + L"/";
			HRESULT apartment = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
			SHELLEXECUTEINFOW launch = {};
			launch.cbSize = sizeof(launch);
			launch.fMask = SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
			launch.lpVerb = L"open";
			launch.lpFile = url.c_str();
			launch.nShow = SW_SHOWNORMAL;
			if (!ShellExecuteExW(&launch))
			{
				std::fprintf(stderr, "[Monitor] Could not open dashboard (Windows error %lu).\n", GetLastError());
			}
			if (SUCCEEDED(apartment))
			{
				CoUninitialize();
			}
		}
		if (!hasResult || success != previousSuccess)
		{
			if (!success)
			{
				std::fprintf(stderr, "[Monitor] Receiver unavailable or rejected snapshot (HTTP %lu, Windows error %lu); will retry with latest state.\n", status, error);
			}
			previousSuccess = success;
			hasResult = true;
		}
	}
}
