#include "TravelSubsystem.h"

#include "Engine/GameInstance.h"
#include "GameTimeSubsystem.h"
#include "RPGSeed.h"
#include "WorldMapDefinition.h"
#include "WorldMapSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(TravelSubsystem)

namespace
{
	constexpr float EncounterChunkHours = 6.f;

	struct FTravelNode
	{
		FVector2D Position;
		FName LocationId;
	};

	struct FTravelEdge
	{
		int32 To = INDEX_NONE;
		float Hours = 0.f;
		float Km = 0.f;
	};
}

void UTravelSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UWorldMapSubsystem>();
	Collection.InitializeDependency<UGameTimeSubsystem>();
}

UWorldMapSubsystem* UTravelSubsystem::GetWorldMap() const
{
	return GetGameInstance()->GetSubsystem<UWorldMapSubsystem>();
}

float UTravelSubsystem::GetSpeedKmPerHour(const FTravelOptions& Options) const
{
	float Speed = FootKmPerHour;
	switch (Options.Mode)
	{
	case ETravelMode::Horse: Speed = HorseKmPerHour; break;
	case ETravelMode::Ship:  Speed = ShipKmPerHour; break;
	default: break;
	}
	return Options.bCautious && Options.Mode != ETravelMode::Ship ? Speed * CautiousSpeedFactor : Speed;
}

float UTravelSubsystem::GetBiomeSpeedFactor(EBiome Biome) const
{
	switch (Biome)
	{
	case EBiome::Plains:    return 1.f;
	case EBiome::Coast:     return 0.95f;
	case EBiome::Forest:    return 0.75f;
	case EBiome::Hills:     return 0.7f;
	case EBiome::Desert:    return 0.65f;
	case EBiome::Tundra:    return 0.6f;
	case EBiome::Swamp:     return 0.5f;
	case EBiome::Mountains: return 0.4f;
	default:                return 1.f;
	}
}

float UTravelSubsystem::GetHoursPerDay(const FTravelOptions& Options) const
{
	return Options.Lodging == ETravelLodging::Inns ? HoursPerDayInns : HoursPerDayCamping;
}

float UTravelSubsystem::ToTotalHours(float MovingHours, const FTravelOptions& Options, int32& OutNights) const
{
	if (Options.Mode == ETravelMode::Ship)
	{
		// Le bateau navigue jour et nuit.
		OutNights = 0;
		return MovingHours;
	}
	const float HoursPerDay = FMath::Clamp(GetHoursPerDay(Options), 1.f, 24.f);
	OutNights = FMath::Max(0, FMath::CeilToInt(MovingHours / HoursPerDay) - 1);
	return MovingHours + OutNights * (24.f - HoursPerDay);
}

float UTravelSubsystem::GetEncounterChance(const FTravelOptions& Options, FVector2D Position, float MovingHours) const
{
	float Chance = SeaEncounterChancePer6h;
	if (Options.Mode != ETravelMode::Ship)
	{
		const UWorldMapSubsystem* Map = GetWorldMap();
		const FMapRegionDef* Region = Map ? Map->GetRegionDef(Map->FindRegionAt(Position)) : nullptr;
		Chance = Region ? Region->EncounterChancePer6h : 0.1f;
		if (Options.Lodging == ETravelLodging::Inns)
		{
			Chance *= InnEncounterFactor;
		}
		if (Options.Mode == ETravelMode::Horse)
		{
			Chance *= HorseEncounterFactor;
		}
		if (Options.bCautious)
		{
			Chance *= CautiousEncounterFactor;
		}
	}
	return FMath::Clamp(Chance * MovingHours / EncounterChunkHours, 0.f, 1.f);
}

