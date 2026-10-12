#include "stdafx.h"
#include "StoryGame.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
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
		return distance > 0.001f ? Vec2((to.x - from.x) / distance, (to.y - from.y) / distance) : Vec2(0, -1);
	}

	bool IsNumbered(const std::vector<StoryDialogueOption>& options, unsigned char key)
	{
		for (const StoryDialogueOption& option : options)
		{
			if (option.m_Key == key)
			{
				return true;
			}
		}
		return false;
	}
}

StoryGame::StoryGame()
{
	StartNewGame();
}

void StoryGame::StartNewGame()
{
	Reset();
	for (int index = 0; index < int(m_Residents.size()); ++index)
	{
		const char* name = StoryWorld::ResidentName(index);
		if (name)
		{
			m_Residents[index].m_Name = name;
		}
	}
	Character debtor;
	debtor.m_Position = Vec2(79, 80);
	debtor.m_Home = debtor.m_Position;
	debtor.m_Name = StoryWorld::ResidentName(24);
	m_Residents.push_back(debtor);
	m_Enemies[0].m_Name = "Gate guard";
	m_Enemies[1].m_Name = "Pump guard";
	m_Enemies[2].m_Name = "Trail guard";
	Character chief;
	chief.m_Position = Vec2(334, 190);
	chief.m_Home = chief.m_Position;
	chief.m_Name = "Lee Gyeongsu / security chief";
	m_Enemies.push_back(chief);
	const Vec2 extraPositions[] = { Vec2(234, 174), Vec2(82, 91), Vec2(140, 82), Vec2(300, 140), Vec2(320, 132) };
	const char* extraNames[] = { "Security road patrol", "Organization collector", "Organization lookout", "Warehouse enforcer", "Warehouse runner" };
	for (int index = 0; index < 5; ++index)
	{
		Character enemy;
		enemy.m_Position = extraPositions[index];
		enemy.m_Home = enemy.m_Position;
		enemy.m_Name = extraNames[index];
		m_Enemies.push_back(enemy);
	}
	m_World.Reset([this](Vec2 point, float radius) { return IsBlocked(point, radius); },
		[this](Vec2 from, Vec2 to) { return ClearSight(from, to); });
	for (int index = 0; index < int(m_Residents.size()); ++index)
	{
		StoryRole role = index == 0 ? StoryRole::Mechanic : index == 1 ? StoryRole::Shopkeeper :
			index == 2 ? StoryRole::Fisherman : index == 3 ? StoryRole::Representative :
			index == 24 ? StoryRole::Debtor : StoryRole::Resident;
		m_World.AddResident(index, m_Residents[index].m_Position, role);
	}
	for (int index = 0; index < int(m_Enemies.size()); ++index)
	{
		const StoryRole roles[] = { StoryRole::GateGuard, StoryRole::PumpGuard, StoryRole::TrailGuard,
			StoryRole::SecurityChief, StoryRole::RovingGuard, StoryRole::GangCollector,
			StoryRole::GangLookout, StoryRole::WarehouseEnforcer, StoryRole::WarehouseRunner };
		StoryRole role = roles[index];
		m_World.AddGuard(index, m_Enemies[index].m_Position, role);
	}
	m_Weapon = 0;
	m_Ammo = 0;
	m_Reserve = 0;
	m_Heals = 1;
	m_Quest = 0;
	m_Camera = 0;
	m_Paused = m_Journal = m_Choice = m_Finished = false;
	m_Dialogue.clear();
	m_Options.clear();
	m_TalkTarget = -1;
	m_MedicineRewarded = false;
	m_BagContentsClaimed = false;
	m_LastNewsSerial = m_World.NewsSerial();
	m_Message = "Sinhang, 08:00. People have plans of their own. E: talk, C: phone, Tab: journal.";
	SyncWorldVisuals();
}

