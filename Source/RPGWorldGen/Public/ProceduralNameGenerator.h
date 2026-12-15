#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"

/** Noms générés par syllabes. Toujours appelé avec un stream déterministe. */
struct RPGWORLDGEN_API FProceduralNameGenerator
{
	static FString MakePlaceName(FRandomStream& Stream);
	static FString MakeRegionName(FRandomStream& Stream);
	static FString MakePersonName(FRandomStream& Stream);
	static FString MakeDungeonName(FRandomStream& Stream);
	static FString MakeTempleName(FRandomStream& Stream);
};
