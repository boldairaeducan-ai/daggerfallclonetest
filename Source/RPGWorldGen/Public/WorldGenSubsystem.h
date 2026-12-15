#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RPGSaveable.h"
#include "WorldGenTypes.h"
#include "WorldGenSubsystem.generated.h"

/**
 * Génération "macro" du monde, faite une fois au lancement de la partie :
 * relief et biomes (bruit), régions (Voronoï), lieux (villes, temples, donjons), routes (MST).
 *
 * Ce sont des données légères gardées en mémoire. Le contenu 3D est construit
 * cellule par cellule autour du joueur par AWorldCellStreamer.
 * Seuls la seed et les paramètres sont sauvegardés : tout le reste est régénéré.
 */
UCLASS()
class RPGWORLDGEN_API UWorldGenSubsystem : public UGameInstanceSubsystem, public IRPGSaveable
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "WorldGen")
	void GenerateWorld(int32 InSeed, const FWorldGenParams& InParams);

	UFUNCTION(BlueprintPure, Category = "WorldGen")
	bool IsWorldGenerated() const { return bGenerated; }

	UFUNCTION(BlueprintPure, Category = "WorldGen")
	int32 GetWorldSeed() const { return WorldSeed; }

	const FWorldGenParams& GetParams() const { return Params; }

	UFUNCTION(BlueprintPure, Category = "WorldGen")
	bool IsValidCell(FIntPoint Cell) const;

	UFUNCTION(BlueprintPure, Category = "WorldGen")
	FWorldCellInfo GetCellInfo(FIntPoint Cell) const;

	UFUNCTION(BlueprintPure, Category = "WorldGen")
	FIntPoint WorldToCell(const FVector& WorldLocation) const;

	/** Coin (min X, min Y) de la cellule, en coordonnées monde. */
	UFUNCTION(BlueprintPure, Category = "WorldGen")
	FVector CellToWorld(FIntPoint Cell) const;

	UFUNCTION(BlueprintPure, Category = "WorldGen")
	FVector GetLocationWorldPosition(int32 LocationIndex) const;

	UFUNCTION(BlueprintPure, Category = "WorldGen")
	const TArray<FWorldLocation>& GetLocations() const { return Locations; }

	UFUNCTION(BlueprintPure, Category = "WorldGen")
	const TArray<FWorldRegion>& GetRegions() const { return Regions; }

	UFUNCTION(BlueprintPure, Category = "WorldGen")
	const TArray<FWorldRoad>& GetRoads() const { return Roads; }

	UFUNCTION(BlueprintPure, Category = "WorldGen")
	bool FindLocationById(const FGuid& Id, FWorldLocation& OutLocation) const;

	/** Index des lieux du type demandé dans un rayon (en cellules), triés du plus proche au plus loin. */
	UFUNCTION(BlueprintCallable, Category = "WorldGen")
	TArray<int32> FindLocationsNear(FIntPoint Cell, int32 RadiusInCells, ELocationType Type, bool bAnyType = false) const;

	UFUNCTION(BlueprintPure, Category = "WorldGen")
	float EstimateTravelHours(FIntPoint From, FIntPoint To) const;

	// IRPGSaveable
	virtual FName GetSaveKey() const override { return TEXT("WorldGen"); }
	virtual void OnPostLoad() override;

private:
	void GenerateTerrain();
	void GenerateRegions();
	void GenerateLocations();
	void GenerateRoads();

	int32 AddLocation(int32 RegionIndex, ELocationType Type, FIntPoint Cell, uint32 LocalIndex, FRandomStream& Stream);
	bool IsFarFromSettlements(FIntPoint Cell, int32 MinSpacing) const;

	int32 CellIndex(FIntPoint Cell) const { return Cell.Y * Params.GridWidth + Cell.X; }
	FIntPoint IndexToCell(int32 Index) const { return FIntPoint(Index % Params.GridWidth, Index / Params.GridWidth); }
	float FractalNoise(float X, float Y, const FVector2D& Offset, int32 Octaves) const;

	UPROPERTY(SaveGame)
	int32 WorldSeed = 0;

	UPROPERTY(SaveGame)
	FWorldGenParams Params;

	UPROPERTY(SaveGame)
	bool bGenerated = false;

	TArray<float> Elevation;
	TArray<float> Moisture;
	TArray<EBiome> Biomes;
	TArray<int32> RegionOfCell;
	TMap<int32, TArray<int32>> LocationsByCell;

	TArray<FWorldLocation> Locations;
	TArray<FWorldRegion> Regions;
	TArray<FWorldRoad> Roads;
};
