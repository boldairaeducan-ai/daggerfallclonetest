#pragma once

#include "CoreMinimal.h"

class UDungeonKit;

/**
 * Premier kit de donjon, construit en code (Docs/Design/Donjons.md, § 2.7) : des pièces
 * UShapedRoomModule dont les coques sont posées par AShapedDungeonGenerator. Aucun asset.
 *
 * Couloirs (droit court, droit, long, coude), jonctions (T, carrefour), salles (2 x 2, 3 x 3, en L),
 * trésor, entrée, et trois salles d'objectif : générique (objet), prison (captif), repaire (ennemi).
 * Toutes les ouvertures sont des portes de 2 m ; pas d'escalier ni de trappe pour l'instant.
 */
namespace WayfarerTestDungeon
{
	/** Kit transient (avec ses pièces) dans Outer. Nom : DK_Test. */
	UDungeonKit* BuildKit(UObject* Outer);
}
