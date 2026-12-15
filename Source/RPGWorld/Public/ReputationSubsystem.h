#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RPGSaveable.h"
#include "ReputationSubsystem.generated.h"

class UFactionDefinition;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnReputationChanged, FGameplayTag, Faction, int32, NewValue);

/**
 * Réputation du joueur auprès de chaque faction (-100..100).
 * Les factions sont chargées depuis l'Asset Manager (type "Faction", dossier /Game/Data/Factions).
 */
UCLASS()
class RPGWORLD_API UReputationSubsystem : public UGameInstanceSubsystem, public IRPGSaveable
{
	GENERATED_BODY()

public:
	static constexpr int32 MinReputation = -100;
	static constexpr int32 MaxReputation = 100;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Enregistre une faction à la main (tests, factions générées). */
	void RegisterFaction(const UFactionDefinition* Faction);

	UFUNCTION(BlueprintPure, Category = "Reputation")
	const UFactionDefinition* GetFaction(FGameplayTag Faction) const;

	UFUNCTION(BlueprintPure, Category = "Reputation")
	int32 GetReputation(FGameplayTag Faction) const;

	/** Modifie la réputation ; propage une fraction aux alliés (même sens) et aux ennemis (sens inverse). */
	UFUNCTION(BlueprintCallable, Category = "Reputation")
	void ModifyReputation(FGameplayTag Faction, int32 Delta, bool bPropagate = true);

	/** Index du rang atteint, ou -1 si aucun. */
	UFUNCTION(BlueprintPure, Category = "Reputation")
	int32 GetRankIndex(FGameplayTag Faction) const;

	UFUNCTION(BlueprintPure, Category = "Reputation")
	FText GetRankTitle(FGameplayTag Faction) const;

	UPROPERTY(BlueprintAssignable, Category = "Reputation")
	FOnReputationChanged OnReputationChanged;

	// IRPGSaveable
	virtual FName GetSaveKey() const override { return TEXT("Reputation"); }

private:
	void SetReputationInternal(FGameplayTag Faction, int32 NewValue);

	UPROPERTY(SaveGame)
	TMap<FGameplayTag, int32> Reputation;

	UPROPERTY(Transient)
	TMap<FGameplayTag, TObjectPtr<const UFactionDefinition>> Factions;
};
