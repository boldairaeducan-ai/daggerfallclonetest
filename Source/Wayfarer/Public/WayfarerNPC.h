#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "QuestTypes.h"
#include "WayfarerDialogue.h"
#include "WayfarerInteractable.h"
#include "WayfarerNPC.generated.h"

class AQuestItemPickup;
class AWayfarerCharacter;
class UCapsuleComponent;
class UQuestTemplate;
class UStaticMeshComponent;
class UTextRenderComponent;

/**
 * PNJ donneur de quêtes (MVP).
 * - Appartient à une faction : c'est elle qui gagne de la réputation quand la quête réussit.
 * - Sans quête en cours, il en propose une, tirée au hasard parmi QuestTemplates.
 *   Le donjon cité est pris parmi les donjons de la région du lieu actuel.
 * - Quand le joueur accepte, l'objet demandé apparaît sur un des ItemSpawnPoints.
 * - Quand le joueur revient avec l'objet, la quête est validée et les récompenses données.
 * Corps provisoire (formes de base du moteur) : à remplacer par un vrai personnage.
 */
UCLASS()
class WAYFARER_API AWayfarerNPC : public AActor, public IWayfarerInteractable
{
	GENERATED_BODY()

public:
	AWayfarerNPC();

	/** Identifiant stable : c'est à ce PNJ qu'on rend la quête. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC")
	FName NpcId = TEXT("Npc_QuestGiver");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC", meta = (Categories = "Faction"))
	FGameplayTag Faction;

	/** Modèles de quête que ce PNJ peut donner. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Quests")
	TArray<TObjectPtr<UQuestTemplate>> QuestTemplates;

	/** Lieu du PNJ sur la carte. Vide : le lieu où se trouve le joueur. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Quests")
	FName LocationId;

	/** Où l'objet de quête peut apparaître (repère du PNJ). Vide : 8 m devant lui. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Quests", meta = (MakeEditWidget = true))
	TArray<FVector> ItemSpawnPoints;

	UPROPERTY(EditAnywhere, Category = "NPC|Quests")
	TSubclassOf<AQuestItemPickup> PickupClass;

	/**
	 * Niveau de test sans donjon jouable : l'objet de quête apparaît près du PNJ (ItemSpawnPoints).
	 * Faux en jeu : l'objet est posé dans le donjon visé (UWayfarerQuestTargets).
	 */
	UPROPERTY(EditAnywhere, Category = "NPC|Quests")
	bool bSpawnQuestItemNearGiver = false;

	// IWayfarerInteractable
	virtual void Interact_Implementation(APawn* InstigatorPawn) override;
	virtual FText GetInteractionText_Implementation() const override;

	/** Le joueur a choisi une réponse. Renvoie la réplique suivante ; faux pour fermer le dialogue. */
	bool HandleDialogueChoice(AWayfarerCharacter* Player, FName Action, FDialogueLine& OutNext);

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "NPC")
	TObjectPtr<UCapsuleComponent> Capsule;

	UPROPERTY(VisibleAnywhere, Category = "NPC")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, Category = "NPC")
	TObjectPtr<UStaticMeshComponent> Head;

	UPROPERTY(VisibleAnywhere, Category = "NPC")
	TObjectPtr<UTextRenderComponent> NameLabel;

private:
	FDialogueLine BuildGreeting(AWayfarerCharacter* Player);
	FDialogueLine MakeLine(const FText& Text) const;
	FText GetFactionName() const;
	FName ResolveLocationId() const;

	bool PrepareOffer();
	/** Faux si le donjon de l'offre a été pris par une autre quête entre-temps. */
	bool AcceptOffer(AWayfarerCharacter* Player);
	FDialogueLine CompleteQuest(AWayfarerCharacter* Player, const FQuestInstance& Quest);

	/** Fait apparaître les objets des quêtes en cours qui ne sont ni au sol ni dans l'inventaire (chargement). */
	void RestoreQuestItems();
	void SpawnQuestItem(const FQuestInstance& Quest, const FQuestSlotBinding& Item);

	/** Offre affichée au joueur, pas encore acceptée. */
	FQuestInstance PendingOffer;
	bool bHasPendingOffer = false;
};
