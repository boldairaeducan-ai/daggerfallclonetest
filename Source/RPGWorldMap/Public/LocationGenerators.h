#pragma once

#include "CoreMinimal.h"
#include "DungeonGraph.h"
#include "GameplayTagContainer.h"
#include "LocationGenerator.h"
#include "LocationGenerators.generated.h"

class ADungeonEntrance;
class ADungeonGenerator;
class UDungeonTheme;
class UDungeonKit;
class ALocationEntrance;
class UStaticMesh;

// =============================================================================
// Villes, bourgs, villages
// =============================================================================

USTRUCT(BlueprintType)
struct RPGWORLDMAP_API FBuildingEntry
{
	GENERATED_BODY()

	/** Blueprint du bâtiment. Sa façade (porte) regarde +X ; il tient dans une parcelle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement")
	TSubclassOf<AActor> ActorClass;

	/** Ex. Building.Inn, Building.Shop.Smith, Building.House. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement", meta = (Categories = "Building"))
	FGameplayTagContainer Tags;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement", meta = (ClampMin = 0.0))
	float Weight = 1.f;

	/** Taille de lieu minimale pour ce bâtiment (un palais n'apparaît pas dans un hameau). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement", meta = (ClampMin = 1, ClampMax = 5))
	int32 MinSettlementSize = 1;
};

USTRUCT(BlueprintType)
struct RPGWORLDMAP_API FRequiredBuilding
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement", meta = (Categories = "Building"))
	FGameplayTag Tag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement", meta = (ClampMin = 1, ClampMax = 5))
	int32 MinSettlementSize = 1;

	/** Nombre par niveau de taille (ex. 0.5 : une auberge pour 2 niveaux), au moins 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement", meta = (ClampMin = 0.0))
	float CountPerSize = 0.f;
};

/**
 * Plan en damier autour d'une place centrale : îlots de 4 parcelles séparés par des rues.
 * Les bâtiments obligatoires (auberge, marchand, temple...) prennent les parcelles les plus
 * proches de la place, puis les maisons remplissent le reste. Un village laisse beaucoup de
 * parcelles vides et décale un peu ses maisons ; une ville (taille 4+ ou tag Location.Walled)
 * est entourée de remparts avec une porte par côté.
 */
UCLASS()
class RPGWORLDMAP_API USettlementGenerator : public ULocationGenerator
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Settlement")
	TArray<FBuildingEntry> Buildings;

	UPROPERTY(EditAnywhere, Category = "Settlement")
	TArray<FRequiredBuilding> RequiredBuildings;

	/** Tag des bâtiments de remplissage. */
	UPROPERTY(EditAnywhere, Category = "Settlement", meta = (Categories = "Building"))
	FGameplayTag FillerTag;

	UPROPERTY(EditAnywhere, Category = "Settlement|Layout", meta = (ClampMin = 5.0))
	float LotSizeM = 20.f;

	UPROPERTY(EditAnywhere, Category = "Settlement|Layout", meta = (ClampMin = 2.0))
	float StreetWidthM = 8.f;

