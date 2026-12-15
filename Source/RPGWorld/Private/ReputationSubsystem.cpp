#include "ReputationSubsystem.h"

#include "Engine/AssetManager.h"
#include "FactionDefinition.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(ReputationSubsystem)

void UReputationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (!UAssetManager::IsInitialized())
	{
		return;
	}

	UAssetManager& AssetManager = UAssetManager::Get();
	TArray<FPrimaryAssetId> FactionIds;
	AssetManager.GetPrimaryAssetIdList(UFactionDefinition::GetAssetType(), FactionIds);

	// Les définitions de factions sont petites : un chargement synchrone suffit.
	for (const FPrimaryAssetId& Id : FactionIds)
	{
		if (const UFactionDefinition* Faction = Cast<UFactionDefinition>(AssetManager.GetPrimaryAssetPath(Id).TryLoad()))
		{
			RegisterFaction(Faction);
		}
	}
}

void UReputationSubsystem::RegisterFaction(const UFactionDefinition* Faction)
{
	if (Faction && Faction->FactionTag.IsValid())
	{
		Factions.Add(Faction->FactionTag, Faction);
	}
}

const UFactionDefinition* UReputationSubsystem::GetFaction(FGameplayTag Faction) const
{
	const TObjectPtr<const UFactionDefinition>* Found = Factions.Find(Faction);
	return Found ? Found->Get() : nullptr;
}

int32 UReputationSubsystem::GetReputation(FGameplayTag Faction) const
{
	if (const int32* Value = Reputation.Find(Faction))
	{
		return *Value;
	}
	const UFactionDefinition* Definition = GetFaction(Faction);
	return Definition ? Definition->StartingReputation : 0;
}

void UReputationSubsystem::SetReputationInternal(FGameplayTag Faction, int32 NewValue)
{
	NewValue = FMath::Clamp(NewValue, MinReputation, MaxReputation);
	if (GetReputation(Faction) != NewValue || !Reputation.Contains(Faction))
	{
		Reputation.Add(Faction, NewValue);
		OnReputationChanged.Broadcast(Faction, NewValue);
	}
}

void UReputationSubsystem::ModifyReputation(FGameplayTag Faction, int32 Delta, bool bPropagate)
{
	if (!Faction.IsValid() || Delta == 0)
	{
		return;
	}

	SetReputationInternal(Faction, GetReputation(Faction) + Delta);

	const UFactionDefinition* Definition = GetFaction(Faction);
	if (!bPropagate || !Definition)
	{
		return;
	}

	// Un seul niveau de propagation : pas de réaction en chaîne.
	const int32 AllyDelta = FMath::RoundToInt32(Delta * Definition->AllyPropagation);
	if (AllyDelta != 0)
	{
		for (const FGameplayTag& Ally : Definition->Allies)
		{
			SetReputationInternal(Ally, GetReputation(Ally) + AllyDelta);
		}
	}

	const int32 EnemyDelta = -FMath::RoundToInt32(Delta * Definition->EnemyPropagation);
	if (EnemyDelta != 0)
	{
		for (const FGameplayTag& Enemy : Definition->Enemies)
		{
			SetReputationInternal(Enemy, GetReputation(Enemy) + EnemyDelta);
		}
	}
}

int32 UReputationSubsystem::GetRankIndex(FGameplayTag Faction) const
{
	const UFactionDefinition* Definition = GetFaction(Faction);
	if (!Definition)
	{
		return INDEX_NONE;
	}

	const int32 Value = GetReputation(Faction);
	int32 Result = INDEX_NONE;
	for (int32 Index = 0; Index < Definition->Ranks.Num(); ++Index)
	{
		if (Value >= Definition->Ranks[Index].MinReputation)
		{
			Result = Index;
		}
	}
	return Result;
}

FText UReputationSubsystem::GetRankTitle(FGameplayTag Faction) const
{
	const int32 RankIndex = GetRankIndex(Faction);
	const UFactionDefinition* Definition = GetFaction(Faction);
	return (Definition && Definition->Ranks.IsValidIndex(RankIndex)) ? Definition->Ranks[RankIndex].Title : FText::GetEmpty();
}
