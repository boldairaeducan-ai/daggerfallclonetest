#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "WayfarerGameMode.generated.h"

/**
 * GameMode des lieux (L_Location et niveaux faits main).
 * Au StartPlay : applique la sauvegarde en attente, construit le lieu, place le joueur.
 */
UCLASS()
class WAYFARER_API AWayfarerGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AWayfarerGameMode();

	virtual void StartPlay() override;

	/** Lancement direct d'un niveau en PIE sans partie en cours : en démarrer une. Faux pour le menu. */
	UPROPERTY(EditDefaultsOnly, Category = "Game")
	bool bAutoStartNewGame = true;
};