FVector2D UTravelSubsystem::GetPositionAt(const FTravelPlan& Plan, float MovingHours) const
{
	if (Plan.Waypoints.IsEmpty())
	{
		return FVector2D::ZeroVector;
	}
	float Remaining = MovingHours;
	for (int32 I = 0; I < Plan.SegmentHours.Num() && I + 1 < Plan.Waypoints.Num(); ++I)
	{
		const float Hours = Plan.SegmentHours[I];
		if (Remaining <= Hours && Hours > KINDA_SMALL_NUMBER)
		{
			return FMath::Lerp(Plan.Waypoints[I], Plan.Waypoints[I + 1], static_cast<double>(Remaining / Hours));
		}
		Remaining -= Hours;
	}
	return Plan.Waypoints.Last();
}

int32 UTravelSubsystem::ComputeGold(const FTravelPlan& Plan, float MovingHours, int32 Nights) const
{
	int32 Gold = 0;
	if (Plan.Options.Mode == ETravelMode::Ship)
	{
		const float Fraction = Plan.MovingHours > 0.f ? MovingHours / Plan.MovingHours : 1.f;
		Gold += FMath::CeilToInt(Plan.DistanceKm * Fraction * ShipCostPerKm);
	}
	else if (Plan.Options.Lodging == ETravelLodging::Inns)
	{
		Gold += Nights * InnCostPerNight;
	}
	return Gold;
}

FTravelPlan UTravelSubsystem::PlanTravel(FName Destination, const FTravelOptions& Options) const
{
	const UWorldMapSubsystem* Map = GetWorldMap();
	if (!Map)
	{
		return FTravelPlan();
	}
	return PlanFrom(Map->GetPlayerMapPosition(), Map->GetCurrentLocationId(), Destination, Options, /*bAllRoutes*/ false);
}

float UTravelSubsystem::EstimateTravelHours(FName From, FName To) const
{
	const UWorldMapSubsystem* Map = GetWorldMap();
	const FMapLocationDef* FromDef = Map ? Map->GetLocationDef(From) : nullptr;
	if (!FromDef)
	{
		return 0.f;
	}
	const FTravelPlan Plan = PlanFrom(FromDef->MapPosition, From, To, FTravelOptions(), /*bAllRoutes*/ true);
	return Plan.bValid ? Plan.TotalHours : 0.f;
}

