#include "QuestCaptive.h"

#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "QuestSubsystem.h"
#include "UObject/ConstructorHelpers.h"
#include "WayfarerCharacter.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(QuestCaptive)

#define LOCTEXT_NAMESPACE "QuestCaptive"

AQuestCaptive::AQuestCaptive()
{
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	// Silhouette accroupie, en attendant un vrai personnage.
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	Body->SetRelativeLocation(FVector(0.f, 0.f, 45.f));
	Body->SetRelativeScale3D(FVector(0.6f, 0.6f, 0.9f));
	Body->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Body->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> ShapeMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (ShapeMesh.Succeeded())
	{
		Body->SetStaticMesh(ShapeMesh.Object);
	}
	if (ShapeMaterial.Succeeded())
	{
		Body->SetMaterial(0, ShapeMaterial.Object);
	}

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(RootComponent);
	Label->SetRelativeLocation(FVector(0.f, 0.f, 120.f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetWorldSize(18.f);
	Label->SetTextRenderColor(FColor(150, 210, 255));
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AQuestCaptive::InitCaptive(const FGuid& InQuestId, const FText& InDisplayName)
{
	QuestId = InQuestId;
	DisplayName = InDisplayName;
	Label->SetText(DisplayName);
}

void AQuestCaptive::BeginPlay()
{
	Super::BeginPlay();
	if (UQuestSubsystem* Quests = GetGameInstance()->GetSubsystem<UQuestSubsystem>())
	{
		Quests->OnQuestCompleted.AddDynamic(this, &AQuestCaptive::HandleQuestEnded);
		Quests->OnQuestFailed.AddDynamic(this, &AQuestCaptive::HandleQuestEnded);
	}
}

void AQuestCaptive::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (UQuestSubsystem* Quests = GameInstance->GetSubsystem<UQuestSubsystem>())
		{
			Quests->OnQuestCompleted.RemoveDynamic(this, &AQuestCaptive::HandleQuestEnded);
			Quests->OnQuestFailed.RemoveDynamic(this, &AQuestCaptive::HandleQuestEnded);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void AQuestCaptive::HandleQuestEnded(const FQuestInstance& Quest)
{
	if (Quest.Id == QuestId)
	{
		Destroy();
	}
}

void AQuestCaptive::Interact_Implementation(APawn* InstigatorPawn)
{
	if (UQuestSubsystem* Quests = GetGameInstance()->GetSubsystem<UQuestSubsystem>())
	{
		Quests->MarkObjectiveDone(QuestId);
	}
	if (AWayfarerCharacter* Player = Cast<AWayfarerCharacter>(InstigatorPawn))
	{
		Player->ShowMessage(FText::Format(LOCTEXT("Freed", "{0} est libre et regagne la surface. Retournez voir le commanditaire."), DisplayName));
	}
	OnFreed(InstigatorPawn);
	Destroy();
}

FText AQuestCaptive::GetInteractionText_Implementation() const
{
	return FText::Format(LOCTEXT("Free", "Libérer {0}"), DisplayName);
}

#undef LOCTEXT_NAMESPACE
