#include "WorldDeltaSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(WorldDeltaSubsystem)

void UWorldDeltaSubsystem::RecordDelta(const FGuid& EntityId, const FWorldDelta& Delta)
{
	if (EntityId.IsValid())
	{
		Deltas.Add(EntityId, Delta);
	}
}

bool UWorldDeltaSubsystem::GetDelta(const FGuid& EntityId, FWorldDelta& OutDelta) const
{
	if (const FWorldDelta* Found = Deltas.Find(EntityId))
	{
		OutDelta = *Found;
		return true;
	}
	return false;
}

void UWorldDeltaSubsystem::ClearDelta(const FGuid& EntityId)
{
	Deltas.Remove(EntityId);
}
