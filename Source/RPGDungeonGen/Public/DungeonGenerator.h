#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DungeonGraph.h"
#include "BestiarySubsystem.h"
#include "DungeonLayoutSolver.h"
#include "TimerManager.h"
#include "DungeonGenerator.generated.h"

class ULevelStreamingDynamic;
class URoomModule;
class UCreatureDefinition;
class UDungeonTheme;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDungeonGenerated, bool, bSuccess);

/** Combien de monstres, et où. Le choix des espèces vient du thème (UDungeonTheme). */
USTRUCT(BlueprintType)
struct RPGDUNGEONGEN_API FDungeonPopulationParams
{
	GENERATED_BODY()

	/** Groupes dans une salle ordinaire (et la salle de la clé). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Population", meta = (ClampMin = 0))
	int32 GroupsPerRoom = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Population", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float CorridorGroupChance = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Population", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float DeadEndGroupChance = 0.5f;

	/** Le trésor est gardé par une élite. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Population")
	bool bEliteGuardsTreasure = true;

	/** Un boss dans la salle d'objectif. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Population")
	bool bBossInObjective = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Population", meta = (ClampMin = 0))
	int32 ObjectiveGuardGroups = 1;

	/** Chance qu'une salle ordinaire abrite aussi une élite (quêtes difficiles). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Population", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float RoomEliteChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Population", meta = (ClampMin = 1))
	int32 MaxCreaturesPerRoom = 8;
};

/** Une créature prévue par le plan de peuplement. */
USTRUCT(BlueprintType)
struct RPGDUNGEONGEN_API FCreatureSpawn
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Population")
	TObjectPtr<UCreatureDefinition> Creature;

	/** Index dans GetPlacedRooms(). */
	UPROPERTY(BlueprintReadOnly, Category = "Population")
	int32 RoomIndex = INDEX_NONE;

	/** En espace générateur. */
	UPROPERTY(BlueprintReadOnly, Category = "Population")
	FTransform Transform;

	UPROPERTY(BlueprintReadOnly, Category = "Population")
	ECreaturePickSource Source = ECreaturePickSource::None;

	/** Posé en tag sur le pion : une créature tuée le reste (UPersistentIdComponent). */
	UPROPERTY(BlueprintReadOnly, Category = "Population")
	FGuid StableId;
};

/**
 * Génère un donjon à l'exécution :
 *   1. graphe logique (FDungeonGraph::Build)
 *   2. placement spatial (FDungeonLayoutSolver)
 *   3. chargement des modules en Level Instances + bouchons / portes verrouillées ;
 *   4. peuplement selon le thème : un plan déterministe, puis les créatures apparaissent
 *      quand les salles sont chargées.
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

	/** Thème du donjon : quelles familles de créatures y vivent, quels styles de salles. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon|Population")
	TObjectPtr<UDungeonTheme> Theme;

	/** Niveau de référence (en général, celui du joueur, recalculé à chaque visite). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon|Population", meta = (ClampMin = 1))
	int32 TargetLevel = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon|Population")
	FDungeonPopulationParams Population;

	UFUNCTION(BlueprintPure, Category = "Dungeon|Population")
	const TArray<FCreatureSpawn>& GetPopulationPlan() const { return PopulationPlan; }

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

	/** Après l'apparition de chaque créature (équipement, patrouille, butin...). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Dungeon|Population")
	void OnCreatureSpawned(APawn* Pawn, UCreatureDefinition* Creature, const FDungeonNode& Node);

private:
	void SpawnRooms();
	void SpawnSocketActors();
	AActor* SpawnAtSocket(TSubclassOf<AActor> ActorClass, const FTransform& RoomWorldTransform, const FDoorSocket& Socket);
	TArray<URoomModule*> GatherModules() const;
	void BuildPopulationPlan();
	FTransform GetSpawnPoint(const URoomModule& Module, int32 Index, FRandomStream& Stream) const;
	void TrySpawnPopulation();
	void SpawnPopulation();

	UPROPERTY(Transient)
	FDungeonGraph Graph;

	UPROPERTY(Transient)
	TArray<FPlacedRoom> PlacedRooms;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ULevelStreamingDynamic>> LoadedLevels;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> SpawnedActors;

	UPROPERTY(Transient)
	TArray<FCreatureSpawn> PopulationPlan;

	FTimerHandle PopulationTimer;

	/** Rend les noms de Level Instances uniques entre deux générations. */
	int32 GenerationCounter = 0;
};
