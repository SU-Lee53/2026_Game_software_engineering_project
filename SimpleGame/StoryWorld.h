#pragma once

#include "Actor.h"
#include <array>
#include <cstdint>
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
	WarehouseRunner,
	StreetThug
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
	Pursue,
	InspectNoise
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
	Smugglers,
	Rangers,
	Union,
	None // No membership or entry in the diplomatic tables.
};

enum class BagHolder
{
	PumpHouse,
	Mechanic,
	Hidden,
	Player,
	Security
};

enum class StoryRoutine
{
	Home,
	Work,
	Errand,
	Social,
	GuardPost,
	Patrol,
	Courier,
	Shelter
};

struct StoryBuilding
{
	Vec2 m_Position;
	Vec2 m_Size;
	float m_Height = 8;
	int m_Style = 0;
	std::string m_Name;
	std::string m_ResourceModel;
	float m_ArtScale = 0;
	float m_Yaw = 0;
	int m_ArtDistrict = -1;
};

struct StoryRumors
{
	static constexpr int DistrictCount = 5;
	std::uint32_t m_Rumors = 0;
	std::array<int, DistrictCount> m_Incidents = {};

	StoryRumors NewFor(const StoryRumors& recipient) const;
	void Learn(const StoryRumors& news);
};

struct StoryVillage : StoryRumors
{
	std::string m_Name;
	Vec2 m_Center;
	StoryFaction m_Ruler = StoryFaction::Security;
	bool m_PhoneEnabled = true;
	float m_LastViolenceTime = -60;
	int m_TravelReports = 0;
	int m_PhoneReports = 0;
	float m_Tension = 0;
	StoryFaction m_ConflictRival = StoryFaction::Residents;
	Vec2 m_ConflictCenter;
	float m_ConflictCooldown = 0;

	bool AtWar() const { return m_ConflictRival != StoryFaction::Residents && m_Tension >= 60; }
};

struct StoryRoute
{
	int m_From = 0;
	int m_To = 1;
	bool m_Blocked = false;
};

struct StoryNpc : StoryRumors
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
	int m_HomeVillage = 0;
	bool m_Regional = false;
	bool m_FieldUnit = false;
	bool m_Courier = false;
	int m_TravelRoute = -1;
	int m_TravelVillage = -1; // Final delivery district, including during a detour.
	float m_RespawnTime = 0;
	int m_Generation = 0;
	StoryRoutine m_Routine = StoryRoutine::Home;
	Vec2 m_Errand;
	Vec2 m_Social;
	Vec2 m_PatrolEnd;
	int m_DutySlot = 0;
	float m_RoutineWait = 0;
	bool m_RoutineArrived = false;
	float m_CombatGrace = 0;
	// Transient visual state; a loaded world can safely start with no call pose.
	float m_PhonePoseTime = 0;
	bool m_InScooterContact = false;
	float m_FactionContact = 0;
	int m_FactionTarget = -1;
};

struct ScooterImpact
{
	Vec2 m_Position;
	bool m_Downed;
};

enum class StorySupplyKind { PistolAmmo, Medkit };

struct StorySupply
{
	Vec2 m_Position;
	StorySupplyKind m_Kind;
};

struct CanThrow
{
	static constexpr float Duration = 0.55f;
	Vec2 m_From;
	Vec2 m_Landing;
	float m_TimeLeft = 0;
};

struct StoryShot
{
	int m_GuardIndex = -1;
	Vec2 m_From;
	Vec2 m_To;
	int m_TargetNpc = -1;
};

struct StoryObjective
{
	std::string m_Title;
	const char* m_Marker = nullptr;
	Vec2 m_Position = {};
};

struct StoryDialogueOption
{
	char m_Key = '1';
	std::string m_Label;
};

struct CargoEntry
{
	char m_Key;
	const char* m_Name;
	int m_Ledger;
	int m_Receipt;
};

using CargoManifest = std::array<CargoEntry, 3>;

namespace CityLayout { struct Prop; }

