#include "WorldGenSubsystem.h"

#include "ProceduralNameGenerator.h"
#include "RPGSeed.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(WorldGenSubsystem)

DEFINE_LOG_CATEGORY_STATIC(LogWorldGen, Log, All);

namespace WorldGenSalt
{
	// Un "sel" différent par usage : deux systèmes ne tirent jamais la même suite.
	constexpr uint32 Terrain = 1;
	constexpr uint32 Regions = 2;
	constexpr uint32 Locations = 3;
	constexpr uint32 Cell = 4;
}

void UWorldGenSubsystem::GenerateWorld(int32 InSeed, const FWorldGenParams& InParams)
{
	const double StartTime = FPlatformTime::Seconds();

	WorldSeed = InSeed;
	Params = InParams;
	Params.GridWidth = FMath::Max(Params.GridWidth, 16);
	Params.GridHeight = FMath::Max(Params.GridHeight, 16);
	Params.RegionCount = FMath::Max(Params.RegionCount, 1);

	Locations.Reset();
	Regions.Reset();
	Roads.Reset();
	LocationsByCell.Reset();

	GenerateTerrain();
	GenerateRegions();
	GenerateLocations();
	GenerateRoads();

	bGenerated = true;

	UE_LOG(LogWorldGen, Log, TEXT("Monde généré (seed %d) : %d régions, %d lieux, %d routes en %.0f ms"),
		WorldSeed, Regions.Num(), Locations.Num(), Roads.Num(), (FPlatformTime::Seconds() - StartTime) * 1000.0);
}

void UWorldGenSubsystem::OnPostLoad()
{
	if (bGenerated)
	{
		GenerateWorld(WorldSeed, Params);
	}
}

float UWorldGenSubsystem::FractalNoise(float X, float Y, const FVector2D& Offset, int32 Octaves) const
{
	float Sum = 0.f;
	float Amplitude = 1.f;
	float Frequency = Params.NoiseScale;
	float Norm = 0.f;
	for (int32 Octave = 0; Octave < Octaves; ++Octave)
	{
		Sum += Amplitude * FMath::PerlinNoise2D(FVector2D(X * Frequency, Y * Frequency) + Offset);
		Norm += Amplitude;
		Amplitude *= 0.5f;
		Frequency *= 2.f;
	}
	return Sum / Norm; // ~[-1, 1]
}

void UWorldGenSubsystem::GenerateTerrain()
{
	const int32 Count = Params.GridWidth * Params.GridHeight;
	Elevation.SetNumUninitialized(Count);
	Moisture.SetNumUninitialized(Count);
	Biomes.SetNumUninitialized(Count);

	// Le bruit de Perlin du moteur est fixe : la seed décale l'échantillonnage.
	FRandomStream Stream = FRPGSeed::MakeStream(WorldSeed, FIntPoint::ZeroValue, WorldGenSalt::Terrain);
	const FVector2D ElevationOffset(Stream.FRandRange(-10000.f, 10000.f), Stream.FRandRange(-10000.f, 10000.f));
	const FVector2D MoistureOffset(Stream.FRandRange(-10000.f, 10000.f), Stream.FRandRange(-10000.f, 10000.f));

	const FVector2D Center(Params.GridWidth * 0.5, Params.GridHeight * 0.5);
	const double MaxDist = Center.Size();

	float MinE = TNumericLimits<float>::Max();
	float MaxE = TNumericLimits<float>::Lowest();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FIntPoint Cell = IndexToCell(Index);
		float E = FractalNoise(Cell.X, Cell.Y, ElevationOffset, 5) * 0.5f + 0.5f;

		// Atténuation vers les bords : on obtient un continent entouré de mer.
		const float D = static_cast<float>(FVector2D::Distance(FVector2D(Cell), Center) / MaxDist);
		E = FMath::Lerp(E, E * (1.f - D * D), 0.7f);

		Elevation[Index] = E;
		Moisture[Index] = FractalNoise(Cell.X, Cell.Y, MoistureOffset, 3) * 0.5f + 0.5f;
		MinE = FMath::Min(MinE, E);
		MaxE = FMath::Max(MaxE, E);
	}

	const float RangeE = FMath::Max(MaxE - MinE, KINDA_SMALL_NUMBER);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float E = (Elevation[Index] - MinE) / RangeE;
		const float M = Moisture[Index];
		const float Latitude = static_cast<float>(IndexToCell(Index).Y) / Params.GridHeight; // 0 = nord
		Elevation[Index] = E;

		EBiome Biome;
		if (E < Params.SeaLevel)                      Biome = EBiome::Ocean;
		else if (E < Params.SeaLevel + 0.03f)         Biome = EBiome::Coast;
		else if (E > Params.MountainLevel)            Biome = EBiome::Mountains;
		else if (E > Params.MountainLevel - 0.1f)     Biome = EBiome::Hills;
		else if (Latitude < 0.15f)                    Biome = EBiome::Tundra;
		else if (M < 0.3f && Latitude > 0.6f)         Biome = EBiome::Desert;
		else if (M > 0.75f && E < Params.SeaLevel + 0.12f) Biome = EBiome::Swamp;
		else if (M > 0.5f)                            Biome = EBiome::Forest;
		else                                          Biome = EBiome::Plains;
		Biomes[Index] = Biome;
	}
}

