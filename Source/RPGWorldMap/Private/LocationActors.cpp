#include "LocationActors.h"

#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "DungeonGenerator.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "LocationSubsystem.h"
#include "WorldMapSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(LocationActors)

namespace
{
	bool IsPlayerPawn(const AActor* Actor)
	{
		const APawn* Pawn = Cast<APawn>(Actor);
		return Pawn && Pawn->IsPlayerControlled();
	}

	void TeleportPawn(APawn* Pawn, const FTransform& Target)
	{
		Pawn->TeleportTo(Target.GetLocation(), Target.Rotator());
		if (AController* Controller = Pawn->GetController())
		{
			Controller->SetControlRotation(Target.Rotator());
		}
	}
}

// --- ALocationEntrance --------------------------------------------------------

ALocationEntrance::ALocationEntrance()
{
	PrimaryActorTick.bCanEverTick = false;
	DiscoveryTrigger = CreateDefaultSubobject<USphereComponent>(TEXT("DiscoveryTrigger"));
	DiscoveryTrigger->InitSphereRadius(1500.f);
	DiscoveryTrigger->SetCollisionProfileName(TEXT("Trigger"));
	RootComponent = DiscoveryTrigger;
}

void ALocationEntrance::NotifyActorBeginOverlap(AActor* OtherActor)
{
	Super::NotifyActorBeginOverlap(OtherActor);
	if (bDiscovered || !IsPlayerPawn(OtherActor))
	{
		return;
	}
	bDiscovered = true;
	if (UWorldMapSubsystem* Map = GetGameInstance()->GetSubsystem<UWorldMapSubsystem>())
	{
		Map->RevealLocation(TargetLocationId);
	}
	OnDiscovered();
}

void ALocationEntrance::Enter()
{
	if (ULocationSubsystem* Locations = GetGameInstance()->GetSubsystem<ULocationSubsystem>())
	{
		Locations->EnterLocation(TargetLocationId);
	}
}

// --- ALocationBoundary --------------------------------------------------------

ALocationBoundary::ALocationBoundary()
{
	PrimaryActorTick.bCanEverTick = false;
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetCollisionProfileName(TEXT("Trigger"));
	Box->SetGenerateOverlapEvents(true);
	RootComponent = Box;
}

void ALocationBoundary::SetBounds(const FBox& Bounds)
{
	SetActorLocation(Bounds.GetCenter());
	Box->SetBoxExtent(Bounds.GetExtent());
}

void ALocationBoundary::NotifyActorEndOverlap(AActor* OtherActor)
{
	Super::NotifyActorEndOverlap(OtherActor);
	if (IsPlayerPawn(OtherActor))
	{
		if (ULocationSubsystem* Locations = GetGameInstance()->GetSubsystem<ULocationSubsystem>())
		{
			Locations->RequestLeave();
		}
	}
}

// --- ADungeonEntrance ---------------------------------------------------------

bool ADungeonEntrance::EnterDungeon(APawn* Pawn)
{
	if (!Pawn || !Dungeon || !Dungeon->AreRoomsLoaded())
	{
		return false;
	}
	TeleportPawn(Pawn, Dungeon->GetEntranceSpawnTransform());
	return true;
}

void ADungeonEntrance::ExitDungeon(APawn* Pawn)
{
	if (Pawn)
	{
		TeleportPawn(Pawn, ReturnTransform);
	}
}
