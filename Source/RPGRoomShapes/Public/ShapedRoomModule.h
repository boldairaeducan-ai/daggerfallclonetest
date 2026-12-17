#pragma once

#include "CoreMinimal.h"
#include "RoomModule.h"
#include "DungeonRoomShape.h"
#include "ShapedRoomModule.generated.h"

/**
 * Fiche de pièce sans niveau : sa forme (FRoomShapeDesc) suffit. Les limites et les ouvertures
 * en sont tirées (ApplyShape), et AShapedDungeonGenerator pose la coque (ADungeonRoomShape) à
 * l'emplacement de la pièce. Sert aux donjons de test et aux maquettes en gris, avant habillage.
 * Docs/Design/RoomShapes.md, § 5.
 */
UCLASS(BlueprintType)
class RPGROOMSHAPES_API UShapedRoomModule : public URoomModule
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	FRoomShapeDesc Shape;

	/** Remplit Bounds et Sockets d'après Shape (Level reste vide). */
	UFUNCTION(CallInEditor, Category = "Shape", meta = (DisplayName = "Appliquer la forme"))
	void ApplyShape();

	/** Construction en code : fiche transiente, forme appliquée. */
	static UShapedRoomModule* Create(UObject* Outer, FName Name, const FRoomShapeDesc& InShape, const FGameplayTagContainer& InTags);

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;
#endif
};
