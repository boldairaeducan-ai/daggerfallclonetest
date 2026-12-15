#include "WorldMapSubsystem.h"

#include "RPGSeed.h"
#include "WorldMapDefinition.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(WorldMapSubsystem)

DEFINE_LOG_CATEGORY_STATIC(LogWorldMap, Log, All);

namespace
{
	constexpr uint32 SaltLocationContent = 0x4C4F4331; // "LOC1"
	constexpr uint32 SaltRumor = 0x52554D52;           // "RUMR"

	bool IsInsidePolygon(const FVector2D& P, const TArray<FVector2D>& Polygon)
	{
		bool bInside = false;
		for (int32 I = 0, J = Polygon.Num() - 1; I < Polygon.Num(); J = I++)
		{
			const FVector2D& A = Polygon[I];
			const FVector2D& B = Polygon[J];
			if ((A.Y > P.Y) != (B.Y > P.Y) && P.X < (B.X - A.X) * (P.Y - A.Y) / (B.Y - A.Y) + A.X)
			{
				bInside = !bInside;
			}
		}
		return bInside;
	}
}

void UWorldMapSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LoadMap();
}

void UWorldMapSubsystem::LoadMap()
{
	Map = DefaultMap.IsNull() ? nullptr : DefaultMap.LoadSynchronous();
	if (!Map)
	{
		UE_LOG(LogWorldMap, Log, TEXT("Pas de carte par défaut (DefaultMap dans DefaultGame.ini)."));
	}
	BuildIndex();
}

void UWorldMapSubsystem::SetMap(UWorldMapDefinition* InMap)
{
	Map = InMap;
	BuildIndex();
}

void UWorldMapSubsystem::BuildIndex()
{
	LocationIndex.Reset();
	RegionIndex.Reset();
	if (!Map)
	{
		return;
	}
	for (int32 I = 0; I < Map->Locations.Num(); ++I)
	{
		LocationIndex.Add(Map->Locations[I].Id, I);
	}
	for (int32 I = 0; I < Map->Regions.Num(); ++I)
	{
		RegionIndex.Add(Map->Regions[I].Id, I);
	}
}

void UWorldMapSubsystem::OnPostLoad()
{
	if (!Map)
	{
		LoadMap();
	}
}

void UWorldMapSubsystem::StartNewGame(int32 InSeed)
{
	// Seul endroit où un aléa non déterministe est voulu : le choix de la seed.
	WorldSeed = InSeed != 0 ? InSeed : FMath::RandRange(1, MAX_int32 - 1);
	bGameStarted = true;
	Knowledge.Reset();
	RevealedRegions.Reset();

	if (const FMapLocationDef* Start = Map ? GetLocationDef(Map->StartLocation) : nullptr)
	{
		SetPlayerPosition(Start->MapPosition, Start->Id);
		RevealLocation(Start->Id);
	}
}

const FMapLocationDef* UWorldMapSubsystem::GetLocationDef(FName LocationId) const
{
	const int32* Index = LocationIndex.Find(LocationId);
	return Index && Map ? &Map->Locations[*Index] : nullptr;
}

const FMapRegionDef* UWorldMapSubsystem::GetRegionDef(FName RegionId) const
{
	const int32* Index = RegionIndex.Find(RegionId);
	return Index && Map ? &Map->Regions[*Index] : nullptr;
}

bool UWorldMapSubsystem::FindLocation(FName LocationId, FMapLocationDef& OutLocation) const
{
	if (const FMapLocationDef* Location = GetLocationDef(LocationId))
	{
		OutLocation = *Location;
		return true;
	}
	return false;
}

bool UWorldMapSubsystem::FindRegion(FName RegionId, FMapRegionDef& OutRegion) const
{
	if (const FMapRegionDef* Region = GetRegionDef(RegionId))
	{
		OutRegion = *Region;
		return true;
	}
	return false;
}

EBiome UWorldMapSubsystem::GetLocationBiome(FName LocationId) const
{
	const FMapLocationDef* Location = GetLocationDef(LocationId);
	if (!Location)
	{
		return EBiome::Plains;
	}
	if (!Location->bUseRegionBiome)
	{
		return Location->Biome;
	}
	const FMapRegionDef* Region = GetRegionDef(Location->Region);
	return Region ? Region->DefaultBiome : Location->Biome;
}

FGameplayTag UWorldMapSubsystem::GetLocationFaction(FName LocationId) const
{
	const FMapLocationDef* Location = GetLocationDef(LocationId);
	if (!Location)
	{
		return FGameplayTag();
	}
	if (Location->Faction.IsValid())
	{
		return Location->Faction;
	}
	const FMapRegionDef* Region = GetRegionDef(Location->Region);
	return Region ? Region->Faction : FGameplayTag();
}

FName UWorldMapSubsystem::FindRegionAt(FVector2D MapPosition) const
{
	if (!Map)
	{
		return NAME_None;
	}
	for (const FMapRegionDef& Region : Map->Regions)
	{
		if (Region.Outline.Num() >= 3 && IsInsidePolygon(MapPosition, Region.Outline))
		{
			return Region.Id;
		}
	}
	// Pas de contour dessiné : région du lieu le plus proche.
	double BestDistSq = TNumericLimits<double>::Max();
	FName Best = NAME_None;
	for (const FMapLocationDef& Location : Map->Locations)
	{
		const double DistSq = FVector2D::DistSquared(Location.MapPosition, MapPosition);
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Location.Region;
		}
	}
	return Best;
}

