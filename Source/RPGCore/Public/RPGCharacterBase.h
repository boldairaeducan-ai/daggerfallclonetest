#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/Character.h"
#include "GameplayEffectTypes.h"
#include "RPGSaveable.h"
#include "RPGCharacterBase.generated.h"

class UAbilitySystemComponent;
class UGameplayAbility;
class URPGAttributeSet;
class URPGClassDefinition;
class USkillComponent;

/** Base commune au joueur et aux PNJ : GAS, attributs, compétences, classe. */
UCLASS(Abstract)
class RPGCORE_API ARPGCharacterBase : public ACharacter, public IAbilitySystemInterface, public IRPGSaveable
{
	GENERATED_BODY()

public:
	ARPGCharacterBase();

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	UFUNCTION(BlueprintPure, Category = "RPG")
	USkillComponent* GetSkills() const { return Skills; }

	UFUNCTION(BlueprintPure, Category = "RPG")
	const URPGAttributeSet* GetAttributes() const { return Attributes; }

	/** Nouvelle partie : applique la classe (compétences de départ + effets des traits). */
	UFUNCTION(BlueprintCallable, Category = "RPG")
	void ApplyCharacterClass(const URPGClassDefinition* NewClass);

	UFUNCTION(BlueprintCallable, Category = "RPG")
	void GrantAbility(TSubclassOf<UGameplayAbility> Ability, int32 Level = 1);

	// IRPGSaveable
	virtual FName GetSaveKey() const override { return TEXT("Character"); }
	virtual void OnPreSave() override;
	virtual void OnPostLoad() override;

protected:
	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;

	/** (Ré)applique uniquement les effets des traits, sans toucher aux compétences. */
	void ApplyClassEffects(const URPGClassDefinition* Class);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RPG")
	TObjectPtr<UAbilitySystemComponent> AbilitySystem;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RPG")
	TObjectPtr<USkillComponent> Skills;

	UPROPERTY()
	TObjectPtr<URPGAttributeSet> Attributes;

	UPROPERTY(EditDefaultsOnly, Category = "RPG")
	TArray<TSubclassOf<UGameplayAbility>> DefaultAbilities;

	/** Classe appliquée au premier BeginPlay si aucune n'est encore définie (PNJ, tests). */
	UPROPERTY(EditDefaultsOnly, Category = "RPG")
	TObjectPtr<const URPGClassDefinition> DefaultClass;

private:
	/** Valeurs de base des attributs, dans l'ordre de URPGAttributeSet::GetAllAttributes(). */
	UPROPERTY(SaveGame)
	TArray<float> SavedAttributeValues;

	TArray<FActiveGameplayEffectHandle> ClassEffectHandles;
};
