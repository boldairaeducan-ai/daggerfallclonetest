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

FTransform FDungeonLayoutSolver::ComputeVerticalAttachTransform(const FTransform& ParentTransform, const FDoorSocket& ParentSocket, const FDoorSocket& ChildSocket, int32 QuarterTurns)
{
	// Centres confondus (le sol du dessus et le plafond du dessous se touchent), orientation libre.
	const FVector ParentSocketWorld = ParentTransform.TransformPosition(ParentSocket.Location);
	const float ChildYaw = FRotator::NormalizeAxis(ParentTransform.Rotator().Yaw + QuarterTurns * 90.f);
	const FQuat ChildRotation = FRotator(0.f, ChildYaw, 0.f).Quaternion();
	return FTransform(ChildRotation, ParentSocketWorld - ChildRotation.RotateVector(ChildSocket.Location));
}

bool FDungeonLayoutSolver::SocketsMeet(const FTransform& TransformA, const FDoorSocket& A, const FTransform& TransformB, const FDoorSocket& B,
	double PositionTolerance, double YawTolerance)
{
	if (A.Type != B.Type || A.IsEntry() || B.IsEntry())
	{
		return false;
	}
	if (FVector::Dist(TransformA.TransformPosition(A.Location), TransformB.TransformPosition(B.Location)) > PositionTolerance)
	{
		return false;
	}
	if (A.IsVertical() || B.IsVertical())
	{
		// Une trappe au sol sur une trappe au plafond, l'une ou l'autre dans l'ordre.
		const bool bDownUp = A.Direction == EDungeonSocketDirection::Down && B.Direction == EDungeonSocketDirection::Up;
		const bool bUpDown = A.Direction == EDungeonSocketDirection::Up && B.Direction == EDungeonSocketDirection::Down;
		return (bDownUp || bUpDown) && A.IsUsableVertical() && B.IsUsableVertical();
	}
	const double YawA = TransformA.Rotator().Yaw + A.GetYaw();
	const double YawB = TransformB.Rotator().Yaw + B.GetYaw();
	return FMath::Abs(FRotator::NormalizeAxis(YawA - YawB - 180.0)) <= YawTolerance;
}

TArray<FDungeonLink> FDungeonLayoutSolver::FindShortcutCandidates(const FDungeonGraph& Graph, const TArray<FPlacedRoom>& InRooms)
{
	TArray<FDungeonLink> Result;
	for (int32 RoomA = 0; RoomA < InRooms.Num(); ++RoomA)
	{
		for (int32 RoomB = RoomA + 1; RoomB < InRooms.Num(); ++RoomB)
		{
			const FPlacedRoom& A = InRooms[RoomA];
			const FPlacedRoom& B = InRooms[RoomB];
			if (Graph.GetNeighbors(A.NodeId).Contains(B.NodeId))
			{
				continue;	// déjà reliées
			}
			// Les pièces doivent se toucher : sinon, inutile de comparer les ouvertures.
			if (!A.CollisionBounds.ExpandBy(OverlapTolerance * 2.f).Intersect(B.CollisionBounds))
			{
				continue;
			}
			for (int32 SocketA = 0; SocketA < A.UsedSockets.Num(); ++SocketA)
			{
				const FDoorSocket& SA = A.Module->Sockets[SocketA];
				if (A.UsedSockets[SocketA] || SA.ConnectivityGroup != A.ActiveGroup)
				{
					continue;
				}
				for (int32 SocketB = 0; SocketB < B.UsedSockets.Num(); ++SocketB)
				{
					const FDoorSocket& SB = B.Module->Sockets[SocketB];
					if (B.UsedSockets[SocketB] || SB.ConnectivityGroup != B.ActiveGroup
						|| !SocketsMeet(A.Transform, SA, B.Transform, SB))
					{
						continue;
					}
					FDungeonLink& Link = Result.AddDefaulted_GetRef();
					Link.bHidden = true;
					Link.bVertical = SA.IsVertical();
					// Pour une liaison verticale, A est au-dessus (son ouverture est au sol).
					const bool bSwap = Link.bVertical && SA.Direction == EDungeonSocketDirection::Up;
					Link.A = bSwap ? B.NodeId : A.NodeId;
					Link.B = bSwap ? A.NodeId : B.NodeId;
					Link.SocketA = bSwap ? SocketB : SocketA;
					Link.SocketB = bSwap ? SocketA : SocketB;
				}
			}
		}
	}
	return Result;
}

