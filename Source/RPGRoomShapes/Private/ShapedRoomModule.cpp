#include "ShapedRoomModule.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(ShapedRoomModule)

void UShapedRoomModule::ApplyShape()
{
	Bounds = FBox(ForceInit);
	Sockets.Reset();
	Shape.GetLayout(Bounds, Sockets);
	LastBake = FString::Printf(TEXT("%s : forme %d x %d x %d, %d ouverture(s)."),
		*FDateTime::Now().ToString(), Shape.SizeInCells.X, Shape.SizeInCells.Y, Shape.Floors, Sockets.Num());
}

UShapedRoomModule* UShapedRoomModule::Create(UObject* Outer, FName Name, const FRoomShapeDesc& InShape, const FGameplayTagContainer& InTags)
{
	UShapedRoomModule* Module = NewObject<UShapedRoomModule>(Outer, Name, RF_Transient);
	Module->Shape = InShape;
	Module->Tags = InTags;
	Module->ApplyShape();
	return Module;
}

#if WITH_EDITOR
void UShapedRoomModule::PostEditChangeProperty(FPropertyChangedEvent& Event)
{
	Super::PostEditChangeProperty(Event);
	if (Event.GetMemberPropertyName() == GET_MEMBER_NAME_CHECKED(UShapedRoomModule, Shape))
	{
		ApplyShape();
	}
}
#endif
