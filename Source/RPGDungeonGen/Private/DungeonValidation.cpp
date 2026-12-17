#include "DungeonValidation.h"

#include "RoomModule.h"

namespace
{
	constexpr double SocketPositionTolerance = 1.0;	// cm
	constexpr double SocketYawTolerance = 1.0;		// degrés

	/** Le passage entre ce noeud et son parent est-il verrouillé ? */
	int32 GetLockOnEdge(const FDungeonGraph& Graph, int32 A, int32 B)
	{
		const int32 Child = Graph.Nodes[A].Parent == B ? A : B;
		return Graph.Nodes[Child].LockId;
	}
}

FDungeonValidation::FSolveResult FDungeonValidation::SolveFrom(const FDungeonGraph& Graph, int32 StartNode, int32 TargetNode)
{
	FSolveResult Result;
	if (!Graph.Nodes.IsValidIndex(StartNode) || !Graph.Nodes.IsValidIndex(TargetNode))
	{
		return Result;
	}

	// Point fixe : parcours en largeur, une serrure n'est franchie qu'avec sa clé ; on recommence
	// tant que de nouvelles clés sont ramassées.
	TSet<int32> Keys;
	TArray<bool> Reached;
	for (;;)
	{
		Reached.Init(false, Graph.Nodes.Num());
		TArray<int32> Queue = { StartNode };
		Reached[StartNode] = true;
		const int32 KeysBefore = Keys.Num();

		while (!Queue.IsEmpty())
		{
			const int32 Node = Queue.Pop(EAllowShrinking::No);
			if (Graph.Nodes[Node].KeyId != INDEX_NONE)
			{
				Keys.Add(Graph.Nodes[Node].KeyId);
			}
			for (const int32 Next : Graph.GetNeighbors(Node))
			{
				const int32 Lock = GetLockOnEdge(Graph, Node, Next);
				if (!Reached[Next] && (Lock == INDEX_NONE || Keys.Contains(Lock)))
				{
					Reached[Next] = true;
					Queue.Add(Next);
				}
			}
		}
		if (Reached[TargetNode] || Keys.Num() == KeysBefore)
		{
			break;
		}
	}

	Result.bReachable = Reached[TargetNode];

	// Chemin unique dans l'arbre : remonter de Target vers Start par les parents depuis Start.
	TArray<int32> Previous;
	Previous.Init(INDEX_NONE, Graph.Nodes.Num());
	TArray<int32> Queue = { StartNode };
	TArray<bool> Seen;
	Seen.Init(false, Graph.Nodes.Num());
	Seen[StartNode] = true;
	for (int32 Head = 0; Head < Queue.Num(); ++Head)
	{
		for (const int32 Next : Graph.GetNeighbors(Queue[Head]))
		{
			if (!Seen[Next])
			{
				Seen[Next] = true;
				Previous[Next] = Queue[Head];
				Queue.Add(Next);
			}
		}
	}
	for (int32 Node = TargetNode; Node != INDEX_NONE; Node = Previous[Node])
	{
		++Result.Distance;
		if (Previous[Node] != INDEX_NONE && GetLockOnEdge(Graph, Node, Previous[Node]) != INDEX_NONE)
		{
			++Result.LocksOnPath;
		}
	}
	return Result;
}

TArray<int32> FDungeonValidation::ComputeDistances(const FDungeonGraph& Graph, int32 StartNode)
{
	TArray<int32> Distances;
	Distances.Init(INDEX_NONE, Graph.Nodes.Num());
	if (!Graph.Nodes.IsValidIndex(StartNode))
	{
		return Distances;
	}
	TArray<int32> Queue = { StartNode };
	Distances[StartNode] = 0;
	for (int32 Head = 0; Head < Queue.Num(); ++Head)
	{
		for (const int32 Next : Graph.GetNeighbors(Queue[Head]))
		{
			if (Distances[Next] == INDEX_NONE)
			{
				Distances[Next] = Distances[Queue[Head]] + 1;
				Queue.Add(Next);
			}
		}
	}
	return Distances;
}