void UWorldGenSubsystem::GenerateRegions()
{
	const int32 Count = Params.GridWidth * Params.GridHeight;
	RegionOfCell.Init(INDEX_NONE, Count);

	TArray<int32> LandCells;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		if (Biomes[Index] != EBiome::Ocean)
		{
			LandCells.Add(Index);
		}
	}
	if (LandCells.IsEmpty())
	{
		UE_LOG(LogWorldGen, Warning, TEXT("Aucune terre émergée : baissez SeaLevel."));
		return;
	}

	FRandomStream Stream = FRPGSeed::MakeStream(WorldSeed, FIntPoint::ZeroValue, WorldGenSalt::Regions);

	// Centres de régions : tirage avec distance minimale (relâchée si on n'y arrive pas).
	const float IdealSpacing = FMath::Sqrt(static_cast<float>(LandCells.Num()) / Params.RegionCount) * 0.8f;
	for (int32 Attempt = 0; Regions.Num() < Params.RegionCount && Attempt < Params.RegionCount * 200; ++Attempt)
	{
		const FIntPoint Candidate = IndexToCell(LandCells[Stream.RandRange(0, LandCells.Num() - 1)]);
		const float Spacing = IdealSpacing * (1.f - static_cast<float>(Attempt) / (Params.RegionCount * 200));
		const bool bFarEnough = !Regions.ContainsByPredicate([&](const FWorldRegion& Other)
		{
			return FVector2D::Distance(FVector2D(Other.Center), FVector2D(Candidate)) < Spacing;
		});
		if (bFarEnough)
		{
			FWorldRegion& Region = Regions.AddDefaulted_GetRef();
			Region.Center = Candidate;
			Region.Name = FProceduralNameGenerator::MakeRegionName(Stream);
			if (Params.RegionFactions.Num() > 0)
			{
				Region.FactionTag = Params.RegionFactions[(Regions.Num() - 1) % Params.RegionFactions.Num()];
			}
		}
	}

	// Voronoï bruité : frontières moins rectilignes.
	const FVector2D JitterOffset(Stream.FRandRange(-5000.f, 5000.f), Stream.FRandRange(-5000.f, 5000.f));
	for (const int32 Index : LandCells)
	{
		const FIntPoint Cell = IndexToCell(Index);
		const float Jitter = FractalNoise(Cell.X * 3.f, Cell.Y * 3.f, JitterOffset, 2) * IdealSpacing * 0.25f;

		int32 Best = INDEX_NONE;
		double BestDist = TNumericLimits<double>::Max();
		for (int32 RegionIndex = 0; RegionIndex < Regions.Num(); ++RegionIndex)
		{
			const double Dist = FVector2D::Distance(FVector2D(Cell), FVector2D(Regions[RegionIndex].Center)) + Jitter * ((RegionIndex % 2) ? 1.f : -1.f);
			if (Dist < BestDist)
			{
				BestDist = Dist;
				Best = RegionIndex;
			}
		}
		RegionOfCell[Index] = Best;
	}
}

