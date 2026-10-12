#pragma once

#include "Actor.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include <iosfwd>

enum class StoryRole
{
	Mechanic,
	Shopkeeper,
	Fisherman,
	Representative,
	Resident,
	Debtor,
	GateGuard,
	PumpGuard,
	TrailGuard,
	SecurityChief,
	RovingGuard,
	GangCollector,
	GangLookout,
	WarehouseEnforcer,
	WarehouseRunner
};

enum class StoryTask
{
	Work,
	Visit,
	Patrol,
	HideBag,
	RecoverBag,
	Search,
	Flee,
	Return,
	Support,
	Retreat,
	Pursue
};

enum class StoryAlert
{
	Routine,
	Suspicious,
	Hostile,
	Searching,
	Surrendered,
	Down,
	CallingSupport,
	Retreating
};

enum class StoryFaction
{
	Residents,
	Security,
	Organization,
	Smugglers
};

enum class BagHolder
{
	PumpHouse,
	Mechanic,
	Hidden,
	Player,
	Security
};

struct StoryNpc
{
	int m_Id = 0;
	int m_VisualIndex = -1;
	bool m_Guard = false;
	StoryRole m_Role = StoryRole::Resident;
	StoryFaction m_Faction = StoryFaction::Residents;
	StoryTask m_Task = StoryTask::Work;
	StoryAlert m_Alert = StoryAlert::Routine;
	Vec2 m_Position;
	Vec2 m_Home;
	Vec2 m_Visit;
	Vec2 m_Destination;
	Vec2 m_LastKnownPlayer;
	std::vector<Vec2> m_Path;
	size_t m_PathIndex = 0;
	float m_Health = 100;
	float m_Cooldown = 0;
	float m_SearchTime = 0;
	float m_SuspicionTime = 0;
	float m_TravelTime = 0;
	float m_PathRetry = 0;
	float m_SupportCooldown = 0;
	int m_Affinity = 0;
	int m_Trust = 0;
	int m_Caution = 50;
	int m_Courage = 50;
	int m_Loyalty = 50;
	int m_ShiftStart = 8 * 60;
	int m_ShiftEnd = 18 * 60;
	int m_PatrolStep = 0;
	bool m_KnowsBag = false;
	bool m_Reported = false;
	bool m_Detained = false;
	bool m_Departed = false;
	bool m_Nonlethal = false;
	bool m_SupportRequested = false;
};

struct StoryShot
{
	int m_GuardIndex = -1;
	Vec2 m_From;
	Vec2 m_To;
};

struct StoryDialogueOption
{
	char m_Key = '1';
	std::string m_Label;
};

class StoryWorld
{
public:
	using BlockedQuery = std::function<bool(Vec2, float)>;
	using SightQuery = std::function<bool(Vec2, Vec2)>;
	StoryWorld();
	~StoryWorld();
	StoryWorld(const StoryWorld&) = delete;
	StoryWorld& operator=(const StoryWorld&) = delete;

