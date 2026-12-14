#include "stdafx.h"
#include "Renderer.h"
#include "KoreanText.h"
#include "StoryGame.h"
#include "CityLayout.h"
#include "WorldAssets.h"
#include "ProfileLog.h"
#include <algorithm>
#include <sstream>
#include <iomanip>
#include <cmath>

void Renderer::Panel(float x, float y, float width, float height)
{
	Tint(0.035f, 0.055f, 0.075f, 0.94f);
	HudRect(x, y, width, height);
}

void Renderer::HudRect(float x, float y, float width, float height)
{
	BeginMesh(Primitive::Quads);
	Vertex(x, y);
	Vertex(x + width, y);
	Vertex(x + width, y + height);
	Vertex(x, y + height);
	SubmitMesh();
}

void Renderer::WeaponWheel(const TutorialGame& game)
{
	const float centerX = m_WindowSizeX * 0.5f;
	const float centerY = m_WindowSizeY * 0.5f;
	const float outer = (std::min)(m_WindowSizeX, m_WindowSizeY) * WeaponWheelOuterScale;
	const float inner = outer * WeaponWheelInnerRatio;
	const float iconRadius = (outer + inner) * 0.5f;
	const Weapon selection = game.WeaponWheelSelection();
	const Weapon equipped = game.EquippedWeapon();
	UseMaterial(-1);
	Tint(0.015f, 0.023f, 0.031f, 0.61f);
	BeginMesh(Primitive::Quads);
	Vertex(0, 0);
	Vertex(float(m_WindowSizeX), 0);
	Vertex(float(m_WindowSizeX), float(m_WindowSizeY));
	Vertex(0, float(m_WindowSizeY));
	SubmitMesh();

	const auto point = [&](float angle, float radius)
	{
		Vertex(centerX + std::sin(angle) * radius, centerY - std::cos(angle) * radius);
	};
	const auto band = [&](float angle, float startRadius, float endRadius)
	{
		constexpr int segments = 20;
		constexpr float halfSweep = WeaponSlotAngle * 0.5f - 0.022f;
		BeginMesh(Primitive::Strip);
		for (int i = 0; i <= segments; ++i)
		{
			const float a = angle - halfSweep + 2 * halfSweep * i / segments;
			point(a, startRadius);
			point(a, endRadius);
		}
		SubmitMesh();
	};

	for (int i = 0; i < WeaponCount; ++i)
	{
		const Weapon weapon = static_cast<Weapon>(i);
		const bool owned = game.AmmoFor(weapon).m_Owned;
		const bool focused = weapon == selection;
		const float angle = i * WeaponSlotAngle;
		if (focused && owned)
		{
			Tint(0.13f, 0.4f, 0.48f, 0.96f);
		}
		else if (focused)
		{
			Tint(0.30f, 0.25f, 0.18f, 0.94f);
		}
		else
		{
			Tint(0.075f, 0.105f, 0.13f, owned ? 0.93f : 0.76f);
		}
		band(angle, inner, outer);
		if (weapon == equipped)
		{
			Tint(0.55f, 0.92f, 0.97f);
			band(angle, outer - 3, outer);
		}
		else if (focused)
		{
			Tint(owned ? 0.72f : 0.85f, owned ? 0.93f : 0.65f, owned ? 1.0f : 0.37f);
			band(angle, outer - 3, outer);
		}
	}

	const auto centeredText = [&](float x, float y, const std::string& text, float r, float g, float b)
	{
		Text(x - m_TextFont.Measure(text) * 0.5f, y, text, r, g, b);
	};
	// Atlas cells run left to right, then top to bottom.
	constexpr int cells[WeaponCount] = { 5, 0, 1, 2, 3, 4 };
	for (int i = 0; i < WeaponCount; ++i)
	{
		const Weapon weapon = static_cast<Weapon>(i);
		const bool owned = game.AmmoFor(weapon).m_Owned;
		const float angle = i * WeaponSlotAngle;
		const float x = centerX + std::sin(angle) * iconRadius;
		const float y = centerY - std::cos(angle) * iconRadius;
		const float brightness = owned ? 0.96f : 0.55f;
		std::string label = std::to_string(i + 1);
		if (m_WeaponIcons)
		{
			const float u = (cells[i] % 2) * 0.5f;
			const float v = (cells[i] / 2) / 3.0f;
			const float right = u + 0.5f;
			const float bottom = v + 1.0f / 3;
			const float halfWidth = outer * 0.32f;
			const float halfHeight = halfWidth * (2.0f / 3);
			const float iconY = y - outer * 0.036f;
			m_Texture = m_WeaponIcons;
			Tint(brightness, brightness, brightness, owned ? 1.0f : 0.62f);
			BeginMesh(Primitive::Quads);
			Uv(u, v);
			Vertex(x - halfWidth, iconY - halfHeight);
			Uv(right, v);
			Vertex(x + halfWidth, iconY - halfHeight);
			Uv(right, bottom);
			Vertex(x + halfWidth, iconY + halfHeight);
			Uv(u, bottom);
			Vertex(x - halfWidth, iconY + halfHeight);
			SubmitMesh();
			UseMaterial(-1);
		}
		else
		{
			label += " ";
			label += GetWeaponInfo(weapon).m_Name;
		}
		centeredText(x, y + (m_WeaponIcons ? outer * 0.19f : 6), label, brightness, brightness, brightness);
	}

	UseMaterial(-1);
	Tint(0.035f, 0.051f, 0.07f, 0.97f);
	BeginMesh(Primitive::Fan);
	Vertex(centerX, centerY);
	for (int i = 0; i <= 60; ++i)
	{
		point(i * WeaponSlotAngle / 10, inner - 4);
	}
	SubmitMesh();
	const WeaponAmmo& ammo = game.AmmoFor(selection);
	centeredText(centerX, centerY - 3, GetWeaponInfo(selection).m_Name, 0.94f, 0.98f, 1);
	if (!ammo.m_Owned)
	{
		centeredText(centerX, centerY + 23, "미획득", 0.91f, 0.72f, 0.49f);
	}
	else if (IsFirearm(selection))
	{
		centeredText(centerX, centerY + 23, std::to_string(ammo.m_Loaded) + " / " + std::to_string(ammo.m_Reserve),
			0.63f, 0.87f, 0.92f);
	}
	else if (selection == equipped)
	{
		centeredText(centerX, centerY + 23, "장착 중", 0.63f, 0.87f, 0.92f);
	}
	centeredText(centerX, centerY + outer + 29, "Tab 떼기: 장착   Esc: 취소", 0.86f, 0.9f, 0.93f);
}

Vec2 Renderer::GroundToScreen(Vec2 point, Vec2 player) const
{
	const Vec2 center = CameraCenter(player);
	const Vec2 delta(point.x - center.x, point.y - center.y);
	const float scale = CameraScale() * 0.7071068f;
	return Vec2(m_WindowSizeX * 0.5f + (delta.x - delta.y) * scale,
		m_WindowSizeY * 0.5f - (delta.x + delta.y) * 0.5372996f * scale);
}

void Renderer::DrawCanLanding(const StoryGame& story, Vec2 target)
{
	Vec2 landing;
	const bool clear = story.World().CanLandAt(story.m_Player.m_Position, target, landing);
	const Vec2 p = GroundToScreen(landing, story.m_Player.m_Position);
	StrokeWidth(3);
	BeginMesh(Primitive::Lines);
	if (clear)
	{
		Tint(0.35f, 1.0f, 0.72f);
		for (int i = 0; i < 32; ++i)
		{
			for (int end = 0; end < 2; ++end)
			{
				const float angle = (i + end) * 6.2831853f / 32;
				Vertex(p.x + 14 * std::cos(angle), p.y + 8 * std::sin(angle));
			}
		}
	}
	else
	{
		Tint(1, 0.45f, 0.32f);
		Vertex(p.x - 7, p.y - 7); Vertex(p.x + 7, p.y + 7);
		Vertex(p.x - 7, p.y + 7); Vertex(p.x + 7, p.y - 7);
	}
	SubmitMesh();
	StrokeWidth(1);
}

