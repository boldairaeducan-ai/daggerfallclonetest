#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RPGSaveSubsystem.generated.h"

class URPGSaveGame;

/**
 * Sauvegarde / chargement.
 *
 * Sérialise uniquement les propriétés UPROPERTY(SaveGame) de :
 * - tous les sous-systèmes du GameInstance qui implémentent IRPGSaveable ;
 * - le pion du joueur et ses composants qui implémentent IRPGSaveable.
 *
 * Chargement en deux temps :
 *   1. ReadSave(Slot) -> lire LevelName, ouvrir ce niveau (OpenLevel) ;
 *   2. AWayfarerGameMode::StartPlay appelle ApplyPendingSave() puis reconstruit le lieu sauvegardé.
 */
UCLASS()
class RPGSAVE_API URPGSaveSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Save")
	bool SaveToSlot(const FString& SlotName, int32 UserIndex = 0);

	/** Lit le fichier et le garde en attente. Renvoie le niveau à ouvrir (vide si échec). */
	UFUNCTION(BlueprintCallable, Category = "Save")
	FString ReadSave(const FString& SlotName, int32 UserIndex = 0);

	/** Applique la sauvegarde en attente aux sous-systèmes et au joueur. */
	UFUNCTION(BlueprintCallable, Category = "Save")
	bool ApplyPendingSave();

	UFUNCTION(BlueprintPure, Category = "Save")
	bool HasPendingSave() const { return PendingSave != nullptr; }

	UFUNCTION(BlueprintPure, Category = "Save")
	bool DoesSaveExist(const FString& SlotName, int32 UserIndex = 0) const;

	static void SerializeObject(UObject* Object, TArray<uint8>& OutBytes);
	static void DeserializeObject(UObject* Object, const TArray<uint8>& Bytes);

private:
	TArray<UObject*> GatherSubsystemSaveables() const;
	TArray<UObject*> GatherPlayerSaveables() const;

	UPROPERTY(Transient)
	TObjectPtr<URPGSaveGame> PendingSave;
};
