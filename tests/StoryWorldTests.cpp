#include "../SimpleGame/StoryWorld.h"
#include "../SimpleGame/WorldAssets.h"
#include "../SimpleGame/StoryGame.h"
#define NOMINMAX
#include <windows.h>
#include <cassert>
#include <cmath>
#include <fstream>
#include <sstream>
#include <set>

namespace
{
	bool Walkable(Vec2 point, float radius)
	{
		return point.x < 3 + radius || point.x > 357 - radius ||
			point.y < 3 + radius || point.y > 277 - radius;
	}

	StoryWorld::SightQuery Sight()
	{
		return [](Vec2, Vec2) { return true; };
	}

	// World version 15 appends the evidence lead, cargo stage and parcel row.
	std::string LegacyGameplaySave(const std::string& saved)
	{
		const size_t parcel = saved.rfind('\n', saved.size() - 2) + 1;
		const size_t cargo = saved.rfind('\n', parcel - 2) + 1;
		const size_t lead = saved.rfind('\n', cargo - 2) + 1;
		return saved.substr(0, lead) + saved.substr(parcel);
	}

	void RunningFootstepsDrawOneNearbyGuardWithoutSight()
	{
		StoryWorld world;
		world.Reset(Walkable, [](Vec2, Vec2) { return false; });
		world.AddGuard(1, Vec2(105, 80), StoryRole::PumpGuard);
		world.AddGuard(2, Vec2(109, 80), StoryRole::TrailGuard);
		const StoryNpc* nearGuard = world.FindByVisual(true, 1);
		const StoryNpc* otherGuard = world.FindByVisual(true, 2);

		world.ReportRunningMovement(Vec2(99, 80), Vec2(99, 80));
		world.ReportRunningMovement(Vec2(99, 80), Vec2(101, 80));
		assert(nearGuard->m_Task != StoryTask::InspectNoise);
		world.ReportRunningMovement(Vec2(101, 80), Vec2(104, 80));
		assert(nearGuard->m_Task == StoryTask::InspectNoise);
		assert(nearGuard->m_Destination.x == 103 && nearGuard->m_Destination.y == 80);
		world.ReportRunningMovement(Vec2(104, 80), Vec2(108, 80));
		world.Tick(0.1f, Vec2(108, 80), false, 0, false);
		assert(nearGuard->m_Alert == StoryAlert::Routine && nearGuard->m_Destination.x == 103);
		assert(otherGuard->m_Task != StoryTask::InspectNoise);

		world.Reset(Walkable, Sight());
		world.AddGuard(1, Vec2(116, 80), StoryRole::PumpGuard);
		world.ReportRunningMovement(Vec2(100, 80), Vec2(104, 80));
		assert(world.FindByVisual(true, 1)->m_Task != StoryTask::InspectNoise);
	}

	void CanPreviewMatchesThrowAndPreservesInventory()
	{
		StoryWorld world;
		const Vec2 site = StoryWorld::CanSites.front();
		bool clear = true;
		world.Reset(Walkable, [&clear](Vec2, Vec2) { return clear; });
		assert(world.PickUpCan(site));
		const Vec2 distant(site.x + 50, site.y);
		Vec2 landing;
		clear = false;
		assert(!world.CanLandAt(site, distant, landing));
		assert(landing.x == site.x + 22 && landing.y == site.y);
		assert(!world.ThrowCan(site, distant));
		assert(world.CarryingCan());
		clear = true;
		assert(world.CanLandAt(site, distant, landing));
		assert(world.CarryingCan() && world.ThrownCan().m_TimeLeft == 0);
		assert(world.ThrowCan(site, distant));
		assert(world.ThrownCan().m_Landing.x == landing.x && world.ThrownCan().m_Landing.y == landing.y);
		assert(!world.ThrowCan(site, distant));
	}

	void ThrownCanDrawsOneGuardToItsLanding()
	{
		StoryWorld world;
		world.Reset(Walkable, Sight());
		Vec2 site = StoryWorld::CanSites.front();
		assert(world.PickUpCan(site));
		assert(!world.CanAtSite(0));
		assert(!world.PickUpCan(StoryWorld::CanSites[1]));
		assert(!world.ThrowCan(site, site));
		assert(world.CarryingCan());
		std::stringstream inventory;
		assert(world.Save(inventory));
		world.Reset(Walkable, Sight());
		assert(world.Load(inventory));
		assert(world.CarryingCan() && !world.CanAtSite(0));

		Vec2 landing(site.x + 10, site.y);
		world.AddGuard(1, Vec2(landing.x + 5, landing.y), StoryRole::PumpGuard);
		world.AddGuard(2, Vec2(landing.x + 13, landing.y), StoryRole::TrailGuard);
		world.AddGuard(4, landing, StoryRole::RovingGuard);
		world.FindByVisual(true, 4)->m_Alert = StoryAlert::Hostile;

		assert(world.ThrowCan(site, landing));
		assert(!world.CarryingCan());
		std::stringstream saved;
		assert(world.Save(saved));
		StoryWorld restored;
		restored.Reset(Walkable, Sight());
		assert(restored.Load(saved));
		assert(!restored.PickUpCan(site));
		// The closest guard was already hostile when the can landed.
		Vec2 player(10, 10);
		restored.Tick(CanThrow::Duration, player, false, 0, false);
		const StoryNpc* listener = restored.FindByVisual(true, 1);
		assert(listener->m_Task == StoryTask::InspectNoise);
		assert(listener->m_Destination.x == landing.x && listener->m_Destination.y == landing.y);
		assert(listener->m_Position.x < landing.x + 5);
		assert(restored.FindByVisual(true, 2)->m_Task != StoryTask::InspectNoise);
		assert(restored.FindByVisual(true, 4)->m_Task != StoryTask::InspectNoise);
		for (int i = 0; i < 4; ++i)
		{
			restored.Tick(0.5f, Vec2(10, 10), false, 0, false);
		}
		assert(std::abs(listener->m_Position.x - landing.x) < 0.4f);
		for (int i = 0; i < 10; ++i)
		{
			restored.Tick(0.5f, Vec2(10, 10), false, 0, false);
		}
		assert(listener->m_Task != StoryTask::InspectNoise);
		assert(restored.PickUpCan(StoryWorld::CanSites[1]));

		// Version 12 stored only the parcel status on the final line.
		std::string legacy = LegacyGameplaySave(saved.str());
		size_t lastLine = legacy.rfind('\n', legacy.size() - 2) + 1;
		legacy.erase(legacy.find(' ', lastLine));
		legacy.replace(0, legacy.find('\n'), "STORYWORLD 12");
		std::stringstream oldSave(legacy + '\n');
		assert(restored.Load(oldSave));
		assert(!restored.CarryingCan() && restored.ThrownCan().m_TimeLeft == 0);
		assert(restored.PickUpCan(site));
	}

	void LedgerFollowUpRequiresConsentAndPublishesOnce()
	{
		StoryWorld world;
		world.Reset(Walkable, Sight());
		world.AddResident(3, Vec2(180, 88), StoryRole::Representative);
		world.AddResident(6, Vec2(214, 124), StoryRole::Resident);
		const int witness = world.FindByVisual(false, 6)->m_Id;
		auto canRequestInterview = [&]()
		{
			for (const StoryDialogueOption& option : world.Options(witness))
			{
				if (option.m_Key == '8')
				{
					return true;
				}
			}
			return false;
		};

		assert(world.TakeBag(world.BagPosition()));
		world.Choose(world.FindByVisual(false, 3)->m_Id, '3');
		world.Phone('3');
		assert(!canRequestInterview());
		world.Choose(witness, '3');
		assert(canRequestInterview());

		std::stringstream saved;
		assert(world.Save(saved));
		std::string legacy = LegacyGameplaySave(saved.str());
		legacy.erase(legacy.rfind(' '));
		legacy.replace(0, legacy.find('\n'), "STORYWORLD 13");
		std::stringstream oldSave(legacy + '\n');
		assert(world.Load(oldSave));
		assert(canRequestInterview());

		world.Choose(witness, '8');
		assert(!canRequestInterview());
		assert(world.CurrentObjective().m_Title.find("윤서진 기자에게 임하늘 연결") != std::string::npos);
		std::stringstream consent;
		assert(world.Save(consent));
		world.Reset(Walkable, Sight());
		assert(world.Load(consent));
		std::string message;
		assert(world.InteractNetwork(world.RelayPosition(0), message));
		unsigned int serial = world.NewsSerial();
		world.Phone('3');
		assert(world.NewsSerial() == serial);
		assert(world.CurrentObjective().m_Title.find("통신 복구") != std::string::npos);
		assert(world.InteractNetwork(world.RelayPosition(0), message));
		serial = world.NewsSerial();
		world.Phone('3');
		assert(world.NewsSerial() == serial + 1);
		assert(world.News().back().find("Ironworks deliveries") != std::string::npos);

		std::stringstream published;
		assert(world.Save(published));
		world.Reset(Walkable, Sight());
		assert(world.Load(published));
		assert(world.EvidenceJournal().find("후속 보도") != std::string::npos);
		assert(!canRequestInterview());
		world.Phone('3');
		assert(world.NewsSerial() == serial + 1);
	}

	void BagTakenBeforeSecuritySearch()
	{
		StoryWorld world;
		world.Reset(Walkable, Sight());
		world.AddGuard(3, Vec2(334, 190), StoryRole::SecurityChief);
		assert(world.TakeBag(Vec2(290, 222)));
		for (int step = 0; step < 150; ++step)
		{
			world.Tick(1, Vec2(196, 30), false, 0, true);
		}
		assert(world.Bag() == BagHolder::Player);
		assert(world.MinutesOfDay() >= 8 * 60 + 18);
	}

