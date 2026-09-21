#pragma once

#include <string>
#include <vector>

struct Vec2
{
	float x = 0;
	float y = 0;
	Vec2() = default;
	Vec2(float px, float py) : x(px), y(py) {}
};

struct Obstacle
{
	Vec2 m_Position;
	Vec2 m_Size;
	float m_Height;
	int m_Style;
	const char* m_Name;
};

enum class EffectKind { Shot, Swing, Impact, Hit };

struct CombatEffect
{
	EffectKind m_Kind;
	Vec2 m_Start;
	Vec2 m_End;
	float m_Age = 0;
	float m_Lifetime = 0.35f;
};

struct Actor
{
	Vec2 m_Position;
	Vec2 m_Home;
	Vec2 m_Facing = Vec2(0, -1);
	int m_Health = 100;
	float m_Cooldown = 0;
	float m_WalkPhase = 0;
	float m_Moving = 0;
	float m_HitFlash = 0;
	bool m_Alert = false;
	bool m_Surrender = false;
	bool m_Reported = false;
	const char* m_Name = "";
};

enum class LootKind { Medicine, Ammunition, Crystal };

struct Loot
{
	Vec2 m_Position;
	LootKind m_Kind;
};

struct GameInput
{
	bool m_Keys[256] = {};
	bool m_Fire = false;
	bool m_Aim = false;
	bool m_Run = false;
	Vec2 m_Target;
};

class TutorialGame
{
public:
	TutorialGame();
	static constexpr float WorldWidth = 360;
	static constexpr float WorldHeight = 280;
	static Vec2 CameraPosition() { return Vec2(240, 160); }
	static Vec2 BagPosition() { return Vec2(290, 222); }
	void Reset();
	void StartLevel();
	int MaxHealth() const;
	int NextLevelXp() const;
	int DamageBonus() const;
	bool m_FirstLevel = false;
	unsigned int m_MapSeed = 0;
	int m_Wave = 1;
	int m_SpentPoints = 0;
	float m_WaveDelay = 0;
	std::vector<Loot> m_Loot;
	void Update(float dt, const GameInput& input);
	void Press(unsigned char key);
	std::string Objective() const;
	std::string Interaction() const;
	bool IsBlocked(Vec2 point, float radius = 0.65f) const;
	bool ClearSight(Vec2 start, Vec2 end) const;
	Vec2 Target() const;

	Actor m_Player;
	std::vector<Actor> m_Residents;
	std::vector<Actor> m_Enemies;
	std::vector<Obstacle> m_Obstacles;
	std::vector<CombatEffect> m_Effects;
	float m_HitMarker = 0;
	int m_Quest = 0;
	int m_Medicine = 0;
	int m_Camera = 0;
	int m_Weapon = 0;
	int m_Ammo = 0;
	int m_Reserve = 0;
	int m_Heals = 1;
	int m_Xp = 0;
	int m_Level = 1;
	int m_Points = 0;
	int m_Skills[4] = { 0, 0, 1, 0 };
	int m_Organization = 0;
	int m_ResidentsRep = 0;
	int m_CorporateAlert = 0;
	int m_Defeated = 0;
	bool m_Paused = false;
	bool m_Journal = false;
	bool m_Choice = false;
	bool m_Finished = false;
	bool m_ReportedEvidence = false;
	bool m_Checkpoint = false;
	float m_Reload = 0;
	float m_Dodge = 0;
	float m_DodgeCooldown = 0;
	float m_Noise = 0;
	float m_Elapsed = 0;
	float m_TraceTime = 0;
	Vec2 m_TraceEnd;
	std::string m_Message;
	std::string m_Dialogue;

private:
	void UpdateLevel(float dt);
	void CollectLoot();
	void SpawnWave();
	void BuildWorld();
	void AddEffect(EffectKind kind, Vec2 start, Vec2 end, float lifetime);
	void Move(Actor& actor, Vec2 delta);
	void Interact();
	void Attack(bool nonlethal);
	void Reward(int xp);
	void SaveCheckpoint();
	void Respawn();
	int NearestResident() const;
	GameInput m_Input;
	Vec2 m_SavedPosition;
	std::vector<Actor> m_SavedEnemies;
	std::vector<Actor> m_SavedResidents;
	int m_SavedMedicine = 0;
	int m_SavedCamera = 0;
	int m_SavedDefeated = 0;
	int m_SavedAmmo = 0;
	int m_SavedReserve = 0;
	int m_SavedHeals = 0;
	int m_SavedXp = 0;
	int m_SavedLevel = 1;
	int m_SavedPoints = 0;
	int m_SavedSkills[4] = {};
	int m_SavedOrganization = 0;
	int m_SavedResidentsRep = 0;
	int m_SavedAlert = 0;
};
