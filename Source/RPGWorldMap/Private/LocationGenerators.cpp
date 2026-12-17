#include "LocationGenerators.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "DungeonGenerator.h"
#include "DungeonKit.h"
#include "DungeonTheme.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameTimeSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "LocationActors.h"
#include "RPGSeed.h"
#include "SkillComponent.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(LocationGenerators)

namespace
{
	constexpr float CmPerM = 100.f;
	const FVector PawnHalfHeight(0.0, 0.0, 100.0);

	enum ESalt : int32
	{
		SaltLayout = 1,
		SaltBuildings = 2,
		SaltWilderness = 10,
		SaltScatter = 11,
		SaltAmbient = 12,
		SaltTheme = 20,
		SaltKit = 22
		// 21 : ancien niveau figé du donjon, ne plus réutiliser.
	};
}

// =============================================================================
// USettlementGenerator
// =============================================================================

const FBuildingEntry* USettlementGenerator::PickBuilding(const FGameplayTag& Tag, int32 Size, FRandomStream& Stream) const
{
	float TotalWeight = 0.f;
	for (const FBuildingEntry& Entry : Buildings)
	{
		if (Entry.ActorClass && Entry.Tags.HasTag(Tag) && Size >= Entry.MinSettlementSize)
		{
			TotalWeight += Entry.Weight;
		}
	}
	if (TotalWeight <= 0.f)
	{
		return nullptr;
	}
	float Roll = Stream.FRand() * TotalWeight;
	const FBuildingEntry* Last = nullptr;
	for (const FBuildingEntry& Entry : Buildings)
	{
		if (Entry.ActorClass && Entry.Tags.HasTag(Tag) && Size >= Entry.MinSettlementSize)
		{
			Last = &Entry;
			Roll -= Entry.Weight;
			if (Roll <= 0.f)
			{
				return &Entry;
			}
		}
	}
	return Last;
}

