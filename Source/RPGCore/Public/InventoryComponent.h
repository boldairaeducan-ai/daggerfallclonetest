#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "RPGSaveable.h"
#include "InventoryComponent.generated.h"

USTRUCT(BlueprintType)
struct RPGCORE_API FInventoryItem
{
	GENERATED_BODY()

	/** Identifiant de l'objet (les objets de quête ont un Id propre à leur quête). */
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category = "Inventory")
	FName ItemId;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category = "Inventory")
	FText DisplayName;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category = "Inventory")
	int32 Count = 1;

	/** Objet de quête : ne se vend pas, ne se jette pas. */
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadOnly, Category = "Inventory")
	bool bQuestItem = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnInventoryChanged);

/**
 * Inventaire minimal : de l'or et une liste d'objets empilables.
 * Les objets ne sont pour l'instant qu'un Id et un nom (pas encore de données d'objet).
 */
UCLASS(ClassGroup = (RPG), meta = (BlueprintSpawnableComponent))
class RPGCORE_API UInventoryComponent : public UActorComponent, public IRPGSaveable
{
	GENERATED_BODY()

public:
	UInventoryComponent();

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void AddItem(FName ItemId, const FText& DisplayName, int32 Count = 1, bool bQuestItem = false);

	/** Faux (et rien n'est retiré) s'il n'y en a pas assez. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	bool RemoveItem(FName ItemId, int32 Count = 1);

	UFUNCTION(BlueprintPure, Category = "Inventory")
	bool HasItem(FName ItemId, int32 Count = 1) const;

	UFUNCTION(BlueprintPure, Category = "Inventory")
	const TArray<FInventoryItem>& GetItems() const { return Items; }

	UFUNCTION(BlueprintPure, Category = "Inventory")
	int32 GetGold() const { return Gold; }

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void AddGold(int32 Amount);

	/** Faux (et rien n'est dépensé) si l'or manque. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	bool SpendGold(int32 Amount);

	UPROPERTY(BlueprintAssignable, Category = "Inventory")
	FOnInventoryChanged OnInventoryChanged;

	// IRPGSaveable
	virtual FName GetSaveKey() const override { return TEXT("Inventory"); }

private:
	UPROPERTY(SaveGame)
	TArray<FInventoryItem> Items;

	UPROPERTY(SaveGame)
	int32 Gold = 0;
};
