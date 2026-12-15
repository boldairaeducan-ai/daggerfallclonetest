#pragma once

#include "CoreMinimal.h"
#include "DungeonGraph.h"
#include "RoomModule.h"
#include "DungeonLayoutSolver.generated.h"

USTRUCT(BlueprintType)
struct RPGDUNGEONGEN_API FPlacedRoom
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	int32 NodeId = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	TObjectPtr<URoomModule> Module;

	/** Transform relative au générateur. */
	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	FTransform Transform;

	/** Socket de ce module relié au parent (INDEX_NONE pour l'entrée). */
	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	int32 ParentSocket = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	TArray<bool> UsedSockets;

	/** Bounds en espace générateur, légèrement réduits pour autoriser le contact. */
	FBox CollisionBounds = FBox(ForceInit);
};

/**
 * Place les modules dans l'espace en suivant le graphe, par backtracking :
 * pour chaque noeud, on essaie (socket libre du parent x module candidat x socket du module)
 * jusqu'à trouver un placement sans chevauchement, sinon on revient en arrière.
 */
class RPGDUNGEONGEN_API FDungeonLayoutSolver
{
public:
	FDungeonLayoutSolver(const FDungeonGraph& InGraph, const TArray<URoomModule*>& InModules, FRandomStream& InStream, int32 InMaxAttempts);

	bool Solve(TArray<FPlacedRoom>& OutRooms);

	static FTransform ComputeAttachTransform(const FTransform& ParentTransform, const FDoorSocket& ParentSocket, const FDoorSocket& ChildSocket);

private:
	bool PlaceRecursive(int32 OrderIndex);
	TArray<URoomModule*> GetCandidates(const FDungeonNode& Node) const;
	bool Overlaps(const FBox& Box) const;
	bool TryPlace(int32 OrderIndex, int32 NodeId, URoomModule* Module, const FTransform& Transform, int32 ParentRoomIndex, int32 ParentSocketIndex, int32 OwnSocketIndex);

	template <typename T>
	void Shuffle(TArray<T>& Array);

	const FDungeonGraph& Graph;
	TArray<URoomModule*> Modules;
	FRandomStream& Stream;
	int32 AttemptsLeft;

	TArray<int32> Order;
	TArray<int32> ChildCount;
	TArray<FPlacedRoom> Rooms;
	TMap<int32, int32> NodeToRoom;

	static constexpr float OverlapTolerance = 2.f;
};
