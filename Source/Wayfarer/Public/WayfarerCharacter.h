#pragma once

#include "CoreMinimal.h"
#include "RPGCharacterBase.h"
#include "WayfarerCharacter.generated.h"

class UCameraComponent;
class UInputAction;
class UInputMappingContext;
struct FInputActionValue;

/**
 * Joueur en vue à la première personne.
 * Les assets d'entrée (Input Actions + Mapping Context) se règlent dans un Blueprint enfant.
 * Montre la progression par l'usage : courir entraîne l'Athlétisme, sauter entraîne le Saut.
 */
UCLASS()
class WAYFARER_API AWayfarerCharacter : public ARPGCharacterBase
{
	GENERATED_BODY()

public:
	AWayfarerCharacter();

	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PawnClientRestart() override;
	virtual void OnJumped_Implementation() override;

protected:
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void Interact();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> FirstPersonCamera;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> InteractAction;

	UPROPERTY(EditDefaultsOnly, Category = "Interaction")
	float InteractionDistance = 250.f;

	/** Distance parcourue au sol (cm) pour un "usage" d'Athlétisme. */
	UPROPERTY(EditDefaultsOnly, Category = "Skills")
	float AthleticsDistancePerUse = 2000.f;

private:
	float DistanceSinceAthleticsUse = 0.f;
	FVector LastLocation = FVector::ZeroVector;
};
