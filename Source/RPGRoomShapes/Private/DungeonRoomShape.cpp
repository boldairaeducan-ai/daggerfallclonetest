#include "DungeonRoomShape.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(DungeonRoomShape)

namespace
{
	/** Le cube de base du moteur fait 100 cm de côté, pivot au centre. */
	constexpr double CubeSize = 100.0;

	FName WideType() { static const FName Name(TEXT("Wide")); return Name; }
	FName ShaftType() { static const FName Name(TEXT("Shaft")); return Name; }

	UInstancedStaticMeshComponent* MakeMeshComponent(AActor* Owner, USceneComponent* Root, const TCHAR* Name, UStaticMesh* Cube)
	{
		UInstancedStaticMeshComponent* Component = Owner->CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		Component->SetupAttachment(Root);
		Component->SetMobility(EComponentMobility::Static);
		Component->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		if (Cube)
		{
			Component->SetStaticMesh(Cube);
		}
		return Component;
	}
}

ADungeonRoomShape::ADungeonRoomShape()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Static);
	RootComponent = Root;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Cube = CubeFinder.Succeeded() ? CubeFinder.Object : nullptr;

	FloorMesh = MakeMeshComponent(this, Root, TEXT("Floor"), Cube);
	WallMesh = MakeMeshComponent(this, Root, TEXT("Walls"), Cube);
	CeilingMesh = MakeMeshComponent(this, Root, TEXT("Ceiling"), Cube);
}

// =============================================================================
// Forme
// =============================================================================

FIntPoint FRoomShapeDesc::SideOffset(ERoomShapeSide Side)
{
	switch (Side)
	{
	case ERoomShapeSide::PosX: return FIntPoint(1, 0);
	case ERoomShapeSide::PosY: return FIntPoint(0, 1);
	case ERoomShapeSide::NegX: return FIntPoint(-1, 0);
	default:                   return FIntPoint(0, -1);
	}
}

bool FRoomShapeDesc::IsCellOccupied(const FIntPoint& Cell) const
{
	return Cell.X >= 0 && Cell.Y >= 0 && Cell.X < SizeInCells.X && Cell.Y < SizeInCells.Y && !RemovedCells.Contains(Cell);
}

bool FRoomShapeDesc::IsOnOuterFace(const FIntPoint& Cell, ERoomShapeSide Side) const
{
	if (!IsCellOccupied(Cell))
	{
		return false;
	}
	// Le générateur accole les pièces par leurs boîtes englobantes : une ouverture doit être sur
	// une face de cette boîte, pas au fond d'un renfoncement.
	switch (Side)
	{
	case ERoomShapeSide::PosX: return Cell.X == SizeInCells.X - 1;
	case ERoomShapeSide::PosY: return Cell.Y == SizeInCells.Y - 1;
	case ERoomShapeSide::NegX: return Cell.X == 0;
	default:                   return Cell.Y == 0;
	}
}

FRoomShapeDesc& FRoomShapeDesc::Open(int32 CellX, int32 CellY, ERoomShapeSide Side, FName Type, int32 Floor, int32 Group)
{
	FRoomShapeOpening& Opening = Openings.AddDefaulted_GetRef();
	Opening.Cell = FIntPoint(CellX, CellY);
	Opening.Side = Side;
	Opening.Type = Type;
	Opening.Floor = Floor;
	Opening.ConnectivityGroup = Group;
	return *this;
}

FRoomShapeDesc& FRoomShapeDesc::OpenVertical(int32 CellX, int32 CellY, bool bCeiling, FName Type, int32 Group)
{
	FRoomShapeVerticalOpening& Opening = VerticalOpenings.AddDefaulted_GetRef();
	Opening.Cell = FIntPoint(CellX, CellY);
	Opening.bCeiling = bCeiling;
	Opening.Type = Type;
	Opening.ConnectivityGroup = Group;
	return *this;
}

FRoomShapeDesc& FRoomShapeDesc::Remove(int32 CellX, int32 CellY)
{
	RemovedCells.AddUnique(FIntPoint(CellX, CellY));
	return *this;
}

