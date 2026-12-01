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

void Renderer::Hud(const TutorialGame& game, bool aiming)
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
		Panel(12, 12, float(m_WindowSizeX - 24), 130);
		int village = story.World().VillageAt(story.m_Player.m_Position);
		std::string district = village >= 0 ? KoreanLabel(StoryWorld::VillageName(village)) : "도시 외곽 · 신항만";
		Text(26, 34, "신항 / " + district, 0.95f, 0.72f, 0.36f);
		Text(26, 58, story.Objective());
		std::ostringstream status;
		status << "체력 " << story.m_Player.m_Health << "/" << story.MaxHealth() << "   "
			<< GetWeaponInfo(weapon).m_Name << ammoText << "   구급약 " << story.m_Heals;
		if (story.World().CarryingCan())
		{
			status << "   빈 캔 1개 [G 던지기]";
		}
		if (story.m_Reload > 0)
		{
			status << "   재장전 중…";
		}
		Text(26, 82, status.str());
		Text(26, 104, story.TimeAndRelations(), 0.5f, 0.75f, 0.78f);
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
			performance << m_LastDrawCalls + m_LastTextDrawCalls;
		}
		else
		{
			performance << "--";
		}
		Text(26, 128, performance.str(), 0.65f, 0.9f, 0.65f);
		Panel(12, float(m_WindowSizeY - 113), float(m_WindowSizeX - 24), 101);
		Text(26, float(m_WindowSizeY - 90), story.Interaction(), 1, 0.8f, 0.4f);
		Text(26, float(m_WindowSizeY - 62), story.m_Message);
		if (!story.World().PlayerHasEvidence())
		{
			Vec2 target = story.Target();
			Vec2 delta(target.x - story.m_Player.m_Position.x, target.y - story.m_Player.m_Position.y);
			float sx = m_WindowSizeX * 0.5f + (delta.x - delta.y) * 0.7071068f * scale;
			float sy = m_WindowSizeY * 0.5f - (delta.x + delta.y) * 0.7071068f * 0.5373f * scale;
			sx = (std::max)(25.0f, (std::min)(float(m_WindowSizeX - 125), sx));
			sy = (std::max)(145.0f, (std::min)(float(m_WindowSizeY - 145), sy));
			Text(sx, sy, "▼ 마지막 단서", 1, 0.8f, 0.3f);
		}
		if (story.m_MinimapMode && !story.ModalOpen())
		{
			Minimap(game);
		}
		if (story.ModalOpen())
		{
			Panel(24, 140, float(m_WindowSizeX - 48), float(m_WindowSizeY - 270));
			if (story.m_Finished)
			{
				Text(44, 171, "부상", 1, 0.78f, 0.4f);
				Text(44, 209, "Enter: 치료 후 구시가지로 돌아갑니다. 게임 시간으로 10분이 흐릅니다.");
			}
			else if (story.m_Paused)
			{
				Text(44, 171, "일시 정지 / Esc: 계속   S: 저장   L: 불러오기   N: 새 게임", 1, 0.78f, 0.4f);
				Text(44, 210, "WASD: 이동   Shift: 달리기   Space: 회피\nE: 상호작용   C: 연락처   J: 일지\n마우스 왼쪽: 공격   오른쪽: 정밀 조준   F: 비살상 제압·구속\nTab 짧게: 직전 무기   길게: 무기 휠   R: 재장전   Q: 치료\n1: 맨손   2: 권총   3: 야구방망이   4: SMG   5: AR   6: 샷건\n마우스 휠: 화면 확대·축소");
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
				Text(44, 171, "일지 / J: 닫기", 1, 0.78f, 0.4f);
				Text(44, 205, story.JournalText());
			}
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
	Vec2 delta(target.x - game.m_Player.m_Position.x, target.y - game.m_Player.m_Position.y);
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
			Text(44, 210, "WASD: 이동   Shift: 달리기   Space: 회피\nE: 상호작용   왼쪽 클릭: 공격   오른쪽 클릭: 정밀 조준\nTab 짧게: 직전 무기   길게: 무기 휠   R: 재장전   Q: 치료\n1: 맨손   2: 권총   3: 야구방망이   4: SMG   5: AR   6: 샷건\nJ: 일지와 기술   F: 비살상 제압\n마우스 휠: 화면 확대·축소");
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

void Renderer::Crosshair(const TutorialGame& game, bool aiming, int x, int y)
{
	if (game.ModalOpen() || game.WeaponWheelOpen())
	{
		return;
	}
	UseMaterial(-1);
	glDisable(GL_DEPTH_TEST);
	float gap = (aiming ? 4.0f : 8.0f) + game.m_Player.m_Cooldown * 10;
	StrokeWidth(2);
	Tint(game.m_HitMarker > 0 ? 1 : 0.8f, game.m_HitMarker > 0 ? 0.5f : 0.95f, game.m_HitMarker > 0 ? 0.3f : 1, 0.95f);
	BeginMesh(Primitive::Lines);
	Vertex(x - gap - 6, float(y));
	Vertex(x - gap, float(y));
	Vertex(x + gap, float(y));
	Vertex(x + gap + 6, float(y));
	Vertex(float(x), y - gap - 6);
	Vertex(float(x), y - gap);
	Vertex(float(x), y + gap);
	Vertex(float(x), y + gap + 6);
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
	PointSize(3);
	BeginMesh(Primitive::Points);
	Vertex(float(x), float(y));
	SubmitMesh();
	PointSize(1);
	StrokeWidth(1);
}

void Renderer::Minimap(const TutorialGame& game)
{
	const StoryGame& story = static_cast<const StoryGame&>(game);
	const StoryWorld& world = story.World();
	if (m_WindowSizeX < 440 || m_WindowSizeY < 460)
	{
		return;
	}
	float panelWidth = (std::min)(286.0f, (std::max)(220.0f, m_WindowSizeX * 0.3f));
	float panelHeight = (std::min)(238.0f, float(m_WindowSizeY - 285));
	float left = m_WindowSizeX - panelWidth - 12;
	float top = 152;
	UseMaterial(-1);
	Panel(left, top, panelWidth, panelHeight);
	Text(left + 10, top + 19, story.m_MinimapMode == 1 ? "주변 지도  [M: 도시 지도]" : "도시 지도  [M: 닫기]", 0.8f, 0.88f, 0.9f);
	float areaWidth = panelWidth - 20;
	float areaHeight = panelHeight - 64;
	bool local = story.m_MinimapMode == 1;
	float worldWidth = local ? 380.0f : game.MapWidth();
	float worldHeight = local ? 380.0f : game.MapHeight();
	float originX = local ? (std::max)(0.0f, (std::min)(game.MapWidth() - worldWidth, game.m_Player.m_Position.x - worldWidth * 0.5f)) : 0;
	float originY = local ? (std::max)(0.0f, (std::min)(game.MapHeight() - worldHeight, game.m_Player.m_Position.y - worldHeight * 0.5f)) : 0;
	float scale = (std::min)(areaWidth / worldWidth, areaHeight / worldHeight);
	float mapLeft = left + 10 + (areaWidth - worldWidth * scale) * 0.5f;
	float mapTop = top + 28 + (areaHeight - worldHeight * scale) * 0.5f;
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
	quad(mapLeft, mapTop, worldWidth * scale, worldHeight * scale, 0.12f, 0.19f, 0.16f, 1);
	worldRect(Vec2(679, 432), 1342, 848, 0.23f, 0.27f, 0.25f, 1);
	for (const CityLayout::Park& park : CityLayout::Parks)
	{
		worldRect(park.m_Position, park.m_Size.x, park.m_Size.y, 0.22f, 0.40f, 0.27f, 1);
	}
	for (const CityLayout::Street& street : CityLayout::Streets)
	{
		float dx = street.m_To.x - street.m_From.x;
		float dy = street.m_To.y - street.m_From.y;
		worldShape(Vec2((street.m_From.x + street.m_To.x) * 0.5f, (street.m_From.y + street.m_To.y) * 0.5f),
			std::sqrt(dx * dx + dy * dy), street.m_Width, std::atan2(dy, dx) * 57.2957795f, true,
			street.m_Kind == 3 ? 0.4f : 0.52f, street.m_Kind == 3 ? 0.58f : 0.53f, 0.49f);
	}
	for (const Obstacle& obstacle : game.m_Obstacles)
	{
		if (obstacle.m_Style <= 2 || (obstacle.m_Style == 12 && obstacle.m_Height >= 6))
		{
			bool water = obstacle.m_Style == 2;
			const auto* binding = !water && obstacle.m_ArtScale > 0 ? WorldAssets::Definition(obstacle) : nullptr;
			if (binding)
			{
				worldShape(obstacle.m_Position, binding->m_Width * obstacle.m_ArtScale, binding->m_Depth * obstacle.m_ArtScale,
					obstacle.m_Yaw, false, 0.4f, 0.42f, 0.43f);
			}
			else
			{
				worldRect(obstacle.m_Position, obstacle.m_Size.x, obstacle.m_Size.y,
					water ? 0.17f : 0.4f, water ? 0.4f : 0.42f, water ? 0.56f : 0.43f, 1);
			}
		}
	}
	for (int village = 0; village < StoryWorld::VillageCount; ++village)
	{
		bool enabled = world.Villages()[village].m_PhoneEnabled;
		marker(StoryWorld::RelayPosition(village), 2, enabled ? 0.2f : 0.5f, enabled ? 0.85f : 0.3f, enabled ? 1.0f : 0.3f);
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
		if (local && inside(landmark.m_Stop))
		{
			Vec2 label = point(landmark.m_Stop);
			std::string name = KoreanLabel(landmark.m_Name);
			if (label.x + m_TextFont.Measure(name) < mapRight && label.y > mapTop + 12)
				labels.push_back({ label, name });
		}
	}
	for (int route = 0; route < 5; ++route)
	{
		marker(StoryWorld::RoutePosition(route), 2, world.Routes()[route].m_Blocked ? 1.0f : 0.35f,
			world.Routes()[route].m_Blocked ? 0.25f : 0.8f, 0.2f);
	}
	for (const StoryNpc& npc : world.Npcs())
	{
		float x = npc.m_Position.x - game.m_Player.m_Position.x;
		float y = npc.m_Position.y - game.m_Player.m_Position.y;
		if (npc.m_Health <= 0 || npc.m_Detained || npc.m_Departed || x * x + y * y > 190 * 190)
		{
			continue;
		}
		int relation = world.PlayerRelation(npc.m_Faction);
		marker(npc.m_Position, 1.4f, npc.m_Guard ? relation <= -30 ? 1.0f : relation >= 30 ? 0.3f : 0.95f : 0.75f,
			npc.m_Guard ? relation <= -30 ? 0.2f : relation >= 30 ? 0.9f : 0.65f : 0.8f, npc.m_Guard ? 0.3f : 0.85f);
	}
	if (!world.PlayerHasEvidence())
	{
		marker(story.Target(), 2.5f, 1, 0.85f, 0.2f);
	}
	marker(game.m_Player.m_Position, 3, 0.25f, 0.85f, 1);
	UseMaterial(-1);
	SubmitVertices(mapVertices, Multiply(m_Projection, m_Transform));
	for (const auto& label : labels)
	{
		Text(label.first.x, label.first.y, label.second, 0.95f, 0.88f, 0.67f);
	}
	Vec2 player = point(game.m_Player.m_Position);
	Vec2 facing(player.x + game.m_Player.m_Facing.x * 9, player.y - game.m_Player.m_Facing.y * 9);
	UseMaterial(-1);
	Tint(0.5f, 0.95f, 1);
	StrokeWidth(2);
	BeginMesh(Primitive::Lines);
	Vertex(player.x, player.y);
	Vertex((std::max)(mapLeft, (std::min)(mapRight, facing.x)), (std::max)(mapTop, (std::min)(mapBottom, facing.y)));
	SubmitMesh();
	StrokeWidth(1);
	Text(mapRight - m_TextFont.Measure("북") - 2, mapTop + 12, "북", 0.85f, 0.9f, 0.85f);
	Text(left + 10, top + panelHeight - 18, "내 위치", 0.25f, 0.85f, 1);
	Text(left + 76, top + panelHeight - 18, "단서", 1, 0.85f, 0.2f);
	Text(left + 148, top + panelHeight - 18, "명소", 0.8f, 0.65f, 1);
}