bool FDungeonValidation::ValidateLayout(const FDungeonGraph& Graph, const TArray<FPlacedRoom>& Rooms, const FEntrance& Entrance, FString& OutError)
{
	TMap<int32, int32> NodeToRoom;
	for (int32 Index = 0; Index < Rooms.Num(); ++Index)
	{
		NodeToRoom.Add(Rooms[Index].NodeId, Index);
	}
	if (NodeToRoom.Num() != Graph.Nodes.Num())
	{
		OutError = FString::Printf(TEXT("%d pièces posées pour %d noeuds."), NodeToRoom.Num(), Graph.Nodes.Num());
		return false;
	}

	// Pas de chevauchement (le placement le garantit déjà : contrôle de cohérence).
	for (int32 A = 0; A < Rooms.Num(); ++A)
	{
		for (int32 B = A + 1; B < Rooms.Num(); ++B)
		{
			if (Rooms[A].CollisionBounds.Intersect(Rooms[B].CollisionBounds))
			{
				OutError = FString::Printf(TEXT("Les pièces %s et %s se chevauchent."), *Rooms[A].Module->GetName(), *Rooms[B].Module->GetName());
				return false;
			}
		}
	}

	// Chaque liaison de l'arbre : deux ouvertures qui coïncident, opposées, même type, bon groupe.
	for (const FPlacedRoom& Child : Rooms)
	{
		const FDungeonNode& Node = Graph.Nodes[Child.NodeId];
		if (Node.Parent == INDEX_NONE)
		{
			continue;
		}
		const FPlacedRoom& Parent = Rooms[NodeToRoom.FindChecked(Node.Parent)];
		if (!Child.Module->Sockets.IsValidIndex(Child.ParentSocket) || !Parent.Module->Sockets.IsValidIndex(Child.ParentRoomSocket))
		{
			OutError = FString::Printf(TEXT("Pièce %s : liaison au parent inconnue."), *Child.Module->GetName());
			return false;
		}
		const FDoorSocket& ChildSocket = Child.Module->Sockets[Child.ParentSocket];
		const FDoorSocket& ParentSocket = Parent.Module->Sockets[Child.ParentRoomSocket];

		const FVector ChildPos = Child.Transform.TransformPosition(ChildSocket.Location);
		const FVector ParentPos = Parent.Transform.TransformPosition(ParentSocket.Location);
		const double ChildYaw = Child.Transform.Rotator().Yaw + ChildSocket.GetYaw();
		const double ParentYaw = Parent.Transform.Rotator().Yaw + ParentSocket.GetYaw();
		const double YawGap = FMath::Abs(FRotator::NormalizeAxis(ChildYaw - ParentYaw - 180.0));

		if (FVector::Dist(ChildPos, ParentPos) > SocketPositionTolerance || YawGap > SocketYawTolerance)
		{
			OutError = FString::Printf(TEXT("Ouvertures %s -> %s décalées (%.1f cm, %.1f°)."),
				*Parent.Module->GetName(), *Child.Module->GetName(), FVector::Dist(ChildPos, ParentPos), YawGap);
			return false;
		}
		if (ChildSocket.Type != ParentSocket.Type || !ChildSocket.IsSideConnection() || !ParentSocket.IsSideConnection())
		{
			OutError = FString::Printf(TEXT("Ouvertures %s -> %s de types différents ou réservées à l'entrée."), *Parent.Module->GetName(), *Child.Module->GetName());
			return false;
		}
		if (ParentSocket.ConnectivityGroup != Parent.ActiveGroup || ChildSocket.ConnectivityGroup != Child.ActiveGroup)
		{
			OutError = FString::Printf(TEXT("Liaison %s -> %s hors du groupe de connexion traversé."), *Parent.Module->GetName(), *Child.Module->GetName());
			return false;
		}
	}

	// L'entrée : une ouverture Entry libre, sur une pièce de passage, dans le groupe traversé.
	if (!Rooms.IsValidIndex(Entrance.HostRoomIndex))
	{
		OutError = TEXT("Pas d'entrée.");
		return false;
	}
	const FPlacedRoom& Host = Rooms[Entrance.HostRoomIndex];
	if (!Host.Module->Sockets.IsValidIndex(Entrance.HostSocketIndex))
	{
		OutError = TEXT("Ouverture d'entrée invalide.");
		return false;
	}
	const FDoorSocket& EntrySocket = Host.Module->Sockets[Entrance.HostSocketIndex];
	if (!EntrySocket.IsEntry() || EntrySocket.IsVertical() || EntrySocket.ConnectivityGroup != Host.ActiveGroup || !Graph.Nodes[Host.NodeId].IsPassage())
	{
		OutError = FString::Printf(TEXT("Entrée mal placée sur %s."), *Host.Module->GetName());
		return false;
	}

	// Enfin V1, depuis la pièce de l'entrée jusqu'à l'objectif.
	const FSolveResult Solve = SolveFrom(Graph, Host.NodeId, Graph.ObjectiveNode);
	if (!Solve.bReachable)
	{
		OutError = TEXT("Objectif inatteignable depuis l'entrée (une clé est derrière sa propre serrure).");
		return false;
	}
	return true;
}
