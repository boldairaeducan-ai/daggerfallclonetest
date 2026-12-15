#include "InventoryComponent.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(InventoryComponent)

UInventoryComponent::UInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UInventoryComponent::AddItem(FName ItemId, const FText& DisplayName, int32 Count, bool bQuestItem)
{
	if (ItemId.IsNone() || Count <= 0)
	{
		return;
	}
	if (FInventoryItem* Existing = Items.FindByPredicate([ItemId](const FInventoryItem& I) { return I.ItemId == ItemId; }))
	{
		Existing->Count += Count;
	}
	else
	{
		FInventoryItem& Item = Items.AddDefaulted_GetRef();
		Item.ItemId = ItemId;
		Item.DisplayName = DisplayName;
		Item.Count = Count;
		Item.bQuestItem = bQuestItem;
	}
	OnInventoryChanged.Broadcast();
}

bool UInventoryComponent::RemoveItem(FName ItemId, int32 Count)
{
	const int32 Index = Items.IndexOfByPredicate([ItemId](const FInventoryItem& I) { return I.ItemId == ItemId; });
	if (Index == INDEX_NONE || Count <= 0 || Items[Index].Count < Count)
	{
		return false;
	}
	Items[Index].Count -= Count;
	if (Items[Index].Count == 0)
	{
		Items.RemoveAt(Index);
	}
	OnInventoryChanged.Broadcast();
	return true;
}

bool UInventoryComponent::HasItem(FName ItemId, int32 Count) const
{
	const FInventoryItem* Item = Items.FindByPredicate([ItemId](const FInventoryItem& I) { return I.ItemId == ItemId; });
	return Item && Item->Count >= Count;
}

void UInventoryComponent::AddGold(int32 Amount)
{
	if (Amount > 0)
	{
		Gold += Amount;
		OnInventoryChanged.Broadcast();
	}
}

bool UInventoryComponent::SpendGold(int32 Amount)
{
	if (Amount < 0 || Gold < Amount)
	{
		return false;
	}
	Gold -= Amount;
	OnInventoryChanged.Broadcast();
	return true;
}
