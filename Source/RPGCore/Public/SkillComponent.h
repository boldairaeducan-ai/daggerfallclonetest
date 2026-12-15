#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "RPGSaveable.h"
#include "SkillComponent.generated.h"

class URPGClassDefinition;

USTRUCT(BlueprintType)
struct RPGCORE_API FSkillState
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Skill")
	int32 Level = 5;

	/** Progression vers le niveau suivant, de 0 à 1. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Skill")
	float Progress = 0.f;

	/** Dernière utilisation (temps du monde). Non sauvegardé. */
	double LastUseTime = -1.0e6;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnSkillLevelUp, FGameplayTag, Skill, int32, NewLevel);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCharacterLevelUp, int32, NewCharacterLevel);

/**
 * Compétences qui progressent à l'usage.
 *
 * Les abilities et le code de jeu appellent NotifySkillUsed() quand une action réussit.
 * Le gain diminue avec le niveau, avec la difficulté de la classe, et quand la même
 * compétence est utilisée en rafale (anti-grind).
 * Chaque N montées de compétences majeures/mineures fait monter le personnage d'un niveau.
 */
UCLASS(ClassGroup = (RPG), meta = (BlueprintSpawnableComponent))
class RPGCORE_API USkillComponent : public UActorComponent, public IRPGSaveable
{
	GENERATED_BODY()

public:
	USkillComponent();

	/** Réinitialise toutes les compétences selon la classe (nouvelle partie). */
	UFUNCTION(BlueprintCallable, Category = "Skills")
	void InitializeFromClass(const URPGClassDefinition* InClass);

	/** Signale une utilisation réussie. Weight : 1 pour une action normale, plus pour une action difficile. */
	UFUNCTION(BlueprintCallable, Category = "Skills")
	void NotifySkillUsed(FGameplayTag Skill, float Weight = 1.f);

	UFUNCTION(BlueprintPure, Category = "Skills")
	int32 GetSkillLevel(FGameplayTag Skill) const;

	UFUNCTION(BlueprintPure, Category = "Skills")
	float GetSkillProgress(FGameplayTag Skill) const;

	UFUNCTION(BlueprintPure, Category = "Skills")
	int32 GetCharacterLevel() const { return CharacterLevel; }

	UFUNCTION(BlueprintPure, Category = "Skills")
	const URPGClassDefinition* GetCharacterClass() const { return CharacterClass; }

	UPROPERTY(BlueprintAssignable, Category = "Skills")
	FOnSkillLevelUp OnSkillLevelUp;

	UPROPERTY(BlueprintAssignable, Category = "Skills")
	FOnCharacterLevelUp OnCharacterLevelUp;

	// --- Réglages ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skills|Tuning")
	int32 MaxSkillLevel = 100;

	/** Gain de base par utilisation, avant les modificateurs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skills|Tuning")
	float BaseLearningRate = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skills|Tuning")
	float MajorMultiplier = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skills|Tuning")
	float MinorMultiplier = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skills|Tuning")
	float MiscMultiplier = 0.5f;

	/** Plus c'est haut, plus les niveaux élevés sont lents. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skills|Tuning")
	float LevelFalloff = 0.15f;

	/** Deux utilisations plus rapprochées que ce délai (secondes) sont pénalisées. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skills|Tuning")
	float LearningCooldown = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skills|Tuning", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float SpamPenalty = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skills|Tuning")
	int32 SkillUpsPerCharacterLevel = 10;

	// IRPGSaveable
	virtual FName GetSaveKey() const override { return TEXT("Skills"); }
	virtual void OnPostLoad() override;

protected:
	float GetCategoryMultiplier(FGameplayTag Skill) const;

	UPROPERTY(SaveGame)
	TMap<FGameplayTag, FSkillState> Skills;

	UPROPERTY(SaveGame)
	int32 CharacterLevel = 1;

	UPROPERTY(SaveGame)
	int32 SkillUpsTowardsLevel = 0;

	UPROPERTY(SaveGame)
	FPrimaryAssetId ClassId;

	UPROPERTY(Transient)
	TObjectPtr<const URPGClassDefinition> CharacterClass;
};
