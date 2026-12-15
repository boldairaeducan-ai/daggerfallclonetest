#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "WayfarerGameInstance.generated.h"

UCLASS()
class WAYFARER_API UWayfarerGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	/**
	 * Nouvelle partie : seed, brouillard remis à zéro, modifications effacées,
	 * puis arrivée au lieu de départ de la carte. Seed 0 = aléatoire.
	 * bOpenLevel = false : construire le lieu dans le niveau courant (lancement direct en PIE).
	 */
	UFUNCTION(BlueprintCallable, Category = "Game")
	void StartNewGame(int32 Seed = 0, bool bOpenLevel = true);
};
