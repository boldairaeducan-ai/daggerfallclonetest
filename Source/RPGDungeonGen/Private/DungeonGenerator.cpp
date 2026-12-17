#include "DungeonGenerator.h"

#include "Components/SceneComponent.h"
#include "CreatureDefinition.h"
#include "DungeonTheme.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Pawn.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Engine/World.h"
#include "RoomModule.h"
#include "RPGSeed.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(DungeonGenerator)

DEFINE_LOG_CATEGORY_STATIC(LogDungeonGen, Log, All);

namespace
{
	constexpr uint32 SaltPopulation = 0x504F504C; // "POPL"
	constexpr uint32 SaltCreatureIds = 0x43525452; // "CRTR"
}

ADungeonGenerator::ADungeonGenerator()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ADungeonGenerator::BeginPlay()
{
	Super::BeginPlay();
	if (bGenerateOnBeginPlay)
	{
		Generate();
	}
}

void ADungeonGenerator::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Clear();
	Super::EndPlay(EndPlayReason);
}

bool ADungeonGenerator::Generate()
{
	Clear();

	const TArray<URoomModule*> Modules = GatherModules();
	if (Modules.IsEmpty())
	{
		UE_LOG(LogDungeonGen, Warning, TEXT("%s : ModuleLibrary est vide."), *GetName());
		OnDungeonGenerated.Broadcast(false);
		return false;
	}

	for (int32 Try = 0; Try < MaxSeedRetries; ++Try)
	{
		FRandomStream Stream = FRPGSeed::MakeStream(Seed, FIntPoint::ZeroValue, static_cast<uint32>(Try));
		Graph = FDungeonGraph::Build(Params, Stream);

		FDungeonLayoutSolver Solver(Graph, Modules, Stream, Params.MaxPlacementAttempts);
		TArray<FPlacedRoom> Rooms;
		if (Solver.Solve(Rooms))
		{
			PlacedRooms = MoveTemp(Rooms);
			++GenerationCounter;
			SpawnRooms();
			SpawnSocketActors();
			BuildPopulationPlan();
			TrySpawnPopulation();
			UE_LOG(LogDungeonGen, Log, TEXT("Donjon seed %d : %d salles (essai %d)."), Seed, PlacedRooms.Num(), Try + 1);
			OnDungeonGenerated.Broadcast(true);
			return true;
		}
	}

	UE_LOG(LogDungeonGen, Warning, TEXT("Donjon seed %d : placement impossible. Ajoutez des modules variés (couloirs, coudes, jonctions)."), Seed);
	Graph = FDungeonGraph();
	OnDungeonGenerated.Broadcast(false);
	return false;
}

void ADungeonGenerator::SpawnRooms()
{
	const FTransform GeneratorTransform = GetActorTransform();

	for (int32 Index = 0; Index < PlacedRooms.Num(); ++Index)
	{
		const FPlacedRoom& Room = PlacedRooms[Index];
		const FTransform WorldTransform = Room.Transform * GeneratorTransform;

		if (!Room.Module->Level.IsNull())
		{
			bool bSuccess = false;
			const FString InstanceName = FString::Printf(TEXT("%s_G%d_R%d"), *GetName(), GenerationCounter, Index);
			ULevelStreamingDynamic* Level = ULevelStreamingDynamic::LoadLevelInstanceBySoftObjectPtr(
				this, Room.Module->Level, WorldTransform.GetLocation(), WorldTransform.Rotator(), bSuccess, InstanceName);
			if (bSuccess && Level)
			{
				LoadedLevels.Add(Level);
			}
		}

		OnRoomPlaced(Graph.Nodes[Room.NodeId], WorldTransform, Room.Module);
	}
}

AActor* ADungeonGenerator::SpawnAtSocket(TSubclassOf<AActor> ActorClass, const FTransform& RoomWorldTransform, const FDoorSocket& Socket)
{
	if (!ActorClass)
	{
		return nullptr;
	}
	const FTransform SocketLocal(FRotator(0.f, Socket.GetYaw(), 0.f), Socket.Location);
	const FTransform SocketWorld = SocketLocal * RoomWorldTransform;

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AActor* Spawned = GetWorld()->SpawnActor<AActor>(ActorClass, SocketWorld, SpawnParams);
	if (Spawned)
	{
		SpawnedActors.Add(Spawned);
	}
	return Spawned;
}

