#include "WayfarerNPC.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FactionDefinition.h"
#include "InventoryComponent.h"
#include "Materials/MaterialInterface.h"
#include "QuestItemPickup.h"
#include "QuestSubsystem.h"
#include "ReputationSubsystem.h"
#include "RPGSeed.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "WayfarerCharacter.h"
#include "WorldMapSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(WayfarerNPC)

#define LOCTEXT_NAMESPACE "WayfarerNPC"

namespace WayfarerNPCActions
{
	static const FName Accept(TEXT("Accept"));
	static const FName Decline(TEXT("Decline"));
	static const FName Complete(TEXT("Complete"));
	static const FName Abandon(TEXT("Abandon"));
	static const FName Greeting(TEXT("Greeting"));
	static const FName Close(TEXT("Close"));
}

AWayfarerNPC::AWayfarerNPC()
{
	PrimaryActorTick.bCanEverTick = false;

	Capsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Capsule"));
	Capsule->InitCapsuleSize(40.f, 92.f);
	Capsule->SetCollisionProfileName(TEXT("Pawn"));
	// Le rayon d'interaction du joueur utilise le canal Visibility.
	Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	RootComponent = Capsule;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Capsule);
	Body->SetRelativeLocation(FVector(0.f, 0.f, -22.f));
	Body->SetRelativeScale3D(FVector(0.7f, 0.7f, 1.4f));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Head = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Head"));
	Head->SetupAttachment(Capsule);
	Head->SetRelativeLocation(FVector(0.f, 0.f, 72.f));
	Head->SetRelativeScale3D(FVector(0.45f));
	Head->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	if (CylinderMesh.Succeeded())
	{
		Body->SetStaticMesh(CylinderMesh.Object);
	}
	if (SphereMesh.Succeeded())
	{
		Head->SetStaticMesh(SphereMesh.Object);
	}
	if (ShapeMaterial.Succeeded())
	{
		Body->SetMaterial(0, ShapeMaterial.Object);
		Head->SetMaterial(0, ShapeMaterial.Object);
	}

	NameLabel = CreateDefaultSubobject<UTextRenderComponent>(TEXT("NameLabel"));
	NameLabel->SetupAttachment(Capsule);
	NameLabel->SetRelativeLocation(FVector(0.f, 0.f, 125.f));
	NameLabel->SetHorizontalAlignment(EHTA_Center);
	NameLabel->SetWorldSize(20.f);
	NameLabel->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	DisplayName = LOCTEXT("DefaultName", "Inconnu");
	PickupClass = AQuestItemPickup::StaticClass();
}

void AWayfarerNPC::BeginPlay()
{
	Super::BeginPlay();
	NameLabel->SetText(FText::Format(LOCTEXT("Label", "{0}\n<{1}>"), DisplayName, GetFactionName()));

	// Au tick suivant : le pion du joueur et son inventaire (rechargé) sont prêts.
	GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(this, &AWayfarerNPC::RestoreQuestItems));
}

FText AWayfarerNPC::GetFactionName() const
{
	const UReputationSubsystem* Reputation = GetGameInstance() ? GetGameInstance()->GetSubsystem<UReputationSubsystem>() : nullptr;
	const UFactionDefinition* Definition = Reputation ? Reputation->GetFaction(Faction) : nullptr;
	return Definition ? Definition->DisplayName : FText::FromName(Faction.GetTagName());
}

FName AWayfarerNPC::ResolveLocationId() const
{
	if (!LocationId.IsNone())
	{
		return LocationId;
	}
	const UWorldMapSubsystem* WorldMap = GetGameInstance()->GetSubsystem<UWorldMapSubsystem>();
	return WorldMap ? WorldMap->GetCurrentLocationId() : NAME_None;
}

FText AWayfarerNPC::GetInteractionText_Implementation() const
{
	return FText::Format(LOCTEXT("Talk", "Parler à {0}"), DisplayName);
}

void AWayfarerNPC::Interact_Implementation(APawn* InstigatorPawn)
{
	if (AWayfarerCharacter* Player = Cast<AWayfarerCharacter>(InstigatorPawn))
	{
		Player->StartDialogue(this, BuildGreeting(Player));
	}
}

FDialogueLine AWayfarerNPC::MakeLine(const FText& Text) const
{
	FDialogueLine Line;
	Line.Speaker = FText::Format(LOCTEXT("Speaker", "{0} ({1})"), DisplayName, GetFactionName());
	Line.Text = Text;
	return Line;
}

