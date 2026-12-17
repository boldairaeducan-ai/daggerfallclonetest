#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QuestTypes.h"
#include "WayfarerInteractable.h"
#include "QuestCaptive.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;

/**
 * Captif d'une quête de sauvetage, posé sur l'emplacement d'objectif du donjon.
 * L'utiliser (E) le libère : l'objectif est atteint, il regagne la surface seul.
 * Disparaît de lui-même si sa quête n'est plus en cours.
 */
UCLASS()
class WAYFARER_API AQuestCaptive : public AActor, public IWayfarerInteractable
{
	GENERATED_BODY()

public:
	AQuestCaptive();

	void InitCaptive(const FGuid& InQuestId, const FText& InDisplayName);

	UFUNCTION(BlueprintPure, Category = "Quest")
	const FGuid& GetQuestId() const { return QuestId; }

	// IWayfarerInteractable
	virtual void Interact_Implementation(APawn* InstigatorPawn) override;
	virtual FText GetInteractionText_Implementation() const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Libéré : à surcharger en Blueprint (animation, chaînes qui tombent...). L'acteur disparaît ensuite. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Quest")
	void OnFreed(APawn* Rescuer);

	UPROPERTY(VisibleAnywhere, Category = "Quest")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, Category = "Quest")
	TObjectPtr<UTextRenderComponent> Label;

private:
	UFUNCTION()
	void HandleQuestEnded(const FQuestInstance& Quest);

	FGuid QuestId;
	FText DisplayName;
};