void FRoomShapeDesc::GetLayout(FBox& OutBounds, TArray<FDoorSocket>& OutSockets) const
{
	const double Cell = DungeonGrid::CellSize;
	const double Height = Floors * DungeonGrid::FloorHeight;
	OutBounds = FBox(FVector::ZeroVector, FVector(SizeInCells.X * Cell, SizeInCells.Y * Cell, Height));

	for (const FRoomShapeOpening& Opening : Openings)
	{
		if (!IsOnOuterFace(Opening.Cell, Opening.Side) || Opening.Floor < 0 || Opening.Floor >= Floors)
		{
			continue;	// signalé dans ADungeonRoomShape::Problems
		}
		const double X0 = Opening.Cell.X * Cell;
		const double Y0 = Opening.Cell.Y * Cell;
		FVector Location;
		switch (Opening.Side)
		{
		case ERoomShapeSide::PosX: Location = FVector(X0 + Cell, Y0 + Cell * 0.5, 0.0); break;
		case ERoomShapeSide::PosY: Location = FVector(X0 + Cell * 0.5, Y0 + Cell, 0.0); break;
		case ERoomShapeSide::NegX: Location = FVector(X0, Y0 + Cell * 0.5, 0.0); break;
		default:                   Location = FVector(X0 + Cell * 0.5, Y0, 0.0); break;
		}
		Location.Z = Opening.Floor * DungeonGrid::FloorHeight;

		FDoorSocket& Socket = OutSockets.AddDefaulted_GetRef();
		Socket.Location = Location;
		Socket.QuarterTurns = static_cast<int32>(Opening.Side);
		Socket.Type = Opening.Type;
		Socket.ConnectivityGroup = Opening.ConnectivityGroup;
	}

	for (const FRoomShapeVerticalOpening& Opening : VerticalOpenings)
	{
		if (!IsCellOccupied(Opening.Cell))
		{
			continue;
		}
		FDoorSocket& Socket = OutSockets.AddDefaulted_GetRef();
		Socket.Location = FVector((Opening.Cell.X + 0.5) * Cell, (Opening.Cell.Y + 0.5) * Cell, Opening.bCeiling ? Height : 0.0);
		Socket.Direction = Opening.bCeiling ? EDungeonSocketDirection::Up : EDungeonSocketDirection::Down;
		Socket.Type = Opening.Type;
		Socket.ConnectivityGroup = Opening.ConnectivityGroup;
	}
}

FRoomShapeDesc ADungeonRoomShape::GetShapeDesc() const
{
	FRoomShapeDesc Desc;
	Desc.SizeInCells = SizeInCells;
	Desc.Floors = Floors;
	Desc.RemovedCells = RemovedCells;
	Desc.Openings = Openings;
	Desc.VerticalOpenings = VerticalOpenings;
	return Desc;
}

void ADungeonRoomShape::SetShapeDesc(const FRoomShapeDesc& Desc)
{
	SizeInCells = Desc.SizeInCells;
	Floors = Desc.Floors;
	RemovedCells = Desc.RemovedCells;
	Openings = Desc.Openings;
	VerticalOpenings = Desc.VerticalOpenings;
	Rebuild();
}

void ADungeonRoomShape::MakeMovable()
{
	USceneComponent* Components[] = { RootComponent.Get(), FloorMesh.Get(), WallMesh.Get(), CeilingMesh.Get() };
	for (USceneComponent* Component : Components)
	{
		if (Component)
		{
			Component->SetMobility(EComponentMobility::Movable);
		}
	}
}

bool ADungeonRoomShape::IsCellOccupied(const FIntPoint& Cell) const
{
	return Cell.X >= 0 && Cell.Y >= 0 && Cell.X < SizeInCells.X && Cell.Y < SizeInCells.Y && !RemovedCells.Contains(Cell);
}

bool ADungeonRoomShape::IsOnOuterFace(const FIntPoint& Cell, ERoomShapeSide Side) const
{
	if (!IsCellOccupied(Cell))
	{
		return false;
	}
	switch (Side)	// même règle que FRoomShapeDesc::IsOnOuterFace
	{
	case ERoomShapeSide::PosX: return Cell.X == SizeInCells.X - 1;
	case ERoomShapeSide::PosY: return Cell.Y == SizeInCells.Y - 1;
	case ERoomShapeSide::NegX: return Cell.X == 0;
	default:                   return Cell.Y == 0;
	}
}

