#include "WayfarerGameInstance.h"

#include "WorldDeltaSubsystem.h"
#include "WorldGenSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(WayfarerGameInstance)

void UWayfarerGameInstance::StartNewGame(int32 Seed)
{
	if (Seed == 0)
	{
		// Seul endroit où un aléa non déterministe est voulu : le choix de la seed.
		Seed = FMath::RandRange(1, MAX_int32 - 1);
	}

	if (UWorldDeltaSubsystem* Deltas = GetSubsystem<UWorldDeltaSubsystem>())
	{
		Deltas->ClearAll();
	}
	if (UWorldGenSubsystem* WorldGen = GetSubsystem<UWorldGenSubsystem>())
	{
		WorldGen->GenerateWorld(Seed, DefaultWorldParams);
	}
}