void StoryGame::SyncWorldVisuals()
{
	for (const StoryNpc& npc : m_World.Npcs())
	{
		std::vector<Character>& group = npc.m_Guard ? m_Enemies : m_Residents;
		if (npc.m_VisualIndex < 0 || npc.m_VisualIndex >= int(group.size()))
		{
			continue;
		}
		Character& view = group[npc.m_VisualIndex];
		Vec2 previous = view.m_Position;
		view.m_Position = npc.m_Position;
		view.m_Health = int(npc.m_Health);
		view.m_Visible = !npc.m_Departed;
		view.m_Alert = npc.m_Alert == StoryAlert::Hostile || npc.m_Alert == StoryAlert::Searching ||
			npc.m_Alert == StoryAlert::CallingSupport || npc.m_Alert == StoryAlert::Retreating;
		view.m_Surrender = npc.m_Alert == StoryAlert::Surrendered;
		float traveled = Distance(previous, view.m_Position);
		view.m_Moving = traveled > 0.001f ? 1.0f : 0.0f;
		view.m_WalkPhase += traveled * 2.8f;
		if (traveled > 0.001f)
		{
			view.m_Facing = Direction(previous, view.m_Position);
		}
	}
	m_BagActor.m_Visible = m_World.BagVisible();
	if (m_BagActor.m_Visible)
	{
		m_BagActor.m_Position = m_World.BagPosition();
	}
	m_Organization = m_World.Organization();
	m_ResidentsRep = m_World.Residents();
	m_Medicine = m_World.MedicineDelivered() ? 2 : m_World.MedicineStarted() ? 1 : 0;
}

void StoryGame::UpdateEffects(float dt)
{
	m_Player.m_Cooldown = (std::max)(0.0f, m_Player.m_Cooldown - dt);
	m_Player.m_HitFlash = (std::max)(0.0f, m_Player.m_HitFlash - dt);
	m_HitMarker = (std::max)(0.0f, m_HitMarker - dt);
	m_Dodge = (std::max)(0.0f, m_Dodge - dt);
	m_DodgeCooldown = (std::max)(0.0f, m_DodgeCooldown - dt);
	m_TraceTime = (std::max)(0.0f, m_TraceTime - dt);
	for (CombatEffect& effect : m_Effects)
	{
		effect.m_Age += dt;
	}
	m_Effects.erase(std::remove_if(m_Effects.begin(), m_Effects.end(), [](const CombatEffect& effect)
	{
		return effect.m_Age >= effect.m_Lifetime;
	}), m_Effects.end());
	if (m_Reload > 0)
	{
		m_Reload -= dt;
		if (m_Reload <= 0)
		{
			int rounds = (std::min)(6 - m_Ammo, m_Reserve);
			m_Ammo += rounds;
			m_Reserve -= rounds;
		}
	}
}