void Renderer::DrawClueMarker(Vec2 player, const StoryObjective& objective)
{
	const Vec2 center(m_WindowSizeX * 0.5f, m_WindowSizeY * 0.5f);
	// Leave room for the marker beside the window edges and between the HUD panels.
	const Vec2 halfExtent(center.x - 12, center.y - 158);
	if (halfExtent.x <= 0 || halfExtent.y <= 0)
	{
		return;
	}

	Vec2 tip = GroundToScreen(objective.m_Position, player);
	const Vec2 offset(tip.x - center.x, tip.y - center.y);
	const float edgeRatio = (std::max)(std::abs(offset.x) / halfExtent.x, std::abs(offset.y) / halfExtent.y);
	Vec2 direction(0, 1);
	if (edgeRatio > 1)
	{
		// Intersect the ray from the screen center with the marker bounds.
		tip = Vec2(center.x + offset.x / edgeRatio, center.y + offset.y / edgeRatio);
		const float length = std::hypot(offset.x, offset.y);
		direction = Vec2(offset.x / length, offset.y / length);
	}

	const Vec2 base(tip.x - 11 * direction.x, tip.y - 11 * direction.y);
	const Vec2 side(-5 * direction.y, 5 * direction.x);
	UseMaterial(-1);
	Tint(1, 0.8f, 0.3f);
	BeginMesh(Primitive::Fan);
	Vertex(tip.x, tip.y);
	Vertex(base.x + side.x, base.y + side.y);
	Vertex(base.x - side.x, base.y - side.y);
	SubmitMesh();

	const std::string label = objective.m_Marker;
	const float labelWidth = m_TextFont.Measure(label);
	float labelX = tip.x + 14;
	if (labelX + labelWidth > m_WindowSizeX - 4)
	{
		labelX = tip.x - 14 - labelWidth;
	}
	if (labelX >= 4)
	{
		DrawLabel(labelX, tip.y, 0, label);
	}
}

void Renderer::Hud(const TutorialGame& game, bool aiming, const StoryGame::ActionHint& hint)
{
	ProfileLog::Scope profile("render.hud");
	if (game.WeaponWheelOpen())
	{
		WeaponWheel(game);
		return;
	}
	const Weapon weapon = game.EquippedWeapon();
	const WeaponAmmo& ammo = game.AmmoFor(weapon);
	const std::string ammoText = IsFirearm(weapon) ?
		"   탄약 " + std::to_string(ammo.m_Loaded) + "/" + std::to_string(ammo.m_Reserve) : "";
	float scale = CameraScale();
	if (game.IsStoryMode())
	{
		const StoryGame& story = static_cast<const StoryGame&>(game);
		if (!story.m_Journal && !story.m_Paused && !story.m_Choice && !story.m_Finished && story.m_Dialogue.empty())
		{
			ExplorationHud(story, hint);
			return;
		}
		if (!story.m_Finished && !story.m_Paused && !story.m_Dialogue.empty())
		{
			if (const Character* speaker = story.DialogueSpeaker())
			{
				DialogueHud(story, *speaker);
				return;
			}
		}
		const CargoManifest* cargo = story.m_Journal ? story.World().CargoComparison() : nullptr;
		if (cargo && !story.ShowingJournalOverview() && !story.m_Paused && !story.m_Finished && !story.m_Choice && story.m_Dialogue.empty())
		{
			CargoJournalHud(*cargo);
			return;
		}
		Panel(24, 140, float(m_WindowSizeX - 48), float(m_WindowSizeY - 270));
		if (story.m_Finished)
		{
			Text(44, 171, "부상", 1, 0.78f, 0.4f);
			Text(44, 209, "부상 중에도 도시는 계속 움직입니다.\nEnter: 치료 후 구시가지로 돌아갑니다. 치료에 게임 시간 10분이 더 걸립니다.");
		}
		else if (story.m_Paused)
		{
			Text(44, 171, "일시 정지 / Esc: 계속   S: 저장   L: 불러오기   N: 새 게임", 1, 0.78f, 0.4f);
			Text(44, 210, "WASD: 이동   Shift: 달리기   V: 스쿠터 승하차   Space: 회피 · 청록 고리에서 한 번 더 누르면 가속\nE: 상호작용   C: 연락처   J: 일지\n마우스 왼쪽: 공격   오른쪽: 정밀 조준   F: 비살상 제압·구속\nTab 짧게: 직전 무기   길게: 무기 휠   R: 재장전\nQ를 일찍 떼면 체력 +45, 1.2초간 누르면 +65 (구급약 1개)\n치료 중 걷기 가능 · Space로 취소하면 구급약 보존\n1: 맨손   2: 권총   3: 야구방망이   4: SMG   5: AR   6: 샷건\n마우스 휠: 화면 확대·축소   F1: 월드 모니터 열기");
			if (story.HasNotice())
			{
				Text(44, 410, story.m_Message);
			}
		}
		else if (story.m_Choice)
		{
			Text(44, 171, story.m_Dialogue, 1, 0.78f, 0.4f);
			Text(44, 255, story.OptionText());
		}
		else if (!story.m_Dialogue.empty())
		{
			Text(44, 178, story.m_Dialogue);
			Text(44, 330, "E / Enter: 계속");
		}
		else
		{
			Text(44, 171, cargo ? "도시 현황 / G: 화물 기록 대조   J: 닫기" : "도시 현황 / J: 닫기", 1, 0.78f, 0.4f);
			Text(44, 205, story.ShowingJournalOverview() ? story.CaseJournalText() : story.JournalText());
		}
		return;
	}
	Panel(12, 12, float(m_WindowSizeX - 24), 130);
	Text(26, 34, game.m_FirstLevel ? "신항 / 레벨 1 — 사냥터" : "신항 외곽 / 저수지의 가방", 0.95f, 0.72f, 0.36f);
	Text(26, 58, game.Objective());
	std::ostringstream status;
	status << "체력 " << game.m_Player.m_Health << "/" << game.MaxHealth() << "   " << GetWeaponInfo(weapon).m_Name
		<< ammoText << "   구급약 " << game.m_Heals
		<< "   레벨 " << game.m_Level << "   경험치 " << game.m_Xp << "/" << game.NextLevelXp() << "   " << int(game.m_Elapsed) / 60 << ":" << (int(game.m_Elapsed) % 60 < 10 ? "0" : "") << int(game.m_Elapsed) % 60;
	Text(26, 82, status.str());
	Text(26, 104, game.m_Reload > 0 ? "재장전 중…" : aiming ? "정밀 조준 / 이동 속도 감소" : game.m_FirstLevel ? "Tab: 무기   J: 능력치 (" + std::to_string(game.m_Points) + "점)   Esc: 일시 정지" : "Tab: 무기   J: 일지   Esc: 일시 정지", 0.5f, 0.75f, 0.78f);
	std::ostringstream performance;
	performance << "FPS: ";
	if (m_Fps > 0)
	{
		performance << std::fixed << std::setprecision(1) << m_Fps;
	}
	else
	{
		performance << "--";
	}
	performance << "   드로우 콜(직전 프레임) ";
	if (m_HasFrame)
	{
		performance << m_LastDrawCalls + m_LastTextDrawCalls
			<< "   도형 " << m_LastDrawCalls << "   텍스트 " << m_LastTextDrawCalls;
	}
	else
	{
		performance << "--";
	}
	Text(26, 128, performance.str(), 0.65f, 0.9f, 0.65f);
	Panel(12, float(m_WindowSizeY - 113), float(m_WindowSizeX - 24), 101);
	Text(26, float(m_WindowSizeY - 90), game.Interaction(), 1, 0.8f, 0.4f);
	Text(26, float(m_WindowSizeY - 62), game.m_Message);
	Vec2 target = game.Target();
	const Vec2 cameraCenter = CameraCenter(game.m_Player.m_Position);
	Vec2 delta(target.x - cameraCenter.x, target.y - cameraCenter.y);
	float sx = m_WindowSizeX * 0.5f + (delta.x - delta.y) * 0.7071068f * scale;
	float sy = m_WindowSizeY * 0.5f - (delta.x + delta.y) * 0.7071068f * 0.5373f * scale;
	sx = (std::max)(25.0f, (std::min)(float(m_WindowSizeX - 125), sx));
	sy = (std::max)(145.0f, (std::min)(float(m_WindowSizeY - 145), sy));
	Text(sx, sy, "▼ 목표", 1, 0.8f, 0.3f);
	if (game.ModalOpen())
	{
		Panel(24, 140, float(m_WindowSizeX - 48), float(m_WindowSizeY - 270));
		if (game.m_Finished)
		{
			Text(44, 171, "저수지의 가방 / 완료", 1, 0.78f, 0.4f);
			Text(44, 209, game.m_ReportedEvidence ? "증거를 조직에 보고해 신뢰를 얻었습니다. 이후 조사는 조직이 맡습니다." : "증거를 숨겼습니다. 경찰 증거 드라이브는 계속 보관합니다.");
			std::ostringstream result;
			result << "조직 평판 " << game.m_Organization << "   주민 평판 " << game.m_ResidentsRep << "   기업 경계도 " << game.m_CorporateAlert
				<< "\n경험치 " << game.m_Xp << "   레벨 " << game.m_Level << "   제압한 경비 " << game.m_Defeated << "/3"
				<< "\n약 배달: " << (game.m_Medicine == 2 ? "완료" : "미완료") << "   카메라: " << (game.m_Camera == 1 ? "조용히 정지시킴" : game.m_Camera == 2 ? "파괴됨" : "작동 중")
				<< "\n획득: 권총, 탄약" << (game.m_ReportedEvidence ? "" : ", 경찰 증거 드라이브");
			Text(44, 272, result.str());
			Text(44, 384, "Enter: 레벨 1 시작");
		}
		else if (game.m_Paused)
		{
			Text(44, 171, "일시 정지 / Esc: 계속   N: 레벨 1 시작   T: 튜토리얼 재시작");
			Text(44, 210, "WASD: 이동   Shift: 달리기   Space: 회피\nE: 상호작용   왼쪽 클릭: 공격   오른쪽 클릭: 정밀 조준\nTab 짧게: 직전 무기   길게: 무기 휠   R: 재장전\nQ를 일찍 떼면 체력 +45, 1.2초간 누르면 +65 (구급약 1개)\n치료 중 걷기 가능 · Space로 취소하면 구급약 보존\n1: 맨손   2: 권총   3: 야구방망이   4: SMG   5: AR   6: 샷건\nJ: 일지와 기술   F: 비살상 제압\n마우스 휠: 화면 확대·축소   F1: 월드 모니터 열기");
		}
		else if (game.m_Choice)
		{
			Text(44, 171, "경찰 일련번호다. 예전에 맡았던 사건의 번호다.", 1, 0.78f, 0.4f);
			Text(44, 214, "1: 증거 드라이브를 보고한다. 조직 평판 +3, 경험치 +100.\n2: 증거 드라이브를 숨긴다. 조직 평판 -1, 경험치 +120. 증거 보관.");
		}
		else if (!game.m_Dialogue.empty())
		{
			Text(44, 178, game.m_Dialogue);
			Text(44, 285, "E / Enter: 계속");
		}
		else if (game.m_FirstLevel)
		{
			Text(44, 171, "레벨 1 / 능력치 — J: 닫기", 1, 0.78f, 0.4f);
			std::ostringstream stats;
			stats << "레벨 " << game.m_Level << "   누적 경험치 " << game.m_Xp << "   다음 레벨에 필요한 경험치 " << game.NextLevelXp()
				<< "\n남은 포인트 " << game.m_Points << "   사용한 포인트 " << game.m_SpentPoints
				<< "\n1 사격 " << game.m_Skills[0] << "   권총 피해량 " << GetWeaponInfo(Weapon::Pistol).m_Damage + game.m_Skills[0] * 4 + game.DamageBonus()
				<< "   재장전 시간 " << GetWeaponInfo(Weapon::Pistol).m_ReloadTime / (1 + game.m_Skills[0] * 0.15f) << "초"
				<< "\n2 근력 " << game.m_Skills[1] << "   야구방망이 피해량 " << GetWeaponInfo(Weapon::Bat).m_Damage + game.m_Skills[1] * 5 + game.DamageBonus()
				<< "   받는 피해량 " << (std::max)(2, 12 - game.m_Skills[1])
				<< "\n3 체력 " << game.m_Skills[2] << "   최대 체력 " << game.MaxHealth() << " (포인트당 +15)"
				<< "\n4 민첩 " << game.m_Skills[3] << "   이동 속도 " << 100 + game.m_Skills[3] * 4 << "%"
				<< "\n레벨당 최대 체력 +10, 피해량 +2, 능력치 포인트 +1. 최대 레벨 50."
				<< "\n웨이브 " << game.m_Wave << "   제압 수 " << game.m_Defeated << "   맵 시드 " << game.m_MapSeed
				<< "\n전리품: 빨강은 구급약, 금색은 탄약, 파랑은 경험치 결정. E: 줍기."
				<< "\n" << game.Objective();
			Text(44, 210, stats.str());
		}
		else
		{
			Text(44, 171, "일지 / J: 닫기", 1, 0.78f, 0.4f);
			Text(44, 201, game.Objective());
			Text(44, 235, std::string("약 배달: ") + (game.m_Medicine == 0 ? "상점 주인과 대화" : game.m_Medicine == 1 ? "약을 챙겼으니 어부에게 전달" : "완료 (구급약 +2, 주민 평판 +2)"));
			Text(44, 270, std::string("감시 카메라: ") + (game.m_Camera == 0 ? "카메라 앞에서 E로 조사하거나 총으로 파괴" : game.m_Camera == 1 ? "조용히 정지시킴 (경험치 +60)" : "파괴됨 (경험치 +25, 기업 경계도 +2)"));
			std::ostringstream skills;
			skills << "기술 포인트 " << game.m_Points << " / 1~4로 배분\n1 사격 " << game.m_Skills[0] << " (피해량·재장전)   2 제압 " << game.m_Skills[1]
				<< " (근접전·방어)\n3 수사 " << game.m_Skills[2] << " (카메라 경험치)   4 처세 " << game.m_Skills[3] << " (대화 평판)";
			Text(44, 310, skills.str());
		}
	}
}

