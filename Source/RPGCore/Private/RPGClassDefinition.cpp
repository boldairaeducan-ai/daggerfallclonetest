#include "RPGClassDefinition.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(RPGClassDefinition)

int32 URPGClassDefinition::GetStartingSkillLevel(FGameplayTag Skill) const
{
	if (IsMajorSkill(Skill))
	{
		return MajorStartLevel;
	}
	if (IsMinorSkill(Skill))
	{
		return MinorStartLevel;
	}
	return MiscStartLevel;
}

float URPGClassDefinition::GetDifficultyMultiplier() const
{
	float Multiplier = 1.f;
	for (const FClassTrait& Trait : Traits)
	{
		Multiplier += Trait.DifficultyWeight;
	}
	return FMath::Clamp(Multiplier, 0.5f, 3.f);
}