class StoryWorld
{
public:
	static constexpr int VillageCount = StoryRumors::DistrictCount;
	static constexpr int FactionCount = static_cast<int>(StoryFaction::None);
	static constexpr int StreetThugCount = VillageCount * 6;
	static constexpr int ResidentsPerDistrict = 44;
	static constexpr float MapWidth = 1400;
	static constexpr float MapHeight = 880;
	static constexpr int GameSecondsPerSecond = 10;
	static constexpr float WalkSpeed = 8.4f;
	static constexpr std::uint32_t RumorViolence = 1;
	static constexpr std::uint32_t RumorEvidence = 2;
	static constexpr std::uint32_t RumorSurveillance = 4;
	static constexpr std::uint32_t RumorAid = 8;
	static constexpr std::uint32_t RumorSearch = 16;
	static Vec2 VillageCenter(int index);
	static const char* VillageName(int index);
	static const std::vector<StoryBuilding>& VillageBuildings(int village);
	static Vec2 BuildingEntrance(int village, int building, int visitor = 0);
	static Vec2 CourierStop(int village, int courier);
	static Vec2 FieldCamp(int village);
	static Vec2 FieldPost(int village, int slot);
	static Vec2 GarrisonPost(int village, int slot);
	static bool OnRoad(Vec2 position);
	static const char* RoutineName(StoryRoutine routine);
	static const char* DutyName(const StoryNpc& npc);
	static const char* FactionLabel(StoryFaction faction);
	static Vec2 RelayPosition(int village);
	static Vec2 RoutePosition(int route);
	void PopulateRegion();
	void EnableFreeRoam(bool newGame);
	void PopulateStreetThugs();
	bool FreeRoam() const { return m_FreeRoam; }
	int Notoriety(StoryFaction faction) const;
	const std::array<StoryVillage, VillageCount>& Villages() const { return m_Villages; }
	const std::array<StoryRoute, 5>& Routes() const { return m_Routes; }
	bool RouteOpenForTravel(int route) const;
	int VillageAt(Vec2 position) const;
	Vec2 RestoredPlayerPosition(Vec2 position) const;
	int PlayerRelation(StoryFaction faction) const;
	int FactionRelation(StoryFaction first, StoryFaction second) const;
	void SetFactionRelation(StoryFaction first, StoryFaction second, int relation);
	void SetPlayerRelation(StoryFaction faction, int relation);
	void AddRumor(int village, std::uint32_t rumor);
	bool InteractNetwork(Vec2 position, std::string& message);
	std::string NetworkPrompt(Vec2 position, Vec2* site = nullptr) const;
	const char* VillageMood(int village) const;
	using BlockedQuery = std::function<bool(Vec2, float)>;
	using SightQuery = std::function<bool(Vec2, Vec2)>;
	StoryWorld();
	~StoryWorld();
	StoryWorld(const StoryWorld&) = delete;
	StoryWorld& operator=(const StoryWorld&) = delete;
	StoryWorld& operator=(StoryWorld&&) noexcept;

