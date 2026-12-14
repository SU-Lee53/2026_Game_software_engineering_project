#include "stdafx.h"
#define NOMINMAX
#include <windows.h>
#include "StoryGame.h"
#include "KoreanText.h"
#include "CityLayout.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <utility>
#include <tuple>

namespace
{
	constexpr int BusStopMenu = -2;
	constexpr int ShortWaitMinutes = 15;
	constexpr int LongWaitMinutes = 60;
	constexpr float ChainWindow = 0.30f;

	std::string ClockText(int minute)
	{
		std::ostringstream text;
		if (minute >= 24 * 60)
		{
			text << "다음 날 ";
			minute %= 24 * 60;
		}
		text << std::setfill('0') << std::setw(2) << minute / 60 << ':' << std::setw(2) << minute % 60;
		return text.str();
	}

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

	Vec2 MovementDirection(const GameInput& input)
	{
		float horizontal = float(input.m_Keys['d']) - float(input.m_Keys['a']);
		float vertical = float(input.m_Keys['w']) - float(input.m_Keys['s']);
		Vec2 movement(horizontal + vertical, vertical - horizontal);
		float length = Distance(Vec2(), movement);
		return length > 0 ? Vec2(movement.x / length, movement.y / length) : Vec2();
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
	ResetStoryActors();
	PopulateStoryWorld(m_World);
	m_World.EnableFreeRoam(true);
	m_World.PopulateStreetThugs();
	ResetStorySession();
	m_Weapons[static_cast<int>(Weapon::Pistol)] = { true, GetWeaponInfo(Weapon::Pistol).m_MagazineSize, 24 };
	ParkScooterNearPlayer();
	ShowNotice("구시가지 경비대는 아군, 조직은 적입니다. 거리의 깡패를 조심하세요. J 구역 현황");
	SyncWorldVisuals();
}

void StoryGame::ResetStoryActors()
{
	Reset();
	m_MinimapMode = 1;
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
	m_Enemies[0].m_Name = "정문 경비";
	m_Enemies[1].m_Name = "펌프장 경비";
	m_Enemies[2].m_Name = "오솔길 경비";
	Character chief;
	chief.m_Position = Vec2(334, 190);
	chief.m_Home = chief.m_Position;
	chief.m_Name = "이경수 / 경비대장";
	m_Enemies.push_back(chief);
	const Vec2 extraPositions[] = { Vec2(234, 174), Vec2(82, 91), Vec2(140, 82), Vec2(300, 140), Vec2(320, 132) };
	const char* extraNames[] = { "경비 순찰대", "조직의 수금원", "조직의 망보기", "창고 경비", "창고 연락원" };
	for (int index = 0; index < 5; ++index)
	{
		Character enemy;
		enemy.m_Position = extraPositions[index];
		enemy.m_Home = enemy.m_Position;
		enemy.m_Name = extraNames[index];
		m_Enemies.push_back(enemy);
	}
	BuildRegionWorld();
}

void StoryGame::PopulateStoryWorld(StoryWorld& world) const
{
	world.Reset([this](Vec2 point, float radius) { return IsBlocked(point, radius); },
		[this](Vec2 from, Vec2 to) { return ClearSight(from, to); });
	for (int index = 0; index < int(m_Residents.size()); ++index)
	{
		StoryRole role = index == 0 ? StoryRole::Mechanic : index == 1 ? StoryRole::Shopkeeper :
			index == 2 ? StoryRole::Fisherman : index == 3 ? StoryRole::Representative :
			index == 24 ? StoryRole::Debtor : StoryRole::Resident;
		world.AddResident(index, m_Residents[index].m_Home, role);
	}
	const StoryRole roles[] = { StoryRole::GateGuard, StoryRole::PumpGuard, StoryRole::TrailGuard,
		StoryRole::SecurityChief, StoryRole::RovingGuard, StoryRole::GangCollector,
		StoryRole::GangLookout, StoryRole::WarehouseEnforcer, StoryRole::WarehouseRunner };
	for (int index = 0; index < int(_countof(roles)); ++index)
	{
		world.AddGuard(index, m_Enemies[index].m_Home, roles[index]);
	}
	world.PopulateRegion();
}

void StoryGame::ResetStorySession()
{
	CancelCanAim();
	const int namedGuards = int(m_Enemies.size());
	const int namedResidents = int(m_Residents.size());
	for (const StoryNpc& npc : m_World.Npcs())
	{
		if (!npc.m_Guard && npc.m_VisualIndex >= namedResidents)
		{
			if (npc.m_VisualIndex >= int(m_Residents.size()))
			{
				m_Residents.resize(npc.m_VisualIndex + 1);
			}
			Character& resident = m_Residents[npc.m_VisualIndex];
			resident.m_Position = resident.m_Home = npc.m_Position;
			resident.m_Name = KoreanLabel(StoryWorld::VillageName(npc.m_HomeVillage)) + " 주민";
		}
		if (npc.m_Guard && npc.m_VisualIndex >= namedGuards)
		{
			if (npc.m_VisualIndex >= int(m_Enemies.size()))
			{
				m_Enemies.resize(npc.m_VisualIndex + 1);
			}
			Character& guard = m_Enemies[npc.m_VisualIndex];
			guard.m_Position = guard.m_Home = npc.m_Position;
			if (npc.m_Role == StoryRole::StreetThug)
			{
				guard.m_Name = "거리의 깡패 " + std::to_string(npc.m_DutySlot + 1);
				continue;
			}
			std::string assignment = StoryWorld::DutyName(npc);
			std::replace(assignment.begin(), assignment.end(), '_', ' ');
			guard.m_Name = KoreanLabel(StoryWorld::FactionLabel(npc.m_Faction)) + " / " + KoreanLabel(assignment);
		}
	}
	m_Heals = 1;
	m_Quest = 0;
	m_Camera = 0;
	m_Paused = m_Journal = m_Choice = m_Finished = false;
	m_Dialogue.clear();
	m_Options.clear();
	m_TalkTarget = -1;
	m_WaitSecondsRemaining = 0;
	m_ChainWindow = m_BurstTime = 0;
	m_NoticeTime = 0;
	m_MedicineRewarded = false;
	m_BagContentsClaimed = false;
	m_LastNewsSerial = m_World.NewsSerial();
}

void StoryGame::SyncWorldVisuals(float dt)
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
		view.m_HitFlash = (std::max)(0.0f, view.m_HitFlash - dt);
		if (dt > 0 && int(npc.m_Health) < view.m_Health)
		{
			view.m_HitFlash = 0.2f;
		}
		view.m_Health = int(npc.m_Health);
		view.m_Visible = !npc.m_Departed;
		view.m_Alert = npc.m_FactionTarget >= 0 || npc.m_Alert == StoryAlert::Hostile || npc.m_Alert == StoryAlert::Searching ||
			npc.m_Alert == StoryAlert::CallingSupport || npc.m_Alert == StoryAlert::Retreating;
		view.m_Surrender = npc.m_Alert == StoryAlert::Surrendered;
		view.m_PhoneCall = npc.m_PhonePoseTime > 0;
		float traveled = Distance(previous, view.m_Position);
		view.m_Moving = traveled > 0.001f ? 1.0f : 0.0f;
		view.m_WalkPhase += traveled * 2.8f;
		const StoryNpc* opponent = npc.m_FactionTarget >= 0 ? m_World.Find(npc.m_FactionTarget) : nullptr;
		if (opponent)
		{
			view.m_Facing = Direction(view.m_Position, opponent->m_Position);
		}
		else if (npc.m_Role == StoryRole::StreetThug && npc.m_Alert == StoryAlert::Hostile)
		{
			view.m_Facing = Direction(view.m_Position, m_Player.m_Position);
		}
		else if (traveled > 0.001f)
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

void StoryGame::ShowNotice(std::string message)
{
	m_Message = std::move(message);
	m_NoticeTime = 4.0f;
}

void StoryGame::UpdateEffects(float dt)
{
	m_Player.m_Cooldown = (std::max)(0.0f, m_Player.m_Cooldown - dt);
	m_Player.m_HitFlash = (std::max)(0.0f, m_Player.m_HitFlash - dt);
	m_HitMarker = (std::max)(0.0f, m_HitMarker - dt);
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
	UpdateReload(dt);
}

void StoryGame::UpdatePlayer(float dt, const GameInput& input)
{
	if (m_Scooter.m_Ridden)
	{
		RideScooter(dt, MovementDirection(input), input.m_Keys[' ']);
		return;
	}
	const float previousStep = m_Player.m_WalkPhase;
	const Vec2 previousPosition = m_Player.m_Position;
	m_ChainWindow = (std::max)(0.0f, m_ChainWindow - dt);
	float dodgeTime = (std::min)(dt, m_Dodge);
	if (dodgeTime > 0)
	{
		float distance = 25.0f * dodgeTime;
		Move(m_Player, Vec2(m_DodgeDirection.x * distance, m_DodgeDirection.y * distance));
		m_Dodge -= dodgeTime;
		if (m_Dodge == 0)
		{
			m_ChainWindow = (std::max)(0.0f, ChainWindow - (dt - dodgeTime));
		}
	}
	float burstTime = (std::min)(dt - dodgeTime, m_BurstTime);
	if (burstTime > 0)
	{
		float distance = 32.0f * burstTime;
		// Keep each collision check shorter than the player's diameter at low frame rates.
		int steps = static_cast<int>(std::ceil(distance));
		Vec2 step(m_DodgeDirection.x * distance / steps, m_DodgeDirection.y * distance / steps);
		for (int i = 0; i < steps; ++i)
		{
			Move(m_Player, step);
		}
		m_BurstTime -= burstTime;
		float traveled = Distance(m_TrailStart, m_Player.m_Position);
		if (traveled >= 0.9f || (m_BurstTime == 0 && traveled > 0.01f))
		{
			AddEffect(EffectKind::DashTrail, m_TrailStart, m_Player.m_Position, 0.18f);
			m_TrailStart = m_Player.m_Position;
		}
	}
	const bool running = input.m_Run && !input.m_Aim && !IsHealing();
	float walkTime = dt - dodgeTime - burstTime;
	if (walkTime > 0)
	{
		Vec2 movement = MovementDirection(input);
		if (movement.x != 0 || movement.y != 0)
		{
			float speed = input.m_Aim ? 4.8f : running ? 14.0f : StoryWorld::WalkSpeed;
			const Vec2 start = m_Player.m_Position;
			Move(m_Player, Vec2(movement.x * speed * walkTime, movement.y * speed * walkTime));
			if (running)
			{
				m_World.ReportRunningMovement(start, m_Player.m_Position);
			}
		}
	}
	// The camera follows the player through this movement, including a blocked or sliding step.
	m_CurrentInput.m_Target = Vec2(m_Player.m_Position.x + m_CursorOffset.x, m_Player.m_Position.y + m_CursorOffset.y);
	m_Player.m_Facing = Direction(m_Player.m_Position, m_CurrentInput.m_Target);
	// Walk phase advances by distance actually travelled, including along a wall.
	if ((running || dodgeTime > 0 || burstTime > 0) &&
		std::floor(previousStep / 6.2831853f) != std::floor(m_Player.m_WalkPhase / 6.2831853f))
	{
		AddEffect(EffectKind::Dust, previousPosition, m_Player.m_Position, 0.46f);
	}
	if (input.m_Fire)
	{
		Attack(false);
	}
}

void StoryGame::SetCurrentInput(const GameInput& input)
{
	m_CurrentInput = input;
	m_CursorOffset = Vec2(input.m_Target.x - m_Player.m_Position.x, input.m_Target.y - m_Player.m_Position.y);
}

void StoryGame::Update(float dt, const GameInput& input)
{
	SetCurrentInput(input);
	UpdateHealing();
	if (SimulationPaused())
	{
		CancelCanAim();
		return;
	}
	m_NoticeTime = (std::max)(0.0f, m_NoticeTime - dt);
	bool waiting = m_WaitSecondsRemaining > 0;
	if (waiting)
	{
		// Advance one simulation second per update so input and attacks can interrupt the wait.
		dt = 1.0f;
		--m_WaitSecondsRemaining;
	}
	m_Elapsed += dt;
	UpdateEffects(dt);
	m_Player.m_Moving = 0;
	if (!waiting && !m_Finished)
	{
		UpdatePlayer(dt, input);
	}
	bool canInFlight = m_World.ThrownCan().m_TimeLeft > 0;
	m_World.Tick(dt, m_Player.m_Position, !m_Scooter.m_Ridden && IsFirearm(m_Weapon), m_Noise, m_Camera == 0, !m_Finished);
	if (canInFlight && m_World.ThrownCan().m_TimeLeft == 0)
	{
		Vec2 landing = m_World.ThrownCan().m_Landing;
		AddEffect(EffectKind::Dust, landing, landing, 0.45f);
	}
	m_Noise = (std::max)(0.0f, m_Noise - dt);
	SyncWorldVisuals(dt);
	bool attacked = false;
	for (const StoryShot& shot : m_World.Shots())
	{
		const StoryNpc* attacker = m_World.FindByVisual(true, shot.m_GuardIndex);
		const bool brawl = attacker && attacker->m_Role == StoryRole::StreetThug;
		AddEffect(brawl ? EffectKind::Swing : EffectKind::Shot, shot.m_From, shot.m_To, brawl ? 0.28f : 0.18f);
		if (shot.m_TargetNpc >= 0)
		{
			continue;
		}
		attacked = true;
		if (m_Dodge <= 0)
		{
			int power = brawl ? 6 : attacker && attacker->m_Faction == StoryFaction::Smugglers ? 11 :
				attacker && attacker->m_Faction == StoryFaction::Organization ? 7 : 9;
			m_Player.m_Health -= (std::max)(4, power - m_Skills[1]);
			m_Player.m_HitFlash = 0.3f;
			AddEffect(EffectKind::Hit, m_Player.m_Position, m_Player.m_Position, 0.4f);
		}
	}
	if (m_World.NewsSerial() != m_LastNewsSerial)
	{
		const auto news = m_World.RecentPlayerNews(1, m_World.NewsSerial() - m_LastNewsSerial);
		m_LastNewsSerial = m_World.NewsSerial();
		if (!news.empty())
		{
			ShowNotice(KoreanEvent(news.back()));
		}
	}
	if (m_Finished)
	{
		return;
	}
	if (m_Player.m_Health <= 0)
	{
		m_Reload = 0;
		m_ChainWindow = m_BurstTime = 0;
		CancelHealing();
		CancelCanAim();
		m_Finished = true;
		m_WaitSecondsRemaining = 0;
		ShowNotice("부상당했습니다. Enter를 누르면 치료 후 구시가지로 돌아갑니다. 그동안에도 도시는 움직입니다.");
	}
	else if (waiting && attacked)
	{
		m_WaitSecondsRemaining = 0;
		ShowNotice("공격을 받아 대기를 중단했습니다.");
	}
	else if (waiting && m_WaitSecondsRemaining == 0)
	{
		ShowNotice(ClockText(m_World.MinutesOfDay()) + "에 대기를 마쳤습니다.");
	}
}

void StoryGame::Attack(bool nonlethal)
{
	const Weapon weapon = nonlethal ? Weapon::Unarmed : m_Weapon;
	if (!BeginAttack(weapon))
	{
		return;
	}
	const Vec2 direction = Direction(m_Player.m_Position, m_CurrentInput.m_Target);
	const AttackResult result = ResolveAttack(weapon, direction, m_CurrentInput.m_Aim, true);
	if (result.m_HitCamera)
	{
		m_Camera = 2;
		m_World.CameraChanged(true);
		ShowNotice("카메라가 파괴됐습니다. 경비가 총성이 난 곳을 조사할 수 있습니다.");
	}
	for (const AttackHit& targetHit : result.m_Hits)
	{
		const bool guard = targetHit.m_Guard;
		const int hit = targetHit.m_Index;
		const int damage = static_cast<int>(std::round(targetHit.m_Damage));
		m_World.HitPerson(guard, hit, damage, nonlethal, m_Player.m_Position);
		const StoryNpc* npc = m_World.FindByVisual(guard, hit);
		if (!npc || npc->m_Detained || npc->m_Departed) continue;
		Character& target = guard ? m_Enemies[hit] : m_Residents[hit];
		target.m_HitFlash = 0.2f;
		m_HitMarker = 0.2f;
		AddEffect(EffectKind::Hit, target.m_Position, target.m_Position, 0.4f);
		if (target.m_Health > 0 && npc->m_Health <= 0)
		{
			++m_Defeated;
		}
		ShowNotice(guard ? (npc->m_Alert == StoryAlert::Surrendered ? "경비가 항복했습니다. 가까이서 F를 눌러 구속하세요." :
			npc->m_Health <= 0 ? target.m_Name + (npc->m_Regional ? ": 쓰러짐. 곧 증원 병력이 배치됩니다." : ": 쓰러짐.") :
				target.m_Name + ": 피격.") : "주민이 공격당했습니다. 목격자가 신고할 수 있습니다.");
	}
	if (!result.m_Hits.empty()) SyncWorldVisuals();
	if (IsFirearm(weapon))
	{
		m_World.HearGunshot(m_Player.m_Position);
	}
}

void StoryGame::ClaimBagContents()
{
	if (m_BagContentsClaimed)
	{
		return;
	}
	m_BagContentsClaimed = true;
	GrantFirearms(0);
	m_Weapons[static_cast<int>(Weapon::Pistol)].m_Loaded = GetWeaponInfo(Weapon::Pistol).m_MagazineSize;
	AddReserveAmmo(Weapon::Pistol, 12);
}

StoryGame::InteractionTarget StoryGame::SelectInteraction() const
{
	InteractionTarget selected;
	const Vec2 player = m_Player.m_Position;
	const Vec2 cursor(player.x + m_CursorOffset.x, player.y + m_CursorOffset.y);
	std::tuple<bool, float, float> bestRank;
	auto consider = [&](Vec2 position, float height, float radius, float range)
	{
		// Project relative to the ground cursor with the same axes as SceneGraph::Project.
		float dx = cursor.x - position.x;
		float dy = cursor.y - position.y;
		float x = (dx - dy) * 0.70710678f;
		float y = (dx + dy) * 0.70710678f * 0.5372996f;
		float top = height * 0.8433914f;
		float outside = y - (std::max)(0.0f, (std::min)(y, top));
		bool hovered = x * x + outside * outside <= radius * radius;
		float centerY = y - top * 0.5f;
		float score = hovered ? x * x + centerY * centerY : range;
		auto rank = std::make_tuple(!hovered, score, range);
		if (selected.m_Kind != InteractionKind::None && rank >= bestRank)
		{
			return false;
		}
		bestRank = rank;
		return true;
	};

	int can = m_World.NearbyCan(player);
	if (can >= 0)
	{
		Vec2 position = StoryWorld::CanSites[can];
		consider(position, 0.8f, 0.6f, Distance(player, position));
		selected = { InteractionKind::Can, nullptr, { position, 'E', "빈 캔 줍기" } };
	}
	const auto& supplies = m_World.DroppedSupplies();
	for (size_t index = 0; index < supplies.size(); ++index)
	{
		const StorySupply& supply = supplies[index];
		if (m_World.CanCollectSupply(index, player) &&
			consider(supply.m_Position, 0.8f, 0.7f, Distance(player, supply.m_Position)))
		{
			const char* label = supply.m_Kind == StorySupplyKind::Medkit ? "구급약 줍기" : "권총 탄약 줍기";
			selected = { InteractionKind::Supply, nullptr, { supply.m_Position, 'E', label }, index };
		}
	}
	Vec2 facility;
	std::string network = m_World.NetworkPrompt(player, &facility);
	if (!network.empty() && consider(facility, 4.5f, 1.1f, Distance(player, facility)))
	{
		selected = { InteractionKind::Network, nullptr, { facility, 'E', network } };
	}
	float cameraRange = Distance(player, m_CameraActor.m_Position);
	if (m_Camera == 0 && cameraRange < 5 && consider(m_CameraActor.m_Position, 5.5f, 0.8f, cameraRange))
	{
		selected = { InteractionKind::Camera, nullptr, { m_CameraActor.m_Position, 'E', "카메라 끄기" } };
	}
	Vec2 bag = m_World.BagPosition();
	float bagRange = Distance(player, bag);
	if (m_World.BagVisible() && bagRange < 4 && consider(bag, 0.8f, 1.0f, bagRange))
	{
		selected = { InteractionKind::Bag, nullptr, { bag, 'E', "가방 회수" } };
	}
	const Vec2 receipt = CityLayout::Landmarks[3].m_Stop;
	if (m_World.CanInspectCargoReceipt(player) && consider(receipt, 1.0f, 1.0f, Distance(player, receipt)))
	{
		selected = { InteractionKind::Receipt, nullptr, { receipt, 'E', "인수표 조사" } };
	}
	Vec2 stop;
	if (m_World.AtBusStop(player, &stop) && consider(stop, 2.0f, 1.5f, Distance(player, stop)))
	{
		selected = { InteractionKind::BusStop, nullptr, { stop, 'E', "정류장에서 대기" } };
	}
	for (const StoryNpc& npc : m_World.Npcs())
	{
		if (npc.m_Role == StoryRole::StreetThug || npc.m_Health <= 0 || npc.m_Detained || npc.m_Departed || npc.m_Alert == StoryAlert::Hostile ||
			npc.m_Alert == StoryAlert::CallingSupport || npc.m_Alert == StoryAlert::Retreating)
		{
			continue;
		}
		float range = Distance(player, npc.m_Position);
		const std::vector<Character>& group = npc.m_Guard ? m_Enemies : m_Residents;
		if (range >= 5 || npc.m_VisualIndex < 0 || npc.m_VisualIndex >= int(group.size()) ||
			!ClearSight(player, npc.m_Position) || !consider(npc.m_Position, 2.9f, 0.85f, range))
		{
			continue;
		}
		selected = { InteractionKind::Person, &npc, { npc.m_Position, 'E', "대화 — " + group[npc.m_VisualIndex].m_Name } };
		if (npc.m_Alert == StoryAlert::Surrendered)
		{
			selected.m_Hint = { npc.m_Position, 'F', range < 4 ? "항복한 경비 구속" : "가까이 가서 구속" };
		}
	}
	return selected;
}

void StoryGame::Interact()
{
	const InteractionTarget target = SelectInteraction();
	switch (target.m_Kind)
	{
	case InteractionKind::Can:
		if (m_World.PickUpCan(m_Player.m_Position))
		{
			ShowNotice("빈 캔을 주웠습니다. G를 누른 채 겨냥하고 떼면 던집니다. × 표시는 투척 불가, Esc는 취소입니다.");
		}
		return;
	case InteractionKind::Supply:
	{
		const StorySupplyKind kind = m_World.DroppedSupplies()[target.m_SupplyIndex].m_Kind;
		const WeaponAmmo& pistol = AmmoFor(Weapon::Pistol);
		if (kind == StorySupplyKind::PistolAmmo && (!pistol.m_Owned || pistol.m_Reserve >= 999))
		{
			ShowNotice(pistol.m_Owned ? "권총 예비 탄약이 가득 찼습니다." : "권총을 가지고 있어야 탄약을 주울 수 있습니다.");
			return;
		}
		if (kind == StorySupplyKind::Medkit && m_Heals >= 99)
		{
			ShowNotice("구급약이 가득 찼습니다.");
			return;
		}
		if (!m_World.CollectSupply(target.m_SupplyIndex, m_Player.m_Position))
		{
			return;
		}
		if (kind == StorySupplyKind::Medkit)
		{
			++m_Heals;
			ShowNotice("구급약 1개 획득 · Q로 치료");
		}
		else
		{
			const int rounds = (std::min)(12, 999 - pistol.m_Reserve);
			AddReserveAmmo(Weapon::Pistol, rounds);
			ShowNotice("권총 탄약 " + std::to_string(rounds) + "발 획득 · R로 재장전");
		}
		return;
	}
	case InteractionKind::Receipt:
		if (!m_World.InspectCargoReceipt(m_Player.m_Position).empty())
		{
			ShowNotice("부두 인수표를 기록했습니다. J로 야간 하역 장부와 대조하세요.");
		}
		return;
	case InteractionKind::BusStop:
	{
		int now = m_World.MinutesOfDay();
		m_TalkTarget = BusStopMenu;
		m_Options = {
			{ '1', ClockText(now + ShortWaitMinutes) + "까지 기다리기 (15분)" },
			{ '2', ClockText(now + LongWaitMinutes) + "까지 기다리기 (1시간)" },
			{ '4', "그냥 떠나기" }
		};
		m_Choice = true;
		m_Dialogue = "버스 정류장 · 현재 " + ClockText(now);
		return;
	}
	case InteractionKind::Network:
		if (m_World.InteractNetwork(m_Player.m_Position, m_Dialogue))
		{
			m_Dialogue = KoreanEvent(m_Dialogue);
		}
		return;
	case InteractionKind::Camera:
		m_Camera = 1;
		m_World.CameraChanged(false);
		m_Dialogue = "카메라 제어함을 조용히 껐습니다. 마지막 기록에는 허수아비가 도주범으로 등록돼 있습니다.";
		return;
	case InteractionKind::Bag:
		if (m_World.TakeBag(m_Player.m_Position))
		{
			ClaimBagContents();
			m_Dialogue = "가방 안에서 경찰 압수품 기록과 총기를 찾았다.\nC를 눌러 증거 사본을 보낼 상대를 선택하세요. 원본은 계속 보관합니다.";
			SyncWorldVisuals();
		}
		return;
	case InteractionKind::Person:
		if (target.m_Npc->m_Alert == StoryAlert::Surrendered)
		{
			ShowNotice("경비가 항복했습니다. 가까이서 F를 눌러 비살상 구속하세요.");
			return;
		}
		m_TalkTarget = target.m_Npc->m_Id;
		m_Options = m_World.Options(m_TalkTarget);
		if (!m_Options.empty())
		{
			m_Choice = true;
			m_Dialogue = m_World.Greeting(m_TalkTarget);
		}
		return;
	case InteractionKind::None:
		return;
	}
}

void StoryGame::OpenPhone()
{
	m_TalkTarget = -1;
	m_Options = m_World.PhoneOptions();
	m_Choice = true;
	m_Dialogue = m_World.PlayerHasEvidence() ? "연락처 · 증거 사본을 보낼 상대를 선택하세요. 원본은 계속 보관합니다." :
		"연락처 · 전화를 걸 상대를 선택하세요.";
}

void StoryGame::ReturnFromInjury()
{
	m_Finished = false;
	m_Player.m_Position = Vec2(196, 30);
	ParkScooterNearPlayer();
	m_Player.m_Health = MaxHealth();
	m_Player.m_Cooldown = 0;
	m_Reload = m_Dodge = m_DodgeCooldown = m_Noise = 0;
	m_Heals = (std::max)(0, m_Heals - 1);
	for (int step = 0; step < 60; ++step)
	{
		m_World.Tick(1, m_Player.m_Position, false, 0, m_Camera == 0, false);
	}
	m_LastNewsSerial = m_World.NewsSerial();
	SyncWorldVisuals();
	ShowNotice("치료를 받고 구시가지 정류장으로 돌아왔습니다. 그동안 게임 시간으로 10분이 흘렀습니다.");
}

void StoryGame::ReleaseCan(Vec2 target)
{
	if (!AimingCan())
	{
		return;
	}
	CancelCanAim();
	if (ModalOpen() || WeaponWheelOpen() || m_Scooter.m_Ridden || m_WaitSecondsRemaining > 0)
	{
		return;
	}
	if (m_World.ThrowCan(m_Player.m_Position, target))
	{
		ShowNotice("빈 캔을 던졌습니다.");
	}
	else
	{
		ShowNotice("이곳에는 던질 수 없습니다. 빈 캔은 그대로 가지고 있습니다.");
	}
}

void StoryGame::Press(unsigned char key)
{
	Press(key, m_CurrentInput);
}

void StoryGame::Press(unsigned char key, const GameInput& input)
{
	if (WeaponWheelOpen())
	{
		return;
	}
	SetCurrentInput(input);
	if (key == 27 && AimingCan())
	{
		CancelCanAim();
		return;
	}
	if (key == ' ' && IsHealing())
	{
		UpdateHealing();
		CancelHealing();
	}
	if (m_Finished)
	{
		if (key == 13)
		{
			ReturnFromInjury();
		}
		return;
	}
	if (m_WaitSecondsRemaining > 0)
	{
		if (key == 'e' || key == 27)
		{
			m_WaitSecondsRemaining = 0;
			ShowNotice("정류장에서 대기를 중단했습니다.");
		}
		return;
	}
	if (key == 27 && m_Choice && m_TalkTarget == BusStopMenu)
	{
		key = '4';
	}
	if (key == 27)
	{
		CancelHealing();
		m_Paused = !m_Paused;
		return;
	}
	if (m_Paused)
	{
		if (key == 's')
		{
			ShowNotice(SaveGame("story-world.sav") ? "게임을 story-world.sav에 저장했습니다." : "게임을 저장하지 못했습니다.");
		}
		else if (key == 'l')
		{
			ShowNotice(LoadGame("story-world.sav") ? "story-world.sav에서 게임을 불러왔습니다." : "저장 파일을 읽을 수 없습니다. 현재 게임을 계속할 수 있습니다.");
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
			if (key == '4')
			{
				m_TalkTarget = -1;
				m_Choice = false;
				m_Options.clear();
				m_Dialogue.clear();
				return;
			}
			if (m_TalkTarget == BusStopMenu)
			{
				m_TalkTarget = -1;
				m_Choice = false;
				m_Options.clear();
				m_Dialogue.clear();
				int minutes = key == '1' ? ShortWaitMinutes : LongWaitMinutes;
				m_WaitSecondsRemaining = minutes * 60 / StoryWorld::GameSecondsPerSecond;
				m_ChainWindow = m_BurstTime = m_Dodge = 0;
				ShowNotice(ClockText(m_World.MinutesOfDay() + minutes) + "까지 기다립니다.");
				return;
			}
			m_Dialogue = m_TalkTarget < 0 ? m_World.Phone(key) : m_World.Choose(m_TalkTarget, key);
			m_Choice = false;
			m_Options.clear();
			if (m_World.GunIssued() && !AmmoFor(Weapon::Pistol).m_Owned)
			{
				GrantFirearms(GetWeaponInfo(Weapon::Pistol).m_StartingReserve);
				m_Dialogue += "\n권총, SMG, AR, 샷건을 획득했습니다. Tab 길게: 무기 선택.";
			}
			if (m_World.MedicineDelivered() && !m_MedicineRewarded)
			{
				m_MedicineRewarded = true;
				m_Heals += 2;
			}
			if (m_World.PlayerHasEvidence())
			{
				ClaimBagContents();
			}
			SyncWorldVisuals();
		}
		return;
	}
	if (!m_Dialogue.empty())
	{
		if (key == 'c')
		{
			OpenPhone();
			return;
		}
		if (key == 'e' || key == 13)
		{
			m_Dialogue.clear();
			m_TalkTarget = -1;
		}
		return;
	}
	if (key == 'j')
	{
		CancelHealing();
		m_Journal = !m_Journal;
		m_ShowJournalOverview = false;
		return;
	}
	if (m_Journal)
	{
		if (key == 'g' && m_World.CargoComparison())
		{
			m_ShowJournalOverview = !m_ShowJournalOverview;
		}
		return;
	}
	if (key == 'v')
	{
		ToggleScooter();
		if (m_Scooter.m_Ridden)
		{
			CancelCanAim();
			CancelHealing();
		}
		return;
	}
	if (m_Scooter.m_Ridden && key != 'm' && key != 'M')
	{
		if (key == 'e' || key == 'c' || key == 'f') ShowNotice("V로 하차한 후 이용하세요.");
		return;
	}
	if (key == 'm' || key == 'M')
	{
		m_MinimapMode = (m_MinimapMode + 1) % 3;
	}
	else if (key == 'e')
	{
		Interact();
	}
	else if (key == 'c')
	{
		OpenPhone();
	}
	else if (key == 'f')
	{
		const InteractionTarget target = SelectInteraction();
		const StoryNpc* surrendered = target.m_Npc && target.m_Npc->m_Alert == StoryAlert::Surrendered ? target.m_Npc : nullptr;
		if (surrendered && Distance(m_Player.m_Position, surrendered->m_Position) >= 4)
		{
			ShowNotice(target.m_Hint.m_Label);
			return;
		}
		for (int i = 0; i < int(m_Enemies.size()); ++i)
		{
			if (surrendered && i != surrendered->m_VisualIndex)
			{
				continue;
			}
			if (m_Enemies[i].m_Surrender && Distance(m_Player.m_Position, m_Enemies[i].m_Position) < 4 && m_World.SubdueGuard(i))
			{
				SyncWorldVisuals();
				ShowNotice("경비를 구속했습니다. 경비대가 빈 초소를 메워야 합니다.");
				return;
			}
		}
		Attack(true);
	}
	else if (key == 'g' && m_World.CarryingCan())
	{
		m_AimingCan = true;
	}
	else if (key == 'r')
	{
		BeginReload();
	}
	else if (key == 'q')
	{
		BeginHealing();
	}
	else if (key >= '1' && key < '1' + WeaponCount)
	{
		SelectWeaponShortcut(key);
	}
	else if (key == ' ' && (CanChainDash() || m_DodgeCooldown <= 0))
	{
		Vec2 movement = MovementDirection(input);
		if (CanChainDash())
		{
			if (movement.x != 0 || movement.y != 0)
			{
				m_DodgeDirection = movement;
			}
			m_ChainWindow = 0;
			m_BurstTime = 0.32f;
			m_TrailStart = m_Player.m_Position;
			return;
		}
		m_DodgeDirection = movement;
		if (movement.x == 0 && movement.y == 0)
		{
			Vec2 aim = Distance(m_Player.m_Position, input.m_Target) > 0.001f ?
				Direction(m_Player.m_Position, input.m_Target) : m_Player.m_Facing;
			m_DodgeDirection = Vec2(-aim.x, -aim.y);
		}
		m_Dodge = 0.23f;
		m_DodgeCooldown = 1.5f;
	}
}

std::string StoryGame::Objective() const
{
	return ActiveObjective().m_Title;
}

StoryObjective StoryGame::ActiveObjective() const
{
	const int district = m_World.VillageAt(m_Player.m_Position);
	if (district < 0)
	{
		return { "신항 · 자유 탐색" };
	}
	const StoryVillage& village = m_World.Villages()[district];
	const std::string name = KoreanLabel(StoryWorld::VillageName(district));
	const std::string faction = KoreanLabel(StoryWorld::FactionLabel(village.m_Ruler));
	return { name + " · " + faction + (village.AtWar() ?
		" 구역전" : m_World.PlayerRelation(village.m_Ruler) >= 30 ? " 우호" : "") };
}

StoryGame::ActionHint StoryGame::NearbyAction() const
{
	if (ModalOpen() || WeaponWheelOpen())
	{
		return {};
	}
	if (m_WaitSecondsRemaining > 0)
	{
		return { m_Player.m_Position, 'E', "대기 중단" };
	}
	if (m_Scooter.m_Ridden) return {};
	InteractionTarget target = SelectInteraction();
	if (!target.m_Hint.m_Key && NearScooter()) return { m_Scooter.m_Position, 'V', "스쿠터 탑승" };
	if (target.m_Npc && target.m_Hint.m_Key == 'E')
	{
		const auto& group = target.m_Npc->m_Guard ? m_Enemies : m_Residents;
		target.m_Hint.m_Speaker = &group[target.m_Npc->m_VisualIndex];
	}
	return target.m_Hint;
}

std::string StoryGame::Interaction() const
{
	ActionHint hint = NearbyAction();
	return hint.m_Key ? std::string(1, hint.m_Key) + ": " + hint.m_Label : "";
}

Vec2 StoryGame::Target() const
{
	const StoryObjective objective = ActiveObjective();
	return objective.m_Marker ? objective.m_Position : m_Player.m_Position;
}

std::string StoryGame::Clock() const
{
	return ClockText(m_World.MinutesOfDay());
}

std::string StoryGame::TimeAndRelations() const
{
	std::ostringstream text;
	text << Clock()
		<< "  카르마 " << m_World.Karma() << "  조직 " << m_World.Organization() << "  주민 " << m_World.Residents()
		<< "  경비대 " << m_World.Security() << "  경찰 " << m_World.Police();
	return text.str();
}

std::string StoryGame::JournalText() const
{
	std::ostringstream text;
	text << "구역 현황 · 지명도는 시야를 끊고 숨어 있으면 내려갑니다.\n";
	text << "깡패와 싸울 때 구역 경비가 목격하면 우호도 +30부터 내 편, -30 이하면 깡패 편입니다.\n";
	text << "순찰대가 시야를 놓치면 마지막 목격 지점과 옆길을 나눠 수색합니다.\n";
	for (int district = 0; district < StoryWorld::VillageCount; ++district)
	{
		const StoryVillage& zone = m_World.Villages()[district];
		text << KoreanLabel(StoryWorld::VillageName(district)) << " · " << KoreanLabel(StoryWorld::FactionLabel(zone.m_Ruler))
			<< " · 내 우호도 " << m_World.PlayerRelation(zone.m_Ruler)
			<< " · 지명도 " << m_World.Notoriety(zone.m_Ruler) << "/5 · 긴장 " << int(zone.m_Tension);
		if (zone.m_ConflictRival != StoryFaction::Residents)
		{
			text << " · " << (zone.AtWar() ? "구역전 · 배달 우회" : "충돌") << " 상대 " << KoreanLabel(StoryWorld::FactionLabel(zone.m_ConflictRival));
		}
		text << '\n';
	}
	text << "조직 간 관계 · -30 이하는 적대, +30 이상은 동맹\n";
	for (int faction = 1; faction < StoryWorld::FactionCount - 1; ++faction)
	{
		const StoryFaction own = StoryFaction(faction);
		text << KoreanLabel(StoryWorld::FactionLabel(own));
		for (int other = faction + 1; other < StoryWorld::FactionCount; ++other)
		{
			const StoryFaction rival = StoryFaction(other);
			text << "  /  " << KoreanLabel(StoryWorld::FactionLabel(rival)) << ' ' << m_World.FactionRelation(own, rival);
		}
		text << '\n';
	}
	text << "\n최근 사건";
	for (const std::string& event : m_World.RecentPlayerNews(5))
	{
		text << '\n' << KoreanEvent(event);
	}
	return text.str();
}

std::string StoryGame::CaseJournalText() const
{
	std::ostringstream text;
	int residents = 0;
	int security = 0;
	int organization = 0;
	int smugglers = 0;
	int rangers = 0;
	int unionMembers = 0;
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
		else if (npc.m_Faction == StoryFaction::Smugglers)
		{
			++smugglers;
		}
		else if (npc.m_Faction == StoryFaction::Rangers)
		{
			++rangers;
		}
		else if (npc.m_Faction == StoryFaction::Union)
		{
			++unionMembers;
		}
	}
	text << "사건 · 옛 동료를 잃은 급습에서 사라진 압수 무기의 행방을 조사한다.\n"
		<< "현재 목표 · " << Objective() << "\n";
	const std::string evidence = m_World.EvidenceJournal();
	if (!evidence.empty())
	{
		text << "증거 기록 · " << evidence << "\n";
	}
	text << "도시 현황 / " << TimeAndRelations() << "\n" << m_World.Lead() << "\n"
		<< "활동 인원: 주민 " << residents << ", 경비대 " << security << ", 조직 "
		<< organization << ", 밀수단 " << smugglers << ", 순찰대 " << rangers << ", 노동조합 " << unionMembers << "\n"
		<< "카메라: " << (m_Camera == 0 ? "작동 중" : m_Camera == 1 ? "정지됨" : "파괴됨")
		<< "\n소포 배달: " << m_World.ParcelJournalEntry()
		<< "\n약 배달: " << (m_World.MedicineDelivered() ? "완료" : m_World.MedicineStarted() ? "어부에게 전달" : "상점 주인과 대화")
		<< "\n확보한 단서: " << (m_World.PlayerKnowsDriver() ? "모텔의 운전사 / " : "")
		<< (m_World.PlayerKnowsCamera() ? "도로변 카메라 / " : "")
		<< (m_World.PlayerKnowsLedger() ? "부두 화물 장부 / " : "");
	if (m_World.PlayerKnowsLedger())
	{
		text << "\n" << m_World.CargoJournal();
	}
	text << "\n시민과 각 세력은 다섯 지구에서 각자의 일과를 보냅니다."
		<< "\n전화 중계기와 도로 검문소에서 E를 눌러 통신과 통행을 제어할 수 있습니다."
		<< "\n지역 순찰대와 대화해 휴전이나 세력 간 협정을 맺을 수 있습니다."
		<< "\n최근 사건";
	for (const std::string& event : m_World.RecentPlayerNews(5))
	{
		text << "\n" << KoreanEvent(event);
	}
	return text.str();
}