void Renderer::HudPlate(float x, float y, float width, float height)
{
	Tint(0.065f, 0.073f, 0.08f, 0.83f);
	RoundedHudRect(x, y, width, height, 6);
}

void Renderer::RoundedHudRect(float x, float y, float width, float height, float radius)
{
	const Vec2 centers[] = { { x + width - radius, y + radius }, { x + width - radius, y + height - radius },
		{ x + radius, y + height - radius }, { x + radius, y + radius } };
	BeginMesh(Primitive::Fan);
	for (int corner = 0; corner < 4; ++corner)
	{
		for (int i = 0; i <= 4; ++i)
		{
			float angle = (corner - 1 + i / 4.0f) * 1.5707963f;
			Vertex(centers[corner].x + radius * std::cos(angle), centers[corner].y + radius * std::sin(angle));
		}
	}
	SubmitMesh();
}

void Renderer::CargoJournalHud(const CargoManifest& cargo)
{
	const float unit = (std::min)(m_WindowSizeX / 1672.0f, m_WindowSizeY / 941.0f);
	if (unit <= 0)
	{
		return;
	}
	const float coverWidth = 1440;
	const float coverHeight = 780;
	UseMaterial(-1);
	Tint(0.04f, 0.04f, 0.05f, 0.46f);
	HudRect(0, 0, float(m_WindowSizeX), float(m_WindowSizeY));
	PushTransform();
	Translate((m_WindowSizeX - coverWidth * unit) / 2, (m_WindowSizeY - coverHeight * unit) / 2, 0);
	Scale(unit, unit, 1);
	auto label = [&](float x, float baseline, const std::string& text, float size, float width)
	{
		DrawLabel(x, baseline, 0, text, width * unit, size * unit / 15);
	};
	auto ink = [&]() { Tint(0.13f, 0.12f, 0.11f); };
	auto amber = [&]() { Tint(0.87f, 0.58f, 0.13f); };

	// Cover, stacked paper edges and the shadow under the binding.
	Tint(0.09f, 0.07f, 0.05f, 0.50f);
	RoundedHudRect(4, 9, coverWidth, coverHeight, 20);
	Tint(0.54f, 0.42f, 0.26f);
	RoundedHudRect(0, 0, coverWidth, coverHeight, 18);
	Tint(0.14f, 0.14f, 0.15f);
	RoundedHudRect(4, 4, coverWidth - 8, coverHeight - 8, 15);
	Tint(0.69f, 0.60f, 0.47f);
	RoundedHudRect(27, 100, 1386, 647, 12);
	Tint(0.93f, 0.87f, 0.77f);
	RoundedHudRect(33, 95, 473, 645, 12);
	Tint(0.96f, 0.91f, 0.83f);
	RoundedHudRect(516, 95, 890, 645, 12);
	Tint(0.34f, 0.28f, 0.22f);
	HudRect(506, 106, 10, 622);
	for (float y : { 190.0f, 640.0f })
	{
		ink();
		RoundedHudRect(477, y - 3, 17, 17, 8);
		RoundedHudRect(529, y - 3, 17, 17, 8);
		Tint(0.52f, 0.46f, 0.36f);
		RoundedHudRect(482, y, 59, 11, 5);
		Tint(0.92f, 0.86f, 0.72f);
		RoundedHudRect(484, y + 1, 55, 4, 2);
	}

	amber();
	HudRect(74, 30, 8, 43);
	HudRect(74, 168, 9, 180);
	HudRect(577, 159, 8, 56);
	Tint(0.98f, 0.95f, 0.88f);
	label(101, 69, "수사 일지", 46, 400);
	label(1040, 65, "G  전체 일지", 24, 180);
	label(1250, 65, "J  닫기", 26, 145);
	ink();
	label(106, 238, "사라진", 76, 355);
	label(106, 337, "두 상자", 76, 355);
	HudRect(74, 399, 382, 1);
	amber();
	HudRect(74, 440, 146, 44);
	ink();
	label(87, 473, "현재 목표", 28, 132);
	label(74, 549, "구시가지의 임하늘에게\n두 기록의 수량 차이 보고", 30, 380);
	label(600, 209, "화물 기록 대조", 54, 550);
	label(1224, 209, "단위 · 상자", 24, 155);
	HudRect(562, 256, 797, 2);

	const float tableX = 562;
	const float tableY = 296;
	const float columnWidth = 266;
	const float rowHeight = 90;
	const float tableHeight = rowHeight * (1 + cargo.size());
	Tint(0.89f, 0.82f, 0.70f);
	HudRect(tableX, tableY, columnWidth * 3, rowHeight);
	Tint(0.48f, 0.44f, 0.37f);
	for (int column = 0; column <= 3; ++column)
	{
		HudRect(tableX + columnWidth * column, tableY, 1.5f, tableHeight);
	}
	for (size_t row = 0; row <= cargo.size() + 1; ++row)
	{
		HudRect(tableX, tableY + rowHeight * row, columnWidth * 3, 1.5f);
	}
	ink();
	auto cell = [&](int column, size_t row, const std::string& text, float size)
	{
		const float width = m_TextFont.Measure(text) * size / 15;
		const float x = tableX + columnWidth * column + (columnWidth - width) / 2;
		label(x, tableY + rowHeight * (row + 0.5f) + size * 0.35f, text, size, width + 3);
	};
	cell(0, 0, "품목", 32);
	cell(1, 0, "야간 하역 장부", 32);
	cell(2, 0, "부두 인수표", 32);
	for (size_t i = 0; i < cargo.size(); ++i)
	{
		cell(0, i + 1, cargo[i].m_Name, 36);
		cell(1, i + 1, std::to_string(cargo[i].m_Ledger), 40);
		cell(2, i + 1, std::to_string(cargo[i].m_Receipt), 40);
	}
	PopTransform();
}

