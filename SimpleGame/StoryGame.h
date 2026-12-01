#pragma once

#include "TutorialGame.h"
#include "StoryWorld.h"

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
	std::string Objective() const override;
	std::string Interaction() const override;
	Vec2 Target() const override;
	bool IsStoryMode() const override { return true; }
	struct ActionHint
	{
		Vec2 m_Position;
		char m_Key;
		std::string m_Label;
	};
	ActionHint NearbyAction() const;
	std::string Clock() const;
	bool HasNotice() const { return m_NoticeTime > 0; }
	std::string TimeAndRelations() const;
	std::string JournalText() const;
	std::string OptionText() const;
	const Character* DialogueSpeaker() const;
	const std::vector<StoryDialogueOption>& DialogueOptions() const { return m_Options; }
	bool SaveGame(const char* path) const;
	bool LoadGame(const char* path);
	const StoryWorld& World() const { return m_World; }

private:
	const StoryNpc* NearestSpeaker() const;
	int SubduableGuard() const;
	void ShowNotice(std::string message);
	void Interact();
	void Attack(bool nonlethal);
	void SyncWorldVisuals();
	void UpdateEffects(float dt);
	void UpdatePlayer(float dt, const GameInput& input);
	void ReturnFromInjury();
	void OpenPhone();
	StoryWorld m_World;
	GameInput m_CurrentInput;
	std::vector<StoryDialogueOption> m_Options;
	int m_TalkTarget = -1;
	int m_WaitSecondsRemaining = 0;
	float m_NoticeTime = 0;
	bool m_MedicineRewarded = false;
	bool m_BagContentsClaimed = false;
	unsigned int m_LastNewsSerial = 0;
};