	void Reset(BlockedQuery blocked, SightQuery sight);
	void AddResident(int visualIndex, Vec2 position, StoryRole role);
	void AddGuard(int visualIndex, Vec2 position, StoryRole role);
	static const char* ResidentName(int visualIndex);
	void Tick(float dt, Vec2 playerPosition, bool playerArmed, float noise, bool cameraActive, bool playerPresent = true);
	static const std::array<Vec2, 14> CanSites;
	bool CanAtSite(size_t index) const { return index < CanSites.size() && (m_CollectedCans & (1u << index)) == 0; }
	bool CarryingCan() const { return m_CarryingCan; }
	const CanThrow& ThrownCan() const { return m_CanThrow; }
	int NearbyCan(Vec2 position) const;
	bool PickUpCan(Vec2 position);
	const std::vector<StorySupply>& DroppedSupplies() const { return m_DroppedSupplies; }
	bool CanCollectSupply(size_t index, Vec2 player) const;
	bool CollectSupply(size_t index, Vec2 player);
	bool CanLandAt(Vec2 from, Vec2 target, Vec2& landing) const;
	bool ThrowCan(Vec2 from, Vec2 target);
	void ReportRunningMovement(Vec2 from, Vec2 to);
	void HearGunshot(Vec2 position);
	void CameraChanged(bool destroyed);
	bool TakeBag(Vec2 playerPosition);
	void HitPerson(bool guard, int visualIndex, int damage, bool nonlethal, Vec2 attacker);
	void ResolveScooterContacts(Vec2 center, Vec2 forward, float speedFraction, std::vector<ScooterImpact>& impacts);
	bool SubdueGuard(int visualIndex);
	std::vector<StoryDialogueOption> Options(int npcId) const;
	std::string Greeting(int npcId) const;
	std::string Choose(int npcId, char option);
	std::vector<StoryDialogueOption> PhoneOptions() const;
	std::string Phone(char option);
	const StoryNpc* Find(int npcId) const;
	StoryNpc* FindByVisual(bool guard, int visualIndex);
	const StoryNpc* FindByVisual(bool guard, int visualIndex) const;
	const std::vector<StoryNpc>& Npcs() const { return m_Npcs; }
	const std::vector<StoryShot>& Shots() const { return m_Shots; }
	const std::vector<std::string>& News() const { return m_News; }
	std::vector<std::string> RecentPlayerNews(size_t limit, unsigned int newestCount = 24) const;
	unsigned int NewsSerial() const { return m_NewsSerial; }
	BagHolder Bag() const { return m_Bag; }
	Vec2 BagPosition() const { return m_BagPosition; }
	bool BagVisible() const { return !m_FreeRoam && (m_Bag == BagHolder::PumpHouse || m_Bag == BagHolder::Hidden); }
	bool PlayerKnowsBag() const { return m_BagLead != BagLead::Unknown; }
	Vec2 BagLeadPosition() const { return m_BagLeadPosition; }
	bool PlayerKnowsDriver() const { return m_PlayerKnowsDriver; }
	bool PlayerKnowsCamera() const { return m_PlayerKnowsCamera; }
	bool PlayerKnowsLedger() const { return m_PlayerKnowsLedger; }
	bool PlayerHasEvidence() const { return m_Bag == BagHolder::Player; }
	bool GunIssued() const { return m_GunIssued; }
	bool MedicineStarted() const { return m_MedicineStarted; }
	bool MedicineDelivered() const { return m_MedicineDelivered; }
	int MinutesOfDay() const;
	static const std::vector<const CityLayout::Prop*>& BusStops();
	bool AtBusStop(Vec2 position, Vec2* site = nullptr) const;
	int Karma() const { return m_Karma; }
	int Organization() const { return m_Organization; }
	int Residents() const { return m_Residents; }
	int Security() const { return m_Security; }
	int Police() const { return m_Police; }
	StoryObjective CurrentObjective() const;
	std::string Lead(bool brief = false) const;
	bool CanInspectCargoReceipt(Vec2 position) const;
	std::string InspectCargoReceipt(Vec2 position);
	std::string CargoJournal() const;
	const CargoManifest* CargoComparison() const;
	std::string EvidenceJournal() const;
	const char* ParcelJournalEntry() const;
	bool Save(std::ostream& output) const;
	bool Load(std::istream& input);

private:
	enum class CargoInquiry { NotStarted, HasCopy, ReadReceipt, Reported };
	enum class BagLead { Unknown, PumpHouse, VillageHall, Mechanic, Security, Dropped, Player };
	enum class ParcelStatus
	{
		Available,
		Carrying,
		Delivered
	};

	enum class LedgerReport
	{
		AwaitingSource,
		SourceConsented,
		Published
	};

