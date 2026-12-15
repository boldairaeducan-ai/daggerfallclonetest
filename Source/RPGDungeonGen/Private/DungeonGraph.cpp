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

int32 FDungeonGraph::AddNode(EDungeonNodeRole Role, int32 Parent, bool bOnMainPath)
{
	FDungeonNode& Node = Nodes.AddDefaulted_GetRef();
	Node.Id = Nodes.Num() - 1;
	Node.Role = Role;
	Node.Parent = Parent;
	Node.bOnMainPath = bOnMainPath;
	Node.Depth = Nodes.IsValidIndex(Parent) ? Nodes[Parent].Depth + 1 : 0;

	switch (Role)
	{
	case EDungeonNodeRole::Entrance: Node.RequiredTags.AddTag(DungeonTags::Room_Entrance); break;
	case EDungeonNodeRole::Corridor: Node.RequiredTags.AddTag(DungeonTags::Room_Corridor); break;
	case EDungeonNodeRole::Treasure: Node.RequiredTags.AddTag(DungeonTags::Room_Treasure); break;
	default: break;
	}
	return Node.Id;
}

void FDungeonGraph::AddBranch(int32 AttachTo, int32 Length, EDungeonNodeRole EndRole, FRandomStream& Stream, float CorridorRatio)
{
	int32 Previous = AttachTo;
	for (int32 Step = 0; Step < Length; ++Step)
	{
		const bool bLast = Step == Length - 1;
		const EDungeonNodeRole Role = bLast ? EndRole
			: (Stream.FRand() < CorridorRatio ? EDungeonNodeRole::Corridor : EDungeonNodeRole::Room);
		Previous = AddNode(Role, Previous, false);
	}
}

FDungeonGraph FDungeonGraph::Build(const FDungeonGenParams& Params, FRandomStream& Stream)
{
	FDungeonGraph Graph;
	const int32 PathLength = FMath::Max(1, Params.MainPathLength);

	// 1) Chemin principal : entrée -> ... -> objectif.
	TArray<int32> MainPath;
	MainPath.Add(Graph.AddNode(EDungeonNodeRole::Entrance, INDEX_NONE, true));
	for (int32 Step = 1; Step <= PathLength; ++Step)
	{
		const bool bLast = Step == PathLength;
		const EDungeonNodeRole Role = bLast ? EDungeonNodeRole::Objective
			: (Stream.FRand() < Params.CorridorRatio ? EDungeonNodeRole::Corridor : EDungeonNodeRole::Room);
		MainPath.Add(Graph.AddNode(Role, MainPath.Last(), true));
	}

	FDungeonNode& Objective = Graph.Nodes[MainPath.Last()];
	Objective.RequiredTags = Params.ObjectiveTags.IsEmpty()
		? FGameplayTagContainer(DungeonTags::Room_Objective)
		: Params.ObjectiveTags;

	// 2) Serrures sur le chemin principal (jamais sur l'entrée ni sa première salle).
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

	// 3) Pour chaque serrure, une branche-clé accrochée entre la serrure précédente et celle-ci :
	//    la clé est donc toujours atteignable sans elle.
	int32 LowerBound = 0;
	for (int32 LockId = 0; LockId < LockPositions.Num(); ++LockId)
	{
		const int32 LockPos = LockPositions[LockId];
		Graph.Nodes[MainPath[LockPos]].LockId = LockId;

		const int32 AttachPos = Stream.RandRange(LowerBound, LockPos - 1);
		const int32 BranchLength = Stream.RandRange(1, FMath::Max(1, Params.MaxBranchLength));
		Graph.AddBranch(MainPath[AttachPos], BranchLength, EDungeonNodeRole::Key, Stream, Params.CorridorRatio);
		Graph.Nodes.Last().KeyId = LockId;

		LowerBound = LockPos;
	}

	// 4) Branches optionnelles : trésors et culs-de-sac.
	for (int32 Branch = 0; Branch < Params.BranchCount; ++Branch)
	{
		const int32 AttachPos = Stream.RandRange(0, MainPath.Num() - 2);
		const int32 BranchLength = Stream.RandRange(1, FMath::Max(1, Params.MaxBranchLength));
		const EDungeonNodeRole EndRole = Stream.FRand() < 0.5f ? EDungeonNodeRole::Treasure : EDungeonNodeRole::DeadEnd;
		Graph.AddBranch(MainPath[AttachPos], BranchLength, EndRole, Stream, Params.CorridorRatio);
	}

	// TODO : ajouter des boucles (raccourcis) pour rendre l'exploration moins linéaire.
	return Graph;
}
