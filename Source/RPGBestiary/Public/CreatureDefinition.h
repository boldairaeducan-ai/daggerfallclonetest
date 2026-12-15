#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "CreatureDefinition.generated.h"

UENUM(BlueprintType)
enum class ECreatureRank : uint8
{
	/** Monstre ordinaire, en groupe. */
	Minion,
	/** Plus fort, seul ou à la tête d'un groupe (gardien de trésor). */
	Elite,
	/** Maître des lieux, dans la salle d'objectif. */
	Boss
};

/**
 * Une créature du bestiaire.
 *
 * Category range la créature dans une famille (Creature.Undead.Skeleton, Creature.Beast.Wolf...).
 * Les tags sont hiérarchiques : un thème qui demande Creature.Undead accepte tous les morts-vivants.
 */
UCLASS(BlueprintType)
class RPGBESTIARY_API UCreatureDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static FPrimaryAssetType GetAssetType() { return FPrimaryAssetType(TEXT("Creature")); }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature")
	FText DisplayName;

	/** Pion à faire apparaître (avec son AIController et son comportement). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature")
	TSoftClassPtr<APawn> PawnClass;

	/** Famille principale. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature", meta = (Categories = "Creature"))
	FGameplayTag Category;

	/** Familles secondaires (ex. un nécromancien : Creature.Cultist et Creature.Undead.Master). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature", meta = (Categories = "Creature"))
	FGameplayTagContainer AdditionalCategories;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature")
	ECreatureRank Rank = ECreatureRank::Minion;

	/** Niveaux de personnage pour lesquels la créature est un adversaire adapté. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Level", meta = (ClampMin = 1))
	int32 MinLevel = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Level", meta = (ClampMin = 1))
	int32 MaxLevel = 5;

	/** Taille d'un groupe de cette créature (avant la densité du thème). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Spawn")
	FIntPoint GroupSize = FIntPoint(1, 3);

	/** Fréquence relative dans sa famille (rare = petit poids). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Spawn", meta = (ClampMin = 0.0))
	float Weight = 1.f;

	bool IsInCategory(const FGameplayTag& Tag) const
	{
		return Tag.IsValid() && (Category.MatchesTag(Tag) || AdditionalCategories.HasTag(Tag));
	}

	bool FitsLevelWindow(int32 Low, int32 High) const { return MinLevel <= High && MaxLevel >= Low; }

	/** Écart entre la plage de la créature et un niveau (0 si le niveau est dans la plage). */
	int32 LevelDistance(int32 Level) const
	{
		return Level < MinLevel ? MinLevel - Level : (Level > MaxLevel ? Level - MaxLevel : 0);
	}

	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId(GetAssetType(), GetFName());
	}
};