/** Nom de l'objet et du donjon d'une quête « récupérer un objet ». */
static void DescribeRetrieveQuest(const FQuestInstance& Quest, FText& OutItem, FText& OutPlace)
{
	OutItem = LOCTEXT("SomeItem", "l'objet");
	OutPlace = LOCTEXT("SomePlace", "un endroit oublié");
	for (const FQuestSlotBinding& Binding : Quest.Bindings)
	{
		if (!Binding.ItemId.IsNone())
		{
			OutItem = FText::FromString(Binding.DisplayName);
		}
		else if (!Binding.LocationId.IsNone())
		{
			OutPlace = FText::FromString(Binding.DisplayName);
		}
	}
}

FDialogueLine AWayfarerNPC::BuildGreeting(AWayfarerCharacter* Player)
{
	UQuestSubsystem* Quests = GetGameInstance()->GetSubsystem<UQuestSubsystem>();
	if (!Quests)
	{
		FDialogueLine Line = MakeLine(LOCTEXT("NoQuests", "Bonne journée."));
		Line.AddOption(LOCTEXT("Bye", "Au revoir."), WayfarerNPCActions::Close);
		return Line;
	}

	// 1) Quête en cours donnée par ce PNJ : rendre l'objet ou rappeler la mission.
	FQuestInstance Active;
	if (Quests->FindActiveQuestFromGiver(NpcId, Active))
	{
		FText Item, Place;
		DescribeRetrieveQuest(Active, Item, Place);

		const UInventoryComponent* Inventory = Player->FindComponentByClass<UInventoryComponent>();
		const TArray<const FQuestSlotBinding*> Items = Active.GetItemBindings();
		bool bHasAll = Inventory != nullptr;
		for (const FQuestSlotBinding* Binding : Items)
		{
			bHasAll &= Inventory && Inventory->HasItem(Binding->ItemId);
		}

		// Sans objet à rapporter (sauvetage, élimination) : l'objectif atteint dans le donjon suffit.
		if (Items.IsEmpty())
		{
			if (Active.bObjectiveDone)
			{
				FDialogueLine Line = MakeLine(FText::Format(LOCTEXT("DoneNoItem", "On m'a dit ce qui s'est passé à {0}. C'est donc fait ?"), Place));
				Line.AddOption(LOCTEXT("ReportDone", "C'est fait."), WayfarerNPCActions::Complete);
				Line.AddOption(LOCTEXT("NotYet", "Pas encore."), WayfarerNPCActions::Close);
				return Line;
			}
			FDialogueLine Line = MakeLine(FText::Format(
				LOCTEXT("ReminderNoItem", "Tout se joue à {0}. Ne traîne pas.\nTemps restant : {1} h."),
				Place, FText::AsNumber(FMath::Max(0, FMath::FloorToInt(Quests->GetRemainingHours(Active))))));
			Line.AddOption(LOCTEXT("Working", "J'y travaille."), WayfarerNPCActions::Close);
			Line.AddOption(LOCTEXT("GiveUp", "J'abandonne (réputation en baisse)."), WayfarerNPCActions::Abandon);
			return Line;
		}

		if (bHasAll)
		{
			FDialogueLine Line = MakeLine(FText::Format(LOCTEXT("HasItem", "Est-ce bien {0} que je vois là ?"), Item));
			Line.AddOption(FText::Format(LOCTEXT("GiveItem", "Remettre {0}."), Item), WayfarerNPCActions::Complete);
			Line.AddOption(LOCTEXT("NotYet", "Pas encore."), WayfarerNPCActions::Close);
			return Line;
		}

		FDialogueLine Line = MakeLine(FText::Format(
			LOCTEXT("Reminder", "As-tu retrouvé {0} ? On l'a vu pour la dernière fois dans {1}.\nTemps restant : {2} h."),
			Item, Place, FText::AsNumber(FMath::Max(0, FMath::FloorToInt(Quests->GetRemainingHours(Active))))));
		Line.AddOption(LOCTEXT("Working", "J'y travaille."), WayfarerNPCActions::Close);
		Line.AddOption(LOCTEXT("GiveUp", "J'abandonne (réputation en baisse)."), WayfarerNPCActions::Abandon);
		return Line;
	}

	// 2) Sinon : proposer une quête.
	if (PrepareOffer())
	{
		// La difficulté s'annonce par le ton du commanditaire et par la récompense (§ 11.2).
		FDialogueLine Line = MakeLine(FText::Format(
			LOCTEXT("Offer", "J'ai besoin de quelqu'un de confiance. {0}\n\n{1} ({2})\n\n{3}"),
			Quests->GetDifficultyTone(PendingOffer), Quests->GetQuestTitle(PendingOffer),
			UQuestSubsystem::GetDifficultyDisplayName(PendingOffer.Difficulty), Quests->GetQuestDescription(PendingOffer)));
		Line.AddOption(LOCTEXT("Accept", "J'accepte."), WayfarerNPCActions::Accept);
		Line.AddOption(LOCTEXT("Decline", "Pas pour l'instant."), WayfarerNPCActions::Decline);
		return Line;
	}

	FDialogueLine Line = MakeLine(LOCTEXT("NothingToday", "Je n'ai rien pour toi aujourd'hui."));
	Line.AddOption(LOCTEXT("Bye", "Au revoir."), WayfarerNPCActions::Close);
	return Line;
}