void USettlementGenerator::Generate_Implementation(const FLocationContext& InContext, FLocationBuildResult& Result)
{
	FRandomStream LayoutStream = MakeStream(SaltLayout);
	FRandomStream BuildingStream = MakeStream(SaltBuildings);

	const int32 Size = FMath::Clamp(InContext.Size, 1, 5);
	const int32 Radius = Size; // îlots de chaque côté de la place
	const float Pitch = 2.f * LotSizeM + StreetWidthM;
	const float HalfExtentM = (Radius + 0.5f) * Pitch;
	const bool bVillage = InContext.Type == ELocationType::Village;
	const bool bCity = InContext.Type == ELocationType::City;
	const FGameplayTag WalledTag = FGameplayTag::RequestGameplayTag(TEXT("Location.Walled"), false);
	const bool bWalled = bCity || Size >= 4 || (WalledTag.IsValid() && InContext.LocationTags.HasTag(WalledTag));
	const float EmptyLotChance = bVillage ? VillageEmptyLotChance : (bCity ? CityEmptyLotChance : TownEmptyLotChance);
	const float JitterM = bVillage ? LotSizeM * 0.15f : 0.f;

	const float BoundsM = HalfExtentM + OutskirtsM;
	Result.PlayableBounds = FBox(FVector(-BoundsM * CmPerM, -BoundsM * CmPerM, -5000.0), FVector(BoundsM * CmPerM, BoundsM * CmPerM, 20000.0));
	BuildGround(InContext, Result.PlayableBounds);

	auto ToWorld = [this](const FVector2D& PositionM)
	{
		return ProjectToGround(FVector(PositionM.X * CmPerM, PositionM.Y * CmPerM, 0.0));
	};

	// Parcelles : 4 par îlot, l'îlot central est la place.
	struct FLot
	{
		FVector2D PositionM;
		float Yaw;
		double DistSq;
	};
	TArray<FLot> Lots;
	for (int32 BY = -Radius; BY <= Radius; ++BY)
	{
		for (int32 BX = -Radius; BX <= Radius; ++BX)
		{
			if (BX == 0 && BY == 0)
			{
				continue;
			}
			const FVector2D BlockCenter(BX * Pitch, BY * Pitch);
			for (int32 SY = -1; SY <= 1; SY += 2)
			{
				for (int32 SX = -1; SX <= 1; SX += 2)
				{
					FVector2D Position = BlockCenter + FVector2D(SX * LotSizeM * 0.5f, SY * LotSizeM * 0.5f);
					// Façade vers l'une des deux rues qui bordent la parcelle.
					const bool bFaceX = LayoutStream.FRand() < 0.5f;
					float Yaw = bFaceX ? (SX > 0 ? 0.f : 180.f) : (SY > 0 ? 90.f : -90.f);
					if (JitterM > 0.f)
					{
						Position += FVector2D(LayoutStream.FRandRange(-JitterM, JitterM), LayoutStream.FRandRange(-JitterM, JitterM));
						Yaw += LayoutStream.FRandRange(-10.f, 10.f);
					}
					Lots.Add({ Position, Yaw, Position.SizeSquared() });
				}
			}
		}
	}
	Lots.StableSort([](const FLot& A, const FLot& B) { return A.DistSq < B.DistSq; });
	const double MaxDist = Lots.Num() > 0 ? FMath::Sqrt(Lots.Last().DistSq) : 1.0;

	if (PlazaClass)
	{
		SpawnGenerated(PlazaClass, FTransform(ToWorld(FVector2D::ZeroVector)), false);
	}

	auto Place = [&](const FBuildingEntry& Entry, const FLot& Lot)
	{
		const FTransform Transform(FRotator(0.f, Lot.Yaw, 0.f), ToWorld(Lot.PositionM));
		if (AActor* Building = SpawnGenerated(Entry.ActorClass, Transform, /*bPersistent*/ true))
		{
			OnBuildingPlaced(Building, Entry.Tags);
		}
	};

	// 1) Bâtiments obligatoires, au plus près de la place.
	int32 NextLot = 0;
	for (const FRequiredBuilding& Required : RequiredBuildings)
	{
		if (Size < Required.MinSettlementSize)
		{
			continue;
		}
		const int32 Count = FMath::Max(1, FMath::FloorToInt(Required.CountPerSize * Size));
		for (int32 I = 0; I < Count && NextLot < Lots.Num(); ++I)
		{
			const FBuildingEntry* Entry = PickBuilding(Required.Tag, Size, BuildingStream);
			if (!Entry)
			{
				break;
			}
			Place(*Entry, Lots[NextLot++]);
		}
	}

	// 2) Remplissage. Les parcelles vides sont plus fréquentes en périphérie.
	for (; NextLot < Lots.Num(); ++NextLot)
	{
		const FLot& Lot = Lots[NextLot];
		const float EdgeFactor = 0.5f + static_cast<float>(FMath::Sqrt(Lot.DistSq) / MaxDist);
		if (BuildingStream.FRand() < EmptyLotChance * EdgeFactor)
		{
			if (EmptyLotClass && BuildingStream.FRand() < 0.5f)
			{
				SpawnGenerated(EmptyLotClass, FTransform(FRotator(0.f, Lot.Yaw, 0.f), ToWorld(Lot.PositionM)), false);
			}
			continue;
		}
		if (const FBuildingEntry* Entry = PickBuilding(FillerTag, Size, BuildingStream))
		{
			Place(*Entry, Lot);
		}
	}

	// Portes au milieu de la première rue après la place : x (ou y) = Pitch / 2.
	const float GateOffsetM = 0.5f * Pitch;
	if (bWalled)
	{
		BuildWalls(HalfExtentM + StreetWidthM * 0.5f, GateOffsetM);
	}

	// Arrivée par la route du sud, tourné vers la place.
	Result.PlayerStart = FTransform(FRotator(0.f, 90.f, 0.f), ToWorld(FVector2D(GateOffsetM, -(HalfExtentM + 20.f))) + PawnHalfHeight);
}