bool UWorldGenSubsystem::IsFarFromSettlements(FIntPoint Cell, int32 MinSpacing) const
{
	for (const FWorldLocation& Location : Locations)
	{
		if (Location.Type == ELocationType::Dungeon)
		{
			continue;
		}
		const FIntPoint Delta = Location.Cell - Cell;
		if (FMath::Max(FMath::Abs(Delta.X), FMath::Abs(Delta.Y)) < MinSpacing)
		{
			return false;
		}
	}
	return true;
}

int32 UWorldGenSubsystem::AddLocation(int32 RegionIndex, ELocationType Type, FIntPoint Cell, uint32 LocalIndex, FRandomStream& Stream)
{
	FWorldLocation& Location = Locations.AddDefaulted_GetRef();
	const uint32 Salt = 1000u + static_cast<uint32>(Type);
	Location.Id = FRPGSeed::MakeStableId(WorldSeed, Cell, Salt, LocalIndex);
	Location.Type = Type;
	Location.Cell = Cell;
	Location.OffsetInCell = FVector2D(Stream.FRandRange(0.2f, 0.8f), Stream.FRandRange(0.2f, 0.8f));
	Location.RegionIndex = RegionIndex;
	Location.LocalSeed = static_cast<int32>(FRPGSeed::Hash(WorldSeed, Cell, Salt + LocalIndex));

	switch (Type)
	{
	case ELocationType::Dungeon: Location.Name = FProceduralNameGenerator::MakeDungeonName(Stream); break;
	case ELocationType::Temple:  Location.Name = FProceduralNameGenerator::MakeTempleName(Stream); break;
	default:                     Location.Name = FProceduralNameGenerator::MakePlaceName(Stream); break;
	}

	const int32 NewIndex = Locations.Num() - 1;
	LocationsByCell.FindOrAdd(CellIndex(Cell)).Add(NewIndex);
	Regions[RegionIndex].Locations.Add(NewIndex);
	return NewIndex;
}

void UWorldGenSubsystem::GenerateLocations()
{
	// Cellules de chaque région, séparées entre "habitables" et "toutes".
	TArray<TArray<int32>> Habitable;
	TArray<TArray<int32>> AnyLand;
	Habitable.SetNum(Regions.Num());
	AnyLand.SetNum(Regions.Num());
	for (int32 Index = 0; Index < RegionOfCell.Num(); ++Index)
	{
		const int32 RegionIndex = RegionOfCell[Index];
		if (RegionIndex == INDEX_NONE)
		{
			continue;
		}
		AnyLand[RegionIndex].Add(Index);
		if (Biomes[Index] != EBiome::Mountains && Biomes[Index] != EBiome::Coast)
		{
			Habitable[RegionIndex].Add(Index);
		}
	}

	for (int32 RegionIndex = 0; RegionIndex < Regions.Num(); ++RegionIndex)
	{
		FWorldRegion& Region = Regions[RegionIndex];
		FRandomStream Stream = FRPGSeed::MakeStream(WorldSeed, Region.Center, WorldGenSalt::Locations + RegionIndex);
		const TArray<int32>& Cells = Habitable[RegionIndex].Num() > 0 ? Habitable[RegionIndex] : AnyLand[RegionIndex];
		if (Cells.IsEmpty())
		{
			continue;
		}

		uint32 LocalIndex = 0;

		// Capitale : la cellule habitable la plus proche du centre de la région.
		int32 CapitalCell = Cells[0];
		double BestDist = TNumericLimits<double>::Max();
		for (const int32 Index : Cells)
		{
			const double Dist = FVector2D::Distance(FVector2D(IndexToCell(Index)), FVector2D(Region.Center));
			if (Dist < BestDist)
			{
				BestDist = Dist;
				CapitalCell = Index;
			}
		}
		Region.CapitalIndex = AddLocation(RegionIndex, ELocationType::City, IndexToCell(CapitalCell), LocalIndex++, Stream);

		auto PlaceSettlements = [&](ELocationType Type, int32 Wanted, int32 Spacing)
		{
			for (int32 Placed = 0, Attempt = 0; Placed < Wanted && Attempt < Wanted * 50; ++Attempt)
			{
				const FIntPoint Cell = IndexToCell(Cells[Stream.RandRange(0, Cells.Num() - 1)]);
				if (IsFarFromSettlements(Cell, Spacing))
				{
					AddLocation(RegionIndex, Type, Cell, LocalIndex++, Stream);
					++Placed;
				}
			}
		};
		PlaceSettlements(ELocationType::Town, Params.TownsPerRegion, Params.MinSettlementSpacing);
		PlaceSettlements(ELocationType::Temple, Params.TemplesPerRegion, Params.MinSettlementSpacing / 2);
		PlaceSettlements(ELocationType::Village, Params.VillagesPerRegion, FMath::Max(1, Params.MinSettlementSpacing / 2));

		// Donjons : n'importe où sur la terre ferme, montagnes comprises.
		const TArray<int32>& DungeonCells = AnyLand[RegionIndex];
		for (int32 Placed = 0; Placed < Params.DungeonsPerRegion; ++Placed)
		{
			const FIntPoint Cell = IndexToCell(DungeonCells[Stream.RandRange(0, DungeonCells.Num() - 1)]);
			AddLocation(RegionIndex, ELocationType::Dungeon, Cell, LocalIndex++, Stream);
		}
	}
}