bool FDungeonLayoutSolver::Solve(TArray<FPlacedRoom>& OutRooms, TArray<FDungeonLink>& OutLinks)
{
	if (Graph.Nodes.IsEmpty() || Modules.IsEmpty())
	{
		return false;
	}

	// Ouvertures demandées par les enfants, selon leur liaison.
	ChildNeeds.Init(FNeeds(), Graph.Nodes.Num());
	for (const FDungeonNode& Node : Graph.Nodes)
	{
		if (Node.Parent == INDEX_NONE)
		{
			continue;
		}
		FNeeds& Needs = ChildNeeds[Node.Parent];
		switch (Node.ParentLink)
		{
		case EDungeonParentLink::Side:  ++Needs.Side; break;
		case EDungeonParentLink::Below: ++Needs.Down; break;	// l'enfant est sous le parent
		case EDungeonParentLink::Above: ++Needs.Up; break;
		}
	}

	// Ordre en largeur : un noeud est toujours placé après son parent, et une boucle de retour
	// après ses cibles (repoussée en fin de file sinon).
	Order.Reset();
	TSet<int32> Ordered;
	TArray<int32> Queue = { 0 };
	int32 Deferred = 0;
	while (!Queue.IsEmpty())
	{
		const int32 NodeId = Queue[0];
		Queue.RemoveAt(0);
		const FDungeonNode& Node = Graph.Nodes[NodeId];
		const bool bTargetsReady = Node.LoopTargets.IsEmpty()
			|| Node.LoopTargets.ContainsByPredicate([&Ordered](int32 Target) { return Ordered.Contains(Target); });
		if (!bTargetsReady && Deferred++ < Graph.Nodes.Num())
		{
			Queue.Add(NodeId);
			continue;
		}
		Order.Add(NodeId);
		Ordered.Add(NodeId);
		Queue.Append(Graph.GetChildren(NodeId));
	}

	Rooms.Reset();
	Links.Reset();
	NodeToRoom.Reset();
	if (!PlaceRecursive(0))
	{
		return false;
	}
	OutRooms = Rooms;
	OutLinks = Links;
	return true;
}

FBox FDungeonLayoutSolver::ComputeCollisionBounds(const URoomModule& Module, const FTransform& Transform)
{
	return Module.Bounds.TransformBy(Transform).ExpandBy(-OverlapTolerance);
}

bool FDungeonLayoutSolver::Overlaps(const TArray<FPlacedRoom>& InRooms, const FBox& Box)
{
	for (const FPlacedRoom& Room : InRooms)
	{
		if (Room.CollisionBounds.Intersect(Box))
		{
			return true;
		}
	}
	return false;
}

bool FDungeonLayoutSolver::ModuleMatchesNode(const URoomModule& Module, const FDungeonNode& Node)
{
	if (!Node.RequiredTags.IsEmpty() && !Module.Tags.HasAllExact(Node.RequiredTags))
	{
		return false;
	}
	if (!Node.AnyOfTags.IsEmpty() && !Module.Tags.HasAnyExact(Node.AnyOfTags))
	{
		return false;
	}
	// Une pièce à fonction (entrée, objectif, trésor, clé) ne sert qu'aux noeuds qui la demandent.
	const FGameplayTagContainer Functions = Module.Tags.Filter(FGameplayTagContainer(DungeonTags::Function));
	for (const FGameplayTag& Function : Functions)
	{
		if (!Node.RequiredTags.HasTagExact(Function) && !Node.AnyOfTags.HasTagExact(Function))
		{
			return false;
		}
	}
	return true;
}

FDungeonLayoutSolver::FNeeds FDungeonLayoutSolver::GetNeeds(const FDungeonNode& Node) const
{
	FNeeds Needs = ChildNeeds[Node.Id];
	if (Node.Parent != INDEX_NONE)
	{
		switch (Node.ParentLink)
		{
		case EDungeonParentLink::Side:  ++Needs.Side; break;
		case EDungeonParentLink::Below: ++Needs.Up; break;		// on arrive par le plafond
		case EDungeonParentLink::Above: ++Needs.Down; break;	// on arrive par le sol
		}
	}
	if (!Node.LoopTargets.IsEmpty())
	{
		++Needs.Side;
	}
	return Needs;
}

