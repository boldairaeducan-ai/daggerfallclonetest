#include "RoomModule.h"

#include "DungeonTags.h"

#if WITH_EDITOR
#include "Components/SceneComponent.h"
#include "DungeonMarkers.h"
#include "DungeonShapeSource.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "Misc/DataValidation.h"
#include "Misc/MessageDialog.h"
#endif

#include UE_INLINE_GENERATED_CPP_BY_NAME(RoomModule)

#define LOCTEXT_NAMESPACE "RoomModule"

// =============================================================================
// Cohérence de la fiche
// =============================================================================

void URoomModule::CheckConsistency(TArray<FText>& OutErrors, TArray<FText>& OutWarnings) const
{
	const FGameplayTagContainer Kinds = Tags.Filter(FGameplayTagContainer(DungeonTags::Kind));
	const bool bEntrance = Tags.HasTagExact(DungeonTags::Function_Entrance);
	const bool bObjective = Tags.HasTagExact(DungeonTags::Function_Objective);
	const bool bPassage = Tags.HasTagExact(DungeonTags::Kind_Corridor) || Tags.HasTagExact(DungeonTags::Kind_Junction) || Tags.HasTagExact(DungeonTags::Kind_Stairs);

	int32 Entries = 0;
	for (const FDoorSocket& Socket : Sockets)
	{
		Entries += Socket.IsEntry() ? 1 : 0;
	}
	const int32 Connections = CountConnectionSockets();

	if (Level.IsNull())
	{
		OutErrors.Add(LOCTEXT("NoLevel", "Aucun niveau (Level) : la pièce serait invisible."));
	}
	if (Kinds.IsEmpty() && !bEntrance)
	{
		OutErrors.Add(LOCTEXT("NoKind", "Aucun tag Room.Kind.* : le générateur ne saura pas où utiliser cette pièce."));
	}
	if (Kinds.Num() > 1)
	{
		OutWarnings.Add(LOCTEXT("ManyKinds", "Plusieurs tags Room.Kind.* : la pièce servira à plusieurs usages."));
	}
	if (Sockets.IsEmpty())
	{
		OutErrors.Add(LOCTEXT("NoSockets", "Aucune ouverture."));
	}
	if (Tags.HasTagExact(DungeonTags::Kind_Corridor) && Connections != 2)
	{
		OutWarnings.Add(FText::Format(LOCTEXT("CorridorSockets", "Couloir avec {0} ouverture(s) de liaison (2 attendues ; une jonction porte Room.Kind.Junction)."), Connections));
	}
	if (Tags.HasTagExact(DungeonTags::Kind_Junction) && Connections < 3)
	{
		OutWarnings.Add(FText::Format(LOCTEXT("JunctionSockets", "Jonction avec {0} ouverture(s) de liaison (3 ou plus attendues)."), Connections));
	}
	if (bEntrance)
	{
		if (Entries == 0)
		{
			OutErrors.Add(LOCTEXT("EntranceNoEntry", "Pièce d'entrée sans ouverture Entry : elle ne peut s'accrocher à aucun couloir."));
		}
		if (SpawnPoints.IsEmpty())
		{
			OutWarnings.Add(LOCTEXT("EntranceNoSpawn", "Pièce d'entrée sans emplacement : l'arrivée du joueur sera calculée (EntranceSpawnOffset)."));
		}
	}
	else if (Entries > 0 && !bPassage)
	{
		OutWarnings.Add(LOCTEXT("EntryIgnored", "Ouvertures Entry hors d'un couloir, d'une jonction ou d'un escalier : elles seront ignorées."));
	}
	for (const FDoorSocket& Socket : Sockets)
	{
		if (Socket.Direction == EDungeonSocketDirection::Up && Socket.Location.Z > DungeonGrid::MaxFallHeight)
		{
			OutWarnings.Add(FText::Format(LOCTEXT("VerticalTooHigh", "Ouverture de plafond à {0} cm du sol : plus d'un étage de chute, le générateur la fermera toujours."),
				FText::AsNumber(FMath::RoundToInt(Socket.Location.Z))));
		}
	}
	if (bObjective && ObjectiveSlots.IsEmpty())
	{
		OutErrors.Add(LOCTEXT("ObjectiveNoSlot", "Salle d'objectif sans emplacement d'objectif (ADungeonObjectiveMarker)."));
	}
	if (!bObjective && !ObjectiveSlots.IsEmpty())
	{
		OutWarnings.Add(LOCTEXT("SlotIgnored", "Emplacements d'objectif hors d'une salle Room.Function.Objective : ils seront ignorés."));
	}

	// Dimensions sur la grille.
	const FVector Size = Bounds.GetSize();
	const auto OffGrid = [](double Value, double Step) { return FMath::Abs(Value - FMath::RoundToDouble(Value / Step) * Step) > 1.0; };
	if (Bounds.IsValid && (OffGrid(Size.X, DungeonGrid::CellSize) || OffGrid(Size.Y, DungeonGrid::CellSize)))
	{
		OutWarnings.Add(FText::Format(LOCTEXT("BoundsOffGrid", "Dimensions {0} x {1} cm : pas des multiples de 4 m."), FText::AsNumber(Size.X), FText::AsNumber(Size.Y)));
	}

	// Ouvertures en double.
	for (int32 A = 0; A < Sockets.Num(); ++A)
	{
		for (int32 B = A + 1; B < Sockets.Num(); ++B)
		{
			if (FVector::Dist(Sockets[A].Location, Sockets[B].Location) < 1.0)
			{
				OutErrors.Add(FText::Format(LOCTEXT("DuplicateSocket", "Ouvertures {0} et {1} au même endroit."), A, B));
			}
		}
	}
}