void Renderer::DialogueHud(const StoryGame& story, const Character& speaker)
{
	const float unit = (std::min)(m_WindowSizeX / 1672.0f, m_WindowSizeY / 941.0f);
	if (unit <= 0)
	{
		return;
	}
	const float screenWidth = m_WindowSizeX / unit;
	const float panelWidth = (std::min)(screenWidth - 88, 1750.0f);
	const float left = (screenWidth - panelWidth) / 2;
	const float right = left + panelWidth;
	const float divider = left + panelWidth * 0.64f;
	const float textX = left + 64;
	const float keyX = divider + 42;
	const float optionX = keyX + 56;
	const float optionWidth = right - 42 - optionX;
	const auto& options = story.DialogueOptions();
	const float bodyWidth = (options.empty() ? right : divider) - 44 - textX;

	auto label = [&](float x, float baseline, const std::string& value, float size, float width)
	{
		DrawLabel(x, baseline, 0, value, width * unit, size * unit / 15);
	};
	// Use the font's actual wrapped baselines for both the panel and its rows.
	auto wrappedOffset = [&](const std::string& value, float size, float width)
	{
		m_TextFont.Layout(value, width * 15 / size, m_TextPlacements);
		return m_TextPlacements.empty() ? 0.0f : m_TextPlacements.back().m_Y * size / 15;
	};
	const float bodyOffset = wrappedOffset(story.m_Dialogue, 30, bodyWidth);
	std::vector<float> rowHeights;
	float optionsHeight = 0;
	for (const StoryDialogueOption& option : options)
	{
		float height = 44 + wrappedOffset(option.m_Label, 22, optionWidth);
		rowHeights.push_back(height);
		optionsHeight += height;
	}
	const float panelHeight = (std::max)(optionsHeight + 32, bodyOffset + (options.empty() ? 168 : 142));
	const float top = m_WindowSizeY / unit - 26 - panelHeight;

	UseMaterial(-1);
	PushTransform();
	Scale(unit, unit, 1);
	HudPlate(left, top, panelWidth, panelHeight);
	Tint(1, 0.73f, 0.22f);
	HudRect(textX - 18, top + 27, 5, 34);
	const size_t split = speaker.m_Name.find(" / ");
	const std::string name = speaker.m_Name.substr(0, split);
	Tint(0.99f, 0.97f, 0.92f);
	label(textX, top + 58, name, 34, bodyWidth);
	if (split != std::string::npos)
	{
		const float roleOffset = m_TextFont.Measure(name) * 34 / 15 + 24;
		Tint(0.80f, 0.80f, 0.78f);
		label(textX + roleOffset, top + 57, speaker.m_Name.substr(split + 3), 24, bodyWidth - roleOffset);
	}
	Tint(0.99f, 0.97f, 0.92f);
	label(textX, top + 115, story.m_Dialogue, 30, bodyWidth);
	if (options.empty())
	{
		Tint(0.80f, 0.80f, 0.78f);
		label(textX, top + panelHeight - 19, "E / Enter  계속", 20, bodyWidth);
	}
	else
	{
		Tint(0.70f, 0.70f, 0.67f, 0.65f);
		HudRect(divider, top + 18, 1, panelHeight - 36);
		float rowTop = top + 16;
		for (size_t i = 0; i < options.size(); ++i)
		{
			const auto& option = options[i];
			Tint(0.88f, 0.86f, 0.80f);
			HudRect(keyX, rowTop + 7, 36, 29);
			Tint(0.14f, 0.15f, 0.16f);
			HudRect(keyX + 2, rowTop + 9, 32, 25);
			Tint(0.99f, 0.97f, 0.92f);
			label(keyX + 12, rowTop + 29, std::string(1, option.m_Key), 21, 24);
			label(optionX, rowTop + 30, option.m_Label, 22, optionWidth);
			rowTop += rowHeights[i];
			if (i + 1 < options.size())
			{
				Tint(0.69f, 0.69f, 0.66f, 0.45f);
				HudRect(optionX, rowTop, optionWidth, 1);
			}
		}
	}
	PopTransform();
}

