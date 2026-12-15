#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Math/RandomStream.h"
#include "DungeonGraph.generated.h"

UENUM(BlueprintType)
enum class EDungeonNodeRole : uint8
{
	Entrance,
	Corridor,
	Room,
	Key,
	Treasure,
	DeadEnd,
	Objective
};

USTRUCT(BlueprintType)
struct RPGDUNGEONGEN_API FDungeonNode
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	int32 Id = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	EDungeonNodeRole Role = EDungeonNodeRole::Room;

	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	int32 Parent = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	int32 Depth = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	bool bOnMainPath = false;

	/** Pour un noeud Key : la serrure qu'il ouvre. */
	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	int32 KeyId = INDEX_NONE;

	/** Si défini, le passage depuis le parent est verrouillé par cette serrure. */
	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	int32 LockId = INDEX_NONE;

	/** Le module choisi doit porter tous ces tags. */
	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	FGameplayTagContainer RequiredTags;
};

USTRUCT(BlueprintType)
struct RPGDUNGEONGEN_API FDungeonGenParams
{
	GENERATED_BODY()

	/** Nombre de salles entre l'entrée et l'objectif. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = 1))
	int32 MainPathLength = 8;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = 0))
	int32 BranchCount = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = 1))
	int32 MaxBranchLength = 3;

	/** Portes verrouillées sur le chemin principal (chaque clé est placée avant sa porte). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = 0))
	int32 LockCount = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float CorridorRatio = 0.4f;

	/** Tags exigés pour la salle d'objectif (ex. Room.Prison pour un sauvetage). Vide = Room.Objective. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (Categories = "Room"))
	FGameplayTagContainer ObjectiveTags;

	/** Budget du placement par backtracking avant d'abandonner cette tentative. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	int32 MaxPlacementAttempts = 20000;
};

/**
 * Graphe logique du donjon (un arbre) : aucune géométrie ici.
 * Garantit que le donjon est résoluble : chaque clé est accessible avant sa serrure.
 */
USTRUCT(BlueprintType)
struct RPGDUNGEONGEN_API FDungeonGraph
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	TArray<FDungeonNode> Nodes;

	TArray<int32> GetChildren(int32 NodeId) const;

	static FDungeonGraph Build(const FDungeonGenParams& Params, FRandomStream& Stream);

private:
	int32 AddNode(EDungeonNodeRole Role, int32 Parent, bool bOnMainPath);
	void AddBranch(int32 AttachTo, int32 Length, EDungeonNodeRole EndRole, FRandomStream& Stream, float CorridorRatio);
};
