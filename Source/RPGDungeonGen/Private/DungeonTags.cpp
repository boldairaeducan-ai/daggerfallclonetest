#include "DungeonTags.h"

namespace DungeonTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Kind,               "Room.Kind",               "Forme de la pièce");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Kind_Corridor,      "Room.Kind.Corridor",      "Couloir droit ou coude (2 ouvertures)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Kind_Junction,      "Room.Kind.Junction",      "Jonction en T ou carrefour (3-4 ouvertures)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Kind_Stairs,        "Room.Kind.Stairs",        "Escalier, puits : change d'étage");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Kind_Room,          "Room.Kind.Room",          "Salle ordinaire");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Function,           "Room.Function",           "Pièce à rôle particulier");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Function_Entrance,  "Room.Function.Entrance",  "Pièce d'entrée (escalier vers la surface), posée sur une ouverture Entry");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Function_Objective, "Room.Function.Objective", "Salle d'objectif de quête");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Function_Treasure,  "Room.Function.Treasure",  "Salle au trésor (fin de branche)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Function_Key,       "Room.Function.Key",       "Salle de clé (fin de branche-clé)");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Objective_Relic,    "Room.Objective.Relic",    "Objectif : objet à retrouver");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Objective_Lair,     "Room.Objective.Lair",     "Objectif : ennemi à éliminer");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Objective_Prison,   "Room.Objective.Prison",   "Objectif : captif à libérer");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Shape_Corner,       "Room.Shape.Corner",       "Coude à 90°");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Size_Small,         "Room.Size.Small",         "Petite salle");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Size_Medium,        "Room.Size.Medium",        "Salle moyenne");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Size_Large,         "Room.Size.Large",         "Grande salle");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Water,              "Room.Water",              "Salle inondée (nage)");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Style,              "Room.Style",              "Style du kit (Room.Style.Crypt...)");
}