void Renderer::ExplorationHud(const StoryGame& story, const StoryGame::ActionHint& hint)
{
	const float unit = (std::max)(0.55f, (std::min)(m_WindowSizeX / 1672.0f, m_WindowSizeY / 941.0f));
	const float width = m_WindowSizeX / unit;
	const float height = m_WindowSizeY / unit;
	const float margin = 24;
	UseMaterial(-1);
	const StoryObjective objective = story.ActiveObjective();
	if (story.m_MinimapMode)
	{
		Minimap(story, unit, objective);
	}
	if (objective.m_Marker)
	{
		DrawClueMarker(story.m_Player.m_Position, objective);
	}

	PushTransform();
	Scale(unit, unit, 1);
	auto label = [&](float x, float baseline, const std::string& value, float size, float available)
	{
		DrawLabel(x, baseline, 0, value, available * unit, size * unit / 15);
	};
	auto measure = [&](const std::string& value, float size) { return m_TextFont.Measure(value) * size / 15; };
	auto ivory = [&]() { Tint(0.99f, 0.97f, 0.90f); };

	int village = story.World().VillageAt(story.m_Player.m_Position);
	std::string district = village >= 0 ? "신항 " + KoreanLabel(StoryWorld::VillageName(village)) : "신항만 외곽";
	const float headerWidth = (std::min)(width - 2 * margin, (std::max)(405.0f, measure(objective.m_Title, 25) + 100));
	BeginMesh(Primitive::Quads);
	Tint(0.035f, 0.047f, 0.06f, 0.82f);
	Vertex(0, 0);
	Tint(0.035f, 0.047f, 0.06f, 0);
	Vertex(headerWidth + 80, 0);
	Vertex(headerWidth + 80, 150);
	Tint(0.035f, 0.047f, 0.06f, 0.65f);
	Vertex(0, 150);
	SubmitMesh();

	ivory();
	const float x = margin + 10;
	// Location pin and clock share the district baseline.
	BeginMesh(Primitive::Fan);
	Vertex(x, 41); Vertex(x + 3, 34); Vertex(x + 10, 31); Vertex(x + 17, 34);
	Vertex(x + 20, 41); Vertex(x + 10, 60);
	SubmitMesh();
	Tint(0.12f, 0.15f, 0.17f);
	HudRect(x + 7, 38, 6, 6);
	ivory();
	label(x + 35, 56, district, 30, 260);
	float clockX = x + 35 + measure(district, 30) + 28;
	HudRect(clockX - 13, 32, 1, 27);
	StrokeWidth((std::max)(1.0f, 2 * unit));
	BeginMesh(Primitive::Lines);
	for (int i = 0; i < 20; ++i)
	{
		float a = i * 0.31415927f;
		float b = (i + 1) * 0.31415927f;
		Vertex(clockX + 11 + 10 * std::cos(a), 46 + 10 * std::sin(a));
		Vertex(clockX + 11 + 10 * std::cos(b), 46 + 10 * std::sin(b));
	}
	Vertex(clockX + 11, 39); Vertex(clockX + 11, 46);
	Vertex(clockX + 11, 46); Vertex(clockX + 16, 49);
	SubmitMesh();
	StrokeWidth(1);
	label(clockX + 32, 56, story.Clock(), 27, 110);
	Tint(1, 0.74f, 0.25f);
	HudRect(x, 89, 4, 30);
	ivory();
	label(x + 18, 110, objective.m_Title, 25, headerWidth - x - 22);
	std::string pursuit;
	for (int faction = 1; faction < StoryWorld::FactionCount; ++faction)
	{
		const StoryFaction group = StoryFaction(faction);
		const int level = story.World().Notoriety(group);
		if (level > 0)
		{
			pursuit += "  " + KoreanLabel(StoryWorld::FactionLabel(group)) + ' ' + std::to_string(level) + "/5";
		}
	}
	if (story.Scooter().m_Ridden)
	{
		const int kmh = static_cast<int>(std::round(story.Scooter().m_Speed * 5.0f / StoryWorld::WalkSpeed));
		label(x + 18, 138, std::to_string(kmh) + " km/h   WASD 주행   Space 제동   V 하차", 18, width - x - 35);
	}
	else
	{
		label(x + 18, 138, "WASD 이동   E 상호작용   V 스쿠터   J 구역 현황", 18, width - x - 35);
	}
	if (!pursuit.empty())
	{
		const float pursuitWidth = (std::min)(width * 0.55f, measure(pursuit, 18) + 80);
		HudPlate(x, 151, pursuitWidth, 33);
		Tint(1, 0.65f, 0.37f);
		label(x + 12, 173, "지명도" + pursuit, 18, pursuitWidth - 24);
	}

	const float healthWidth = (std::min)(355.0f, width * 0.32f);
	const float healthX = width - margin - healthWidth;
	const float healthY = width < 820 ? 158 : margin;
	const bool showHealHint = story.m_Heals > 0 && story.m_Player.m_Health < story.MaxHealth() && !story.Scooter().m_Ridden;
	HudPlate(healthX, healthY, healthWidth, showHealHint ? 76 : 48);
	ivory();
	HudRect(healthX + 23, healthY + 12, 9, 23);
	HudRect(healthX + 16, healthY + 19, 23, 9);
	std::string kits = std::to_string(story.m_Heals);
	label(healthX + 49, healthY + 32, kits, 23, 60);
	float barX = healthX + 74 + measure(kits, 23);
	float barWidth = (std::max)(8.0f, width - margin - 16 - barX);
	HudRect(barX - 13, healthY + 9, 1, 30);
	Tint(0.63f, 0.64f, 0.63f);
	HudRect(barX, healthY + 15, barWidth, 17);
	Tint(0.10f, 0.11f, 0.12f);
	HudRect(barX + 1, healthY + 16, barWidth - 2, 15);
	ivory();
	float health = (std::max)(0.0f, (std::min)(1.0f, float(story.m_Player.m_Health) / story.MaxHealth()));
	HudRect(barX + 1, healthY + 16, (barWidth - 2) * health, 15);

	if (showHealHint)
	{
		label(healthX + 12, healthY + 65, story.IsHealing() ? "떼면 +45 · 고리 완성 +65 · Space 취소" : "Q 짧게 +45   ·   1.2초 유지 +65", 17, healthWidth - 24);
	}

	// Keep the five standings between the district and health panels when space permits.
	const StoryWorld& world = story.World();
	const StoryFaction ruler = village >= 0 ? world.Villages()[village].m_Ruler : StoryFaction::None;
	constexpr int firstGroup = static_cast<int>(StoryFaction::Security);
	constexpr int groups = StoryWorld::FactionCount - firstGroup;
	const float room = healthX - headerWidth - 2 * margin;
	const bool stacked = room < groups * 136;
	const float panelWidth = stacked ? (std::min)(300.0f, width - 2 * margin) : (std::min)(room, groups * 150.0f);
	const float panelX = stacked ? width - margin - panelWidth :
		(std::max)(headerWidth + margin, (std::min)((width - panelWidth) / 2, healthX - margin - panelWidth));
	const float panelY = stacked ? healthY + (showHealHint ? 86 : 58) : margin;
	const float cell = stacked ? panelWidth : panelWidth / groups;
	HudPlate(panelX, panelY, panelWidth, stacked ? groups * 26.0f + 12 : 56);
	for (int i = 0; i < groups; ++i)
	{
		const StoryFaction group = static_cast<StoryFaction>(firstGroup + i);
		const int relation = world.PlayerRelation(group);
		const float left = panelX + (stacked ? 0 : i * cell);
		const float top = panelY + (stacked ? 6 + i * 26.0f : 0);
		const float baseline = top + (stacked ? 19 : 25);
		const float trackX = left + (stacked ? 94 : 12);
		const float trackY = top + (stacked ? 10 : 36);
		const float trackWidth = cell - (stacked ? 156 : 24);
		const float zero = trackX + trackWidth / 2;
		const float offset = trackWidth * relation / 200.0f;

		if (group == ruler)
		{
			Tint(1, 0.76f, 0.30f);
			HudRect(left + 4, baseline - 15, 3, 16);
		}
		else
		{
			ivory();
		}
		label(left + 12, baseline, KoreanLabel(StoryWorld::FactionLabel(group)), 18, 76);
		Tint(0.29f, 0.32f, 0.35f);
		HudRect(trackX, trackY, trackWidth, 7);
		if (relation >= 30)
		{
			Tint(0.36f, 0.93f, 0.68f);
		}
		else if (relation <= -30)
		{
			Tint(1, 0.46f, 0.38f);
		}
		else
		{
			Tint(0.80f, 0.84f, 0.88f);
		}
		if (relation != 0)
		{
			HudRect(zero + (std::min)(0.0f, offset), trackY, std::abs(offset), 7);
		}
		const std::string score = (relation > 0 ? "+" : "") + std::to_string(relation);
		const float scoreWidth = measure(score, 17);
		label(left + cell - 12 - scoreWidth, baseline, score, 17, scoreWidth + 2);
		ivory();
		HudRect(zero - 1, trackY - 2, 2, 11);
	}

	const Weapon weapon = story.EquippedWeapon();
	if (weapon != Weapon::Unarmed)
	{
		const bool firearm = IsFirearm(weapon);
		const WeaponAmmo& ammo = story.AmmoFor(weapon);
		std::ostringstream loaded;
		loaded << std::setfill('0') << std::setw(2) << ammo.m_Loaded;
		std::string reserve = "/ " + std::to_string(ammo.m_Reserve);
		const std::string weaponName = GetWeaponInfo(weapon).m_Name;
		float nameWidth = measure(weaponName, 22) + 2;
		float plateWidth = 85 + nameWidth;
		if (firearm)
		{
			plateWidth += 22 + measure(loaded.str(), 34) + measure(reserve, 21);
		}
		float left = width - margin - plateWidth;
		float top = height - margin - 52;
		HudPlate(left, top, plateWidth, 52);
		ivory();
		BeginMesh(Primitive::Quads);
		if (firearm)
		{
			Vertex(left + 19, top + 14); Vertex(left + 57, top + 14); Vertex(left + 56, top + 22); Vertex(left + 19, top + 22);
			Vertex(left + 23, top + 20); Vertex(left + 32, top + 20); Vertex(left + 27, top + 39); Vertex(left + 17, top + 39);
		}
		else
		{
			Vertex(left + 18, top + 35); Vertex(left + 48, top + 11); Vertex(left + 52, top + 15); Vertex(left + 22, top + 40);
		}
		SubmitMesh();
		label(left + 69, top + 33, weaponName, 22, nameWidth);
		if (firearm)
		{
			float ammoX = width - margin - 16 - measure(reserve, 21) - 8 - measure(loaded.str(), 34);
			label(ammoX, top + 37, loaded.str(), 34, 100);
			Tint(0.76f, 0.76f, 0.74f);
			label(ammoX + measure(loaded.str(), 34) + 8, top + 33, reserve, 21, 120);
		}
	}

	if (story.m_Reload > 0)
	{
		ivory();
		label(width - margin - 102, height - margin - 65, "재장전 중", 20, 102);
	}
	if (story.World().CarryingCan())
	{
		ivory();
		const char* hintText = story.AimingCan() ? "G 떼면 던지기 · Esc 취소" : "빈 캔 · G 누른 채 겨냥";
		const float hintWidth = measure(hintText, 20) + 2;
		label(width - margin - hintWidth, height - margin - (story.m_Reload > 0 ? 92 : 65), hintText, 20, hintWidth);
	}
	if (hint.m_Key)
	{
		const Vec2 cameraCenter = CameraCenter(story.m_Player.m_Position);
		Vec2 delta(hint.m_Position.x - cameraCenter.x, hint.m_Position.y - cameraCenter.y);
		float camera = CameraScale() / unit;
		float badgeWidth = measure(hint.m_Label, 22) + 62;
		float center = width * 0.5f + (delta.x - delta.y) * 0.7071068f * camera;
		center = (std::max)(margin + badgeWidth / 2, (std::min)(width - margin - badgeWidth / 2, center));
		float top = height * 0.5f - ((delta.x + delta.y) * 0.7071068f * 0.5373f + 3.5f) * camera - 45;
		float left = center - badgeWidth / 2;
		HudPlate(left, top, badgeWidth, 42);
		ivory();
		HudRect(left + 9, top + 7, 27, 28);
		BeginMesh(Primitive::Fan);
		Vertex(center - 6, top + 46); Vertex(center + 6, top + 46); Vertex(center, top + 54);
		SubmitMesh();
		Tint(0.08f, 0.09f, 0.10f);
		label(left + 16, top + 29, std::string(1, hint.m_Key), 22, 25);
		ivory();
		label(left + 47, top + 29, hint.m_Label, 22, badgeWidth - 50);
	}
	if (story.HasNotice())
	{
		float available = (std::max)(160.0f, (std::min)(590.0f, width * 0.48f));
		float textWidth = (std::min)(available, measure(story.m_Message, 18) + 2);
		float left = (width - textWidth) / 2;
		float baseline = height - 108;
		Tint(0.03f, 0.04f, 0.05f, 0.85f);
		label(left + 1, baseline + 2, story.m_Message, 18, textWidth);
		ivory();
		label(left, baseline, story.m_Message, 18, textWidth);
	}
	PopTransform();
}