	void EvidenceDeliveryAdvancesTheObjectiveAfterCombat()
	{
		StoryWorld world;
		world.Reset(Walkable, Sight());
		const Vec2 pump = world.BagPosition();
		world.AddResident(0, Vec2(202, 54), StoryRole::Mechanic);
		world.AddResident(6, Vec2(188, 92), StoryRole::Resident);
		world.AddGuard(1, pump, StoryRole::PumpGuard);
		world.Choose(1, '1');
		world.HitPerson(true, 1, 100, false, pump);
		assert(world.TakeBag(pump));
		assert(world.CurrentObjective().m_Title.find("C 연락처") != std::string::npos);
		assert(!world.CurrentObjective().m_Marker);

		std::string reply;
		assert(world.InteractNetwork(world.RelayPosition(0), reply));
		world.Phone('2');
		assert(world.CurrentObjective().m_Title.find("통신 복구") != std::string::npos);
		assert(world.InteractNetwork(world.RelayPosition(0), reply));
		world.Phone('2');
		assert(world.PlayerHasEvidence());
		assert(world.CurrentObjective().m_Title.find("임하늘") != std::string::npos);
		std::stringstream saved;
		assert(world.Save(saved));
		StoryWorld restored;
		restored.Reset(Walkable, Sight());
		assert(restored.Load(saved));
		assert(restored.CurrentObjective().m_Title == world.CurrentObjective().m_Title);
		assert(restored.EvidenceJournal().find("경찰 감찰팀에 사본 전달") != std::string::npos);
	}

	void SaveFailureAndDamagedLoadPreserveProgress()
	{
		char directory[MAX_PATH] = {};
		char path[MAX_PATH] = {};
		assert(GetTempPathA(MAX_PATH, directory));
		assert(GetTempFileNameA(directory, "sgt", 0, path));
		StoryGame game;
		game.Update(0.05f, GameInput());
		game.m_Player.m_Health = 81;
		game.m_Player.m_Position = Vec2(3.8f, 80);
		assert(game.SaveGame(path));

		game.m_Player.m_Health = 39;
		HANDLE locked = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
		assert(locked != INVALID_HANDLE_VALUE);
		assert(!game.SaveGame(path));
		CloseHandle(locked);
		assert(game.LoadGame(path));
		assert(game.m_Player.m_Health == 81);

		game.Press('c');
		assert(game.m_Choice);
		game.Press('4');
		assert(!game.ModalOpen());
		game.Press(27);
		game.m_Player.m_Health = 37;
		const unsigned int generation = game.m_WorldVersion;
		std::ostringstream before;
		assert(game.World().Save(before));
		// Remove the last row so the header and NPC records are still readable.
		std::ifstream input(path, std::ios::binary);
		std::ostringstream original;
		original << input.rdbuf();
		input.close();
		std::string truncated = original.str();
		truncated.erase(truncated.rfind('\n', truncated.size() - 2) + 1);
		std::ofstream damaged(path, std::ios::binary | std::ios::trunc);
		damaged << truncated;
		damaged.close();
		assert(!game.LoadGame(path));
		std::ostringstream after;
		assert(game.World().Save(after));
		assert(after.str() == before.str());
		assert(game.m_WorldVersion == generation && game.m_Paused && game.m_Player.m_Health == 37);
		for (int version : { 5, 6, 7 })
		{
			std::string legacy = original.str();
			const size_t worldStart = legacy.find("STORYWORLD ");
			const size_t scooterRow = legacy.rfind('\n', worldStart - 2) + 1;
			legacy.erase(scooterRow, worldStart - scooterRow);
			if (version == 6) legacy.insert(legacy.find("STORYWORLD "), "2 3.5 12.5\n");
			legacy.replace(0, legacy.find('\n'), "STORYGAME " + std::to_string(version));
			std::ofstream oldFile(path, std::ios::binary | std::ios::trunc);
			oldFile << legacy;
			oldFile.close();
			assert(game.LoadGame(path));
			assert(game.m_Player.m_Health == 81);
		}
		assert(DeleteFileA(path));
	}

	void FreeRoamGrantsMissingWeaponsWithoutRefillingOwnedSlots()
	{
		struct Session : StoryGame
		{
			void SimulatePartialInventory()
			{
				m_Weapons[static_cast<int>(Weapon::Smg)] = {};
				m_Weapons[static_cast<int>(Weapon::Pistol)] = { true, 0, 0 };
			}
		};
		Session game;
		for (int i = 0; i < WeaponCount; ++i)
		{
			assert(game.AmmoFor(static_cast<Weapon>(i)).m_Owned);
		}
		game.SimulatePartialInventory();
		char directory[MAX_PATH] = {};
		char path[MAX_PATH] = {};
		assert(GetTempPathA(MAX_PATH, directory));
		assert(GetTempFileNameA(directory, "sgw", 0, path));
		assert(game.SaveGame(path));
		assert(game.LoadGame(path));
		assert(game.AmmoFor(Weapon::Smg).m_Owned);
		const WeaponAmmo& pistol = game.AmmoFor(Weapon::Pistol);
		assert(pistol.m_Owned && pistol.m_Loaded == 0 && pistol.m_Reserve == 0);
		assert(DeleteFileA(path));
	}

	void ScooterAcceleratesBrakesParksAndRestores()
	{
		StoryGame game;
		assert(game.NearScooter());
		game.Press('v');
		assert(game.Scooter().m_Ridden);
		GameInput east;
		east.m_Keys['w'] = east.m_Keys['d'] = true;
		for (int i = 0; i < 6; ++i) game.Update(0.05f, east);
		const float speed = game.Scooter().m_Speed;
		assert(speed > 0 && game.Scooter().m_WheelAngle > 0);
		GameInput brake;
		brake.m_Keys[' '] = true;
		game.Update(0.05f, brake);
		assert(game.Scooter().m_Speed < speed);
		char directory[MAX_PATH] = {};
		char path[MAX_PATH] = {};
		assert(GetTempPathA(MAX_PATH, directory));
		assert(GetTempFileNameA(directory, "sgs", 0, path));
		assert(game.SaveGame(path));
		StoryGame restored;
		assert(restored.LoadGame(path));
		assert(restored.Scooter().m_Ridden && restored.Scooter().m_Speed == 0);
		assert(restored.m_Player.m_Position.x == game.Scooter().m_Position.x);
		game.Press('v');
		for (int i = 0; i < 8 && game.Scooter().m_Ridden; ++i) game.Update(0.05f, east);
		assert(!game.Scooter().m_Ridden && game.NearScooter());
		const Vec2 parked = game.Scooter().m_Position;
		game.m_Player.m_Position.x += 12;
		game.Press('v');
		assert(!game.Scooter().m_Ridden);
		assert(game.SaveGame(path) && restored.LoadGame(path));
		assert(!restored.Scooter().m_Ridden && restored.Scooter().m_Position.x == parked.x);
		assert(restored.Scooter().m_Position.y == parked.y);
		assert(DeleteFileA(path));
	}

	void ScooterContactsUseSpeedAndRequireSeparation()
	{
		StoryWorld world;
		world.Reset(Walkable, Sight());
		const Vec2 east(1, 0);
		std::vector<ScooterImpact> hits;
		world.AddResident(3, Vec2(31, 30), StoryRole::Representative);
		world.AddGuard(1, Vec2(31, 38), StoryRole::PumpGuard);
		const StoryNpc* resident = world.FindByVisual(false, 3);
		const StoryNpc* guard = world.FindByVisual(true, 1);
		const int relation = world.PlayerRelation(resident->m_Faction);

		world.ResolveScooterContacts(Vec2(30, 30), east, 0, hits);
		assert(hits.empty() && resident->m_Position.y == 30);
		world.ResolveScooterContacts(Vec2(30, 30), east, 0.1f, hits);
		assert(hits.empty() && resident->m_Position.y != 30 && resident->m_Health == 100);
		assert(world.PlayerRelation(resident->m_Faction) == relation);
		world.ResolveScooterContacts(resident->m_Position, east, 1, hits);
		assert(hits.empty() && resident->m_Health == 100);

		world.ResolveScooterContacts(Vec2(20, 30), east, 0.6f, hits);
		world.ResolveScooterContacts(resident->m_Position, east, 0.6f, hits);
		assert(hits.size() == 1 && !hits[0].m_Downed);
		const float health = resident->m_Health;
		assert(health < 100 && health > 0 && world.PlayerRelation(resident->m_Faction) < relation);
		world.ResolveScooterContacts(resident->m_Position, east, 1, hits);
		assert(hits.empty() && resident->m_Health == health);

		world.ResolveScooterContacts(Vec2(30, 38), east, 1, hits);
		assert(hits.size() == 1 && hits[0].m_Downed && guard->m_Health == 0);
		world.ResolveScooterContacts(guard->m_Position, east, 1, hits);
		assert(hits.empty());
		world.ResolveScooterContacts(resident->m_Position, east, 1, hits);
		assert(hits.size() == 1 && hits[0].m_Downed && resident->m_Health == 0);
	}

	void ScooterContactsRespectWallsAndGlancingDistance()
	{
		StoryWorld world;
		bool visible = false;
		world.Reset([](Vec2 point, float) { return point.y > 40.1f; },
			[&visible](Vec2, Vec2) { return visible; });
		world.AddGuard(1, Vec2(41, 40), StoryRole::PumpGuard);
		world.AddGuard(2, Vec2(41, 44), StoryRole::TrailGuard);
		const StoryNpc* target = world.FindByVisual(true, 1);
		std::vector<ScooterImpact> hits;
		world.ResolveScooterContacts(Vec2(40, 39.4f), Vec2(1, 0), 0.5f, hits);
		assert(hits.empty() && target->m_Health == 75);
		visible = true;
		world.ResolveScooterContacts(Vec2(40, 39.4f), Vec2(1, 0), 0.5f, hits);
		assert(hits.size() == 1 && target->m_Health < 75 && target->m_Position.y <= 40.1f);
		assert(world.FindByVisual(true, 2)->m_Health == 75);
	}

