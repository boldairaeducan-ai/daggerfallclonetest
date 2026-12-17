#pragma once

#include "NativeGameplayTags.h"

/**
 * Tags des modules de salle (Docs/Design/Donjons.md, § 2.2). Ajoutez-en librement (Room.Lava...).
 *
 * - Room.Kind.*      : forme de la pièce. Le graphe demande une forme.
 * - Room.Function.*  : rôle particulier. Une pièce avec une fonction n'est utilisée que par un
 *                      noeud qui demande cette fonction (une salle d'objectif ne sert jamais de
 *                      salle ordinaire).
 * - Room.Objective.* : type de salle d'objectif, selon la quête.
 * - Room.Style.*     : style du kit (Crypt, Cave, Fort...), choisi par le thème.
 */
namespace DungeonTags
{
	RPGDUNGEONGEN_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Kind);
	RPGDUNGEONGEN_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Kind_Corridor);
	RPGDUNGEONGEN_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Kind_Junction);
	RPGDUNGEONGEN_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Kind_Stairs);
	RPGDUNGEONGEN_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Kind_Room);

	RPGDUNGEONGEN_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Function);
	RPGDUNGEONGEN_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Function_Entrance);
	RPGDUNGEONGEN_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Function_Objective);
	RPGDUNGEONGEN_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Function_Treasure);
	RPGDUNGEONGEN_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Function_Key);

	RPGDUNGEONGEN_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Objective_Relic);
	RPGDUNGEONGEN_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Objective_Lair);
	RPGDUNGEONGEN_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Objective_Prison);

	RPGDUNGEONGEN_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Shape_Corner);
	RPGDUNGEONGEN_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Size_Small);
	RPGDUNGEONGEN_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Size_Medium);
	RPGDUNGEONGEN_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Size_Large);
	RPGDUNGEONGEN_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Water);

	RPGDUNGEONGEN_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Style);
}
