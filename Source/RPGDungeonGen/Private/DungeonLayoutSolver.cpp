#include "DungeonLayoutSolver.h"

#include "DungeonTags.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(DungeonLayoutSolver)

FDungeonLayoutSolver::FDungeonLayoutSolver(const FDungeonGraph& InGraph, const TArray<URoomModule*>& InModules, FRandomStream& InStream, int32 InMaxAttempts)
	: Graph(InGraph)
	, Modules(InModules)
	, Stream(InStream)
	, AttemptsLeft(InMaxAttempts)
{
}

template <typename T>
void FDungeonLayoutSolver::Shuffle(TArray<T>& Array)
{
	for (int32 Index = Array.Num() - 1; Index > 0; --Index)
	{
		Array.Swap(Index, Stream.RandRange(0, Index));
	}
}

FTransform FDungeonLayoutSolver::ComputeAttachTransform(const FTransform& ParentTransform, const FDoorSocket& ParentSocket, const FDoorSocket& ChildSocket)
{
	// Le socket enfant doit coïncider avec celui du parent et regarder dans la direction opposée.
	const FVector ParentSocketWorld = ParentTransform.TransformPosition(ParentSocket.Location);
	const float ParentYawWorld = ParentTransform.Rotator().Yaw + ParentSocket.GetYaw();
	const float ChildYaw = FRotator::NormalizeAxis(ParentYawWorld + 180.f - ChildSocket.GetYaw());
	const FQuat ChildRotation = FRotator(0.f, ChildYaw, 0.f).Quaternion();
	const FVector ChildLocation = ParentSocketWorld - ChildRotation.RotateVector(ChildSocket.Location);
	return FTransform(ChildRotation, ChildLocation);
}

bool FDungeonLayoutSolver::Solve(TArray<FPlacedRoom>& OutRooms)
{
	if (Graph.Nodes.IsEmpty() || Modules.IsEmpty())
	{
		return false;
	}

	// Ordre en largeur : un noeud est toujours placé après son parent.
	Order.Reset();
	ChildCount.Init(0, Graph.Nodes.Num());
	for (const FDungeonNode& Node : Graph.Nodes)
	{
		if (Node.Parent != INDEX_NONE)
		{
			++ChildCount[Node.Parent];
		}
	}
	TArray<int32> Queue = { 0 };
	while (!Queue.IsEmpty())
	{
		const int32 NodeId = Queue[0];
		Queue.RemoveAt(0);
		Order.Add(NodeId);
		Queue.Append(Graph.GetChildren(NodeId));
	}

	Rooms.Reset();
	NodeToRoom.Reset();
	if (!PlaceRecursive(0))
	{
		return false;
	}
	OutRooms = Rooms;
	return true;
}

TArray<URoomModule*> FDungeonLayoutSolver::GetCandidates(const FDungeonNode& Node) const
{
	const int32 SocketsNeeded = ChildCount[Node.Id] + (Node.Parent != INDEX_NONE ? 1 : 0);

	TArray<TPair<float, URoomModule*>> Weighted;
	for (URoomModule* Module : Modules)
	{
		if (Module->Sockets.Num() < SocketsNeeded)
		{
			continue;
		}
		if (!Node.RequiredTags.IsEmpty())
		{
			if (!Module->Tags.HasAllExact(Node.RequiredTags))
			{
				continue;
			}
		}
		else if (Module->Tags.HasTagExact(DungeonTags::Room_Entrance))
		{
			// Les modules d'entrée sont réservés au noeud d'entrée.
			continue;
		}

		// Tirage pondéré sans remise (Efraimidis-Spirakis) : clé = U^(1/poids).
		const float Key = FMath::Pow(FMath::Max(Stream.FRand(), UE_KINDA_SMALL_NUMBER), 1.f / FMath::Max(Module->Weight, 0.01f));
		Weighted.Emplace(Key, Module);
	}
	Weighted.Sort([](const TPair<float, URoomModule*>& A, const TPair<float, URoomModule*>& B) { return A.Key > B.Key; });

	TArray<URoomModule*> Result;
	for (const TPair<float, URoomModule*>& Pair : Weighted)
	{
		Result.Add(Pair.Value);
	}
	return Result;
}