void USettlementGenerator::BuildWalls(float HalfExtentM, float GateOffsetM)
{
	if (!WallSegmentClass && !GateClass)
	{
		return;
	}
	const int32 Segments = FMath::Max(1, FMath::CeilToInt(2.f * HalfExtentM / FMath::Max(WallSegmentLengthM, 1.f)));
	const float Step = 2.f * HalfExtentM / Segments;

	for (int32 Side = 0; Side < 4; ++Side)
	{
		bool bGatePlaced = false;
		for (int32 I = 0; I < Segments; ++I)
		{
			const float T = -HalfExtentM + (I + 0.5f) * Step;
			FVector2D PositionM;
			float Yaw = 0.f;
			switch (Side)
			{
			case 0: PositionM = FVector2D(T, -HalfExtentM); break;
			case 1: PositionM = FVector2D(T, HalfExtentM); break;
			case 2: PositionM = FVector2D(-HalfExtentM, T); Yaw = 90.f; break;
			default: PositionM = FVector2D(HalfExtentM, T); Yaw = 90.f; break;
			}
			const bool bGate = !bGatePlaced && FMath::Abs(T - GateOffsetM) <= Step * 0.5f;
			bGatePlaced |= bGate;
			if (UClass* Class = bGate ? GateClass.Get() : WallSegmentClass.Get())
			{
				const FVector Location = ProjectToGround(FVector(PositionM.X * CmPerM, PositionM.Y * CmPerM, 0.0));
				SpawnGenerated(Class, FTransform(FRotator(0.f, Yaw, 0.f), Location), false);
			}
		}
	}
}

// =============================================================================
// UWildernessGenerator
// =============================================================================

FVector UWildernessGenerator::GroundPoint(const FVector2D& PositionM) const
{
	const FVector Location(PositionM.X * CmPerM, PositionM.Y * CmPerM, 0.0);
	return bProjectToGround ? ProjectToGround(Location) : Location;
}

bool UWildernessGenerator::IsReserved(const FVector2D& PositionM) const
{
	const float RadiusSq = FMath::Square(ClearingRadiusM);
	return ReservedSpots.ContainsByPredicate([&](const FVector2D& Spot) { return FVector2D::DistSquared(Spot, PositionM) < RadiusSq; });
}

void UWildernessGenerator::Generate_Implementation(const FLocationContext& InContext, FLocationBuildResult& Result)
{
	const float Half = ZoneHalfSizeM;
	Result.PlayableBounds = FBox(FVector(-Half * CmPerM, -Half * CmPerM, -10000.0), FVector(Half * CmPerM, Half * CmPerM, 30000.0));
	BuildGround(InContext, Result.PlayableBounds);

	FRandomStream Stream = MakeStream(SaltWilderness);
	ReservedSpots.Add(FVector2D::ZeroVector);

	// Lieu caché : son entrée est quelque part dans la zone.
	const bool bHiddenSite = !InContext.HiddenSiteId.IsNone() && HiddenSiteEntranceClass;
	FVector2D SitePositionM = FVector2D::ZeroVector;
	if (bHiddenSite)
	{
		const float Angle = Stream.FRandRange(0.f, 2.f * PI);
		const float Distance = Stream.FRandRange(0.45f, 0.85f) * Half;
		SitePositionM = FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Distance;
		ReservedSpots.Add(SitePositionM);
	}

	// Rencontre : certaine après un voyage interrompu ; sinon tirée chaque jour,
	// pour qu'un même bois ne soit pas toujours occupé par les mêmes loups.
	FRandomStream AmbientStream = Stream;
	if (!InContext.bIsEncounter)
	{
		const UWorld* World = GetWorld();
		const UGameTimeSubsystem* Time = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UGameTimeSubsystem>() : nullptr;
		const int32 Day = Time ? Time->GetDayIndex() : 0;
		AmbientStream = FRPGSeed::MakeStream(InContext.Seed, FIntPoint(Day, 0), SaltAmbient);
	}
	const bool bEncounter = InContext.bIsEncounter || AmbientStream.FRand() < AmbientEncounterChance;
	FVector2D EncounterPositionM = FVector2D(EncounterDistanceM, 0.0);
	if (bEncounter && !InContext.bIsEncounter)
	{
		const float Angle = AmbientStream.FRandRange(0.f, 2.f * PI);
		EncounterPositionM = FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * AmbientStream.FRandRange(0.3f, 0.8f) * Half;
	}
	if (bEncounter)
	{
		ReservedSpots.Add(EncounterPositionM);
	}

	// Végétation : son propre stream, indépendant des rencontres.
	if (const FBiomeScatter* BiomeScatter = Scatter.Find(InContext.Biome))
	{
		FRandomStream ScatterStream = MakeStream(SaltScatter);
		ScatterProps(*BiomeScatter, ScatterStream);
	}

	if (bHiddenSite)
	{
		const FTransform Transform(FRotator(0.f, Stream.FRandRange(0.f, 360.f), 0.f), GroundPoint(SitePositionM));
		if (ALocationEntrance* Entrance = Cast<ALocationEntrance>(SpawnGenerated(HiddenSiteEntranceClass, Transform, false)))
		{
			Entrance->TargetLocationId = InContext.HiddenSiteId;
		}
	}
	if (bEncounter)
	{
		SpawnEncounter(EncounterPositionM, AmbientStream);
	}

	Result.PlayerStart = FTransform(FRotator::ZeroRotator, GroundPoint(FVector2D::ZeroVector) + PawnHalfHeight);
}

