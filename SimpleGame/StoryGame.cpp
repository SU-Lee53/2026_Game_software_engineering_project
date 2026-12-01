#include "stdafx.h"
#include "StoryGame.h"
#include "KoreanText.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <utility>

namespace
{
	constexpr int BusStopMenu = -2;
	constexpr int ShortWaitMinutes = 15;
	constexpr int LongWaitMinutes = 60;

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
	m_World.PopulateRegion();
	for (const StoryNpc& npc : m_World.Npcs())
	{
		if (npc.m_Guard && npc.m_VisualIndex >= int(m_Enemies.size()))
		{
			Character guard;
			guard.m_Position = guard.m_Home = npc.m_Position;
			std::string assignment = StoryWorld::DutyName(npc);
			std::replace(assignment.begin(), assignment.end(), '_', ' ');
			guard.m_Name = KoreanLabel(StoryWorld::FactionLabel(npc.m_Faction)) + " / " + KoreanLabel(assignment);
			m_Enemies.push_back(guard);
		}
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
	m_WaitSecondsRemaining = 0;
	m_MedicineRewarded = false;
	m_BagContentsClaimed = false;
	m_LastNewsSerial = m_World.NewsSerial();
	ShowNotice("신항, 오전 8시. 사람들은 저마다의 일과를 시작합니다.");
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
		view.m_PhoneCall = npc.m_PhonePoseTime > 0;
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

void StoryGame::UpdatePlayer(float dt, const GameInput& input)
{
	float horizontal = float(input.m_Keys['d']) - float(input.m_Keys['a']);
	float vertical = float(input.m_Keys['w']) - float(input.m_Keys['s']);
	Vec2 movement(horizontal + vertical, vertical - horizontal);
	float magnitude = std::sqrt(movement.x * movement.x + movement.y * movement.y);
	if (magnitude > 0.001f)
	{
		float speed = m_Dodge > 0 ? 25.0f : input.m_Aim ? 4.8f : input.m_Run ? 14.0f : StoryWorld::WalkSpeed;
		Move(m_Player, Vec2(movement.x / magnitude * speed * dt, movement.y / magnitude * speed * dt));
	}
	m_Player.m_Facing = Direction(m_Player.m_Position, input.m_Target);
	if (input.m_Fire)
	{
		Attack(false);
	}
}

void StoryGame::Update(float dt, const GameInput& input)
{
	m_CurrentInput = input;
	if (m_Paused || m_Journal || m_Choice || m_Finished || !m_Dialogue.empty())
	{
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
	if (!waiting)
	{
		UpdatePlayer(dt, input);
	}
	m_World.Tick(dt, m_Player.m_Position, m_Weapon == 1, m_Noise, m_Camera == 0);
	m_Noise = (std::max)(0.0f, m_Noise - dt);
	SyncWorldVisuals();
	bool attacked = false;
	for (const StoryShot& shot : m_World.Shots())
	{
		AddEffect(EffectKind::Shot, shot.m_From, shot.m_To, 0.18f);
		if (shot.m_TargetNpc >= 0)
		{
			continue;
		}
		attacked = true;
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
	if (m_World.NewsSerial() != m_LastNewsSerial)
	{
		const auto news = m_World.RecentPlayerNews(1, m_World.NewsSerial() - m_LastNewsSerial);
		m_LastNewsSerial = m_World.NewsSerial();
		if (!news.empty())
		{
			ShowNotice(KoreanEvent(news.back()));
		}
	}
	if (m_Player.m_Health <= 0)
	{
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
	if (m_Player.m_Cooldown > 0 || m_Reload > 0)
	{
		return;
	}
	bool pistol = m_Weapon == 1 && !nonlethal;
	if (pistol && m_Ammo == 0)
	{
		ShowNotice("탄창이 비었습니다. R: 재장전, 1: 맨손, F: 비살상 공격.");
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
		ShowNotice("카메라가 파괴됐습니다. 경비가 총성이 난 곳을 조사할 수 있습니다.");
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
		ShowNotice(guard ? (target.m_Surrender ? "경비가 항복했습니다. 가까이서 F를 눌러 구속하세요." :
			target.m_Health <= 0 ? target.m_Name + (m_World.FindByVisual(true, hit)->m_Regional ? ": 쓰러짐. 곧 증원 병력이 배치됩니다." : ": 쓰러짐.") :
				target.m_Name + ": 피격.") : "주민이 공격당했습니다. 목격자가 신고할 수 있습니다.");
	}
	if (pistol)
	{
		m_World.HearGunshot(m_Player.m_Position);
	}
}

void StoryGame::Interact()
{
	m_Dialogue = m_World.InspectCargoReceipt(m_Player.m_Position);
	if (!m_Dialogue.empty())
	{
		return;
	}
	if (m_World.InteractNetwork(m_Player.m_Position, m_Dialogue))
	{
		m_Dialogue = KoreanEvent(m_Dialogue);
		return;
	}
	if (m_Camera == 0 && Distance(m_Player.m_Position, m_CameraActor.m_Position) < 5)
	{
		m_Camera = 1;
		m_World.CameraChanged(false);
		m_Dialogue = "카메라 제어함을 조용히 껐습니다. 마지막 기록에는 허수아비가 도주범으로 등록돼 있습니다.";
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
			m_Dialogue = "가방 안에 권총과 예전에 맡았던 사건의 경찰 증거 드라이브가 들어 있습니다. C로 연락처를 엽니다.";
			SyncWorldVisuals();
		}
		return;
	}
	if (m_World.AtBusStop(m_Player.m_Position))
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
	const StoryNpc* npc = NearestSpeaker();
	if (!npc)
	{
		return;
	}
	if (npc->m_Alert == StoryAlert::Surrendered)
	{
		ShowNotice("경비가 항복했습니다. 가까이서 F를 눌러 비살상 구속하세요.");
		return;
	}
	m_Options = m_World.Options(npc->m_Id);
	if (!m_Options.empty())
	{
		m_TalkTarget = npc->m_Id;
		m_Choice = true;
		m_Dialogue = m_World.Greeting(m_TalkTarget);
	}
}

void StoryGame::OpenPhone()
{
	m_TalkTarget = -1;
	m_Options = m_World.PhoneOptions();
	m_Choice = true;
	m_Dialogue = "연락처. 상대에게 증거 사본을 보내고 원본 드라이브는 계속 보관합니다.";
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
	ShowNotice("치료를 받고 구시가지 정류장으로 돌아왔습니다. 그동안 게임 시간으로 10분이 흘렀습니다.");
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
			ShowNotice(LoadGame("story-world.sav") ? "story-world.sav에서 게임을 불러왔습니다." : "불러올 수 있는 스토리 저장 파일이 없습니다.");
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
			if (m_TalkTarget == BusStopMenu)
			{
				m_TalkTarget = -1;
				m_Choice = false;
				m_Options.clear();
				m_Dialogue.clear();
				if (key != '4')
				{
					int minutes = key == '1' ? ShortWaitMinutes : LongWaitMinutes;
					m_WaitSecondsRemaining = minutes * 60 / StoryWorld::GameSecondsPerSecond;
					ShowNotice(ClockText(m_World.MinutesOfDay() + minutes) + "까지 기다립니다.");
				}
				return;
			}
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
			m_TalkTarget = -1;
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
		int guard = SubduableGuard();
		if (guard >= 0 && m_World.SubdueGuard(guard))
		{
			SyncWorldVisuals();
			ShowNotice("경비를 구속했습니다. 경비대가 빈 초소를 메워야 합니다.");
			return;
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
			ShowNotice("권총이 없습니다. 정비공에게 부탁하거나 가방을 회수하세요.");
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
	return m_World.Lead(true);
}

int StoryGame::SubduableGuard() const
{
	for (int i = 0; i < int(m_Enemies.size()); ++i)
	{
		if (m_Enemies[i].m_Surrender && Distance(m_Player.m_Position, m_Enemies[i].m_Position) < 4)
		{
			return i;
		}
	}
	return -1;
}

const StoryNpc* StoryGame::NearestSpeaker() const
{
	const StoryNpc* nearest = nullptr;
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
			nearest = &npc;
		}
	}
	return nearest;
}

StoryGame::ActionHint StoryGame::NearbyAction() const
{
	Vec2 position = m_Player.m_Position;
	if (m_WaitSecondsRemaining > 0)
	{
		return { position, 'E', "대기 중단" };
	}
	if (m_World.CanInspectCargoReceipt(position))
	{
		return { position, 'E', "인수표 조사" };
	}
	const std::string network = m_World.NetworkPrompt(position);
	if (!network.empty())
	{
		return { position, 'E', network };
	}
	if (m_Camera == 0 && Distance(position, m_CameraActor.m_Position) < 5)
	{
		return { m_CameraActor.m_Position, 'E', "카메라 끄기" };
	}
	if (m_World.BagVisible() && Distance(position, m_World.BagPosition()) < 4)
	{
		return { m_World.BagPosition(), 'E', "가방 회수" };
	}
	if (m_World.AtBusStop(position))
	{
		return { position, 'E', "정류장에서 대기" };
	}
	const StoryNpc* npc = NearestSpeaker();
	if (npc)
	{
		if (npc->m_Alert == StoryAlert::Surrendered)
		{
			int guard = SubduableGuard();
			if (guard >= 0)
			{
				return { m_Enemies[guard].m_Position, 'F', "구속" };
			}
			return { position, 0, "" };
		}
		return { npc->m_Position, 'E', "대화" };
	}
	return { position, 0, "" };
}

std::string StoryGame::Interaction() const
{
	ActionHint hint = NearbyAction();
	return hint.m_Key ? std::string(1, hint.m_Key) + ": " + hint.m_Label : "";
}

Vec2 StoryGame::Target() const
{
	if (m_World.PlayerHasEvidence())
	{
		return m_Residents[24].m_Position;
	}
	return m_World.PlayerKnowsBag() ? m_World.BagLeadPosition() : m_Residents[0].m_Home;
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
		else
		{
			++unionMembers;
		}
	}
	text << "도시 현황 / " << TimeAndRelations() << "\n" << m_World.Lead() << "\n"
		<< "활동 인원: 주민 " << residents << ", 경비대 " << security << ", 조직 "
		<< organization << ", 밀수단 " << smugglers << ", 순찰대 " << rangers << ", 노동조합 " << unionMembers << "\n"
		<< "카메라: " << (m_Camera == 0 ? "작동 중" : m_Camera == 1 ? "정지됨" : "파괴됨")
		<< "\n약 배달: " << (m_World.MedicineDelivered() ? "완료" : m_World.MedicineStarted() ? "어부에게 전달" : "상점 주인과 대화")
		<< "\n확보한 단서: " << (m_World.PlayerKnowsDriver() ? "모텔의 운전사 / " : "")
		<< (m_World.PlayerKnowsCamera() ? "도로변 카메라 / " : "")
		<< (m_World.PlayerKnowsLedger() ? "부두 화물 장부 / " : "");
	if (m_World.PlayerKnowsLedger())
	{
		text << "\n" << m_World.CargoJournal();
	}
	text << "\n도시에는 5개 지구에 주민이 20명씩 있고, 세력 인원 100명이 돌아다닙니다."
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
		x < 4 || x > MapWidth() - 4 || y < 4 || y > MapHeight() - 4)
	{
		return false;
	}
	StartNewGame();
	if (!m_World.Load(input))
	{
		StartNewGame();
		return false;
	}
	m_Player.m_Position = m_World.RestoredPlayerPosition(Vec2(x, y));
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