FTravelPlan UTravelSubsystem::PlanFrom(FVector2D StartPosition, FName StartLocation, FName Destination, const FTravelOptions& Options, bool bAllRoutes) const
{
	FTravelPlan Plan;
	Plan.Destination = Destination;
	Plan.Options = Options;

	const UWorldMapSubsystem* WorldMap = GetWorldMap();
	const UWorldMapDefinition* Map = WorldMap ? WorldMap->GetMap() : nullptr;
	const FMapLocationDef* Dest = WorldMap ? WorldMap->GetLocationDef(Destination) : nullptr;
	if (!Map || !Dest || Destination == StartLocation)
	{
		return Plan;
	}

	if (!bAllRoutes)
	{
		const ELocationKnowledge DestKnowledge = WorldMap->GetKnowledge(Destination);
		if (DestKnowledge == ELocationKnowledge::Unknown)
		{
			return Plan;
		}
		Plan.bSearchArea = DestKnowledge == ELocationKnowledge::Rumored;
	}

	const bool bShip = Options.Mode == ETravelMode::Ship;
	if (bShip)
	{
		const FMapLocationDef* StartDef = WorldMap->GetLocationDef(StartLocation);
		if (!StartDef || !StartDef->bIsPort || !Dest->bIsPort)
		{
			return Plan;
		}
	}

	// Noeuds : 0 = départ, 1 = destination, puis les lieux connus.
	TArray<FTravelNode> Nodes;
	TMap<FName, int32> NodeOf;
	Nodes.Add({ StartPosition, StartLocation });
	Nodes.Add({ Dest->MapPosition, Destination });
	NodeOf.Add(Destination, 1);
	if (!StartLocation.IsNone())
	{
		NodeOf.Add(StartLocation, 0);
	}
	for (const FMapLocationDef& Location : Map->Locations)
	{
		if (NodeOf.Contains(Location.Id))
		{
			continue;
		}
		if (!bAllRoutes && WorldMap->GetKnowledge(Location.Id) < ELocationKnowledge::Known)
		{
			continue;
		}
		NodeOf.Add(Location.Id, Nodes.Add({ Location.MapPosition, Location.Id }));
	}

	const float Speed = FMath::Max(GetSpeedKmPerHour(Options), 0.1f);
	TArray<TArray<FTravelEdge>> Adjacency;
	Adjacency.SetNum(Nodes.Num());
	auto AddEdge = [&](int32 A, int32 B, float SpeedFactor)
	{
		const float Km = static_cast<float>(FVector2D::Distance(Nodes[A].Position, Nodes[B].Position));
		const float Hours = Km / (Speed * FMath::Max(SpeedFactor, 0.05f));
		Adjacency[A].Add({ B, Hours, Km });
		Adjacency[B].Add({ A, Hours, Km });
	};

	for (const FMapRouteDef& Route : Map->Routes)
	{
		const bool bSeaRoute = Route.Type == ERouteType::SeaRoute;
		if (bSeaRoute != bShip)
		{
			continue;
		}
		const int32* A = NodeOf.Find(Route.From);
		const int32* B = NodeOf.Find(Route.To);
		if (A && B)
		{
			AddEdge(*A, *B, Route.Type == ERouteType::Trail ? TrailSpeedFactor : 1.f);
		}
	}

	if (!bShip)
	{
		// Raccourcis hors route : du départ vers tout lieu, de tout lieu vers la destination.
		auto OffRoadFactor = [&](int32 A, int32 B)
		{
			const FVector2D Mid = (Nodes[A].Position + Nodes[B].Position) * 0.5;
			const FMapRegionDef* Region = WorldMap->GetRegionDef(WorldMap->FindRegionAt(Mid));
			return OffRoadSpeedFactor * GetBiomeSpeedFactor(Region ? Region->DefaultBiome : EBiome::Plains);
		};
		for (int32 I = 1; I < Nodes.Num(); ++I)
		{
			AddEdge(0, I, OffRoadFactor(0, I));
		}
		for (int32 I = 2; I < Nodes.Num(); ++I)
		{
			AddEdge(I, 1, OffRoadFactor(I, 1));
		}
	}

	// Dijkstra (quelques centaines de lieux : la version quadratique suffit).
	const int32 N = Nodes.Num();
	TArray<float> Cost;
	TArray<int32> Previous;
	TArray<float> PreviousHours;
	TArray<bool> Done;
	Cost.Init(TNumericLimits<float>::Max(), N);
	Previous.Init(INDEX_NONE, N);
	PreviousHours.Init(0.f, N);
	Done.Init(false, N);
	Cost[0] = 0.f;
	for (int32 Iter = 0; Iter < N; ++Iter)
	{
		int32 Current = INDEX_NONE;
		for (int32 I = 0; I < N; ++I)
		{
			if (!Done[I] && Cost[I] < TNumericLimits<float>::Max() && (Current == INDEX_NONE || Cost[I] < Cost[Current]))
			{
				Current = I;
			}
		}
		if (Current == INDEX_NONE || Current == 1)
		{
			break;
		}
		Done[Current] = true;
		for (const FTravelEdge& Edge : Adjacency[Current])
		{
			if (!Done[Edge.To] && Cost[Current] + Edge.Hours < Cost[Edge.To])
			{
				Cost[Edge.To] = Cost[Current] + Edge.Hours;
				Previous[Edge.To] = Current;
				PreviousHours[Edge.To] = Edge.Hours;
			}
		}
	}
	if (Previous[1] == INDEX_NONE)
	{
		return Plan;
	}

	TArray<int32> Path;
	for (int32 Node = 1; Node != INDEX_NONE; Node = Previous[Node])
	{
		Path.Insert(Node, 0);
	}
	for (int32 I = 0; I < Path.Num(); ++I)
	{
		Plan.Waypoints.Add(Nodes[Path[I]].Position);
		if (I > 0)
		{
			Plan.SegmentHours.Add(PreviousHours[Path[I]]);
			Plan.DistanceKm += static_cast<float>(FVector2D::Distance(Nodes[Path[I - 1]].Position, Nodes[Path[I]].Position));
		}
	}

	Plan.MovingHours = Cost[1];
	Plan.TotalHours = ToTotalHours(Plan.MovingHours, Options, Plan.Nights);
	Plan.EstimatedGoldCost = ComputeGold(Plan, Plan.MovingHours, Plan.Nights);

	float NoEncounter = 1.f;
	for (float T = 0.f; T < Plan.MovingHours; T += EncounterChunkHours)
	{
		const float Len = FMath::Min(EncounterChunkHours, Plan.MovingHours - T);
		NoEncounter *= 1.f - GetEncounterChance(Options, GetPositionAt(Plan, T + Len * 0.5f), Len);
	}
	Plan.EncounterRisk = 1.f - NoEncounter;
	Plan.bValid = true;
	return Plan;
}

