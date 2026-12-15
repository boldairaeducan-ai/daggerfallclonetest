#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "RPGGameplayAbility.generated.h"

class USkillComponent;

/**
 * Ability rattachée à une compétence : coup d'épée, sort, crochetage...
 * Appeler AwardSkillUse() quand l'action réussit (touche, serrure ouverte...).
 */
UCLASS(Abstract)
class RPGCORE_API URPGGameplayAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Skill", meta = (Categories = "Skill"))
	FGameplayTag GoverningSkill;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Skill")
	float SkillUseWeight = 1.f;

	UFUNCTION(BlueprintCallable, Category = "Skill")
	void AwardSkillUse(float WeightMultiplier = 1.f) const;

	UFUNCTION(BlueprintPure, Category = "Skill")
	int32 GetGoverningSkillLevel() const;

	/** Chance de réussite = BaseChance + niveau * PerLevel, bornée à [0.05, 0.95]. */
	UFUNCTION(BlueprintPure, Category = "Skill")
	float GetSkillSuccessChance(float BaseChance = 0.f, float PerLevel = 0.01f) const;

protected:
	USkillComponent* GetSkillComponent() const;
};
