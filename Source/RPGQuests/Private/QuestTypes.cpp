#include "QuestTypes.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(QuestTypes)

#define LOCTEXT_NAMESPACE "RPGQuests"

FQuestDifficultyRule FQuestDifficultyRule::MakeDefault(EQuestDifficulty InDifficulty)
{
	// Docs/Design/Combat.md, § 11.2.
	FQuestDifficultyRule Rule;
	Rule.Difficulty = InDifficulty;
	switch (InDifficulty)
	{
	case EQuestDifficulty::Easy:
		Rule.Danger.LevelBonus = -1;
		Rule.Danger.SizeBonus = -1;
		Rule.Danger.bNoTreasureElite = true;
		Rule.RewardMultiplier = 0.7f;
		Rule.Weight = 1.f;
		Rule.Tone = LOCTEXT("ToneEasy", "Rien de bien méchant : une simple course.");
		break;
	case EQuestDifficulty::Normal:
		Rule.Weight = 2.f;
		Rule.Tone = LOCTEXT("ToneNormal", "Le travail n'est pas sans risque, mais tu sembles capable.");
		break;
	case EQuestDifficulty::Hard:
		Rule.Danger.LevelBonus = 2;
		Rule.Danger.SizeBonus = 1;
		Rule.Danger.RoomEliteChance = 0.25f;
		Rule.RewardMultiplier = 1.6f;
		Rule.MinGiverRank = 1;
		Rule.Weight = 1.f;
		Rule.Tone = LOCTEXT("ToneHard", "Je ne vais pas te mentir : d'autres y sont allés et ne sont pas revenus.");
		break;
	case EQuestDifficulty::Perilous:
		Rule.Danger.LevelBonus = 4;
		Rule.Danger.SizeBonus = 2;
		Rule.Danger.RoomEliteChance = 0.4f;
		Rule.Danger.ExtraObjectiveGuardGroups = 1;
		Rule.Danger.bForceBoss = true;
		Rule.RewardMultiplier = 2.5f;
		Rule.bRareReward = true;
		Rule.MinGiverRank = 2;
		Rule.Weight = 0.5f;
		Rule.Tone = LOCTEXT("TonePerilous", "Je ne le demanderais qu'à nos meilleurs. Peu en reviennent, mais la paie est à la hauteur.");
		break;
	}
	return Rule;
}

UQuestTemplate::UQuestTemplate()
{
	for (EQuestDifficulty Difficulty : { EQuestDifficulty::Easy, EQuestDifficulty::Normal, EQuestDifficulty::Hard, EQuestDifficulty::Perilous })
	{
		Difficulties.Add(FQuestDifficultyRule::MakeDefault(Difficulty));
	}
}

FQuestDifficultyRule UQuestTemplate::GetDifficultyRule(EQuestDifficulty Difficulty) const
{
	if (const FQuestDifficultyRule* Found = Difficulties.FindByPredicate([Difficulty](const FQuestDifficultyRule& R) { return R.Difficulty == Difficulty; }))
	{
		return *Found;
	}
	FQuestDifficultyRule Neutral;
	Neutral.Difficulty = Difficulty;
	return Neutral;
}

#undef LOCTEXT_NAMESPACE