#if WITH_EDITOR
EDataValidationResult URoomModule::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	TArray<FText> Errors, Warnings;
	CheckConsistency(Errors, Warnings);
	for (const FText& Error : Errors)
	{
		Context.AddError(Error);
	}
	for (const FText& Warning : Warnings)
	{
		Context.AddWarning(Warning);
	}
	return Errors.IsEmpty() ? Result : EDataValidationResult::Invalid;
}
#endif

// =============================================================================
// Cuisson
// =============================================================================

#if WITH_EDITOR
DEFINE_LOG_CATEGORY_STATIC(LogRoomBake, Log, All);

namespace
{
	/** Transform dans l'espace du niveau, que le niveau soit ouvert (composants enregistrés) ou seulement chargé. */
	FTransform GetLevelTransform(const AActor& Actor)
	{
		const USceneComponent* Root = Actor.GetRootComponent();
		if (!Root)
		{
			return FTransform::Identity;
		}
		return Root->IsRegistered() ? Root->GetComponentTransform() : Root->GetRelativeTransform();
	}

	/** Valeur la plus proche de Origin + Offset + k * Step. */
	double SnapTo(double Value, double Origin, double Offset, double Step)
	{
		return Origin + Offset + FMath::RoundToDouble((Value - Origin - Offset) / Step) * Step;
	}

	/** Position et orientation au sol, tournées en quarts de tour (emplacements de créature et d'objectif). */
	FTransform FlattenTransform(const FTransform& Transform)
	{
		return FTransform(FRotator(0.0, Transform.Rotator().Yaw, 0.0), Transform.GetLocation());
	}
}
#endif

