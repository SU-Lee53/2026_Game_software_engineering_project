#pragma once

#include "TutorialGame.h"
#include "StoryWorld.h"

struct ScooterState
{
	static constexpr float ModelScale = 1.65f;
	static constexpr float ImpactDuration = 0.22f;
	Vec2 m_Position;
	float m_Heading = 0;
	float m_Speed = 0;
	float m_WheelAngle = 0;
	float m_LeanDegrees = 0;
	float m_ImpactTime = 0;
	bool m_Ridden = false;
	bool m_Parking = false;
};

class StoryGame : public TutorialGame
{
public:
	StoryGame();
	float MapWidth() const override { return StoryWorld::MapWidth; }
	float MapHeight() const override { return StoryWorld::MapHeight; }
	void StartNewGame();
	int m_MinimapMode = 1;
	void Update(float dt, const GameInput& input) override;
	void Press(unsigned char key) override;
	void Press(unsigned char key, const GameInput& input);
	bool AimingCan() const { return m_AimingCan; }
	void CancelCanAim() { m_AimingCan = false; }
	void ReleaseCan(Vec2 target);
	std::string Objective() const override;
	StoryObjective ActiveObjective() const;
	const ScooterState& Scooter() const { return m_Scooter; }
	bool NearScooter() const;
	void (*m_PlayScooterImpact)() = nullptr;
	bool CanChainDash() const { return m_ChainWindow > 0; }
	std::string Interaction() const override;
	Vec2 Target() const override;
	bool SimulationPaused() const
	{
		return m_Paused || m_Journal || m_Choice || !m_Dialogue.empty() || WeaponWheelOpen();
	}
	bool IsStoryMode() const override { return true; }
	struct ActionHint
	{
		Vec2 m_Position;
		char m_Key;
		std::string m_Label;
		const Character* m_Speaker = nullptr;
	};
	ActionHint NearbyAction() const;
	std::string Clock() const;
	bool HasNotice() const { return m_NoticeTime > 0; }
	std::string TimeAndRelations() const;
	std::string JournalText() const;
	std::string CaseJournalText() const;
	bool ShowingJournalOverview() const { return m_ShowJournalOverview; }
	std::string OptionText() const;
	const Character* DialogueSpeaker() const;
	const std::vector<StoryDialogueOption>& DialogueOptions() const { return m_Options; }
	bool SaveGame(const char* path) const;
	bool LoadGame(const char* path);
	const StoryWorld& World() const { return m_World; }

private:
	void ResetStoryActors();
	void PopulateStoryWorld(StoryWorld& world) const;
	void ResetStorySession();
	void ShowNotice(std::string message) override;
	enum class InteractionKind { None, Can, Supply, Network, Camera, Bag, Receipt, BusStop, Person };
	struct InteractionTarget
	{
		InteractionKind m_Kind = InteractionKind::None;
		const StoryNpc* m_Npc = nullptr;
		ActionHint m_Hint = {};
		size_t m_SupplyIndex = 0;
	};
	InteractionTarget SelectInteraction() const;
	void Interact();
	void ClaimBagContents();
	void Attack(bool nonlethal);
	void SyncWorldVisuals(float dt = 0);
	void UpdateEffects(float dt);
	void UpdatePlayer(float dt, const GameInput& input);
	bool ScooterFits(Vec2 center, float heading) const;
	void ParkScooterNearPlayer();
	void ToggleScooter();
	void DismountScooter();
	void RideScooter(float dt, Vec2 input, bool brake);
	ScooterState m_Scooter;
	void ReturnFromInjury();
	void OpenPhone();
	void SetCurrentInput(const GameInput& input);
	StoryWorld m_World;
	GameInput m_CurrentInput;
	Vec2 m_DodgeDirection;
	float m_ChainWindow = 0;
	float m_BurstTime = 0;
	Vec2 m_TrailStart;
	Vec2 m_CursorOffset;
	std::vector<StoryDialogueOption> m_Options;
	int m_TalkTarget = -1;
	bool m_ShowJournalOverview = false;
	bool m_AimingCan = false;
	int m_WaitSecondsRemaining = 0;
	float m_NoticeTime = 0;
	bool m_MedicineRewarded = false;
	bool m_BagContentsClaimed = false;
	unsigned int m_LastNewsSerial = 0;
};