void StoryGame::Update(float dt, const GameInput& input)
{
	m_CurrentInput = input;
	if (m_Paused || m_Journal || m_Choice || m_Finished || !m_Dialogue.empty())
	{
		return;
	}
	m_Elapsed += dt;
	UpdateEffects(dt);
	m_Player.m_Moving = 0;
	float horizontal = float(input.m_Keys['d']) - float(input.m_Keys['a']);
	float vertical = float(input.m_Keys['w']) - float(input.m_Keys['s']);
	Vec2 movement(horizontal + vertical, vertical - horizontal);
	float magnitude = std::sqrt(movement.x * movement.x + movement.y * movement.y);
	if (magnitude > 0.001f)
	{
		float speed = m_Dodge > 0 ? 25.0f : input.m_Aim ? 4.8f : input.m_Run ? 14.0f : 8.4f;
		Move(m_Player, Vec2(movement.x / magnitude * speed * dt, movement.y / magnitude * speed * dt));
	}
	m_Player.m_Facing = Direction(m_Player.m_Position, input.m_Target);
	if (input.m_Fire)
	{
		Attack(false);
	}
	m_World.Tick(dt, m_Player.m_Position, m_Weapon == 1, m_Noise, m_Camera == 0);
	m_Noise = (std::max)(0.0f, m_Noise - dt);
	SyncWorldVisuals();
	for (const StoryShot& shot : m_World.Shots())
	{
		AddEffect(EffectKind::Shot, shot.m_From, shot.m_To, 0.18f);
		if (m_Dodge <= 0)
		{
			const StoryNpc* attacker = m_World.Find(100 + shot.m_GuardIndex);
			int power = attacker && attacker->m_Faction == StoryFaction::Smugglers ? 11 :
				attacker && attacker->m_Faction == StoryFaction::Organization ? 7 : 9;
			m_Player.m_Health -= (std::max)(4, power - m_Skills[1]);
			m_Player.m_HitFlash = 0.3f;
			AddEffect(EffectKind::Hit, m_Player.m_Position, m_Player.m_Position, 0.4f);
		}
	}
	if (m_World.NewsSerial() != m_LastNewsSerial && !m_World.News().empty())
	{
		m_LastNewsSerial = m_World.NewsSerial();
		m_Message = m_World.News().back();
	}
	if (m_Player.m_Health <= 0)
	{
		m_Finished = true;
		m_Message = "Injured. Enter: return to the village after treatment; the world will continue.";
	}
}

void StoryGame::Attack(bool nonlethal)
{
	if (m_Player.m_Cooldown > 0 || m_Reload > 0)
	{
		return;
	}
	bool pistol = m_Weapon == 1 && !nonlethal;
	if (pistol && m_Ammo == 0)
	{
		m_Message = "Empty magazine. R: reload, 1: fists, F: nonlethal strike.";
		return;
	}
	m_Player.m_Cooldown = pistol ? 0.42f : 0.65f;
	float range = pistol ? 36.0f : 3.5f;
	if (pistol)
	{
		--m_Ammo;
		m_Noise = 3;
		m_TraceTime = 0.12f;
	}
	Vec2 heading = Direction(m_Player.m_Position, m_CurrentInput.m_Target);
	float wall = range;
	for (float step = 0.5f; step < range; step += 0.5f)
	{
		if (IsBlocked(Vec2(m_Player.m_Position.x + heading.x * step, m_Player.m_Position.y + heading.y * step), 0))
		{
			wall = step;
			break;
		}
	}
	int hit = -1;
	bool guard = true;
	float nearest = wall;
	for (int group = 0; group < 2; ++group)
	{
		const std::vector<Character>& people = group == 0 ? m_Enemies : m_Residents;
		for (int i = 0; i < int(people.size()); ++i)
		{
			const Character& person = people[i];
			if (person.m_Health <= 0 || !person.m_Visible)
			{
				continue;
			}
			Vec2 offset(person.m_Position.x - m_Player.m_Position.x, person.m_Position.y - m_Player.m_Position.y);
			float along = offset.x * heading.x + offset.y * heading.y;
			float across = std::abs(offset.x * heading.y - offset.y * heading.x);
			float distance = Distance(person.m_Position, m_Player.m_Position);
			bool candidate = pistol ? along > 0 && along < nearest && across < (m_CurrentInput.m_Aim ? 1.3f : 0.9f) :
				distance < nearest && along > 0;
			if (candidate && ClearSight(m_Player.m_Position, person.m_Position))
			{
				hit = i;
				guard = group == 0;
				nearest = pistol ? along : distance;
			}
		}
	}
	Vec2 camera = m_CameraActor.m_Position;
	Vec2 cameraOffset(camera.x - m_Player.m_Position.x, camera.y - m_Player.m_Position.y);
	float cameraAlong = cameraOffset.x * heading.x + cameraOffset.y * heading.y;
	if (pistol && m_Camera == 0 && cameraAlong > 0 && cameraAlong < nearest &&
		std::abs(cameraOffset.x * heading.y - cameraOffset.y * heading.x) < 2)
	{
		m_Camera = 2;
		m_World.CameraChanged(true);
		m_Message = "Camera destroyed. Guards may investigate the shot.";
		nearest = cameraAlong;
		hit = -1;
	}
	m_TraceEnd = Vec2(m_Player.m_Position.x + heading.x * nearest, m_Player.m_Position.y + heading.y * nearest);
	AddEffect(pistol ? EffectKind::Shot : EffectKind::Swing, m_Player.m_Position, m_TraceEnd, pistol ? 0.18f : 0.28f);
	if (pistol && nearest < range && hit < 0)
	{
		AddEffect(EffectKind::Impact, m_TraceEnd, m_TraceEnd, 0.4f);
	}
	if (hit >= 0)
	{
		int damage = pistol ? 28 + m_Skills[0] * 4 : (m_Weapon == 2 && !nonlethal ? 32 : 24) + m_Skills[1] * 5;
		int oldHealth = guard ? m_Enemies[hit].m_Health : m_Residents[hit].m_Health;
		m_World.HitPerson(guard, hit, damage, nonlethal, m_Player.m_Position);
		SyncWorldVisuals();
		Character& target = guard ? m_Enemies[hit] : m_Residents[hit];
		target.m_HitFlash = 0.2f;
		m_HitMarker = 0.2f;
		AddEffect(EffectKind::Hit, target.m_Position, target.m_Position, 0.4f);
		if (oldHealth > 0 && target.m_Health <= 0)
		{
			++m_Defeated;
		}
		m_Message = guard ? (target.m_Surrender ? "The security officer surrendered. Approach and press F to restrain." :
			target.m_Health <= 0 ? target.m_Name + " is down. The post will remain vacant." :
				target.m_Name + " was hit.") : "Resident hit. Witnesses may report what they saw.";
	}
	if (pistol)
	{
		m_World.HearGunshot(m_Player.m_Position);
	}
}

