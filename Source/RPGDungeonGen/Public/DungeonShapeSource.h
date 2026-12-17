#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "RoomModule.h"
#include "DungeonShapeSource.generated.h"

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UDungeonShapeSource : public UInterface
{
	GENERATED_BODY()
};

/**
 * Acteur posé dans le niveau d'une pièce qui connaît déjà ses limites et ses ouvertures
 * (ex. ADungeonRoomShape, module RPGRoomShapes). « Cuire la fiche » les lit directement,
 * en plus des repères ADungeonSocketMarker.
 */
class RPGDUNGEONGEN_API IDungeonShapeSource
{
	GENERATED_BODY()

public:
	/** Limites et ouvertures en espace de l'acteur (calculées depuis ses propriétés, niveau ouvert ou non). */
	virtual void GetShapeLayout(FBox& OutBounds, TArray<FDoorSocket>& OutSockets) const = 0;
};
