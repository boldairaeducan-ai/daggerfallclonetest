#include "WorldDeltaSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(WorldDeltaSubsystem)

void UWorldDeltaSubsystem::RecordDelta(FName Scope, const FGuid& EntityId, const FWorldDelta& Delta)
{
	if (EntityId.IsValid())
	{
		Scopes.FindOrAdd(Scope).Deltas.Add(EntityId, Delta);
	}
}

bool UWorldDeltaSubsystem::GetDelta(FName Scope, const FGuid& EntityId, FWorldDelta& OutDelta) const
{
	const FWorldDeltaScope* Found = Scopes.Find(Scope);
	const FWorldDelta* Delta = Found ? Found->Deltas.Find(EntityId) : nullptr;
	if (Delta)
	{
		OutDelta = *Delta;
		return true;
	}
	return false;
}

void UWorldDeltaSubsystem::ClearDelta(FName Scope, const FGuid& EntityId)
{
	if (FWorldDeltaScope* Found = Scopes.Find(Scope))
	{
		Found->Deltas.Remove(EntityId);
	}
}
