#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LocationActors.generated.h"

class ADungeonGenerator;
class UBoxComponent;
class USphereComponent;

/**
 * Entrée d'un lieu caché, posée dans une zone de fouille.
 * Le joueur qui s'en approche découvre le lieu (il devient Known sur la carte).
 * Dans un Blueprint enfant : maillage (grotte, ruines) + interaction qui appelle Enter().
 */
UCLASS(Blueprintable)
class RPGWORLDMAP_API ALocationEntrance : public AActor
{
	GENERATED_BODY()

public:
	ALocationEntrance();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Location")
	FName TargetLocationId;

	UFUNCTION(BlueprintCallable, Category = "Location")
	void Enter();

protected:
	virtual void NotifyActorBeginOverlap(AActor* OtherActor) override;

	UFUNCTION(BlueprintImplementableEvent, Category = "Location")
	void OnDiscovered();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Location")
	TObjectPtr<USphereComponent> DiscoveryTrigger;

private:
	bool bDiscovered = false;
};

/** Limite de la zone jouable : en sortir propose de revenir à la carte. */
UCLASS()
class RPGWORLDMAP_API ALocationBoundary : public AActor
{
	GENERATED_BODY()

public:
	ALocationBoundary();

	void SetBounds(const FBox& Bounds);

protected:
	virtual void NotifyActorEndOverlap(AActor* OtherActor) override;

	UPROPERTY(VisibleAnywhere, Category = "Location")
	TObjectPtr<UBoxComponent> Box;
};

/**
 * Entrée d'un donjon. L'intérieur est généré sous la zone (ADungeonGenerator) ;
 * entrer et sortir sont de simples téléportations, sans changement de niveau.
 * Dans le module d'entrée du donjon, la sortie appelle ExitDungeon
 * (trouver l'entrée avec Get Actor Of Class).
 */
UCLASS(Blueprintable)
class RPGWORLDMAP_API ADungeonEntrance : public AActor
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	TObjectPtr<ADungeonGenerator> Dungeon;

	/** Où réapparaître en sortant. */
	UPROPERTY(BlueprintReadWrite, Category = "Dungeon")
	FTransform ReturnTransform;

	/** Faux tant que les salles ne sont pas chargées (chargement asynchrone) : réessayer. */
	UFUNCTION(BlueprintCallable, Category = "Dungeon")
	bool EnterDungeon(APawn* Pawn);

	UFUNCTION(BlueprintCallable, Category = "Dungeon")
	void ExitDungeon(APawn* Pawn);
};
