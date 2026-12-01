#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>

class StoryGame;

// Start, Tick and Stop belong to the game thread. The worker owns only JSON,
// never a game object, and retains at most one pending snapshot.
class WorldMonitor
{
public:
	WorldMonitor() = default;
	~WorldMonitor();
	WorldMonitor(const WorldMonitor&) = delete;
	WorldMonitor& operator=(const WorldMonitor&) = delete;
	void Start();
	void RequestOpenDashboard();
	void Tick(const StoryGame& game);
	void Stop();

private:
	std::string BuildSnapshot(const StoryGame& game) const;
	void Run();
	std::thread m_Worker;
	std::mutex m_Mutex;
	std::condition_variable m_Ready;
	std::string m_Pending;
	bool m_StopRequested = false;
	bool m_Running = false;
	std::atomic<bool> m_OpenDashboardRequested{ false };
	bool m_SnapshotErrorLogged = false;
	unsigned short m_Port = 8765;
	std::string m_WorldId = "sinhang";
	std::string m_WorldName = "Sinhang";
	std::string m_SessionId;
	std::uint64_t m_Sequence = 0;
	std::chrono::steady_clock::time_point m_NextPublish;
};
