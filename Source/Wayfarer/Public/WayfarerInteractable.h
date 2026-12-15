#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "WayfarerInteractable.generated.h"

UINTERFACE(BlueprintType)
class WAYFARER_API UWayfarerInteractable : public UInterface
{
	GENERATED_BODY()
};

/** Portes, coffres, PNJ, leviers... tout ce que le joueur peut "utiliser". */
class WAYFARER_API IWayfarerInteractable
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	void Interact(APawn* InstigatorPawn);

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	FText GetInteractionText() const;
};
