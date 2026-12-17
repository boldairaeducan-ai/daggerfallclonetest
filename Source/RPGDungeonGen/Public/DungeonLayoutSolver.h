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
 * relient jamais deux pièces : elles sont réservées à l'entrée.
 *
 * Liaisons verticales (EDungeonParentLink::Below / Above) : une ouverture Down de la pièce du
 * dessus sur une ouverture Up de même type de la pièce du dessous, centres confondus ; la pièce
 * du dessous peut prendre les quatre orientations.
 *
 * Boucles de retour (FDungeonNode::LoopTargets) : le noeud n'est accepté que si une de ses
 * ouvertures de mur libres touche une ouverture libre d'une pièce cible ; la liaison est
 * ajoutée aux Links rendus par Solve.
 */
class RPGDUNGEONGEN_API FDungeonLayoutSolver
{
public:
	FDungeonLayoutSolver(const FDungeonGraph& InGraph, const TArray<URoomModule*>& InModules, FRandomStream& InStream, int32 InMaxAttempts);

	bool Solve(TArray<FPlacedRoom>& OutRooms, TArray<FDungeonLink>& OutLinks);

	static FTransform ComputeAttachTransform(const FTransform& ParentTransform, const FDoorSocket& ParentSocket, const FDoorSocket& ChildSocket);

	/** Liaison verticale : centres confondus, la pièce enfant tournée de QuarterTurns quarts de tour par rapport au parent. */
	static FTransform ComputeVerticalAttachTransform(const FTransform& ParentTransform, const FDoorSocket& ParentSocket, const FDoorSocket& ChildSocket, int32 QuarterTurns);

	/**
	 * Deux ouvertures posées se rejoignent-elles ? Même type ; deux ouvertures de mur face à face,
	 * ou une ouverture Down sur une ouverture Up utilisable ; positions à PositionTolerance près.
	 */
	static bool SocketsMeet(const FTransform& TransformA, const FDoorSocket& A, const FTransform& TransformB, const FDoorSocket& B,
		double PositionTolerance = 1.0, double YawTolerance = 1.0);

	/** Bounds du module en espace générateur, légèrement réduits pour autoriser le contact. */
	static FBox ComputeCollisionBounds(const URoomModule& Module, const FTransform& Transform);

	static bool Overlaps(const TArray<FPlacedRoom>& InRooms, const FBox& Box);

	/**
	 * Le module convient-il à ce noeud ? Tags exigés, au moins un des AnyOfTags, et pas de
	 * Room.Function.* que le noeud ne demande pas (une salle d'objectif ne sert pas de salle ordinaire).
	 */
	static bool ModuleMatchesNode(const URoomModule& Module, const FDungeonNode& Node);

	/**
	 * Paires d'ouvertures libres qui se rejoignent entre deux pièces non reliées : candidats aux
	 * raccourcis cachés. Ouvertures de mur dans les groupes traversés, ou trappes verticales utilisables.
	 * A est la pièce du dessus pour une liaison verticale. Les noeuds sont ceux de Rooms[].NodeId.
	 */
	static TArray<FDungeonLink> FindShortcutCandidates(const FDungeonGraph& Graph, const TArray<FPlacedRoom>& Rooms);

private:
	/** Ouvertures qu'il faut au noeud, dans le groupe traversé. */
	struct FNeeds
	{
		int32 Side = 0;
		int32 Down = 0;
		int32 Up = 0;
	};

	bool PlaceRecursive(int32 OrderIndex);
	TArray<URoomModule*> GetCandidates(const FDungeonNode& Node) const;
	bool TryPlace(int32 OrderIndex, int32 NodeId, URoomModule* Module, const FTransform& Transform, int32 ParentRoomIndex, int32 ParentSocketIndex, int32 OwnSocketIndex);
	/** Boucle de retour : cherche une ouverture de la nouvelle pièce qui touche une pièce cible. */
	bool TryCloseLoop(int32 RoomIndex, FDungeonLink& OutLink) const;
	FNeeds GetNeeds(const FDungeonNode& Node) const;
	static bool ModuleFits(const URoomModule& Module, int32 Group, const FNeeds& Needs);

	template <typename T>
	void Shuffle(TArray<T>& Array);

	const FDungeonGraph& Graph;
	TArray<URoomModule*> Modules;
	FRandomStream& Stream;
	int32 AttemptsLeft;

	TArray<int32> Order;
	TArray<FNeeds> ChildNeeds;
	TArray<FPlacedRoom> Rooms;
	TArray<FDungeonLink> Links;
	TMap<int32, int32> NodeToRoom;

	static constexpr float OverlapTolerance = 2.f;
};
