#include "WayfarerTestDungeon.h"

#include "DungeonKit.h"
#include "DungeonTags.h"
#include "RoomShapeCaps.h"
#include "ShapedRoomModule.h"

namespace
{
	using ESide = ERoomShapeSide;

	FGameplayTagContainer MakeTags(std::initializer_list<FGameplayTag> Tags)
	{
		FGameplayTagContainer Container;
		for (const FGameplayTag& Tag : Tags)
		{
			Container.AddTag(Tag);
		}
		return Container;
	}

	/** Centre de la cellule, au sol (repère du module). */
	FVector CellCenter(double X, double Y)
	{
		return FVector((X + 0.5) * DungeonGrid::CellSize, (Y + 0.5) * DungeonGrid::CellSize, 0.0);
	}

	/** Points d'apparition : le centre de chaque cellule occupée, puis on se serre autour. */
	void AddSpawnPointsPerCell(UShapedRoomModule& Module)
	{
		for (int32 X = 0; X < Module.Shape.SizeInCells.X; ++X)
		{
			for (int32 Y = 0; Y < Module.Shape.SizeInCells.Y; ++Y)
			{
				if (Module.Shape.IsCellOccupied(FIntPoint(X, Y)))
				{
					Module.SpawnPoints.Add(FTransform(CellCenter(X, Y)));
				}
			}
		}
	}

	void AddObjectiveSlot(UShapedRoomModule& Module, const FVector& Location, EDungeonObjectiveTarget Target, float Yaw = 0.f)
	{
		FDungeonObjectiveSlot& Slot = Module.ObjectiveSlots.AddDefaulted_GetRef();
		Slot.Transform = FTransform(FRotator(0.f, Yaw, 0.f), Location + FVector(0.0, 0.0, 60.0));
		Slot.Target = Target;
	}
}

