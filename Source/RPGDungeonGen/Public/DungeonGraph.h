#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Math/RandomStream.h"
#include "DungeonGraph.generated.h"

/** Rôle d'un noeud. L'entrée n'est pas un noeud : elle s'accroche à un couloir après le placement. */
UENUM(BlueprintType)
enum class EDungeonNodeRole : uint8
{
	Corridor,
	Stairs,
	Room,
	Key,
	Treasure,
	DeadEnd,
	Objective
};

/**
 * Comment un noeud est relié à son parent (Docs/Design/RoomShapes.md, § 4).
 * Descendre par une liaison verticale est une chute (un étage au plus) ; monter demande
 * l'escalade ou une corde : c'est une arête conditionnelle, que la validation n'emprunte jamais.
 */
UENUM(BlueprintType)
enum class EDungeonParentLink : uint8
{
	/** Par un mur, à pied, dans les deux sens. */
	Side,
	/** Le noeud est un étage sous son parent : on y tombe par le sol du parent, on en remonte en escaladant. */
	Below,
	/** Le noeud est un étage au-dessus de son parent : on y monte en escaladant, on en redescend en tombant. */
	Above
};

/** Liaison hors de l'arbre, trouvée au placement : boucle de retour ou raccourci caché. */
USTRUCT(BlueprintType)
struct RPGDUNGEONGEN_API FDungeonLink
{
	GENERATED_BODY()

	/** Noeuds reliés. Pour une liaison verticale, A est au-dessus de B. */
	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	int32 A = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	int32 B = INDEX_NONE;

	/** Ouverture utilisée dans la pièce de A, et dans celle de B. */
	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	int32 SocketA = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	int32 SocketB = INDEX_NONE;

	/** Par le sol de A et le plafond de B : chute de A vers B, escalade de B vers A. */
	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	bool bVertical = false;

	/** Raccourci caché (passage secret posé par le kit). Sinon : boucle de retour voulue par le graphe. */
	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	bool bHidden = false;
};

/** Un pas possible d'un noeud vers un voisin. */
struct FDungeonStep
{
	int32 To = INDEX_NONE;
	/** Serrure à ouvrir (INDEX_NONE : aucune). */
	int32 LockId = INDEX_NONE;
	/** Il faut grimper (compétence ou corde) : arête conditionnelle. */
	bool bClimb = false;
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

	/** Profondeur dans l'arbre (la racine est un couloir du début du chemin principal). */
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

	/** Liaison au parent : par un mur, ou verticale (le noeud est en dessous ou au-dessus). */
	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	EDungeonParentLink ParentLink = EDungeonParentLink::Side;

	/**
	 * Boucle de retour : la pièce de ce noeud doit aussi toucher, par un mur, la pièce d'un de ces
	 * noeuds (placés avant lui). Sert à revenir après une chute sur le chemin principal.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	TArray<int32> LoopTargets;

	/** Le module choisi doit porter tous ces tags. */
	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	FGameplayTagContainer RequiredTags;

	/** Et au moins un de ceux-ci (vide : pas de contrainte). */
	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	FGameplayTagContainer AnyOfTags;

	/** Couloir, escalier, cul-de-sac : pièces de passage, où l'entrée peut être posée. */
	bool IsPassage() const
	{
		return Role == EDungeonNodeRole::Corridor || Role == EDungeonNodeRole::Stairs || Role == EDungeonNodeRole::DeadEnd;
	}
};

USTRUCT(BlueprintType)
struct RPGDUNGEONGEN_API FDungeonGenParams
{
	GENERATED_BODY()

	/** Nombre de pièces entre le premier couloir et l'objectif (couloirs ajoutés entre deux salles compris). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = 2))
	int32 MainPathLength = 8;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = 0))
	int32 BranchCount = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = 1))
	int32 MaxBranchLength = 3;

	/** Portes verrouillées sur le chemin principal (chaque clé est placée avant sa porte). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = 0))
	int32 LockCount = 2;

	/** Part de couloirs entre deux salles. Deux salles ne se touchent jamais : au moins un couloir. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float CorridorRatio = 0.4f;

	/** Chance qu'un couloir du chemin principal soit un escalier. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float StairsChance = 0.f;

	/**
	 * Chance que le chemin principal passe par une chute (trappe dans le sol). Une boucle de retour
	 * (escalier qui remonte et rejoint l'étage du dessus) est alors ajoutée : on ne reste jamais coincé.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float DropChance = 0.f;

	/** Chance qu'une branche optionnelle (trésor, cul-de-sac) soit un étage au-dessus : il faut grimper pour l'atteindre. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float ClimbBranchChance = 0.f;

	/** Tags exigés en plus de Room.Function.Objective (ex. Room.Objective.Prison pour un sauvetage). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (Categories = "Room"))
	FGameplayTagContainer ObjectiveTags;

	/** Le kit a des salles au trésor (sinon les branches de trésor finissent en cul-de-sac). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	bool bHasTreasureRooms = true;

	/** Le kit a des salles de clé (sinon une salle ordinaire porte la clé). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	bool bHasKeyRooms = true;

	/** Budget du placement par backtracking avant d'abandonner cette tentative. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	int32 MaxPlacementAttempts = 20000;
};

/**
 * Graphe logique du donjon : aucune géométrie ici. Docs/Design/Donjons.md, § 4.
 * Un arbre (Parent), plus les liaisons trouvées au placement (Links : boucles de retour et
 * raccourcis cachés). Garantit que le donjon est résoluble depuis la racine : chaque clé est
 * accessible avant sa serrure, et aucune escalade n'est exigée. L'entrée, posée plus tard, est
 * revérifiée par FDungeonValidation (aller et retour).
 */
USTRUCT(BlueprintType)
struct RPGDUNGEONGEN_API FDungeonGraph
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	TArray<FDungeonNode> Nodes;

	/** Noeud Objectif (INDEX_NONE si le graphe est vide). */
	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	int32 ObjectiveNode = INDEX_NONE;

	/** Nombre de noeuds du chemin principal, objectif compris. */
	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	int32 MainPathNodes = 0;

	/** Liaisons hors de l'arbre (remplies par le placement et le générateur). */
	UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
	TArray<FDungeonLink> Links;

	TArray<int32> GetChildren(int32 NodeId) const;

	/** Tous les voisins, sans tenir compte du sens : parent, enfants et Links. */
	TArray<int32> GetNeighbors(int32 NodeId) const;

	/** Pas possibles depuis ce noeud, avec leur serrure et leur sens (chute ou escalade). */
	TArray<FDungeonStep> GetSteps(int32 NodeId) const;

	/** Serrures entre la racine et ce noeud, dans l'arbre. */
	TArray<int32> GetLocksFromRoot(int32 NodeId) const;

	static bool IsRoomRole(EDungeonNodeRole Role);

	static FDungeonGraph Build(const FDungeonGenParams& Params, FRandomStream& Stream);

private:
	int32 AddNode(EDungeonNodeRole Role, int32 Parent, bool bOnMainPath, const FDungeonGenParams& Params);
	/** Ajoute un chemin de Length noeuds après AttachTo, terminé par EndRole ; insère les couloirs entre deux salles. */
	int32 AddPath(int32 AttachTo, int32 Length, EDungeonNodeRole EndRole, bool bOnMainPath, const FDungeonGenParams& Params, FRandomStream& Stream, TArray<int32>* OutPath);
};