bool AWayfarerNPC::PrepareOffer()
{
	UQuestSubsystem* Quests = GetGameInstance()->GetSubsystem<UQuestSubsystem>();
	const UWorldMapSubsystem* WorldMap = GetGameInstance()->GetSubsystem<UWorldMapSubsystem>();
	if (!Quests || !WorldMap || QuestTemplates.IsEmpty())
	{
		return false;
	}
	if (bHasPendingOffer)
	{
		// Même offre tant qu'elle n'est pas acceptée, sauf si son donjon a été pris par une autre quête.
		if (Quests->IsOfferStillValid(PendingOffer))
		{
			return true;
		}
		bHasPendingOffer = false;
		PendingOffer = FQuestInstance();
	}

	// Déterministe pour une partie donnée ; change après chaque quête de ce PNJ.
	const int32 QuestIndex = Quests->CountQuestsFromGiver(NpcId);
	FRandomStream Stream = FRPGSeed::MakeStream(WorldMap->GetWorldSeed(), NpcId, static_cast<uint32>(QuestIndex));
	const FName Where = ResolveLocationId();

	// Un modèle au hasard ; les suivants si celui-ci ne trouve rien (pas de donjon dans la région...).
	const int32 First = Stream.RandRange(0, QuestTemplates.Num() - 1);
	for (int32 I = 0; I < QuestTemplates.Num(); ++I)
	{
		const UQuestTemplate* Template = QuestTemplates[(First + I) % QuestTemplates.Num()];
		FQuestInstance Offer;
		if (Template && Quests->OfferQuest(Template, Faction, Where, static_cast<int32>(Stream.GetUnsignedInt()), Offer))
		{
			Offer.GiverId = NpcId;
			Offer.GiverName = DisplayName.ToString();
			PendingOffer = MoveTemp(Offer);
			bHasPendingOffer = true;
			return true;
		}
	}
	UE_LOG(LogTemp, Warning, TEXT("%s : aucune quête possible depuis le lieu %s (pas de donjon libre dans la région ?)."), *NpcId.ToString(), *Where.ToString());
	return false;
}