UDungeonKit* WayfarerTestDungeon::BuildKit(UObject* Outer)
{
	using namespace DungeonTags;

	UDungeonKit* Kit = NewObject<UDungeonKit>(Outer, TEXT("DK_Test"), RF_Transient);
	Kit->CorridorRatio = 0.5f;
	Kit->MaxBranchLength = 2;
	Kit->StairsChance = 0.f;
	Kit->DropChance = 0.f;
	Kit->ClimbBranchChance = 0.f;
	Kit->MaxHiddenShortcuts = 0;
	Kit->MinEntranceDistance = 0.6f;
	Kit->SafeRadius = 1;
	Kit->SocketCapClass = ARoomShapeWallCap::StaticClass();
	Kit->EntryCapClass = ARoomShapeWallCap::StaticClass();
	Kit->VerticalCapClass = ARoomShapeSlabCap::StaticClass();

	auto Add = [Kit](const TCHAR* Name, const FRoomShapeDesc& Shape, const FGameplayTagContainer& Tags, float Weight = 1.f)
	{
		UShapedRoomModule* Module = UShapedRoomModule::Create(Kit, Name, Shape, Tags);
		Module->Weight = Weight;
		Kit->Modules.Add(Module);
		return Module;
	};

	// --- Couloirs : 4 m de large, ouvertures Entry sur les murs latéraux ----------------------------

	// Droit court : 1 cellule, de -X à +X.
	Add(TEXT("DM_Test_CorridorShort"), FRoomShapeDesc(1, 1)
		.Open(0, 0, ESide::NegX).Open(0, 0, ESide::PosX)
		.Open(0, 0, ESide::PosY, DungeonSockets::Entry()).Open(0, 0, ESide::NegY, DungeonSockets::Entry()),
		MakeTags({ Kind_Corridor }));

	// Droit : 2 cellules.
	Add(TEXT("DM_Test_Corridor"), FRoomShapeDesc(2, 1)
		.Open(0, 0, ESide::NegX).Open(1, 0, ESide::PosX)
		.Open(0, 0, ESide::PosY, DungeonSockets::Entry()).Open(1, 0, ESide::NegY, DungeonSockets::Entry()),
		MakeTags({ Kind_Corridor }), 1.5f);

	// Long : 3 cellules.
	Add(TEXT("DM_Test_CorridorLong"), FRoomShapeDesc(3, 1)
		.Open(0, 0, ESide::NegX).Open(2, 0, ESide::PosX)
		.Open(1, 0, ESide::PosY, DungeonSockets::Entry()).Open(1, 0, ESide::NegY, DungeonSockets::Entry()),
		MakeTags({ Kind_Corridor }));

	// Coude : de -X vers +Y.
	Add(TEXT("DM_Test_Corner"), FRoomShapeDesc(1, 1)
		.Open(0, 0, ESide::NegX).Open(0, 0, ESide::PosY)
		.Open(0, 0, ESide::NegY, DungeonSockets::Entry()),
		MakeTags({ Kind_Corridor, Shape_Corner }));

	// Jonction en T.
	Add(TEXT("DM_Test_JunctionT"), FRoomShapeDesc(1, 1)
		.Open(0, 0, ESide::NegX).Open(0, 0, ESide::PosX).Open(0, 0, ESide::PosY)
		.Open(0, 0, ESide::NegY, DungeonSockets::Entry()),
		MakeTags({ Kind_Junction }));

	// Carrefour.
	Add(TEXT("DM_Test_Crossroads"), FRoomShapeDesc(1, 1)
		.Open(0, 0, ESide::NegX).Open(0, 0, ESide::PosX)
		.Open(0, 0, ESide::NegY).Open(0, 0, ESide::PosY),
		MakeTags({ Kind_Junction }), 0.7f);

	// --- Salles ---------------------------------------------------------------------------------

	UShapedRoomModule* Small = Add(TEXT("DM_Test_RoomSmall"), FRoomShapeDesc(2, 2)
		.Open(0, 0, ESide::NegX).Open(1, 1, ESide::PosX).Open(1, 0, ESide::NegY),
		MakeTags({ Kind_Room, Size_Small }));
	AddSpawnPointsPerCell(*Small);

	UShapedRoomModule* Medium = Add(TEXT("DM_Test_RoomMedium"), FRoomShapeDesc(3, 3)
		.Open(0, 1, ESide::NegX).Open(2, 1, ESide::PosX)
		.Open(1, 0, ESide::NegY).Open(1, 2, ESide::PosY),
		MakeTags({ Kind_Room, Size_Medium }));
	AddSpawnPointsPerCell(*Medium);

	// En L : 3 x 3 sans les cellules (2, 1) et (2, 2).
	UShapedRoomModule* LShape = Add(TEXT("DM_Test_RoomL"), FRoomShapeDesc(3, 3)
		.Remove(2, 2).Remove(2, 1)
		.Open(0, 1, ESide::NegX).Open(2, 0, ESide::PosX).Open(1, 2, ESide::PosY),
		MakeTags({ Kind_Room, Size_Medium }), 0.8f);
	AddSpawnPointsPerCell(*LShape);

	// Trésor : bout de branche, une seule porte.
	UShapedRoomModule* Treasure = Add(TEXT("DM_Test_Treasure"), FRoomShapeDesc(2, 2)
		.Open(0, 0, ESide::NegX),
		MakeTags({ Kind_Room, Function_Treasure }));
	AddSpawnPointsPerCell(*Treasure);

	// --- Entrée : petite pièce accrochée sur une ouverture Entry de couloir ---------------------------

	UShapedRoomModule* Entrance = Add(TEXT("DM_Test_Entrance"), FRoomShapeDesc(1, 1)
		.Open(0, 0, ESide::NegX, DungeonSockets::Entry()),
		MakeTags({ Function_Entrance }));
	// Arrivée du joueur : au centre, face à l'ouverture (vers -X).
	Entrance->SpawnPoints.Add(FTransform(FRotator(0.f, 180.f, 0.f), CellCenter(0, 0)));

	// --- Salles d'objectif ----------------------------------------------------------------------------

	// Générique (récupérer un objet) : deux portes, l'objet au fond.
	UShapedRoomModule* Objective = Add(TEXT("DM_Test_Objective"), FRoomShapeDesc(3, 3)
		.Open(0, 1, ESide::NegX).Open(1, 2, ESide::PosY),
		MakeTags({ Kind_Room, Function_Objective }));
	AddSpawnPointsPerCell(*Objective);
	AddObjectiveSlot(*Objective, CellCenter(2, 0), EDungeonObjectiveTarget::Item);
	AddObjectiveSlot(*Objective, CellCenter(2, 1), EDungeonObjectiveTarget::Captive, 180.f);
	AddObjectiveSlot(*Objective, CellCenter(1, 1), EDungeonObjectiveTarget::Enemy, 180.f);

	// Prison (sauvetage) : une salle de garde et une cellule au fond, le captif dans la cellule.
	UShapedRoomModule* Prison = Add(TEXT("DM_Test_Prison"), FRoomShapeDesc(3, 2)
		.Open(0, 0, ESide::NegX).Open(1, 1, ESide::PosY),
		MakeTags({ Kind_Room, Function_Objective, Objective_Prison }));
	Prison->SpawnPoints = { FTransform(CellCenter(0, 0)), FTransform(CellCenter(1, 0)), FTransform(CellCenter(0, 1)) };
	AddObjectiveSlot(*Prison, CellCenter(2, 1), EDungeonObjectiveTarget::Captive, 180.f);

	// Repaire (éliminer) : grande salle, la cible au centre, face à l'entrée.
	UShapedRoomModule* Lair = Add(TEXT("DM_Test_Lair"), FRoomShapeDesc(4, 4)
		.Open(0, 1, ESide::NegX).Open(2, 3, ESide::PosY),
		MakeTags({ Kind_Room, Function_Objective, Objective_Lair, Size_Large }));
	AddSpawnPointsPerCell(*Lair);
	AddObjectiveSlot(*Lair, FVector(2.0 * DungeonGrid::CellSize, 2.0 * DungeonGrid::CellSize, 0.0), EDungeonObjectiveTarget::Enemy, 180.f);

	return Kit;
}
