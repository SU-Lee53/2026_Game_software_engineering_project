#pragma once

#include <string>
#include <vector>
#include <array>
#include <chrono>
#include <cstdint>
#include "Actor.h"

struct Obstacle : Actor
{
	Obstacle(Vec2 position, Vec2 size, float height, int style, const char* name)
		: m_Size(size), m_Height(height), m_Style(style)
	{
		m_Position = position;
		m_Name = name;
	}
	Vec2 m_Size;
	float m_Height;
	int m_Style;
	float m_ArtScale = 0;
	float m_Yaw = 0;
	float m_ArtElevation = 0;
	int m_ArtDistrict = -1;
	std::string m_ResourceModel;
};

enum class EffectKind { Shot, ScatterBlast, Pellet, Swing, Impact, Hit, DashTrail, Dust };

struct CombatEffect : Actor
{
	EffectKind m_Kind;
	Vec2 m_End;
	float m_Age = 0;
	float m_Lifetime = 0.35f;
};

struct Character : Actor
{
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
	bool m_PhoneCall = false;
};

enum class LootKind { Medicine, Ammunition, Crystal };

struct Loot : Actor
{
	Loot(Vec2 position, LootKind kind) : m_Kind(kind)
	{
		m_Position = position;
	}
	LootKind m_Kind;
};

enum class Weapon { Unarmed, Pistol, Bat, Smg, AssaultRifle, Shotgun, Count };

constexpr int WeaponCount = static_cast<int>(Weapon::Count);
constexpr float WeaponSlotAngle = 6.283185307f / WeaponCount;
constexpr float WeaponWheelOuterScale = 0.34f;
constexpr float WeaponWheelInnerRatio = 0.39f;

struct WeaponInfo
{
	const char* m_Name;
	int m_MagazineSize;
	int m_StartingReserve;
	int m_Damage;
	float m_Range;
	float m_Cooldown;
	float m_ReloadTime;
	float m_HipWidth;
	float m_AimWidth;
	float m_Spread;
	float m_DamageFalloff;
};

const WeaponInfo& GetWeaponInfo(Weapon weapon);
bool IsFirearm(Weapon weapon);

struct WeaponAmmo
{
	bool m_Owned = false;
	int m_Loaded = 0;
	int m_Reserve = 0;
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
	virtual ~TutorialGame() = default;
	static constexpr float WorldWidth = 360;
	static constexpr float WorldHeight = 280;
	virtual float MapWidth() const { return WorldWidth; }
	virtual float MapHeight() const { return WorldHeight; }
	static Vec2 CameraPosition() { return Vec2(240, 160); }
	static Vec2 BagPosition() { return Vec2(290, 222); }
	void Reset();
	void StartLevel();
	int MaxHealth() const;
	int NextLevelXp() const;
	int DamageBonus() const;
	void (*m_PlayShotSound)(Weapon) = nullptr;
	Weapon EquippedWeapon() const { return m_Weapon; }
	const WeaponAmmo& AmmoFor(Weapon weapon) const { return m_Weapons[static_cast<int>(weapon)]; }
	bool ModalOpen() const;
	bool IsHealing() const { return m_HealDeadline != std::chrono::steady_clock::time_point{}; }
	float HealingProgress() const;
	void CancelHealing() { m_HealDeadline = {}; }
	void UpdateHealing(bool released = false);
	void EquipPreviousWeapon();
	bool OpenWeaponWheel();
	bool WeaponWheelOpen() const { return m_WeaponWheelOpen; }
	Weapon WeaponWheelSelection() const { return m_WeaponWheelSelection; }
	void PointWeaponWheel(float x, float y, float viewportSize);
	void CloseWeaponWheel(bool equip);
	bool m_FirstLevel = false;
	unsigned int m_MapSeed = 0;
	unsigned int m_WorldVersion = 0;
	int m_Wave = 1;
	int m_SpentPoints = 0;
	float m_WaveDelay = 0;
	std::vector<Loot> m_Loot;
	virtual void Update(float dt, const GameInput& input);
	virtual void Press(unsigned char key);
	virtual std::string Objective() const;
	virtual std::string Interaction() const;
	virtual bool IsStoryMode() const { return false; }
	bool IsBlocked(Vec2 point, float radius = 0.65f) const;
	bool ClearSight(Vec2 start, Vec2 end) const;
	virtual Vec2 Target() const;

