#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WorldCellStreamer.generated.h"

class AWorldCellActor;

/**
 * À placer une fois dans le niveau du monde extérieur.
 * Charge les cellules autour du joueur et décharge les lointaines.
 *
 * Pourquoi pas World Partition ? Il est pensé pour des mondes construits dans l'éditeur.
 * Ici, le contenu n'existe pas avant que le joueur approche : on le crée à la volée.
 * Les Large World Coordinates (actives par défaut en UE5) gèrent la précision à grande distance.
 */
UCLASS()
class RPGWORLDGEN_API AWorldCellStreamer : public AActor
{
	GENERATED_BODY()

public:
	AWorldCellStreamer();

	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, Category = "Streaming")
	TSubclassOf<AWorldCellActor> CellActorClass;

	/** Rayon (en cellules) chargé autour du joueur. */
	UPROPERTY(EditAnywhere, Category = "Streaming", meta = (ClampMin = 0))
	int32 LoadRadius = 2;

	/** Rayon au-delà duquel on décharge. Plus grand que LoadRadius pour éviter les va-et-vient. */
	UPROPERTY(EditAnywhere, Category = "Streaming", meta = (ClampMin = 1))
	int32 UnloadRadius = 3;

	/** Limite de cellules créées par mise à jour, pour lisser les pics de charge. */
	UPROPERTY(EditAnywhere, Category = "Streaming", meta = (ClampMin = 1))
	int32 MaxCellsPerUpdate = 2;

	UPROPERTY(EditAnywhere, Category = "Streaming")
	float UpdateInterval = 0.25f;

	UFUNCTION(BlueprintCallable, Category = "Streaming")
	void UnloadAll();

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void UpdateStreaming(const FIntPoint& Center);

	UPROPERTY(Transient)
	TMap<FIntPoint, TObjectPtr<AWorldCellActor>> LoadedCells;

	float TimeSinceUpdate = 0.f;
};
