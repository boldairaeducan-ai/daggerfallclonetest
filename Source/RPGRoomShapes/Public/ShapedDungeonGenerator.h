#pragma once

#include "CoreMinimal.h"
#include "DungeonGenerator.h"
#include "ShapedDungeonGenerator.generated.h"

class UMaterialInterface;

/**
 * Générateur de donjon qui pose aussi la coque des pièces construites en code (UShapedRoomModule) :
 * un ADungeonRoomShape par pièce, entrée comprise, et une lumière par pièce si demandé.
 * Les pièces à niveau (LI_) sont chargées comme d'habitude. Docs/Design/RoomShapes.md, § 5.
 */
UCLASS()
class RPGROOMSHAPES_API AShapedDungeonGenerator : public ADungeonGenerator
{
	GENERATED_BODY()

public:
	/** Une lumière ponctuelle au plafond de chaque pièce (un donjon fermé est noir sans elles). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon|Shapes")
	bool bLightRooms = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon|Shapes", meta = (ClampMin = 0.0, Units = "Candela", EditCondition = "bLightRooms"))
	float LightIntensity = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon|Shapes", meta = (EditCondition = "bLightRooms"))
	FLinearColor LightColor = FLinearColor(1.f, 0.78f, 0.55f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon|Shapes")
	TObjectPtr<UMaterialInterface> FloorMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon|Shapes")
	TObjectPtr<UMaterialInterface> WallMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon|Shapes")
	TObjectPtr<UMaterialInterface> CeilingMaterial;

protected:
	virtual void OnRoomPlaced_Implementation(const FDungeonNode& Node, const FTransform& WorldTransform, URoomModule* Module) override;
	virtual void OnEntrancePlaced_Implementation(const FTransform& WorldTransform, URoomModule* Module) override;

private:
	void SpawnShape(const FTransform& WorldTransform, URoomModule* Module);
};
