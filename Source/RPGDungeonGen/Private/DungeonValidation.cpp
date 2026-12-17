#include "DungeonValidation.h"

#include "RoomModule.h"

namespace
{
	constexpr double SocketPositionTolerance = 1.0;	// cm
	constexpr double SocketYawTolerance = 1.0;		// degrés

	bool CanTake(const FDungeonStep& Step, bool bCanClimb, const TSet<int32>& Keys)
	{
		return (!Step.bClimb || bCanClimb) && (Step.LockId == INDEX_NONE || Keys.Contains(Step.LockId));
	}

	/** Parcours en largeur jusqu'au point fixe : on recommence tant que de nouvelles clés sont ramassées. */
	TArray<bool> Explore(const FDungeonGraph& Graph, int32 StartNode, bool bCanClimb, TSet<int32>& InOutKeys)
	{
		TArray<bool> Reached;
		for (;;)
		{
			Reached.Init(false, Graph.Nodes.Num());
			TArray<int32> Queue = { StartNode };
			Reached[StartNode] = true;
			const int32 KeysBefore = InOutKeys.Num();

			while (!Queue.IsEmpty())
			{
				const int32 Node = Queue.Pop(EAllowShrinking::No);
				if (Graph.Nodes[Node].KeyId != INDEX_NONE)
				{
					InOutKeys.Add(Graph.Nodes[Node].KeyId);
				}
				for (const FDungeonStep& Step : Graph.GetSteps(Node))
				{
					if (!Reached[Step.To] && CanTake(Step, bCanClimb, InOutKeys))
					{
						Reached[Step.To] = true;
						Queue.Add(Step.To);
					}
				}
			}
			if (InOutKeys.Num() == KeysBefore)
			{
				return Reached;
			}
		}
	}

	FString DescribeNode(const FDungeonGraph& Graph, int32 NodeId)
	{
		const UEnum* Roles = StaticEnum<EDungeonNodeRole>();
		return FString::Printf(TEXT("noeud %d (%s)"), NodeId, Roles ? *Roles->GetNameStringByValue(static_cast<int64>(Graph.Nodes[NodeId].Role)) : TEXT("?"));
	}
}

FDungeonValidation::FSolveResult FDungeonValidation::SolveFrom(const FDungeonGraph& Graph, int32 StartNode, int32 TargetNode, bool bCanClimb, const TSet<int32>* InitialKeys)
{
	FSolveResult Result;
	if (!Graph.Nodes.IsValidIndex(StartNode) || !Graph.Nodes.IsValidIndex(TargetNode))
	{
		return Result;
	}

	if (InitialKeys)
	{
		Result.Keys = *InitialKeys;
	}
	Result.Reached = Explore(Graph, StartNode, bCanClimb, Result.Keys);
	Result.bReachable = Result.Reached[TargetNode];
	if (!Result.bReachable)
	{
		return Result;
	}

	// Plus court chemin avec toutes les clés ramassées, pour la distance et les serrures en route.
	TArray<int32> Previous;
	TArray<int32> PreviousLock;
	Previous.Init(INDEX_NONE, Graph.Nodes.Num());
	PreviousLock.Init(INDEX_NONE, Graph.Nodes.Num());
	TArray<bool> Seen;
	Seen.Init(false, Graph.Nodes.Num());
	Seen[StartNode] = true;
	TArray<int32> Queue = { StartNode };
	for (int32 Head = 0; Head < Queue.Num(); ++Head)
	{
		for (const FDungeonStep& Step : Graph.GetSteps(Queue[Head]))
		{
			if (!Seen[Step.To] && CanTake(Step, bCanClimb, Result.Keys))
			{
				Seen[Step.To] = true;
				Previous[Step.To] = Queue[Head];
				PreviousLock[Step.To] = Step.LockId;
				Queue.Add(Step.To);
			}
		}
	}
	for (int32 Node = TargetNode; Node != INDEX_NONE; Node = Previous[Node])
	{
		++Result.Distance;
		Result.LocksOnPath += PreviousLock[Node] != INDEX_NONE ? 1 : 0;
	}
	return Result;
}