	void DodgeCanChainOnceAndTurn()
	{
		StoryGame game;
		GameInput east;
		east.m_Keys['w'] = east.m_Keys['d'] = true;
		game.Press(' ', east);
		assert(!game.CanChainDash());
		for (int step = 0; step < 5; ++step)
		{
			game.Update(0.05f, east);
		}
		assert(game.CanChainDash());
		Vec2 corner = game.m_Player.m_Position;
		GameInput south;
		south.m_Keys['s'] = south.m_Keys['d'] = true;
		game.Press(' ', south);
		assert(!game.CanChainDash() && game.m_Dodge == 0);
		game.Press(' ', east);
		game.Update(0.05f, east);
		assert(std::abs(game.m_Player.m_Position.x - corner.x) < 0.01f);
		assert(game.m_Player.m_Position.y < corner.y - 1.5f);
	}

	void SecurityCanRecoverUnclaimedBag()
	{
		StoryWorld world;
		world.Reset(Walkable, Sight());
		world.AddGuard(3, Vec2(334, 190), StoryRole::SecurityChief);
		for (int step = 0; step < 160; ++step)
		{
			world.Tick(1, Vec2(196, 30), false, 0, true);
		}
		assert(world.Bag() == BagHolder::Security);
		assert(!world.PlayerKnowsBag());
		world.Choose(103, '3');
		assert(world.PlayerKnowsBag() && world.Lead().find("경비대 보관") != std::string::npos);
		assert(world.CurrentObjective().m_Title.find("보관 기록 요청") != std::string::npos);
		world.Phone('2');
		assert(world.CurrentObjective().m_Title.find("경비대장") != std::string::npos);
		world.Choose(103, '3');
		assert(world.PlayerHasEvidence());
		world.Choose(103, '3');
		assert(world.Bag() == BagHolder::Security && world.Lead().find("경비대 보관") != std::string::npos);
	}

	void BagLeadStaysAtPumpHouseUntilConfirmed()
	{
		const Vec2 pump(290, 222);
		const Vec2 hall(176, 95);
		const Vec2 distantPlayer(196, 30);
		StoryWorld world;
		world.Reset(Walkable, [](Vec2, Vec2) { return false; });
		world.AddResident(0, pump, StoryRole::Mechanic);
		world.Choose(1, '1');
		const std::string firstLead = world.Lead();
		world.Choose(1, '2');
		world.Tick(0.1f, pump, false, 0, false);
		assert(world.Bag() == BagHolder::Mechanic);
		// The player was nearby at pickup, but had no line of sight.
		assert(world.Lead() == firstLead);
		world.FindByVisual(false, 0)->m_Position = hall;
		world.Tick(0.1f, distantPlayer, false, 0, false);
		assert(world.Bag() == BagHolder::Hidden);
		assert(world.Lead() == firstLead);
		assert(world.BagLeadPosition().x == pump.x && world.BagLeadPosition().y == pump.y);
		assert(world.RecentPlayerNews(1, 1).empty());
		for (const auto& line : world.RecentPlayerNews(24))
		{
			assert(line.find("The mechanic collected") == std::string::npos);
			assert(line.find("The mechanic hid") == std::string::npos);
		}

		std::stringstream save;
		assert(world.Save(save));
		StoryWorld restored;
		restored.Reset(Walkable, Sight());
		assert(restored.Load(save));
		assert(restored.BagLeadPosition().x == pump.x && restored.Lead() == firstLead);
		restored.Choose(1, '1');
		assert(restored.Lead() != firstLead);
		assert(restored.BagLeadPosition().x == hall.x && restored.BagLeadPosition().y == hall.y);
		const auto news = restored.RecentPlayerNews(1);
		assert(news.size() == 1 && news.front().find(restored.Lead()) != std::string::npos);
	}

	void WitnessedBagPickupRecordsThePlace()
	{
		const Vec2 pump(290, 222);
		StoryWorld world;
		world.Reset(Walkable, Sight());
		world.AddResident(0, pump, StoryRole::Mechanic);
		world.Choose(1, '2');
		world.Tick(0.1f, pump, false, 0, false);
		assert(world.PlayerKnowsBag());
		assert(world.Lead().find("정비공이 들고") != std::string::npos);
		const Vec2 lastSeen = world.BagLeadPosition();
		world.FindByVisual(false, 0)->m_Position = Vec2(176, 95);
		world.Tick(0.1f, Vec2(196, 30), false, 0, false);
		assert(world.Bag() == BagHolder::Hidden);
		assert(world.BagLeadPosition().x == lastSeen.x && world.BagLeadPosition().y == lastSeen.y);
		world.Tick(0.1f, world.BagPosition(), false, 0, false);
		assert(world.Lead().find("마을회관") != std::string::npos);
	}

	void ReportedDriverCanBeCaught()
	{
		StoryWorld world;
		world.Reset(Walkable, Sight());
		world.AddResident(24, Vec2(79, 80), StoryRole::Debtor);
		world.AddGuard(5, Vec2(80, 84), StoryRole::GangCollector);
		assert(world.Find(25));
		world.Choose(25, '3');
		for (int step = 0; step < 22; ++step)
		{
			world.Tick(1, Vec2(196, 30), false, 0, true);
		}
		const StoryNpc* driver = world.Find(25);
		assert(driver && driver->m_Detained && driver->m_Departed);
	}

	void DriverIsNotCapturedWithoutACollector()
	{
		StoryWorld world;
		world.Reset(Walkable, Sight());
		world.AddResident(24, Vec2(79, 80), StoryRole::Debtor);
		world.Choose(25, '3');
		for (int step = 0; step < 8; ++step)
		{
			world.Tick(1, Vec2(196, 30), false, 0, true);
		}
		const StoryNpc* driver = world.Find(25);
		assert(driver && !driver->m_Detained);
	}

	void CombatantCanCallNearbyFactionSupport()
	{
		StoryWorld world;
		world.Reset(Walkable, Sight());
		world.AddGuard(0, Vec2(260, 200), StoryRole::GateGuard);
		world.AddGuard(4, Vec2(220, 200), StoryRole::RovingGuard);
		world.AddGuard(6, Vec2(235, 200), StoryRole::GangLookout);
		world.HitPerson(true, 0, 10, false, Vec2(260, 202));
		for (int step = 0; step < 4; ++step)
		{
			world.Tick(1, Vec2(260, 202), false, 0, true);
		}
		const StoryNpc* responder = world.Find(104);
		assert(responder && responder->m_Task == StoryTask::Support);
		assert(responder->m_Alert == StoryAlert::Searching || responder->m_Alert == StoryAlert::Hostile);
		assert(world.Find(106) && world.Find(106)->m_Task != StoryTask::Support);
	}

	void WoundedEnforcerRetreats()
	{
		StoryWorld world;
		world.Reset(Walkable, Sight());
		world.AddGuard(7, Vec2(300, 140), StoryRole::WarehouseEnforcer);
		world.HitPerson(true, 7, 75, false, Vec2(302, 140));
		world.Tick(1, Vec2(302, 140), false, 0, true);
		const StoryNpc* enforcer = world.Find(107);
		assert(enforcer && enforcer->m_Alert == StoryAlert::Retreating);
		assert(enforcer->m_Task == StoryTask::Retreat);
	}

	void NamedResidentSharesAnIndividualLead()
	{
		StoryWorld world;
		world.Reset(Walkable, Sight());
		world.AddResident(6, Vec2(214, 124), StoryRole::Resident);
		assert(StoryWorld::ResidentName(6));
		assert(!world.PlayerKnowsLedger());
		world.Choose(7, '3');
		assert(world.PlayerKnowsLedger());
	}

	void CautiousResidentFleesAnArmedVisitor()
	{
		StoryWorld world;
		world.Reset(Walkable, Sight());
		world.AddResident(12, Vec2(200, 50), StoryRole::Resident);
		world.AddResident(6, Vec2(204, 50), StoryRole::Resident);
		world.Tick(1, Vec2(202, 50), true, 0, true);
		assert(world.Find(13) && world.Find(13)->m_Task == StoryTask::Flee);
		assert(world.Find(7) && world.Find(7)->m_Task != StoryTask::Flee);
	}

	void WitnessedResidentHarmChangesCooperation()
	{
		StoryWorld world;
		world.Reset(Walkable, Sight());
		world.AddResident(0, Vec2(202, 54), StoryRole::Mechanic);
		world.AddResident(1, Vec2(204, 54), StoryRole::Resident);
		world.HitPerson(false, 1, 20, false, Vec2(200, 54));
		assert(world.Residents() <= -20);
		assert(world.Choose(1, '3') == "여기 사람들을 위협했잖아. 총을 내줄 수는 없어.");
		assert(!world.GunIssued());
	}

	void SaveRestoresIndependentWorldState()
	{
		StoryWorld original;
		original.Reset(Walkable, Sight());
		original.AddResident(0, Vec2(202, 54), StoryRole::Mechanic);
		original.AddResident(6, Vec2(214, 124), StoryRole::Resident);
		original.AddGuard(3, Vec2(334, 190), StoryRole::SecurityChief);
		original.Choose(1, '1');
		original.Choose(7, '3');
		original.TakeBag(Vec2(290, 222));
		original.Phone('2');
		original.Tick(4, Vec2(196, 30), false, 0, true);
		std::stringstream stream;
		assert(original.Save(stream));
		StoryWorld restored;
		restored.Reset(Walkable, Sight());
		assert(restored.Load(stream));
		assert(restored.Bag() == BagHolder::Player);
		assert(restored.PlayerKnowsBag());
		assert(restored.PlayerKnowsLedger());
		assert(restored.Police() == original.Police());
		assert(restored.MinutesOfDay() == original.MinutesOfDay());
		assert(restored.News() == original.News());
		assert(restored.Find(1) && restored.Find(7) && restored.Find(103));
		assert(restored.Find(7)->m_Courage == original.Find(7)->m_Courage);
	}

	bool RegionalBlocked(Vec2 point, float radius)
	{
		return point.x < 3 + radius || point.x > StoryWorld::MapWidth - 3 - radius ||
			point.y < 3 + radius || point.y > StoryWorld::MapHeight - 3 - radius;
	}

