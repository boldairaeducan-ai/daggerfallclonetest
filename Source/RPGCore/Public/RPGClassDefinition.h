#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "RPGClassDefinition.generated.h"

class UGameplayEffect;

/** Avantage ou handicap choisi à la création du personnage. */
USTRUCT(BlueprintType)
struct RPGCORE_API FClassTrait
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trait")
	FText Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trait", meta = (MultiLine = true))
	FText Description;

	/** Effet infini appliqué au personnage (bonus, malus, immunités, conditions). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trait")
	TSubclassOf<UGameplayEffect> Effect;

	/**
	 * Poids sur la difficulté de la classe : positif pour un avantage, négatif pour un handicap.
	 * Une classe puissante progresse plus lentement (voir GetDifficultyMultiplier).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trait", meta = (ClampMin = -1.0, ClampMax = 1.0))
	float DifficultyWeight = 0.1f;
};

/**
 * Classe de personnage, prédéfinie ou créée par le joueur.
 * Les compétences principales progressent plus vite et font monter le niveau du personnage.
 */
UCLASS(BlueprintType)
class RPGCORE_API URPGClassDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static FPrimaryAssetType GetAssetType() { return FPrimaryAssetType(TEXT("RPGClass")); }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Class")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Class", meta = (MultiLine = true))
	FText Description;

	/** Compétences majeures (3 conseillé) : départ élevé, progression rapide. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Class", meta = (Categories = "Skill"))
	FGameplayTagContainer MajorSkills;

	/** Compétences mineures (6 conseillé). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Class", meta = (Categories = "Skill"))
	FGameplayTagContainer MinorSkills;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Class")
	TArray<FClassTrait> Traits;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Class|Skills")
	int32 MajorStartLevel = 25;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Class|Skills")
	int32 MinorStartLevel = 15;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Class|Skills")
	int32 MiscStartLevel = 5;

	UFUNCTION(BlueprintPure, Category = "Class")
	bool IsMajorSkill(FGameplayTag Skill) const { return MajorSkills.HasTagExact(Skill); }

	UFUNCTION(BlueprintPure, Category = "Class")
	bool IsMinorSkill(FGameplayTag Skill) const { return MinorSkills.HasTagExact(Skill); }

	UFUNCTION(BlueprintPure, Category = "Class")
	int32 GetStartingSkillLevel(FGameplayTag Skill) const;

	/** 1.0 = classe équilibrée. Au-dessus, la progression est ralentie d'autant. */
	UFUNCTION(BlueprintPure, Category = "Class")
	float GetDifficultyMultiplier() const;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId(GetAssetType(), GetFName());
	}
};
