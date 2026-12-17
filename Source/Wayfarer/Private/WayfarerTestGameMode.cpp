#include "WayfarerTestGameMode.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/GameInstance.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FactionDefinition.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "QuestSubsystem.h"
#include "DungeonTags.h"
#include "QuestTypes.h"
#include "ReputationSubsystem.h"
#include "WayfarerCharacter.h"
#include "WayfarerHUD.h"
#include "WayfarerNPC.h"
#include "WorldMapDefinition.h"
#include "WorldMapSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(WayfarerTestGameMode)

#define LOCTEXT_NAMESPACE "WayfarerTest"

namespace WayfarerTest
{
	static const FName StartVillage(TEXT("Test_Village"));
	static const FName FactionTag(TEXT("Faction.Guild.Fighters"));

	static void AddRegion(UWorldMapDefinition* Map, FName Id, const FText& Name, FName Faction, EBiome Biome)
	{
		FMapRegionDef& Region = Map->Regions.AddDefaulted_GetRef();
		Region.Id = Id;
		Region.Name = Name;
		Region.Faction = FGameplayTag::RequestGameplayTag(Faction);
		Region.DefaultBiome = Biome;
	}

	static void AddLocation(UWorldMapDefinition* Map, FName Id, const FText& Name, ELocationType Type, FName Region, FVector2D Position, bool bHidden = false)
	{
		FMapLocationDef& Location = Map->Locations.AddDefaulted_GetRef();
		Location.Id = Id;
		Location.Name = Name;
		Location.Type = Type;
		Location.Region = Region;
		Location.MapPosition = Position;
		Location.Visibility = bHidden ? EMapVisibility::Hidden : EMapVisibility::Known;
	}

	static void AddRoute(UWorldMapDefinition* Map, FName From, FName To)
	{
		FMapRouteDef& Route = Map->Routes.AddDefaulted_GetRef();
		Route.From = From;
		Route.To = To;
		Route.Type = ERouteType::Road;
	}
}

AWayfarerTestGameMode::AWayfarerTestGameMode()
{
	DefaultPawnClass = AWayfarerCharacter::StaticClass();
	HUDClass = AWayfarerHUD::StaticClass();
}

UWorldMapDefinition* AWayfarerTestGameMode::BuildTestMap(UObject* Outer) const
{
	using namespace WayfarerTest;
	UWorldMapDefinition* Map = NewObject<UWorldMapDefinition>(Outer, TEXT("WM_Test"));
	Map->MapSizeKm = FVector2D(200.0, 120.0);
	Map->StartLocation = StartVillage;

	AddRegion(Map, TEXT("Test_Vale"), LOCTEXT("Vale", "Val-de-Brume"), TEXT("Faction.Region.North"), EBiome::Forest);
	AddRegion(Map, TEXT("Test_Marches"), LOCTEXT("Marches", "Marches de Cendre"), TEXT("Faction.Region.South"), EBiome::Hills);

	// Région du joueur : les donjons que la quête peut citer.
	AddLocation(Map, StartVillage, LOCTEXT("Village", "Pont-aux-Saules"), ELocationType::Village, TEXT("Test_Vale"), FVector2D(50.0, 60.0));
	AddLocation(Map, TEXT("Test_Crypt"), LOCTEXT("Crypt", "la Crypte des Veilleurs"), ELocationType::Dungeon, TEXT("Test_Vale"), FVector2D(42.0, 48.0));
	AddLocation(Map, TEXT("Test_Cave"), LOCTEXT("Cave", "la Grotte de l'Aiguille"), ELocationType::Dungeon, TEXT("Test_Vale"), FVector2D(66.0, 70.0));
	AddLocation(Map, TEXT("Test_Fort"), LOCTEXT("Fort", "Fort-Charbon"), ELocationType::Dungeon, TEXT("Test_Vale"), FVector2D(30.0, 75.0));
	AddLocation(Map, TEXT("Test_Well"), LOCTEXT("Well", "le Puits Muet"), ELocationType::Dungeon, TEXT("Test_Vale"), FVector2D(72.0, 40.0), /*bHidden*/ true);
	AddLocation(Map, TEXT("Test_Woods"), LOCTEXT("Woods", "le Bois Gris"), ELocationType::Wilderness, TEXT("Test_Vale"), FVector2D(58.0, 52.0));

	// Autre région : ses donjons ne doivent jamais être cités, même s'ils sont plus proches.
	AddLocation(Map, TEXT("Test_Town"), LOCTEXT("Town", "Sablière"), ELocationType::Town, TEXT("Test_Marches"), FVector2D(110.0, 60.0));
	AddLocation(Map, TEXT("Test_Tomb"), LOCTEXT("Tomb", "le Tombeau du Roi-Cendre"), ELocationType::Dungeon, TEXT("Test_Marches"), FVector2D(52.0, 62.0));

	for (const FMapLocationDef& Location : Map->Locations)
	{
		if (Location.Id != StartVillage)
		{
			AddRoute(Map, StartVillage, Location.Id);
		}
	}
	return Map;
}