	void BusStopsAreUsableFromTheirVisibleEdge()
	{
		StoryWorld world;
		bool clear = true;
		float edge = 0;
		world.Reset(RegionalBlocked, [&](Vec2 from, Vec2 to)
		{
			// These approaches are from the east. A ray ending inside the stop hits the shelter.
			return clear && to.x > edge && to.x <= from.x;
		});
		int stops = 0;
		for (const CityLayout::Prop& prop : CityLayout::Props)
		{
			if (std::string(prop.m_Model).find("C_BusStop_") != 0)
			{
				continue;
			}
			++stops;
			edge = prop.m_Position.x + prop.m_Size.x * 0.5f;
			Vec2 nearStop(edge + 2, prop.m_Position.y);
			clear = true;
			assert(world.AtBusStop(nearStop));
			assert(!world.AtBusStop(Vec2(edge + 6, prop.m_Position.y)));
			clear = false;
			assert(!world.AtBusStop(nearStop));
		}
		assert(stops > 0);
	}

	void ShotgunPelletsResolveCoverAndTargetsIndependently()
	{
		struct Range : TutorialGame
		{
			using TutorialGame::BeginAttack;
			using TutorialGame::RebuildObstacleIndex;
			using TutorialGame::ResolveAttack;
			void LoadShells() { m_Weapons[static_cast<int>(Weapon::Shotgun)].m_Loaded = 2; }
		};
		Range game;
		game.m_Player.m_Position = Vec2(60, 60);
		game.m_Player.m_Cooldown = 0;
		game.m_Camera = 2;
		game.m_Obstacles.clear();
		game.m_Enemies.assign(2, Character());
		game.m_Residents.assign(1, Character());
		game.m_Enemies[0].m_Position = Vec2(74, 58.1f);
		game.m_Enemies[1].m_Position = Vec2(74, 61.9f);
		game.m_Residents[0].m_Position = Vec2(74, 60);
		game.RebuildObstacleIndex();
		game.LoadShells();
		assert(game.BeginAttack(Weapon::Shotgun));
		assert(!game.BeginAttack(Weapon::Shotgun));
		assert(game.AmmoFor(Weapon::Shotgun).m_Loaded == 1);
		auto volley = game.ResolveAttack(Weapon::Shotgun, Vec2(1, 0), false, true);
		assert(volley.m_Hits.size() == 3);
		int traces = 0;
		int flashes = 0;
		std::set<float> slopes;
		for (const CombatEffect& effect : game.m_Effects)
		{
			if (effect.m_Kind != EffectKind::Pellet && effect.m_Kind != EffectKind::ScatterBlast) continue;
			++traces;
			if (effect.m_Kind == EffectKind::ScatterBlast) ++flashes;
			slopes.insert((effect.m_End.y - 60) / (effect.m_End.x - 60));
		}
		assert(traces == 7 && flashes == 1 && slopes.size() == 7);
		// A narrow wall stops the center pellets before the resident, with both flanks still open.
		game.m_Obstacles.emplace_back(Vec2(66, 60), Vec2(0.15f, 0.65f), 3.0f, 0, "Cover");
		game.RebuildObstacleIndex();
		volley = game.ResolveAttack(Weapon::Shotgun, Vec2(1, 0), false, true);
		assert(volley.m_Hits.size() == 2 && game.m_TraceEnd.x < 66);
		for (const auto& hit : volley.m_Hits) assert(hit.m_Guard && hit.m_Damage > 0 && hit.m_Damage < 30);
	}

	void MissingCratesRequireBothRecordsAndOneCorrectReport()
	{
		const Vec2 quay = CityLayout::Landmarks[3].m_Stop;
		const Vec2 town(210, 124);
		bool clearSight = true;
		StoryWorld world;
		world.Reset(RegionalBlocked, [&](Vec2, Vec2) { return clearSight; });
		world.AddResident(6, town, StoryRole::Resident);
		auto hasOption = [](const StoryWorld& state, char key)
		{
			for (const StoryDialogueOption& option : state.Options(7))
			{
				if (option.m_Key == key)
				{
					return true;
				}
			}
			return false;
		};

		assert(!world.CanInspectCargoReceipt(quay));
		assert(!world.CargoComparison());
		assert(world.MinutesOfDay() < 9 * 60);
		assert(world.Choose(7, '3').find("펌프 부품 8상자") != std::string::npos);
		assert(world.CanInspectCargoReceipt(quay));
		assert(world.InspectCargoReceipt(town).empty());
		clearSight = false;
		assert(world.InspectCargoReceipt(quay).empty());
		clearSight = true;
		assert(!hasOption(world, '6'));
		world.Choose(7, '6');
		std::stringstream accepted;
		assert(world.Save(accepted));

		StoryWorld restored;
		restored.Reset(RegionalBlocked, Sight());
		assert(restored.Load(accepted));
		assert(restored.CanInspectCargoReceipt(quay));
		assert(!restored.CargoComparison());
		assert(restored.InspectCargoReceipt(quay).find("펌프 부품 6상자") != std::string::npos);
		assert(restored.InspectCargoReceipt(quay).empty());
		std::stringstream inspected;
		assert(restored.Save(inspected));
		assert(world.Load(inspected));
		const CargoManifest* comparison = world.CargoComparison();
		assert(comparison && comparison->size() == 3);
		assert((*comparison)[1].m_Ledger == 8 && (*comparison)[1].m_Receipt == 6);
		assert(hasOption(world, '5') && hasOption(world, '6') && hasOption(world, '7'));
		world.Choose(7, '5');
		assert(world.CargoComparison());
		assert(hasOption(world, '6'));
		world.Choose(7, '6');
		assert(world.CargoJournal().find("재정산") != std::string::npos);
		assert(!world.CargoComparison());
		assert(!hasOption(world, '6'));
		unsigned int afterReport = world.NewsSerial();
		world.Choose(7, '6');
		assert(afterReport == world.NewsSerial());
		std::stringstream completed;
		assert(world.Save(completed));
		assert(restored.Load(completed));
		assert(restored.CargoJournal() == world.CargoJournal());

		// Version 12 stored the original ledger clue, before the inquiry had stages.
		std::string legacy = accepted.str();
		legacy.erase(legacy.rfind('\n', legacy.size() - 2) + 1);
		legacy.replace(0, legacy.find('\n'), "STORYWORLD 12");
		legacy.erase(legacy.rfind('\n', legacy.size() - 2) + 1);
		std::istringstream oldSave(legacy);
		assert(restored.Load(oldSave));
		assert(restored.PlayerKnowsLedger() && !restored.CanInspectCargoReceipt(quay));
		restored.Choose(7, '3');
		assert(restored.CanInspectCargoReceipt(quay));
	}

	void SetupRegion(StoryWorld& world)
	{
		world.Reset(RegionalBlocked, Sight());
		for (int index = 0; index < 100; ++index)
		{
			int village = index >= 19 && index <= 23 ? 1 : index < 25 ? 0 :
				index < 40 ? 1 : index < 60 ? 2 : index < 80 ? 3 : 4;
			world.AddResident(index, StoryWorld::VillageCenter(village), StoryRole::Resident);
		}
		world.PopulateRegion();
		for (int first = 1; first < StoryWorld::FactionCount; ++first)
		{
			world.SetPlayerRelation(StoryFaction(first), 40);
			for (int second = first + 1; second < StoryWorld::FactionCount; ++second)
			{
				world.SetFactionRelation(StoryFaction(first), StoryFaction(second), 0);
			}
		}
	}

	void WantedPatrolSplitsSearchAtLastKnownPosition()
	{
		StoryWorld world;
		world.Reset(RegionalBlocked, Sight());
		world.EnableFreeRoam(false);
		const Vec2 lastSeen(208, 80);
		world.AddGuard(1, Vec2(208, 70), StoryRole::GangLookout);
		world.HitPerson(true, 1, 1, false, lastSeen);
		world.AddGuard(2, Vec2(218, 79), StoryRole::GangLookout);
		world.AddGuard(3, Vec2(220, 82), StoryRole::GangLookout);
		world.Tick(0.1f, Vec2(25, 350), false, 0, false);

		const StoryNpc* lead = world.FindByVisual(true, 1);
		const StoryNpc* partner = world.FindByVisual(true, 2);
		assert(lead->m_Alert == StoryAlert::Searching && lead->m_Task == StoryTask::Search);
		assert(lead->m_Destination.x == lastSeen.x && lead->m_Destination.y == lastSeen.y);
		assert(partner->m_Alert == StoryAlert::Searching && partner->m_Task == StoryTask::Support);
		assert(partner->m_LastKnownPlayer.x == lastSeen.x && partner->m_LastKnownPlayer.y == lastSeen.y);
		assert(std::abs(partner->m_Destination.x - lastSeen.x) > 10);
		assert(!partner->m_Path.empty());
		assert(world.FindByVisual(true, 3)->m_Alert != StoryAlert::Searching);

		world.Tick(0.1f, partner->m_Position, false, 0, false);
		assert(partner->m_Alert == StoryAlert::Hostile && partner->m_Task == StoryTask::Pursue);
	}