	// Persistent render controls; frame graphs copy these roots and their children.
	Actor m_WorldRoot;
	Actor m_TerrainActor;
	Actor m_OverlayRoot;
	Actor m_HudActor;
	Actor m_CrosshairActor;
	Actor m_CameraActor;
	Actor m_BagActor;
	Actor m_CampfireActor;
	Character m_Player;
	std::vector<Character> m_Residents;
	std::vector<Character> m_Enemies;
	std::vector<Obstacle> m_Obstacles;
	std::vector<CombatEffect> m_Effects;
	float m_HitMarker = 0;
	int m_Quest = 0;
	int m_Medicine = 0;
	int m_Camera = 0;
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

protected:
	void BuildRegionWorld();
	void RebuildObstacleIndex();

	void AddEffect(EffectKind kind, Vec2 start, Vec2 end, float lifetime);
	void Move(Character& actor, Vec2 delta);

	bool EquipWeapon(Weapon weapon);
	virtual void ShowNotice(std::string message);
	void SelectWeaponShortcut(unsigned char key);
	void GrantFirearms(int pistolReserve);
	void AddReserveAmmo(Weapon weapon, int rounds);
	void BeginHealing();
	void BeginReload();
	void UpdateReload(float dt);
	bool BeginAttack(Weapon weapon);
	struct AttackHit
	{
		int m_Index;
		bool m_Guard;
		float m_Damage;
	};
	struct AttackResult
	{
		std::vector<AttackHit> m_Hits;
		bool m_HitCamera = false;
	};
	AttackResult ResolveAttack(Weapon weapon, Vec2 direction, bool aiming, bool story);
	int AttackDamage(Weapon weapon, float distance) const;

	Weapon m_Weapon = Weapon::Unarmed;
	Weapon m_PreviousWeapon = Weapon::Unarmed;
	std::array<WeaponAmmo, WeaponCount> m_Weapons = {};


private:
	void Interact();
	void Attack(bool nonlethal);
	void Reward(int xp);
	void SaveCheckpoint();
	void Respawn();
	int NearestResident() const;
	GameInput m_Input;
	std::chrono::steady_clock::time_point m_HealDeadline;
	bool m_WeaponWheelOpen = false;
	Weapon m_WeaponWheelSelection = Weapon::Unarmed;
	static const int ObstacleGridWidth = 35;
	static const int ObstacleGridHeight = 22;
	static const int ObstacleCellSize = 40;
	std::array<std::vector<unsigned int>, ObstacleGridWidth * ObstacleGridHeight> m_ObstacleGrid;
	mutable std::vector<std::uint32_t> m_QueryStamps;
	mutable std::uint32_t m_QuerySerial = 0;
	bool m_ObstacleIndexReady = false;
	Vec2 m_SavedPosition;
	std::vector<Character> m_SavedEnemies;
	std::vector<Character> m_SavedResidents;
	int m_SavedMedicine = 0;
	int m_SavedCamera = 0;
	int m_SavedDefeated = 0;
	Weapon m_SavedWeapon = Weapon::Unarmed;
	Weapon m_SavedPreviousWeapon = Weapon::Unarmed;
	std::array<WeaponAmmo, WeaponCount> m_SavedWeapons = {};
	int m_SavedHeals = 0;
	int m_SavedXp = 0;
	int m_SavedLevel = 1;
	int m_SavedPoints = 0;
	int m_SavedSkills[4] = {};
	int m_SavedOrganization = 0;
	int m_SavedResidentsRep = 0;
	int m_SavedAlert = 0;
};