bool FDungeonLayoutSolver::ModuleFits(const URoomModule& Module, int32 Group, const FNeeds& Needs)
{
	return Module.CountConnectionSockets(Group) >= Needs.Side
		&& Module.CountUsableVerticalSockets(EDungeonSocketDirection::Down, Group) >= Needs.Down
		&& Module.CountUsableVerticalSockets(EDungeonSocketDirection::Up, Group) >= Needs.Up;
}

TArray<URoomModule*> FDungeonLayoutSolver::GetCandidates(const FDungeonNode& Node) const
{
	const FNeeds Needs = GetNeeds(Node);

	TArray<TPair<float, URoomModule*>> Weighted;
	for (URoomModule* Module : Modules)
	{
		if (!ModuleFits(*Module, INDEX_NONE, Needs) || !ModuleMatchesNode(*Module, Node))
		{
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

bool FDungeonLayoutSolver::TryPlace(int32 OrderIndex, int32 NodeId, URoomModule* Module, const FTransform& Transform,
	int32 ParentRoomIndex, int32 ParentSocketIndex, int32 OwnSocketIndex)
{
	const FBox Box = ComputeCollisionBounds(*Module, Transform);
	if (Overlaps(Rooms, Box))
	{
		return false;
	}

	FPlacedRoom& Room = Rooms.AddDefaulted_GetRef();
	Room.NodeId = NodeId;
	Room.Module = Module;
	Room.Transform = Transform;
	Room.ParentSocket = OwnSocketIndex;
	Room.ParentRoomSocket = ParentSocketIndex;
	Room.ActiveGroup = OwnSocketIndex != INDEX_NONE ? Module->Sockets[OwnSocketIndex].ConnectivityGroup : 0;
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

	// Boucle de retour : la pièce doit toucher une pièce cible, sinon ce placement est refusé.
	bool bLinked = false;
	FDungeonLink Loop;
	if (!Graph.Nodes[NodeId].LoopTargets.IsEmpty())
	{
		bLinked = TryCloseLoop(Rooms.Num() - 1, Loop);
		if (bLinked)
		{
			Rooms.Last().UsedSockets[Loop.SocketA] = true;
			Rooms[NodeToRoom.FindChecked(Loop.B)].UsedSockets[Loop.SocketB] = true;
			Links.Add(Loop);
		}
	}

	if ((bLinked || Graph.Nodes[NodeId].LoopTargets.IsEmpty()) && PlaceRecursive(OrderIndex + 1))
	{
		return true;
	}

	// Retour en arrière.
	if (bLinked)
	{
		Links.Pop();
		Rooms[NodeToRoom.FindChecked(Loop.B)].UsedSockets[Loop.SocketB] = false;
	}
	NodeToRoom.Remove(NodeId);
	Rooms.Pop();
	if (ParentRoomIndex != INDEX_NONE)
	{
		Rooms[ParentRoomIndex].UsedSockets[ParentSocketIndex] = false;
	}
	return false;
}

bool FDungeonLayoutSolver::TryCloseLoop(int32 RoomIndex, FDungeonLink& OutLink) const
{
	const FPlacedRoom& Room = Rooms[RoomIndex];
	for (const int32 Target : Graph.Nodes[Room.NodeId].LoopTargets)
	{
		const int32* TargetRoomIndex = NodeToRoom.Find(Target);
		if (!TargetRoomIndex)
		{
			continue;
		}
		const FPlacedRoom& Other = Rooms[*TargetRoomIndex];
		for (int32 Own = 0; Own < Room.UsedSockets.Num(); ++Own)
		{
			const FDoorSocket& OwnSocket = Room.Module->Sockets[Own];
			if (Room.UsedSockets[Own] || !OwnSocket.IsSideConnection() || OwnSocket.ConnectivityGroup != Room.ActiveGroup)
			{
				continue;
			}
			for (int32 Theirs = 0; Theirs < Other.UsedSockets.Num(); ++Theirs)
			{
				const FDoorSocket& TheirSocket = Other.Module->Sockets[Theirs];
				if (!Other.UsedSockets[Theirs] && TheirSocket.IsSideConnection() && TheirSocket.ConnectivityGroup == Other.ActiveGroup
					&& SocketsMeet(Room.Transform, OwnSocket, Other.Transform, TheirSocket))
				{
					OutLink = FDungeonLink();
					OutLink.A = Room.NodeId;
					OutLink.B = Target;
					OutLink.SocketA = Own;
					OutLink.SocketB = Theirs;
					return true;
				}
			}
		}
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

	// Racine (premier couloir) : placée à l'origine du générateur, traversée par le groupe 0.
	if (Node.Parent == INDEX_NONE)
	{
		for (URoomModule* Module : Candidates)
		{
			if (ModuleFits(*Module, 0, GetNeeds(Node)) && TryPlace(OrderIndex, Node.Id, Module, FTransform::Identity, INDEX_NONE, INDEX_NONE, INDEX_NONE))
			{
				return true;
			}
		}
		return false;
	}

	const int32 ParentRoomIndex = NodeToRoom.FindChecked(Node.Parent);
	const bool bVertical = Node.ParentLink != EDungeonParentLink::Side;
	// Ouverture du parent et du noeud, selon la liaison : mur / mur, sol du parent / plafond du
	// noeud (noeud en dessous), plafond du parent / sol du noeud (noeud au-dessus).
	const EDungeonSocketDirection ParentDirection = Node.ParentLink == EDungeonParentLink::Below ? EDungeonSocketDirection::Down
		: Node.ParentLink == EDungeonParentLink::Above ? EDungeonSocketDirection::Up : EDungeonSocketDirection::Side;
	const EDungeonSocketDirection OwnDirection = Node.ParentLink == EDungeonParentLink::Below ? EDungeonSocketDirection::Up
		: Node.ParentLink == EDungeonParentLink::Above ? EDungeonSocketDirection::Down : EDungeonSocketDirection::Side;
	auto IsLinkSocket = [bVertical](const FDoorSocket& Socket, EDungeonSocketDirection Direction)
	{
		return Socket.Direction == Direction && (bVertical ? Socket.IsUsableVertical() : Socket.IsSideConnection());
	};

	// Ouvertures libres du parent, dans le groupe par lequel on le traverse, hors Entry.
	TArray<int32> FreeSockets;
	{
		const FPlacedRoom& Parent = Rooms[ParentRoomIndex];
		for (int32 SocketIndex = 0; SocketIndex < Parent.UsedSockets.Num(); ++SocketIndex)
		{
			const FDoorSocket& Socket = Parent.Module->Sockets[SocketIndex];
			if (!Parent.UsedSockets[SocketIndex] && IsLinkSocket(Socket, ParentDirection) && Socket.ConnectivityGroup == Parent.ActiveGroup)
			{
				FreeSockets.Add(SocketIndex);
			}
		}
	}
	Shuffle(FreeSockets);

	const FNeeds Needs = GetNeeds(Node);
	for (const int32 ParentSocketIndex : FreeSockets)
	{
		// Copie : Rooms peut être réalloué pendant la récursion.
		const FDoorSocket ParentSocket = Rooms[ParentRoomIndex].Module->Sockets[ParentSocketIndex];
		const FTransform ParentTransform = Rooms[ParentRoomIndex].Transform;

		for (URoomModule* Module : Candidates)
		{
			// On entre par ce socket : son groupe doit avoir assez d'ouvertures pour les enfants.
			TArray<int32> OwnSockets;
			for (int32 SocketIndex = 0; SocketIndex < Module->Sockets.Num(); ++SocketIndex)
			{
				const FDoorSocket& Own = Module->Sockets[SocketIndex];
				if (Own.Type == ParentSocket.Type && IsLinkSocket(Own, OwnDirection) && ModuleFits(*Module, Own.ConnectivityGroup, Needs))
				{
					OwnSockets.Add(SocketIndex);
				}
			}
			Shuffle(OwnSockets);

			for (const int32 OwnSocketIndex : OwnSockets)
			{
				// Par un mur, l'orientation est imposée ; par une trappe, quatre orientations possibles.
				TArray<int32> Turns = { 0 };
				if (bVertical)
				{
					Turns = { 0, 1, 2, 3 };
					Shuffle(Turns);
				}
				for (const int32 Turn : Turns)
				{
					const FDoorSocket& Own = Module->Sockets[OwnSocketIndex];
					const FTransform Transform = bVertical
						? ComputeVerticalAttachTransform(ParentTransform, ParentSocket, Own, Turn)
						: ComputeAttachTransform(ParentTransform, ParentSocket, Own);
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
	}
	return false;
}