void StoryGame::Interact()
{
	if (m_Camera == 0 && Distance(m_Player.m_Position, m_CameraActor.m_Position) < 5)
	{
		m_Camera = 1;
		m_World.CameraChanged(false);
		m_Dialogue = "The camera control box is disabled quietly. The last report identified a scarecrow as a fugitive.";
		return;
	}
	if (m_World.BagVisible() && Distance(m_Player.m_Position, m_World.BagPosition()) < 4)
	{
		if (m_World.TakeBag(m_Player.m_Position))
		{
			if (!m_BagContentsClaimed)
			{
				m_BagContentsClaimed = true;
				m_Weapon = 1;
				m_Ammo = (std::max)(m_Ammo, 6);
				m_Reserve += 12;
			}
			m_Dialogue = "Inside: a pistol and a police evidence drive from your old case. C opens your contacts.";
			SyncWorldVisuals();
		}
		return;
	}
	int nearest = -1;
	float distance = 5;
	for (const StoryNpc& npc : m_World.Npcs())
	{
		if (npc.m_Health <= 0 || npc.m_Detained || npc.m_Departed || npc.m_Alert == StoryAlert::Hostile ||
			npc.m_Alert == StoryAlert::CallingSupport || npc.m_Alert == StoryAlert::Retreating)
		{
			continue;
		}
		float candidate = Distance(m_Player.m_Position, npc.m_Position);
		if (candidate < distance && ClearSight(m_Player.m_Position, npc.m_Position))
		{
			distance = candidate;
			nearest = npc.m_Id;
		}
	}
	if (nearest < 0)
	{
		return;
	}
	const StoryNpc* npc = m_World.Find(nearest);
	if (npc && npc->m_Alert == StoryAlert::Surrendered)
	{
		m_Message = "The guard has surrendered. Press F nearby to restrain without killing.";
		return;
	}
	m_TalkTarget = nearest;
	m_Options = m_World.Options(nearest);
	if (!m_Options.empty())
	{
		m_Choice = true;
		m_Dialogue = m_World.Greeting(nearest);
	}
}

