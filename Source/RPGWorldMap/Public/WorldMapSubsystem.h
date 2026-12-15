#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RPGSaveable.h"
#include "WorldMapTypes.h"
#include "WorldMapSubsystem.generated.h"

class UWorldMapDefinition;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnLocationKnowledgeChanged, FName, LocationId, ELocationKnowledge, Knowledge);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnRegionRevealed, FName, RegionId);

/**
 * La carte du monde pendant la partie : lieux, brouillard, position du joueur.
 *
 * Brouillard : la majorité des lieux sont visibles dès le départ (Visibility = Known).
 * Les lieux Hidden (donjons secrets, sanctuaires...) se révèlent par :
 *   - une rumeur (RevealLocation(Id, true)) : zone approximative, il faut fouiller ;
 *   - une quête (le lieu visé devient Known à l'acceptation) ;
 *   - l'exploration (trouver l'entrée en fouillant les environs).
 * Une région entière peut aussi démarrer cachée (bStartsRevealed = false).
 */
UCLASS(Config = Game)
class RPGWORLDMAP_API UWorldMapSubsystem : public UGameInstanceSubsystem, public IRPGSaveable
{
	GENERATED_BODY()

public:
	/** Carte utilisée par le jeu (DefaultGame.ini). */
	UPROPERTY(Config)
	TSoftObjectPtr<UWorldMapDefinition> DefaultMap;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Nouvelle partie : seed, brouillard remis à zéro, joueur au lieu de départ. Seed 0 = aléatoire. */
	UFUNCTION(BlueprintCallable, Category = "WorldMap")
	void StartNewGame(int32 InSeed);

	/** Remplace la carte (carte de test construite en code). À appeler avant StartNewGame. */
	UFUNCTION(BlueprintCallable, Category = "WorldMap")
	void SetMap(UWorldMapDefinition* InMap);

	UFUNCTION(BlueprintPure, Category = "WorldMap")
	bool HasActiveGame() const { return bGameStarted; }

	UFUNCTION(BlueprintPure, Category = "WorldMap")
	UWorldMapDefinition* GetMap() const { return Map; }

	UFUNCTION(BlueprintPure, Category = "WorldMap")
	int32 GetWorldSeed() const { return WorldSeed; }

	// --- Lieux -------------------------------------------------------------

	const FMapLocationDef* GetLocationDef(FName LocationId) const;
	const FMapRegionDef* GetRegionDef(FName RegionId) const;

	UFUNCTION(BlueprintPure, Category = "WorldMap")
	bool FindLocation(FName LocationId, FMapLocationDef& OutLocation) const;

	UFUNCTION(BlueprintPure, Category = "WorldMap")
	bool FindRegion(FName RegionId, FMapRegionDef& OutRegion) const;

	/** Biome effectif d'un lieu (le sien ou celui de sa région). */
	UFUNCTION(BlueprintPure, Category = "WorldMap")
	EBiome GetLocationBiome(FName LocationId) const;

	/** Faction effective d'un lieu (la sienne ou celle de sa région). */
	UFUNCTION(BlueprintPure, Category = "WorldMap")
	FGameplayTag GetLocationFaction(FName LocationId) const;

	/** Région contenant ce point (contour), sinon celle du lieu le plus proche. */
	UFUNCTION(BlueprintPure, Category = "WorldMap")
	FName FindRegionAt(FVector2D MapPosition) const;

	/**
	 * Lieux du type demandé dans un rayon, du plus proche au plus loin.
	 * bIncludeUnknown : inclure les lieux que le joueur ne connaît pas (utile aux quêtes et rumeurs).
	 */
	UFUNCTION(BlueprintCallable, Category = "WorldMap")
	TArray<FName> FindLocationsNear(FVector2D MapPosition, float RadiusKm, ELocationType Type, bool bAnyType = false, bool bIncludeUnknown = false) const;

	/** Seed du contenu d'un lieu : même partie + même lieu = même ville, même donjon. */
	UFUNCTION(BlueprintPure, Category = "WorldMap")
	int32 GetLocationSeed(FName LocationId) const;

	// --- Brouillard --------------------------------------------------------

	UFUNCTION(BlueprintPure, Category = "WorldMap|Fog")
	ELocationKnowledge GetKnowledge(FName LocationId) const;

	UFUNCTION(BlueprintPure, Category = "WorldMap|Fog")
	bool IsRegionRevealed(FName RegionId) const;

	/** Ne fait jamais régresser la connaissance. Révèle aussi la région du lieu. */
	UFUNCTION(BlueprintCallable, Category = "WorldMap|Fog")
	void RevealLocation(FName LocationId, bool bRumorOnly = false);

	UFUNCTION(BlueprintCallable, Category = "WorldMap|Fog")
	void MarkVisited(FName LocationId);

	UFUNCTION(BlueprintCallable, Category = "WorldMap|Fog")
	void RevealRegion(FName RegionId);

	/** Lieux à afficher sur la carte (au moins Rumored). */
	UFUNCTION(BlueprintPure, Category = "WorldMap|Fog")
	TArray<FName> GetVisibleLocations() const;

	/**
	 * Choisit un lieu inconnu à proximité, pour une rumeur de PNJ ou un livre.
	 * RumorSeed : par exemple hash(PNJ, jour) pour que le PNJ répète la même rumeur dans la journée.
	 */
	UFUNCTION(BlueprintCallable, Category = "WorldMap|Fog")
	FName PickRumor(FVector2D Near, float RadiusKm, int32 RumorSeed) const;

	// --- Position du joueur ------------------------------------------------

	/** Lieu où se trouve le joueur. None pendant une rencontre en chemin. */
	UFUNCTION(BlueprintPure, Category = "WorldMap")
	FName GetCurrentLocationId() const { return CurrentLocationId; }

	UFUNCTION(BlueprintPure, Category = "WorldMap")
	FVector2D GetPlayerMapPosition() const { return PlayerMapPosition; }

	void SetPlayerPosition(FVector2D MapPosition, FName AtLocation);

	UPROPERTY(BlueprintAssignable, Category = "WorldMap|Fog")
	FOnLocationKnowledgeChanged OnLocationKnowledgeChanged;

	UPROPERTY(BlueprintAssignable, Category = "WorldMap|Fog")
	FOnRegionRevealed OnRegionRevealed;

	// IRPGSaveable
	virtual FName GetSaveKey() const override { return TEXT("WorldMap"); }
	virtual void OnPostLoad() override;

private:
	void LoadMap();
	void BuildIndex();
	void SetKnowledge(FName LocationId, ELocationKnowledge Knowledge);
	ELocationKnowledge GetDefaultKnowledge(const FMapLocationDef& Location) const;

	UPROPERTY(Transient)
	TObjectPtr<UWorldMapDefinition> Map;

	TMap<FName, int32> LocationIndex;
	TMap<FName, int32> RegionIndex;

	UPROPERTY(SaveGame)
	int32 WorldSeed = 0;

	UPROPERTY(SaveGame)
	bool bGameStarted = false;

	/** Seulement ce qui diffère de l'état de départ. */
	UPROPERTY(SaveGame)
	TMap<FName, ELocationKnowledge> Knowledge;

	UPROPERTY(SaveGame)
	TSet<FName> RevealedRegions;

	UPROPERTY(SaveGame)
	FName CurrentLocationId;

	UPROPERTY(SaveGame)
	FVector2D PlayerMapPosition = FVector2D::ZeroVector;
};