void Renderer::Crosshair(const TutorialGame& game, bool aiming, int x, int y)
{
	if (game.ModalOpen() || game.WeaponWheelOpen())
	{
		return;
	}
	UseMaterial(-1);
	glDisable(GL_DEPTH_TEST);
	// Keep the mouse position readable on both pale pavement and dark roofs.
	Tint(0.06f, 0.08f, 0.09f, 0.95f);
	HudRect(float(x - 3), float(y - 3), 7, 7);
	float gap = (aiming ? 4.0f : 8.0f) + game.m_Player.m_Cooldown * 10;
	StrokeWidth(2);
	Tint(game.m_HitMarker > 0 ? 1 : 0.8f, game.m_HitMarker > 0 ? 0.5f : 0.95f, game.m_HitMarker > 0 ? 0.3f : 1, 0.95f);
	BeginMesh(Primitive::Lines);
	if (game.EquippedWeapon() == Weapon::Shotgun)
	{
		// Open brackets read as a spread reticle and spring apart on discharge.
		const float kick = (std::min)(1.0f, game.m_TraceTime / 0.12f);
		const float radius = (aiming ? 9.0f : 15.0f) + kick * 11.0f;
		for (int side : { -1, 1 })
		{
			for (int arc = -2; arc < 2; ++arc)
			{
				for (int end = 0; end < 2; ++end)
				{
					const float a = (arc + end) * 0.34f;
					Vertex(x + side * radius * std::cos(a), y + radius * std::sin(a));
				}
			}
		}
	}
	else
	{
		Vertex(x - gap - 6, float(y));
		Vertex(x - gap, float(y));
		Vertex(x + gap, float(y));
		Vertex(x + gap + 6, float(y));
		Vertex(float(x), y - gap - 6);
		Vertex(float(x), y - gap);
		Vertex(float(x), y + gap);
		Vertex(float(x), y + gap + 6);
	}
	if (game.m_HitMarker > 0)
	{
		for (int side = -1; side <= 1; side += 2)
		{
			Vertex(float(x + side * 3), float(y + 3));
			Vertex(float(x + side * 7), float(y + 7));
			Vertex(float(x + side * 3), float(y - 3));
			Vertex(float(x + side * 7), float(y - 7));
		}
	}
	SubmitMesh();
	HudRect(float(x - 1), float(y - 1), 3, 3);
	if (game.IsStoryMode() && static_cast<const StoryGame&>(game).AimingCan())
	{
		DrawCanLanding(static_cast<const StoryGame&>(game), ScreenToWorld(x, y, game.m_Player.m_Position));
	}
	if (game.IsHealing())
	{
		const float progress = game.HealingProgress();
		constexpr int segments = 40;
		StrokeWidth(3);
		BeginMesh(Primitive::Lines);
		for (int i = 0; i < segments; ++i)
		{
			if ((i + 0.5f) / segments <= progress)
			{
				Tint(0.35f, 1.0f, 0.72f);
			}
			else
			{
				Tint(0.19f, 0.24f, 0.22f);
			}
			for (int end = 0; end < 2; ++end)
			{
				const float angle = 6.2831853f * (i + end) / segments;
				Vertex(x + 28 * std::sin(angle), y - 28 * std::cos(angle));
			}
		}
		SubmitMesh();
	}
	StrokeWidth(1);
}

