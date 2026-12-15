#include "LocationSubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "LocationActors.h"
#include "LocationGenerator.h"
#include "RPGSeed.h"
#include "TravelSubsystem.h"
#include "WorldDeltaSubsystem.h"
#include "WorldMapSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(LocationSubsystem)

#define LOCTEXT_NAMESPACE "RPGWorldMap"

DEFINE_LOG_CATEGORY_STATIC(LogLocation, Log, All);

namespace
{
	constexpr uint32 SaltSearchArea = 0x53524348; // "SRCH"
}

void ULocationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UWorldMapSubsystem>();
	Collection.InitializeDependency<UWorldDeltaSubsystem>();
	Collection.InitializeDependency<UTravelSubsystem>();
}

bool ULocationSubsystem::EnterLocation(FName LocationId, bool bOpenLevel)
{
	UWorldMapSubsystem* Map = GetGameInstance()->GetSubsystem<UWorldMapSubsystem>();
	const FMapLocationDef* Def = Map ? Map->GetLocationDef(LocationId) : nullptr;
	if (!Def)
	{
		UE_LOG(LogLocation, Warning, TEXT("Lieu inconnu : %s"), *LocationId.ToString());
		return false;
	}

	FLocationContext Context;
	Context.MapPosition = Def->MapPosition;
	Context.RegionId = Def->Region;
	Context.Biome = Map->GetLocationBiome(LocationId);
	Context.Faction = Map->GetLocationFaction(LocationId);

	TSoftObjectPtr<UWorld> Level = LocationLevel;
	if (Map->GetKnowledge(LocationId) == ELocationKnowledge::Rumored)
	{
		// Fouille des environs : une zone naturelle où l'entrée est cachée.
		Context.Type = ELocationType::Wilderness;
		Context.HiddenSiteId = LocationId;
		Context.Size = 1;
		Context.Seed = static_cast<int32>(FRPGSeed::Hash(Map->GetWorldSeed(), LocationId, SaltSearchArea));
		Context.DisplayName = LOCTEXT("SearchArea", "Environs inexplorés");
		Map->SetPlayerPosition(Def->MapPosition, NAME_None);
	}
	else
	{
		Context.LocationId = LocationId;
		Context.Type = Def->Type;
		Context.Size = Def->Size;
		Context.Seed = Map->GetLocationSeed(LocationId);
		Context.DisplayName = Def->Name;
		Context.LocationTags = Def->Tags;
		Context.DungeonTheme = Def->DungeonTheme;
		Map->SetPlayerPosition(Def->MapPosition, LocationId);
		if (!Def->HandcraftedLevel.IsNull())
		{
			Level = Def->HandcraftedLevel;
		}
	}

	BeginLocation(MoveTemp(Context), Level, bOpenLevel);
	return true;
}

bool ULocationSubsystem::EnterEncounter(const FTravelResult& TravelResult, bool bOpenLevel)
{
	UWorldMapSubsystem* Map = GetGameInstance()->GetSubsystem<UWorldMapSubsystem>();
	if (!Map || TravelResult.Outcome != ETravelOutcome::Encounter)
	{
		return false;
	}

	FLocationContext Context;
	Context.bIsEncounter = true;
	Context.Type = ELocationType::Wilderness;
	Context.Size = 1;
	Context.Seed = TravelResult.EncounterSeed;
	Context.MapPosition = TravelResult.StopPosition;
	Context.RegionId = Map->FindRegionAt(TravelResult.StopPosition);
	Context.DisplayName = LOCTEXT("Encounter", "En chemin");
	if (const FMapRegionDef* Region = Map->GetRegionDef(Context.RegionId))
	{
		Context.Biome = Region->DefaultBiome;
		Context.Faction = Region->Faction;
	}
	if (TravelResult.bAtSea)
	{
		Context.Biome = EBiome::Coast;
	}

	// Chaque rencontre est neuve : on oublie ce que le joueur a fait à la précédente.
	if (UWorldDeltaSubsystem* Deltas = GetGameInstance()->GetSubsystem<UWorldDeltaSubsystem>())
	{
		Deltas->ClearScope(Context.GetDeltaScope());
	}

	BeginLocation(MoveTemp(Context), LocationLevel, bOpenLevel);
	return true;
}

FTravelResult ULocationSubsystem::TravelTo(const FTravelPlan& Plan)
{
	UTravelSubsystem* Travel = GetGameInstance()->GetSubsystem<UTravelSubsystem>();
	return Travel ? EnterAfterTravel(Travel->ExecuteTravel(Plan)) : FTravelResult();
}