TArray<FName> UWorldMapSubsystem::FindLocationsNear(FVector2D MapPosition, float RadiusKm, ELocationType Type, bool bAnyType, bool bIncludeUnknown) const
{
	TArray<TPair<double, FName>> Found;
	if (Map)
	{
		const double RadiusSq = FMath::Square(static_cast<double>(RadiusKm));
		for (const FMapLocationDef& Location : Map->Locations)
		{
			if (!bAnyType && Location.Type != Type)
			{
				continue;
			}
			if (!bIncludeUnknown && GetKnowledge(Location.Id) == ELocationKnowledge::Unknown)
			{
				continue;
			}
			const double DistSq = FVector2D::DistSquared(Location.MapPosition, MapPosition);
			if (DistSq <= RadiusSq)
			{
				Found.Emplace(DistSq, Location.Id);
			}
		}
	}
	// Tri stable : à distance égale, l'ordre de la carte décide (déterminisme des quêtes).
	Found.StableSort([](const TPair<double, FName>& A, const TPair<double, FName>& B) { return A.Key < B.Key; });

	TArray<FName> Result;
	Result.Reserve(Found.Num());
	for (const TPair<double, FName>& Pair : Found)
	{
		Result.Add(Pair.Value);
	}
	return Result;
}

int32 UWorldMapSubsystem::GetLocationSeed(FName LocationId) const
{
	return static_cast<int32>(FRPGSeed::Hash(WorldSeed, LocationId, SaltLocationContent));
}

ELocationKnowledge UWorldMapSubsystem::GetDefaultKnowledge(const FMapLocationDef& Location) const
{
	return Location.Visibility == EMapVisibility::Known && IsRegionRevealed(Location.Region)
		? ELocationKnowledge::Known
		: ELocationKnowledge::Unknown;
}

ELocationKnowledge UWorldMapSubsystem::GetKnowledge(FName LocationId) const
{
	const FMapLocationDef* Location = GetLocationDef(LocationId);
	if (!Location)
	{
		return ELocationKnowledge::Unknown;
	}
	const ELocationKnowledge Default = GetDefaultKnowledge(*Location);
	const ELocationKnowledge* Override = Knowledge.Find(LocationId);
	return Override && *Override > Default ? *Override : Default;
}

bool UWorldMapSubsystem::IsRegionRevealed(FName RegionId) const
{
	const FMapRegionDef* Region = GetRegionDef(RegionId);
	return Region && (Region->bStartsRevealed || RevealedRegions.Contains(RegionId));
}

void UWorldMapSubsystem::SetKnowledge(FName LocationId, ELocationKnowledge NewKnowledge)
{
	const FMapLocationDef* Location = GetLocationDef(LocationId);
	if (!Location || NewKnowledge <= GetKnowledge(LocationId))
	{
		return;
	}
	Knowledge.Add(LocationId, NewKnowledge);
	RevealRegion(Location->Region);
	OnLocationKnowledgeChanged.Broadcast(LocationId, NewKnowledge);
}

void UWorldMapSubsystem::RevealLocation(FName LocationId, bool bRumorOnly)
{
	SetKnowledge(LocationId, bRumorOnly ? ELocationKnowledge::Rumored : ELocationKnowledge::Known);
}

void UWorldMapSubsystem::MarkVisited(FName LocationId)
{
	SetKnowledge(LocationId, ELocationKnowledge::Visited);
}

void UWorldMapSubsystem::RevealRegion(FName RegionId)
{
	if (GetRegionDef(RegionId) && !IsRegionRevealed(RegionId))
	{
		RevealedRegions.Add(RegionId);
		OnRegionRevealed.Broadcast(RegionId);
	}
}

TArray<FName> UWorldMapSubsystem::GetVisibleLocations() const
{
	TArray<FName> Result;
	if (Map)
	{
		for (const FMapLocationDef& Location : Map->Locations)
		{
			if (GetKnowledge(Location.Id) != ELocationKnowledge::Unknown)
			{
				Result.Add(Location.Id);
			}
		}
	}
	return Result;
}

FName UWorldMapSubsystem::PickRumor(FVector2D Near, float RadiusKm, int32 RumorSeed) const
{
	TArray<FName> Candidates = FindLocationsNear(Near, RadiusKm, ELocationType::Dungeon, /*bAnyType*/ true, /*bIncludeUnknown*/ true);
	Candidates.RemoveAll([this](FName Id) { return GetKnowledge(Id) != ELocationKnowledge::Unknown; });
	if (Candidates.IsEmpty())
	{
		return NAME_None;
	}
	FRandomStream Stream(static_cast<int32>(FRPGSeed::Hash(WorldSeed, FIntPoint(RumorSeed, 0), SaltRumor)));
	return Candidates[Stream.RandRange(0, Candidates.Num() - 1)];
}

void UWorldMapSubsystem::SetPlayerPosition(FVector2D MapPosition, FName AtLocation)
{
	PlayerMapPosition = MapPosition;
	CurrentLocationId = AtLocation;
}