	void FactionCombatSuppliesCanBeCollectedOnlyOnce()
	{
		StoryWorld world;
		world.Reset(RegionalBlocked, Sight());
		world.EnableFreeRoam(false);
		const Vec2 yard = StoryWorld::FieldCamp(0);
		assert(CityLayout::ServiceArea(yard));
		world.AddGuard(0, yard, StoryRole::GateGuard);
		world.AddGuard(2, yard, StoryRole::GangLookout);
		world.FindByVisual(true, 2)->m_Health = 12;
		world.Tick(1, Vec2(10, 350), false, 0, false);
		assert(world.FindByVisual(true, 2)->m_Health == 0);
		world.Tick(1, Vec2(10, 350), false, 0, false);
		assert(world.DroppedSupplies().size() == 1);
		assert(world.DroppedSupplies().front().m_Kind == StorySupplyKind::Medkit);
		assert(!world.CollectSupply(0, Vec2(10, 350)));

		std::stringstream save;
		assert(world.Save(save));
		bool visible = false;
		StoryWorld restored;
		restored.Reset(RegionalBlocked, [&](Vec2, Vec2) { return visible; });
		assert(restored.Load(save));
		assert(restored.DroppedSupplies().size() == 1);
		assert(!restored.CollectSupply(0, yard));
		visible = true;
		assert(restored.CollectSupply(0, yard));
		assert(!restored.CollectSupply(0, yard));
		assert(restored.DroppedSupplies().empty());

		std::string legacy = save.str();
		legacy.resize(legacy.rfind("INCIDENTS\n"));
		legacy.replace(0, legacy.find('\n'), "STORYWORLD 17");
		std::stringstream previous(legacy);
		assert(restored.Load(previous) && restored.DroppedSupplies().size() == 1);
		legacy.resize(legacy.rfind('\n', legacy.rfind('\n', legacy.size() - 2) - 1) + 1);
		legacy.replace(0, legacy.find('\n'), "STORYWORLD 16");
		std::stringstream oldSave(legacy);
		assert(restored.Load(oldSave));
		assert(restored.FreeRoam() && restored.DroppedSupplies().empty());
	}

	void LocalPatrolsChooseSidesInStreetFights()
	{
		const Vec2 player(196, 30);
		for (int standing : { -30, 0, 30 })
		{
			StoryWorld world;
			world.Reset(RegionalBlocked, Sight());
			world.EnableFreeRoam(true);
			assert(world.PlayerRelation(StoryFaction::Organization) <= -30);
			world.SetPlayerRelation(StoryFaction::Security, standing);
			world.AddGuard(0, Vec2(203, 30), StoryRole::GateGuard);
			world.AddGuard(1, Vec2(198, 30), StoryRole::StreetThug);
			world.AddGuard(2, Vec2(201, 30), StoryRole::GangCollector);
			world.SetPlayerRelation(StoryFaction::Organization, 40);
			world.Tick(1, player, false, 0, false);
			const StoryNpc* thug = world.FindByVisual(true, 1);
			assert(thug->m_Alert == StoryAlert::Hostile && thug->m_Faction == StoryFaction::None);
			assert(world.Options(thug->m_Id).empty());
			bool attackedPlayer = false;
			bool defendedPlayer = false;
			bool thugAttacked = false;
			for (const StoryShot& shot : world.Shots())
			{
				assert(shot.m_GuardIndex != 2);
				if (shot.m_GuardIndex == 1) thugAttacked = shot.m_TargetNpc < 0;
				if (shot.m_GuardIndex == 0)
				{
					attackedPlayer = shot.m_TargetNpc < 0;
					defendedPlayer = shot.m_TargetNpc == thug->m_Id;
				}
			}
			assert(thugAttacked);
			assert(attackedPlayer == (standing == -30));
			assert(defendedPlayer == (standing == 30));
			assert(world.Villages()[0].m_ConflictRival == StoryFaction::Residents);
			world.HitPerson(true, 1, 5, false, player);
			assert(world.PlayerRelation(StoryFaction::Security) == standing);
			assert(world.Notoriety(StoryFaction::Security) == 0);
		}
	}

	void StreetThugsRoamIndependentlyAndSurviveLoading()
	{
		StoryWorld world;
		world.Reset(RegionalBlocked, Sight());
		world.EnableFreeRoam(true);
		const size_t residents = world.Npcs().size();
		world.PopulateStreetThugs();
		const size_t count = world.Npcs().size();
		assert(count == residents + StoryWorld::StreetThugCount);
		std::set<std::pair<float, float>> starts;
		int perDistrict[StoryWorld::VillageCount] = {};
		for (const StoryNpc& npc : world.Npcs())
		{
			if (npc.m_Role != StoryRole::StreetThug)
			{
				continue;
			}
			assert(npc.m_HomeVillage >= 0 && npc.m_HomeVillage < StoryWorld::VillageCount);
			++perDistrict[npc.m_HomeVillage];
			starts.emplace(npc.m_Position.x, npc.m_Position.y);
		}
		assert(starts.size() == StoryWorld::StreetThugCount);
		for (int total : perDistrict)
		{
			assert(total == StoryWorld::StreetThugCount / StoryWorld::VillageCount);
		}
		world.PopulateStreetThugs();
		assert(world.Npcs().size() == count);
		const Vec2 player(196, 30);
		StoryNpc* first = world.FindByVisual(true, 0);
		StoryNpc* other = world.FindByVisual(true, 1);
		assert(first && other && world.Options(first->m_Id).empty());
		other->m_Position = Vec2(230, 30);
		world.HitPerson(true, 0, 10, false, player);
		world.Tick(0.5f, player, false, 0, false);
		assert(first->m_Alert == StoryAlert::Hostile && other->m_Alert == StoryAlert::Routine);
		assert(world.FactionRelation(first->m_Faction, other->m_Faction) == 0);
		const int id = first->m_Id;
		std::stringstream save;
		assert(world.Save(save));
		StoryWorld restored;
		restored.Reset(RegionalBlocked, Sight());
		assert(restored.Load(save));
		restored.PopulateStreetThugs();
		assert(restored.Npcs().size() == count);
		assert(restored.Find(id)->m_Health == 65 && restored.Find(id)->m_Role == StoryRole::StreetThug);
		restored.Tick(1, player, false, 0, false, false);
		assert(restored.Find(id)->m_Task == StoryTask::Patrol);
		assert(restored.VillageAt(restored.Find(id)->m_Destination) != 0);
		restored.HitPerson(true, 0, 100, false, player);
		restored.Tick(35, player, false, 0, false, false);
		assert(restored.Find(id)->m_Generation == 1 && restored.Find(id)->m_Health > 0);
	}

	void FreeRoamCrowdsAndTerritoryConflictSurviveLoading()
	{
		StoryWorld world;
		world.Reset(RegionalBlocked, Sight());
		world.EnableFreeRoam(true);
		assert(!world.BagVisible());
		assert(world.Npcs().size() == StoryWorld::VillageCount * StoryWorld::ResidentsPerDistrict);
		assert(world.PlayerRelation(StoryFaction::Security) >= 30);

		const Vec2 player = StoryWorld::VillageCenter(0);
		world.AddGuard(1, Vec2(player.x + 13, player.y), StoryRole::GangLookout);
		world.AddGuard(2, Vec2(player.x + 17, player.y), StoryRole::GateGuard);
		world.HitPerson(true, 1, 1, false, player);
		assert(world.Notoriety(StoryFaction::Organization) == 1);
		assert(world.Notoriety(StoryFaction::Security) == 0);

		StoryNpc* pursuer = world.FindByVisual(true, 1);
		pursuer->m_Regional = true;
		pursuer->m_HomeVillage = 1;
		pursuer->m_Home = pursuer->m_PatrolEnd = pursuer->m_Errand = pursuer->m_Social = StoryWorld::VillageCenter(1);
		pursuer->m_SupportRequested = true;
		pursuer->m_Health = 100;
		const int originalRelation = world.FactionRelation(StoryFaction::Security, StoryFaction::Organization);
		bool allyFired = false;
		for (int i = 0; i < 24; ++i)
		{
			world.Tick(0.5f, player, false, 0, false);
			for (const StoryShot& shot : world.Shots())
			{
				allyFired = allyFired || (shot.m_GuardIndex == 2 && shot.m_TargetNpc == pursuer->m_Id);
			}
		}
		assert(allyFired);
		assert(world.Villages()[0].m_ConflictRival == StoryFaction::Organization);
		assert(world.Villages()[0].m_Tension >= 60);
		assert(world.FactionRelation(StoryFaction::Security, StoryFaction::Organization) < originalRelation);
		const float cooldown = world.Villages()[0].m_ConflictCooldown;
		assert(cooldown > 0);
		pursuer->m_PathRetry = 1.25f;
		pursuer->m_PhonePoseTime = 0.75f;
		world.ReportRunningMovement(Vec2(10, 350), Vec2(13, 350));
		std::stringstream save;
		assert(world.Save(save));
		StoryWorld restored;
		restored.Reset(RegionalBlocked, Sight());
		assert(restored.Load(save));
		assert(restored.FreeRoam() && !restored.BagVisible());
		assert(restored.Npcs().size() == world.Npcs().size());
		assert(restored.Notoriety(StoryFaction::Organization) == 1);
		assert(restored.Villages()[0].m_ConflictRival == StoryFaction::Organization);
		assert(restored.Villages()[0].m_ConflictCooldown == cooldown);
		assert(restored.FindByVisual(true, 1)->m_PathRetry == 1.25f);
		assert(restored.FindByVisual(true, 1)->m_PhonePoseTime == 0.75f);
		std::ostringstream roundTrip;
		assert(restored.Save(roundTrip));
		assert(roundTrip.str().find("TIMERS 3\n") != std::string::npos);
		for (int i = 0; i < 30; ++i)
		{
			restored.Tick(1, StoryWorld::VillageCenter(4), false, 0, false);
		}
		assert(restored.Notoriety(StoryFaction::Organization) == 0);

		std::string legacy = save.str();
		const size_t timers = legacy.rfind("TIMERS ");
		assert(timers != std::string::npos);
		std::string damaged = legacy;
		const size_t firstCooldown = damaged.find('\n', timers) + 1;
		damaged.replace(firstCooldown, damaged.find('\n', firstCooldown) - firstCooldown, "5");
		std::stringstream invalid(damaged);
		assert(!restored.Load(invalid));
		legacy.resize(timers);
		legacy.replace(0, legacy.find('\n'), "STORYWORLD 18");
		std::stringstream previous(legacy);
		assert(restored.Load(previous));
		assert(restored.Villages()[0].m_ConflictCooldown == 0);
		assert(restored.Villages()[0].m_ConflictRival == StoryFaction::Organization);
		assert(restored.FindByVisual(true, 1)->m_PhonePoseTime == 0);
	}

