#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RPGSaveable.h"
#include "JusticeSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnBountyChanged, FGameplayTag, RegionFaction, int32, NewBounty);

USTRUCT(BlueprintType)
struct RPGWORLD_API FJusticeVerdict
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Justice")
	bool bAcquitted = false;

	/** Amende à prélever par le code de jeu (l'inventaire n'est pas géré ici). */
	UPROPERTY(BlueprintReadOnly, Category = "Justice")
	int32 Fine = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Justice")
	int32 JailDays = 0;
};

/**
 * Crimes, primes par région et procès.
 * Un crime sans témoin ne crée pas de prime (mais le code de jeu peut le noter pour plus tard).
 */
UCLASS()
class RPGWORLD_API UJusticeSubsystem : public UGameInstanceSubsystem, public IRPGSaveable
{
	GENERATED_BODY()

public:
	UJusticeSubsystem();

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	UFUNCTION(BlueprintCallable, Category = "Justice")
	void ReportCrime(FGameplayTag Crime, FGameplayTag RegionFaction, bool bWitnessed, int32 StolenValue = 0);

	UFUNCTION(BlueprintPure, Category = "Justice")
	int32 GetBounty(FGameplayTag RegionFaction) const;

	UFUNCTION(BlueprintCallable, Category = "Justice")
	void ClearBounty(FGameplayTag RegionFaction);

	/**
	 * Procès après arrestation. Plaider coupable donne l'amende sans prison.
	 * Plaider non coupable : chance d'acquittement selon la compétence sociale (0-100),
	 * sinon peine aggravée. La prison fait avancer l'horloge.
	 */
	UFUNCTION(BlueprintCallable, Category = "Justice")
	FJusticeVerdict ResolveArrest(FGameplayTag RegionFaction, bool bPleadGuilty, int32 SocialSkillLevel);

	/** Amende de base par type de crime. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Justice")
	TMap<FGameplayTag, int32> BaseFines;

	/** Points de réputation régionale perdus par tranche de 100 de prime. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Justice")
	int32 ReputationLossPer100 = 2;

	UPROPERTY(BlueprintAssignable, Category = "Justice")
	FOnBountyChanged OnBountyChanged;

	// IRPGSaveable
	virtual FName GetSaveKey() const override { return TEXT("Justice"); }

private:
	void SetBounty(FGameplayTag RegionFaction, int32 Value);

	UPROPERTY(SaveGame)
	TMap<FGameplayTag, int32> Bounties;
};
