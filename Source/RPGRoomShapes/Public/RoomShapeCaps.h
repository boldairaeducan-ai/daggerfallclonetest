#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RoomShapeCaps.generated.h"

class UStaticMeshComponent;

/**
 * Bouchon d'ouverture de mur pour les coques ADungeonRoomShape : un pan de mur plein de 4 x 4 m,
 * à poser sur l'ouverture (repère au sol, au milieu du côté de cellule, X vers l'extérieur).
 * Comme le mur de la coque, il est à l'intérieur de la pièce. Pour UDungeonKit::SocketCapClass
 * et EntryCapClass.
 */
UCLASS()
class RPGROOMSHAPES_API ARoomShapeWallCap : public AActor
{
	GENERATED_BODY()

public:
	ARoomShapeWallCap();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cap", meta = (ClampMin = 5.0, Units = "cm"))
	float WallThickness = 20.f;

	virtual void OnConstruction(const FTransform& Transform) override;

protected:
	UPROPERTY(VisibleAnywhere, Category = "Cap")
	TObjectPtr<UStaticMeshComponent> Mesh;
};

/**
 * Bouchon d'ouverture de sol ou de plafond : dalle de 4 x 4 m sous le repère (centre de la
 * cellule, à la hauteur du sol ou du plafond). Pour UDungeonKit::VerticalCapClass.
 */
UCLASS()
class RPGROOMSHAPES_API ARoomShapeSlabCap : public AActor
{
	GENERATED_BODY()

public:
	ARoomShapeSlabCap();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cap", meta = (ClampMin = 5.0, Units = "cm"))
	float SlabThickness = 20.f;

	virtual void OnConstruction(const FTransform& Transform) override;

protected:
	UPROPERTY(VisibleAnywhere, Category = "Cap")
	TObjectPtr<UStaticMeshComponent> Mesh;
};