void UWildernessGenerator::ScatterProps(const FBiomeScatter& BiomeScatter, FRandomStream& Stream)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const float Half = ZoneHalfSizeM;

	for (const FScatterMesh& Entry : BiomeScatter.Meshes)
	{
		if (!Entry.Mesh)
		{
			continue;
		}
		// Grille jittée : une chance d'instance par case de MinSpacing de côté.
		const float Cell = FMath::Max(Entry.MinSpacingM, 0.5f);
		const float Chance = FMath::Clamp(Entry.DensityPerHectare * Cell * Cell / 10000.f, 0.f, 1.f);
		const int32 CellsPerSide = FMath::FloorToInt(2.f * Half / Cell);

		TArray<FTransform> Transforms;
		for (int32 IY = 0; IY < CellsPerSide; ++IY)
		{
			for (int32 IX = 0; IX < CellsPerSide; ++IX)
			{
				if (Stream.FRand() >= Chance)
				{
					continue;
				}
				const FVector2D PositionM(-Half + (IX + Stream.FRand()) * Cell, -Half + (IY + Stream.FRand()) * Cell);
				const float Scale = Stream.FRandRange(Entry.ScaleRange.X, Entry.ScaleRange.Y);
				const float Yaw = Stream.FRandRange(0.f, 360.f);
				if (!IsReserved(PositionM))
				{
					Transforms.Emplace(FRotator(0.f, Yaw, 0.f), GroundPoint(PositionM), FVector(Scale));
				}
			}
		}
		if (Transforms.IsEmpty())
		{
			continue;
		}

		// Un acteur par maillage, toutes les instances dans un HISM : quelques draw calls pour des milliers d'arbres.
		AActor* Holder = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity);
		if (!Holder)
		{
			continue;
		}
		UHierarchicalInstancedStaticMeshComponent* Instances = NewObject<UHierarchicalInstancedStaticMeshComponent>(Holder);
		Instances->SetMobility(EComponentMobility::Static);
		Instances->SetStaticMesh(Entry.Mesh);
		Instances->SetCollisionEnabled(Entry.bCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		Holder->SetRootComponent(Instances);
		Instances->RegisterComponent();
		Instances->AddInstances(Transforms, /*bShouldReturnIndices*/ false, /*bWorldSpace*/ true);
	}
}

