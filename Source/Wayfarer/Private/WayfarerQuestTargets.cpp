#include "WayfarerQuestTargets.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "DungeonGenerator.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InventoryComponent.h"
#include "LocationSubsystem.h"
#include "QuestCaptive.h"
#include "QuestItemPickup.h"
#include "QuestSubsystem.h"
#include "RPGAttributeSet.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(WayfarerQuestTargets)

DEFINE_LOG_CATEGORY_STATIC(LogQuestTargets, Log, All);

void UWayfarerQuestTargets::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UQuestSubsystem>();
	if (ULocationSubsystem* Locations = Collection.InitializeDependency<ULocationSubsystem>())
	{
		Locations->OnLocationBuilt.AddDynamic(this, &UWayfarerQuestTargets::HandleLocationBuilt);
	}
}

void UWayfarerQuestTargets::Deinitialize()
{
	StopWatching();
	if (ULocationSubsystem* Locations = GetGameInstance()->GetSubsystem<ULocationSubsystem>())
	{
		Locations->OnLocationBuilt.RemoveDynamic(this, &UWayfarerQuestTargets::HandleLocationBuilt);
	}
	Super::Deinitialize();
}

void UWayfarerQuestTargets::TrackDungeon(ADungeonGenerator* Generator, const FGuid& InQuestId)
{
	StopWatching();
	QuestId.Invalidate();
	if (ADungeonGenerator* Previous = Dungeon.Get())
	{
		Previous->OnObjectiveReady.RemoveDynamic(this, &UWayfarerQuestTargets::HandleObjectiveReady);
	}
	Dungeon.Reset();
	if (!Generator || !InQuestId.IsValid())
	{
		return;
	}

	QuestId = InQuestId;
	Dungeon = Generator;
	Generator->OnObjectiveReady.AddDynamic(this, &UWayfarerQuestTargets::HandleObjectiveReady);
	if (Generator->IsObjectiveReady())
	{
		HandleObjectiveReady(Generator->GetObjectiveTransform(), Generator->GetObjectiveTarget());
	}
}

void UWayfarerQuestTargets::HandleLocationBuilt(const FLocationContext& Context)
{
	TrackDungeon(nullptr, FGuid());

	const UQuestSubsystem* Quests = GetGameInstance()->GetSubsystem<UQuestSubsystem>();
	FQuestInstance Quest;
	if (Context.Type != ELocationType::Dungeon || !Quests || !Quests->FindQuestForLocation(Context.LocationId, Quest))
	{
		return;
	}

	UWorld* World = GetGameInstance()->GetWorld();
	ADungeonGenerator* Found = nullptr;
	for (TActorIterator<ADungeonGenerator> It(World); It && !Found; ++It)
	{
		Found = *It;
	}
	if (!Found)
	{
		UE_LOG(LogQuestTargets, Warning, TEXT("Donjon %s visé par une quête, mais aucun générateur de donjon dans le niveau."), *Context.LocationId.ToString());
		return;
	}
	TrackDungeon(Found, Quest.Id);
}