void ADungeonGenerator::SpawnSocketActors()
{
	const FTransform GeneratorTransform = GetActorTransform();

	for (const FPlacedRoom& Room : PlacedRooms)
	{
		const FTransform RoomWorld = Room.Transform * GeneratorTransform;
		const FDungeonNode& Node = Graph.Nodes[Room.NodeId];

		for (int32 SocketIndex = 0; SocketIndex < Room.UsedSockets.Num(); ++SocketIndex)
		{
			const FDoorSocket& Socket = Room.Module->Sockets[SocketIndex];
			if (!Room.UsedSockets[SocketIndex])
			{
				SpawnAtSocket(SocketCapClass, RoomWorld, Socket);
			}
			else if (SocketIndex == Room.ParentSocket && Node.LockId != INDEX_NONE)
			{
				if (AActor* Door = SpawnAtSocket(LockedDoorClass, RoomWorld, Socket))
				{
					Door->Tags.Add(FName(*FString::Printf(TEXT("Lock_%d"), Node.LockId)));
				}
			}
		}
	}
}

void ADungeonGenerator::Clear()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PopulationTimer);
	}
	PopulationPlan.Reset();

	for (ULevelStreamingDynamic* Level : LoadedLevels)
	{
		if (Level)
		{
			Level->SetIsRequestingUnloadAndRemoval(true);
		}
	}
	LoadedLevels.Reset();

	for (AActor* Actor : SpawnedActors)
	{
		if (IsValid(Actor))
		{
			Actor->Destroy();
		}
	}
	SpawnedActors.Reset();
	PlacedRooms.Reset();
}

bool ADungeonGenerator::AreRoomsLoaded() const
{
	if (PlacedRooms.IsEmpty())
	{
		return false;
	}
	for (const ULevelStreamingDynamic* Level : LoadedLevels)
	{
		if (Level && !Level->IsLevelVisible())
		{
			return false;
		}
	}
	return true;
}

FTransform ADungeonGenerator::GetEntranceSpawnTransform() const
{
	if (PlacedRooms.IsEmpty())
	{
		return GetActorTransform();
	}
	const FTransform EntranceWorld = PlacedRooms[0].Transform * GetActorTransform();
	return FTransform(EntranceWorld.Rotator(), EntranceWorld.TransformPosition(EntranceSpawnOffset));
}

TArray<URoomModule*> ADungeonGenerator::GatherModules() const
{
	// Styles de salle : un module d'un autre style que ceux du thème est écarté,
	// un module sans style (couloir générique...) reste utilisable partout.
	const FGameplayTag StyleRoot = FGameplayTag::RequestGameplayTag(TEXT("Room.Style"), false);
	const bool bFilterStyles = Theme && !Theme->AllowedRoomStyles.IsEmpty() && StyleRoot.IsValid();

	TArray<URoomModule*> Modules;
	for (URoomModule* Module : ModuleLibrary)
	{
		if (!Module || Module->Sockets.IsEmpty())
		{
			continue;
		}
		if (bFilterStyles)
		{
			const FGameplayTagContainer Styles = Module->Tags.Filter(FGameplayTagContainer(StyleRoot));
			if (!Styles.IsEmpty() && !Styles.HasAny(Theme->AllowedRoomStyles))
			{
				continue;
			}
		}
		Modules.Add(Module);
	}
	return Modules;
}

FTransform ADungeonGenerator::GetSpawnPoint(const URoomModule& Module, int32 Index, FRandomStream& Stream) const
{
	if (Module.SpawnPoints.Num() > 0)
	{
		const FTransform& Point = Module.SpawnPoints[Index % Module.SpawnPoints.Num()];
		const int32 Ring = Index / Module.SpawnPoints.Num();
		if (Ring == 0)
		{
			return Point;
		}
		// Plus de créatures que de points : on les serre autour.
		const float Angle = Stream.FRandRange(0.f, 2.f * PI);
		const FVector Offset(FMath::Cos(Angle) * 80.f * Ring, FMath::Sin(Angle) * 80.f * Ring, 0.f);
		return FTransform(Point.GetRotation(), Point.GetLocation() + Offset);
	}
	// Pas de points : autour du centre, au sol, sans approcher des murs.
	const FVector Center = Module.Bounds.GetCenter();
	const FVector Extent = Module.Bounds.GetExtent() * 0.5f;
	const FVector Location(
		Center.X + Stream.FRandRange(-Extent.X, Extent.X),
		Center.Y + Stream.FRandRange(-Extent.Y, Extent.Y),
		Module.Bounds.Min.Z + 100.f);
	return FTransform(FRotator(0.f, Stream.FRandRange(0.f, 360.f), 0.f), Location);
}