void UWildernessGenerator::SpawnEncounter(const FVector2D& PositionM, FRandomStream& Stream)
{
	const EBiome Biome = GetContext().Biome;
	auto Matches = [Biome](const FEncounterEntry& Entry)
	{
		return Entry.SpawnClass && (Entry.Biomes.IsEmpty() || Entry.Biomes.Contains(Biome));
	};

	float TotalWeight = 0.f;
	for (const FEncounterEntry& Entry : Encounters)
	{
		TotalWeight += Matches(Entry) ? Entry.Weight : 0.f;
	}
	if (TotalWeight <= 0.f)
	{
		return;
	}
	float Roll = Stream.FRand() * TotalWeight;
	for (const FEncounterEntry& Entry : Encounters)
	{
		if (!Matches(Entry))
		{
			continue;
		}
		Roll -= Entry.Weight;
		if (Roll <= 0.f)
		{
			// Tourné vers le point d'arrivée du joueur.
			const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(-PositionM.Y, -PositionM.X));
			if (AActor* Spawned = SpawnGenerated(Entry.SpawnClass, FTransform(FRotator(0.f, Yaw, 0.f), GroundPoint(PositionM) + PawnHalfHeight), false))
			{
				OnEncounterSpawned(Spawned);
			}
			return;
		}
	}
}

// =============================================================================
// UDungeonSiteGenerator
// =============================================================================

UDungeonSiteGenerator::UDungeonSiteGenerator()
{
	ZoneHalfSizeM = 120.f;
	AmbientEncounterChance = 0.2f;
}

void UDungeonSiteGenerator::Generate_Implementation(const FLocationContext& InContext, FLocationBuildResult& Result)
{
	const FVector2D EntranceM(EntranceDistanceM, 0.0);
	ReservedSpots.Add(EntranceM);

	// Extérieur : petite zone naturelle.
	Super::Generate_Implementation(InContext, Result);

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Intérieur, généré tout de suite : les salles se chargent pendant que le joueur marche jusqu'à l'entrée.
	ADungeonGenerator* Dungeon = nullptr;
	const FTransform InteriorTransform(InteriorOffset);
	UClass* Class = DungeonClass ? DungeonClass.Get() : ADungeonGenerator::StaticClass();
	Dungeon = World->SpawnActorDeferred<ADungeonGenerator>(Class, InteriorTransform);
	if (Dungeon)
	{
		const FLocationDanger& Danger = InContext.Danger;
		const int32 ExtraSize = FMath::Max(0, InContext.Size + Danger.SizeBonus - 1);
		FDungeonGenParams Params = BaseParams;
		Params.MainPathLength += ExtraSize * ExtraMainPathPerSize;
		Params.BranchCount += ExtraSize * ExtraBranchesPerSize;
		if (!InContext.ObjectiveTags.IsEmpty())
		{
			// TODO : plusieurs quêtes sur le même donjon -> une salle d'objectif par quête.
			Params.ObjectiveTags = InContext.ObjectiveTags;
		}
		Dungeon->Seed = InContext.Seed;
		Dungeon->Params = Params;
		Dungeon->Theme = ResolveTheme(InContext);
		Dungeon->Kit = ResolveKit(InContext, Dungeon->Theme);
		Dungeon->TargetLevel = ResolveTargetLevel(InContext);
		Dungeon->Population.RoomEliteChance = FMath::Max(Dungeon->Population.RoomEliteChance, Danger.RoomEliteChance);
		Dungeon->Population.ObjectiveGuardGroups += Danger.ExtraObjectiveGuardGroups;
		Dungeon->Population.bBossInObjective |= Danger.bForceBoss;
		Dungeon->Population.bEliteGuardsTreasure &= !Danger.bNoTreasureElite;
		Dungeon->bGenerateOnBeginPlay = false;
		Dungeon->FinishSpawning(InteriorTransform);
		Dungeon->Generate();
	}

	// Entrée, face au point d'arrivée.
	if (EntranceClass)
	{
		const FTransform EntranceTransform(FRotator(0.f, 180.f, 0.f), GroundPoint(EntranceM));
		if (ADungeonEntrance* Entrance = Cast<ADungeonEntrance>(SpawnGenerated(EntranceClass, EntranceTransform, false)))
		{
			Entrance->Dungeon = Dungeon;
			Entrance->ReturnTransform = FTransform(FRotator(0.f, 180.f, 0.f), GroundPoint(EntranceM - FVector2D(5.0, 0.0)) + PawnHalfHeight);
		}
	}

	// L'intérieur fait partie de la zone jouable : y descendre ne doit pas proposer de quitter le lieu.
	const FVector InteriorExtent(100000.0, 100000.0, 20000.0);
	Result.PlayableBounds += FBox(InteriorOffset - InteriorExtent, InteriorOffset + InteriorExtent);
}