double ADungeonRoomShape::GetOpeningWidth(FName Type) const
{
	return Type == WideType() ? DungeonGrid::CellSize : DungeonGrid::CellSize * 0.5;
}

double ADungeonRoomShape::GetOpeningHeight(FName Type) const
{
	const double Max = DungeonGrid::FloorHeight - SlabThickness;
	return FMath::Min<double>(Type == WideType() ? WideHeight : DoorHeight, Max);
}

double ADungeonRoomShape::GetVerticalHoleSize(FName Type) const
{
	return Type == ShaftType() ? DungeonGrid::CellSize : DungeonGrid::CellSize * 0.5;
}

void ADungeonRoomShape::GetShapeLayout(FBox& OutBounds, TArray<FDoorSocket>& OutSockets) const
{
	GetShapeDesc().GetLayout(OutBounds, OutSockets);
}

// =============================================================================
// Géométrie
// =============================================================================

void ADungeonRoomShape::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Rebuild();
}

void ADungeonRoomShape::AddBox(UInstancedStaticMeshComponent* Component, const FVector& Min, const FVector& Max)
{
	const FVector Size = Max - Min;
	if (Size.X < 0.5 || Size.Y < 0.5 || Size.Z < 0.5)
	{
		return;
	}
	Component->AddInstance(FTransform(FQuat::Identity, (Min + Max) * 0.5, Size / CubeSize));
}

void ADungeonRoomShape::Rebuild()
{
	Problems.Reset();
	FloorMesh->ClearInstances();
	WallMesh->ClearInstances();
	CeilingMesh->ClearInstances();

	if (FloorMaterial) { FloorMesh->SetMaterial(0, FloorMaterial); }
	if (WallMaterial) { WallMesh->SetMaterial(0, WallMaterial); }
	if (CeilingMaterial) { CeilingMesh->SetMaterial(0, CeilingMaterial); }

	// Contrôles : ce que le générateur de donjons ne pourrait pas utiliser.
	TSet<FString> Seen;
	for (const FRoomShapeOpening& Opening : Openings)
	{
		const FString Where = FString::Printf(TEXT("Ouverture (%d, %d) %s étage %d"), Opening.Cell.X, Opening.Cell.Y,
			*StaticEnum<ERoomShapeSide>()->GetDisplayNameTextByValue(static_cast<int64>(Opening.Side)).ToString(), Opening.Floor);
		if (!IsCellOccupied(Opening.Cell))
		{
			Problems.Add(Where + TEXT(" : la cellule n'est pas dans la pièce."));
		}
		else if (IsCellOccupied(Opening.Cell + SideOffset(Opening.Side)))
		{
			Problems.Add(Where + TEXT(" : pas de mur ici (cellule voisine dans la pièce)."));
		}
		else if (!IsOnOuterFace(Opening.Cell, Opening.Side))
		{
			Problems.Add(Where + TEXT(" : dans un renfoncement, le générateur ne peut rien y accoler. Ignorée."));
		}
		if (Opening.Floor >= Floors)
		{
			Problems.Add(Where + TEXT(" : étage au-dessus de la pièce. Ignorée."));
		}
		if (Seen.Contains(Where))
		{
			Problems.Add(Where + TEXT(" : en double."));
		}
		Seen.Add(Where);
	}
	for (const FRoomShapeVerticalOpening& Opening : VerticalOpenings)
	{
		if (!IsCellOccupied(Opening.Cell))
		{
			Problems.Add(FString::Printf(TEXT("Ouverture %s (%d, %d) : la cellule n'est pas dans la pièce."),
				Opening.bCeiling ? TEXT("au plafond") : TEXT("au sol"), Opening.Cell.X, Opening.Cell.Y));
		}
	}

	const double Height = Floors * DungeonGrid::FloorHeight;
	BuildFloorOrCeiling(FloorMesh, -SlabThickness, 0.0, /*bCeiling*/ false);
	if (bGenerateCeiling)
	{
		BuildFloorOrCeiling(CeilingMesh, Height - SlabThickness, Height, /*bCeiling*/ true);
	}
	BuildWalls();
}

