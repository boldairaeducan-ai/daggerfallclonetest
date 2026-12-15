#include "RPGGameplayAbility.h"

#include "GameFramework/Actor.h"
#include "SkillComponent.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(RPGGameplayAbility)

USkillComponent* URPGGameplayAbility::GetSkillComponent() const
{
	const AActor* Avatar = GetAvatarActorFromActorInfo();
	return Avatar ? Avatar->FindComponentByClass<USkillComponent>() : nullptr;
}

void URPGGameplayAbility::AwardSkillUse(float WeightMultiplier) const
{
	if (USkillComponent* Skills = GetSkillComponent())
	{
		Skills->NotifySkillUsed(GoverningSkill, SkillUseWeight * WeightMultiplier);
	}
}

int32 URPGGameplayAbility::GetGoverningSkillLevel() const
{
	const USkillComponent* Skills = GetSkillComponent();
	return Skills ? Skills->GetSkillLevel(GoverningSkill) : 0;
}

float URPGGameplayAbility::GetSkillSuccessChance(float BaseChance, float PerLevel) const
{
	return FMath::Clamp(BaseChance + GetGoverningSkillLevel() * PerLevel, 0.05f, 0.95f);
}