UFactionDefinition* AWayfarerTestGameMode::BuildTestFaction(UObject* Outer) const
{
	UFactionDefinition* Faction = NewObject<UFactionDefinition>(Outer, TEXT("Faction_TestBlades"));
	Faction->FactionTag = FGameplayTag::RequestGameplayTag(WayfarerTest::FactionTag);
	Faction->DisplayName = LOCTEXT("FactionName", "Compagnie des Lames");
	auto AddRank = [Faction](const FText& Title, int32 MinReputation)
	{
		FFactionRank& Entry = Faction->Ranks.AddDefaulted_GetRef();
		Entry.Title = Title;
		Entry.MinReputation = MinReputation;
	};
	AddRank(LOCTEXT("Rank0", "Recrue"), 0);
	AddRank(LOCTEXT("Rank1", "Lame"), 10);
	AddRank(LOCTEXT("Rank2", "Lame d'argent"), 25);
	AddRank(LOCTEXT("Rank3", "Capitaine"), 50);
	return Faction;
}

UQuestTemplate* AWayfarerTestGameMode::BuildRetrieveTemplate(UObject* Outer) const
{
	UQuestTemplate* Template = NewObject<UQuestTemplate>(Outer, TEXT("QT_TestRetrieve"));
	Template->QuestType = FGameplayTag::RequestGameplayTag(TEXT("Quest.Retrieve"));
	Template->TitleFormat = LOCTEXT("Title", "Retrouver {Item}");
	Template->DescriptionFormat = LOCTEXT("Description",
		"{Giver} veut récupérer {Item}. On l'a vu pour la dernière fois dans {Dungeon}.\n"
		"Récompense : {Gold} pièces d'or et {Reward}.");

	FQuestSlotDefinition& Dungeon = Template->Slots.AddDefaulted_GetRef();
	Dungeon.SlotName = TEXT("Dungeon");
	Dungeon.Kind = EQuestSlotKind::Location;
	Dungeon.LocationType = ELocationType::Dungeon;
	Dungeon.bSameRegionOnly = true;
	Dungeon.bAllowUnknownLocations = true;

	FQuestSlotDefinition& Item = Template->Slots.AddDefaulted_GetRef();
	Item.SlotName = TEXT("Item");
	Item.Kind = EQuestSlotKind::Item;
	Item.ItemNames = {
		LOCTEXT("Item0", "l'amulette de jade"),
		LOCTEXT("Item1", "le grimoire relié de fer"),
		LOCTEXT("Item2", "la coupe d'argent ciselée"),
		LOCTEXT("Item3", "le sceau du bourgmestre"),
		LOCTEXT("Item4", "la dague à garde d'os"),
	};

	SetTestRewards(*Template);
	Template->GoldReward = 150;
	Template->ReputationReward = 5;
	Template->ReputationPenalty = 3;
	Template->BaseDeadlineDays = 3.f;
	return Template;
}