void StoryGame::OpenPhone()
{
	m_TalkTarget = -1;
	m_Options = m_World.PhoneOptions();
	m_Choice = true;
	m_Dialogue = "Contacts. Sending a copy gives that person information; you keep the original drive.";
}

void StoryGame::ReturnFromInjury()
{
	m_Finished = false;
	m_Player.m_Position = Vec2(196, 30);
	m_Player.m_Health = MaxHealth();
	m_Player.m_Cooldown = 0;
	m_Reload = m_Dodge = m_DodgeCooldown = m_Noise = 0;
	m_Heals = (std::max)(0, m_Heals - 1);
	for (int step = 0; step < 60; ++step)
	{
		m_World.Tick(1, m_Player.m_Position, false, 0, m_Camera == 0);
	}
	SyncWorldVisuals();
	m_Message = "Treated at the village stop. Ten game minutes passed; the world kept moving.";
}

void StoryGame::Press(unsigned char key)
{
	if (m_Finished)
	{
		if (key == 13)
		{
			ReturnFromInjury();
		}
		return;
	}
	if (key == 27)
	{
		m_Paused = !m_Paused;
		return;
	}
	if (m_Paused)
	{
		if (key == 's')
		{
			m_Message = SaveGame("story-world.sav") ? "World saved to story-world.sav." : "Could not save the world.";
		}
		else if (key == 'l')
		{
			m_Message = LoadGame("story-world.sav") ? "World loaded from story-world.sav." : "No valid story save was found.";
		}
		else if (key == 'n')
		{
			StartNewGame();
		}
		return;
	}
	if (m_Choice)
	{
		if (IsNumbered(m_Options, key))
		{
			m_Dialogue = m_TalkTarget < 0 ? m_World.Phone(key) : m_World.Choose(m_TalkTarget, key);
			m_Choice = false;
			m_Options.clear();
			if (m_World.GunIssued() && m_Ammo + m_Reserve == 0)
			{
				m_Ammo = 6;
				m_Reserve = 24;
			}
			if (m_World.MedicineDelivered() && !m_MedicineRewarded)
			{
				m_MedicineRewarded = true;
				m_Heals += 2;
			}
			if (m_World.PlayerHasEvidence() && !m_BagContentsClaimed)
			{
				m_BagContentsClaimed = true;
				m_Weapon = 1;
				m_Ammo = (std::max)(m_Ammo, 6);
				m_Reserve += 12;
			}
			SyncWorldVisuals();
		}
		return;
	}
	if (!m_Dialogue.empty())
	{
		if (key == 'e' || key == 13)
		{
			m_Dialogue.clear();
		}
		return;
	}
	if (key == 9)
	{
		m_Journal = !m_Journal;
		return;
	}
	if (m_Journal)
	{
		return;
	}
	if (key == 'e')
	{
		Interact();
	}
	else if (key == 'c')
	{
		OpenPhone();
	}
	else if (key == 'f')
	{
		for (int i = 0; i < int(m_Enemies.size()); ++i)
		{
			if (m_Enemies[i].m_Surrender && Distance(m_Player.m_Position, m_Enemies[i].m_Position) < 4 && m_World.SubdueGuard(i))
			{
				SyncWorldVisuals();
				m_Message = "Guard restrained. The team must deal with a vacant post.";
				return;
			}
		}
		Attack(true);
	}
	else if (key == 'r' && m_Ammo < 6 && m_Reserve > 0 && m_Reload <= 0)
	{
		m_Reload = 1.5f / (1 + m_Skills[0] * 0.15f);
	}
	else if (key == 'q' && m_Heals > 0 && m_Player.m_Health < MaxHealth())
	{
		--m_Heals;
		m_Player.m_Health = (std::min)(MaxHealth(), m_Player.m_Health + 45);
	}
	else if (key == '1' || key == '3')
	{
		m_Weapon = key == '1' ? 0 : 2;
	}
	else if (key == '2')
	{
		if (m_Ammo + m_Reserve > 0)
		{
			m_Weapon = 1;
		}
		else
		{
			m_Message = "You have no pistol. Ask the mechanic or recover the bag.";
		}
	}
	else if (key == ' ' && m_DodgeCooldown <= 0)
	{
		m_Dodge = 0.23f;
		m_DodgeCooldown = 1.5f;
	}
}

