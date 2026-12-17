#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DungeonShapeSource.h"
#include "RoomModule.h"
#include "DungeonRoomShape.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;

/** Mur d'une cellule, dans l'ordre des quarts de tour des ouvertures (0 = +X, 1 = +Y, 2 = -X, 3 = -Y). */
UENUM(BlueprintType)
enum class ERoomShapeSide : uint8
{
	PosX UMETA(DisplayName = "+X"),
	PosY UMETA(DisplayName = "+Y"),
	NegX UMETA(DisplayName = "-X"),
	NegY UMETA(DisplayName = "-Y")
};

/** Ouverture dans un mur. */
USTRUCT(BlueprintType)
struct RPGROOMSHAPES_API FRoomShapeOpening
{
	GENERATED_BODY()

	/** Cellule (0, 0 = coin du pivot). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Opening")
	FIntPoint Cell = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Opening")
	ERoomShapeSide Side = ERoomShapeSide::PosX;

	/** Étage de l'ouverture dans une pièce haute (0 = au sol). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Opening", meta = (ClampMin = 0))
	int32 Floor = 0;

	/** Door (2 m), Wide (4 m), Entry (emplacement possible de l'entrée, 2 m). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Opening")
	FName Type = TEXT("Door");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Opening", meta = (ClampMin = 0))
	int32 ConnectivityGroup = 0;
};

/** Ouverture au plafond ou au sol, au centre d'une cellule. */
USTRUCT(BlueprintType)
struct RPGROOMSHAPES_API FRoomShapeVerticalOpening
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Opening")
	FIntPoint Cell = FIntPoint::ZeroValue;

	/** Vrai : au plafond (Up). Faux : au sol (Down). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Opening")
	bool bCeiling = false;

	/** Hatch (trappe de 2 m), Shaft (puits de 4 m : toute la cellule). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Opening")
	FName Type = TEXT("Hatch");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Opening", meta = (ClampMin = 0))
	int32 ConnectivityGroup = 0;
};

/**
 * Forme d'une pièce, sans acteur : taille, étages, cellules retirées et ouvertures.
 * Sert à ADungeonRoomShape et aux fiches construites en code (UShapedRoomModule), qui en tirent
 * leurs limites et leurs ouvertures sans charger de niveau.
 */
USTRUCT(BlueprintType)
struct RPGROOMSHAPES_API FRoomShapeDesc
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = 1, ClampMax = 16))
	FIntPoint SizeInCells = FIntPoint(2, 2);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = 1, ClampMax = 4))
	int32 Floors = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	TArray<FIntPoint> RemovedCells;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	TArray<FRoomShapeOpening> Openings;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	TArray<FRoomShapeVerticalOpening> VerticalOpenings;

	/** Cellule dans la forme (dans le rectangle et non retirée). */
	bool IsCellOccupied(const FIntPoint& Cell) const;

	/** Le mur de cette cellule donne-t-il sur l'extérieur, sur une face de la boîte englobante ? */
	bool IsOnOuterFace(const FIntPoint& Cell, ERoomShapeSide Side) const;

	/**
	 * Limites (0, 0, 0) - (SizeX * 4 m, SizeY * 4 m, Floors * 4 m) et ouvertures, comme la cuisson
	 * les lirait : murs au milieu du côté de cellule, trappes au centre de la cellule.
	 * Les ouvertures invalides (renfoncement, étage absent, cellule hors forme) sont ignorées.
	 */
	void GetLayout(FBox& OutBounds, TArray<FDoorSocket>& OutSockets) const;

	static FIntPoint SideOffset(ERoomShapeSide Side);

	// --- Construction en code ---------------------------------------------------

	FRoomShapeDesc() = default;
	FRoomShapeDesc(int32 SizeX, int32 SizeY, int32 InFloors = 1) : SizeInCells(SizeX, SizeY), Floors(InFloors) {}

	/** Ajoute une ouverture de mur ; renvoie *this pour enchaîner. */
	FRoomShapeDesc& Open(int32 CellX, int32 CellY, ERoomShapeSide Side, FName Type = TEXT("Door"), int32 Floor = 0, int32 Group = 0);
	FRoomShapeDesc& OpenVertical(int32 CellX, int32 CellY, bool bCeiling, FName Type = TEXT("Hatch"), int32 Group = 0);
	FRoomShapeDesc& Remove(int32 CellX, int32 CellY);
};

/**
 * Forme de pièce générée (Docs/Design/RoomShapes.md) : sol, murs et plafond sur la grille de 4 m,
 * avec les ouvertures demandées. Le level designer la pose à l'origine du niveau LI_ de la pièce,
 * règle la taille et les ouvertures, puis habille la pièce. « Cuire la fiche » du DM_ lit
 * directement ses limites et ses ouvertures : pas besoin de repère d'ouverture.
 *
 * Géométrie de travail : des cubes instanciés (un composant pour le sol, un pour les murs,
 * un pour le plafond), avec collisions, qu'on peut garder ou masquer une fois la pièce habillée.
 */
UCLASS(HideCategories = (Physics, Collision, Lighting, Rendering, HLOD, Cooking, Replication, Networking, Input, LOD))
class RPGROOMSHAPES_API ADungeonRoomShape : public AActor, public IDungeonShapeSource
{
	GENERATED_BODY()

public:
	ADungeonRoomShape();

