#include "WayfarerGameInstance.h"

#include "LocationSubsystem.h"
#include "TravelSubsystem.h"
#include "WorldDeltaSubsystem.h"
#include "WorldMapDefinition.h"
#include "WorldMapSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(WayfarerGameInstance)

void UWayfarerGameInstance::StartNewGame(int32 Seed, bool bOpenLevel)
{
	UWorldMapSubsystem* Map = GetSubsystem<UWorldMapSubsystem>();
	if (!Map || !Map->GetMap())
	{
		return;
	}

	Map->StartNewGame(Seed);
	if (UWorldDeltaSubsystem* Deltas = GetSubsystem<UWorldDeltaSubsystem>())
	{
		Deltas->ClearAll();
	}
	if (UTravelSubsystem* Travel = GetSubsystem<UTravelSubsystem>())
	{
		Travel->CancelInterruptedTravel();
	}
	if (ULocationSubsystem* Locations = GetSubsystem<ULocationSubsystem>())
	{
		Locations->EnterLocation(Map->GetMap()->StartLocation, bOpenLevel);
	}
}