void UWayfarerQuestTargets::HandleObjectiveReady(const FTransform& WorldTransform, EDungeonObjectiveTarget Target)
{
	UQuestSubsystem* Quests = GetGameInstance()->GetSubsystem<UQuestSubsystem>();
	UWorld* World = GetGameInstance()->GetWorld();
	FQuestInstance Quest;
	if (!Quests || !World || !Quests->FindQuest(QuestId, Quest) || Quest.State != EQuestState::Active)
	{
		return;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	// Objets : ceux qui ne sont pas déjà dans le sac, côte à côte sur l'emplacement.
	const APlayerController* Controller = World->GetFirstPlayerController();
	const APawn* Player = Controller ? Controller->GetPawn() : nullptr;
	const UInventoryComponent* Inventory = Player ? Player->FindComponentByClass<UInventoryComponent>() : nullptr;
	UClass* Pickup = PickupClass.IsNull() ? AQuestItemPickup::StaticClass() : PickupClass.LoadSynchronous();
	int32 ItemIndex = 0;
	for (const FQuestSlotBinding* Binding : Quest.GetItemBindings())
	{
		if (Inventory && Inventory->HasItem(Binding->ItemId))
		{
			continue;
		}
		const FVector Offset = WorldTransform.GetRotation().RotateVector(FVector(0.0, 60.0 * ItemIndex++, 0.0));
		if (AQuestItemPickup* Item = World->SpawnActor<AQuestItemPickup>(Pickup, WorldTransform.GetLocation() + Offset, WorldTransform.Rotator(), SpawnParams))
		{
			Item->InitItem(Quest.Id, Binding->ItemId, FText::FromString(Binding->DisplayName));
		}
	}

	if (Quest.bObjectiveDone)
	{
		return;	// captif déjà libéré, cible déjà tuée
	}

	if (Target == EDungeonObjectiveTarget::Captive)
	{
		UClass* Captive = CaptiveClass.IsNull() ? AQuestCaptive::StaticClass() : CaptiveClass.LoadSynchronous();
		const FQuestSlotBinding* Person = Quest.FindPersonBinding();
		const FText Name = Person ? FText::FromString(Person->DisplayName) : NSLOCTEXT("QuestTargets", "Captive", "le captif");
		if (AQuestCaptive* Spawned = World->SpawnActor<AQuestCaptive>(Captive, WorldTransform, SpawnParams))
		{
			Spawned->InitCaptive(Quest.Id, Name);
		}
	}
	else if (Target == EDungeonObjectiveTarget::Enemy)
	{
		APawn* Creature = Dungeon.IsValid() ? Dungeon->GetObjectiveCreature() : nullptr;
		if (Creature)
		{
			WatchTarget(Creature);
		}
		else
		{
			UE_LOG(LogQuestTargets, Warning, TEXT("Quête %s : pas de créature cible dans le donjon (thème sans boss ?)."), *Quest.Id.ToString());
		}
	}
}

void UWayfarerQuestTargets::WatchTarget(APawn* Pawn)
{
	StopWatching();
	TargetPawn = Pawn;
	const IAbilitySystemInterface* WithAbilities = Cast<IAbilitySystemInterface>(Pawn);
	if (UAbilitySystemComponent* Abilities = WithAbilities ? WithAbilities->GetAbilitySystemComponent() : nullptr)
	{
		HealthHandle = Abilities->GetGameplayAttributeValueChangeDelegate(URPGAttributeSet::GetHealthAttribute())
			.AddUObject(this, &UWayfarerQuestTargets::HandleTargetHealth);
	}
}

void UWayfarerQuestTargets::StopWatching()
{
	if (APawn* Pawn = TargetPawn.Get())
	{
		const IAbilitySystemInterface* WithAbilities = Cast<IAbilitySystemInterface>(Pawn);
		if (UAbilitySystemComponent* Abilities = WithAbilities ? WithAbilities->GetAbilitySystemComponent() : nullptr)
		{
			Abilities->GetGameplayAttributeValueChangeDelegate(URPGAttributeSet::GetHealthAttribute()).Remove(HealthHandle);
		}
	}
	HealthHandle.Reset();
	TargetPawn.Reset();
}

void UWayfarerQuestTargets::HandleTargetHealth(const FOnAttributeChangeData& Data)
{
	if (Data.NewValue <= 0.f)
	{
		NotifyTargetKilled(TargetPawn.Get());
	}
}

void UWayfarerQuestTargets::NotifyTargetKilled(APawn* Pawn)
{
	if (!Pawn || Pawn != TargetPawn.Get())
	{
		return;
	}
	StopWatching();
	if (UQuestSubsystem* Quests = GetGameInstance()->GetSubsystem<UQuestSubsystem>())
	{
		Quests->MarkObjectiveDone(QuestId);
	}
}