void ADungeonRoomShape::BuildFloorOrCeiling(UInstancedStaticMeshComponent* Component, double ZMin, double ZMax, bool bCeiling)
{
	const double Cell = DungeonGrid::CellSize;
	for (int32 X = 0; X < SizeInCells.X; ++X)
	{
		for (int32 Y = 0; Y < SizeInCells.Y; ++Y)
		{
			const FIntPoint CellPos(X, Y);
			if (!IsCellOccupied(CellPos))
			{
				continue;
			}
			const FVector Min(X * Cell, Y * Cell, ZMin);
			const FVector Max((X + 1) * Cell, (Y + 1) * Cell, ZMax);

			const FRoomShapeVerticalOpening* Hole = VerticalOpenings.FindByPredicate([&CellPos, bCeiling](const FRoomShapeVerticalOpening& O)
			{
				return O.Cell == CellPos && O.bCeiling == bCeiling;
			});
			if (!Hole)
			{
				AddBox(Component, Min, Max);
				continue;
			}

			// Trou carré centré : quatre bandes autour (rien si le trou prend toute la cellule).
			const double Half = FMath::Min(GetVerticalHoleSize(Hole->Type), Cell) * 0.5;
			const FVector Center = (Min + Max) * 0.5;
			const double HX0 = Center.X - Half, HX1 = Center.X + Half;
			const double HY0 = Center.Y - Half, HY1 = Center.Y + Half;
			AddBox(Component, FVector(Min.X, Min.Y, ZMin), FVector(HX0, Max.Y, ZMax));
			AddBox(Component, FVector(HX1, Min.Y, ZMin), FVector(Max.X, Max.Y, ZMax));
			AddBox(Component, FVector(HX0, Min.Y, ZMin), FVector(HX1, HY0, ZMax));
			AddBox(Component, FVector(HX0, HY1, ZMin), FVector(HX1, Max.Y, ZMax));
		}
	}
}

void ADungeonRoomShape::BuildWalls()
{
	const double Cell = DungeonGrid::CellSize;
	const double Story = DungeonGrid::FloorHeight;
	const double T = WallThickness;

	for (int32 X = 0; X < SizeInCells.X; ++X)
	{
		for (int32 Y = 0; Y < SizeInCells.Y; ++Y)
		{
			const FIntPoint CellPos(X, Y);
			if (!IsCellOccupied(CellPos))
			{
				continue;
			}
			for (int32 SideIndex = 0; SideIndex < 4; ++SideIndex)
			{
				const ERoomShapeSide Side = static_cast<ERoomShapeSide>(SideIndex);
				if (IsCellOccupied(CellPos + SideOffset(Side)))
				{
					continue;	// cellule voisine dans la pièce : pas de mur
				}

				// Le mur est à l'intérieur de la cellule, contre sa face : deux pièces accolées
				// ont chacune le leur, sans chevauchement.
				const bool bAlongY = Side == ERoomShapeSide::PosX || Side == ERoomShapeSide::NegX;
				const double A0 = bAlongY ? Y * Cell : X * Cell;	// début du mur le long de la face
				const double A1 = A0 + Cell;
				double C0, C1;	// épaisseur, perpendiculaire à la face
				switch (Side)
				{
				case ERoomShapeSide::PosX: C0 = (X + 1) * Cell - T; C1 = (X + 1) * Cell; break;
				case ERoomShapeSide::NegX: C0 = X * Cell;           C1 = X * Cell + T;   break;
				case ERoomShapeSide::PosY: C0 = (Y + 1) * Cell - T; C1 = (Y + 1) * Cell; break;
				default:                   C0 = Y * Cell;           C1 = Y * Cell + T;   break;
				}
				auto MakeBox = [&](double Along0, double Along1, double Z0, double Z1)
				{
					const FVector Min = bAlongY ? FVector(C0, Along0, Z0) : FVector(Along0, C0, Z0);
					const FVector Max = bAlongY ? FVector(C1, Along1, Z1) : FVector(Along1, C1, Z1);
					AddBox(WallMesh, Min, Max);
				};

				for (int32 Floor = 0; Floor < Floors; ++Floor)
				{
					const double Z0 = Floor * Story;
					const double Z1 = Z0 + Story;
					const FRoomShapeOpening* Opening = Openings.FindByPredicate([&CellPos, Side, Floor](const FRoomShapeOpening& O)
					{
						return O.Cell == CellPos && O.Side == Side && O.Floor == Floor;
					});
					if (!Opening)
					{
						MakeBox(A0, A1, Z0, Z1);
						continue;
					}
					// Deux montants et un linteau autour de l'ouverture, centrée sur le côté de cellule.
					const double Mid = (A0 + A1) * 0.5;
					const double HalfWidth = GetOpeningWidth(Opening->Type) * 0.5;
					const double OpeningTop = Z0 + GetOpeningHeight(Opening->Type);
					MakeBox(A0, Mid - HalfWidth, Z0, Z1);
					MakeBox(Mid + HalfWidth, A1, Z0, Z1);
					MakeBox(Mid - HalfWidth, Mid + HalfWidth, OpeningTop, Z1);
				}
			}
		}
	}
}