std::string StoryGame::Objective() const
{
	return m_World.Lead();
}

std::string StoryGame::Interaction() const
{
	if (m_World.BagVisible() && Distance(m_Player.m_Position, m_World.BagPosition()) < 4)
	{
		return "E: recover evidence bag   C: phone   Tab: journal";
	}
	if (m_Camera == 0 && Distance(m_Player.m_Position, m_CameraActor.m_Position) < 5)
	{
		return "E: disable camera quietly   LMB: shoot it";
	}
	for (const StoryNpc& npc : m_World.Npcs())
	{
		if (npc.m_Health > 0 && !npc.m_Departed && npc.m_Alert != StoryAlert::Hostile &&
			npc.m_Alert != StoryAlert::CallingSupport && npc.m_Alert != StoryAlert::Retreating &&
			Distance(m_Player.m_Position, npc.m_Position) < 5 && ClearSight(m_Player.m_Position, npc.m_Position))
		{
			const std::vector<Character>& group = npc.m_Guard ? m_Enemies : m_Residents;
			if (npc.m_VisualIndex >= 0 && npc.m_VisualIndex < int(group.size()))
			{
				return npc.m_Alert == StoryAlert::Surrendered ? "F: restrain surrendering guard" :
					"E: talk to " + group[npc.m_VisualIndex].m_Name;
			}
		}
	}
	return "E: interact   C: phone   Tab: journal   Esc: save/load";
}

Vec2 StoryGame::Target() const
{
	if (m_World.Bag() == BagHolder::Security)
	{
		return m_Enemies.size() > 3 ? m_Enemies[3].m_Position : Vec2(290, 222);
	}
	if (m_World.PlayerHasEvidence())
	{
		return m_Residents.back().m_Position;
	}
	if (!m_World.PlayerKnowsBag())
	{
		return m_Residents[0].m_Position;
	}
	if (m_World.Bag() == BagHolder::Hidden && !m_World.PlayerKnowsMove())
	{
		return Vec2(290, 222);
	}
	return m_World.BagVisible() ? m_World.BagPosition() : m_Residents[0].m_Position;
}

std::string StoryGame::TimeAndRelations() const
{
	int minute = m_World.MinutesOfDay();
	std::ostringstream text;
	text << std::setfill('0') << std::setw(2) << minute / 60 << ':' << std::setw(2) << minute % 60
		<< "  Karma " << m_World.Karma() << "  Org " << m_World.Organization() << "  Residents " << m_World.Residents()
		<< "  Security " << m_World.Security() << "  Police " << m_World.Police();
	return text.str();
}

