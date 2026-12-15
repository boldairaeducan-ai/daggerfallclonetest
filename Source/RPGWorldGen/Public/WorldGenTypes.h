#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "WorldGenTypes.generated.h"

UENUM(BlueprintType)
enum class EBiome : uint8
{
	Ocean,
	Coast,
	Plains,
	Forest,
	Swamp,
	Desert,
	Hills,
	Mountains,
	Tundra
};

UENUM(BlueprintType)
enum class ELocationType : uint8
{
	City,
	Town,
	Village,
	Temple,
	Dungeon
};

/** Paramètres du monde. Sauvegardés avec la seed : le monde se régénère à l'identique. */
USTRUCT(BlueprintType)
struct RPGWORLDGEN_API FWorldGenParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "World")
	int32 GridWidth = 256;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "World")
	int32 GridHeight = 256;

	/** 50 000 cm = 500 m par cellule : 256 cellules = 128 km de côté. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "World")
	float CellSizeCm = 50000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "World")
	float NoiseScale = 0.02f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "World", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float SeaLevel = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "World", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float MountainLevel = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Regions")
	int32 RegionCount = 12;

	/** Tag de faction attribué à chaque région, en boucle. Vide = pas de faction régionale. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Regions", meta = (Categories = "Faction"))
	TArray<FGameplayTag> RegionFactions;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Locations")
	int32 TownsPerRegion = 6;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Locations")
	int32 VillagesPerRegion = 10;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Locations")
	int32 TemplesPerRegion = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Locations")
	int32 DungeonsPerRegion = 20;

	/** Distance minimale (en cellules) entre deux lieux habités. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Locations")
	int32 MinSettlementSpacing = 4;

	/** Heures de voyage par cellule (à pied, terrain moyen). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Travel")
	float TravelHoursPerCell = 0.15f;
};

USTRUCT(BlueprintType)
struct RPGWORLDGEN_API FWorldLocation
{
	GENERATED_BODY()

	/** Stable entre régénérations : sert de clé pour les quêtes et la sauvegarde. */
	UPROPERTY(BlueprintReadOnly, Category = "Location")
	FGuid Id;

	UPROPERTY(BlueprintReadOnly, Category = "Location")
	FString Name;

	UPROPERTY(BlueprintReadOnly, Category = "Location")
	ELocationType Type = ELocationType::Village;

	UPROPERTY(BlueprintReadOnly, Category = "Location")
	FIntPoint Cell = FIntPoint::ZeroValue;

	/** Position dans la cellule, de 0 à 1 sur chaque axe. */
	UPROPERTY(BlueprintReadOnly, Category = "Location")
	FVector2D OffsetInCell = FVector2D(0.5, 0.5);

	UPROPERTY(BlueprintReadOnly, Category = "Location")
	int32 RegionIndex = INDEX_NONE;

	/** Seed propre au lieu : plan de la ville, donjon, habitants. */
	UPROPERTY(BlueprintReadOnly, Category = "Location")
	int32 LocalSeed = 0;
};

USTRUCT(BlueprintType)
struct RPGWORLDGEN_API FWorldRegion
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Region")
	FString Name;

	UPROPERTY(BlueprintReadOnly, Category = "Region")
	FGameplayTag FactionTag;

	UPROPERTY(BlueprintReadOnly, Category = "Region")
	FIntPoint Center = FIntPoint::ZeroValue;

	UPROPERTY(BlueprintReadOnly, Category = "Region")
	int32 CapitalIndex = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Region")
	TArray<int32> Locations;
};

USTRUCT(BlueprintType)
struct RPGWORLDGEN_API FWorldRoad
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Road")
	int32 FromLocation = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Road")
	int32 ToLocation = INDEX_NONE;
};

/** Tout ce qu'il faut pour construire le contenu d'une cellule. */
USTRUCT(BlueprintType)
struct RPGWORLDGEN_API FWorldCellInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Cell")
	FIntPoint Cell = FIntPoint::ZeroValue;

	UPROPERTY(BlueprintReadOnly, Category = "Cell")
	EBiome Biome = EBiome::Ocean;

	UPROPERTY(BlueprintReadOnly, Category = "Cell")
	float Elevation = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Cell")
	float Moisture = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Cell")
	int32 RegionIndex = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Cell")
	int32 Seed = 0;

	/** Index dans UWorldGenSubsystem::GetLocations(). */
	UPROPERTY(BlueprintReadOnly, Category = "Cell")
	TArray<int32> Locations;
};