FTravelResult ULocationSubsystem::ResumeTravel()
{
	UTravelSubsystem* Travel = GetGameInstance()->GetSubsystem<UTravelSubsystem>();
	return Travel ? EnterAfterTravel(Travel->ResumeTravel()) : FTravelResult();
}

FTravelResult ULocationSubsystem::EnterAfterTravel(const FTravelResult& Result)
{
	if (Result.Outcome == ETravelOutcome::Arrived)
	{
		EnterLocation(Result.Destination);
	}
	else if (Result.Outcome == ETravelOutcome::Encounter)
	{
		EnterEncounter(Result);
	}
	return Result;
}

void ULocationSubsystem::BeginLocation(FLocationContext&& Context, const TSoftObjectPtr<UWorld>& Level, bool bOpenLevel)
{
	OnBuildContext.Broadcast(Context);
	CurrentContext = MoveTemp(Context);
	bHasLocation = true;
	bPendingBuild = true;

	if (bOpenLevel)
	{
		if (Level.IsNull())
		{
			UE_LOG(LogLocation, Error, TEXT("LocationLevel n'est pas configuré (DefaultGame.ini)."));
			return;
		}
		UGameplayStatics::OpenLevelBySoftObjectPtr(GetGameInstance(), Level);
	}
}

ULocationGenerator* ULocationSubsystem::ResolveGenerator(const FLocationContext& Context, const FMapLocationDef* Def)
{
	if (Def && Def->GeneratorOverride && !Context.bIsEncounter && Context.HiddenSiteId.IsNone())
	{
		return Def->GeneratorOverride;
	}
	if (!LoadedGeneratorSet)
	{
		LoadedGeneratorSet = GeneratorSet.LoadSynchronous();
	}
	if (!LoadedGeneratorSet)
	{
		return nullptr;
	}
	if (Context.bIsEncounter || !Context.HiddenSiteId.IsNone())
	{
		return LoadedGeneratorSet->EncounterGenerator ? LoadedGeneratorSet->EncounterGenerator.Get() : LoadedGeneratorSet->FindGenerator(ELocationType::Wilderness);
	}
	return LoadedGeneratorSet->FindGenerator(Context.Type);
}

bool ULocationSubsystem::BuildPendingLocation(UWorld* World, FTransform& OutPlayerStart)
{
	if (!bPendingBuild || !World)
	{
		return false;
	}
	bPendingBuild = false;

	UWorldMapSubsystem* Map = GetGameInstance()->GetSubsystem<UWorldMapSubsystem>();
	if (UWorldDeltaSubsystem* Deltas = GetGameInstance()->GetSubsystem<UWorldDeltaSubsystem>())
	{
		Deltas->SetActiveScope(CurrentContext.GetDeltaScope());
	}
	if (Map && !CurrentContext.LocationId.IsNone())
	{
		Map->MarkVisited(CurrentContext.LocationId);
	}

	const FMapLocationDef* Def = Map ? Map->GetLocationDef(CurrentContext.LocationId) : nullptr;
	if (Def && !Def->HandcraftedLevel.IsNull())
	{
		// Lieu fait main : rien à générer, le joueur part du PlayerStart du niveau.
		OnLocationBuilt.Broadcast(CurrentContext);
		return false;
	}

	ULocationGenerator* Template = ResolveGenerator(CurrentContext, Def);
	if (!Template)
	{
		UE_LOG(LogLocation, Error, TEXT("Aucun générateur pour le lieu %s (type %d)."),
			*CurrentContext.LocationId.ToString(), static_cast<int32>(CurrentContext.Type));
		return false;
	}

	// Copie : le modèle vit dans un asset, la copie peut garder un état pendant la construction.
	ULocationGenerator* Generator = DuplicateObject<ULocationGenerator>(Template, this);
	FLocationBuildResult Result;
	Generator->Build(World, CurrentContext, Result);

	if (Result.PlayableBounds.IsValid)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ALocationBoundary* Boundary = World->SpawnActor<ALocationBoundary>(ALocationBoundary::StaticClass(), FTransform::Identity, Params))
		{
			Boundary->SetBounds(Result.PlayableBounds);
		}
	}

	UE_LOG(LogLocation, Log, TEXT("Lieu construit : %s (seed %d)."), *CurrentContext.DisplayName.ToString(), CurrentContext.Seed);
	OutPlayerStart = Result.PlayerStart;
	OnLocationBuilt.Broadcast(CurrentContext);
	return true;
}

void ULocationSubsystem::RequestLeave()
{
	OnLeaveRequested.Broadcast();
}

void ULocationSubsystem::OnPostLoad()
{
	// Le niveau rouvert par le chargement doit reconstruire le lieu sauvegardé.
	bPendingBuild = bHasLocation;
}

#undef LOCTEXT_NAMESPACE