bool FDungeonValidation::CheckReturn(const FDungeonGraph& Graph, int32 StartNode, int32& OutTrappedNode)
{
	OutTrappedNode = INDEX_NONE;
	if (!Graph.Nodes.IsValidIndex(StartNode))
	{
		return false;
	}

	// Aller : tout ce qu'on atteint sans grimper, et les clés qu'on y trouve.
	TSet<int32> Keys;
	const TArray<bool> Reached = Explore(Graph, StartNode, /*bCanClimb*/ false, Keys);

	// Retour : parcours à rebours depuis Start, sur les pas permis (sans grimper, avec ces clés).
	TArray<TArray<int32>> Incoming;
	Incoming.SetNum(Graph.Nodes.Num());
	for (int32 Node = 0; Node < Graph.Nodes.Num(); ++Node)
	{
		for (const FDungeonStep& Step : Graph.GetSteps(Node))
		{
			if (CanTake(Step, /*bCanClimb*/ false, Keys))
			{
				Incoming[Step.To].Add(Node);
			}
		}
	}
	TArray<bool> CanReturn;
	CanReturn.Init(false, Graph.Nodes.Num());
	CanReturn[StartNode] = true;
	TArray<int32> Queue = { StartNode };
	for (int32 Head = 0; Head < Queue.Num(); ++Head)
	{
		for (const int32 From : Incoming[Queue[Head]])
		{
			if (!CanReturn[From])
			{
				CanReturn[From] = true;
				Queue.Add(From);
			}
		}
	}

	for (int32 Node = 0; Node < Graph.Nodes.Num(); ++Node)
	{
		if (Reached[Node] && !CanReturn[Node])
		{
			OutTrappedNode = Node;
			return false;
		}
	}
	return true;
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

	// Chaque liaison de l'arbre : deux ouvertures qui se rejoignent, même type, bon groupe ; par un
	// mur, face à face ; verticale, le sol de la pièce du dessus sur le plafond de celle du dessous.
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

		const EDungeonSocketDirection Expected = Node.ParentLink == EDungeonParentLink::Below ? EDungeonSocketDirection::Down
			: Node.ParentLink == EDungeonParentLink::Above ? EDungeonSocketDirection::Up : EDungeonSocketDirection::Side;
		const bool bKindOk = Node.ParentLink == EDungeonParentLink::Side
			? ChildSocket.IsSideConnection() && ParentSocket.IsSideConnection()
			: ParentSocket.Direction == Expected && ParentSocket.IsUsableVertical() && ChildSocket.IsUsableVertical();
		if (!bKindOk)
		{
			OutError = FString::Printf(TEXT("Ouvertures %s -> %s : pas du genre attendu (mur, sol ou plafond), réservées à l'entrée, ou chute de plus d'un étage."),
				*Parent.Module->GetName(), *Child.Module->GetName());
			return false;
		}
		if (!FDungeonLayoutSolver::SocketsMeet(Parent.Transform, ParentSocket, Child.Transform, ChildSocket, SocketPositionTolerance, SocketYawTolerance))
		{
			OutError = FString::Printf(TEXT("Ouvertures %s -> %s décalées (%.1f cm) ou de types différents."),
				*Parent.Module->GetName(), *Child.Module->GetName(),
				FVector::Dist(Child.Transform.TransformPosition(ChildSocket.Location), Parent.Transform.TransformPosition(ParentSocket.Location)));
			return false;
		}
		if (ParentSocket.ConnectivityGroup != Parent.ActiveGroup || ChildSocket.ConnectivityGroup != Child.ActiveGroup)
		{
			OutError = FString::Printf(TEXT("Liaison %s -> %s hors du groupe de connexion traversé."), *Parent.Module->GetName(), *Child.Module->GetName());
			return false;
		}
	}

	// Boucles de retour et raccourcis.
	for (const FDungeonLink& Link : Graph.Links)
	{
		const int32* RoomA = NodeToRoom.Find(Link.A);
		const int32* RoomB = NodeToRoom.Find(Link.B);
		if (!RoomA || !RoomB || !Rooms[*RoomA].Module->Sockets.IsValidIndex(Link.SocketA) || !Rooms[*RoomB].Module->Sockets.IsValidIndex(Link.SocketB))
		{
			OutError = FString::Printf(TEXT("Liaison %d - %d inconnue."), Link.A, Link.B);
			return false;
		}
		const FPlacedRoom& A = Rooms[*RoomA];
		const FPlacedRoom& B = Rooms[*RoomB];
		const FDoorSocket& SocketA = A.Module->Sockets[Link.SocketA];
		const FDoorSocket& SocketB = B.Module->Sockets[Link.SocketB];
		const bool bKindOk = Link.bVertical ? SocketA.Direction == EDungeonSocketDirection::Down : SocketA.IsSideConnection() && SocketB.IsSideConnection();
		if (!bKindOk || SocketA.ConnectivityGroup != A.ActiveGroup || SocketB.ConnectivityGroup != B.ActiveGroup
			|| !FDungeonLayoutSolver::SocketsMeet(A.Transform, SocketA, B.Transform, SocketB, SocketPositionTolerance, SocketYawTolerance))
		{
			OutError = FString::Printf(TEXT("%s %s -> %s : ouvertures qui ne se rejoignent pas."),
				Link.bHidden ? TEXT("Raccourci") : TEXT("Boucle de retour"), *A.Module->GetName(), *B.Module->GetName());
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

	// Enfin V1, depuis la pièce de l'entrée : l'aller sans grimper...
	const FSolveResult Solve = SolveFrom(Graph, Host.NodeId, Graph.ObjectiveNode);
	if (!Solve.bReachable)
	{
		OutError = TEXT("Objectif inatteignable depuis l'entrée sans grimper (clé derrière sa propre serrure, ou escalade obligatoire).");
		return false;
	}
	// ... et le retour : aucune chute ne laisse le joueur coincé, objectif compris.
	int32 Trapped = INDEX_NONE;
	if (!CheckReturn(Graph, Host.NodeId, Trapped))
	{
		OutError = FString::Printf(TEXT("Piège : depuis le %s, on ne revient pas à l'entrée sans grimper."), *DescribeNode(Graph, Trapped));
		return false;
	}
	return true;
}