UDungeonTheme* UDungeonSiteGenerator::ResolveTheme(const FLocationContext& InContext) const
{
	if (!InContext.DungeonTheme.IsNull())
	{
		return InContext.DungeonTheme.LoadSynchronous();
	}

	// Pas de thème sur la carte : tirage selon le biome, stable pour ce lieu.
	float Total = 0.f;
	for (const FDungeonThemeChoice& Choice : DefaultThemes)
	{
		if (!Choice.Theme.IsNull() && (Choice.Biomes.IsEmpty() || Choice.Biomes.Contains(InContext.Biome)))
		{
			Total += Choice.Weight;
		}
	}
	if (Total <= 0.f)
	{
		return nullptr;
	}
	FRandomStream Stream = MakeStream(SaltTheme);
	float Roll = Stream.FRand() * Total;
	for (const FDungeonThemeChoice& Choice : DefaultThemes)
	{
		if (!Choice.Theme.IsNull() && (Choice.Biomes.IsEmpty() || Choice.Biomes.Contains(InContext.Biome)))
		{
			Roll -= Choice.Weight;
			if (Roll <= 0.f)
			{
				return Choice.Theme.LoadSynchronous();
			}
		}
	}
	return nullptr;
}

UDungeonKit* UDungeonSiteGenerator::ResolveKit(const FLocationContext& InContext, const UDungeonTheme* Theme) const
{
	TArray<UDungeonKit*> Loaded;
	for (const TSoftObjectPtr<UDungeonKit>& Soft : Kits)
	{
		if (UDungeonKit* Kit = Soft.LoadSynchronous())
		{
			Loaded.Add(Kit);
		}
	}
	if (Loaded.IsEmpty())
	{
		UE_LOG(LogTemp, Error, TEXT("%s : aucun kit de donjon (Kits)."), *GetName());
		return nullptr;
	}

	// Le thème donne le style : Nécropole -> Room.Style.Crypt -> DK_Crypt.
	TArray<UDungeonKit*> Matching = Loaded.FilterByPredicate([Theme](const UDungeonKit* Kit)
	{
		return Theme && Kit->Style.IsValid() && Theme->AllowedRoomStyles.HasTag(Kit->Style);
	});
	if (Matching.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("%s : aucun kit pour le thème %s, kit %s utilisé."),
			*GetName(), Theme ? *Theme->GetName() : TEXT("(aucun)"), *Loaded[0]->GetName());
		return Loaded[0];
	}
	FRandomStream Stream = MakeStream(SaltKit);
	return Matching[Stream.RandRange(0, Matching.Num() - 1)];
}

int32 UDungeonSiteGenerator::ResolveTargetLevel(const FLocationContext& InContext) const
{
	// Recalculé à chaque visite : les ennemis suivent le niveau du joueur (Docs/Design/Combat.md, § 11.1).
	// Le plan des salles ne dépend pas du niveau, et les créatures tuées gardent leur emplacement
	// (identifiant stable) : seul le type des créatures encore en vie change d'une visite à l'autre.
	// Les sauvegardes antérieures contiennent peut-être un niveau figé (sel 21) : il est ignoré.
	// La difficulté des quêtes qui visent le lieu s'ajoute (Danger.LevelBonus, § 11.2).
	const UWorld* World = GetWorld();
	const APawn* Pawn = World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
	const USkillComponent* Skills = Pawn ? Pawn->FindComponentByClass<USkillComponent>() : nullptr;
	const int32 PlayerLevel = Skills ? FMath::Max(1, Skills->GetCharacterLevel()) : 1;
	return FMath::Max(1, PlayerLevel + InContext.Danger.LevelBonus);
}