	void ParcelDeliverySurvivesLoadingAndPaysOutOnce()
	{
		StoryWorld world;
		SetupRegion(world);
		const int courier = world.FindByVisual(false, 4)->m_Id;
		const int recipient = world.FindByVisual(false, 22)->m_Id;
		auto offersParcel = [&](int npcId)
		{
			for (const StoryDialogueOption& option : world.Options(npcId))
			{
				if (option.m_Key == '5')
				{
					return true;
				}
			}
			return false;
		};

		assert(offersParcel(courier) && !offersParcel(recipient));
		world.Choose(recipient, '5');
		assert(!world.PlayerKnowsLedger());
		world.Choose(courier, '5');
		std::stringstream carrying;
		assert(world.Save(carrying));
		world.Reset(RegionalBlocked, Sight());
		assert(world.Load(carrying));
		assert(!offersParcel(courier) && offersParcel(recipient));
		assert(!offersParcel(world.FindByVisual(false, 21)->m_Id));
		world.Choose(recipient, '5');
		assert(world.PlayerKnowsLedger());
		std::stringstream completed;
		assert(world.Save(completed));
		world.Reset(RegionalBlocked, Sight());
		assert(world.Load(completed));
		assert(!offersParcel(courier) && !offersParcel(recipient));
		assert(world.PlayerKnowsLedger());

		// Version 11 ends after the news entries, before the parcel status.
		std::string legacy = LegacyGameplaySave(carrying.str());
		legacy.erase(legacy.rfind('\n', legacy.size() - 2) + 1);
		legacy.replace(0, legacy.find('\n'), "STORYWORLD 11");
		std::stringstream oldSave(legacy);
		assert(world.Load(oldSave));
		assert(offersParcel(courier) && !offersParcel(recipient));
		assert(!world.PlayerKnowsLedger());
	}

	void CityHasFiveDistrictPopulationsAndContinuousRoutes()
	{
		StoryWorld world;
		SetupRegion(world);
		int residents[StoryWorld::VillageCount] = {};
		int garrisons[StoryWorld::VillageCount] = {};
		int field = 0;
		std::set<int> identifiers;
		for (const StoryNpc& npc : world.Npcs())
		{
			assert(identifiers.insert(npc.m_Id).second);
			if (!npc.m_Guard) ++residents[npc.m_HomeVillage];
			else if (npc.m_FieldUnit)
			{
				++field;
				assert(world.VillageAt(npc.m_Position) == npc.m_HomeVillage);
			}
			else ++garrisons[npc.m_HomeVillage];
		}
		assert(field == 100);
		for (int village = 0; village < StoryWorld::VillageCount; ++village)
		{
			assert(residents[village] == 20 && garrisons[village] == 4);
			assert(world.Villages()[village].m_Ruler == StoryFaction(village + 1));
		}
		for (const CityLayout::Route& route : CityLayout::Routes)
		{
			assert(route.m_From == 2 || route.m_To == 2 || route.m_From == 3 && route.m_To == 4);
			for (int point = 0; point < route.m_PointCount; ++point) assert(StoryWorld::OnRoad(route.m_Points[point]));
		}
		assert(world.VillageAt(Vec2(704, 440)) == 2);
		assert(world.VillageAt(Vec2(462, 352)) >= 0);
		assert(world.VillageAt(Vec2(528, 616)) >= 0);
	}

	void DistrictsHaveFullBlocksAndClearEntrances()
	{
		assert(StoryWorld::VillageBuildings(0).size() > 40);
		for (int village = 1; village < StoryWorld::VillageCount; ++village)
		{
			const std::vector<StoryBuilding>& buildings = StoryWorld::VillageBuildings(village);
			assert(buildings.size() > 40);
			for (size_t index = 0; index < buildings.size(); ++index)
			{
				Vec2 entrance = StoryWorld::BuildingEntrance(village, int(index));
				for (const StoryBuilding& building : buildings)
				{
					Vec2 size = building.m_Size;
					bool blocked = std::abs(entrance.x - building.m_Position.x) < size.x * 0.5f + 0.8f &&
						std::abs(entrance.y - building.m_Position.y) < size.y * 0.5f + 0.8f;
					assert(!blocked);
				}
			}
		}
	}

	void ResidentsHaveIndividualAddressesAndDwellAfterArrival()
	{
		StoryWorld world;
		SetupRegion(world);
		std::set<std::pair<float, float>> homes;
		std::set<std::pair<float, float>> socialStops;
		for (const StoryNpc& person : world.Npcs())
		{
			if (!person.m_Guard && person.m_HomeVillage == 2)
			{
				assert(homes.insert({ person.m_Home.x, person.m_Home.y }).second);
				assert(socialStops.insert({ person.m_Social.x, person.m_Social.y }).second);
			}
		}
		assert(homes.size() == 20 && socialStops.size() == 20);
		StoryNpc* npc = world.FindByVisual(false, 42);
		assert(npc && !npc->m_Courier);
		npc->m_RoutineWait = 0;
		npc->m_ShiftStart = 0;
		npc->m_ShiftEnd = 1440;
		world.Tick(0.1f, Vec2(10, 350), false, 0, false);
		assert(!npc->m_RoutineArrived);
		float plannedDwell = npc->m_RoutineWait;
		world.Tick(1, Vec2(10, 350), false, 0, false);
		assert(npc->m_RoutineWait == plannedDwell);
		npc->m_Position = npc->m_Destination;
		world.Tick(0.1f, Vec2(10, 350), false, 0, false);
		assert(npc->m_RoutineArrived);
		Vec2 resting = npc->m_Position;
		world.Tick(1, Vec2(10, 350), false, 0, false);
		assert(npc->m_Position.x == resting.x && npc->m_Position.y == resting.y);
		assert(npc->m_RoutineWait < plannedDwell);
	}

	void SeparatedCampsDoNotStartAnImmediateWar()
	{
		StoryWorld world;
		SetupRegion(world);
		world.SetFactionRelation(StoryFaction::Security, StoryFaction::Organization, -60);
		world.SetFactionRelation(StoryFaction::Smugglers, StoryFaction::Rangers, -60);
		for (int second = 0; second < 60; ++second)
		{
			world.Tick(1, Vec2(196, 30), false, 0, false);
			// Only the two designated crossing patrols may meet during this initial period.
			for (const StoryShot& shot : world.Shots())
			{
				const StoryNpc* shooter = world.FindByVisual(true, shot.m_GuardIndex);
				const StoryNpc* target = world.Find(shot.m_TargetNpc);
				assert(shooter && target && shooter->m_FieldUnit && target->m_FieldUnit);
				assert(shooter->m_HomeVillage == target->m_HomeVillage);
				assert((shooter->m_DutySlot == 2 && target->m_DutySlot == 3) ||
					(shooter->m_DutySlot == 3 && target->m_DutySlot == 2));
				const int village = shooter->m_HomeVillage;
				assert(village == 0 || village == 3);
				const Vec2 crossing = village == 0 ? Vec2(208, 80) : CityLayout::Landmarks[3].m_Stop;
				assert(std::hypot(shot.m_From.x - crossing.x, shot.m_From.y - crossing.y) <= 25);
				assert(std::hypot(shot.m_To.x - crossing.x, shot.m_To.y - crossing.y) <= 25);
				assert(std::hypot(shot.m_From.x - shot.m_To.x, shot.m_From.y - shot.m_To.y) < 20);
			}
		}
	}

	void PublicWeaponCarryingDoesNotStartGunfire()
	{
		StoryWorld world;
		SetupRegion(world);
		world.SetPlayerRelation(StoryFaction::Smugglers, 0);
		Vec2 post = StoryWorld::GarrisonPost(2, 0);
		for (int second = 0; second < 6; ++second)
		{
			world.Tick(1, Vec2(post.x, post.y + 5), true, 0, false);
			assert(world.Shots().empty());
		}
	}

	void FactionCombatRequiresAServiceYardEncounterAndObservation()
	{
		StoryWorld world;
		SetupRegion(world);
		world.SetFactionRelation(StoryFaction::Security, StoryFaction::Organization, -60);
		StoryNpc* first = world.FindByVisual(true, 0);
		StoryNpc* second = world.FindByVisual(true, 20);
		assert(first && second);
		auto place = [&](StoryNpc& npc, Vec2 point)
		{
			npc.m_Position = npc.m_Home = npc.m_Destination = npc.m_PatrolEnd = point;
			npc.m_CombatGrace = 0;
			npc.m_RoutineArrived = true;
			npc.m_RoutineWait = 100;
			npc.m_Cooldown = 0;
			npc.m_Path.clear();
		};
		Vec2 town = StoryWorld::VillageCenter(2);
		place(*first, town);
		place(*second, Vec2(town.x + 8, town.y));
		for (int step = 0; step < 4; ++step)
		{
			world.Tick(1, Vec2(10, 350), false, 0, false);
			assert(world.Shots().empty());
		}
		Vec2 border = StoryWorld::FieldCamp(0);
		place(*first, border);
		place(*second, Vec2(border.x + 8, border.y));
		world.Tick(1, Vec2(10, 350), false, 0, false);
		assert(world.Shots().empty());
		world.Tick(1, Vec2(10, 350), false, 0, false);
		assert(world.Shots().empty());
		world.Tick(1, Vec2(10, 350), false, 0, false);
		assert(!world.Shots().empty());
	}

