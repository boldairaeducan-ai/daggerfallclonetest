#include "WayfarerGameMode.h"

#include "WayfarerCharacter.h"
#include "WayfarerGameInstance.h"
#include "WorldGenSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(WayfarerGameMode)

AWayfarerGameMode::AWayfarerGameMode()
{
	DefaultPawnClass = AWayfarerCharacter::StaticClass();
}

void AWayfarerGameMode::StartPlay()
{
	// Lancement direct d'une carte (PIE) sans passer par le menu : on génère un monde.
	UWayfarerGameInstance* GameInstance = GetGameInstance<UWayfarerGameInstance>();
	const UWorldGenSubsystem* WorldGen = GameInstance ? GameInstance->GetSubsystem<UWorldGenSubsystem>() : nullptr;
	if (GameInstance && WorldGen && !WorldGen->IsWorldGenerated())
	{
		GameInstance->StartNewGame(0);
	}

	Super::StartPlay();
}
