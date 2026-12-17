#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DungeonGraph.h"
#include "BestiarySubsystem.h"
#include "DungeonLayoutSolver.h"
#include "DungeonValidation.h"
#include "RoomModule.h"
#include "TimerManager.h"
#include "DungeonGenerator.generated.h"

class ULevelStreamingDynamic;
class URoomModule;
class UDungeonKit;
class UCreatureDefinition;
class UDungeonTheme;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDungeonGenerated, bool, bSuccess);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnDungeonObjectiveReady, const FTransform&, WorldTransform, EDungeonObjectiveTarget, Target);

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

	/** Cible de quête (objectif Enemy) : posée sur l'emplacement d'objectif, tag "DungeonObjective". */
	UPROPERTY(BlueprintReadOnly, Category = "Population")
	bool bObjectiveTarget = false;
};

/**
 * Génère un donjon à l'exécution (Docs/Design/Donjons.md, § 3) :
 *   1. pièces du kit (UDungeonKit) et de ses kits inclus ;
 *   2. graphe logique (FDungeonGraph::Build) : racine = couloir, salles séparées par des couloirs ;
 *   3. placement spatial (FDungeonLayoutSolver), liaisons verticales et boucles de retour comprises ;
 *   4. entrée : pièce d'entrée accrochée sur une ouverture Entry d'un couloir, choisie au hasard
 *      parmi celles d'où l'objectif est atteignable, assez loin, et d'où l'on revient toujours ;
 *   5. raccourcis cachés : ouvertures libres qui se rejoignent (RoomShapes.md, § 4) ;
 *   6. validation V1 + V2 (FDungeonValidation), aller et retour ; un échec fait passer à l'essai suivant ;
 *   7. Level Instances, bouchons, portes verrouillées, trappes, passages secrets, liens de navigation
 *      (NavLinkProxy à sens unique sur chaque chute), peuplement ;
 *   8. une fois les salles chargées : vérification du chemin aller et retour sur le NavMesh (V4),
 *      puis OnObjectiveReady (c'est là que la quête pose son objet, son ennemi ou son captif).
 *
 * La même Seed donne toujours le même donjon.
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

	/** Taille et structure. CorridorRatio, MaxBranchLength et StairsChance viennent du kit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	FDungeonGenParams Params;

	/** Pièces et réglages de forme du type de donjon. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	TObjectPtr<UDungeonKit> Kit;

	/** Si un essai échoue (placement, entrée, validation), on réessaie avec une seed dérivée. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = 1))
	int32 MaxSeedRetries = 8;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	bool bGenerateOnBeginPlay = false;

	/** Thème du donjon : quelles familles de créatures y vivent. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon|Population")
	TObjectPtr<UDungeonTheme> Theme;

	/** Niveau de référence (en général, celui du joueur, recalculé à chaque visite). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon|Population", meta = (ClampMin = 1))
	int32 TargetLevel = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon|Population")
	FDungeonPopulationParams Population;

	/** Temps maximal d'attente du NavMesh avant de renoncer à la vérification V4. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon|Validation", meta = (ClampMin = 0.0))
	float NavigationWaitSeconds = 10.f;

	UFUNCTION(BlueprintPure, Category = "Dungeon|Population")
	const TArray<FCreatureSpawn>& GetPopulationPlan() const { return PopulationPlan; }

	UFUNCTION(BlueprintCallable, Category = "Dungeon")
	bool Generate();

	UFUNCTION(BlueprintCallable, Category = "Dungeon")
	void Clear();

	UFUNCTION(BlueprintPure, Category = "Dungeon")
	const FDungeonGraph& GetGraph() const { return Graph; }

	/** Pièces du graphe (sans la pièce d'entrée). */
	UFUNCTION(BlueprintPure, Category = "Dungeon")
	const TArray<FPlacedRoom>& GetPlacedRooms() const { return PlacedRooms; }

	/** Les salles sont des Level Instances chargées en asynchrone : vrai quand toutes sont visibles. */
	UFUNCTION(BlueprintPure, Category = "Dungeon")
	bool AreRoomsLoaded() const;

	/** Arrivée du joueur : premier SpawnPoint de la pièce d'entrée, sinon EntranceSpawnOffset (monde). */
	UFUNCTION(BlueprintPure, Category = "Dungeon")
	FTransform GetEntranceSpawnTransform() const;

	/** Pièce d'entrée (monde) : la sortie vers la surface s'y trouve. */
	UFUNCTION(BlueprintPure, Category = "Dungeon")
	FTransform GetEntranceTransform() const;

	/** Utilisé si la pièce d'entrée n'a pas de SpawnPoint. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	FVector EntranceSpawnOffset = FVector(0.0, 0.0, 100.0);

	/** Emplacement de la cible de quête (monde), vérifié par V4 si OnObjectiveReady a été diffusé. */
	UFUNCTION(BlueprintPure, Category = "Dungeon|Objective")
	FTransform GetObjectiveTransform() const;

	UFUNCTION(BlueprintPure, Category = "Dungeon|Objective")
	EDungeonObjectiveTarget GetObjectiveTarget() const { return ObjectiveTarget; }

	UFUNCTION(BlueprintPure, Category = "Dungeon|Objective")
	bool IsObjectiveReady() const { return bObjectiveReady; }

	/**
	 * Objectif Enemy : la créature à éliminer, un boss du thème posé sur l'emplacement d'objectif
	 * (elle remplace le boss ordinaire de la salle). Nul si elle a déjà été tuée lors d'une visite
	 * précédente, ou pour un autre objectif. Valide quand OnObjectiveReady est diffusé.
	 */
	UFUNCTION(BlueprintPure, Category = "Dungeon|Objective")
	APawn* GetObjectiveCreature() const { return ObjectiveCreature.Get(); }

	UPROPERTY(BlueprintAssignable, Category = "Dungeon")
	FOnDungeonGenerated OnDungeonGenerated;

	/** Salles chargées et chemin vérifié : poser la cible de quête à WorldTransform. */
	UPROPERTY(BlueprintAssignable, Category = "Dungeon|Objective")
	FOnDungeonObjectiveReady OnObjectiveReady;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/**
	 * Appelé pour chaque salle placée (transform en coordonnées monde).
	 * C'est ici qu'on fait apparaître clés, trésors, décor... Surchargeable en Blueprint et en C++
	 * (OnRoomPlaced_Implementation, ex. AShapedDungeonGenerator qui pose la coque des pièces).
	 */
	UFUNCTION(BlueprintNativeEvent, Category = "Dungeon")
	void OnRoomPlaced(const FDungeonNode& Node, const FTransform& WorldTransform, URoomModule* Module);
	virtual void OnRoomPlaced_Implementation(const FDungeonNode& Node, const FTransform& WorldTransform, URoomModule* Module) {}

	/** Pièce d'entrée posée (monde) : y mettre la sortie vers la surface. */
	UFUNCTION(BlueprintNativeEvent, Category = "Dungeon")
	void OnEntrancePlaced(const FTransform& WorldTransform, URoomModule* Module);
	virtual void OnEntrancePlaced_Implementation(const FTransform& WorldTransform, URoomModule* Module) {}

	/** Acteur détruit avec le donjon (Clear, nouvelle génération, fin de partie). */
	void AddSpawnedActor(AActor* Actor)
	{
		if (Actor)
		{
			SpawnedActors.Add(Actor);
		}
	}

	/** Après l'apparition de chaque créature (équipement, patrouille, butin...). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Dungeon|Population")
	void OnCreatureSpawned(APawn* Pawn, UCreatureDefinition* Creature, const FDungeonNode& Node);

private:
	/** Paramètres de travail : ceux du générateur, complétés par le kit et ce qu'il contient. */
	FDungeonGenParams MakeWorkingParams(const TArray<URoomModule*>& Modules) const;
	bool PlaceEntrance(const TArray<FPlacedRoom>& Rooms, const TArray<URoomModule*>& EntranceModules, FRandomStream& Stream,
		FPlacedRoom& OutPiece, FDungeonValidation::FEntrance& OutEntrance, FString& OutError) const;
	FTransform PickObjectiveTransform(const TArray<FPlacedRoom>& Rooms, FRandomStream& Stream) const;
	/** Ajoute à Graph.Links au plus Kit->MaxHiddenShortcuts raccourcis cachés, sans serrure contournée ni piège. */
	int32 AddHiddenShortcuts(TArray<FPlacedRoom>& Rooms, int32 EntranceNode, FRandomStream& Stream);
	static EDungeonObjectiveTarget ResolveObjectiveTarget(const FGameplayTagContainer& ObjectiveTags);

	void SpawnRooms();
	void SpawnLevelInstance(const FPlacedRoom& Room, int32 Index, const FTransform& WorldTransform);
	void SpawnSocketActors();
	/** Trappes (arbre et raccourcis) et passages secrets. */
	void SpawnLinkActors();
	/** Acteur de trappe en haut, et lien de navigation à sens unique (chute) du haut vers le bas. */
	void SpawnVerticalLink(const FPlacedRoom& Upper, int32 UpperSocket, const FPlacedRoom& Lower, int32 LowerSocket, bool bHidden);
	void SpawnSocketActorsForRoom(const FPlacedRoom& Room, int32 LockId);
	AActor* SpawnAtSocket(TSubclassOf<AActor> ActorClass, const FTransform& RoomWorldTransform, const FDoorSocket& Socket);
	void BuildPopulationPlan();
	FTransform GetSpawnPoint(const URoomModule& Module, int32 Index, FRandomStream& Stream) const;
	void TrySpawnPopulation();
	void SpawnPopulation();

	/** V4 : attend les salles et le NavMesh, vérifie le chemin entrée -> cible, puis OnObjectiveReady. */
	void TryFinalizeObjective();

	UPROPERTY(Transient)
	FDungeonGraph Graph;

	UPROPERTY(Transient)
	TArray<FPlacedRoom> PlacedRooms;

	/** Pièce d'entrée, accrochée à PlacedRooms[Entrance.HostRoomIndex]. */
	UPROPERTY(Transient)
	FPlacedRoom EntrancePiece;

	FDungeonValidation::FEntrance Entrance;

	/** En espace générateur. */
	FTransform ObjectiveTransform;
	EDungeonObjectiveTarget ObjectiveTarget = EDungeonObjectiveTarget::Item;
	bool bObjectiveReady = false;
	double ObjectiveWaitStart = 0.0;

	/** Distance (en pièces) de la pièce d'entrée à chaque noeud. */
	TArray<int32> DistanceFromEntrance;
	int32 SafeRadius = 1;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ULevelStreamingDynamic>> LoadedLevels;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> SpawnedActors;

	UPROPERTY(Transient)
	TArray<FCreatureSpawn> PopulationPlan;

	/** Créature cible (objectif Enemy). */
	TWeakObjectPtr<APawn> ObjectiveCreature;
	bool bPopulationSpawned = false;

	FTimerHandle PopulationTimer;
	FTimerHandle ObjectiveTimer;

	/** Rend les noms de Level Instances uniques entre deux générations. */
	int32 GenerationCounter = 0;
};