void UWorldGenSubsystem::GenerateRoads()
{
	TSet<uint64> Existing;
	auto AddRoad = [&](int32 A, int32 B)
	{
		const uint64 Key = (static_cast<uint64>(FMath::Min(A, B)) << 32) | static_cast<uint32>(FMath::Max(A, B));
		if (A != B && !Existing.Contains(Key))
		{
			Existing.Add(Key);
			FWorldRoad& Road = Roads.AddDefaulted_GetRef();
			Road.FromLocation = A;
			Road.ToLocation = B;
		}
	};
	auto Distance = [&](int32 A, int32 B)
	{
		return FVector2D::Distance(FVector2D(Locations[A].Cell), FVector2D(Locations[B].Cell));
	};

	// 1) Dans chaque région : arbre couvrant minimal (Prim) entre lieux habités.
	for (const FWorldRegion& Region : Regions)
	{
		TArray<int32> Nodes;
		for (const int32 LocationIndex : Region.Locations)
		{
			if (Locations[LocationIndex].Type != ELocationType::Dungeon)
			{
				Nodes.Add(LocationIndex);
			}
		}
		if (Nodes.Num() < 2)
		{
			continue;
		}

		TArray<bool> InTree;
		TArray<double> BestDist;
		TArray<int32> BestFrom;
		InTree.Init(false, Nodes.Num());
		BestDist.Init(TNumericLimits<double>::Max(), Nodes.Num());
		BestFrom.Init(INDEX_NONE, Nodes.Num());
		BestDist[0] = 0.0;

		for (int32 Step = 0; Step < Nodes.Num(); ++Step)
		{
			int32 Next = INDEX_NONE;
			for (int32 I = 0; I < Nodes.Num(); ++I)
			{
				if (!InTree[I] && (Next == INDEX_NONE || BestDist[I] < BestDist[Next]))
				{
					Next = I;
				}
			}
			InTree[Next] = true;
			if (BestFrom[Next] != INDEX_NONE)
			{
				AddRoad(Nodes[BestFrom[Next]], Nodes[Next]);
			}
			for (int32 I = 0; I < Nodes.Num(); ++I)
			{
				const double D = Distance(Nodes[Next], Nodes[I]);
				if (!InTree[I] && D < BestDist[I])
				{
					BestDist[I] = D;
					BestFrom[I] = Next;
				}
			}
		}
	}

	// 2) Entre régions : chaque capitale est reliée à ses deux capitales les plus proches.
	for (int32 RegionIndex = 0; RegionIndex < Regions.Num(); ++RegionIndex)
	{
		const int32 Capital = Regions[RegionIndex].CapitalIndex;
		if (Capital == INDEX_NONE)
		{
			continue;
		}
		TArray<int32> Others;
		for (const FWorldRegion& Other : Regions)
		{
			if (Other.CapitalIndex != INDEX_NONE && Other.CapitalIndex != Capital)
			{
				Others.Add(Other.CapitalIndex);
			}
		}
		Others.Sort([&](int32 A, int32 B) { return Distance(Capital, A) < Distance(Capital, B); });
		for (int32 I = 0; I < FMath::Min(2, Others.Num()); ++I)
		{
			AddRoad(Capital, Others[I]);
		}
	}
	// TODO : tracer les routes cellule par cellule (A* pondéré par le biome) pour les afficher.
}