	void Reset(BlockedQuery blocked, SightQuery sight);
	void AddResident(int visualIndex, Vec2 position, StoryRole role);
	void AddGuard(int visualIndex, Vec2 position, StoryRole role);
	static const char* ResidentName(int visualIndex);
	void Tick(float dt, Vec2 playerPosition, bool playerArmed, float noise, bool cameraActive);
	void HearGunshot(Vec2 position);
	void CameraChanged(bool destroyed);
	bool TakeBag(Vec2 playerPosition);
	void HitPerson(bool guard, int visualIndex, int damage, bool nonlethal, Vec2 attacker);
	bool SubdueGuard(int visualIndex);
	std::vector<StoryDialogueOption> Options(int npcId) const;
	std::string Greeting(int npcId) const;
	std::string Choose(int npcId, char option);
	std::vector<StoryDialogueOption> PhoneOptions() const;
	std::string Phone(char option);
	const StoryNpc* Find(int npcId) const;
	StoryNpc* FindByVisual(bool guard, int visualIndex);
	const std::vector<StoryNpc>& Npcs() const { return m_Npcs; }
	const std::vector<StoryShot>& Shots() const { return m_Shots; }
	const std::vector<std::string>& News() const { return m_News; }
	unsigned int NewsSerial() const { return m_NewsSerial; }
	BagHolder Bag() const { return m_Bag; }
	Vec2 BagPosition() const { return m_BagPosition; }
	bool BagVisible() const { return m_Bag == BagHolder::PumpHouse || m_Bag == BagHolder::Hidden; }
	bool PlayerKnowsBag() const { return m_PlayerKnowsBag; }
	bool PlayerKnowsMove() const { return m_PlayerKnowsMove; }
	bool PlayerKnowsDriver() const { return m_PlayerKnowsDriver; }
	bool PlayerKnowsCamera() const { return m_PlayerKnowsCamera; }
	bool PlayerKnowsLedger() const { return m_PlayerKnowsLedger; }
	bool PlayerHasEvidence() const { return m_Bag == BagHolder::Player; }
	bool GunIssued() const { return m_GunIssued; }
	bool MedicineStarted() const { return m_MedicineStarted; }
	bool MedicineDelivered() const { return m_MedicineDelivered; }
	int MinutesOfDay() const;
	int Karma() const { return m_Karma; }
	int Organization() const { return m_Organization; }
	int Residents() const { return m_Residents; }
	int Security() const { return m_Security; }
	int Police() const { return m_Police; }
	std::string Lead() const;
	bool Save(std::ostream& output) const;
	bool Load(std::istream& input);

private:
	struct Navigation;
	void Log(const std::string& message);
	void SetDestination(StoryNpc& npc, Vec2 destination, StoryTask task, bool cautious);
	void Move(StoryNpc& npc, float dt, bool cautious);
	void Schedule(StoryNpc& npc, Vec2 playerPosition);
	void GuardThink(StoryNpc& npc, float dt, Vec2 playerPosition, bool playerArmed, float noise);
	void CallSupport(StoryNpc& npc);
	void ReactResident(StoryNpc& npc, Vec2 playerPosition, bool playerArmed);
	void RemoteEvents();
	bool AtDestination(const StoryNpc& npc, float radius = 2.8f) const;
	StoryNpc* FindMutable(int npcId);
	BlockedQuery m_Blocked;
	SightQuery m_Sight;
	std::unique_ptr<Navigation> m_Navigation;
	std::vector<StoryNpc> m_Npcs;
	std::vector<StoryShot> m_Shots;
	std::vector<std::string> m_News;
	unsigned int m_NewsSerial = 0;
	BagHolder m_Bag = BagHolder::PumpHouse;
	Vec2 m_BagPosition = Vec2(290, 222);
	float m_GameSeconds = 8 * 60 * 60;
	float m_RealSeconds = 0;
	int m_Karma = -10;
	int m_Organization = 20;
	int m_Residents = 0;
	int m_Security = -10;
	int m_Police = -35;
	bool m_PlayerKnowsBag = false;
	bool m_PlayerKnowsMove = false;
	bool m_PlayerKnowsDriver = false;
	bool m_PlayerKnowsCamera = false;
	bool m_PlayerKnowsLedger = false;
	bool m_MechanicWarned = false;
	bool m_SecurityKnowsBag = false;
	bool m_SecurityKnowsMove = false;
	bool m_SecurityFoundEmpty = false;
	bool m_ReporterContact = false;
	bool m_OrganizationHasCopy = false;
	bool m_PoliceHasCopy = false;
	bool m_ReporterHasCopy = false;
	bool m_DebtorSafe = false;
	bool m_DebtorReportActive = false;
	bool m_DebtorCaptured = false;
	bool m_OrganizationAlerted = false;
	bool m_HarborLedgerCopied = false;
	bool m_AuditStarted = false;
	bool m_AnnouncementDelayed = false;
	bool m_CameraDestroyed = false;
	bool m_CameraDisabled = false;
	bool m_SecurityLeadDelivered = false;
	bool m_GunIssued = false;
	bool m_MedicineStarted = false;
	bool m_MedicineDelivered = false;
};