	bool CanRequestLedgerInterview(const StoryNpc& npc) const;
	bool CanExchangeParcel(const StoryNpc& npc) const;
	struct Navigation;
	void RememberBagLead(BagLead lead, Vec2 position);
	void ObserveBagTransfer(BagLead lead, Vec2 position, Vec2 playerPosition);
	void Log(const std::string& message);
	void SetDestination(StoryNpc& npc, Vec2 destination, StoryTask task, bool cautious);
	void Move(StoryNpc& npc, float dt, bool cautious);
	void Schedule(StoryNpc& npc, Vec2 playerPosition);
	void GuardThink(StoryNpc& npc, float dt, Vec2 playerPosition, bool playerArmed, float noise, bool playerPresent);
	void CallSupport(StoryNpc& npc);
	void BeginSearch(StoryNpc& npc);
	bool AssignSideSearch(const StoryNpc& lead, StoryNpc& partner);
	bool CanAnswerSupport(const StoryNpc& caller, const StoryNpc& other) const;
	void ReactResident(StoryNpc& npc, Vec2 playerPosition, bool playerArmed);
	void InvestigateNoise(Vec2 position, float radius);
	void RemoteEvents();
	void ResetRegion();
	void ScheduleRegional(StoryNpc& npc);
	void AssignCrossingPost(StoryNpc& npc);
	void ConfigureRoutine(StoryNpc& npc, bool relocate);
	void BeginRoutine(StoryNpc& npc, Vec2 destination, StoryTask task, StoryRoutine routine, float dwell);
	void PlanPath(StoryNpc& npc, bool cautious);
	int CourierRoute(int current, int goal, int sequence) const;
	void ScheduleCourier(StoryNpc& npc);
	void TickRegion(float dt, Vec2 playerPosition, bool playerPresent);
	void RaiseNotoriety(StoryFaction faction, float amount);
	void ReportFactionFight(int district, StoryFaction rival, Vec2 position);
	void UpdateTerritoryConflict(Vec2 playerPosition);
	bool CanPursuePlayer(const StoryNpc& npc) const;
	void SpreadRumors();
	void ShareLocalNews(int village, const StoryRumors& news);
	void Respawn(StoryNpc& npc, Vec2 playerPosition);
	Vec2 SafePosition(Vec2 desired) const;
	void UpdateStreetThug(StoryNpc& npc, float dt, Vec2 playerPosition, bool playerPresent);
	StoryNpc* WitnessedStreetFight(const StoryNpc& guard, Vec2 playerPosition);
	void FactionCombat(StoryNpc& npc, float dt, StoryNpc* streetTarget);
	void ChangePlayerRelation(StoryFaction faction, int amount);
	bool AtDestination(const StoryNpc& npc, float radius = 2.8f) const;
	StoryNpc* FindMutable(int npcId);
	std::array<StoryVillage, VillageCount> m_Villages;
	std::array<StoryRoute, 5> m_Routes;
	std::array<std::array<int, FactionCount>, FactionCount> m_FactionRelations = {};
	std::array<int, FactionCount> m_PlayerRelations = {};
	bool m_FreeRoam = false;
	std::array<float, FactionCount> m_Notoriety = {};
	std::array<float, FactionCount> m_NotorietyQuietTime = {};
	std::array<bool, FactionCount> m_PlayerSighted = {};
	float m_RumorTimer = 0;
	float m_PhoneTimer = 0;
	int m_PlayerVillage = 0;
	int m_LoadedLayoutVersion = 11;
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
	BagLead m_BagLead = BagLead::Unknown;
	Vec2 m_BagLeadPosition;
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
	LedgerReport m_LedgerReport = LedgerReport::AwaitingSource;
	bool m_DebtorSafe = false;
	bool m_DebtorReportActive = false;
	bool m_DebtorCaptured = false;
	bool m_OrganizationAlerted = false;
	bool m_HarborLedgerCopied = false;
	CargoInquiry m_CargoInquiry = CargoInquiry::NotStarted;
	bool m_AuditStarted = false;
	bool m_AnnouncementDelayed = false;
	bool m_CameraDestroyed = false;
	bool m_CameraDisabled = false;
	bool m_SecurityLeadDelivered = false;
	bool m_GunIssued = false;
	unsigned int m_CollectedCans = 0;
	bool m_CarryingCan = false;
	CanThrow m_CanThrow;
	static constexpr size_t MaxDroppedSupplies = 128;
	std::vector<StorySupply> m_DroppedSupplies;
	float m_RunDistanceSinceStep = 0;
	ParcelStatus m_ParcelStatus = ParcelStatus::Available;
	bool m_MedicineStarted = false;
	bool m_MedicineDelivered = false;
};
