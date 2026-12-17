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

	/** Socket de ce module relié au parent (INDEX_NONE pour la racine). */
	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	int32 ParentSocket = INDEX_NONE;

	/** Socket de la pièce parente qui reçoit ce module (INDEX_NONE pour la racine). */
	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	int32 ParentRoomSocket = INDEX_NONE;

	/** Groupe de connexion par lequel on traverse la pièce (celui de ParentSocket ; 0 pour la racine). */
	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	int32 ActiveGroup = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	TArray<bool> UsedSockets;

	/** Bounds en espace générateur, légèrement réduits pour autoriser le contact. */
	FBox CollisionBounds = FBox(ForceInit);
};

/**
 * Place les modules dans l'espace en suivant le graphe, par backtracking :
 * pour chaque noeud, on essaie (socket libre du parent x module candidat x socket du module)
 * jusqu'à trouver un placement sans chevauchement, sinon on revient en arrière.
 *
 * Connexions internes : on entre dans une pièce par une ouverture d'un groupe donné, et les
 * enfants ne sont reliés que par des ouvertures de ce même groupe. Les ouvertures Entry ne
 * relient jamais deux pièces : elles sont réservées à l'entrée. Les ouvertures verticales
 * (plafond, sol) ne sont pas encore reliées : le générateur les ferme.
 */
class RPGDUNGEONGEN_API FDungeonLayoutSolver
{
public:
	FDungeonLayoutSolver(const FDungeonGraph& InGraph, const TArray<URoomModule*>& InModules, FRandomStream& InStream, int32 InMaxAttempts);

	bool Solve(TArray<FPlacedRoom>& OutRooms);

	static FTransform ComputeAttachTransform(const FTransform& ParentTransform, const FDoorSocket& ParentSocket, const FDoorSocket& ChildSocket);

	/** Bounds du module en espace générateur, légèrement réduits pour autoriser le contact. */
	static FBox ComputeCollisionBounds(const URoomModule& Module, const FTransform& Transform);

	static bool Overlaps(const TArray<FPlacedRoom>& InRooms, const FBox& Box);

	/**
	 * Le module convient-il à ce noeud ? Tags exigés, au moins un des AnyOfTags, et pas de
	 * Room.Function.* que le noeud ne demande pas (une salle d'objectif ne sert pas de salle ordinaire).
	 */
	static bool ModuleMatchesNode(const URoomModule& Module, const FDungeonNode& Node);

private:
	bool PlaceRecursive(int32 OrderIndex);
	TArray<URoomModule*> GetCandidates(const FDungeonNode& Node) const;
	bool TryPlace(int32 OrderIndex, int32 NodeId, URoomModule* Module, const FTransform& Transform, int32 ParentRoomIndex, int32 ParentSocketIndex, int32 OwnSocketIndex);
	/** Ouvertures nécessaires : une par enfant, plus celle du parent. */
	int32 SocketsNeeded(const FDungeonNode& Node) const;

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