void AWayfarerTestGameMode::SetTestRewards(UQuestTemplate& Template)
{
	Template.RewardItems = {
		LOCTEXT("Reward0", "une potion de soins"),
		LOCTEXT("Reward1", "une cape de voyage"),
		LOCTEXT("Reward2", "un anneau de cuivre"),
	};
	// Seulement pour la difficulté Périlleuse (rang « Lame d'argent » requis).
	Template.RareRewardItems = {
		LOCTEXT("Rare0", "la lame runique de Velmar"),
		LOCTEXT("Rare1", "le bouclier aux trois corbeaux"),
	};
	// Difficultés : celles du document de design (constructeur de UQuestTemplate).
}

/** Emplacement « donjon libre de la région du PNJ », commun aux modèles de test. */
static void AddDungeonSlot(UQuestTemplate& Template)
{
	FQuestSlotDefinition& Dungeon = Template.Slots.AddDefaulted_GetRef();
	Dungeon.SlotName = TEXT("Dungeon");
	Dungeon.Kind = EQuestSlotKind::Location;
	Dungeon.LocationType = ELocationType::Dungeon;
	Dungeon.bSameRegionOnly = true;
	Dungeon.bAllowUnknownLocations = true;
}

UQuestTemplate* AWayfarerTestGameMode::BuildRescueTemplate(UObject* Outer) const
{
	UQuestTemplate* Template = NewObject<UQuestTemplate>(Outer, TEXT("QT_TestRescue"));
	Template->QuestType = FGameplayTag::RequestGameplayTag(TEXT("Quest.Rescue"));
	Template->TitleFormat = LOCTEXT("RescueTitle", "Sauver {Victim}");
	Template->DescriptionFormat = LOCTEXT("RescueDescription",
		"{Victim} a disparu, et toutes les traces mènent à {Dungeon}, où l'on garde des captifs. "
		"{Giver} vous demande de délivrer {Victim} avant le {Deadline}.\nRécompense : {Gold} pièces d'or et {Reward}.");

	FQuestSlotDefinition& Victim = Template->Slots.AddDefaulted_GetRef();
	Victim.SlotName = TEXT("Victim");
	Victim.Kind = EQuestSlotKind::Person;
	AddDungeonSlot(*Template);

	// Salle de prison, avec un emplacement d'objectif Captive.
	Template->DungeonObjectiveTags.AddTag(DungeonTags::Objective_Prison);
	SetTestRewards(*Template);
	Template->GoldReward = 180;
	Template->ReputationReward = 6;
	Template->ReputationPenalty = 4;
	Template->BaseDeadlineDays = 2.f;	// un captif n'attend pas
	return Template;
}

UQuestTemplate* AWayfarerTestGameMode::BuildSlayTemplate(UObject* Outer) const
{
	UQuestTemplate* Template = NewObject<UQuestTemplate>(Outer, TEXT("QT_TestSlay"));
	Template->QuestType = FGameplayTag::RequestGameplayTag(TEXT("Quest.Slay"));
	Template->TitleFormat = LOCTEXT("SlayTitle", "Purger {Dungeon}");
	Template->DescriptionFormat = LOCTEXT("SlayDescription",
		"Une créature a fait de {Dungeon} son repaire et ses rôdeurs harcèlent la région. {Giver} veut sa mort "
		"avant le {Deadline}.\nRécompense : {Gold} pièces d'or et {Reward}.");
	AddDungeonSlot(*Template);

	// Repaire : la cible est un boss du thème, posé sur l'emplacement d'objectif.
	Template->DungeonObjectiveTags.AddTag(DungeonTags::Objective_Lair);
	SetTestRewards(*Template);
	Template->GoldReward = 220;
	Template->ReputationReward = 7;
	Template->ReputationPenalty = 3;
	Template->BaseDeadlineDays = 4.f;
	return Template;
}

