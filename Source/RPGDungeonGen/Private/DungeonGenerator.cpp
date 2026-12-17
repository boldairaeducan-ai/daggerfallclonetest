#include "DungeonGenerator.h"

#include "Components/SceneComponent.h"
#include "CreatureDefinition.h"
#include "DungeonKit.h"
#include "DungeonTags.h"
#include "DungeonTheme.h"
#include "Engine/GameInstance.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "AI/Navigation/NavLinkDefinition.h"
#include "Navigation/NavLinkProxy.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "RoomModule.h"
#include "RPGSeed.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(DungeonGenerator)

DEFINE_LOG_CATEGORY_STATIC(LogDungeonGen, Log, All);

namespace
{
	constexpr uint32 SaltPopulation = 0x504F504C; // "POPL"
	constexpr uint32 SaltCreatureIds = 0x43525452; // "CRTR"

	template <typename T>
	void ShuffleWith(TArray<T>& Array, FRandomStream& Stream)
	{
		for (int32 Index = Array.Num() - 1; Index > 0; --Index)
		{
			Array.Swap(Index, Stream.RandRange(0, Index));
		}
	}

	bool AnyModule(const TArray<URoomModule*>& Modules, TFunctionRef<bool(const URoomModule&)> Predicate)
	{
		for (const URoomModule* Module : Modules)
		{
			if (Predicate(*Module))
			{
				return true;
			}
		}
		return false;
	}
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

// =============================================================================
// Génération
// =============================================================================

FDungeonGenParams ADungeonGenerator::MakeWorkingParams(const TArray<URoomModule*>& Modules) const
{
	FDungeonGenParams Working = Params;
	Working.CorridorRatio = Kit->CorridorRatio;
	Working.MaxBranchLength = Kit->MaxBranchLength;

	// Ce que le kit ne sait pas faire, le graphe ne le demande pas.
	Working.bHasTreasureRooms = AnyModule(Modules, [](const URoomModule& M) { return M.Tags.HasTagExact(DungeonTags::Function_Treasure); });
	Working.bHasKeyRooms = AnyModule(Modules, [](const URoomModule& M) { return M.Tags.HasTagExact(DungeonTags::Function_Key); });
	const bool bHasStairs = AnyModule(Modules, [](const URoomModule& M) { return M.Tags.HasTagExact(DungeonTags::Kind_Stairs); });
	Working.StairsChance = bHasStairs ? Kit->StairsChance : 0.f;

	// Liaisons verticales : il faut des trappes au sol et au plafond utilisables ; une chute sur le
	// chemin principal demande en plus un escalier pour la boucle de retour.
	const bool bHasDown = AnyModule(Modules, [](const URoomModule& M) { return M.CountUsableVerticalSockets(EDungeonSocketDirection::Down) > 0; });
	const bool bHasUp = AnyModule(Modules, [](const URoomModule& M) { return M.CountUsableVerticalSockets(EDungeonSocketDirection::Up) > 0; });
	Working.DropChance = (bHasDown && bHasUp && bHasStairs) ? Kit->DropChance : 0.f;
	Working.ClimbBranchChance = (bHasDown && bHasUp) ? Kit->ClimbBranchChance : 0.f;
	if ((Kit->DropChance > 0.f && Working.DropChance == 0.f) || (Kit->ClimbBranchChance > 0.f && Working.ClimbBranchChance == 0.f))
	{
		UE_LOG(LogDungeonGen, Warning, TEXT("Kit %s : chutes ou branches à escalader demandées, mais il manque des pièces avec trappe au sol, au plafond (à un étage du sol) ou un escalier."),
			*Kit->GetName());
	}

	// Salle d'objectif propre à la quête (Room.Objective.Prison...) ; à défaut, une salle d'objectif générique.
	FGameplayTagContainer ObjectiveRequired(DungeonTags::Function_Objective);
	ObjectiveRequired.AppendTags(Working.ObjectiveTags);
	const bool bHasSpecific = AnyModule(Modules, [&ObjectiveRequired](const URoomModule& M) { return M.Tags.HasAllExact(ObjectiveRequired); });
	if (!bHasSpecific && !Working.ObjectiveTags.IsEmpty())
	{
		UE_LOG(LogDungeonGen, Warning, TEXT("Kit %s : aucune salle d'objectif %s, salle d'objectif générique utilisée."),
			*Kit->GetName(), *Working.ObjectiveTags.ToStringSimple());
		Working.ObjectiveTags.Reset();
	}
	return Working;
}

EDungeonObjectiveTarget ADungeonGenerator::ResolveObjectiveTarget(const FGameplayTagContainer& ObjectiveTags)
{
	if (ObjectiveTags.HasTagExact(DungeonTags::Objective_Lair))
	{
		return EDungeonObjectiveTarget::Enemy;
	}
	if (ObjectiveTags.HasTagExact(DungeonTags::Objective_Prison))
	{
		return EDungeonObjectiveTarget::Captive;
	}
	return EDungeonObjectiveTarget::Item;
}

bool ADungeonGenerator::Generate()
{
	Clear();

	if (!Kit)
	{
		UE_LOG(LogDungeonGen, Warning, TEXT("%s : pas de kit de donjon."), *GetName());
		OnDungeonGenerated.Broadcast(false);
		return false;
	}

	TArray<URoomModule*> Modules;
	Kit->GatherModules(Modules);
	TArray<URoomModule*> EntranceModules = Modules.FilterByPredicate([](const URoomModule* M)
	{
		return M->Tags.HasTagExact(DungeonTags::Function_Entrance) && M->HasEntrySocket();
	});
	if (Modules.IsEmpty() || EntranceModules.IsEmpty())
	{
		UE_LOG(LogDungeonGen, Warning, TEXT("Kit %s : %s."), *Kit->GetName(),
			Modules.IsEmpty() ? TEXT("aucune pièce") : TEXT("aucune pièce d'entrée (Room.Function.Entrance avec une ouverture Entry)"));
		OnDungeonGenerated.Broadcast(false);
		return false;
	}

	const FDungeonGenParams Working = MakeWorkingParams(Modules);
	ObjectiveTarget = ResolveObjectiveTarget(Working.ObjectiveTags);
	SafeRadius = Kit->SafeRadius;

	for (int32 Try = 0; Try < MaxSeedRetries; ++Try)
	{
		FRandomStream Stream = FRPGSeed::MakeStream(Seed, FIntPoint::ZeroValue, static_cast<uint32>(Try));
		FDungeonGraph TryGraph = FDungeonGraph::Build(Working, Stream);

		// Placement.
		FDungeonLayoutSolver Solver(TryGraph, Modules, Stream, Working.MaxPlacementAttempts);
		TArray<FPlacedRoom> Rooms;
		if (!Solver.Solve(Rooms, TryGraph.Links))
		{
			UE_LOG(LogDungeonGen, Log, TEXT("Donjon seed %d, essai %d : placement impossible (%d pièces)."), Seed, Try + 1, TryGraph.Nodes.Num());
			continue;
		}

		// Entrée sur un mur de couloir. Graph sert à PlaceEntrance : on l'affecte avant.
		Graph = TryGraph;
		FPlacedRoom Piece;
		FDungeonValidation::FEntrance TryEntrance;
		FString Error;
		if (!PlaceEntrance(Rooms, EntranceModules, Stream, Piece, TryEntrance, Error))
		{
			UE_LOG(LogDungeonGen, Log, TEXT("Donjon seed %d, essai %d : %s"), Seed, Try + 1, *Error);
			continue;
		}

		// Raccourcis cachés, une fois l'entrée connue (aucun ne doit piéger le joueur).
		const int32 Shortcuts = AddHiddenShortcuts(Rooms, Rooms[TryEntrance.HostRoomIndex].NodeId, Stream);

		// V1 + V2, aller et retour.
		if (!FDungeonValidation::ValidateLayout(Graph, Rooms, TryEntrance, Error))
		{
			UE_LOG(LogDungeonGen, Warning, TEXT("Donjon seed %d, essai %d : validation refusée : %s"), Seed, Try + 1, *Error);
			continue;
		}

		// Essai retenu.
		PlacedRooms = MoveTemp(Rooms);
		PlacedRooms[TryEntrance.HostRoomIndex].UsedSockets[TryEntrance.HostSocketIndex] = true;
		EntrancePiece = Piece;
		Entrance = TryEntrance;
		ObjectiveTransform = PickObjectiveTransform(PlacedRooms, Stream);
		DistanceFromEntrance = FDungeonValidation::ComputeDistances(Graph, PlacedRooms[Entrance.HostRoomIndex].NodeId);
		++GenerationCounter;

		SpawnRooms();
		SpawnSocketActors();
		BuildPopulationPlan();
		TrySpawnPopulation();
		ObjectiveWaitStart = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
		TryFinalizeObjective();

		const FDungeonValidation::FSolveResult Solve = FDungeonValidation::SolveFrom(Graph, PlacedRooms[Entrance.HostRoomIndex].NodeId, Graph.ObjectiveNode);
		int32 Vertical = 0;
		for (const FDungeonNode& Node : Graph.Nodes)
		{
			Vertical += Node.ParentLink != EDungeonParentLink::Side ? 1 : 0;
		}
		UE_LOG(LogDungeonGen, Log, TEXT("Donjon seed %d (kit %s) : %d pièces, entrée à %d pièces de l'objectif, %d serrure(s) en route, %d liaison(s) verticale(s), %d raccourci(s) caché(s) (essai %d)."),
			Seed, *Kit->GetName(), PlacedRooms.Num(), Solve.Distance, Solve.LocksOnPath, Vertical, Shortcuts, Try + 1);
		OnDungeonGenerated.Broadcast(true);
		return true;
	}

	UE_LOG(LogDungeonGen, Warning, TEXT("Donjon seed %d (kit %s) : aucun essai valide sur %d. Ajoutez des pièces variées (couloirs avec ouverture Entry, coudes, jonctions)."),
		Seed, *Kit->GetName(), MaxSeedRetries);
	Graph = FDungeonGraph();
	OnDungeonGenerated.Broadcast(false);
	return false;
}

bool ADungeonGenerator::PlaceEntrance(const TArray<FPlacedRoom>& Rooms, const TArray<URoomModule*>& EntranceModules, FRandomStream& Stream,
	FPlacedRoom& OutPiece, FDungeonValidation::FEntrance& OutEntrance, FString& OutError) const
{
	// Ouvertures Entry libres sur les pièces de passage, dans le groupe par lequel on les traverse.
	TArray<FIntPoint> Candidates;	// (pièce, ouverture)
	for (int32 RoomIndex = 0; RoomIndex < Rooms.Num(); ++RoomIndex)
	{
		const FPlacedRoom& Room = Rooms[RoomIndex];
		if (!Graph.Nodes[Room.NodeId].IsPassage())
		{
			continue;
		}
		for (int32 SocketIndex = 0; SocketIndex < Room.Module->Sockets.Num(); ++SocketIndex)
		{
			const FDoorSocket& Socket = Room.Module->Sockets[SocketIndex];
			if (Socket.IsEntry() && !Socket.IsVertical() && !Room.UsedSockets[SocketIndex] && Socket.ConnectivityGroup == Room.ActiveGroup)
			{
				Candidates.Emplace(RoomIndex, SocketIndex);
			}
		}
	}
	if (Candidates.IsEmpty())
	{
		OutError = TEXT("aucune ouverture Entry libre sur les couloirs.");
		return false;
	}
	ShuffleWith(Candidates, Stream);

	const int32 MinDistance = FMath::CeilToInt(Kit->MinEntranceDistance * Graph.MainPathNodes);
	int32 TooClose = 0;
	int32 Blocked = 0;

	for (const FIntPoint& Candidate : Candidates)
	{
		const FPlacedRoom& Host = Rooms[Candidate.X];
		const FDoorSocket& HostSocket = Host.Module->Sockets[Candidate.Y];

		// V1 depuis ce couloir, assez loin de l'objectif, et sans piège au retour.
		const FDungeonValidation::FSolveResult Solve = FDungeonValidation::SolveFrom(Graph, Host.NodeId, Graph.ObjectiveNode);
		int32 Trapped = INDEX_NONE;
		if (!Solve.bReachable || Solve.Distance < MinDistance || !FDungeonValidation::CheckReturn(Graph, Host.NodeId, Trapped))
		{
			++TooClose;
			continue;
		}

		// La pièce d'entrée doit tenir derrière le mur.
		TArray<URoomModule*> Pieces = EntranceModules;
		ShuffleWith(Pieces, Stream);
		for (URoomModule* Module : Pieces)
		{
			for (int32 OwnIndex = 0; OwnIndex < Module->Sockets.Num(); ++OwnIndex)
			{
				const FDoorSocket& Own = Module->Sockets[OwnIndex];
				if (!Own.IsEntry() || Own.IsVertical())
				{
					continue;
				}
				const FTransform Transform = FDungeonLayoutSolver::ComputeAttachTransform(Host.Transform, HostSocket, Own);
				const FBox Box = FDungeonLayoutSolver::ComputeCollisionBounds(*Module, Transform);
				if (FDungeonLayoutSolver::Overlaps(Rooms, Box))
				{
					continue;
				}

				OutPiece = FPlacedRoom();
				OutPiece.NodeId = INDEX_NONE;
				OutPiece.Module = Module;
				OutPiece.Transform = Transform;
				OutPiece.ParentSocket = OwnIndex;
				OutPiece.ParentRoomSocket = Candidate.Y;
				OutPiece.ActiveGroup = Own.ConnectivityGroup;
				OutPiece.CollisionBounds = Box;
				OutPiece.UsedSockets.Init(false, Module->Sockets.Num());
				OutPiece.UsedSockets[OwnIndex] = true;

				OutEntrance.HostRoomIndex = Candidate.X;
				OutEntrance.HostSocketIndex = Candidate.Y;
				return true;
			}
		}
		++Blocked;
	}

	OutError = FString::Printf(TEXT("entrée impossible : %d emplacement(s) trop près de l'objectif, sans chemin ou sans retour, %d sans place pour la pièce d'entrée (distance minimale %d)."),
		TooClose, Blocked, MinDistance);
	return false;
}

int32 ADungeonGenerator::AddHiddenShortcuts(TArray<FPlacedRoom>& Rooms, int32 EntranceNode, FRandomStream& Stream)
{
	if (Kit->MaxHiddenShortcuts <= 0)
	{
		return 0;
	}

	TMap<int32, int32> NodeToRoom;
	for (int32 Index = 0; Index < Rooms.Num(); ++Index)
	{
		NodeToRoom.Add(Rooms[Index].NodeId, Index);
	}

	TArray<FDungeonLink> Candidates = FDungeonLayoutSolver::FindShortcutCandidates(Graph, Rooms);
	ShuffleWith(Candidates, Stream);

	int32 Added = 0;
	for (const FDungeonLink& Link : Candidates)
	{
		if (Added >= Kit->MaxHiddenShortcuts)
		{
			break;
		}
		FPlacedRoom& RoomA = Rooms[NodeToRoom.FindChecked(Link.A)];
		FPlacedRoom& RoomB = Rooms[NodeToRoom.FindChecked(Link.B)];
		if (RoomA.UsedSockets[Link.SocketA] || RoomB.UsedSockets[Link.SocketB])
		{
			continue;	// pris par un raccourci précédent
		}

		// Il doit faire gagner du chemin...
		const TArray<int32> Distances = FDungeonValidation::ComputeDistances(Graph, Link.A);
		if (Distances[Link.B] != INDEX_NONE && Distances[Link.B] < Kit->MinShortcutGain)
		{
			continue;
		}
		// ... sans contourner de serrure : mêmes serrures depuis la racine des deux côtés...
		if (Graph.GetLocksFromRoot(Link.A) != Graph.GetLocksFromRoot(Link.B))
		{
			continue;
		}
		// ... ni piéger le joueur (une trappe cachée se descend toujours).
		Graph.Links.Add(Link);
		int32 Trapped = INDEX_NONE;
		if (!FDungeonValidation::CheckReturn(Graph, EntranceNode, Trapped))
		{
			Graph.Links.Pop();
			continue;
		}
		RoomA.UsedSockets[Link.SocketA] = true;
		RoomB.UsedSockets[Link.SocketB] = true;
		++Added;
	}
	return Added;
}

FTransform ADungeonGenerator::PickObjectiveTransform(const TArray<FPlacedRoom>& Rooms, FRandomStream& Stream) const
{
	const FPlacedRoom* Room = Rooms.FindByPredicate([this](const FPlacedRoom& R) { return R.NodeId == Graph.ObjectiveNode; });
	if (!Room)
	{
		return FTransform::Identity;
	}

	// Un emplacement du bon type ; sinon n'importe lequel ; sinon le centre de la salle.
	TArray<const FDungeonObjectiveSlot*> Slots;
	for (const FDungeonObjectiveSlot& Slot : Room->Module->ObjectiveSlots)
	{
		if (Slot.Target == ObjectiveTarget)
		{
			Slots.Add(&Slot);
		}
	}
	if (Slots.IsEmpty())
	{
		for (const FDungeonObjectiveSlot& Slot : Room->Module->ObjectiveSlots)
		{
			Slots.Add(&Slot);
		}
	}
	if (Slots.IsEmpty())
	{
		UE_LOG(LogDungeonGen, Warning, TEXT("%s : salle d'objectif sans emplacement, cible posée au centre."), *Room->Module->GetName());
		const FVector Center = Room->Module->Bounds.GetCenter();
		return FTransform(FVector(Center.X, Center.Y, Room->Module->Bounds.Min.Z + 100.0)) * Room->Transform;
	}
	return Slots[Stream.RandRange(0, Slots.Num() - 1)]->Transform * Room->Transform;
}

// =============================================================================
// Apparition
// =============================================================================

void ADungeonGenerator::SpawnLevelInstance(const FPlacedRoom& Room, int32 Index, const FTransform& WorldTransform)
{
	if (Room.Module->Level.IsNull())
	{
		return;
	}
	bool bSuccess = false;
	const FString InstanceName = FString::Printf(TEXT("%s_G%d_R%d"), *GetName(), GenerationCounter, Index);
	ULevelStreamingDynamic* Level = ULevelStreamingDynamic::LoadLevelInstanceBySoftObjectPtr(
		this, Room.Module->Level, WorldTransform.GetLocation(), WorldTransform.Rotator(), bSuccess, InstanceName);
	if (bSuccess && Level)
	{
		LoadedLevels.Add(Level);
	}
}

void ADungeonGenerator::SpawnRooms()
{
	const FTransform GeneratorTransform = GetActorTransform();

	for (int32 Index = 0; Index < PlacedRooms.Num(); ++Index)
	{
		const FPlacedRoom& Room = PlacedRooms[Index];
		const FTransform WorldTransform = Room.Transform * GeneratorTransform;
		SpawnLevelInstance(Room, Index, WorldTransform);
		OnRoomPlaced(Graph.Nodes[Room.NodeId], WorldTransform, Room.Module);
	}

	if (EntrancePiece.Module)
	{
		const FTransform WorldTransform = EntrancePiece.Transform * GeneratorTransform;
		SpawnLevelInstance(EntrancePiece, PlacedRooms.Num(), WorldTransform);
		OnEntrancePlaced(WorldTransform, EntrancePiece.Module);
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

void ADungeonGenerator::SpawnSocketActorsForRoom(const FPlacedRoom& Room, int32 LockId)
{
	const FTransform RoomWorld = Room.Transform * GetActorTransform();
	for (int32 SocketIndex = 0; SocketIndex < Room.UsedSockets.Num(); ++SocketIndex)
	{
		const FDoorSocket& Socket = Room.Module->Sockets[SocketIndex];
		if (!Room.UsedSockets[SocketIndex])
		{
			// Aucun trou ne donne sur le vide : un mur sur chaque ouverture libre, une dalle sur
			// chaque trappe ou puits qui ne mène nulle part.
			const TSubclassOf<AActor> CapClass = Socket.IsVertical() ? Kit->GetVerticalCapClass()
				: Socket.IsEntry() ? Kit->GetEntryCapClass() : Kit->GetSocketCapClass();
			SpawnAtSocket(CapClass, RoomWorld, Socket);
		}
		else if (SocketIndex == Room.ParentSocket && LockId != INDEX_NONE)
		{
			if (AActor* Door = SpawnAtSocket(Kit->GetLockedDoorClass(), RoomWorld, Socket))
			{
				Door->Tags.Add(FName(*FString::Printf(TEXT("Lock_%d"), LockId)));
			}
		}
	}
}

void ADungeonGenerator::SpawnSocketActors()
{
	for (const FPlacedRoom& Room : PlacedRooms)
	{
		SpawnSocketActorsForRoom(Room, Graph.Nodes[Room.NodeId].LockId);
	}
	if (EntrancePiece.Module)
	{
		SpawnSocketActorsForRoom(EntrancePiece, INDEX_NONE);
	}
	SpawnLinkActors();
}

void ADungeonGenerator::SpawnLinkActors()
{
	TMap<int32, int32> NodeToRoom;
	for (int32 Index = 0; Index < PlacedRooms.Num(); ++Index)
	{
		NodeToRoom.Add(PlacedRooms[Index].NodeId, Index);
	}

	// Liaisons verticales de l'arbre.
	for (const FPlacedRoom& Room : PlacedRooms)
	{
		const FDungeonNode& Node = Graph.Nodes[Room.NodeId];
		if (Node.ParentLink == EDungeonParentLink::Side || Node.Parent == INDEX_NONE)
		{
			continue;
		}
		const FPlacedRoom& Parent = PlacedRooms[NodeToRoom.FindChecked(Node.Parent)];
		if (Node.ParentLink == EDungeonParentLink::Below)
		{
			SpawnVerticalLink(Parent, Room.ParentRoomSocket, Room, Room.ParentSocket, false);
		}
		else
		{
			SpawnVerticalLink(Room, Room.ParentSocket, Parent, Room.ParentRoomSocket, false);
		}
	}

	// Boucles de retour (ouvertures déjà libres, rien à poser) et raccourcis cachés.
	for (const FDungeonLink& Link : Graph.Links)
	{
		const FPlacedRoom& A = PlacedRooms[NodeToRoom.FindChecked(Link.A)];
		const FPlacedRoom& B = PlacedRooms[NodeToRoom.FindChecked(Link.B)];
		if (Link.bVertical)
		{
			SpawnVerticalLink(A, Link.SocketA, B, Link.SocketB, Link.bHidden);
		}
		else if (Link.bHidden)
		{
			if (AActor* Secret = SpawnAtSocket(Kit->GetHiddenPassageClass(), A.Transform * GetActorTransform(), A.Module->Sockets[Link.SocketA]))
			{
				Secret->Tags.Add(TEXT("Hidden"));
			}
		}
	}
}

void ADungeonGenerator::SpawnVerticalLink(const FPlacedRoom& Upper, int32 UpperSocket, const FPlacedRoom& Lower, int32 LowerSocket, bool bHidden)
{
	const FTransform UpperWorld = Upper.Transform * GetActorTransform();
	const FTransform LowerWorld = Lower.Transform * GetActorTransform();
	const FDoorSocket& Hole = Upper.Module->Sockets[UpperSocket];
	const FDoorSocket& Below = Lower.Module->Sockets[LowerSocket];

	// La trappe : son acteur gère la chute et l'escalade (UDungeonKit::VerticalPassageClass).
	if (AActor* Passage = SpawnAtSocket(Kit->GetVerticalPassageClass(), UpperWorld, Hole))
	{
		Passage->Tags.Add(TEXT("DungeonDrop"));
		if (bHidden)
		{
			Passage->Tags.Add(TEXT("Hidden"));
		}
	}

	// Lien de navigation à sens unique : du bord du trou (vers le centre de la pièce du dessus)
	// jusqu'au sol sous le trou. Sert à V4 et aux créatures ; la montée n'est pas navigable.
	FVector Toward = Upper.Module->Bounds.GetCenter() - Hole.Location;
	Toward.Z = 0.0;
	Toward = Toward.SizeSquared() > 1.0 ? Toward.GetSafeNormal() : FVector::XAxisVector;
	const double Margin = Hole.Type == TEXT("Shaft") ? DungeonGrid::CellSize * 0.5 + 60.0 : 160.0;
	const FVector Top = UpperWorld.TransformPosition(Hole.Location + Toward * Margin + FVector(0.0, 0.0, 50.0));
	const FVector Bottom = LowerWorld.TransformPosition(FVector(Below.Location.X, Below.Location.Y, 50.0));

	UWorld* World = GetWorld();
	const FTransform LinkTransform(Top);
	ANavLinkProxy* Proxy = World ? World->SpawnActorDeferred<ANavLinkProxy>(ANavLinkProxy::StaticClass(), LinkTransform, this, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn) : nullptr;
	if (!Proxy)
	{
		return;
	}
	FNavigationLink Link;
	Link.Left = FVector::ZeroVector;
	Link.Right = Bottom - Top;
	Link.Direction = ENavLinkDirection::LeftToRight;
	Link.SnapRadius = 60.f;
	Proxy->PointLinks.Reset();
	Proxy->PointLinks.Add(Link);
	Proxy->FinishSpawning(LinkTransform);
	SpawnedActors.Add(Proxy);
}

void ADungeonGenerator::Clear()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PopulationTimer);
		World->GetTimerManager().ClearTimer(ObjectiveTimer);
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
	EntrancePiece = FPlacedRoom();
	Entrance = FDungeonValidation::FEntrance();
	DistanceFromEntrance.Reset();
	bObjectiveReady = false;
	bPopulationSpawned = false;
	ObjectiveCreature.Reset();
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

FTransform ADungeonGenerator::GetEntranceTransform() const
{
	return EntrancePiece.Module ? EntrancePiece.Transform * GetActorTransform() : GetActorTransform();
}

FTransform ADungeonGenerator::GetEntranceSpawnTransform() const
{
	const FTransform EntranceWorld = GetEntranceTransform();
	if (EntrancePiece.Module && EntrancePiece.Module->SpawnPoints.Num() > 0)
	{
		return EntrancePiece.Module->SpawnPoints[0] * EntranceWorld;
	}
	return FTransform(EntranceWorld.Rotator(), EntranceWorld.TransformPosition(EntranceSpawnOffset));
}

FTransform ADungeonGenerator::GetObjectiveTransform() const
{
	return ObjectiveTransform * GetActorTransform();
}

// =============================================================================
// V4 : chemin sur le NavMesh
// =============================================================================

void ADungeonGenerator::TryFinalizeObjective()
{
	UWorld* World = GetWorld();
	if (!World || PlacedRooms.IsEmpty() || bObjectiveReady)
	{
		return;
	}
	auto WaitAgain = [this, World]()
	{
		if (!World->GetTimerManager().IsTimerActive(ObjectiveTimer))
		{
			World->GetTimerManager().SetTimer(ObjectiveTimer, this, &ADungeonGenerator::TryFinalizeObjective, 0.25f, true);
		}
	};

	if (!AreRoomsLoaded())
	{
		WaitAgain();
		return;
	}

	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	if (NavSys && !NavSys->GetDefaultNavDataInstance())
	{
		NavSys = nullptr;	// pas de NavMesh dans ce niveau (aucun NavMeshBoundsVolume) : V4 impossible
	}
	const bool bTimedOut = World->GetTimeSeconds() - ObjectiveWaitStart > NavigationWaitSeconds;
	if (NavSys && NavSys->IsNavigationBuildInProgress() && !bTimedOut)
	{
		WaitAgain();
		return;
	}
	World->GetTimerManager().ClearTimer(ObjectiveTimer);

	// La cible doit exister quand la quête est prévenue (et suivre l'emplacement s'il est déplacé) :
	// les créatures d'abord.
	if (!bPopulationSpawned && !PopulationPlan.IsEmpty())
	{
		World->GetTimerManager().ClearTimer(PopulationTimer);
		SpawnPopulation();
	}

	const FVector Start = GetEntranceSpawnTransform().GetLocation();
	FTransform Goal = GetObjectiveTransform();

	if (!NavSys || bTimedOut)
	{
		UE_LOG(LogDungeonGen, Warning, TEXT("Donjon seed %d : NavMesh %s, chemin vers l'objectif non vérifié (V4)."),
			Seed, NavSys ? TEXT("toujours en construction") : TEXT("absent"));
	}
	else
	{
		// Les portes verrouillées ne découpent pas le NavMesh : on cherche un chemin portes ouvertes,
		// les clés sont garanties par V1.
		auto HasFullPath = [World](const FVector& From, const FVector& To)
		{
			const UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(World, From, To);
			return Path && Path->IsValid() && !Path->IsPartial();
		};

		if (!HasFullPath(Start, Goal.GetLocation()))
		{
			// Repli : le point du NavMesh le plus proche dans la salle d'objectif.
			const FPlacedRoom* Room = PlacedRooms.FindByPredicate([this](const FPlacedRoom& R) { return R.NodeId == Graph.ObjectiveNode; });
			const FVector Extent = Room ? Room->Module->Bounds.GetExtent() : FVector(400.0);
			FNavLocation Projected;
			if (NavSys->ProjectPointToNavigation(Goal.GetLocation(), Projected, Extent) && HasFullPath(Start, Projected.Location))
			{
				UE_LOG(LogDungeonGen, Warning, TEXT("Donjon seed %d : emplacement d'objectif hors d'atteinte sur le NavMesh, déplacé de %.0f cm (V4). Vérifiez la salle %s."),
					Seed, FVector::Dist(Goal.GetLocation(), Projected.Location), Room ? *Room->Module->GetName() : TEXT("?"));
				Goal.SetLocation(Projected.Location);
				ObjectiveTransform = Goal.GetRelativeTransform(GetActorTransform());
				if (APawn* Target = ObjectiveCreature.Get())
				{
					Target->SetActorLocation(Projected.Location + FVector(0.0, 0.0, 100.0), false, nullptr, ETeleportType::TeleportPhysics);
				}
			}
			else
			{
				FString Path;
				const FDungeonValidation::FSolveResult Solve = FDungeonValidation::SolveFrom(Graph, PlacedRooms[Entrance.HostRoomIndex].NodeId, Graph.ObjectiveNode);
				for (const FPlacedRoom& Placed : PlacedRooms)
				{
					Path += Placed.Module->GetName() + TEXT(" ");
				}
				UE_LOG(LogDungeonGen, Error, TEXT("Donjon seed %d : aucun chemin NavMesh de l'entrée à l'objectif (V4) ; V1 trouvait %d pièces. Pièces : %s"),
					Seed, Solve.Distance, *Path);
			}
		}
	}

	// Retour : de la cible à l'entrée (les chutes sont des liens à sens unique sur le NavMesh).
	if (NavSys && !bTimedOut)
	{
		const UNavigationPath* Back = UNavigationSystemV1::FindPathToLocationSynchronously(World, GetObjectiveTransform().GetLocation(), Start);
		if (!Back || !Back->IsValid() || Back->IsPartial())
		{
			UE_LOG(LogDungeonGen, Error, TEXT("Donjon seed %d : aucun chemin NavMesh de l'objectif vers l'entrée (V4, retour). Vérifiez les escaliers et les trappes."), Seed);
		}
	}

	bObjectiveReady = true;
	OnObjectiveReady.Broadcast(GetObjectiveTransform(), ObjectiveTarget);
}

// =============================================================================
// Peuplement
// =============================================================================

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

	// La profondeur se compte depuis l'entrée, qui n'est plus forcément la racine.
	int32 MaxDepth = 1;
	for (const int32 Distance : DistanceFromEntrance)
	{
		MaxDepth = FMath::Max(MaxDepth, Distance);
	}

	int32 CountBySource[5] = { 0, 0, 0, 0, 0 };
	for (int32 RoomIndex = 0; RoomIndex < PlacedRooms.Num(); ++RoomIndex)
	{
		const FPlacedRoom& Room = PlacedRooms[RoomIndex];
		const FDungeonNode& Node = Graph.Nodes[Room.NodeId];
		FRandomStream RoomStream = FRPGSeed::MakeStream(Seed, FIntPoint(RoomIndex, 0), SaltPopulation);
		FRandomStream Stream = FRPGSeed::MakeStream(Seed, FIntPoint(RoomIndex, 1), SaltPopulation);

		// Zone calme autour de l'entrée : aucune créature.
		const int32 Distance = DistanceFromEntrance.IsValidIndex(Node.Id) ? DistanceFromEntrance[Node.Id] : Node.Depth;
		if (Distance <= SafeRadius)
		{
			continue;
		}

		// Plus on s'enfonce, plus c'est dangereux.
		const float DepthFraction = static_cast<float>(Distance) / MaxDepth;
		const int32 RoomLevel = FMath::Max(1, TargetLevel + Theme->LevelOffset + FMath::RoundToInt(DepthFraction * Theme->DepthLevelBonus));

		TArray<TPair<ECreatureRank, int32>> Groups;
		switch (Node.Role)
		{
		case EDungeonNodeRole::Corridor:
		case EDungeonNodeRole::Stairs:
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
			// Objectif Enemy : la cible de quête tient lieu de boss (ajoutée plus bas).
			if (Population.bBossInObjective && ObjectiveTarget != EDungeonObjectiveTarget::Enemy)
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

		// Cible de quête : un boss du thème, sur l'emplacement d'objectif. Son identifiant stable vient
		// de la seed du donjon, propre à la quête : tuée, elle ne réapparaît pas.
		if (Node.Role == EDungeonNodeRole::Objective && ObjectiveTarget == EDungeonObjectiveTarget::Enemy)
		{
			const FCreaturePick Pick = Bestiary->PickCreature(Theme, RoomLevel + Theme->BossLevelBonus, ECreatureRank::Boss, Stream);
			if (Pick.Creature)
			{
				FCreatureSpawn& Spawn = PopulationPlan.AddDefaulted_GetRef();
				Spawn.Creature = Pick.Creature;
				Spawn.Source = Pick.Source;
				Spawn.RoomIndex = RoomIndex;
				Spawn.Transform = ObjectiveTransform;
				Spawn.StableId = FRPGSeed::MakeStableId(Seed, FIntPoint(RoomIndex, 0), SaltCreatureIds, static_cast<uint32>(SpawnIndex));
				Spawn.bObjectiveTarget = true;
				++CountBySource[static_cast<int32>(Pick.Source)];
				++SpawnIndex;
			}
			else
			{
				UE_LOG(LogDungeonGen, Warning, TEXT("Thème %s : aucun boss pour la cible de quête (niveau %d)."), *Theme->GetName(), RoomLevel);
			}
		}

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
	if (bPopulationSpawned)
	{
		return;
	}
	bPopulationSpawned = true;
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
		if (Spawn.bObjectiveTarget)
		{
			Pawn->Tags.Add(TEXT("DungeonObjective"));
		}
		Pawn->FinishSpawning(WorldTransform);
		if (!IsValid(Pawn))
		{
			continue; // déjà tuée lors d'une visite précédente (UPersistentIdComponent)
		}
		if (Spawn.bObjectiveTarget)
		{
			ObjectiveCreature = Pawn;
		}
		if (!Pawn->GetController())
		{
			Pawn->SpawnDefaultController();
		}
		SpawnedActors.Add(Pawn);
		OnCreatureSpawned(Pawn, Spawn.Creature, Graph.Nodes[PlacedRooms[Spawn.RoomIndex].NodeId]);
	}
}
