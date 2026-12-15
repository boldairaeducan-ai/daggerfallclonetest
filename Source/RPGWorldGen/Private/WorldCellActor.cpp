#include "WorldCellActor.h"

#include "Components/SceneComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "RPGSeed.h"
#include "WorldGenSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(WorldCellActor)

AWorldCellActor::AWorldCellActor()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AWorldCellActor::InitializeCell(const FWorldCellInfo& InInfo)
{
	CellInfo = InInfo;
	BuildCell(CellInfo);
}

FRandomStream AWorldCellActor::MakeCellStream(int32 Salt) const
{
	return FRandomStream(static_cast<int32>(FRPGSeed::Mix(static_cast<uint32>(CellInfo.Seed) ^ static_cast<uint32>(Salt))));
}

void AWorldCellActor::BuildCell_Implementation(const FWorldCellInfo& Info)
{
	const UGameInstance* GameInstance = GetGameInstance();
	const UWorldGenSubsystem* WorldGen = GameInstance ? GameInstance->GetSubsystem<UWorldGenSubsystem>() : nullptr;
	if (!WorldGen)
	{
		return;
	}

	for (const int32 LocationIndex : Info.Locations)
	{
		const FWorldLocation& Location = WorldGen->GetLocations()[LocationIndex];
		const TSubclassOf<AActor>* ActorClass = LocationActorClasses.Find(Location.Type);
		if (!ActorClass || !*ActorClass)
		{
			continue;
		}

		const FTransform SpawnTransform(WorldGen->GetLocationWorldPosition(LocationIndex));
		// Spawn différé : le tag (Id du lieu) est posé avant BeginPlay,
		// pour que UPersistentIdComponent (module RPGSave) puisse le lire.
		AActor* Spawned = GetWorld()->SpawnActorDeferred<AActor>(*ActorClass, SpawnTransform, this);
		if (Spawned)
		{
			Spawned->Tags.Add(FName(*Location.Id.ToString(EGuidFormats::DigitsWithHyphens)));
			Spawned->FinishSpawning(SpawnTransform);
			SpawnedActors.Add(Spawned);
		}
	}
}

void AWorldCellActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (AActor* Actor : SpawnedActors)
	{
		if (IsValid(Actor))
		{
			Actor->Destroy();
		}
	}
	SpawnedActors.Reset();
	Super::EndPlay(EndPlayReason);
}
