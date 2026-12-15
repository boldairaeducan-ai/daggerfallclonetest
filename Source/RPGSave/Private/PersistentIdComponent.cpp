#include "PersistentIdComponent.h"

#include "Engine/GameInstance.h"
#include "GameFramework/Actor.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(PersistentIdComponent)

UPersistentIdComponent::UPersistentIdComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

UWorldDeltaSubsystem* UPersistentIdComponent::GetDeltas() const
{
	const UGameInstance* GameInstance = GetOwner() ? GetOwner()->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UWorldDeltaSubsystem>() : nullptr;
}

void UPersistentIdComponent::BeginPlay()
{
	Super::BeginPlay();

	if (!StableId.IsValid())
	{
		for (const FName& Tag : GetOwner()->Tags)
		{
			FGuid Parsed;
			if (FGuid::Parse(Tag.ToString(), Parsed))
			{
				StableId = Parsed;
				break;
			}
		}
	}

	const UWorldDeltaSubsystem* Deltas = GetDeltas();
	if (Deltas && Scope.IsNone())
	{
		Scope = Deltas->GetActiveScope();
	}
	FWorldDelta Delta;
	if (!Deltas || !Deltas->GetDelta(Scope, StableId, Delta))
	{
		return;
	}

	switch (Delta.Type)
	{
	case EWorldDeltaType::Destroyed:
		GetOwner()->Destroy();
		return;
	case EWorldDeltaType::Moved:
		GetOwner()->SetActorTransform(Delta.Transform, false, nullptr, ETeleportType::TeleportPhysics);
		break;
	default:
		break;
	}
	OnDeltaRestored.Broadcast(Delta);
}

void UPersistentIdComponent::MarkDestroyed()
{
	MarkState(EWorldDeltaType::Destroyed, FString());
}

void UPersistentIdComponent::MarkMoved()
{
	if (UWorldDeltaSubsystem* Deltas = GetDeltas())
	{
		FWorldDelta Delta;
		Delta.Type = EWorldDeltaType::Moved;
		Delta.Transform = GetOwner()->GetActorTransform();
		Deltas->RecordDelta(Scope, StableId, Delta);
	}
}

void UPersistentIdComponent::MarkState(EWorldDeltaType Type, const FString& Payload)
{
	if (UWorldDeltaSubsystem* Deltas = GetDeltas())
	{
		FWorldDelta Delta;
		Delta.Type = Type;
		Delta.Transform = GetOwner()->GetActorTransform();
		Delta.Payload = Payload;
		Deltas->RecordDelta(Scope, StableId, Delta);
	}
}
