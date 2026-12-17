#include "DungeonGraph.h"

#include "DungeonTags.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(DungeonGraph)

TArray<int32> FDungeonGraph::GetChildren(int32 NodeId) const
{
	TArray<int32> Children;
	for (const FDungeonNode& Node : Nodes)
	{
		if (Node.Parent == NodeId)
		{
			Children.Add(Node.Id);
		}
	}
	return Children;
}

TArray<int32> FDungeonGraph::GetNeighbors(int32 NodeId) const
{
	TArray<int32> Result;
	for (const FDungeonStep& Step : GetSteps(NodeId))
	{
		Result.AddUnique(Step.To);
	}
	return Result;
}

TArray<FDungeonStep> FDungeonGraph::GetSteps(int32 NodeId) const
{
	TArray<FDungeonStep> Steps;
	if (!Nodes.IsValidIndex(NodeId))
	{
		return Steps;
	}

	// Vers le parent : la serrure est portée par l'enfant (ce noeud).
	const FDungeonNode& Self = Nodes[NodeId];
	if (Self.Parent != INDEX_NONE)
	{
		FDungeonStep& Step = Steps.AddDefaulted_GetRef();
		Step.To = Self.Parent;
		Step.LockId = Self.LockId;
		Step.bClimb = Self.ParentLink == EDungeonParentLink::Below;	// le parent est au-dessus
	}

	// Vers les enfants.
	for (const FDungeonNode& Node : Nodes)
	{
		if (Node.Parent == NodeId)
		{
			FDungeonStep& Step = Steps.AddDefaulted_GetRef();
			Step.To = Node.Id;
			Step.LockId = Node.LockId;
			Step.bClimb = Node.ParentLink == EDungeonParentLink::Above;	// l'enfant est au-dessus
		}
	}

	// Boucles et raccourcis : jamais verrouillés ; une liaison verticale se monte en grimpant.
	for (const FDungeonLink& Link : Links)
	{
		if (Link.A == NodeId || Link.B == NodeId)
		{
			FDungeonStep& Step = Steps.AddDefaulted_GetRef();
			Step.To = Link.A == NodeId ? Link.B : Link.A;
			Step.bClimb = Link.bVertical && Link.B == NodeId;	// de B (dessous) vers A (dessus)
		}
	}
	return Steps;
}

TArray<int32> FDungeonGraph::GetLocksFromRoot(int32 NodeId) const
{
	TArray<int32> Locks;
	for (int32 Node = NodeId; Nodes.IsValidIndex(Node); Node = Nodes[Node].Parent)
	{
		if (Nodes[Node].LockId != INDEX_NONE)
		{
			Locks.Add(Nodes[Node].LockId);
		}
	}
	Locks.Sort();
	return Locks;
}

bool FDungeonGraph::IsRoomRole(EDungeonNodeRole Role)
{
	switch (Role)
	{
	case EDungeonNodeRole::Room:
	case EDungeonNodeRole::Key:
	case EDungeonNodeRole::Treasure:
	case EDungeonNodeRole::Objective:
		return true;
	default:
		return false;
	}
}

int32 FDungeonGraph::AddNode(EDungeonNodeRole Role, int32 Parent, bool bOnMainPath, const FDungeonGenParams& Params)
{
	FDungeonNode& Node = Nodes.AddDefaulted_GetRef();
	Node.Id = Nodes.Num() - 1;
	Node.Role = Role;
	Node.Parent = Parent;
	Node.bOnMainPath = bOnMainPath;
	Node.Depth = Nodes.IsValidIndex(Parent) ? Nodes[Parent].Depth + 1 : 0;

	// Quelles pièces conviennent (Docs/Design/Donjons.md, § 2.2). Un couloir qui a des enfants
	// demande plus d'ouvertures : le placement choisit alors une jonction.
	switch (Role)
	{
	case EDungeonNodeRole::Corridor:
		Node.AnyOfTags.AddTag(DungeonTags::Kind_Corridor);
		Node.AnyOfTags.AddTag(DungeonTags::Kind_Junction);
		break;
	case EDungeonNodeRole::Stairs:
		Node.RequiredTags.AddTag(DungeonTags::Kind_Stairs);
		break;
	case EDungeonNodeRole::DeadEnd:
		Node.AnyOfTags.AddTag(DungeonTags::Kind_Corridor);
		Node.AnyOfTags.AddTag(DungeonTags::Kind_Junction);
		break;
	case EDungeonNodeRole::Room:
		Node.RequiredTags.AddTag(DungeonTags::Kind_Room);
		break;
	case EDungeonNodeRole::Key:
		if (Params.bHasKeyRooms)
		{
			Node.RequiredTags.AddTag(DungeonTags::Function_Key);
		}
		else
		{
			Node.RequiredTags.AddTag(DungeonTags::Kind_Room);
		}
		break;
	case EDungeonNodeRole::Treasure:
		Node.RequiredTags.AddTag(DungeonTags::Function_Treasure);
		break;
	case EDungeonNodeRole::Objective:
		Node.RequiredTags.AddTag(DungeonTags::Function_Objective);
		Node.RequiredTags.AppendTags(Params.ObjectiveTags);
		break;
	}
	return Node.Id;
}

