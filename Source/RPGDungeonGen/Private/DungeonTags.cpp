#include "DungeonTags.h"

namespace DungeonTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Room_Entrance,  "Room.Entrance",  "Salle d'entrée (sortie vers l'extérieur)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Room_Objective, "Room.Objective", "Salle d'objectif générique");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Room_Corridor,  "Room.Corridor",  "Couloir");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Room_Treasure,  "Room.Treasure",  "Salle au trésor");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Room_Vertical,  "Room.Vertical",  "Puits, escaliers : change d'étage");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Room_Water,     "Room.Water",     "Salle inondée (nage)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Room_Prison,    "Room.Prison",    "Cellules (quêtes de sauvetage)");
}