	void OpposingPatrolsMeetOnTheQuay()
	{
		StoryWorld world;
		SetupRegion(world);
		const StoryNpc* ranger = nullptr;
		const StoryNpc* smuggler = nullptr;
		for (const StoryNpc& npc : world.Npcs())
		{
			if (!npc.m_FieldUnit || npc.m_HomeVillage != 3) continue;
			if (npc.m_DutySlot == 2) ranger = &npc;
			if (npc.m_DutySlot == 3) smuggler = &npc;
		}
		assert(ranger && smuggler && ranger->m_Faction == StoryFaction::Rangers && smuggler->m_Faction == StoryFaction::Smugglers);
		world.SetFactionRelation(ranger->m_Faction, smuggler->m_Faction, -60);
		bool exchangedFire = false;
		for (int step = 0; step < 180 && !exchangedFire; ++step)
		{
			world.Tick(0.5f, Vec2(196, 30), false, 0, false);
			for (const StoryShot& shot : world.Shots())
			{
				exchangedFire = exchangedFire ||
					(shot.m_GuardIndex == ranger->m_VisualIndex && shot.m_TargetNpc == smuggler->m_Id) ||
					(shot.m_GuardIndex == smuggler->m_VisualIndex && shot.m_TargetNpc == ranger->m_Id);
			}
		}
		assert(exchangedFire);
		world.SetFactionRelation(ranger->m_Faction, smuggler->m_Faction, 30);
		world.Tick(1, Vec2(196, 30), false, 0, false);
		assert(ranger->m_FactionTarget < 0 && smuggler->m_FactionTarget < 0);
	}

	void PreviousRegionSavesReceiveNewAddressesAndRoutines()
	{
		StoryWorld original;
		SetupRegion(original);
		StoryNpc* resident = original.FindByVisual(false, 40);
		resident->m_Position = resident->m_Home = Vec2(544, 80);
		resident->m_Destination = Vec2(560, 92);
		original.FindByVisual(true, 0)->m_Faction = StoryFaction::Organization;
		std::stringstream saved;
		assert(original.Save(saved));
		std::vector<std::string> lines;
		std::string line;
		while (std::getline(saved, line))
		{
			lines.push_back(line);
		}
		lines[0] = "STORYWORLD 7";
		size_t count = std::stoul(lines[4]);
		std::stringstream legacy;
		for (size_t index = 0; index < lines.size(); ++index)
		{
			if (index >= 5 && index < 5 + count)
			{
				std::istringstream fields(lines[index]);
				std::vector<std::string> words;
				std::string word;
				while (fields >> word)
				{
					words.push_back(word);
				}
				assert(words.size() > 13);
				for (size_t field = 0; field < words.size() - 13; ++field)
				{
					legacy << words[field] << ' ';
				}
				legacy << '\n';
			}
			else
			{
				legacy << lines[index] << '\n';
			}
		}
		StoryWorld restored;
		SetupRegion(restored);
		Vec2 newHome = restored.FindByVisual(false, 40)->m_Home;
		assert(restored.Load(legacy));
		resident = restored.FindByVisual(false, 40);
		assert(resident->m_Position.x == newHome.x && resident->m_Position.y == newHome.y);
		assert(resident->m_RoutineArrived && resident->m_TravelRoute == -1);
		assert(restored.FindByVisual(true, 0)->m_Faction == StoryFaction::Security);
		assert(restored.VillageAt(restored.RestoredPlayerPosition(Vec2(544, 80))) == 2);
	}

	void SeparatedCitySavesRelocateResidentsAndPlayer()
	{
		StoryWorld original;
		SetupRegion(original);
		StoryNpc* resident = original.FindByVisual(false, 40);
		resident->m_Position = resident->m_Home = Vec2(1184, 192);
		std::stringstream saved;
		assert(original.Save(saved));
		std::string legacy = saved.str();
		legacy.replace(0, legacy.find('\n'), "STORYWORLD 8");
		StoryWorld restored;
		SetupRegion(restored);
		Vec2 home = restored.FindByVisual(false, 40)->m_Home;
		std::stringstream input(legacy);
		assert(restored.Load(input));
		resident = restored.FindByVisual(false, 40);
		assert(resident->m_Position.x == home.x && resident->m_Position.y == home.y);
		assert(restored.VillageAt(restored.RestoredPlayerPosition(Vec2(1184, 192))) == 2);
		Vec2 oldTown = restored.RestoredPlayerPosition(Vec2(196, 30));
		assert(oldTown.x == 196 && oldTown.y == 30);
	}

	void VersionNineCampsBecomeDispersedDuties()
	{
		StoryWorld original;
		SetupRegion(original);
		for (const StoryNpc& view : original.Npcs())
		{
			StoryNpc* npc = original.FindByVisual(view.m_Guard, view.m_VisualIndex);
			if (npc->m_FieldUnit) npc->m_Position = StoryWorld::FieldCamp(npc->m_HomeVillage);
		}
		std::stringstream saved;
		assert(original.Save(saved));
		std::string text = saved.str();
		text.replace(0, text.find('\n'), "STORYWORLD 9");
		std::stringstream input(text);
		StoryWorld restored;
		SetupRegion(restored);
		assert(restored.Load(input));
		for (const StoryNpc& npc : restored.Npcs())
		{
			if (!npc.m_FieldUnit) continue;
			for (const StoryNpc& other : restored.Npcs())
			{
				if (!other.m_FieldUnit || other.m_Id == npc.m_Id) continue;
				float dx = npc.m_Position.x - other.m_Position.x;
				float dy = npc.m_Position.y - other.m_Position.y;
				assert(dx * dx + dy * dy > 24 * 24);
			}
		}
	}

	void VersionTenSavesRefreshModelArrivalsAndBlockedPositions()
	{
		StoryWorld original;
		SetupRegion(original);
		StoryNpc* resident = original.FindByVisual(false, 40);
		assert(resident && resident->m_Regional);
		Vec2 blocked = CityLayout::Lots[0].m_Position;
		resident->m_Position = resident->m_Destination = blocked;
		resident->m_Health = 73;
		StoryFaction faction = resident->m_Faction;
		std::stringstream saved;
		assert(original.Save(saved));
		std::string text = saved.str();
		text.replace(0, text.find('\n'), "STORYWORLD 10");
		StoryWorld restored;
		SetupRegion(restored);
		Vec2 expectedHome = restored.FindByVisual(false, 40)->m_Home;
		std::stringstream input(text);
		assert(restored.Load(input));
		resident = restored.FindByVisual(false, 40);
		assert(!RegionalBlocked(resident->m_Position, 0.65f));
		assert(resident->m_Home.x == expectedHome.x && resident->m_Home.y == expectedHome.y);
		assert(resident->m_Health == 73 && resident->m_Faction == faction);
		assert(!RegionalBlocked(restored.RestoredPlayerPosition(blocked), 0.65f));
	}

	void FactionWorkersAndPatrolsHaveDifferentRoutines()
	{
		StoryWorld world;
		SetupRegion(world);
		for (int step = 0; step < 150; ++step)
		{
			world.Tick(1, Vec2(10, 350), false, 0, false);
			for (const StoryNpc& npc : world.Npcs())
			{
				if (npc.m_FieldUnit) assert(world.VillageAt(npc.m_Position) == npc.m_HomeVillage);
			}
		}
		bool sawPatrol = false;
		bool sawWork = false;
		for (const StoryNpc& npc : world.Npcs())
		{
			if (!npc.m_FieldUnit) continue;
			std::string duty = StoryWorld::DutyName(npc);
			if (duty == "street_patrol") sawPatrol = sawPatrol || npc.m_PatrolStep > npc.m_DutySlot % 6;
			if (duty == "maintenance" || duty == "logistics") sawWork = true;
			assert(npc.m_Errand.x != npc.m_Home.x || npc.m_Errand.y != npc.m_Home.y);
		}
		assert(sawPatrol && sawWork);
	}

	void FieldUnitRespawnsQuicklyAtAnotherLocation()
	{
		StoryWorld world;
		SetupRegion(world);
		const StoryNpc* unit = world.Find(100);
		assert(unit && unit->m_FieldUnit);
		Vec2 previous = unit->m_Position;
		world.HitPerson(true, unit->m_VisualIndex, 100, true, Vec2(10, 350));
		world.Tick(3.1f, Vec2(10, 350), false, 0, false);
		unit = world.Find(100);
		assert(unit && unit->m_Health > 0 && unit->m_Generation == 1 && !unit->m_Detained);
		float x = previous.x - unit->m_Position.x;
		float y = previous.y - unit->m_Position.y;
		assert(x * x + y * y >= 24 * 24);
		assert(world.VillageAt(unit->m_Position) == unit->m_HomeVillage);
	}

	void InjuryKeepsTheCityRunningUntilTreatment()
	{
		StoryGame game;
		game.m_Player.m_Health = 0;
		game.Update(0.01f, GameInput());
		assert(game.m_Finished && game.ModalOpen() && !game.SimulationPaused());
		const int start = game.World().MinutesOfDay();
		const Vec2 position = game.m_Player.m_Position;
		GameInput input;
		input.m_Keys['w'] = true;
		for (int step = 0; step < 7; ++step)
		{
			game.Update(1, input);
			for (const StoryShot& shot : game.World().Shots())
			{
				assert(shot.m_TargetNpc >= 0);
			}
		}
		assert(game.World().MinutesOfDay() == start + 1);
		assert(game.m_Player.m_Position.x == position.x && game.m_Player.m_Position.y == position.y);
		game.Press(13);
		assert(!game.m_Finished && game.m_Player.m_Health > 0);
		assert(game.World().MinutesOfDay() == start + 11);
		game.Press(27);
		assert(game.SimulationPaused());
		game.Update(7, GameInput());
		assert(game.World().MinutesOfDay() == start + 11);
	}

	void PhoneRumorsTravelOneHopAndIgnoreRoadClosures()
	{
		StoryWorld world;
		world.Reset(RegionalBlocked, Sight());
		for (int village = 0; village < StoryWorld::VillageCount; ++village)
		{
			world.AddResident(25 + village, StoryWorld::VillageCenter(village), StoryRole::Resident);
		}
		std::string message;
		Vec2 checkpoint = StoryWorld::RoutePosition(0);
		world.InteractNetwork(Vec2(checkpoint.x + 8, checkpoint.y + 8), message);
		world.AddRumor(0, StoryWorld::RumorEvidence);
		world.Tick(8, Vec2(10, 350), false, 0, false);
		assert(world.Villages()[2].m_Rumors & StoryWorld::RumorEvidence);
		assert(world.Villages()[2].m_PhoneReports == 1);
		assert(!(world.Villages()[1].m_Rumors & StoryWorld::RumorEvidence));
	}

