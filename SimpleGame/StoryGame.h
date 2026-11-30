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
	std::string InteractionPrompt(const Character*& speaker) const;
	Vec2 Target() const override;
	bool IsStoryMode() const override { return true; }
	std::string TimeAndRelations() const;
	std::string JournalText() const;
	std::string OptionText() const;
	bool SaveGame(const char* path) const;
	bool LoadGame(const char* path);
	const StoryWorld& World() const { return m_World; }

private:
	bool CanUseCamera() const;
	bool CanReachBag() const;
	const StoryNpc* NearestInteractionNpc() const;
	void Interact();
	void Attack(bool nonlethal);
	void SyncWorldVisuals();
	void UpdateEffects(float dt);
	void ReturnFromInjury();
	void OpenPhone();
	StoryWorld m_World;
	GameInput m_CurrentInput;
	std::vector<StoryDialogueOption> m_Options;
	int m_TalkTarget = -1;
	bool m_MedicineRewarded = false;
	bool m_BagContentsClaimed = false;
	unsigned int m_LastNewsSerial = 0;
};