void ADungeonGenerator::BuildPopulationPlan()
{
	PopulationPlan.Reset();
	const UGameInstance* GameInstance = GetGameInstance();
	const UBestiarySubsystem* Bestiary = GameInstance ? GameInstance->GetSubsystem<UBestiarySubsystem>() : nullptr;
	if (!Theme || !Bestiary || PlacedRooms.IsEmpty())
	{
		return;
	}

	// Streams propres au peuplement, un jeu par salle : changer le bestiaire ne change pas le plan des salles.
	// Le niveau est recalculé à chaque visite et modifie les tirages de créatures. Les décisions « cette
	// salle est-elle occupée ? » ont donc leur propre stream, tiré avant toute créature : elles restent
	// identiques d'une visite à l'autre, quel que soit le niveau du joueur.

	int32 MaxDepth = 1;
	for (const FDungeonNode& Node : Graph.Nodes)
	{
		MaxDepth = FMath::Max(MaxDepth, Node.Depth);
	}

	int32 CountBySource[5] = { 0, 0, 0, 0, 0 };
	for (int32 RoomIndex = 0; RoomIndex < PlacedRooms.Num(); ++RoomIndex)
	{
		const FPlacedRoom& Room = PlacedRooms[RoomIndex];
		const FDungeonNode& Node = Graph.Nodes[Room.NodeId];
		FRandomStream RoomStream = FRPGSeed::MakeStream(Seed, FIntPoint(RoomIndex, 0), SaltPopulation);
		FRandomStream Stream = FRPGSeed::MakeStream(Seed, FIntPoint(RoomIndex, 1), SaltPopulation);

		// Plus on s'enfonce, plus c'est dangereux.
		const float DepthFraction = static_cast<float>(Node.Depth) / MaxDepth;
		const int32 RoomLevel = FMath::Max(1, TargetLevel + Theme->LevelOffset + FMath::RoundToInt(DepthFraction * Theme->DepthLevelBonus));

		TArray<TPair<ECreatureRank, int32>> Groups;
		switch (Node.Role)
		{
		case EDungeonNodeRole::Entrance:
			break;
		case EDungeonNodeRole::Corridor:
			if (RoomStream.FRand() < Population.CorridorGroupChance)
			{
				Groups.Emplace(ECreatureRank::Minion, RoomLevel);
			}
			break;
		case EDungeonNodeRole::DeadEnd:
			if (RoomStream.FRand() < Population.DeadEndGroupChance)
			{
				Groups.Emplace(ECreatureRank::Minion, RoomLevel);
			}
			break;
		case EDungeonNodeRole::Treasure:
			if (Population.bEliteGuardsTreasure)
			{
				Groups.Emplace(ECreatureRank::Elite, RoomLevel);
			}
			Groups.Emplace(ECreatureRank::Minion, RoomLevel);
			break;
		case EDungeonNodeRole::Objective:
			if (Population.bBossInObjective)
			{
				Groups.Emplace(ECreatureRank::Boss, RoomLevel + Theme->BossLevelBonus);
			}
			for (int32 I = 0; I < Population.ObjectiveGuardGroups; ++I)
			{
				Groups.Emplace(ECreatureRank::Minion, RoomLevel);
			}
			break;
		default: // Room, Key
		{
			// Tiré même à 0 % : le reste du stream de la salle ne dépend pas de la difficulté.
			const bool bElite = RoomStream.FRand() < Population.RoomEliteChance;
			if (bElite)
			{
				Groups.Emplace(ECreatureRank::Elite, RoomLevel);
			}
			for (int32 I = 0; I < Population.GroupsPerRoom; ++I)
			{
				Groups.Emplace(ECreatureRank::Minion, RoomLevel);
			}
			break;
		}
		}

		int32 SpawnIndex = 0;
		for (const TPair<ECreatureRank, int32>& Group : Groups)
		{
			const FCreaturePick Pick = Bestiary->PickCreature(Theme, Group.Value, Group.Key, Stream);
			if (!Pick.Creature)
			{
				continue;
			}
			int32 Count = 1;
			if (Pick.Creature->Rank == ECreatureRank::Minion)
			{
				const FIntPoint Size = Pick.Creature->GroupSize;
				const int32 Base = Stream.RandRange(FMath::Max(1, Size.X), FMath::Max(Size.X, Size.Y));
				Count = FMath::Max(1, FMath::RoundToInt(Base * Theme->Density));
			}
			for (int32 I = 0; I < Count && SpawnIndex < Population.MaxCreaturesPerRoom; ++I, ++SpawnIndex)
			{
				FCreatureSpawn& Spawn = PopulationPlan.AddDefaulted_GetRef();
				Spawn.Creature = Pick.Creature;
				Spawn.Source = Pick.Source;
				Spawn.RoomIndex = RoomIndex;
				Spawn.Transform = GetSpawnPoint(*Room.Module, SpawnIndex, Stream) * Room.Transform;
				Spawn.StableId = FRPGSeed::MakeStableId(Seed, FIntPoint(RoomIndex, 0), SaltCreatureIds, static_cast<uint32>(SpawnIndex));
				++CountBySource[static_cast<int32>(Pick.Source)];
			}
		}
	}

	UE_LOG(LogDungeonGen, Log, TEXT("Peuplement (%s, niveau %d) : %d créatures — thème %d, autre famille du thème %d, remplissage %d, hors niveau %d."),
		*Theme->GetName(), TargetLevel, PopulationPlan.Num(),
		CountBySource[static_cast<int32>(ECreaturePickSource::Theme)],
		CountBySource[static_cast<int32>(ECreaturePickSource::ThemeFallback)],
		CountBySource[static_cast<int32>(ECreaturePickSource::Filler)],
		CountBySource[static_cast<int32>(ECreaturePickSource::ThemeOffLevel)]);
}