void Renderer::Minimap(const StoryGame& story, float hudScale, const StoryObjective& objective)
{
	const StoryWorld& world = story.World();
	bool local = story.m_MinimapMode == 1;
	float margin = 32 * hudScale;
	float panelWidth = local ? (std::min)(m_WindowSizeX * 0.16f, m_WindowSizeY * 0.285f) :
		(std::min)(m_WindowSizeX * 0.44f, m_WindowSizeY * 0.69f);
	float panelHeight = local ? panelWidth / 1.43f : panelWidth * story.MapHeight() / story.MapWidth();
	float left = margin;
	float top = m_WindowSizeY - margin - panelHeight;
	float border = (std::max)(1.0f, hudScale);
	float areaWidth = panelWidth - 2 * border;
	float areaHeight = panelHeight - 2 * border;
	if (areaWidth < 8 || areaHeight < 8)
	{
		return;
	}
	UseMaterial(-1);
	Tint(0.83f, 0.83f, 0.80f, 0.88f);
	HudRect(left, top, panelWidth, border);
	HudRect(left, top + panelHeight - border, panelWidth, border);
	HudRect(left, top + border, border, areaHeight);
	HudRect(left + panelWidth - border, top + border, border, areaHeight);
	float worldHeight = local ? 120.0f : story.MapHeight();
	float worldWidth = local ? worldHeight * areaWidth / areaHeight : story.MapWidth();
	float originX = local ? (std::max)(0.0f, (std::min)(story.MapWidth() - worldWidth, story.m_Player.m_Position.x - worldWidth * 0.5f)) : 0;
	float originY = local ? (std::max)(0.0f, (std::min)(story.MapHeight() - worldHeight, story.m_Player.m_Position.y - worldHeight * 0.5f)) : 0;
	float scale = (std::min)(areaWidth / worldWidth, areaHeight / worldHeight);
	float mapLeft = left + border + (areaWidth - worldWidth * scale) * 0.5f;
	float mapTop = top + border + (areaHeight - worldHeight * scale) * 0.5f;
	float mapRight = mapLeft + worldWidth * scale;
	float mapBottom = mapTop + worldHeight * scale;
	auto point = [&](Vec2 position)
	{
		return Vec2(mapLeft + (position.x - originX) * scale, mapBottom - (position.y - originY) * scale);
	};
	auto inside = [&](Vec2 position)
	{
		return position.x >= originX && position.x <= originX + worldWidth &&
			position.y >= originY && position.y <= originY + worldHeight;
	};
	std::vector<MeshVertex> mapVertices;
	mapVertices.reserve(2048);
	std::vector<std::pair<Vec2, std::string>> labels;
	auto quad = [&](float x, float y, float width, float height, float r, float g, float b, float alpha)
	{
		float x1 = (std::max)(mapLeft, x);
		float y1 = (std::max)(mapTop, y);
		float x2 = (std::min)(mapRight, x + width);
		float y2 = (std::min)(mapBottom, y + height);
		if (x2 <= x1 || y2 <= y1)
		{
			return;
		}
		MeshVertex first = { x1, y1, 0, 0, 0, r, g, b, alpha };
		MeshVertex second = { x2, y1, 0, 0, 0, r, g, b, alpha };
		MeshVertex third = { x2, y2, 0, 0, 0, r, g, b, alpha };
		MeshVertex fourth = { x1, y2, 0, 0, 0, r, g, b, alpha };
		mapVertices.insert(mapVertices.end(), { first, second, third, first, third, fourth });
	};
	auto worldRect = [&](Vec2 center, float width, float height, float r, float g, float b, float alpha)
	{
		Vec2 pixel = point(center);
		quad(pixel.x - width * scale * 0.5f, pixel.y - height * scale * 0.5f, width * scale, height * scale, r, g, b, alpha);
	};
	auto worldShape = [&](Vec2 center, float width, float depth, float yaw, bool rounded, float r, float g, float b)
	{
		std::vector<Vec2> polygon;
		float angle = yaw * 0.0174532925f;
		auto corner = [&](float x, float y)
		{
			polygon.push_back(point(Vec2(center.x + std::cos(angle) * x - std::sin(angle) * y,
				center.y + std::sin(angle) * x + std::cos(angle) * y)));
		};
		if (rounded)
		{
			for (int side = 0; side < 2; ++side)
			{
				for (int step = 0; step <= 4; ++step)
				{
					float a = (side ? 1.5707963f : -1.5707963f) + step * 3.14159265f / 4;
					corner((side ? -1 : 1) * width * 0.5f + std::cos(a) * depth * 0.5f, std::sin(a) * depth * 0.5f);
				}
			}
		}
		else
		{
			corner(-width * 0.5f, -depth * 0.5f);
			corner(width * 0.5f, -depth * 0.5f);
			corner(width * 0.5f, depth * 0.5f);
			corner(-width * 0.5f, depth * 0.5f);
		}
		// Clip oblique streets at the local map boundary before triangulating.
		for (int edge = 0; edge < 4 && !polygon.empty(); ++edge)
		{
			std::vector<Vec2> clipped;
			auto distance = [&](Vec2 p) { return edge == 0 ? p.x - mapLeft : edge == 1 ? mapRight - p.x : edge == 2 ? p.y - mapTop : mapBottom - p.y; };
			Vec2 previous = polygon.back();
			float before = distance(previous);
			for (Vec2 current : polygon)
			{
				float after = distance(current);
				if ((before >= 0) != (after >= 0))
				{
					float t = before / (before - after);
					clipped.push_back(Vec2(previous.x + (current.x - previous.x) * t, previous.y + (current.y - previous.y) * t));
				}
				if (after >= 0) clipped.push_back(current);
				previous = current;
				before = after;
			}
			polygon.swap(clipped);
		}
		for (size_t i = 1; i + 1 < polygon.size(); ++i)
		{
			for (Vec2 p : { polygon[0], polygon[i], polygon[i + 1] })
			{
				MeshVertex vertex = { p.x, p.y, 0, 0, 0, r, g, b, 1 };
				mapVertices.push_back(vertex);
			}
		}
	};
	auto marker = [&](Vec2 position, float size, float r, float g, float b)
	{
		if (inside(position))
		{
			Vec2 pixel = point(position);
			quad(pixel.x - size, pixel.y - size, size * 2, size * 2, r, g, b, 1);
		}
	};
	quad(mapLeft, mapTop, worldWidth * scale, worldHeight * scale, 0.10f, 0.11f, 0.12f, 0.90f);
	worldRect(Vec2(679, 432), 1342, 848, 0.16f, 0.17f, 0.18f, 0.78f);
	for (const CityLayout::Park& park : CityLayout::Parks)
	{
		worldRect(park.m_Position, park.m_Size.x, park.m_Size.y, 0.22f, 0.25f, 0.23f, 0.85f);
	}
	// Draw footways first so intersections agree with the street surface in the world.
	for (bool footways : { true, false })
	{
		for (const CityLayout::Street& street : CityLayout::Streets)
		{
			if ((street.m_Kind == 3) != footways)
			{
				continue;
			}
			float dx = street.m_To.x - street.m_From.x;
			float dy = street.m_To.y - street.m_From.y;
			worldShape(Vec2((street.m_From.x + street.m_To.x) * 0.5f, (street.m_From.y + street.m_To.y) * 0.5f),
				std::sqrt(dx * dx + dy * dy), street.m_Width, std::atan2(dy, dx) * 57.2957795f, true,
				footways ? 0.39f : 0.51f, footways ? 0.40f : 0.52f, footways ? 0.41f : 0.53f);
		}
	}
	for (const Obstacle& obstacle : story.m_Obstacles)
	{
		if (obstacle.m_Style <= 2 || (obstacle.m_Style == 12 && obstacle.m_Height >= 6))
		{
			bool water = obstacle.m_Style == 2;
			const auto* binding = !water && obstacle.m_ArtScale > 0 ? WorldAssets::Definition(obstacle) : nullptr;
			if (binding)
			{
				worldShape(obstacle.m_Position, binding->m_Width * obstacle.m_ArtScale, binding->m_Depth * obstacle.m_ArtScale,
					obstacle.m_Yaw, false, 0.31f, 0.32f, 0.33f);
			}
			else
			{
				worldRect(obstacle.m_Position, obstacle.m_Size.x, obstacle.m_Size.y,
					water ? 0.14f : 0.31f, water ? 0.21f : 0.32f, water ? 0.25f : 0.33f, 1);
			}
		}
	}
	if (!local)
	{
		for (int village = 0; village < StoryWorld::VillageCount; ++village)
		{
			Vec2 center = StoryWorld::VillageCenter(village);
			if (inside(center))
			{
				Vec2 label = point(center);
				if (label.x + 8 < mapRight && label.y > mapTop + 12)
				{
					std::string name = KoreanLabel(StoryWorld::VillageName(village));
					label.x = (std::max)(mapLeft + 2, (std::min)(label.x, mapRight - m_TextFont.Measure(name)));
					labels.push_back({ label, name });
				}
			}
		}
		for (const CityLayout::Landmark& landmark : CityLayout::Landmarks)
		{
			marker(landmark.m_Position, 2.5f, 0.8f, 0.65f, 1.0f);
			if (inside(landmark.m_Stop))
			{
				Vec2 label = point(landmark.m_Stop);
				std::string name = KoreanLabel(landmark.m_Name);
				if (label.x + m_TextFont.Measure(name) < mapRight && label.y > mapTop + 12)
					labels.push_back({ label, name });
			}
		}
		for (const StoryNpc& npc : world.Npcs())
		{
			float x = npc.m_Position.x - story.m_Player.m_Position.x;
			float y = npc.m_Position.y - story.m_Player.m_Position.y;
			if (npc.m_Health <= 0 || npc.m_Detained || npc.m_Departed || x * x + y * y > 190 * 190)
			{
				continue;
			}
			int relation = npc.m_Role == StoryRole::StreetThug ? -100 : world.PlayerRelation(npc.m_Faction);
			marker(npc.m_Position, 1.4f, npc.m_Guard ? relation <= -30 ? 1.0f : relation >= 30 ? 0.3f : 0.95f : 0.75f,
				npc.m_Guard ? relation <= -30 ? 0.2f : relation >= 30 ? 0.9f : 0.65f : 0.8f, npc.m_Guard ? 0.3f : 0.85f);
		}
	}
	if (!story.Scooter().m_Ridden && inside(story.Scooter().m_Position))
	{
		Vec2 bike = point(story.Scooter().m_Position);
		marker(story.Scooter().m_Position, 3.4f, 0.98f, 0.51f, 0.22f);
		if (bike.x + m_TextFont.Measure("스쿠터") + 6 < mapRight && bike.y > mapTop + 14)
			labels.push_back({ Vec2(bike.x + 5, bike.y - 2), "스쿠터" });
	}
	UseMaterial(-1);
	SubmitVertices(mapVertices, Multiply(m_Projection, m_Transform));
	for (const auto& label : labels)
	{
		Text(label.first.x, label.first.y, label.second, 0.92f, 0.92f, 0.88f);
	}

	Vec2 player = point(story.m_Player.m_Position);
	float icon = (std::min)(8.0f * hudScale, areaHeight * 0.09f);
	auto inset = [&](Vec2 p, float space)
	{
		return Vec2((std::max)(mapLeft + space, (std::min)(mapRight - space, p.x)),
			(std::max)(mapTop + space, (std::min)(mapBottom - space, p.y)));
	};
	UseMaterial(-1);
	StrokeWidth(2);
	BeginMesh(Primitive::Lines);
	auto relayIcon = [&](Vec2 p, bool enabled)
	{
		Tint(0.3f, 0.85f, 1);
		Vertex(p.x - 4, p.y - 5);
		Vertex(p.x, p.y - 1);
		Vertex(p.x + 4, p.y - 5);
		Vertex(p.x, p.y - 1);
		Vertex(p.x, p.y - 1);
		Vertex(p.x, p.y + 5);
		if (!enabled)
		{
			Tint(1, 0.65f, 0.45f);
			Vertex(p.x - 5, p.y + 5);
			Vertex(p.x + 5, p.y - 5);
		}
	};
	auto checkpointIcon = [&](Vec2 p, bool blocked)
	{
		Tint(blocked ? 1.0f : 0.45f, blocked ? 0.55f : 0.95f, 0.35f);
		Vertex(p.x - 4, p.y + 5);
		Vertex(p.x - 4, p.y);
		Vertex(p.x - 4, p.y);
		Vertex(p.x + (blocked ? 5 : 1), p.y - (blocked ? 0 : 6));
	};
	auto busIcon = [&](Vec2 p)
	{
		Tint(0.36f, 0.98f, 0.78f);
		Vertex(p.x - 4, p.y - 4); Vertex(p.x + 4, p.y - 4);
		Vertex(p.x - 4, p.y - 4); Vertex(p.x - 4, p.y + 5);
		Vertex(p.x + 4, p.y - 4); Vertex(p.x + 4, p.y + 5);
		Vertex(p.x - 4, p.y + 2); Vertex(p.x + 4, p.y + 2);
	};
	for (const auto* stop : StoryWorld::BusStops())
	{
		if (inside(stop->m_Position))
		{
			busIcon(inset(point(stop->m_Position), 6));
		}
	}
	for (int village = 0; village < StoryWorld::VillageCount; ++village)
	{
		Vec2 position = StoryWorld::RelayPosition(village);
		if (inside(position))
		{
			relayIcon(inset(point(position), 7), world.Villages()[village].m_PhoneEnabled);
		}
	}
	for (int route = 0; route < static_cast<int>(world.Routes().size()); ++route)
	{
		Vec2 position = StoryWorld::RoutePosition(route);
		if (inside(position))
		{
			checkpointIcon(inset(point(position), 7), world.Routes()[route].m_Blocked);
		}
	}
	SubmitMesh();
	StrokeWidth(1);

	// Fit the legend above the map at either zoom level.
	const float legendScale = (std::min)(hudScale, panelWidth / 200.0f);
	PushTransform();
	Translate(left, top - 68 * legendScale, 0);
	Scale(legendScale, legendScale, 1);
	Tint(0.06f, 0.08f, 0.09f, 0.88f);
	HudRect(0, 0, 200, 68);
	const float relayRow = 19;
	const float checkpointRow = 40;
	StrokeWidth(2);
	BeginMesh(Primitive::Lines);
	relayIcon(Vec2(75, relayRow - 5), true);
	relayIcon(Vec2(144, relayRow - 5), false);
	checkpointIcon(Vec2(75, checkpointRow - 5), false);
	checkpointIcon(Vec2(144, checkpointRow - 5), true);
	busIcon(Vec2(75, 55));
	SubmitMesh();
	StrokeWidth(1);
	Tint(0.87f, 0.90f, 0.92f);
	DrawLabel(10, relayRow, 0, "중계기", 60 * legendScale, legendScale);
	DrawLabel(86, relayRow, 0, "작동", 60 * legendScale, legendScale);
	DrawLabel(155, relayRow, 0, "차단", 60 * legendScale, legendScale);
	DrawLabel(10, 60, 0, "정류장", 60 * legendScale, legendScale);
	DrawLabel(86, 60, 0, "시간 보내기", 100 * legendScale, legendScale);
	DrawLabel(10, checkpointRow, 0, "검문소", 60 * legendScale, legendScale);
	DrawLabel(86, checkpointRow, 0, "열림", 60 * legendScale, legendScale);
	DrawLabel(155, checkpointRow, 0, "닫힘", 60 * legendScale, legendScale);
	PopTransform();
	player = inset(player, icon);
	if (objective.m_Marker)
	{
		Vec2 target = point(objective.m_Position);
		// A distant lead stays on the map edge in its actual direction from the player.
		float dx = target.x - player.x;
		float dy = target.y - player.y;
		float t = 1;
		if (dx > 0) t = (std::min)(t, (mapRight - icon - player.x) / dx);
		if (dx < 0) t = (std::min)(t, (mapLeft + icon - player.x) / dx);
		if (dy > 0) t = (std::min)(t, (mapBottom - icon - player.y) / dy);
		if (dy < 0) t = (std::min)(t, (mapTop + icon - player.y) / dy);
		Vec2 center(player.x + dx * t, player.y + dy * t);
		const Vec2 corners[] = { { 0, -icon }, { icon, 0 }, { 0, icon }, { -icon, 0 } };
		Tint(1, 0.73f, 0.19f);
		StrokeWidth((std::max)(1.5f, 2.5f * hudScale));
		BeginMesh(Primitive::Lines);
		for (int i = 0; i < 4; ++i)
		{
			Vertex(center.x + corners[i].x, center.y + corners[i].y);
			Vertex(center.x + corners[(i + 1) % 4].x, center.y + corners[(i + 1) % 4].y);
		}
		SubmitMesh();
		StrokeWidth(1);
		BeginMesh(Primitive::Fan);
		for (Vec2 corner : corners)
		{
			Vertex(center.x + corner.x * 0.42f, center.y + corner.y * 0.42f);
		}
		SubmitMesh();
	}
	Vec2 forward(story.m_Player.m_Facing.x, -story.m_Player.m_Facing.y);
	Vec2 side(-forward.y, forward.x);
	Tint(1, 0.99f, 0.95f);
	BeginMesh(Primitive::Fan);
	Vertex(player.x + forward.x * icon, player.y + forward.y * icon);
	Vertex(player.x + (-forward.x + side.x) * icon * 0.68f, player.y + (-forward.y + side.y) * icon * 0.68f);
	Vertex(player.x - forward.x * icon * 0.35f, player.y - forward.y * icon * 0.35f);
	Vertex(player.x + (-forward.x - side.x) * icon * 0.68f, player.y + (-forward.y - side.y) * icon * 0.68f);
	SubmitMesh();
}