FTravelResult UTravelSubsystem::ExecuteTravel(const FTravelPlan& Plan)
{
	FTravelResult Result;
	Result.Destination = Plan.Destination;

	UWorldMapSubsystem* Map = GetWorldMap();
	UGameTimeSubsystem* Time = GetGameInstance()->GetSubsystem<UGameTimeSubsystem>();
	const FMapLocationDef* Dest = Map ? Map->GetLocationDef(Plan.Destination) : nullptr;
	if (!Plan.bValid || !Dest || !Time)
	{
		OnTravelFinished.Broadcast(Result);
		return Result;
	}

	// Tirage déterministe : même départ, même heure, même destination = même voyage.
	const uint32 DepartureMinute = static_cast<uint32>(FMath::FloorToInt64(Time->GetTotalMinutes()));
	FRandomStream Stream(static_cast<int32>(FRPGSeed::Hash(Map->GetWorldSeed(), Plan.Destination, DepartureMinute)));

	float StopAt = -1.f;
	for (float T = 0.f; T < Plan.MovingHours; T += EncounterChunkHours)
	{
		const float Len = FMath::Min(EncounterChunkHours, Plan.MovingHours - T);
		if (Stream.FRand() < GetEncounterChance(Plan.Options, GetPositionAt(Plan, T + Len * 0.5f), Len))
		{
			StopAt = T + Stream.FRand() * Len;
			break;
		}
	}

	int32 Nights = 0;
	if (StopAt >= 0.f)
	{
		Result.Outcome = ETravelOutcome::Encounter;
		Result.HoursElapsed = ToTotalHours(StopAt, Plan.Options, Nights);
		Result.StopPosition = GetPositionAt(Plan, StopAt);
		Result.GoldSpent = ComputeGold(Plan, StopAt, Nights);
		Result.EncounterSeed = static_cast<int32>(Stream.GetUnsignedInt());
		Result.bAtSea = Plan.Options.Mode == ETravelMode::Ship;
		PendingDestination = Plan.Destination;
		PendingOptions = Plan.Options;
		Map->SetPlayerPosition(Result.StopPosition, NAME_None);
	}
	else
	{
		Result.Outcome = ETravelOutcome::Arrived;
		Result.HoursElapsed = Plan.TotalHours;
		Result.StopPosition = Dest->MapPosition;
		Result.GoldSpent = ComputeGold(Plan, Plan.MovingHours, Plan.Nights);
		PendingDestination = NAME_None;
		Map->SetPlayerPosition(Dest->MapPosition, Plan.Destination);
	}

	// Après la mise à jour de la position : les événements horaires (échéances...) voient l'état final.
	Time->AdvanceTime(Result.HoursElapsed);
	OnTravelFinished.Broadcast(Result);
	return Result;
}

FTravelResult UTravelSubsystem::ResumeTravel()
{
	if (PendingDestination.IsNone())
	{
		return FTravelResult();
	}
	const FTravelPlan Plan = PlanTravel(PendingDestination, PendingOptions);
	if (!Plan.bValid)
	{
		FTravelResult Failed;
		Failed.Destination = PendingDestination;
		return Failed;
	}
	return ExecuteTravel(Plan);
}
