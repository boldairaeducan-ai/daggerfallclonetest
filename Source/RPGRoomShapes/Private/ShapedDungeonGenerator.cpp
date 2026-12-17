#include "ShapedDungeonGenerator.h"

#include "Components/PointLightComponent.h"
#include "DungeonRoomShape.h"
#include "Engine/PointLight.h"
#include "Engine/World.h"
#include "ShapedRoomModule.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(ShapedDungeonGenerator)

void AShapedDungeonGenerator::OnRoomPlaced_Implementation(const FDungeonNode& Node, const FTransform& WorldTransform, URoomModule* Module)
{
	SpawnShape(WorldTransform, Module);
}

void AShapedDungeonGenerator::OnEntrancePlaced_Implementation(const FTransform& WorldTransform, URoomModule* Module)
{
	SpawnShape(WorldTransform, Module);
}

void AShapedDungeonGenerator::SpawnShape(const FTransform& WorldTransform, URoomModule* Module)
{
	const UShapedRoomModule* Shaped = Cast<UShapedRoomModule>(Module);
	UWorld* World = GetWorld();
	if (!Shaped || !World)
	{
		return;
	}

	if (ADungeonRoomShape* Shape = World->SpawnActorDeferred<ADungeonRoomShape>(ADungeonRoomShape::StaticClass(), WorldTransform, this))
	{
		Shape->MakeMovable();
		Shape->FloorMaterial = FloorMaterial;
		Shape->WallMaterial = WallMaterial;
		Shape->CeilingMaterial = CeilingMaterial;
		Shape->SetShapeDesc(Shaped->Shape);
		Shape->FinishSpawning(WorldTransform);
		AddSpawnedActor(Shape);
	}

	if (bLightRooms)
	{
		// Sous le plafond, au centre de la pièce ; portée : la pièce et un peu au-delà des portes.
		const FBox& Bounds = Shaped->Bounds;
		const FVector Local(Bounds.GetCenter().X, Bounds.GetCenter().Y, Bounds.Max.Z - 60.0);
		const FTransform LightTransform(WorldTransform.TransformPosition(Local));
		if (APointLight* Light = World->SpawnActorDeferred<APointLight>(APointLight::StaticClass(), LightTransform, this))
		{
			UPointLightComponent* Component = CastChecked<UPointLightComponent>(Light->GetLightComponent());
			Component->SetMobility(EComponentMobility::Movable);
			Component->SetIntensityUnits(ELightUnits::Candelas);
			Component->SetIntensity(LightIntensity);
			Component->SetLightColor(LightColor);
			Component->SetAttenuationRadius(static_cast<float>(Bounds.GetExtent().Size2D() * 1.6));
			Component->SetCastShadows(false);	// lumières nombreuses et proches : sans ombres, c'est lisible et léger
			Light->FinishSpawning(LightTransform);
			AddSpawnedActor(Light);
		}
	}
}