std::string StoryGame::JournalText() const
{
	std::ostringstream text;
	int residents = 0;
	int security = 0;
	int organization = 0;
	int smugglers = 0;
	for (const StoryNpc& npc : m_World.Npcs())
	{
		if (npc.m_Health <= 0 || npc.m_Departed || npc.m_Detained)
		{
			continue;
		}
		if (npc.m_Faction == StoryFaction::Residents)
		{
			++residents;
		}
		else if (npc.m_Faction == StoryFaction::Security)
		{
			++security;
		}
		else if (npc.m_Faction == StoryFaction::Organization)
		{
			++organization;
		}
		else
		{
			++smugglers;
		}
	}
	text << "WORLD / " << TimeAndRelations() << "\n" << m_World.Lead() << "\n"
		<< "Active people: residents " << residents << ", security " << security << ", organization "
		<< organization << ", warehouse " << smugglers << "\n"
		<< "Bag: " << (m_World.Bag() == BagHolder::Player ? "held by you" :
			m_World.Bag() == BagHolder::Security ? "held by security" :
			m_World.Bag() == BagHolder::Mechanic ? "with the mechanic" :
			m_World.Bag() == BagHolder::Hidden ? "moved from pump house" : "last seen at pump house")
		<< "   Camera: " << (m_Camera == 0 ? "active" : m_Camera == 1 ? "disabled" : "destroyed")
		<< "\nMedicine: " << (m_World.MedicineDelivered() ? "delivered" : m_World.MedicineStarted() ? "take it to the fisherman" : "ask the shopkeeper")
		<< "\nKnown leads: " << (m_World.PlayerKnowsDriver() ? "driver at motel; " : "")
		<< (m_World.PlayerKnowsCamera() ? "roadside camera; " : "")
		<< (m_World.PlayerKnowsLedger() ? "dock cargo ledger; " : "")
		<< "\nRecent events:";
	const std::vector<std::string>& news = m_World.News();
	size_t start = news.size() > 5 ? news.size() - 5 : 0;
	for (size_t i = start; i < news.size(); ++i)
	{
		text << "\n" << news[i];
	}
	return text.str();
}

std::string StoryGame::OptionText() const
{
	std::string result;
	for (const StoryDialogueOption& option : m_Options)
	{
		result += option.m_Key;
		result += ": ";
		result += option.m_Label;
		result += '\n';
	}
	return result;
}

bool StoryGame::SaveGame(const char* path) const
{
	std::ofstream output(path, std::ios::binary | std::ios::trunc);
	if (!output)
	{
		return false;
	}
	output << std::setprecision(9) << "STORYGAME 4\n";
	output << m_Player.m_Position.x << ' ' << m_Player.m_Position.y << ' ' << m_Player.m_Health << ' '
		<< m_Elapsed << ' ' << m_Weapon << ' ' << m_Ammo << ' ' << m_Reserve << ' ' << m_Heals << ' '
		<< m_Camera << ' ' << m_MedicineRewarded << ' ' << m_BagContentsClaimed << '\n';
	return m_World.Save(output);
}

bool StoryGame::LoadGame(const char* path)
{
	std::ifstream input(path, std::ios::binary);
	std::string title;
	int version = 0;
	float x = 0;
	float y = 0;
	int health = 0;
	float elapsed = 0;
	int weapon = 0;
	int ammo = 0;
	int reserve = 0;
	int heals = 0;
	int camera = 0;
	bool medicineRewarded = false;
	bool bagContentsClaimed = false;
	if (!(input >> title >> version >> x >> y >> health >> elapsed >> weapon >> ammo >> reserve >> heals >> camera >> medicineRewarded
		>> bagContentsClaimed) ||
		title != "STORYGAME" || version != 4 || health <= 0 || health > 100 || weapon < 0 || weapon > 2 ||
		camera < 0 || camera > 2 || ammo < 0 || ammo > 6 || reserve < 0 || heals < 0 ||
		!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(elapsed) || elapsed < 0 ||
		x < 4 || x > WorldWidth - 4 || y < 4 || y > WorldHeight - 4)
	{
		return false;
	}
	StartNewGame();
	if (!m_World.Load(input))
	{
		StartNewGame();
		return false;
	}
	m_Player.m_Position = Vec2(x, y);
	m_Player.m_Health = health;
	m_Elapsed = elapsed;
	m_Weapon = weapon;
	m_Ammo = ammo;
	m_Reserve = reserve;
	m_Heals = heals;
	m_Camera = camera;
	m_MedicineRewarded = medicineRewarded;
	m_BagContentsClaimed = bagContentsClaimed;
	m_LastNewsSerial = m_World.NewsSerial();
	SyncWorldVisuals();
	return true;
}
