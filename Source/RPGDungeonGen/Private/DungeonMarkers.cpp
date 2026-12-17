#include "DungeonMarkers.h"

#include "Components/ArrowComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/TextRenderComponent.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(DungeonMarkers)

// --- ADungeonMarker -----------------------------------------------------------

ADungeonMarker::ADungeonMarker()
{
	PrimaryActorTick.bCanEverTick = false;
	bIsEditorOnlyActor = true;
	SetHidden(true);	// jamais visible en jeu, même en PIE
	SetCanBeDamaged(false);

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Arrow = CreateDefaultSubobject<UArrowComponent>(TEXT("Arrow"));
	Arrow->SetupAttachment(RootComponent);
	Arrow->ArrowSize = 1.5f;
	Arrow->SetRelativeLocation(FVector(0.0, 0.0, 20.0));
	Arrow->bIsEditorOnly = true;

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(RootComponent);
	Label->SetRelativeLocation(FVector(0.0, 0.0, 120.0));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetWorldSize(40.f);
	Label->bIsEditorOnly = true;
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ADungeonMarker::SetLabel(const FString& Text, const FColor& Color)
{
	Label->SetText(FText::FromString(Text));
	Label->SetTextRenderColor(Color);
	Arrow->SetArrowColor(FLinearColor(Color));
}

// --- ADungeonSocketMarker -----------------------------------------------------

ADungeonSocketMarker::ADungeonSocketMarker()
{
	SetLabel(TEXT("Door"), FColor::Green);
}

void ADungeonSocketMarker::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	const bool bEntry = Type == DungeonSockets::Entry();
	const TCHAR* Where = Direction == EDungeonSocketDirection::Up ? TEXT(" (plafond)") : Direction == EDungeonSocketDirection::Down ? TEXT(" (sol)") : TEXT("");
	SetLabel(FString::Printf(TEXT("%s%s [%d]"), *Type.ToString(), Where, ConnectivityGroup),
		Direction != EDungeonSocketDirection::Side ? FColor::Cyan : bEntry ? FColor::Orange : FColor::Green);
	// La flèche montre où mène l'ouverture.
	Arrow->SetRelativeRotation(Direction == EDungeonSocketDirection::Up ? FRotator(90.0, 0.0, 0.0)
		: Direction == EDungeonSocketDirection::Down ? FRotator(-90.0, 0.0, 0.0) : FRotator::ZeroRotator);
}

// --- ADungeonSpawnMarker ------------------------------------------------------

ADungeonSpawnMarker::ADungeonSpawnMarker()
{
	SetLabel(TEXT("Spawn"), FColor::Red);
}

// --- ADungeonObjectiveMarker --------------------------------------------------

ADungeonObjectiveMarker::ADungeonObjectiveMarker()
{
	SetLabel(TEXT("Objectif"), FColor::Yellow);
}

void ADungeonObjectiveMarker::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	const UEnum* Enum = StaticEnum<EDungeonObjectiveTarget>();
	SetLabel(FString::Printf(TEXT("Objectif : %s"), *Enum->GetNameStringByValue(static_cast<int64>(Target))), FColor::Yellow);
}

// --- ADungeonBoundsVolume -----------------------------------------------------

ADungeonBoundsVolume::ADungeonBoundsVolume()
{
	PrimaryActorTick.bCanEverTick = false;
	bIsEditorOnlyActor = true;
	SetHidden(true);

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetBoxExtent(FVector(400.0, 400.0, 200.0));
	Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Box->ShapeColor = FColor::Cyan;
	Box->LineThickness = 4.f;
	RootComponent = Box;
}

FBox ADungeonBoundsVolume::GetBox() const
{
	// Transform relative de la racine (sérialisée) : valable même si le niveau n'est pas ouvert.
	const FVector Extent = Box->GetUnscaledBoxExtent();
	return FBox(-Extent, Extent).TransformBy(Box->GetRelativeTransform());
}
