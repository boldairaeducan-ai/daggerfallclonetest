#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "WayfarerGameMode.generated.h"

UCLASS()
class WAYFARER_API AWayfarerGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AWayfarerGameMode();

	virtual void StartPlay() override;
};
