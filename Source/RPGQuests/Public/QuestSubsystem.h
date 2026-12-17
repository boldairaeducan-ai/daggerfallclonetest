#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "QuestTypes.h"
#include "RPGSaveable.h"
#include "QuestSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnQuestChanged, const FQuestInstance&, Quest);

/**
 * Quêtes générées à partir de modèles : remplit les emplacements avec des entités
 * de la carte, calcule l'échéance selon le temps de trajet, suit les délais via l'horloge du jeu,
 * et applique récompenses / pénalités de réputation.
 */
UCLASS()
class RPGQUESTS_API UQuestSubsystem : public UGameInstanceSubsystem, public IRPGSaveable
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/**
	 * Construit une quête sans l'activer (pour l'afficher au joueur).
	 * QuestSeed : par exemple hash(seed du PNJ, jour courant) pour qu'un PNJ
	 * propose la même quête toute la journée.
	 */
	UFUNCTION(BlueprintCallable, Category = "Quests")
	bool OfferQuest(const UQuestTemplate* Template, FGameplayTag GiverFaction, FName GiverLocationId, int32 QuestSeed, FQuestInstance& OutQuest) const;

	UFUNCTION(BlueprintCallable, Category = "Quests")
	void AcceptQuest(const FQuestInstance& Quest);

	/** Renvoie la récompense en or (l'inventaire est géré par le jeu). */
	UFUNCTION(BlueprintCallable, Category = "Quests")
	int32 CompleteQuest(const FGuid& QuestId);

	UFUNCTION(BlueprintCallable, Category = "Quests")
	void FailQuest(const FGuid& QuestId);

	UFUNCTION(BlueprintCallable, Category = "Quests")
	void AbandonQuest(const FGuid& QuestId);

	UFUNCTION(BlueprintPure, Category = "Quests")
	TArray<FQuestInstance> GetActiveQuests() const;

	/** Quête en cours donnée par ce PNJ. */
	UFUNCTION(BlueprintPure, Category = "Quests")
	bool FindActiveQuestFromGiver(FName GiverId, FQuestInstance& OutQuest) const;

	/** Nombre de quêtes (toutes issues) données par ce PNJ : sert à varier ses offres. */
	UFUNCTION(BlueprintPure, Category = "Quests")
	int32 CountQuestsFromGiver(FName GiverId) const;

	/** Modèle créé à l'exécution (tests) : il n'est pas dans l'Asset Manager. */
	UFUNCTION(BlueprintCallable, Category = "Quests")
	void RegisterTemplate(UQuestTemplate* Template);

	UFUNCTION(BlueprintPure, Category = "Quests")
	UQuestTemplate* GetTemplateById(const FPrimaryAssetId& TemplateId) const { return const_cast<UQuestTemplate*>(GetTemplate(TemplateId)); }

	UFUNCTION(BlueprintPure, Category = "Quests")
	bool FindQuest(const FGuid& QuestId, FQuestInstance& OutQuest) const;

	UFUNCTION(BlueprintPure, Category = "Quests")
	FText GetQuestTitle(const FQuestInstance& Quest) const;

	UFUNCTION(BlueprintPure, Category = "Quests")
	FText GetQuestDescription(const FQuestInstance& Quest) const;

	UFUNCTION(BlueprintPure, Category = "Quests")
	float GetRemainingHours(const FQuestInstance& Quest) const;

	/** Tags de salle d'objectif exigés par les quêtes actives visant ce lieu (ajoutés au contexte du lieu). */
	UFUNCTION(BlueprintPure, Category = "Quests")
	FGameplayTagContainer GetObjectiveTagsForLocation(FName LocationId) const;

	/**
	 * Danger imposé à ce lieu par les quêtes actives qui le visent : celui de la plus difficile.
	 * TODO : une salle d'objectif par quête, chacune avec sa propre difficulté (§ 11.2).
	 */
	UFUNCTION(BlueprintPure, Category = "Quests")
	FLocationDanger GetDangerForLocation(FName LocationId) const;

	UFUNCTION(BlueprintPure, Category = "Quests")
	static FText GetDifficultyDisplayName(EQuestDifficulty Difficulty);

	/** Ce que dit le commanditaire pour annoncer la difficulté. */
	UFUNCTION(BlueprintPure, Category = "Quests")
	FText GetDifficultyTone(const FQuestInstance& Quest) const;

	/** Or promis (multiplicateur de difficulté compris). */
	UFUNCTION(BlueprintPure, Category = "Quests")
	int32 GetGoldReward(const FQuestInstance& Quest) const;

	UPROPERTY(BlueprintAssignable, Category = "Quests")
	FOnQuestChanged OnQuestStarted;

	UPROPERTY(BlueprintAssignable, Category = "Quests")
	FOnQuestChanged OnQuestCompleted;

	UPROPERTY(BlueprintAssignable, Category = "Quests")
	FOnQuestChanged OnQuestFailed;

	// IRPGSaveable
	virtual FName GetSaveKey() const override { return TEXT("Quests"); }

private:
	UFUNCTION()
	void HandleHourChanged(int32 Hour);

	void HandleBuildLocationContext(FLocationContext& Context) const;
	void RevealTargets(const FQuestInstance& Quest) const;

	const UQuestTemplate* GetTemplate(const FPrimaryAssetId& TemplateId) const;
	FQuestInstance* FindActiveQuest(const FGuid& QuestId);
	FText FormatQuestText(const FQuestInstance& Quest, const FText& Format) const;
	int32 GetReputationReward(const FQuestInstance& Quest) const;
	bool PickDifficulty(const UQuestTemplate& Template, FGameplayTag GiverFaction, FRandomStream& Stream, FQuestDifficultyRule& OutRule) const;
	void EndQuest(FQuestInstance& Quest, EQuestState NewState);

	UPROPERTY(SaveGame)
	TArray<FQuestInstance> Quests;

	/** Cache faible : un modèle déchargé par le GC est simplement rechargé. */
	mutable TMap<FPrimaryAssetId, TWeakObjectPtr<const UQuestTemplate>> TemplateCache;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UQuestTemplate>> RuntimeTemplates;

	FDelegateHandle BuildContextHandle;
};