bool UWorldGenSubsystem::IsValidCell(FIntPoint Cell) const
{
	return bGenerated && Cell.X >= 0 && Cell.Y >= 0 && Cell.X < Params.GridWidth && Cell.Y < Params.GridHeight;
}

FWorldCellInfo UWorldGenSubsystem::GetCellInfo(FIntPoint Cell) const
{
	FWorldCellInfo Info;
	Info.Cell = Cell;
	if (!IsValidCell(Cell))
	{
		return Info;
	}
	const int32 Index = CellIndex(Cell);
	Info.Biome = Biomes[Index];
	Info.Elevation = Elevation[Index];
	Info.Moisture = Moisture[Index];
	Info.RegionIndex = RegionOfCell[Index];
	Info.Seed = static_cast<int32>(FRPGSeed::Hash(WorldSeed, Cell, WorldGenSalt::Cell));
	if (const TArray<int32>* InCell = LocationsByCell.Find(Index))
	{
		Info.Locations = *InCell;
	}
	return Info;
}

FIntPoint UWorldGenSubsystem::WorldToCell(const FVector& WorldLocation) const
{
	return FIntPoint(
		FMath::FloorToInt32(WorldLocation.X / Params.CellSizeCm),
		FMath::FloorToInt32(WorldLocation.Y / Params.CellSizeCm));
}

FVector UWorldGenSubsystem::CellToWorld(FIntPoint Cell) const
{
	return FVector(Cell.X * Params.CellSizeCm, Cell.Y * Params.CellSizeCm, 0.0);
}

FVector UWorldGenSubsystem::GetLocationWorldPosition(int32 LocationIndex) const
{
	if (!Locations.IsValidIndex(LocationIndex))
	{
		return FVector::ZeroVector;
	}
	const FWorldLocation& Location = Locations[LocationIndex];
	return CellToWorld(Location.Cell) + FVector(Location.OffsetInCell * Params.CellSizeCm, 0.0);
}

bool UWorldGenSubsystem::FindLocationById(const FGuid& Id, FWorldLocation& OutLocation) const
{
	if (const FWorldLocation* Found = Locations.FindByPredicate([&](const FWorldLocation& L) { return L.Id == Id; }))
	{
		OutLocation = *Found;
		return true;
	}
	return false;
}

TArray<int32> UWorldGenSubsystem::FindLocationsNear(FIntPoint Cell, int32 RadiusInCells, ELocationType Type, bool bAnyType) const
{
	TArray<int32> Result;
	for (int32 Index = 0; Index < Locations.Num(); ++Index)
	{
		const FWorldLocation& Location = Locations[Index];
		if ((bAnyType || Location.Type == Type)
			&& FVector2D::Distance(FVector2D(Location.Cell), FVector2D(Cell)) <= RadiusInCells)
		{
			Result.Add(Index);
		}
	}
	Result.Sort([&](int32 A, int32 B)
	{
		return FVector2D::DistSquared(FVector2D(Locations[A].Cell), FVector2D(Cell))
			< FVector2D::DistSquared(FVector2D(Locations[B].Cell), FVector2D(Cell));
	});
	return Result;
}

float UWorldGenSubsystem::EstimateTravelHours(FIntPoint From, FIntPoint To) const
{
	// Simplification : ligne droite. À remplacer par un A* sur les routes et les biomes.
	return static_cast<float>(FVector2D::Distance(FVector2D(From), FVector2D(To))) * Params.TravelHoursPerCell;
}
