#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DungeonGraph.h"
#include "DungeonLayoutSolver.h"
#include "DungeonGenerator.generated.h"

class ULevelStreamingDynamic;
class URoomModule;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDungeonGenerated, bool, bSuccess);

/**
 * Génère un donjon à l'exécution :
 *   1. graphe logique (FDungeonGraph::Build)
 *   2. placement spatial (FDungeonLayoutSolver)
 *   3. chargement des modules en Level Instances + bouchons / portes verrouillées.
 *
 * La même Seed donne toujours le même donjon. UDungeonSiteGenerator utilise la seed du lieu
 * pour qu'un donjon du monde soit identique à chaque visite.
 *
 * Navigation : le NavMesh doit être en Runtime Generation = Dynamic (voir DefaultEngine.ini).
 */
UCLASS()
class RPGDUNGEONGEN_API ADungeonGenerator : public AActor
{
	GENERATED_BODY()

public:
	ADungeonGenerator();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	int32 Seed = 1337;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	FDungeonGenParams Params;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	TArray<TObjectPtr<URoomModule>> ModuleLibrary;

	/** Mur placé sur chaque ouverture non utilisée. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	TSubclassOf<AActor> SocketCapClass;

	/** Porte placée sur chaque passage verrouillé. Reçoit le tag "Lock_<id>". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	TSubclassOf<AActor> LockedDoorClass;

	/** Si le placement échoue, on réessaie avec une seed dérivée. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = 1))
	int32 MaxSeedRetries = 8;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	bool bGenerateOnBeginPlay = false;

	UFUNCTION(BlueprintCallable, Category = "Dungeon")
	bool Generate();

	UFUNCTION(BlueprintCallable, Category = "Dungeon")
	void Clear();

	UFUNCTION(BlueprintPure, Category = "Dungeon")
	const FDungeonGraph& GetGraph() const { return Graph; }

	UFUNCTION(BlueprintPure, Category = "Dungeon")
	const TArray<FPlacedRoom>& GetPlacedRooms() const { return PlacedRooms; }

	/** Les salles sont des Level Instances chargées en asynchrone : vrai quand toutes sont visibles. */
	UFUNCTION(BlueprintPure, Category = "Dungeon")
	bool AreRoomsLoaded() const;

	/** Point d'apparition du joueur dans la salle d'entrée (monde). */
	UFUNCTION(BlueprintPure, Category = "Dungeon")
	FTransform GetEntranceSpawnTransform() const;

	/** Décalage du point d'apparition par rapport à l'origine de la salle d'entrée. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	FVector EntranceSpawnOffset = FVector(0.0, 0.0, 100.0);

	UPROPERTY(BlueprintAssignable, Category = "Dungeon")
	FOnDungeonGenerated OnDungeonGenerated;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/**
	 * Appelé pour chaque salle placée (transform en coordonnées monde).
	 * C'est ici qu'on fait apparaître clés, trésors, ennemis, PNJ à sauver...
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Dungeon")
	void OnRoomPlaced(const FDungeonNode& Node, const FTransform& WorldTransform, URoomModule* Module);

private:
	void SpawnRooms();
	void SpawnSocketActors();
	AActor* SpawnAtSocket(TSubclassOf<AActor> ActorClass, const FTransform& RoomWorldTransform, const FDoorSocket& Socket);

	UPROPERTY(Transient)
	FDungeonGraph Graph;

	UPROPERTY(Transient)
	TArray<FPlacedRoom> PlacedRooms;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ULevelStreamingDynamic>> LoadedLevels;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> SpawnedActors;

	/** Rend les noms de Level Instances uniques entre deux générations. */
	int32 GenerationCounter = 0;
};