int32 FDungeonGraph::AddPath(int32 AttachTo, int32 Length, EDungeonNodeRole EndRole, bool bOnMainPath,
	const FDungeonGenParams& Params, FRandomStream& Stream, TArray<int32>* OutPath)
{
	int32 Previous = AttachTo;
	for (int32 Step = 0; Step < Length; ++Step)
	{
		const bool bLast = Step == Length - 1;
		const bool bPreviousIsRoom = Nodes.IsValidIndex(Previous) && IsRoomRole(Nodes[Previous].Role);

		EDungeonNodeRole Role;
		if (bLast)
		{
			Role = EndRole;
		}
		else
		{
			// Tirage toujours fait : la suite du stream ne dépend pas de l'alternance.
			const bool bCorridor = Stream.FRand() < Params.CorridorRatio;
			Role = (bCorridor || bPreviousIsRoom) ? EDungeonNodeRole::Corridor : EDungeonNodeRole::Room;
		}

		// Deux salles ne se touchent jamais : un couloir s'intercale.
		if (bPreviousIsRoom && IsRoomRole(Role))
		{
			Previous = AddNode(EDungeonNodeRole::Corridor, Previous, bOnMainPath, Params);
			if (OutPath)
			{
				OutPath->Add(Previous);
			}
		}

		Previous = AddNode(Role, Previous, bOnMainPath, Params);
		if (OutPath)
		{
			OutPath->Add(Previous);
		}
	}
	return Previous;
}