bool AWayfarerNPC::HandleDialogueChoice(AWayfarerCharacter* Player, FName Action, FDialogueLine& OutNext)
{
	UQuestSubsystem* Quests = GetGameInstance()->GetSubsystem<UQuestSubsystem>();
	if (!Player || !Quests)
	{
		return false;
	}

	if (Action == WayfarerNPCActions::Accept && bHasPendingOffer)
	{
		FText Item, Place;
		DescribeRetrieveQuest(PendingOffer, Item, Place);
		const bool bBringItem = !PendingOffer.GetItemBindings().IsEmpty();
		if (!AcceptOffer(Player))
		{
			// Une seule quête par donjon : quelqu'un d'autre a pris ce donjon entre-temps.
			OutNext = MakeLine(FText::Format(LOCTEXT("TooLate", "Trop tard : d'autres sont déjà partis pour {0}. Laisse-moi réfléchir..."), Place));
			OutNext.AddOption(LOCTEXT("Again", "Autre chose ?"), WayfarerNPCActions::Greeting);
			OutNext.AddOption(LOCTEXT("Bye", "Au revoir."), WayfarerNPCActions::Close);
			return true;
		}
		OutNext = bBringItem
			? MakeLine(FText::Format(LOCTEXT("Accepted", "Marché conclu. Reviens me voir avec {0}."), Item))
			: MakeLine(LOCTEXT("AcceptedNoItem", "Marché conclu. Reviens me voir quand ce sera fait."));
		OutNext.AddOption(LOCTEXT("Bye", "Au revoir."), WayfarerNPCActions::Close);
		return true;
	}

	if (Action == WayfarerNPCActions::Complete)
	{
		FQuestInstance Active;
		if (Quests->FindActiveQuestFromGiver(NpcId, Active))
		{
			OutNext = CompleteQuest(Player, Active);
			return true;
		}
		return false;
	}

	if (Action == WayfarerNPCActions::Abandon)
	{
		FQuestInstance Active;
		if (Quests->FindActiveQuestFromGiver(NpcId, Active))
		{
			// Un objet déjà ramassé n'a plus de raison d'être dans le sac.
			if (UInventoryComponent* Inventory = Player->FindComponentByClass<UInventoryComponent>())
			{
				for (const FQuestSlotBinding* Binding : Active.GetItemBindings())
				{
					Inventory->RemoveItem(Binding->ItemId);
				}
			}
			Quests->AbandonQuest(Active.Id);
			Player->ShowMessage(FText::Format(LOCTEXT("Abandoned", "Quête abandonnée : {0}"), Quests->GetQuestTitle(Active)));
		}
		OutNext = MakeLine(LOCTEXT("Disappointed", "Dommage. Je trouverai quelqu'un d'autre."));
		OutNext.AddOption(LOCTEXT("Bye", "Au revoir."), WayfarerNPCActions::Close);
		return true;
	}

	if (Action == WayfarerNPCActions::Greeting)
	{
		OutNext = BuildGreeting(Player);
		return true;
	}

	return false;	// Decline, Close : fin du dialogue.
}

bool AWayfarerNPC::AcceptOffer(AWayfarerCharacter* Player)
{
	UQuestSubsystem* Quests = GetGameInstance()->GetSubsystem<UQuestSubsystem>();
	const FQuestInstance Quest = PendingOffer;
	bHasPendingOffer = false;
	PendingOffer = FQuestInstance();

	if (!Quests->AcceptQuest(Quest))
	{
		return false;	// la prochaine salutation prépare une autre offre
	}
	Player->ShowMessage(FText::Format(LOCTEXT("NewQuest", "Nouvelle quête : {0}"), Quests->GetQuestTitle(Quest)));

	// Niveau de test : l'objet apparaît près du PNJ. En jeu, il est posé dans le donjon.
	if (bSpawnQuestItemNearGiver)
	{
		for (const FQuestSlotBinding* Binding : Quest.GetItemBindings())
		{
			SpawnQuestItem(Quest, *Binding);
		}
	}
	return true;
}