void AWayfarerTestGameMode::TestObjectiveDone()
{
	UQuestSubsystem* Quests = GetGameInstance() ? GetGameInstance()->GetSubsystem<UQuestSubsystem>() : nullptr;
	if (!Quests)
	{
		return;
	}
	for (const FQuestInstance& Quest : Quests->GetActiveQuests())
	{
		Quests->MarkObjectiveDone(Quest.Id);
		UE_LOG(LogTemp, Log, TEXT("Test : objectif atteint pour « %s »."), *Quests->GetQuestTitle(Quest).ToString());
	}
}

void AWayfarerTestGameMode::SpawnEnvironment()
{
	UWorld* World = GetWorld();
	if (TActorIterator<ADirectionalLight>(World))
	{
		return;	// Le niveau a déjà son éclairage (et sans doute son sol).
	}

	// Sol : 60 m x 60 m.
	if (UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")))
	{
		if (AStaticMeshActor* Floor = World->SpawnActor<AStaticMeshActor>(FVector::ZeroVector, FRotator::ZeroRotator))
		{
			Floor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
			Floor->GetStaticMeshComponent()->SetStaticMesh(Plane);
			Floor->SetActorScale3D(FVector(60.f, 60.f, 1.f));
		}
	}

	// Soleil, atmosphère et lumière du ciel, tous dynamiques (pas de lumière précalculée).
	ADirectionalLight* Sun = World->SpawnActorDeferred<ADirectionalLight>(ADirectionalLight::StaticClass(), FTransform(FRotator(-40.f, 30.f, 0.f)));
	if (Sun)
	{
		Sun->GetLightComponent()->SetMobility(EComponentMobility::Movable);
		if (UDirectionalLightComponent* SunComponent = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
		{
			SunComponent->SetAtmosphereSunLight(true);
		}
		Sun->FinishSpawning(FTransform(FRotator(-40.f, 30.f, 0.f)));
	}
	World->SpawnActor<ASkyAtmosphere>(FVector::ZeroVector, FRotator::ZeroRotator);
	ASkyLight* Sky = World->SpawnActorDeferred<ASkyLight>(ASkyLight::StaticClass(), FTransform::Identity);
	if (Sky)
	{
		Sky->GetLightComponent()->SetMobility(EComponentMobility::Movable);
		Sky->GetLightComponent()->bRealTimeCapture = true;
		Sky->FinishSpawning(FTransform::Identity);
		Sky->GetLightComponent()->MarkRenderStateDirty();
		Sky->GetLightComponent()->RecaptureSky();
	}
}

AWayfarerNPC* AWayfarerTestGameMode::SpawnQuestGiver(const TArray<UQuestTemplate*>& Templates)
{
	// PNJ déjà placés dans le niveau : leur donner le modèle de test s'ils n'en ont pas.
	bool bFound = false;
	for (TActorIterator<AWayfarerNPC> It(GetWorld()); It; ++It)
	{
		bFound = true;
		It->bSpawnQuestItemNearGiver = true;	// pas de donjon jouable dans le niveau de test
		if (It->QuestTemplates.IsEmpty())
		{
			It->QuestTemplates.Append(Templates);
		}
		if (!It->Faction.IsValid())
		{
			It->Faction = FGameplayTag::RequestGameplayTag(WayfarerTest::FactionTag);
		}
	}
	if (bFound)
	{
		return nullptr;
	}

	// Sinon : un PNJ à 6 m devant le point de départ, tourné vers le joueur.
	const FTransform Transform(FRotator(0.f, 180.f, 0.f), FVector(600.f, 0.f, 92.f));
	AWayfarerNPC* Npc = GetWorld()->SpawnActorDeferred<AWayfarerNPC>(AWayfarerNPC::StaticClass(), Transform);
	if (!Npc)
	{
		return nullptr;
	}
	Npc->NpcId = TEXT("Npc_TestGiver");
	Npc->DisplayName = LOCTEXT("NpcName", "Aldric Venn");
	Npc->Faction = FGameplayTag::RequestGameplayTag(WayfarerTest::FactionTag);
	Npc->QuestTemplates.Append(Templates);
	// Niveau de test : pas de donjon jouable, l'objet apparaît autour du PNJ.
	Npc->bSpawnQuestItemNearGiver = true;
	// Points d'apparition de l'objet, dans le repère du PNJ (il regarde vers -X du monde).
	Npc->ItemSpawnPoints = {
		FVector(1800.f, 900.f, 0.f),
		FVector(1500.f, -1400.f, 0.f),
		FVector(-1200.f, 1600.f, 0.f),
		FVector(-1500.f, -1500.f, 0.f),
		FVector(2400.f, 0.f, 0.f),
	};
	Npc->FinishSpawning(Transform);
	return Npc;
}

void AWayfarerTestGameMode::StartPlay()
{
	UGameInstance* GameInstance = GetGameInstance();
	UWorldMapSubsystem* WorldMap = GameInstance->GetSubsystem<UWorldMapSubsystem>();
	UReputationSubsystem* Reputation = GameInstance->GetSubsystem<UReputationSubsystem>();
	UQuestSubsystem* Quests = GameInstance->GetSubsystem<UQuestSubsystem>();

	// 1) Données : carte, faction, modèle de quête (les sous-systèmes les gardent en vie).
	if (WorldMap && (!WorldMap->GetMap() || WorldMap->GetMap()->GetFName() != TEXT("WM_Test")))
	{
		UWorldMapDefinition* Existing = FindObject<UWorldMapDefinition>(WorldMap, TEXT("WM_Test"));
		WorldMap->SetMap(Existing ? Existing : BuildTestMap(WorldMap));
	}
	if (WorldMap && !WorldMap->HasActiveGame())
	{
		WorldMap->StartNewGame(TestSeed);
	}
	if (Reputation && !Reputation->GetFaction(FGameplayTag::RequestGameplayTag(WayfarerTest::FactionTag)))
	{
		Reputation->RegisterFaction(BuildTestFaction(Reputation));
	}
	TArray<UQuestTemplate*> Templates;
	if (Quests)
	{
		// Une seule fois par partie : NewObject refuse deux objets du même nom dans le même Outer.
		auto FindOrBuild = [this, Quests, &Templates](const TCHAR* Name, UQuestTemplate* (AWayfarerTestGameMode::*Build)(UObject*) const)
		{
			UQuestTemplate* Template = FindObject<UQuestTemplate>(Quests, Name);
			if (!Template)
			{
				Template = (this->*Build)(Quests);
				Quests->RegisterTemplate(Template);
			}
			Templates.Add(Template);
		};
		FindOrBuild(TEXT("QT_TestRetrieve"), &AWayfarerTestGameMode::BuildRetrieveTemplate);
		FindOrBuild(TEXT("QT_TestRescue"), &AWayfarerTestGameMode::BuildRescueTemplate);
		FindOrBuild(TEXT("QT_TestSlay"), &AWayfarerTestGameMode::BuildSlayTemplate);
	}

	// 2) Décor et PNJ (avant Super::StartPlay : ils reçoivent BeginPlay avec le reste du niveau).
	if (bSpawnEnvironmentIfMissing)
	{
		SpawnEnvironment();
	}
	if (!Templates.IsEmpty())
	{
		SpawnQuestGiver(Templates);
	}

	// 3) Joueur : sans PlayerStart, il apparaît à l'origine, avant que le sol existe.
	if (!TActorIterator<APlayerStart>(GetWorld()))
	{
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			if (APawn* Pawn = It->Get() ? It->Get()->GetPawn() : nullptr)
			{
				Pawn->TeleportTo(FVector(0.f, 0.f, 120.f), FRotator::ZeroRotator);
				It->Get()->SetControlRotation(FRotator::ZeroRotator);
			}
		}
	}

	Super::StartPlay();
}

#undef LOCTEXT_NAMESPACE
