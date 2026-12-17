#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RoomModule.h"
#include "DungeonMarkers.generated.h"

class UArrowComponent;
class UBoxComponent;
class UTextRenderComponent;

/**
 * Repères à poser dans le niveau d'une pièce (LI_) : le bouton « Cuire la fiche » de la fiche
 * (URoomModule, DM_) les relit et remplit dimensions, ouvertures et emplacements.
 * Docs/Design/Donjons.md, § 2.4. Ce sont des acteurs d'éditeur : absents du jeu publié.
 */
UCLASS(Abstract, NotBlueprintable)
class RPGDUNGEONGEN_API ADungeonMarker : public AActor
{
	GENERATED_BODY()

public:
	ADungeonMarker();

protected:
	UPROPERTY(VisibleAnywhere, Category = "Marker")
	TObjectPtr<UArrowComponent> Arrow;

	UPROPERTY(VisibleAnywhere, Category = "Marker")
	TObjectPtr<UTextRenderComponent> Label;

	void SetLabel(const FString& Text, const FColor& Color);
};

/**
 * Une ouverture. Posez-la au sol, au milieu d'un côté de cellule (grille de 4 m), sur le bord
 * de la pièce, la flèche tournée vers l'extérieur.
 */
UCLASS()
class RPGDUNGEONGEN_API ADungeonSocketMarker : public ADungeonMarker
{
	GENERATED_BODY()

public:
	ADungeonSocketMarker();

	/** Door (2 m), Wide (4 m), Entry (emplacement possible de l'entrée, sur un mur de couloir). */
	UPROPERTY(EditAnywhere, Category = "Socket")
	FName Type = TEXT("Door");

	/** Ouvertures reliées à pied dans la pièce : même groupe. Un gouffre sépare deux groupes. */
	UPROPERTY(EditAnywhere, Category = "Socket", meta = (ClampMin = 0))
	int32 ConnectivityGroup = 0;

	virtual void OnConstruction(const FTransform& Transform) override;
};

/** Un emplacement de créature (dans une pièce d'entrée : l'arrivée du joueur). */
UCLASS()
class RPGDUNGEONGEN_API ADungeonSpawnMarker : public ADungeonMarker
{
	GENERATED_BODY()

public:
	ADungeonSpawnMarker();
};

/** Un emplacement de cible de quête, dans une salle d'objectif. */
UCLASS()
class RPGDUNGEONGEN_API ADungeonObjectiveMarker : public ADungeonMarker
{
	GENERATED_BODY()

public:
	ADungeonObjectiveMarker();

	UPROPERTY(EditAnywhere, Category = "Objective")
	EDungeonObjectiveTarget Target = EDungeonObjectiveTarget::Item;

	virtual void OnConstruction(const FTransform& Transform) override;
};

/**
 * Les limites de la pièce (facultatif : sans lui, elles sont calculées sur la géométrie qui a
 * des collisions). Elles sont arrondies à la grille de 4 m.
 */
UCLASS()
class RPGDUNGEONGEN_API ADungeonBoundsVolume : public AActor
{
	GENERATED_BODY()

public:
	ADungeonBoundsVolume();

	UPROPERTY(VisibleAnywhere, Category = "Bounds")
	TObjectPtr<UBoxComponent> Box;

	/** Boîte en espace du niveau. */
	FBox GetBox() const;
};