void URoomModule::BakeFromLevel()
{
#if WITH_EDITOR
	TArray<FText> Errors;
	TArray<FText> Warnings;
	TArray<FText> Fixes;

	auto Report = [this, &Errors, &Warnings, &Fixes](const FText& Summary)
	{
		FString Text = Summary.ToString();
		auto Append = [&Text](const TCHAR* Header, const TArray<FText>& Lines)
		{
			if (!Lines.IsEmpty())
			{
				Text += FString::Printf(TEXT("\n\n%s"), Header);
				for (const FText& Line : Lines)
				{
					Text += TEXT("\n  - ") + Line.ToString();
				}
			}
		};
		Append(TEXT("Erreurs :"), Errors);
		Append(TEXT("Avertissements :"), Warnings);
		Append(TEXT("Corrections (alignement sur la grille) :"), Fixes);
		UE_LOG(LogRoomBake, Log, TEXT("%s : %s"), *GetName(), *Text);
		FMessageDialog::Open(EAppMsgType::Ok, FText::FromString(Text), FText::Format(LOCTEXT("BakeTitle", "Cuire la fiche : {0}"), FText::FromString(GetName())));
	};

	UWorld* World = Level.LoadSynchronous();
	if (!World || !World->PersistentLevel)
	{
		Errors.Add(LOCTEXT("BakeNoLevel", "Le niveau (Level) est vide ou introuvable."));
		Report(LOCTEXT("BakeFailed", "Fiche inchangée."));
		return;
	}

	// 1) Repères.
	TArray<const ADungeonSocketMarker*> SocketMarkers;
	TArray<const ADungeonSpawnMarker*> SpawnMarkers;
	TArray<const ADungeonObjectiveMarker*> ObjectiveMarkers;
	TArray<const ADungeonBoundsVolume*> BoundsVolumes;
	TArray<const AActor*> ShapeSources;
	TArray<const AActor*> Geometry;
	for (const AActor* Actor : World->PersistentLevel->Actors)
	{
		if (!IsValid(Actor))
		{
			continue;
		}
		if (const ADungeonSocketMarker* Socket = Cast<ADungeonSocketMarker>(Actor)) { SocketMarkers.Add(Socket); }
		else if (const ADungeonSpawnMarker* Spawn = Cast<ADungeonSpawnMarker>(Actor)) { SpawnMarkers.Add(Spawn); }
		else if (const ADungeonObjectiveMarker* Objective = Cast<ADungeonObjectiveMarker>(Actor)) { ObjectiveMarkers.Add(Objective); }
		else if (const ADungeonBoundsVolume* Volume = Cast<ADungeonBoundsVolume>(Actor)) { BoundsVolumes.Add(Volume); }
		else if (Cast<IDungeonShapeSource>(Actor)) { ShapeSources.Add(Actor); }
		else if (!Actor->IsA<ADungeonMarker>()) { Geometry.Add(Actor); }
	}
	// Formes générées (ADungeonRoomShape...) : limites et ouvertures connues sans repère.
	FBox ShapeBounds(ForceInit);
	TArray<FDoorSocket> ShapeSockets;
	for (const AActor* Actor : ShapeSources)
	{
		const FTransform Transform = GetLevelTransform(*Actor);
		if (!Transform.GetRotation().IsIdentity(1.e-4) || !Transform.GetScale3D().Equals(FVector::OneVector))
		{
			Errors.Add(FText::Format(LOCTEXT("ShapeTransformed", "{0} : une forme de pièce ne doit être ni tournée ni mise à l'échelle."), FText::FromString(Actor->GetActorNameOrLabel())));
			continue;
		}
		FBox LocalBounds(ForceInit);
		TArray<FDoorSocket> LocalSockets;
		Cast<IDungeonShapeSource>(Actor)->GetShapeLayout(LocalBounds, LocalSockets);
		ShapeBounds += LocalBounds.ShiftBy(Transform.GetLocation());
		for (FDoorSocket& Socket : LocalSockets)
		{
			Socket.Location += Transform.GetLocation();
			ShapeSockets.Add(Socket);
		}
	}

	if (SocketMarkers.IsEmpty() && ShapeSockets.IsEmpty())
	{
		Errors.Add(LOCTEXT("BakeNoSocket", "Aucun repère d'ouverture (ADungeonSocketMarker). Si le niveau range ses acteurs dans des fichiers séparés (One File Per Actor), ouvrez-le dans l'éditeur avant de cuire."));
		Report(LOCTEXT("BakeFailed", "Fiche inchangée."));
		return;
	}

	// 2) Limites : le volume s'il existe, sinon les formes générées, sinon la géométrie qui a des
	//    collisions. Arrondies à la grille.
	FBox Raw(ForceInit);
	if (!BoundsVolumes.IsEmpty())
	{
		Raw = BoundsVolumes[0]->GetBox();
		if (BoundsVolumes.Num() > 1)
		{
			Warnings.Add(LOCTEXT("BakeManyVolumes", "Plusieurs volumes de limites : seul le premier est utilisé."));
		}
	}
	else if (ShapeBounds.IsValid)
	{
		Raw = ShapeBounds;
	}
	else
	{
		bool bUnregistered = false;
		for (const AActor* Actor : Geometry)
		{
			if (!Actor->GetRootComponent() || !Actor->GetRootComponent()->IsRegistered())
			{
				bUnregistered = true;
				continue;
			}
			const FBox ActorBox = Actor->GetComponentsBoundingBox(/*bNonColliding*/ false, /*bIncludeFromChildActors*/ true);
			if (ActorBox.IsValid)
			{
				Raw += ActorBox;
			}
		}
		if (bUnregistered && !Raw.IsValid)
		{
			Errors.Add(LOCTEXT("BakeClosedLevel", "Limites incalculables : ouvrez le niveau dans l'éditeur, ou ajoutez un ADungeonBoundsVolume."));
		}
	}
	if (!Raw.IsValid)
	{
		Errors.Add(LOCTEXT("BakeNoBounds", "Aucune géométrie avec collisions ni volume de limites : dimensions inconnues."));
		Report(LOCTEXT("BakeFailed", "Fiche inchangée."));
		return;
	}

	const double Cell = DungeonGrid::CellSize;
	const double Floor = DungeonGrid::FloorHeight;
	const double Tolerance = DungeonGrid::SnapTolerance;

	FBox NewBounds;
	NewBounds.Min = FVector(SnapTo(Raw.Min.X, 0.0, 0.0, Cell), SnapTo(Raw.Min.Y, 0.0, 0.0, Cell), SnapTo(Raw.Min.Z, 0.0, 0.0, Floor));
	NewBounds.Max = FVector(SnapTo(Raw.Max.X, 0.0, 0.0, Cell), SnapTo(Raw.Max.Y, 0.0, 0.0, Cell),
		FMath::Max(NewBounds.Min.Z + Floor, FMath::CeilToDouble(Raw.Max.Z / Floor) * Floor));
	NewBounds.IsValid = 1;
	if (NewBounds.Max.X <= NewBounds.Min.X || NewBounds.Max.Y <= NewBounds.Min.Y)
	{
		Errors.Add(LOCTEXT("BakeTooSmall", "Pièce plus petite qu'une cellule de 4 m."));
	}
	const double BoundsShift = FMath::Max((Raw.Min - NewBounds.Min).GetAbs().GetMax(), (Raw.Max - NewBounds.Max).GetAbs().GetMax());
	if (BoundsShift > 50.0)
	{
		Warnings.Add(FText::Format(LOCTEXT("BakeBoundsShift", "Limites arrondies à la grille de {0} cm : la géométrie n'est pas alignée sur 4 m (pivot au coin de la cellule ?)."), FText::AsNumber(FMath::RoundToInt(BoundsShift))));
	}

	// 3) Ouvertures : sur le bord de la pièce, tournées vers l'extérieur, au milieu d'un côté de cellule.
	TArray<FDoorSocket> NewSockets;
	for (const ADungeonSocketMarker* Marker : SocketMarkers)
	{
		const FText Name = FText::FromString(Marker->GetActorNameOrLabel());
		const FTransform Transform = GetLevelTransform(*Marker);
		FVector Location = Transform.GetLocation();

		// Plafond ou sol : centre d'une cellule, sur la face haute ou basse de la pièce.
		if (Marker->Direction != EDungeonSocketDirection::Side)
		{
			const bool bUp = Marker->Direction == EDungeonSocketDirection::Up;
			const double FaceZ = bUp ? NewBounds.Max.Z : NewBounds.Min.Z;
			const FVector Snapped(SnapTo(Location.X, NewBounds.Min.X, Cell * 0.5, Cell), SnapTo(Location.Y, NewBounds.Min.Y, Cell * 0.5, Cell), FaceZ);
			if (!NewBounds.ExpandBy(1.0).IsInsideOrOn(Snapped))
			{
				Errors.Add(FText::Format(LOCTEXT("VerticalOutside", "{0} : en dehors de la pièce."), Name));
				continue;
			}
			if (FVector::Dist2D(Location, Snapped) > Tolerance || FMath::Abs(Location.Z - FaceZ) > Tolerance)
			{
				Errors.Add(FText::Format(LOCTEXT("VerticalOffGrid", "{0} : une ouverture de plafond ou de sol doit être au centre d'une cellule, à la hauteur du {1}."),
					Name, bUp ? LOCTEXT("Ceiling", "plafond") : LOCTEXT("FloorWord", "plancher")));
				continue;
			}
			FDoorSocket& Socket = NewSockets.AddDefaulted_GetRef();
			Socket.Location = Snapped;
			Socket.Direction = Marker->Direction;
			Socket.Type = Marker->Type;
			Socket.ConnectivityGroup = Marker->ConnectivityGroup;
			continue;
		}

		const double Yaw = FRotator::NormalizeAxis(Transform.Rotator().Yaw);
		const int32 Quarter = ((FMath::RoundToInt(Yaw / 90.0) % 4) + 4) % 4;
		if (FMath::Abs(FRotator::NormalizeAxis(Yaw - Quarter * 90.0)) > 1.0)
		{
			Fixes.Add(FText::Format(LOCTEXT("FixYaw", "{0} : orientation {1}° arrondie à {2}°."), Name, FText::AsNumber(FMath::RoundToInt(Yaw)), Quarter * 90));
		}

		// Quart 0 : +X, 1 : +Y, 2 : -X, 3 : -Y.
		const bool bAlongY = Quarter % 2 == 0;	// face perpendiculaire à X : on se déplace le long de Y
		double& Across = bAlongY ? Location.X : Location.Y;
		double& Along = bAlongY ? Location.Y : Location.X;
		const double Face = Quarter == 0 ? NewBounds.Max.X : Quarter == 1 ? NewBounds.Max.Y : Quarter == 2 ? NewBounds.Min.X : NewBounds.Min.Y;
		const double AlongMin = bAlongY ? NewBounds.Min.Y : NewBounds.Min.X;
		const double AlongMax = bAlongY ? NewBounds.Max.Y : NewBounds.Max.X;

		if (FMath::Abs(Across - Face) > Tolerance)
		{
			Errors.Add(FText::Format(LOCTEXT("SocketOffFace", "{0} : pas sur le bord de la pièce vers lequel pointe sa flèche (écart {1} cm). Placez-le sur le bord et tournez la flèche vers l'extérieur."),
				Name, FText::AsNumber(FMath::RoundToInt(FMath::Abs(Across - Face)))));
			continue;
		}
		Across = Face;

		const double SnappedAlong = SnapTo(Along, AlongMin, Cell * 0.5, Cell);
		if (SnappedAlong < AlongMin || SnappedAlong > AlongMax)
		{
			Errors.Add(FText::Format(LOCTEXT("SocketOutside", "{0} : en dehors du côté de la pièce."), Name));
			continue;
		}
		if (FMath::Abs(Along - SnappedAlong) > Tolerance)
		{
			Errors.Add(FText::Format(LOCTEXT("SocketOffGrid", "{0} : pas au milieu d'un côté de cellule (écart {1} cm)."), Name, FText::AsNumber(FMath::RoundToInt(FMath::Abs(Along - SnappedAlong)))));
			continue;
		}
		if (FMath::Abs(Along - SnappedAlong) > 0.5)
		{
			Fixes.Add(FText::Format(LOCTEXT("FixAlong", "{0} : recentré de {1} cm."), Name, FText::AsNumber(FMath::RoundToInt(FMath::Abs(Along - SnappedAlong)))));
		}
		Along = SnappedAlong;

		const double SnappedZ = SnapTo(Location.Z, NewBounds.Min.Z, 0.0, Floor);
		if (FMath::Abs(Location.Z - SnappedZ) > Tolerance)
		{
			Errors.Add(FText::Format(LOCTEXT("SocketOffFloor", "{0} : pas au sol d'un étage (écart {1} cm)."), Name, FText::AsNumber(FMath::RoundToInt(FMath::Abs(Location.Z - SnappedZ)))));
			continue;
		}
		Location.Z = SnappedZ;

		FDoorSocket& Socket = NewSockets.AddDefaulted_GetRef();
		Socket.Location = Location;
		Socket.QuarterTurns = Quarter;
		Socket.Type = Marker->Type;
		Socket.ConnectivityGroup = Marker->ConnectivityGroup;
	}

	// Ouvertures des formes générées : déjà sur la grille.
	NewSockets.Append(ShapeSockets);

	// 4) Emplacements.
	TArray<FTransform> NewSpawnPoints;
	for (const ADungeonSpawnMarker* Marker : SpawnMarkers)
	{
		NewSpawnPoints.Add(FlattenTransform(GetLevelTransform(*Marker)));
	}
	TArray<FDungeonObjectiveSlot> NewSlots;
	for (const ADungeonObjectiveMarker* Marker : ObjectiveMarkers)
	{
		FDungeonObjectiveSlot& Slot = NewSlots.AddDefaulted_GetRef();
		Slot.Transform = FlattenTransform(GetLevelTransform(*Marker));
		Slot.Target = Marker->Target;
		if (!NewBounds.IsInsideOrOn(Slot.Transform.GetLocation()))
		{
			Warnings.Add(FText::Format(LOCTEXT("SlotOutside", "{0} : emplacement d'objectif hors des limites."), FText::FromString(Marker->GetActorNameOrLabel())));
		}
	}

	if (!Errors.IsEmpty())
	{
		Report(LOCTEXT("BakeFailed", "Fiche inchangée."));
		return;
	}

	// 5) Écriture, puis contrôles de cohérence sur la fiche obtenue.
	Modify();
	Bounds = NewBounds;
	Sockets = MoveTemp(NewSockets);
	SpawnPoints = MoveTemp(NewSpawnPoints);
	ObjectiveSlots = MoveTemp(NewSlots);
	CheckConsistency(Errors, Warnings);

	const FVector Size = Bounds.GetSize();
	FFormatNamedArguments Args;
	Args.Add(TEXT("X"), FMath::RoundToInt(Size.X / Cell));
	Args.Add(TEXT("Y"), FMath::RoundToInt(Size.Y / Cell));
	Args.Add(TEXT("Floors"), FMath::RoundToInt(Size.Z / Floor));
	Args.Add(TEXT("Sockets"), Sockets.Num());
	Args.Add(TEXT("Vertical"), CountVerticalSockets());
	Args.Add(TEXT("Entry"), Sockets.Num() - CountConnectionSockets() - CountVerticalSockets());
	Args.Add(TEXT("Spawns"), SpawnPoints.Num());
	Args.Add(TEXT("Slots"), ObjectiveSlots.Num());
	const FText Summary = FText::Format(LOCTEXT("BakeDone", "Fiche cuite : {X} x {Y} cellules, {Floors} étage(s), {Sockets} ouverture(s) dont {Entry} Entry et {Vertical} au plafond ou au sol, {Spawns} emplacement(s) de créature, {Slots} d'objectif."), Args);
	LastBake = FString::Printf(TEXT("%s : %s"), *FDateTime::Now().ToString(TEXT("%Y-%m-%d %H:%M")), *Summary.ToString());
	MarkPackageDirty();
	Report(Summary);
#endif
}

#undef LOCTEXT_NAMESPACE
