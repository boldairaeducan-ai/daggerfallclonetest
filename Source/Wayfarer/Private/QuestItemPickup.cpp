#include "QuestItemPickup.h"

#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/RotatingMovementComponent.h"
#include "InventoryComponent.h"
#include "Materials/MaterialInterface.h"
#include "QuestSubsystem.h"
#include "UObject/ConstructorHelpers.h"
#include "WayfarerCharacter.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(QuestItemPickup)

AQuestItemPickup::AQuestItemPickup()
{
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, 40.f));
	Mesh->SetRelativeScale3D(FVector(0.3f));
	// Visible et visé par le rayon d'interaction (canal Visibility), mais on ne bute pas dessus.
	Mesh->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	Mesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> ShapeMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (ShapeMesh.Succeeded())
	{
		Mesh->SetStaticMesh(ShapeMesh.Object);
	}
	if (ShapeMaterial.Succeeded())
	{
		Mesh->SetMaterial(0, ShapeMaterial.Object);
	}

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(RootComponent);
	Label->SetRelativeLocation(FVector(0.f, 0.f, 80.f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetWorldSize(18.f);
	Label->SetTextRenderColor(FColor(255, 215, 90));
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Rotation = CreateDefaultSubobject<URotatingMovementComponent>(TEXT("Rotation"));
	Rotation->RotationRate = FRotator(0.f, 90.f, 0.f);
	// Seul l'objet tourne : l'étiquette reste lisible.
	Rotation->UpdatedComponent = Mesh;
}

void AQuestItemPickup::InitItem(const FGuid& InQuestId, FName InItemId, const FText& InDisplayName)
{
	QuestId = InQuestId;
	ItemId = InItemId;
	DisplayName = InDisplayName;
	Label->SetText(DisplayName);
}

void AQuestItemPickup::BeginPlay()
{
	Super::BeginPlay();
	if (UQuestSubsystem* Quests = GetGameInstance()->GetSubsystem<UQuestSubsystem>())
	{
		Quests->OnQuestCompleted.AddDynamic(this, &AQuestItemPickup::HandleQuestEnded);
		Quests->OnQuestFailed.AddDynamic(this, &AQuestItemPickup::HandleQuestEnded);
	}
}

void AQuestItemPickup::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (UQuestSubsystem* Quests = GameInstance->GetSubsystem<UQuestSubsystem>())
		{
			Quests->OnQuestCompleted.RemoveDynamic(this, &AQuestItemPickup::HandleQuestEnded);
			Quests->OnQuestFailed.RemoveDynamic(this, &AQuestItemPickup::HandleQuestEnded);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void AQuestItemPickup::HandleQuestEnded(const FQuestInstance& Quest)
{
	if (Quest.Id == QuestId)
	{
		Destroy();
	}
}

void AQuestItemPickup::Interact_Implementation(APawn* InstigatorPawn)
{
	UInventoryComponent* Inventory = InstigatorPawn ? InstigatorPawn->FindComponentByClass<UInventoryComponent>() : nullptr;
	if (!Inventory)
	{
		return;
	}
	Inventory->AddItem(ItemId, DisplayName, 1, /*bQuestItem*/ true);
	if (UQuestSubsystem* Quests = GetGameInstance()->GetSubsystem<UQuestSubsystem>())
	{
		Quests->MarkObjectiveDone(QuestId);	// il reste à le rapporter
	}
	if (AWayfarerCharacter* Player = Cast<AWayfarerCharacter>(InstigatorPawn))
	{
		Player->ShowMessage(FText::Format(NSLOCTEXT("Wayfarer", "ItemPicked", "Ajouté à l'inventaire : {0}"), DisplayName));
	}
	Destroy();
}

FText AQuestItemPickup::GetInteractionText_Implementation() const
{
	return FText::Format(NSLOCTEXT("Wayfarer", "PickUp", "Prendre {0}"), DisplayName);
}
