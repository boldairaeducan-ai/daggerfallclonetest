#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WorldGenTypes.h"
#include "WorldCellActor.generated.h"

/**
 * Contenu d'une cellule du monde (500 m par défaut), créé et détruit par AWorldCellStreamer.
 *
 * Sous-classez en Blueprint pour construire le terrain, la végétation (un PCGComponent
 * en mode "Generate at Runtime" est idéal) et les bâtiments. Toute la génération
 * doit utiliser MakeCellStream() : la même cellule doit toujours donner le même résultat.
 */
UCLASS(Blueprintable)
class RPGWORLDGEN_API AWorldCellActor : public AActor
{
	GENERATED_BODY()

public:
	AWorldCellActor();

	void InitializeCell(const FWorldCellInfo& InInfo);

	UFUNCTION(BlueprintPure, Category = "WorldCell")
	const FWorldCellInfo& GetCellInfo() const { return CellInfo; }

	UFUNCTION(BlueprintPure, Category = "WorldCell")
	FRandomStream MakeCellStream(int32 Salt) const;

protected:
	/** Construit le contenu. L'implémentation C++ place les acteurs des lieux présents dans la cellule. */
	UFUNCTION(BlueprintNativeEvent, Category = "WorldCell")
	void BuildCell(const FWorldCellInfo& Info);

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Acteur à placer pour chaque type de lieu (ville, donjon...). Il reçoit l'Id du lieu en tag. */
	UPROPERTY(EditDefaultsOnly, Category = "WorldCell")
	TMap<ELocationType, TSubclassOf<AActor>> LocationActorClasses;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "WorldCell")
	TArray<TObjectPtr<AActor>> SpawnedActors;

private:
	UPROPERTY(Transient)
	FWorldCellInfo CellInfo;
};
