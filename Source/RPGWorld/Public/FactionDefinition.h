#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "FactionDefinition.generated.h"

USTRUCT(BlueprintType)
struct RPGWORLD_API FFactionRank
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Faction")
	FText Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Faction")
	int32 MinReputation = 0;
};

/** Guilde, temple, région, ordre... Définie en données, identifiée par tag. */
UCLASS(BlueprintType)
class RPGWORLD_API UFactionDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static FPrimaryAssetType GetAssetType() { return FPrimaryAssetType(TEXT("Faction")); }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Faction", meta = (Categories = "Faction"))
	FGameplayTag FactionTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Faction")
	FText DisplayName;

	/** Les alliés gagnent/perdent une fraction de chaque changement de réputation. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Faction|Relations", meta = (Categories = "Faction"))
	FGameplayTagContainer Allies;

	/** Les ennemis subissent l'inverse d'une fraction de chaque changement. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Faction|Relations", meta = (Categories = "Faction"))
	FGameplayTagContainer Enemies;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Faction|Relations", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float AllyPropagation = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Faction|Relations", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float EnemyPropagation = 0.25f;

	/** Rangs par réputation croissante. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Faction|Ranks")
	TArray<FFactionRank> Ranks;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Faction")
	int32 StartingReputation = 0;

	/** Faction régionale : c'est elle qui gère la justice et les primes sur son territoire. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Faction")
	bool bIsRegion = false;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId(GetAssetType(), GetFName());
	}
};
