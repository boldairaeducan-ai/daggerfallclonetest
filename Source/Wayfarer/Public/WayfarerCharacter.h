#pragma once

#include "CoreMinimal.h"
#include "RPGCharacterBase.h"
#include "WayfarerDialogue.h"
#include "WayfarerCharacter.generated.h"

class AWayfarerNPC;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class UInventoryComponent;
struct FInputActionValue;

/** Message court affiché à l'écran (objet ramassé, quête terminée...). */
USTRUCT()
struct FWayfarerScreenMessage
{
	GENERATED_BODY()

	UPROPERTY()
	FText Text;

	double ExpireTime = 0.0;
};

/**
 * Joueur en vue à la première personne.
 * Contrôles : ZQSD/WASD, souris, Espace, E (utiliser / parler), 1-4 (réponses), J (journal),
 * I (inventaire), Échap (quitter le dialogue). Les entrées sont créées en code si aucun
 * asset n'est renseigné : aucun Input Action à créer pour le MVP.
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

	UFUNCTION(BlueprintPure, Category = "Inventory")
	UInventoryComponent* GetInventory() const { return Inventory; }

	/** Acteur utilisable dans le viseur (PNJ, objet...), ou nul. */
	AActor* FindInteractable() const;

	// --- Dialogue ----------------------------------------------------------

	void StartDialogue(AWayfarerNPC* Partner, const FDialogueLine& Line);
	void ChooseDialogueOption(int32 Index);
	void EndDialogue();

	bool IsInDialogue() const { return DialoguePartner.IsValid(); }
	const FDialogueLine& GetDialogueLine() const { return DialogueLine; }

	// --- Interface ---------------------------------------------------------

	UFUNCTION(BlueprintCallable, Category = "UI")
	void ShowMessage(const FText& Text, float Duration = 4.f);

	const TArray<FWayfarerScreenMessage>& GetMessages() const { return Messages; }
	bool IsJournalOpen() const { return bJournalOpen; }
	bool IsInventoryOpen() const { return bInventoryOpen; }

protected:
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void Interact();
	void ToggleJournal();
	void ToggleInventory();
	void Choose1() { ChooseDialogueOption(0); }
	void Choose2() { ChooseDialogueOption(1); }
	void Choose3() { ChooseDialogueOption(2); }
	void Choose4() { ChooseDialogueOption(3); }

	/** Crée les actions et le mapping par défaut pour celles qui ne sont pas renseignées. */
	void CreateDefaultInput();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> FirstPersonCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory")
	TObjectPtr<UInventoryComponent> Inventory;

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

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> JournalAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> InventoryAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> CloseAction;

	/** Réponses de dialogue 1 à 4. */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TArray<TObjectPtr<UInputAction>> ChoiceActions;

	UPROPERTY(EditDefaultsOnly, Category = "Interaction")
	float InteractionDistance = 250.f;

	/** Au-delà, le dialogue se ferme. */
	UPROPERTY(EditDefaultsOnly, Category = "Interaction")
	float DialogueMaxDistance = 400.f;

	/** Distance parcourue au sol (cm) pour un "usage" d'Athlétisme. */
	UPROPERTY(EditDefaultsOnly, Category = "Skills")
	float AthleticsDistancePerUse = 2000.f;

private:
	float DistanceSinceAthleticsUse = 0.f;
	FVector LastLocation = FVector::ZeroVector;

	TWeakObjectPtr<AWayfarerNPC> DialoguePartner;
	FDialogueLine DialogueLine;

	UPROPERTY(Transient)
	TArray<FWayfarerScreenMessage> Messages;

	bool bJournalOpen = false;
	bool bInventoryOpen = false;
};
