#pragma once

#include "CoreMinimal.h"
#include "DungeonGraph.h"
#include "DungeonLayoutSolver.h"

/**
 * Validation du chemin entrée -> cible de quête (Docs/Design/Donjons.md, § 6).
 *
 * V1 (SolveFrom) : sur le graphe logique, depuis n'importe quel noeud, en ne franchissant une
 *                  serrure qu'avec sa clé ramassée.
 * V2 (ValidateLayout) : sur les pièces posées : chaque liaison de l'arbre est une vraie paire
 *                  d'ouvertures qui coïncident, dans le bon groupe de connexion ; pas de
 *                  chevauchement ; l'entrée est dans le groupe de sa pièce ; puis V1 depuis l'entrée.
 * V3 (hors jeu, à venir) et V4 (NavMesh, ADungeonGenerator) complètent.
 */
struct RPGDUNGEONGEN_API FDungeonValidation
{
	struct FSolveResult
	{
		bool bReachable = false;
		/** Nombre de pièces traversées de Start à Target, Start et Target compris (chemin unique dans l'arbre). */
		int32 Distance = 0;
		/** Serrures qu'il faut ouvrir en route. */
		int32 LocksOnPath = 0;
	};

	/** V1 : Target est-il atteignable depuis Start, en ramassant les clés en chemin ? */
	static FSolveResult SolveFrom(const FDungeonGraph& Graph, int32 StartNode, int32 TargetNode);

	/** Distance dans l'arbre (en pièces) de Start à chaque noeud, serrures ignorées. */
	static TArray<int32> ComputeDistances(const FDungeonGraph& Graph, int32 StartNode);

	/** Où l'entrée est posée. */
	struct FEntrance
	{
		int32 HostRoomIndex = INDEX_NONE;
		int32 HostSocketIndex = INDEX_NONE;
	};

	/** V2. OutError décrit le premier problème trouvé. */
	static bool ValidateLayout(const FDungeonGraph& Graph, const TArray<FPlacedRoom>& Rooms, const FEntrance& Entrance, FString& OutError);
};