const Character* StoryGame::DialogueSpeaker() const
{
	const StoryNpc* npc = m_TalkTarget >= 0 ? m_World.Find(m_TalkTarget) : nullptr;
	if (!npc)
	{
		return nullptr;
	}
	const auto& characters = npc->m_Guard ? m_Enemies : m_Residents;
	return npc->m_VisualIndex >= 0 && npc->m_VisualIndex < int(characters.size()) ? &characters[npc->m_VisualIndex] : nullptr;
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
	const std::string destination(path);
	const size_t slash = destination.find_last_of("\\/");
	const std::string directory = slash == std::string::npos ? "." : destination.substr(0, slash + 1);
	char temporary[MAX_PATH] = {};
	if (!GetTempFileNameA(directory.c_str(), "shg", 0, temporary))
	{
		return false;
	}
	std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
	if (!output)
	{
		DeleteFileA(temporary);
		return false;
	}
	output << std::setprecision(9) << "STORYGAME 8\n";
	output << m_Player.m_Position.x << ' ' << m_Player.m_Position.y << ' ' << m_Player.m_Health << ' '
		<< m_Elapsed << ' ' << static_cast<int>(m_Weapon) << ' ' << m_Heals << ' '
		<< m_Camera << ' ' << m_MedicineRewarded << ' ' << m_BagContentsClaimed << '\n';
	for (int i = 0; i < WeaponCount; ++i)
	{
		if (IsFirearm(static_cast<Weapon>(i)))
		{
			const WeaponAmmo& ammo = m_Weapons[i];
			output << ammo.m_Owned << ' ' << ammo.m_Loaded << ' ' << ammo.m_Reserve << '\n';
		}
	}
	output << m_Scooter.m_Position.x << ' ' << m_Scooter.m_Position.y << ' ' << m_Scooter.m_Heading << ' ' << m_Scooter.m_Ridden << '\n';
	const bool serialized = m_World.Save(output);
	output.close();
	if (serialized && output && MoveFileExA(temporary, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
	{
		return true;
	}
	DeleteFileA(temporary);
	return false;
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
	WeaponAmmo legacyPistol;
	std::array<WeaponAmmo, WeaponCount> inventory = {};
	inventory[static_cast<int>(Weapon::Unarmed)].m_Owned = true;
	inventory[static_cast<int>(Weapon::Bat)].m_Owned = true;
	int heals = 0;
	int camera = 0;
	bool medicineRewarded = false;
	bool bagContentsClaimed = false;
	if (!(input >> title >> version >> x >> y >> health >> elapsed >> weapon) ||
		title != "STORYGAME" || version < 4 || version > 8 || health <= 0 || health > 100 ||
		weapon < 0 || weapon >= WeaponCount || (version == 4 && weapon > static_cast<int>(Weapon::Bat)) ||
		!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(elapsed) || elapsed < 0 ||
		x < 3 || x > MapWidth() - 3 || y < 3 || y > MapHeight() - 3)
	{
		return false;
	}
	if (version == 4 && (!(input >> legacyPistol.m_Loaded >> legacyPistol.m_Reserve) ||
		legacyPistol.m_Loaded < 0 || legacyPistol.m_Loaded > GetWeaponInfo(Weapon::Pistol).m_MagazineSize || legacyPistol.m_Reserve < 0))
	{
		return false;
	}
	if (!(input >> heals >> camera >> medicineRewarded >> bagContentsClaimed) || heals < 0 || camera < 0 || camera > 2)
	{
		return false;
	}
	if (version >= 5)
	{
		for (int i = 0; i < WeaponCount; ++i)
		{
			const Weapon slot = static_cast<Weapon>(i);
			if (!IsFirearm(slot))
			{
				continue;
			}
			WeaponAmmo& ammo = inventory[i];
			if (!(input >> ammo.m_Owned >> ammo.m_Loaded >> ammo.m_Reserve) ||
				ammo.m_Loaded < 0 || ammo.m_Loaded > GetWeaponInfo(slot).m_MagazineSize || ammo.m_Reserve < 0 ||
				(!ammo.m_Owned && (ammo.m_Loaded > 0 || ammo.m_Reserve > 0)))
			{
				return false;
			}
		}
		if (!inventory[weapon].m_Owned)
		{
			return false;
		}
	}
	int nextGate = -1;
	float runTime = 0;
	float bestRun = 0;
	// Version 6 stored a timed run before the world block. Consume it when loading old saves.
	if (version == 6 && (!(input >> nextGate >> runTime >> bestRun) ||
		nextGate < -1 || nextGate >= 5 || !std::isfinite(runTime) || runTime < 0 ||
		!std::isfinite(bestRun) || bestRun < 0))
	{
		return false;
	}
	ScooterState scooter;
	if (version >= 8 && (!(input >> scooter.m_Position.x >> scooter.m_Position.y >> scooter.m_Heading >> scooter.m_Ridden) ||
		!std::isfinite(scooter.m_Position.x) || !std::isfinite(scooter.m_Position.y) || !std::isfinite(scooter.m_Heading) ||
		!ScooterFits(scooter.m_Position, scooter.m_Heading) || (scooter.m_Ridden && Distance(Vec2(x, y), scooter.m_Position) > 0.01f)))
	{
		return false;
	}
	StoryWorld restored;
	PopulateStoryWorld(restored);
	if (!restored.Load(input))
	{
		return false;
	}
	restored.EnableFreeRoam(false);
	restored.PopulateStreetThugs();
	ResetStoryActors();
	m_World = std::move(restored);
	ResetStorySession();
	m_Player.m_Position = m_World.RestoredPlayerPosition(Vec2(x, y));
	if (version >= 8)
	{
		m_Scooter = scooter;
		if (m_Scooter.m_Ridden)
		{
			m_Player.m_Position = scooter.m_Position;
			m_Player.m_Facing = Vec2(std::cos(scooter.m_Heading), std::sin(scooter.m_Heading));
		}
	}
	else
	{
		ParkScooterNearPlayer();
	}
	m_Player.m_Health = health;
	m_Elapsed = elapsed;
	if (version >= 5)
	{
		m_Weapons = inventory;
	}
	else if (m_World.GunIssued() || bagContentsClaimed || weapon == static_cast<int>(Weapon::Pistol) ||
		legacyPistol.m_Loaded > 0 || legacyPistol.m_Reserve > 0)
	{
		GrantFirearms(0);
		legacyPistol.m_Owned = true;
		m_Weapons[static_cast<int>(Weapon::Pistol)] = legacyPistol;
	}
	EquipWeapon(static_cast<Weapon>(weapon));
	m_PreviousWeapon = m_Weapon;
	m_Heals = heals;
	m_Camera = camera;
	m_MedicineRewarded = medicineRewarded;
	m_BagContentsClaimed = bagContentsClaimed;
	m_LastNewsSerial = m_World.NewsSerial();
	SyncWorldVisuals();
	return true;
}