// =============================================================================
// Boutons
// =============================================================================

void ADungeonRoomShape::RefreshInEditor()
{
#if WITH_EDITOR
	RerunConstructionScripts();
#else
	Rebuild();
#endif
}

void ADungeonRoomShape::RandomizeOpenings()
{
	FRandomStream Stream(RandomSeed);

	// Emplacements possibles : murs extérieurs sur une face de la boîte englobante, au rez-de-chaussée.
	TArray<FRoomShapeOpening> Candidates;
	for (int32 X = 0; X < SizeInCells.X; ++X)
	{
		for (int32 Y = 0; Y < SizeInCells.Y; ++Y)
		{
			for (int32 SideIndex = 0; SideIndex < 4; ++SideIndex)
			{
				const ERoomShapeSide Side = static_cast<ERoomShapeSide>(SideIndex);
				if (IsOnOuterFace(FIntPoint(X, Y), Side))
				{
					FRoomShapeOpening& Candidate = Candidates.AddDefaulted_GetRef();
					Candidate.Cell = FIntPoint(X, Y);
					Candidate.Side = Side;
				}
			}
		}
	}
	for (int32 Index = Candidates.Num() - 1; Index > 0; --Index)
	{
		Candidates.Swap(Index, Stream.RandRange(0, Index));
	}

	const int32 MaxCount = FMath::Min(FMath::Max(RandomMinOpenings, RandomMaxOpenings), Candidates.Num());
	const int32 Count = FMath::Clamp(Stream.RandRange(RandomMinOpenings, FMath::Max(RandomMinOpenings, RandomMaxOpenings)), 0, MaxCount);

	Modify();
	Openings.Reset();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FRoomShapeOpening Opening = Candidates[Index];
		Opening.Type = RandomTypes.IsEmpty() ? FName(TEXT("Door")) : RandomTypes[Stream.RandRange(0, RandomTypes.Num() - 1)];
		Openings.Add(Opening);
	}

	// Ouvertures au sol puis au plafond, dans des cellules distinctes pour chaque face.
	VerticalOpenings.Reset();
	TArray<FIntPoint> Cells;
	for (int32 X = 0; X < SizeInCells.X; ++X)
	{
		for (int32 Y = 0; Y < SizeInCells.Y; ++Y)
		{
			if (IsCellOccupied(FIntPoint(X, Y)))
			{
				Cells.Add(FIntPoint(X, Y));
			}
		}
	}
	for (const bool bCeiling : { false, true })
	{
		TArray<FIntPoint> Pool = Cells;
		const int32 Wanted = FMath::Min(bCeiling ? RandomCeilingOpenings : RandomFloorOpenings, Pool.Num());
		for (int32 Index = 0; Index < Wanted; ++Index)
		{
			const int32 Pick = Stream.RandRange(0, Pool.Num() - 1);
			FRoomShapeVerticalOpening& Opening = VerticalOpenings.AddDefaulted_GetRef();
			Opening.Cell = Pool[Pick];
			Opening.bCeiling = bCeiling;
			Opening.Type = RandomVerticalType;
			Pool.RemoveAtSwap(Pick);
		}
	}

	RefreshInEditor();
}

void ADungeonRoomShape::RandomizeWithNewSeed()
{
	Modify();
	RandomSeed = FMath::Rand();
	RandomizeOpenings();
}

void ADungeonRoomShape::ClearOpenings()
{
	Modify();
	Openings.Reset();
	VerticalOpenings.Reset();
	RefreshInEditor();
}
