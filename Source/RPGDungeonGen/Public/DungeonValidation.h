#pragma once

#include "CoreMinimal.h"
#include "DungeonGraph.h"
#include "DungeonLayoutSolver.h"

/**
 * Validation du chemin entrée -> cible de quête, aller et retour (Docs/Design/Donjons.md, § 6,
 * et Docs/Design/RoomShapes.md, § 4).
 *
 * Règles de passage : une serrure ne se franchit qu'avec sa clé ; une liaison verticale se
 * descend toujours (chute d'un étage) mais ne se monte qu'en grimpant (compétence ou corde).
 * La validation suppose un joueur qui ne grimpe pas : l'escalade n'ouvre que du contenu optionnel.
 *
 * V1 (SolveFrom, CheckReturn) : sur le graphe logique. L'objectif est atteignable depuis l'entrée,
 *                  et de toute pièce atteignable on peut revenir à l'entrée : une chute ne piège jamais.
 * V2 (ValidateLayout) : sur les pièces posées : chaque liaison (arbre, boucles, raccourcis) est une
 *                  vraie paire d'ouvertures qui se rejoignent, dans le bon groupe de connexion ; pas de
 *                  chevauchement ; l'entrée est dans le groupe de sa pièce ; puis V1 depuis l'entrée.
 * V3 (hors jeu, à venir) et V4 (NavMesh, ADungeonGenerator) complètent.
 */
struct RPGDUNGEONGEN_API FDungeonValidation
{
	struct FSolveResult
	{
		bool bReachable = false;
		/** Nombre de pièces traversées sur le plus court chemin de Start à Target, Start et Target compris. */
		int32 Distance = 0;
		/** Serrures qu'il faut ouvrir sur ce chemin. */
		int32 LocksOnPath = 0;
		/** Clés ramassées dans tout ce qui est atteignable depuis Start. */
		TSet<int32> Keys;
		/** Pièces atteignables depuis Start (indexé par noeud). */
		TArray<bool> Reached;
	};

	/**
	 * V1 : Target est-il atteignable depuis Start, en ramassant les clés en chemin ?
	 * bCanClimb : le joueur grimpe (compétence ou corde). InitialKeys : clés déjà en poche.
	 */
	static FSolveResult SolveFrom(const FDungeonGraph& Graph, int32 StartNode, int32 TargetNode, bool bCanClimb = false, const TSet<int32>* InitialKeys = nullptr);

	/**
	 * V1, retour : sans grimper, depuis toute pièce atteignable depuis Start, on peut revenir à Start
	 * (avec toutes les clés atteignables). OutTrappedNode : une pièce d'où l'on ne revient pas.
	 */
	static bool CheckReturn(const FDungeonGraph& Graph, int32 StartNode, int32& OutTrappedNode);

	/** Distance (en pièces) de Start à chaque noeud, sens et serrures ignorés. */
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
