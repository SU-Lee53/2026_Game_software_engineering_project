#include "stdafx.h"
#include "Renderer.h"
#include "StoryGame.h"
#include "ProfileLog.h"
#include <algorithm>
#include <sstream>
#include <iomanip>

void Renderer::Text(float x, float y, const std::string& text, float r, float g, float b)
{
	Tint(r, g, b);
	std::string line;
	float row = y;
	for (unsigned char character : text)
	{
		if (character == '\n' || x + line.size() * 8 > m_WindowSizeX - 28)
		{
			DrawLabel(x, row, 0, line);
			row += 21;
			line.clear();
		}
		if (character != '\n')
		{
			line += character;
		}
	}
	DrawLabel(x, row, 0, line);
}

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
	if (game.IsStoryMode())
	{
		const StoryGame& story = static_cast<const StoryGame&>(game);
		Panel(12, 12, float(m_WindowSizeX - 24), 130);
		Text(26, 34, "SINHANG / LIVING CITY", 0.95f, 0.72f, 0.36f);
		Text(26, 58, story.Objective());
		std::ostringstream status;
		status << "HP " << story.m_Player.m_Health << "/" << story.MaxHealth() << "   "
			<< (story.m_Weapon == 1 ? "PISTOL" : story.m_Weapon == 2 ? "BATON" : "FISTS")
			<< "   Ammo " << story.m_Ammo << "/" << story.m_Reserve << "   Medkits " << story.m_Heals;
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
		performance << "   Draw calls/frame (prev): ";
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
			float sx = m_WindowSizeX * 0.5f + (delta.x - delta.y) * 0.7071068f * m_Scale;
			float sy = m_WindowSizeY * 0.5f - (delta.x + delta.y) * 0.7071068f * 0.5373f * m_Scale;
			sx = (std::max)(25.0f, (std::min)(float(m_WindowSizeX - 125), sx));
			sy = (std::max)(145.0f, (std::min)(float(m_WindowSizeY - 145), sy));
			Text(sx, sy, "v LAST LEAD", 1, 0.8f, 0.3f);
		}
		if (story.m_Journal || story.m_Paused || story.m_Choice || story.m_Finished || !story.m_Dialogue.empty())
		{
			Panel(24, 140, float(m_WindowSizeX - 48), float(m_WindowSizeY - 270));
			if (story.m_Finished)
			{
				Text(44, 171, "INJURED", 1, 0.78f, 0.4f);
				Text(44, 209, "Enter: return to village after treatment. Ten game minutes will pass.");
			}
			else if (story.m_Paused)
			{
				Text(44, 171, "PAUSED / Esc: resume   S: save   L: load   N: new world", 1, 0.78f, 0.4f);
				Text(44, 210, "WASD: move   Shift: run   Space: dodge\nE: interact   C: contacts   Tab: journal\nLMB: attack   RMB: precise aim   F: nonlethal/restrain\n1: fists   2: pistol   3: baton   R: reload   Q: heal");
			}
			else if (story.m_Choice)
			{
				Text(44, 171, story.m_Dialogue, 1, 0.78f, 0.4f);
				Text(44, 255, story.OptionText());
			}
			else if (!story.m_Dialogue.empty())
			{
				Text(44, 178, story.m_Dialogue);
				Text(44, 330, "E / Enter: continue");
			}
			else
			{
				Text(44, 171, "JOURNAL / Tab: close", 1, 0.78f, 0.4f);
				Text(44, 205, story.JournalText());
			}
		}
		return;
	}
	Panel(12, 12, float(m_WindowSizeX - 24), 130);
	Text(26, 34, game.m_FirstLevel ? "SINHANG / LEVEL 1 - HUNTING GROUNDS" : "SINHANG OUTSKIRTS / THE RESERVOIR BAG", 0.95f, 0.72f, 0.36f);
	Text(26, 58, game.Objective());
	std::ostringstream status;
	status << "HP " << game.m_Player.m_Health << "/" << game.MaxHealth() << "   " << (game.m_Weapon == 1 ? "PISTOL" : game.m_Weapon == 2 ? "BATON" : "FISTS")
		<< "   Ammo " << game.m_Ammo << "/" << game.m_Reserve << "   Medkits " << game.m_Heals
		<< "   Lv " << game.m_Level << " XP " << game.m_Xp << "/" << game.NextLevelXp() << "   " << int(game.m_Elapsed) / 60 << ":" << (int(game.m_Elapsed) % 60 < 10 ? "0" : "") << int(game.m_Elapsed) % 60;
	Text(26, 82, status.str());
	Text(26, 104, game.m_Reload > 0 ? "RELOADING..." : aiming ? "PRECISION AIM / movement slowed" : game.m_FirstLevel ? "Tab: stats (" + std::to_string(game.m_Points) + " points)   Esc: pause" : "Tab: journal   Esc: pause", 0.5f, 0.75f, 0.78f);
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
	performance << "   Draw calls/frame (prev): ";
	if (m_HasFrame)
	{
		performance << m_LastDrawCalls + m_LastTextDrawCalls
			<< "   Geometry: " << m_LastDrawCalls << "   Text: " << m_LastTextDrawCalls;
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
	float sx = m_WindowSizeX * 0.5f + (delta.x - delta.y) * 0.7071068f * m_Scale;
	float sy = m_WindowSizeY * 0.5f - (delta.x + delta.y) * 0.7071068f * 0.5373f * m_Scale;
	sx = (std::max)(25.0f, (std::min)(float(m_WindowSizeX - 125), sx));
	sy = (std::max)(145.0f, (std::min)(float(m_WindowSizeY - 145), sy));
	Text(sx, sy, "v OBJECTIVE", 1, 0.8f, 0.3f);
	if (game.m_Journal || game.m_Paused || game.m_Choice || game.m_Finished || !game.m_Dialogue.empty())
	{
		Panel(24, 140, float(m_WindowSizeX - 48), float(m_WindowSizeY - 270));
		if (game.m_Finished)
		{
			Text(44, 171, "THE RESERVOIR BAG / COMPLETE", 1, 0.78f, 0.4f);
			Text(44, 209, game.m_ReportedEvidence ? "Evidence reported to the organization. Trust gained; the trail leaves your hands." : "Evidence concealed. The police evidence drive remains in your inventory.");
			std::ostringstream result;
			result << "Organization: " << game.m_Organization << "   Residents: " << game.m_ResidentsRep << "   Corporate alert: " << game.m_CorporateAlert
				<< "\nXP: " << game.m_Xp << "   Level: " << game.m_Level << "   Guards defeated: " << game.m_Defeated << "/3"
				<< "\nMedicine: " << (game.m_Medicine == 2 ? "delivered" : "not delivered") << "   Camera: " << (game.m_Camera == 1 ? "disabled quietly" : game.m_Camera == 2 ? "destroyed" : "active")
				<< "\nRecovered: pistol, ammunition" << (game.m_ReportedEvidence ? "" : ", police evidence drive");
			Text(44, 272, result.str());
			Text(44, 384, "Enter: enter Level 1");
		}
		else if (game.m_Paused)
		{
			Text(44, 171, "PAUSED / Esc: resume   N: new Level 1 run   T: restart tutorial");
			Text(44, 210, "WASD: move   Shift: run   Space: dodge\nE: interact   LMB: attack   RMB: precise aim\n1: fists   2: pistol   3: baton   F: nonlethal subdue\nR: reload   Q: heal   Tab: journal and skills");
		}
		else if (game.m_Choice)
		{
			Text(44, 171, "A POLICE SERIAL NUMBER. FROM YOUR OLD CASE.", 1, 0.78f, 0.4f);
			Text(44, 214, "1: Report the evidence drive. Organization +3, XP +100.\n2: Hide the evidence drive. Organization -1, XP +120; retain evidence.");
		}
		else if (!game.m_Dialogue.empty())
		{
			Text(44, 178, game.m_Dialogue);
			Text(44, 285, "E / Enter: continue");
		}
		else if (game.m_FirstLevel)
		{
			Text(44, 171, "LEVEL 1 / CHARACTER STATS - Tab: close", 1, 0.78f, 0.4f);
			std::ostringstream stats;
			stats << "Level " << game.m_Level << "   Total XP " << game.m_Xp << "   Next level at " << game.NextLevelXp()
				<< "\nUnspent points: " << game.m_Points << "   Allocated: " << game.m_SpentPoints
				<< "\n1 Shooting " << game.m_Skills[0] << "   Pistol damage: " << 28 + game.m_Skills[0] * 4 + game.DamageBonus()
				<< "   Reload: " << 1.5f / (1 + game.m_Skills[0] * 0.15f) << "s"
				<< "\n2 Strength " << game.m_Skills[1] << "   Baton damage: " << 32 + game.m_Skills[1] * 5 + game.DamageBonus()
				<< "   Incoming hit: " << (std::max)(2, 12 - game.m_Skills[1])
				<< "\n3 Vitality " << game.m_Skills[2] << "   Max HP: " << game.MaxHealth() << " (+15 per point)"
				<< "\n4 Agility " << game.m_Skills[3] << "   Movement: " << 100 + game.m_Skills[3] * 4 << "%"
				<< "\nEach level: +10 max HP, +2 damage, +1 stat point. Level cap: 50."
				<< "\nWave " << game.m_Wave << "   Defeated " << game.m_Defeated << "   Map seed " << game.m_MapSeed
				<< "\nLoot: red = medkit, gold = ammo, blue = XP crystal. E: collect."
				<< "\n" << game.Objective();
			Text(44, 210, stats.str());
		}
		else
		{
			Text(44, 171, "JOURNAL / Tab: close", 1, 0.78f, 0.4f);
			Text(44, 201, game.Objective());
			Text(44, 235, std::string("Medicine delivery: ") + (game.m_Medicine == 0 ? "talk to the shopkeeper" : game.m_Medicine == 1 ? "medicine in inventory; visit fisherman" : "complete (+2 medkits, +2 resident reputation)"));
			Text(44, 270, std::string("Blind eye: ") + (game.m_Camera == 0 ? "E at camera to investigate, or shoot it" : game.m_Camera == 1 ? "disabled quietly (+60 XP)" : "destroyed (+25 XP, +2 corporate alert)"));
			std::ostringstream skills;
			skills << "Skill points: " << game.m_Points << " / Press 1-4 to spend\n1 Shooting " << game.m_Skills[0] << " (damage/reload)  2 Enforcement " << game.m_Skills[1]
				<< " (melee/armor)\n3 Investigation " << game.m_Skills[2] << " (camera XP)  4 Streetwise " << game.m_Skills[3] << " (dialogue reputation)";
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
