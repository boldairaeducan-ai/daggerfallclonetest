#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "WorldGenTypes.h"
#include "WayfarerGameInstance.generated.h"

UCLASS()
class WAYFARER_API UWayfarerGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	/** Paramètres du monde pour une nouvelle partie (régler dans un Blueprint enfant). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "World")
	FWorldGenParams DefaultWorldParams;

	/** Nouvelle partie : génère le monde. Seed 0 = seed aléatoire. */
	UFUNCTION(BlueprintCallable, Category = "World")
	void StartNewGame(int32 Seed = 0);
};