	// --- Forme -----------------------------------------------------------------

	/** Taille en cellules de 4 m. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room|Shape", meta = (ClampMin = 1, ClampMax = 16))
	FIntPoint SizeInCells = FIntPoint(2, 2);

	/** Hauteur en étages de 4 m (une salle haute en a plusieurs, sans plancher intermédiaire). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room|Shape", meta = (ClampMin = 1, ClampMax = 4))
	int32 Floors = 1;

	/** Cellules retirées du rectangle : pièces en L, en T, en U... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room|Shape")
	TArray<FIntPoint> RemovedCells;

	// --- Ouvertures --------------------------------------------------------------

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room|Openings")
	TArray<FRoomShapeOpening> Openings;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room|Openings")
	TArray<FRoomShapeVerticalOpening> VerticalOpenings;

	// --- Tirage au hasard ----------------------------------------------------------

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room|Random", meta = (ClampMin = 1))
	int32 RandomMinOpenings = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room|Random", meta = (ClampMin = 1))
	int32 RandomMaxOpenings = 4;

	/** Types tirés pour les ouvertures de mur. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room|Random")
	TArray<FName> RandomTypes = { TEXT("Door") };

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room|Random", meta = (ClampMin = 0))
	int32 RandomFloorOpenings = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room|Random", meta = (ClampMin = 0))
	int32 RandomCeilingOpenings = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room|Random")
	FName RandomVerticalType = TEXT("Hatch");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room|Random")
	int32 RandomSeed = 0;

	/** Remplace les ouvertures par un tirage : entre RandomMinOpenings et RandomMaxOpenings dans les murs extérieurs. */
	UFUNCTION(CallInEditor, Category = "Room|Random", meta = (DisplayName = "Ouvertures au hasard"))
	void RandomizeOpenings();

	/** Comme « Ouvertures au hasard », avec une nouvelle graine. */
	UFUNCTION(CallInEditor, Category = "Room|Random", meta = (DisplayName = "Nouveau tirage"))
	void RandomizeWithNewSeed();

	UFUNCTION(CallInEditor, Category = "Room|Openings", meta = (DisplayName = "Retirer les ouvertures"))
	void ClearOpenings();

	// --- Dimensions -------------------------------------------------------------

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room|Dimensions", meta = (ClampMin = 5.0, Units = "cm"))
	float WallThickness = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room|Dimensions", meta = (ClampMin = 5.0, Units = "cm"))
	float SlabThickness = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room|Dimensions", meta = (ClampMin = 100.0, Units = "cm"))
	float DoorHeight = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room|Dimensions", meta = (ClampMin = 100.0, Units = "cm"))
	float WideHeight = 360.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room|Dimensions")
	bool bGenerateCeiling = true;

	// --- Apparence ----------------------------------------------------------------

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room|Look")
	TObjectPtr<UMaterialInterface> FloorMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room|Look")
	TObjectPtr<UMaterialInterface> WallMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room|Look")
	TObjectPtr<UMaterialInterface> CeilingMaterial;

	/** Problèmes trouvés à la dernière génération (ouverture dans un renfoncement, cellule absente...). */
	UPROPERTY(VisibleAnywhere, Category = "Room")
	TArray<FString> Problems;

	// --- IDungeonShapeSource ----------------------------------------------------------
	virtual void GetShapeLayout(FBox& OutBounds, TArray<FDoorSocket>& OutSockets) const override;

	/** Forme de cet acteur (taille, étages, cellules retirées, ouvertures). */
	FRoomShapeDesc GetShapeDesc() const;

	/** Remplace la forme et reconstruit la géométrie. */
	void SetShapeDesc(const FRoomShapeDesc& Desc);

	/** Pour un acteur posé en jeu : composants mobiles (pas d'éclairage précalculé à refaire). */
	void MakeMovable();

	virtual void OnConstruction(const FTransform& Transform) override;

	/** Cellule dans la forme (dans le rectangle et non retirée). */
	bool IsCellOccupied(const FIntPoint& Cell) const;

	/** Le mur de cette cellule donne-t-il sur l'extérieur, sur une face de la boîte englobante ? */
	bool IsOnOuterFace(const FIntPoint& Cell, ERoomShapeSide Side) const;

	static FIntPoint SideOffset(ERoomShapeSide Side) { return FRoomShapeDesc::SideOffset(Side); }

private:
	void Rebuild();
	void BuildFloorOrCeiling(UInstancedStaticMeshComponent* Component, double ZMin, double ZMax, bool bCeiling);
	void BuildWalls();
	void AddBox(UInstancedStaticMeshComponent* Component, const FVector& Min, const FVector& Max);
	double GetOpeningWidth(FName Type) const;
	double GetOpeningHeight(FName Type) const;
	double GetVerticalHoleSize(FName Type) const;
	void RefreshInEditor();

	UPROPERTY(VisibleAnywhere, Category = "Room|Components")
	TObjectPtr<UInstancedStaticMeshComponent> FloorMesh;

	UPROPERTY(VisibleAnywhere, Category = "Room|Components")
	TObjectPtr<UInstancedStaticMeshComponent> WallMesh;

	UPROPERTY(VisibleAnywhere, Category = "Room|Components")
	TObjectPtr<UInstancedStaticMeshComponent> CeilingMesh;
};
