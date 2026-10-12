#include "../SimpleGame/StoryWorld.h"
#include <cassert>
#include <cmath>
#include <sstream>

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
		assert(world.Choose(1, '3') == "You threatened people here. I cannot hand you a gun.");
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
	BagTakenBeforeSecuritySearch();
	SecurityCanRecoverUnclaimedBag();
	ReportedDriverCanBeCaught();
	DriverIsNotCapturedWithoutACollector();
	CombatantCanCallNearbyFactionSupport();
	WoundedEnforcerRetreats();
	NamedResidentSharesAnIndividualLead();
	CautiousResidentFleesAnArmedVisitor();
	WitnessedResidentHarmChangesCooperation();
	SaveRestoresIndependentWorldState();
	NavigationDoesNotCrossBlockedGround();
	return 0;
}
