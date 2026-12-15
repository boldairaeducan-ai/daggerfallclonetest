#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QuestTypes.h"
#include "WayfarerInteractable.h"
#include "QuestItemPickup.generated.h"

class URotatingMovementComponent;
class UStaticMeshComponent;
class UTextRenderComponent;

/**
 * Objet de quête posé dans le monde. L'utiliser (E) le met dans l'inventaire.
 * Disparaît de lui-même si sa quête n'est plus en cours.
 */
UCLASS()
class WAYFARER_API AQuestItemPickup : public AActor, public IWayfarerInteractable
{
	GENERATED_BODY()

public:
	AQuestItemPickup();

	void InitItem(const FGuid& InQuestId, FName InItemId, const FText& InDisplayName);

	UFUNCTION(BlueprintPure, Category = "Quest")
	const FGuid& GetQuestId() const { return QuestId; }

	UFUNCTION(BlueprintPure, Category = "Quest")
	FName GetItemId() const { return ItemId; }

	UFUNCTION(BlueprintPure, Category = "Quest")
	const FText& GetDisplayName() const { return DisplayName; }

	// IWayfarerInteractable
	virtual void Interact_Implementation(APawn* InstigatorPawn) override;
	virtual FText GetInteractionText_Implementation() const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, Category = "Quest")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "Quest")
	TObjectPtr<UTextRenderComponent> Label;

	UPROPERTY(VisibleAnywhere, Category = "Quest")
	TObjectPtr<URotatingMovementComponent> Rotation;

private:
	UFUNCTION()
	void HandleQuestEnded(const FQuestInstance& Quest);

	FGuid QuestId;
	FName ItemId;
	FText DisplayName;
};
