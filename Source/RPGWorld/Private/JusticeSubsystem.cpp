#include "JusticeSubsystem.h"

#include "Engine/GameInstance.h"
#include "GameTimeSubsystem.h"
#include "ReputationSubsystem.h"
#include "RPGWorldTags.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(JusticeSubsystem)

UJusticeSubsystem::UJusticeSubsystem()
{
	BaseFines.Add(RPGWorldTags::Crime_Trespass, 50);
	BaseFines.Add(RPGWorldTags::Crime_Pickpocket, 150);
	BaseFines.Add(RPGWorldTags::Crime_Theft, 200);
	BaseFines.Add(RPGWorldTags::Crime_Assault, 500);
	BaseFines.Add(RPGWorldTags::Crime_Murder, 2000);
}

void UJusticeSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UReputationSubsystem>();
	Collection.InitializeDependency<UGameTimeSubsystem>();
}

void UJusticeSubsystem::ReportCrime(FGameplayTag Crime, FGameplayTag RegionFaction, bool bWitnessed, int32 StolenValue)
{
	if (!bWitnessed || !RegionFaction.IsValid())
	{
		return;
	}

	const int32* BaseFine = BaseFines.Find(Crime);
	const int32 Amount = (BaseFine ? *BaseFine : 100) + FMath::Max(0, StolenValue);
	SetBounty(RegionFaction, GetBounty(RegionFaction) + Amount);

	if (UReputationSubsystem* Reputation = GetGameInstance()->GetSubsystem<UReputationSubsystem>())
	{
		const int32 Loss = FMath::Max(1, Amount * ReputationLossPer100 / 100);
		Reputation->ModifyReputation(RegionFaction, -Loss);
	}
}

int32 UJusticeSubsystem::GetBounty(FGameplayTag RegionFaction) const
{
	const int32* Value = Bounties.Find(RegionFaction);
	return Value ? *Value : 0;
}

void UJusticeSubsystem::ClearBounty(FGameplayTag RegionFaction)
{
	SetBounty(RegionFaction, 0);
}

void UJusticeSubsystem::SetBounty(FGameplayTag RegionFaction, int32 Value)
{
	if (Value <= 0)
	{
		Bounties.Remove(RegionFaction);
		Value = 0;
	}
	else
	{
		Bounties.Add(RegionFaction, Value);
	}
	OnBountyChanged.Broadcast(RegionFaction, Value);
}

FJusticeVerdict UJusticeSubsystem::ResolveArrest(FGameplayTag RegionFaction, bool bPleadGuilty, int32 SocialSkillLevel)
{
	FJusticeVerdict Verdict;
	const int32 Bounty = GetBounty(RegionFaction);

	if (bPleadGuilty)
	{
		Verdict.Fine = Bounty;
	}
	else
	{
		// Le hasard du procès n'a pas besoin d'être déterministe.
		const float AcquitChance = FMath::Clamp(SocialSkillLevel / 150.f, 0.05f, 0.66f);
		if (FMath::FRand() < AcquitChance)
		{
			Verdict.bAcquitted = true;
		}
		else
		{
			Verdict.Fine = FMath::RoundToInt32(Bounty * 1.5f);
			Verdict.JailDays = FMath::Max(1, Bounty / 200);
		}
	}

	ClearBounty(RegionFaction);

	if (Verdict.JailDays > 0)
	{
		if (UGameTimeSubsystem* Time = GetGameInstance()->GetSubsystem<UGameTimeSubsystem>())
		{
			Time->AdvanceTime(Verdict.JailDays * UGameTimeSubsystem::HoursPerDay);
		}
	}
	return Verdict;
}
