#include "LocationGenerator.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "RPGSeed.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(LocationGenerator)

namespace
{
	constexpr uint32 SaltPersistentIds = 0x50494453; // "PIDS"
}

void ULocationGenerator::Build(UWorld* InWorld, const FLocationContext& InContext, FLocationBuildResult& OutResult)
{
	TargetWorld = InWorld;
	Context = InContext;
	PersistentCounter = 0;
	Generate(Context, OutResult);
}

UWorld* ULocationGenerator::GetWorld() const
{
	// Indispensable pour que les nœuds Blueprint (SpawnActor...) fonctionnent dans ce UObject.
	return TargetWorld.Get();
}

void ULocationGenerator::Generate_Implementation(const FLocationContext& InContext, FLocationBuildResult& Result)
{
	Result.PlayerStart = FTransform::Identity;
	Result.PlayableBounds = FBox(FVector(-20000.0, -20000.0, -5000.0), FVector(20000.0, 20000.0, 10000.0));
	BuildGround(InContext, Result.PlayableBounds);
}

FRandomStream ULocationGenerator::MakeStream(int32 Salt) const
{
	return FRPGSeed::MakeStream(Context.Seed, FIntPoint::ZeroValue, static_cast<uint32>(Salt));
}

AActor* ULocationGenerator::SpawnGenerated(TSubclassOf<AActor> ActorClass, const FTransform& Transform, bool bPersistent)
{
	UWorld* World = GetWorld();
	if (!World || !ActorClass)
	{
		return nullptr;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.bDeferConstruction = true;
	AActor* Actor = World->SpawnActor<AActor>(ActorClass, Transform, Params);
	if (!Actor)
	{
		return nullptr;
	}
	if (bPersistent)
	{
		// Tag lu par UPersistentIdComponent au BeginPlay (y compris pour un composant ajouté en Blueprint).
		const FGuid Id = FRPGSeed::MakeStableId(Context.Seed, FIntPoint::ZeroValue, SaltPersistentIds, PersistentCounter++);
		Actor->Tags.Add(FName(*Id.ToString(EGuidFormats::Digits)));
	}
	Actor->FinishSpawning(Transform);
	return Actor;
}

FVector ULocationGenerator::ProjectToGround(const FVector& Location, float TraceHalfHeight) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return Location;
	}
	FHitResult Hit;
	const FVector Start = Location + FVector(0.0, 0.0, TraceHalfHeight);
	const FVector End = Location - FVector(0.0, 0.0, TraceHalfHeight);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(LocationProjectToGround), false);
	return World->LineTraceSingleByChannel(Hit, Start, End, ECC_WorldStatic, Params) ? Hit.ImpactPoint : Location;
}

ULocationGenerator* ULocationGeneratorSet::FindGenerator(ELocationType Type) const
{
	const FLocationGeneratorEntry* Entry = Generators.FindByPredicate([Type](const FLocationGeneratorEntry& E) { return E.Type == Type; });
	return Entry ? Entry->Generator.Get() : nullptr;
}