bool FDungeonLayoutSolver::Overlaps(const FBox& Box) const
{
	for (const FPlacedRoom& Room : Rooms)
	{
		if (Room.CollisionBounds.Intersect(Box))
		{
			return true;
		}
	}
	return false;
}

bool FDungeonLayoutSolver::TryPlace(int32 OrderIndex, int32 NodeId, URoomModule* Module, const FTransform& Transform,
	int32 ParentRoomIndex, int32 ParentSocketIndex, int32 OwnSocketIndex)
{
	const FBox Box = Module->Bounds.TransformBy(Transform).ExpandBy(-OverlapTolerance);
	if (Overlaps(Box))
	{
		return false;
	}

	FPlacedRoom& Room = Rooms.AddDefaulted_GetRef();
	Room.NodeId = NodeId;
	Room.Module = Module;
	Room.Transform = Transform;
	Room.ParentSocket = OwnSocketIndex;
	Room.CollisionBounds = Box;
	Room.UsedSockets.Init(false, Module->Sockets.Num());
	if (OwnSocketIndex != INDEX_NONE)
	{
		Room.UsedSockets[OwnSocketIndex] = true;
	}
	if (ParentRoomIndex != INDEX_NONE)
	{
		Rooms[ParentRoomIndex].UsedSockets[ParentSocketIndex] = true;
	}
	NodeToRoom.Add(NodeId, Rooms.Num() - 1);

	if (PlaceRecursive(OrderIndex + 1))
	{
		return true;
	}

	// Retour en arrière.
	NodeToRoom.Remove(NodeId);
	Rooms.Pop();
	if (ParentRoomIndex != INDEX_NONE)
	{
		Rooms[ParentRoomIndex].UsedSockets[ParentSocketIndex] = false;
	}
	return false;
}

bool FDungeonLayoutSolver::PlaceRecursive(int32 OrderIndex)
{
	if (OrderIndex >= Order.Num())
	{
		return true;
	}
	if (--AttemptsLeft < 0)
	{
		return false;
	}

	const FDungeonNode& Node = Graph.Nodes[Order[OrderIndex]];
	const TArray<URoomModule*> Candidates = GetCandidates(Node);

	// Entrée : placée à l'origine du générateur.
	if (Node.Parent == INDEX_NONE)
	{
		for (URoomModule* Module : Candidates)
		{
			if (TryPlace(OrderIndex, Node.Id, Module, FTransform::Identity, INDEX_NONE, INDEX_NONE, INDEX_NONE))
			{
				return true;
			}
		}
		return false;
	}

	const int32 ParentRoomIndex = NodeToRoom.FindChecked(Node.Parent);

	TArray<int32> FreeSockets;
	for (int32 SocketIndex = 0; SocketIndex < Rooms[ParentRoomIndex].UsedSockets.Num(); ++SocketIndex)
	{
		if (!Rooms[ParentRoomIndex].UsedSockets[SocketIndex])
		{
			FreeSockets.Add(SocketIndex);
		}
	}
	Shuffle(FreeSockets);

	for (const int32 ParentSocketIndex : FreeSockets)
	{
		// Copie : Rooms peut être réalloué pendant la récursion.
		const FDoorSocket ParentSocket = Rooms[ParentRoomIndex].Module->Sockets[ParentSocketIndex];
		const FTransform ParentTransform = Rooms[ParentRoomIndex].Transform;

		for (URoomModule* Module : Candidates)
		{
			TArray<int32> OwnSockets;
			for (int32 SocketIndex = 0; SocketIndex < Module->Sockets.Num(); ++SocketIndex)
			{
				if (Module->Sockets[SocketIndex].Type == ParentSocket.Type)
				{
					OwnSockets.Add(SocketIndex);
				}
			}
			Shuffle(OwnSockets);

			for (const int32 OwnSocketIndex : OwnSockets)
			{
				const FTransform Transform = ComputeAttachTransform(ParentTransform, ParentSocket, Module->Sockets[OwnSocketIndex]);
				if (TryPlace(OrderIndex, Node.Id, Module, Transform, ParentRoomIndex, ParentSocketIndex, OwnSocketIndex))
				{
					return true;
				}
				if (AttemptsLeft < 0)
				{
					return false;
				}
			}
		}
	}
	return false;
}