FDialogueLine AWayfarerNPC::CompleteQuest(AWayfarerCharacter* Player, const FQuestInstance& Quest)
{
	UQuestSubsystem* Quests = GetGameInstance()->GetSubsystem<UQuestSubsystem>();
	UReputationSubsystem* Reputation = GetGameInstance()->GetSubsystem<UReputationSubsystem>();
	UInventoryComponent* Inventory = Player->FindComponentByClass<UInventoryComponent>();

	// Sans objet : l'objectif doit être atteint dans le donjon.
	const TArray<const FQuestSlotBinding*> Items = Quest.GetItemBindings();
	if (Items.IsEmpty() && !Quest.bObjectiveDone)
	{
		FDialogueLine Line = MakeLine(LOCTEXT("NotDone", "Ce n'est pas encore fait. Reviens quand ce sera le cas."));
		Line.AddOption(LOCTEXT("Bye", "Au revoir."), WayfarerNPCActions::Close);
		return Line;
	}

	// Reprendre les objets ; s'il en manque un, rien n'est validé.
	for (const FQuestSlotBinding* Binding : Items)
	{
		if (!Inventory || !Inventory->HasItem(Binding->ItemId))
		{
			FDialogueLine Line = MakeLine(LOCTEXT("Missing", "Il manque quelque chose. Reviens quand tu l'auras."));
			Line.AddOption(LOCTEXT("Bye", "Au revoir."), WayfarerNPCActions::Close);
			return Line;
		}
	}
	for (const FQuestSlotBinding* Binding : Items)
	{
		Inventory->RemoveItem(Binding->ItemId);
	}

	const FText Title = Quests->GetQuestTitle(Quest);
	const int32 RepBefore = Reputation ? Reputation->GetReputation(Faction) : 0;
	const int32 Gold = Quests->CompleteQuest(Quest.Id);
	const int32 RepAfter = Reputation ? Reputation->GetReputation(Faction) : 0;

	Inventory->AddGold(Gold);
	FText Rewards = FText::Format(LOCTEXT("RewardGold", "  - {0} pièces d'or"), FText::AsNumber(Gold));
	if (!Quest.RewardItemName.IsEmpty())
	{
		Inventory->AddItem(FName(*FString::Printf(TEXT("Reward_%s"), *Quest.RewardItemName.ToString())), Quest.RewardItemName);
		Rewards = FText::Format(LOCTEXT("RewardItem", "{0}\n  - {1}"), Rewards, Quest.RewardItemName);
	}
	if (!Quest.RareRewardItemName.IsEmpty())
	{
		Inventory->AddItem(FName(*FString::Printf(TEXT("Rare_%s"), *Quest.RareRewardItemName.ToString())), Quest.RareRewardItemName);
		Rewards = FText::Format(LOCTEXT("RewardRare", "{0}\n  - {1} (rare)"), Rewards, Quest.RareRewardItemName);
	}
	const FText Rank = Reputation ? Reputation->GetRankTitle(Faction) : FText::GetEmpty();
	Rewards = FText::Format(LOCTEXT("RewardRep", "{0}\n  - Réputation ({1}) : {2} -> {3}{4}"),
		Rewards, GetFactionName(), FText::AsNumber(RepBefore), FText::AsNumber(RepAfter),
		Rank.IsEmpty() ? FText::GetEmpty() : FText::Format(LOCTEXT("RankSuffix", " ({0})"), Rank));

	Player->ShowMessage(FText::Format(LOCTEXT("QuestDone", "Quête terminée : {0}"), Title));

	FDialogueLine Line = MakeLine(FText::Format(
		LOCTEXT("Thanks", "Merci ! Ce service ne sera pas oublié.\n\nRécompenses :\n{0}"), Rewards));
	Line.AddOption(LOCTEXT("More", "Avez-vous autre chose pour moi ?"), WayfarerNPCActions::Greeting);
	Line.AddOption(LOCTEXT("Bye", "Au revoir."), WayfarerNPCActions::Close);
	return Line;
}

void AWayfarerNPC::SpawnQuestItem(const FQuestInstance& Quest, const FQuestSlotBinding& Item)
{
	UWorld* World = GetWorld();
	if (!World || !PickupClass)
	{
		return;
	}

	// Point stable pour cette quête (même endroit après un chargement).
	FRandomStream Stream(static_cast<int32>(GetTypeHash(Quest.Id)));
	const FVector Local = ItemSpawnPoints.Num() > 0
		? ItemSpawnPoints[Stream.RandRange(0, ItemSpawnPoints.Num() - 1)]
		: FVector(800.f, 0.f, 0.f);
	FVector Location = GetActorTransform().TransformPosition(Local);

	// Poser l'objet au sol.
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(QuestItemGround), false, this);
	if (World->LineTraceSingleByChannel(Hit, Location + FVector(0.f, 0.f, 500.f), Location - FVector(0.f, 0.f, 2000.f), ECC_WorldStatic, Params))
	{
		Location = Hit.ImpactPoint;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AQuestItemPickup* Pickup = World->SpawnActor<AQuestItemPickup>(PickupClass, Location, FRotator::ZeroRotator, SpawnParams))
	{
		Pickup->InitItem(Quest.Id, Item.ItemId, FText::FromString(Item.DisplayName));
	}
}

void AWayfarerNPC::RestoreQuestItems()
{
	UQuestSubsystem* Quests = GetGameInstance()->GetSubsystem<UQuestSubsystem>();
	FQuestInstance Active;
	if (!bSpawnQuestItemNearGiver || !Quests || !Quests->FindActiveQuestFromGiver(NpcId, Active))
	{
		return;
	}
	const APawn* Pawn = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
	const UInventoryComponent* Inventory = Pawn ? Pawn->FindComponentByClass<UInventoryComponent>() : nullptr;

	for (const FQuestSlotBinding* Binding : Active.GetItemBindings())
	{
		if (Inventory && Inventory->HasItem(Binding->ItemId))
		{
			continue;
		}
		bool bInWorld = false;
		for (TActorIterator<AQuestItemPickup> It(GetWorld()); It && !bInWorld; ++It)
		{
			bInWorld = It->GetItemId() == Binding->ItemId;
		}
		if (!bInWorld)
		{
			SpawnQuestItem(Active, *Binding);
		}
	}
}

#undef LOCTEXT_NAMESPACE