FDungeonGraph FDungeonGraph::Build(const FDungeonGenParams& Params, FRandomStream& Stream)
{
	FDungeonGraph Graph;
	const int32 PathLength = FMath::Max(2, Params.MainPathLength);

	// 1) Chemin principal : couloir racine -> ... -> objectif. La racine est un couloir :
	//    c'est là, ou sur un autre couloir proche, que l'entrée sera posée.
	TArray<int32> MainPath;
	MainPath.Add(Graph.AddNode(EDungeonNodeRole::Corridor, INDEX_NONE, true, Params));
	Graph.AddPath(MainPath[0], PathLength - 1, EDungeonNodeRole::Objective, true, Params, Stream, &MainPath);
	Graph.ObjectiveNode = MainPath.Last();
	Graph.MainPathNodes = MainPath.Num();

	// 2) Escaliers : certains couloirs du chemin principal (ni la racine, ni l'avant-dernier).
	for (int32 Index = 1; Index < MainPath.Num() - 2; ++Index)
	{
		FDungeonNode& Node = Graph.Nodes[MainPath[Index]];
		const bool bStairs = Stream.FRand() < Params.StairsChance;
		if (bStairs && Node.Role == EDungeonNodeRole::Corridor)
		{
			Node.Role = EDungeonNodeRole::Stairs;
			Node.AnyOfTags.Reset();
			Node.RequiredTags = FGameplayTagContainer(DungeonTags::Kind_Stairs);
		}
	}

	// 3) Chute sur le chemin principal (RoomShapes.md, § 4) : MainPath[DropPos] -> MainPath[DropPos + 1],
	//    jamais depuis la racine ni vers l'objectif, ni depuis ou vers un escalier.
	int32 DropPos = INDEX_NONE;
	if (Params.DropChance > 0.f && Stream.FRand() < Params.DropChance)
	{
		TArray<int32> DropPositions;
		for (int32 Index = 1; Index + 1 < MainPath.Num() - 1; ++Index)
		{
			if (Graph.Nodes[MainPath[Index]].Role != EDungeonNodeRole::Stairs && Graph.Nodes[MainPath[Index + 1]].Role != EDungeonNodeRole::Stairs)
			{
				DropPositions.Add(Index);
			}
		}
		if (!DropPositions.IsEmpty())
		{
			DropPos = DropPositions[Stream.RandRange(0, DropPositions.Num() - 1)];
			Graph.Nodes[MainPath[DropPos + 1]].ParentLink = EDungeonParentLink::Below;
		}
	}

	// 4) Serrures sur le chemin principal (jamais sur la racine ni la pièce qui la suit, ni sur une chute :
	//    une porte au fond d'une trappe ne se voit pas d'en haut).
	TArray<int32> LockPositions;
	for (int32 Index = 2; Index < MainPath.Num(); ++Index)
	{
		if (Index != DropPos + 1 || DropPos == INDEX_NONE)
		{
			LockPositions.Add(Index);
		}
	}
	for (int32 Index = LockPositions.Num() - 1; Index > 0; --Index)
	{
		LockPositions.Swap(Index, Stream.RandRange(0, Index));
	}
	LockPositions.SetNum(FMath::Min(Params.LockCount, LockPositions.Num()));
	LockPositions.Sort();

	// Point d'accroche d'une branche : au hasard entre Low et High, en évitant les pièces qui ont
	// déjà 3 voisins (au-delà, il faudrait des pièces à 5 ouvertures que les kits n'ont pas).
	auto PickAttach = [&Graph, &MainPath, &Stream](int32 Low, int32 High)
	{
		const int32 Start = Stream.RandRange(Low, High);
		for (int32 Offset = 0; Offset <= High - Low; ++Offset)
		{
			const int32 Pos = Low + (Start - Low + Offset) % (High - Low + 1);
			if (Graph.GetNeighbors(MainPath[Pos]).Num() < 4)
			{
				return Pos;
			}
		}
		return Start;
	};

	// 5) Boucle de retour après la chute : escalier depuis la pièce d'arrivée, puis un couloir qui doit
	//    toucher une pièce de l'étage du dessus, entre la dernière serrure et la trappe (jamais au-delà
	//    d'une serrure : la boucle ne doit pas permettre de la contourner).
	if (DropPos != INDEX_NONE)
	{
		int32 FirstTarget = 0;
		for (const int32 LockPos : LockPositions)
		{
			if (LockPos <= DropPos)
			{
				FirstTarget = FMath::Max(FirstTarget, LockPos);
			}
		}
		const int32 Stairs = Graph.AddNode(EDungeonNodeRole::Stairs, MainPath[DropPos + 1], false, Params);
		const int32 Closing = Graph.AddNode(EDungeonNodeRole::Corridor, Stairs, false, Params);
		for (int32 Index = FirstTarget; Index <= DropPos; ++Index)
		{
			Graph.Nodes[Closing].LoopTargets.Add(MainPath[Index]);
		}
	}

	// 6) Pour chaque serrure, une branche-clé accrochée entre la serrure précédente et celle-ci :
	//    depuis la racine, la clé est donc toujours atteignable sans elle.
	int32 LowerBound = 0;
	for (int32 LockId = 0; LockId < LockPositions.Num(); ++LockId)
	{
		const int32 LockPos = LockPositions[LockId];
		Graph.Nodes[MainPath[LockPos]].LockId = LockId;

		const int32 AttachPos = PickAttach(LowerBound, LockPos - 1);
		const int32 BranchLength = Stream.RandRange(1, FMath::Max(1, Params.MaxBranchLength));
		const int32 KeyNode = Graph.AddPath(MainPath[AttachPos], BranchLength, EDungeonNodeRole::Key, false, Params, Stream, nullptr);
		Graph.Nodes[KeyNode].KeyId = LockId;

		LowerBound = LockPos;
	}

	// 7) Branches optionnelles : trésors et culs-de-sac (jamais depuis l'objectif). Certaines sont un
	//    étage au-dessus : il faut grimper pour y entrer, on en ressort en sautant. Jamais une branche
	//    en contrebas : on y tomberait sans pouvoir remonter.
	for (int32 Branch = 0; Branch < Params.BranchCount; ++Branch)
	{
		const int32 AttachPos = PickAttach(0, MainPath.Num() - 2);
		const int32 BranchLength = Stream.RandRange(1, FMath::Max(1, Params.MaxBranchLength));
		const bool bTreasure = Stream.FRand() < 0.5f && Params.bHasTreasureRooms;
		const bool bClimb = Params.ClimbBranchChance > 0.f && Stream.FRand() < Params.ClimbBranchChance;
		TArray<int32> BranchPath;
		Graph.AddPath(MainPath[AttachPos], BranchLength, bTreasure ? EDungeonNodeRole::Treasure : EDungeonNodeRole::DeadEnd, false, Params, Stream, &BranchPath);
		if (bClimb && !BranchPath.IsEmpty())
		{
			Graph.Nodes[BranchPath[0]].ParentLink = EDungeonParentLink::Above;
		}
	}

	// Les raccourcis cachés sont trouvés après le placement (ADungeonGenerator, Donjons.md, § 4.3).
	return Graph;
}