	UPROPERTY(EditAnywhere, Category = "Settlement|Layout", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float VillageEmptyLotChance = 0.45f;

	UPROPERTY(EditAnywhere, Category = "Settlement|Layout", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float TownEmptyLotChance = 0.15f;

	UPROPERTY(EditAnywhere, Category = "Settlement|Layout", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float CityEmptyLotChance = 0.05f;

	/** Campagne autour des maisons, comprise dans la zone jouable. */
	UPROPERTY(EditAnywhere, Category = "Settlement|Layout")
	float OutskirtsM = 80.f;

	UPROPERTY(EditAnywhere, Category = "Settlement|Actors")
	TSubclassOf<AActor> PlazaClass;

	/** Jardin, champ, enclos : posé sur certaines parcelles vides. */
	UPROPERTY(EditAnywhere, Category = "Settlement|Actors")
	TSubclassOf<AActor> EmptyLotClass;

	UPROPERTY(EditAnywhere, Category = "Settlement|Actors")
	TSubclassOf<AActor> WallSegmentClass;

	UPROPERTY(EditAnywhere, Category = "Settlement|Actors")
	TSubclassOf<AActor> GateClass;

	UPROPERTY(EditAnywhere, Category = "Settlement|Actors")
	float WallSegmentLengthM = 10.f;

protected:
	virtual void Generate_Implementation(const FLocationContext& InContext, FLocationBuildResult& Result) override;

	/** PNJ, enseigne, marchandises... */
	UFUNCTION(BlueprintImplementableEvent, Category = "Settlement")
	void OnBuildingPlaced(AActor* Building, const FGameplayTagContainer& BuildingTags);

private:
	const FBuildingEntry* PickBuilding(const FGameplayTag& Tag, int32 Size, FRandomStream& Stream) const;
	void BuildWalls(float HalfExtentM, float GateOffsetM);
};

// =============================================================================
// Zones naturelles, lieux de rencontre, fouilles
// =============================================================================

USTRUCT(BlueprintType)
struct RPGWORLDMAP_API FScatterMesh
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scatter")
	TObjectPtr<UStaticMesh> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scatter", meta = (ClampMin = 0.0))
	float DensityPerHectare = 20.f;

	/** Taille de la grille d'échantillonnage : distance minimale approximative entre deux instances. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scatter", meta = (ClampMin = 0.5))
	float MinSpacingM = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scatter")
	FVector2D ScaleRange = FVector2D(0.8, 1.2);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scatter")
	bool bCollision = true;
};

USTRUCT(BlueprintType)
struct RPGWORLDMAP_API FBiomeScatter
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scatter")
	TArray<FScatterMesh> Meshes;
};

USTRUCT(BlueprintType)
struct RPGWORLDMAP_API FEncounterEntry
{
	GENERATED_BODY()

	/** Groupe de créatures, brigands, marchand ambulant... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter")
	TSubclassOf<AActor> SpawnClass;

	/** Vide : tous les biomes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter")
	TArray<EBiome> Biomes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter", meta = (ClampMin = 0.0))
	float Weight = 1.f;
};

/**
 * Une zone de nature carrée : végétation et rochers en instances (HISM) selon le biome,
 * rencontre éventuelle, et entrée d'un lieu caché quand le joueur fouille des environs
 * connus par rumeur.
 */
UCLASS()
class RPGWORLDMAP_API UWildernessGenerator : public ULocationGenerator
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Wilderness", meta = (ClampMin = 20.0))
	float ZoneHalfSizeM = 250.f;

	UPROPERTY(EditAnywhere, Category = "Wilderness")
	TMap<EBiome, FBiomeScatter> Scatter;

	/** Poser les instances sur le sol créé par BuildGround (sinon à Z = 0). */
	UPROPERTY(EditAnywhere, Category = "Wilderness")
	bool bProjectToGround = true;

	/** Rayon dégagé autour du point d'arrivée et des points importants. */
	UPROPERTY(EditAnywhere, Category = "Wilderness")
	float ClearingRadiusM = 12.f;

	UPROPERTY(EditAnywhere, Category = "Wilderness|Encounters")
	TArray<FEncounterEntry> Encounters;

	/** Chance de rencontre en visitant un lieu naturel (hors voyage interrompu, où elle est certaine). */
	UPROPERTY(EditAnywhere, Category = "Wilderness|Encounters", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float AmbientEncounterChance = 0.35f;

	UPROPERTY(EditAnywhere, Category = "Wilderness|Encounters")
	float EncounterDistanceM = 40.f;

	/** Entrée posée dans la zone quand le joueur fouille les environs d'un lieu caché. */
	UPROPERTY(EditAnywhere, Category = "Wilderness|Search")
	TSubclassOf<ALocationEntrance> HiddenSiteEntranceClass;

protected:
	virtual void Generate_Implementation(const FLocationContext& InContext, FLocationBuildResult& Result) override;

	UFUNCTION(BlueprintImplementableEvent, Category = "Wilderness")
	void OnEncounterSpawned(AActor* Encounter);

	/** Points (m) à laisser dégagés ; les sous-classes en ajoutent avant d'appeler Generate. */
	TArray<FVector2D> ReservedSpots;

	FVector GroundPoint(const FVector2D& PositionM) const;

private:
	void ScatterProps(const FBiomeScatter& BiomeScatter, FRandomStream& Stream);
	void SpawnEncounter(const FVector2D& PositionM, FRandomStream& Stream);
	bool IsReserved(const FVector2D& PositionM) const;
};

// =============================================================================
// Donjons
// =============================================================================

USTRUCT(BlueprintType)
struct RPGWORLDMAP_API FDungeonThemeChoice
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon")
	TSoftObjectPtr<UDungeonTheme> Theme;

	/** Biomes où ce thème peut apparaître. Vide : partout. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon")
	TArray<EBiome> Biomes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon", meta = (ClampMin = 0.0))
	float Weight = 1.f;
};

/**
 * Petit extérieur (zone naturelle) avec l'entrée du donjon. L'intérieur est généré
 * sous la zone, à l'arrivée, pour être chargé quand le joueur atteint l'entrée.
 * La taille du lieu allonge le chemin principal ; les quêtes imposent la salle d'objectif.
 *
 * Peuplement : thème du lieu (carte) ou, à défaut, tiré parmi DefaultThemes selon le biome.
 * Le niveau des monstres suit celui du joueur, recalculé à chaque visite : revenir plus fort
 * fait apparaître des créatures plus dangereuses aux mêmes emplacements, et les créatures
 * tuées le restent.
 */
UCLASS()
class RPGWORLDMAP_API UDungeonSiteGenerator : public UWildernessGenerator
{
	GENERATED_BODY()

public:
	UDungeonSiteGenerator();

	UPROPERTY(EditAnywhere, Category = "Dungeon")
	TSubclassOf<ADungeonEntrance> EntranceClass;

	/** Classe du générateur (un Blueprint enfant peut réagir à OnRoomPlaced, OnEntrancePlaced...). Vide : ADungeonGenerator. */
	UPROPERTY(EditAnywhere, Category = "Dungeon")
	TSubclassOf<ADungeonGenerator> DungeonClass;

	/**
	 * Kits disponibles. Celui dont le style figure dans les styles du thème (AllowedRoomStyles)
	 * est choisi ; plusieurs : tirage stable pour ce lieu ; aucun : le premier kit.
	 */
	UPROPERTY(EditAnywhere, Category = "Dungeon")
	TArray<TSoftObjectPtr<UDungeonKit>> Kits;

	UPROPERTY(EditAnywhere, Category = "Dungeon")
	FDungeonGenParams BaseParams;

	UPROPERTY(EditAnywhere, Category = "Dungeon")
	int32 ExtraMainPathPerSize = 2;

	UPROPERTY(EditAnywhere, Category = "Dungeon")
	int32 ExtraBranchesPerSize = 1;

	/** Position de l'intérieur par rapport à l'extérieur. */
	UPROPERTY(EditAnywhere, Category = "Dungeon")
	FVector InteriorOffset = FVector(0.0, 0.0, -100000.0);

	/** Distance entre le point d'arrivée et l'entrée. */
	UPROPERTY(EditAnywhere, Category = "Dungeon")
	float EntranceDistanceM = 30.f;

	/** Thèmes possibles pour les donjons sans thème sur la carte. */
	UPROPERTY(EditAnywhere, Category = "Dungeon|Population")
	TArray<FDungeonThemeChoice> DefaultThemes;

protected:
	virtual void Generate_Implementation(const FLocationContext& InContext, FLocationBuildResult& Result) override;

private:
	UDungeonTheme* ResolveTheme(const FLocationContext& InContext) const;
	UDungeonKit* ResolveKit(const FLocationContext& InContext, const UDungeonTheme* Theme) const;
	int32 ResolveTargetLevel(const FLocationContext& InContext) const;
};
