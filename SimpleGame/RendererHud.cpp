#include "stdafx.h"
#include "Renderer.h"
#include "StoryGame.h"
#include "ProfileLog.h"
#include <algorithm>
#include <sstream>
#include <iomanip>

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

void Renderer::Hud(const TutorialGame& game, bool aiming)
{
	ProfileLog::Scope profile("render.hud");
	float scale = CameraScale();
	if (game.IsStoryMode())
	{
		const StoryGame& story = static_cast<const StoryGame&>(game);
		Panel(12, 12, float(m_WindowSizeX - 24), 130);
		Text(26, 34, "신항 / 살아 있는 도시", 0.95f, 0.72f, 0.36f);
		Text(26, 58, story.Objective());
		std::ostringstream status;
		status << "체력 " << story.m_Player.m_Health << "/" << story.MaxHealth() << "   "
			<< (story.m_Weapon == 1 ? "권총" : story.m_Weapon == 2 ? "진압봉" : "맨손")
			<< "   탄약 " << story.m_Ammo << "/" << story.m_Reserve << "   구급약 " << story.m_Heals;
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
		if (story.m_Journal || story.m_Paused || story.m_Choice || story.m_Finished || !story.m_Dialogue.empty())
		{
			Panel(24, 140, float(m_WindowSizeX - 48), float(m_WindowSizeY - 270));
			if (story.m_Finished)
			{
				Text(44, 171, "부상", 1, 0.78f, 0.4f);
				Text(44, 209, "Enter: 치료 후 마을로 돌아갑니다. 게임 시간으로 10분이 흐릅니다.");
			}
			else if (story.m_Paused)
			{
				Text(44, 171, "일시 정지 / Esc: 계속   S: 저장   L: 불러오기   N: 새 게임", 1, 0.78f, 0.4f);
				Text(44, 210, "WASD: 이동   Shift: 달리기   Space: 회피\nE: 상호작용   C: 연락처   Tab: 일지\n왼쪽 클릭: 공격   오른쪽 클릭: 정밀 조준   F: 비살상 제압·구속\n1: 맨손   2: 권총   3: 진압봉   R: 재장전   Q: 치료\n마우스 휠: 화면 확대·축소");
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
				Text(44, 171, "일지 / Tab: 닫기", 1, 0.78f, 0.4f);
				Text(44, 205, story.JournalText());
			}
		}
		return;
	}
	Panel(12, 12, float(m_WindowSizeX - 24), 130);
	Text(26, 34, game.m_FirstLevel ? "신항 / 레벨 1 — 사냥터" : "신항 외곽 / 저수지의 가방", 0.95f, 0.72f, 0.36f);
	Text(26, 58, game.Objective());
	std::ostringstream status;
	status << "체력 " << game.m_Player.m_Health << "/" << game.MaxHealth() << "   " << (game.m_Weapon == 1 ? "권총" : game.m_Weapon == 2 ? "진압봉" : "맨손")
		<< "   탄약 " << game.m_Ammo << "/" << game.m_Reserve << "   구급약 " << game.m_Heals
		<< "   레벨 " << game.m_Level << "   경험치 " << game.m_Xp << "/" << game.NextLevelXp() << "   " << int(game.m_Elapsed) / 60 << ":" << (int(game.m_Elapsed) % 60 < 10 ? "0" : "") << int(game.m_Elapsed) % 60;
	Text(26, 82, status.str());
	Text(26, 104, game.m_Reload > 0 ? "재장전 중…" : aiming ? "정밀 조준 / 이동 속도 감소" : game.m_FirstLevel ? "Tab: 능력치 (" + std::to_string(game.m_Points) + "점)   Esc: 일시 정지" : "Tab: 일지   Esc: 일시 정지", 0.5f, 0.75f, 0.78f);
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
	if (game.m_Journal || game.m_Paused || game.m_Choice || game.m_Finished || !game.m_Dialogue.empty())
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
			Text(44, 210, "WASD: 이동   Shift: 달리기   Space: 회피\nE: 상호작용   왼쪽 클릭: 공격   오른쪽 클릭: 정밀 조준\n1: 맨손   2: 권총   3: 진압봉   F: 비살상 제압\nR: 재장전   Q: 치료   Tab: 일지와 기술\n마우스 휠: 화면 확대·축소");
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
			Text(44, 171, "레벨 1 / 능력치 — Tab: 닫기", 1, 0.78f, 0.4f);
			std::ostringstream stats;
			stats << "레벨 " << game.m_Level << "   누적 경험치 " << game.m_Xp << "   다음 레벨에 필요한 경험치 " << game.NextLevelXp()
				<< "\n남은 포인트 " << game.m_Points << "   사용한 포인트 " << game.m_SpentPoints
				<< "\n1 사격 " << game.m_Skills[0] << "   권총 피해량 " << 28 + game.m_Skills[0] * 4 + game.DamageBonus()
				<< "   재장전 시간 " << 1.5f / (1 + game.m_Skills[0] * 0.15f) << "초"
				<< "\n2 근력 " << game.m_Skills[1] << "   진압봉 피해량 " << 32 + game.m_Skills[1] * 5 + game.DamageBonus()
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
			Text(44, 171, "일지 / Tab: 닫기", 1, 0.78f, 0.4f);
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
	if (game.m_Journal || game.m_Paused || game.m_Choice || game.m_Finished || !game.m_Dialogue.empty())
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
