#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RPGSaveable.h"
#include "WorldDeltaSubsystem.generated.h"

UENUM(BlueprintType)
enum class EWorldDeltaType : uint8
{
	Destroyed,
	Looted,
	Opened,
	Moved,
	Custom
};

USTRUCT(BlueprintType)
struct RPGSAVE_API FWorldDelta
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Delta")
	EWorldDeltaType Type = EWorldDeltaType::Custom;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Delta")
	FTransform Transform;

	/** Données libres (ex. contenu restant d'un coffre, en JSON). */
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Delta")
	FString Payload;
};

/**
 * Modifications du joueur sur un monde généré : coffre vidé, PNJ tué, porte ouverte...
 * Chaque entité générée a un identifiant stable (FRPGSeed::MakeStableId) : à la
 * régénération, on réapplique ses modifications.
 */
UCLASS()
class RPGSAVE_API UWorldDeltaSubsystem : public UGameInstanceSubsystem, public IRPGSaveable
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "WorldDelta")
	void RecordDelta(const FGuid& EntityId, const FWorldDelta& Delta);

	UFUNCTION(BlueprintPure, Category = "WorldDelta")
	bool GetDelta(const FGuid& EntityId, FWorldDelta& OutDelta) const;

	UFUNCTION(BlueprintCallable, Category = "WorldDelta")
	void ClearDelta(const FGuid& EntityId);

	UFUNCTION(BlueprintCallable, Category = "WorldDelta")
	void ClearAll() { Deltas.Reset(); }

	// IRPGSaveable
	virtual FName GetSaveKey() const override { return TEXT("WorldDeltas"); }

private:
	UPROPERTY(SaveGame)
	TMap<FGuid, FWorldDelta> Deltas;
};
