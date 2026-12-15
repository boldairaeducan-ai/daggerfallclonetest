#include "WayfarerGameMode.h"

#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "LocationSubsystem.h"
#include "RPGSaveSubsystem.h"
#include "WayfarerCharacter.h"
#include "WayfarerGameInstance.h"
#include "WayfarerHUD.h"
#include "WorldMapSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(WayfarerGameMode)

AWayfarerGameMode::AWayfarerGameMode()
{
	DefaultPawnClass = AWayfarerCharacter::StaticClass();
	HUDClass = AWayfarerHUD::StaticClass();
}

void AWayfarerGameMode::StartPlay()
{
	UWayfarerGameInstance* GameInstance = GetGameInstance<UWayfarerGameInstance>();
	URPGSaveSubsystem* Save = GameInstance ? GameInstance->GetSubsystem<URPGSaveSubsystem>() : nullptr;
	ULocationSubsystem* Locations = GameInstance ? GameInstance->GetSubsystem<ULocationSubsystem>() : nullptr;
	const UWorldMapSubsystem* Map = GameInstance ? GameInstance->GetSubsystem<UWorldMapSubsystem>() : nullptr;

	// 1) Chargement : restaurer les sous-systèmes avant de générer (le lieu courant est dans la sauvegarde).
	//    Le pion du joueur existe déjà ici : il est créé à la connexion, avant StartPlay.
	const bool bFromSave = Save && Save->HasPendingSave();
	if (bFromSave)
	{
		Save->ApplyPendingSave();
	}
	else if (bAutoStartNewGame && GameInstance && Map && !Map->HasActiveGame())
	{
		GameInstance->StartNewGame(0, /*bOpenLevel*/ false);
	}

	// 2) Construire le lieu, avant le BeginPlay des acteurs : les modifications enregistrées
	//    (UPersistentIdComponent) sont réappliquées au BeginPlay.
	FTransform PlayerStart;
	if (Locations && Locations->BuildPendingLocation(GetWorld(), PlayerStart) && !bFromSave)
	{
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* Controller = It->Get();
			if (APawn* Pawn = Controller ? Controller->GetPawn() : nullptr)
			{
				Pawn->TeleportTo(PlayerStart.GetLocation(), PlayerStart.Rotator());
				Controller->SetControlRotation(PlayerStart.Rotator());
			}
		}
	}

	Super::StartPlay();
}
