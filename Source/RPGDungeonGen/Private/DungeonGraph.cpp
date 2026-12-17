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
	TArray<int32> Result = GetChildren(NodeId);
	if (Nodes.IsValidIndex(NodeId) && Nodes[NodeId].Parent != INDEX_NONE)
	{
		Result.Add(Nodes[NodeId].Parent);
	}
	return Result;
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

	// 3) Serrures sur le chemin principal (jamais sur la racine ni la pièce qui la suit).
	TArray<int32> LockPositions;
	for (int32 Index = 2; Index < MainPath.Num(); ++Index)
	{
		LockPositions.Add(Index);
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

	// 4) Pour chaque serrure, une branche-clé accrochée entre la serrure précédente et celle-ci :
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

	// 5) Branches optionnelles : trésors et culs-de-sac (jamais depuis l'objectif).
	for (int32 Branch = 0; Branch < Params.BranchCount; ++Branch)
	{
		const int32 AttachPos = PickAttach(0, MainPath.Num() - 2);
		const int32 BranchLength = Stream.RandRange(1, FMath::Max(1, Params.MaxBranchLength));
		const bool bTreasure = Stream.FRand() < 0.5f && Params.bHasTreasureRooms;
		Graph.AddPath(MainPath[AttachPos], BranchLength, bTreasure ? EDungeonNodeRole::Treasure : EDungeonNodeRole::DeadEnd, false, Params, Stream, nullptr);
	}

	// TODO : boucles (raccourcis), Docs/Design/Donjons.md, § 11.
	return Graph;
}
