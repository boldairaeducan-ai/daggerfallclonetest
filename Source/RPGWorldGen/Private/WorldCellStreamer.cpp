#include "WorldCellStreamer.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "WorldCellActor.h"
#include "WorldGenSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(WorldCellStreamer)

AWorldCellStreamer::AWorldCellStreamer()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AWorldCellStreamer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	TimeSinceUpdate += DeltaSeconds;
	if (TimeSinceUpdate < UpdateInterval)
	{
		return;
	}
	TimeSinceUpdate = 0.f;

	const UWorldGenSubsystem* WorldGen = GetGameInstance() ? GetGameInstance()->GetSubsystem<UWorldGenSubsystem>() : nullptr;
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (WorldGen && WorldGen->IsWorldGenerated() && Player)
	{
		UpdateStreaming(WorldGen->WorldToCell(Player->GetActorLocation()));
	}
}

void AWorldCellStreamer::UpdateStreaming(const FIntPoint& Center)
{
	auto ChebyshevDistance = [](const FIntPoint& A, const FIntPoint& B)
	{
		return FMath::Max(FMath::Abs(A.X - B.X), FMath::Abs(A.Y - B.Y));
	};

	// 1) Décharger les cellules trop lointaines.
	for (auto It = LoadedCells.CreateIterator(); It; ++It)
	{
		if (ChebyshevDistance(It.Key(), Center) > UnloadRadius)
		{
			if (IsValid(It.Value()))
			{
				It.Value()->Destroy();
			}
			It.RemoveCurrent();
		}
	}

	// 2) Charger les manquantes, les plus proches d'abord.
	if (!CellActorClass)
	{
		return;
	}
	UWorldGenSubsystem* WorldGen = GetGameInstance()->GetSubsystem<UWorldGenSubsystem>();

	TArray<FIntPoint> Missing;
	for (int32 Y = -LoadRadius; Y <= LoadRadius; ++Y)
	{
		for (int32 X = -LoadRadius; X <= LoadRadius; ++X)
		{
			const FIntPoint Cell = Center + FIntPoint(X, Y);
			if (WorldGen->IsValidCell(Cell) && !LoadedCells.Contains(Cell))
			{
				Missing.Add(Cell);
			}
		}
	}
	Missing.Sort([&](const FIntPoint& A, const FIntPoint& B)
	{
		return (A - Center).SizeSquared() < (B - Center).SizeSquared();
	});

	for (int32 I = 0; I < FMath::Min(MaxCellsPerUpdate, Missing.Num()); ++I)
	{
		const FIntPoint Cell = Missing[I];
		FActorSpawnParameters SpawnParams;
		SpawnParams.Owner = this;
		AWorldCellActor* CellActor = GetWorld()->SpawnActor<AWorldCellActor>(
			CellActorClass, FTransform(WorldGen->CellToWorld(Cell)), SpawnParams);
		if (CellActor)
		{
			CellActor->InitializeCell(WorldGen->GetCellInfo(Cell));
			LoadedCells.Add(Cell, CellActor);
		}
	}
}

void AWorldCellStreamer::UnloadAll()
{
	for (const TPair<FIntPoint, TObjectPtr<AWorldCellActor>>& Pair : LoadedCells)
	{
		if (IsValid(Pair.Value))
		{
			Pair.Value->Destroy();
		}
	}
	LoadedCells.Reset();
}

void AWorldCellStreamer::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnloadAll();
	Super::EndPlay(EndPlayReason);
}
