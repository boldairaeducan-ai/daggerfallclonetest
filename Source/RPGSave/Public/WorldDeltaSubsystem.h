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

/** Modifications d'un lieu. */
USTRUCT()
struct RPGSAVE_API FWorldDeltaScope
{
	GENERATED_BODY()

	UPROPERTY(SaveGame)
	TMap<FGuid, FWorldDelta> Deltas;
};

/**
 * Modifications du joueur sur les lieux générés : coffre vidé, PNJ tué, porte ouverte...
 * Chaque entité générée a un identifiant stable (FRPGSeed::MakeStableId) : à la
 * régénération du lieu, on réapplique ses modifications.
 *
 * Rangées par lieu (portée) : ULocationSubsystem active la portée du lieu courant,
 * et peut effacer celle d'un lieu temporaire (rencontre en chemin).
 */
UCLASS()
class RPGSAVE_API UWorldDeltaSubsystem : public UGameInstanceSubsystem, public IRPGSaveable
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "WorldDelta")
	void SetActiveScope(FName Scope) { ActiveScope = Scope; }

	UFUNCTION(BlueprintPure, Category = "WorldDelta")
	FName GetActiveScope() const { return ActiveScope; }

	UFUNCTION(BlueprintCallable, Category = "WorldDelta")
	void RecordDelta(FName Scope, const FGuid& EntityId, const FWorldDelta& Delta);

	UFUNCTION(BlueprintPure, Category = "WorldDelta")
	bool GetDelta(FName Scope, const FGuid& EntityId, FWorldDelta& OutDelta) const;

	UFUNCTION(BlueprintCallable, Category = "WorldDelta")
	void ClearDelta(FName Scope, const FGuid& EntityId);

	/** Oublie tout ce qui s'est passé dans un lieu (lieu temporaire, lieu qui se repeuple). */
	UFUNCTION(BlueprintCallable, Category = "WorldDelta")
	void ClearScope(FName Scope) { Scopes.Remove(Scope); }

	UFUNCTION(BlueprintCallable, Category = "WorldDelta")
	void ClearAll() { Scopes.Reset(); }

	// IRPGSaveable
	virtual FName GetSaveKey() const override { return TEXT("WorldDeltas"); }

private:
	UPROPERTY(SaveGame)
	TMap<FName, FWorldDeltaScope> Scopes;

	UPROPERTY(SaveGame)
	FName ActiveScope;
};
