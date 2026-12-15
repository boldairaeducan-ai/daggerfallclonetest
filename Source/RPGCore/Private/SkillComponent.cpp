#include "SkillComponent.h"

#include "Engine/AssetManager.h"
#include "Engine/World.h"
#include "RPGClassDefinition.h"
#include "RPGGameplayTags.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(SkillComponent)

USkillComponent::USkillComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void USkillComponent::InitializeFromClass(const URPGClassDefinition* InClass)
{
	CharacterClass = InClass;
	ClassId = InClass ? InClass->GetPrimaryAssetId() : FPrimaryAssetId();
	CharacterLevel = 1;
	SkillUpsTowardsLevel = 0;

	Skills.Reset();
	for (const FGameplayTag& Skill : RPGTags::GetAllSkills())
	{
		FSkillState& State = Skills.Add(Skill);
		State.Level = InClass ? InClass->GetStartingSkillLevel(Skill) : 5;
	}
}

float USkillComponent::GetCategoryMultiplier(FGameplayTag Skill) const
{
	if (!CharacterClass)
	{
		return MiscMultiplier;
	}
	if (CharacterClass->IsMajorSkill(Skill))
	{
		return MajorMultiplier;
	}
	if (CharacterClass->IsMinorSkill(Skill))
	{
		return MinorMultiplier;
	}
	return MiscMultiplier;
}

void USkillComponent::NotifySkillUsed(FGameplayTag Skill, float Weight)
{
	if (!Skill.IsValid() || Weight <= 0.f)
	{
		return;
	}

	int32 LevelsGained = 0;
	int32 NewSkillLevel = 0;
	{
		FSkillState& State = Skills.FindOrAdd(Skill);
		if (State.Level >= MaxSkillLevel)
		{
			return;
		}

		// Anti-grind : une même compétence spammée ne rapporte presque rien.
		const UWorld* World = GetWorld();
		const double Now = World ? World->GetTimeSeconds() : 0.0;
		if (Now - State.LastUseTime < LearningCooldown)
		{
			Weight *= SpamPenalty;
		}
		State.LastUseTime = Now;

		const float Difficulty = CharacterClass ? CharacterClass->GetDifficultyMultiplier() : 1.f;
		const float Gain = Weight * BaseLearningRate * GetCategoryMultiplier(Skill)
			/ (Difficulty * (1.f + State.Level * LevelFalloff));

		State.Progress += Gain;
		while (State.Progress >= 1.f && State.Level < MaxSkillLevel)
		{
			State.Progress -= 1.f;
			++State.Level;
			++LevelsGained;
		}
		if (State.Level >= MaxSkillLevel)
		{
			State.Progress = 0.f;
		}
		NewSkillLevel = State.Level;
	}
	// À partir d'ici, ne plus toucher à State : un listener peut modifier la map.

	if (LevelsGained == 0)
	{
		return;
	}

	OnSkillLevelUp.Broadcast(Skill, NewSkillLevel);

	const bool bCountsForLevel = CharacterClass && (CharacterClass->IsMajorSkill(Skill) || CharacterClass->IsMinorSkill(Skill));
	if (bCountsForLevel)
	{
		SkillUpsTowardsLevel += LevelsGained;
		while (SkillUpsTowardsLevel >= SkillUpsPerCharacterLevel)
		{
			SkillUpsTowardsLevel -= SkillUpsPerCharacterLevel;
			++CharacterLevel;
			OnCharacterLevelUp.Broadcast(CharacterLevel);
		}
	}
}

int32 USkillComponent::GetSkillLevel(FGameplayTag Skill) const
{
	const FSkillState* State = Skills.Find(Skill);
	return State ? State->Level : 0;
}

float USkillComponent::GetSkillProgress(FGameplayTag Skill) const
{
	const FSkillState* State = Skills.Find(Skill);
	return State ? State->Progress : 0.f;
}

void USkillComponent::OnPostLoad()
{
	CharacterClass = nullptr;
	if (ClassId.IsValid() && UAssetManager::IsInitialized())
	{
		const FSoftObjectPath Path = UAssetManager::Get().GetPrimaryAssetPath(ClassId);
		CharacterClass = Cast<URPGClassDefinition>(Path.TryLoad());
	}
}