void ADungeonGenerator::TrySpawnPopulation()
{
	UWorld* World = GetWorld();
	if (PopulationPlan.IsEmpty() || !World)
	{
		return;
	}
	// Les salles se chargent en asynchrone : attendre leurs sols avant de poser les créatures.
	if (!AreRoomsLoaded())
	{
		if (!World->GetTimerManager().IsTimerActive(PopulationTimer))
		{
			World->GetTimerManager().SetTimer(PopulationTimer, this, &ADungeonGenerator::TrySpawnPopulation, 0.25f, true);
		}
		return;
	}
	World->GetTimerManager().ClearTimer(PopulationTimer);
	SpawnPopulation();
}

void ADungeonGenerator::SpawnPopulation()
{
	const FTransform GeneratorTransform = GetActorTransform();
	for (const FCreatureSpawn& Spawn : PopulationPlan)
	{
		UClass* PawnClass = Spawn.Creature ? Spawn.Creature->PawnClass.LoadSynchronous() : nullptr;
		if (!PawnClass)
		{
			continue;
		}
		const FTransform WorldTransform = Spawn.Transform * GeneratorTransform;

		FActorSpawnParameters Params;
		Params.Owner = this;
		Params.bDeferConstruction = true;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		APawn* Pawn = GetWorld()->SpawnActor<APawn>(PawnClass, WorldTransform, Params);
		if (!Pawn)
		{
			continue;
		}
		Pawn->Tags.Add(FName(*Spawn.StableId.ToString(EGuidFormats::Digits)));
		Pawn->FinishSpawning(WorldTransform);
		if (!IsValid(Pawn))
		{
			continue; // déjà tuée lors d'une visite précédente (UPersistentIdComponent)
		}
		if (!Pawn->GetController())
		{
			Pawn->SpawnDefaultController();
		}
		SpawnedActors.Add(Pawn);
		OnCreatureSpawned(Pawn, Spawn.Creature, Graph.Nodes[PlacedRooms[Spawn.RoomIndex].NodeId]);
	}
}
