#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "DungeonTheme.generated.h"

USTRUCT(BlueprintType)
struct RPGBESTIARY_API FThemeCategory
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Theme", meta = (Categories = "Creature"))
	FGameplayTag Category;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Theme", meta = (ClampMin = 0.0))
	float Weight = 1.f;
};

/**
 * Ce qui vit dans un donjon. Exemple, « Nécropole » :
 *   Primary   : Creature.Undead (75 %)
 *   Secondary : Creature.Cultist (nécromanciens et leurs fidèles)
 *   Filler    : Creature.Vermin, Creature.Beast.Scavenger
 *
 * Choix d'un groupe de monstres :
 *   1. famille tirée : principale (PrimaryShare) ou secondaire ;
 *   2. créatures de cette famille dont le niveau convient ;
 *   3. sinon, famille principale au bon niveau ;
 *   4. sinon, familles de remplissage au bon niveau ;
 *   5. sinon, famille principale au niveau le plus proche : la cohérence passe avant l'équilibrage.
 */
UCLASS(BlueprintType)
class RPGBESTIARY_API UDungeonTheme : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static FPrimaryAssetType GetAssetType() { return FPrimaryAssetType(TEXT("DungeonTheme")); }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Theme")
	FText DisplayName;

	/** Famille majoritaire. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Theme|Creatures", meta = (Categories = "Creature"))
	FGameplayTag PrimaryCategory;

	/** Part des groupes tirés dans la famille majoritaire. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Theme|Creatures", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float PrimaryShare = 0.75f;

	/** Familles liées au thème, tirées le reste du temps. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Theme|Creatures")
	TArray<FThemeCategory> SecondaryCategories;

	/** Familles génériques, utilisées seulement si le thème n'a rien au bon niveau. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Theme|Creatures")
	TArray<FThemeCategory> FillerCategories;

	/** Écart de niveau accepté autour du niveau visé. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Theme|Level", meta = (ClampMin = 0))
	int32 LevelTolerance = 3;

	/** Décalage du niveau visé par rapport au joueur (donjon réputé dangereux : +2). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Theme|Level")
	int32 LevelOffset = 0;

	/** Niveaux ajoutés dans les salles les plus profondes (progressif depuis l'entrée). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Theme|Level", meta = (ClampMin = 0))
	int32 DepthLevelBonus = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Theme|Level", meta = (ClampMin = 0))
	int32 BossLevelBonus = 2;

	/** Multiplie la taille des groupes (nid de rats : 2 ; tombeau désert : 0.5). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Theme|Population", meta = (ClampMin = 0.0))
	float Density = 1.f;

	/**
	 * Styles de salle autorisés (ex. Room.Style.Crypt). Un module qui porte un autre
	 * style Room.Style.* est écarté ; les modules sans style restent toujours utilisables.
	 * Vide : tous les modules.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Theme|Rooms", meta = (Categories = "Room.Style"))
	FGameplayTagContainer AllowedRoomStyles;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId(GetAssetType(), GetFName());
	}
};
