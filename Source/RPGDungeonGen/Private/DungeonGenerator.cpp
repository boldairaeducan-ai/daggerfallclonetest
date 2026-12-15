#include "DungeonGenerator.h"

#include "Components/SceneComponent.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Engine/World.h"
#include "RoomModule.h"
#include "RPGSeed.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(DungeonGenerator)

DEFINE_LOG_CATEGORY_STATIC(LogDungeonGen, Log, All);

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

	TArray<URoomModule*> Modules;
	for (URoomModule* Module : ModuleLibrary)
	{
		if (Module && Module->Sockets.Num() > 0)
		{
			Modules.Add(Module);
		}
	}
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
