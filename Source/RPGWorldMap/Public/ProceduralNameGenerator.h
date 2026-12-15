#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"

/** Noms générés par syllabes (PNJ, lieux de rencontre). Toujours appelé avec un stream déterministe.
 *  Les lieux de la carte, eux, sont nommés à la main dans UWorldMapDefinition. */
struct RPGWORLDMAP_API FProceduralNameGenerator
{
	static FString MakePlaceName(FRandomStream& Stream);
	static FString MakeRegionName(FRandomStream& Stream);
	static FString MakePersonName(FRandomStream& Stream);
	static FString MakeDungeonName(FRandomStream& Stream);
	static FString MakeTempleName(FRandomStream& Stream);
};
