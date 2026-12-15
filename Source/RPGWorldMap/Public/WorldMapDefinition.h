#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "WorldMapTypes.h"
#include "WorldMapDefinition.generated.h"

class UTexture2D;

/**
 * La carte du monde, faite à la main : régions, lieux, routes.
 * Elle est identique dans toutes les parties. Seul le contenu des lieux est généré,
 * à l'arrivée du joueur, à partir de la seed de la partie et de l'Id du lieu.
 */
UCLASS(BlueprintType)
class RPGWORLDMAP_API UWorldMapDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static FPrimaryAssetType GetAssetType() { return FPrimaryAssetType(TEXT("WorldMap")); }

	/** Image de fond de la carte (UI). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Map")
	TSoftObjectPtr<UTexture2D> MapTexture;

	/** Étendue de la carte en km : MapPosition va de (0, 0) à MapSizeKm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Map")
	FVector2D MapSizeKm = FVector2D(400.0, 300.0);

	/** Lieu de départ d'une nouvelle partie. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Map")
	FName StartLocation;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Map", meta = (TitleProperty = "Id"))
	TArray<FMapRegionDef> Regions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Map", meta = (TitleProperty = "Id"))
	TArray<FMapLocationDef> Locations;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Map")
	TArray<FMapRouteDef> Routes;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId(GetAssetType(), GetFName());
	}

#if WITH_EDITOR
	/** Ids en double, routes ou régions inconnues, lieu de départ caché... */
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