	void RepeatedIncidentsSurviveLoadingWithoutDuplicateReports()
	{
		StoryWorld world;
		world.Reset(RegionalBlocked, Sight());
		world.EnableFreeRoam(false);
		world.AddRumor(0, StoryWorld::RumorViolence);
		world.Tick(8, Vec2(10, 350), false, 0, false);
		assert(world.Villages()[2].m_PhoneReports == 1);
		std::stringstream save;
		assert(world.Save(save));
		assert(world.Load(save));
		world.AddRumor(0, StoryWorld::RumorViolence);
		world.Tick(8, Vec2(10, 350), false, 0, false);
		assert(world.Villages()[2].m_PhoneReports == 1);
		world.Tick(60, Vec2(10, 350), false, 0, false);
		world.AddRumor(0, StoryWorld::RumorViolence);
		world.Tick(8, Vec2(10, 350), false, 0, false);
		assert(world.Villages()[2].m_PhoneReports == 2);
	}

	void DisabledRelayStopsPhoneRumors()
	{
		StoryWorld world;
		world.Reset(RegionalBlocked, Sight());
		world.AddResident(25, StoryWorld::VillageCenter(0), StoryRole::Resident);
		world.AddResident(26, StoryWorld::VillageCenter(2), StoryRole::Resident);
		std::string message;
		world.InteractNetwork(StoryWorld::RelayPosition(0), message);
		world.AddRumor(0, StoryWorld::RumorEvidence);
		world.Tick(8, Vec2(10, 350), false, 0, false);
		assert(world.Villages()[2].m_PhoneReports == 0);
		assert(!(world.Villages()[2].m_Rumors & StoryWorld::RumorEvidence));
	}

	void TravelersCarryRumorsButClosedRoadsStopThem()
	{
		for (bool closed : { false, true })
		{
			StoryWorld world;
			SetupRegion(world);
			std::string message;
			for (int village = 0; village < StoryWorld::VillageCount; ++village)
			{
				world.InteractNetwork(StoryWorld::RelayPosition(village), message);
			}
			if (closed)
			{
				for (int route = 0; route < 5; ++route)
				{
					Vec2 checkpoint = StoryWorld::RoutePosition(route);
					world.InteractNetwork(Vec2(checkpoint.x + 8, checkpoint.y + 8), message);
				}
			}
			world.AddRumor(0, StoryWorld::RumorEvidence);
			for (int step = 0; step < 600; ++step)
			{
				world.Tick(1, Vec2(10, 350), false, 0, false);
			}
			int deliveries = 0;
			for (int village = 1; village < StoryWorld::VillageCount; ++village)
			{
				deliveries += world.Villages()[village].m_TravelReports;
				assert(world.Villages()[village].m_PhoneReports == 0);
			}
			assert(closed ? deliveries == 0 : deliveries > 0);
		}
	}

	void CourierDetoursOrWaitsForAnOpenRoad()
	{
		for (bool isolated : { false, true })
		{
			StoryWorld world;
			SetupRegion(world);
			StoryNpc* courier = world.FindByVisual(false, 40);
			assert(courier && courier->m_Courier);
			courier->m_Position = StoryWorld::VillageCenter(2);
			courier->m_TravelRoute = 2;
			courier->m_TravelVillage = 3;
			courier->m_Destination = StoryWorld::VillageCenter(3);
			courier->m_Task = StoryTask::Visit;
			courier->m_RoutineArrived = false;
			auto toggle = [&](int route)
			{
				Vec2 checkpoint = StoryWorld::RoutePosition(route);
				std::string message;
				assert(world.InteractNetwork(Vec2(checkpoint.x + 8, checkpoint.y + 8), message));
			};
			toggle(2);
			if (isolated) toggle(3);
			world.Tick(1, Vec2(10, 350), false, 0, false);
			if (isolated)
			{
				assert(courier->m_TravelRoute == 2 && courier->m_TravelTime > 0);
				toggle(3);
				world.Tick(2, Vec2(10, 350), false, 0, false);
			}
			assert(courier->m_TravelRoute == 3 && courier->m_TravelVillage == 3);
			assert(world.VillageAt(courier->m_Destination) == 4);
			courier->m_Position = courier->m_Destination;
			world.Tick(1, Vec2(10, 350), false, 0, false);
			world.Tick(1, Vec2(10, 350), false, 0, false);
			assert(courier->m_TravelRoute == 4 && world.VillageAt(courier->m_Destination) == 3);
		}
	}

	void RegionSaveRestoresNetworksRumorsAndTreaties()
	{
		StoryWorld original;
		SetupRegion(original);
		std::string message;
		original.InteractNetwork(StoryWorld::RelayPosition(2), message);
		Vec2 checkpoint = StoryWorld::RoutePosition(3);
		original.InteractNetwork(Vec2(checkpoint.x + 8, checkpoint.y + 8), message);
		original.SetFactionRelation(StoryFaction::Union, StoryFaction::Security, -60);
		original.SetPlayerRelation(StoryFaction::Rangers, 55);
		original.AddRumor(4, StoryWorld::RumorEvidence | StoryWorld::RumorAid);
		std::stringstream stream;
		assert(original.Save(stream));
		StoryWorld restored;
		restored.Reset(RegionalBlocked, Sight());
		assert(restored.Load(stream));
		assert(restored.Npcs().size() == original.Npcs().size());
		assert(!restored.Villages()[2].m_PhoneEnabled && restored.Routes()[3].m_Blocked);
		assert(restored.Villages()[4].m_Rumors == original.Villages()[4].m_Rumors);
		assert(restored.PlayerRelation(StoryFaction::Rangers) == 55);
		assert(restored.FactionRelation(StoryFaction::Security, StoryFaction::Union) == -60);
	}

	void NavigationDoesNotCrossBlockedGround()
	{
		auto blocked = [](Vec2 point, float radius)
		{
			return Walkable(point, radius) ||
				(point.x > 226 - radius && point.x < 244 + radius &&
				point.y > 3 - radius && point.y < 155 + radius);
		};
		StoryWorld world;
		world.Reset(blocked, Sight());
		world.AddResident(0, Vec2(202, 54), StoryRole::Mechanic);
		world.Choose(1, '2');
		for (int step = 0; step < 130; ++step)
		{
			world.Tick(1, Vec2(196, 30), false, 0, true);
			const StoryNpc* mechanic = world.Find(1);
			assert(mechanic);
			assert(!blocked(mechanic->m_Position, 0.65f));
		}
	}
}

int main()
{
	WantedPatrolSplitsSearchAtLastKnownPosition();
	FactionCombatSuppliesCanBeCollectedOnlyOnce();
	LocalPatrolsChooseSidesInStreetFights();
	StreetThugsRoamIndependentlyAndSurviveLoading();
	FreeRoamCrowdsAndTerritoryConflictSurviveLoading();
	RunningFootstepsDrawOneNearbyGuardWithoutSight();
	CanPreviewMatchesThrowAndPreservesInventory();
	ThrownCanDrawsOneGuardToItsLanding();
	LedgerFollowUpRequiresConsentAndPublishesOnce();
	BagTakenBeforeSecuritySearch();
	EvidenceDeliveryAdvancesTheObjectiveAfterCombat();
	SaveFailureAndDamagedLoadPreserveProgress();
	FreeRoamGrantsMissingWeaponsWithoutRefillingOwnedSlots();
	ScooterAcceleratesBrakesParksAndRestores();
	ScooterContactsUseSpeedAndRequireSeparation();
	ScooterContactsRespectWallsAndGlancingDistance();
	DodgeCanChainOnceAndTurn();
	SecurityCanRecoverUnclaimedBag();
	BagLeadStaysAtPumpHouseUntilConfirmed();
	WitnessedBagPickupRecordsThePlace();
	ReportedDriverCanBeCaught();
	DriverIsNotCapturedWithoutACollector();
	CombatantCanCallNearbyFactionSupport();
	WoundedEnforcerRetreats();
	NamedResidentSharesAnIndividualLead();
	BusStopsAreUsableFromTheirVisibleEdge();
	ShotgunPelletsResolveCoverAndTargetsIndependently();
	MissingCratesRequireBothRecordsAndOneCorrectReport();
	CautiousResidentFleesAnArmedVisitor();
	WitnessedResidentHarmChangesCooperation();
	SaveRestoresIndependentWorldState();
	ParcelDeliverySurvivesLoadingAndPaysOutOnce();
	CityHasFiveDistrictPopulationsAndContinuousRoutes();
	DistrictsHaveFullBlocksAndClearEntrances();
	ResidentsHaveIndividualAddressesAndDwellAfterArrival();
	SeparatedCampsDoNotStartAnImmediateWar();
	PublicWeaponCarryingDoesNotStartGunfire();
	FactionCombatRequiresAServiceYardEncounterAndObservation();
	OpposingPatrolsMeetOnTheQuay();
	PreviousRegionSavesReceiveNewAddressesAndRoutines();
	SeparatedCitySavesRelocateResidentsAndPlayer();
	VersionNineCampsBecomeDispersedDuties();
	FactionWorkersAndPatrolsHaveDifferentRoutines();
	VersionTenSavesRefreshModelArrivalsAndBlockedPositions();
	FieldUnitRespawnsQuicklyAtAnotherLocation();
	InjuryKeepsTheCityRunningUntilTreatment();
	PhoneRumorsTravelOneHopAndIgnoreRoadClosures();
	RepeatedIncidentsSurviveLoadingWithoutDuplicateReports();
	DisabledRelayStopsPhoneRumors();
	TravelersCarryRumorsButClosedRoadsStopThem();
	CourierDetoursOrWaitsForAnOpenRoad();
	RegionSaveRestoresNetworksRumorsAndTreaties();
	NavigationDoesNotCrossBlockedGround();
	return 0;
}
