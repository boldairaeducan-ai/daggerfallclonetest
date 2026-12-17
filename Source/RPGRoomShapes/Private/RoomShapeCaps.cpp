#include "RoomShapeCaps.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "RoomModule.h"
#include "UObject/ConstructorHelpers.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(RoomShapeCaps)

namespace
{
	constexpr double CubeSize = 100.0;	// /Engine/BasicShapes/Cube : 1 m, pivot au centre

	UStaticMeshComponent* MakeCapMesh(AActor* Owner)
	{
		USceneComponent* Root = Owner->CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
		Root->SetMobility(EComponentMobility::Movable);
		Owner->SetRootComponent(Root);

		static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
		UStaticMeshComponent* Mesh = Owner->CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
		Mesh->SetupAttachment(Root);
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		if (CubeFinder.Succeeded())
		{
			Mesh->SetStaticMesh(CubeFinder.Object);
		}
		return Mesh;
	}
}

ARoomShapeWallCap::ARoomShapeWallCap()
{
	PrimaryActorTick.bCanEverTick = false;
	Mesh = MakeCapMesh(this);
}

void ARoomShapeWallCap::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	// X local vers l'extérieur : le pan va de -épaisseur à 0, sur toute la largeur et la hauteur d'un étage.
	const FVector Size(WallThickness, DungeonGrid::CellSize, DungeonGrid::FloorHeight);
	Mesh->SetRelativeLocation(FVector(-WallThickness * 0.5, 0.0, DungeonGrid::FloorHeight * 0.5));
	Mesh->SetRelativeScale3D(Size / CubeSize);
}

ARoomShapeSlabCap::ARoomShapeSlabCap()
{
	PrimaryActorTick.bCanEverTick = false;
	Mesh = MakeCapMesh(this);
}

void ARoomShapeSlabCap::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	const FVector Size(DungeonGrid::CellSize, DungeonGrid::CellSize, SlabThickness);
	Mesh->SetRelativeLocation(FVector(0.0, 0.0, -SlabThickness * 0.5));
	Mesh->SetRelativeScale3D(Size / CubeSize);
}
