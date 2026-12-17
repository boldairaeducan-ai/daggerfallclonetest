#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "RoomModule.generated.h"

/** Types d'ouverture réservés (Docs/Design/Donjons.md, § 2.3). */
namespace DungeonSockets
{
	/** Emplacement possible de l'entrée, sur un mur de couloir. Jamais utilisé pour relier deux pièces. */
	inline FName Entry()
	{
		static const FName Name(TEXT("Entry"));
		return Name;
	}
}

/** Grille des pièces (Docs/Design/Donjons.md, § 2.3). */
namespace DungeonGrid
{
	/** Côté d'une cellule au sol. */
	constexpr double CellSize = 400.0;
	/** Hauteur d'un étage. */
	constexpr double FloorHeight = 400.0;
	/** Écart toléré (et corrigé) entre un repère et la grille. Au-delà : erreur. */
	constexpr double SnapTolerance = 20.0;
	/** Chute maximale par une liaison verticale : un étage. */
	constexpr double MaxFallHeight = FloorHeight + SnapTolerance;
}

/**
 * Où donne une ouverture. Side : dans un mur. Up / Down : trappe ou puits au plafond / au sol,
 * au centre d'une cellule. Types verticaux conseillés : Hatch (trappe de 2 m), Shaft (puits de 4 m).
 * Le générateur relie une ouverture Down à une ouverture Up de même type de la pièce du dessous
 * (Docs/Design/RoomShapes.md, § 4) : on descend en tombant, on monte en escaladant ou avec une corde.
 * Une ouverture Up ne sert que si elle est à un étage au plus du sol de sa pièce (chute d'un étage).
 */
UENUM(BlueprintType)
enum class EDungeonSocketDirection : uint8
{
	Side,
	Up,
	Down
};

/** Ce qu'on pose sur un emplacement d'objectif. */
UENUM(BlueprintType)
enum class EDungeonObjectiveTarget : uint8
{
	/** Objet à retrouver. */
	Item,
	/** Ennemi à éliminer. */
	Enemy,
	/** Captif à libérer. */
	Captive
};

/** Ouverture d'un module, par laquelle il se connecte à un autre. */
USTRUCT(BlueprintType)
struct RPGDUNGEONGEN_API FDoorSocket
{
	GENERATED_BODY()

	/** Centre de l'ouverture, au sol, en espace local du module (au milieu d'un côté de cellule de 4 m). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Socket")
	FVector Location = FVector::ZeroVector;

	/** Mur, plafond ou sol. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Socket")
	EDungeonSocketDirection Direction = EDungeonSocketDirection::Side;

	/** Direction vers l'extérieur du module, en quarts de tour (0 = +X, 1 = +Y, 2 = -X, 3 = -Y). Ignoré pour Up / Down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Socket", meta = (ClampMin = 0, ClampMax = 3))
	int32 QuarterTurns = 0;

	/** Seuls deux sockets du même type se connectent : Door (2 m), Wide (4 m). Entry : emplacement d'entrée. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Socket")
	FName Type = TEXT("Door");

	/**
	 * Ouvertures reliées à pied à l'intérieur du module. Deux ouvertures de groupes différents
	 * sont séparées (gouffre, grille...) : le générateur ne fait pas passer le chemin de l'une à l'autre.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Socket", meta = (ClampMin = 0))
	int32 ConnectivityGroup = 0;

	float GetYaw() const { return QuarterTurns * 90.f; }
	bool IsEntry() const { return Type == DungeonSockets::Entry(); }
	bool IsVertical() const { return Direction != EDungeonSocketDirection::Side; }
	/** Ouverture qui relie deux pièces par un mur (ni Entry, ni verticale). */
	bool IsSideConnection() const { return !IsEntry() && !IsVertical(); }
	/**
	 * Ouverture verticale utilisable par le générateur : une trappe au sol, ou une trappe au plafond
	 * à un étage au plus du sol de la pièce (on ne tombe jamais de plus d'un étage).
	 */
	bool IsUsableVertical() const
	{
		return !IsEntry() && (Direction == EDungeonSocketDirection::Down
			|| (Direction == EDungeonSocketDirection::Up && Location.Z <= DungeonGrid::MaxFallHeight));
	}
};

/** Emplacement de la cible de quête dans une salle d'objectif. */
USTRUCT(BlueprintType)
struct RPGDUNGEONGEN_API FDungeonObjectiveSlot
{
	GENERATED_BODY()

	/** En espace local du module, au sol. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	FTransform Transform;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	EDungeonObjectiveTarget Target = EDungeonObjectiveTarget::Item;
};

/**
 * Module de donjon fait à la main : un niveau (Level Instance, LI_) + cette fiche (DM_).
 * Rangement et nommage : Docs/Design/Donjons.md, § 2.5.
 *
 * Bonnes pratiques :
 * - Grille de 4 m : dimensions multiples de 4 m, pivot au sol au coin de la cellule (0, 0).
 * - Bounds englobe toute la géométrie, ouvertures comprises, sans déborder.
 * - Les sockets sont sur la face de Bounds, orientés vers l'extérieur.
 * - Les couloirs ont des sockets Entry sur leurs murs latéraux : l'entrée peut y être posée.
 * - Un tag Room.Kind.* par module ; Room.Function.* pour les pièces à rôle (objectif, trésor...).
 */
UCLASS(BlueprintType)
class RPGDUNGEONGEN_API URoomModule : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static FPrimaryAssetType GetAssetType() { return FPrimaryAssetType(TEXT("RoomModule")); }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Module")
	TSoftObjectPtr<UWorld> Level;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Module")
	FBox Bounds = FBox(FVector(-500.f), FVector(500.f));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Module")
	TArray<FDoorSocket> Sockets;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Module", meta = (Categories = "Room"))
	FGameplayTagContainer Tags;

	/**
	 * Points d'apparition des créatures, en espace local du module, au sol.
	 * Vide : autour du centre de Bounds. Au-delà du nombre de points, les créatures se regroupent.
	 * Dans une pièce d'entrée : le premier point est l'arrivée du joueur.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Module")
	TArray<FTransform> SpawnPoints;

	/** Emplacements de cible de quête (salles d'objectif). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Module")
	TArray<FDungeonObjectiveSlot> ObjectiveSlots;

	/** Probabilité relative d'être choisi parmi les candidats. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Module", meta = (ClampMin = 0.01))
	float Weight = 1.f;

	/**
	 * Relit les repères du niveau (ADungeonSocketMarker, ADungeonSpawnMarker, ADungeonObjectiveMarker,
	 * ADungeonBoundsVolume), les aligne sur la grille de 4 m, vérifie, puis remplit Bounds, Sockets,
	 * SpawnPoints et ObjectiveSlots. Rien n'est modifié en cas d'erreur.
	 */
	UFUNCTION(CallInEditor, Category = "Module", meta = (DisplayName = "Cuire la fiche"))
	void BakeFromLevel();

	/** Date et résumé de la dernière cuisson. */
	UPROPERTY(VisibleAnywhere, Category = "Module")
	FString LastBake;

	/** Contrôles de cohérence de la fiche, sans charger le niveau (tags, ouvertures, emplacements). */
	void CheckConsistency(TArray<FText>& OutErrors, TArray<FText>& OutWarnings) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	/** Ouvertures qui relient des pièces par un mur (ni Entry, ni verticales) dans ce groupe. INDEX_NONE : tous groupes. */
	int32 CountConnectionSockets(int32 Group = INDEX_NONE) const
	{
		int32 Count = 0;
		for (const FDoorSocket& Socket : Sockets)
		{
			Count += (Socket.IsSideConnection() && (Group == INDEX_NONE || Socket.ConnectivityGroup == Group)) ? 1 : 0;
		}
		return Count;
	}

	int32 CountVerticalSockets() const
	{
		int32 Count = 0;
		for (const FDoorSocket& Socket : Sockets)
		{
			Count += Socket.IsVertical() ? 1 : 0;
		}
		return Count;
	}

	/** Ouvertures verticales utilisables (IsUsableVertical) dans cette direction et ce groupe. INDEX_NONE : tous groupes. */
	int32 CountUsableVerticalSockets(EDungeonSocketDirection Direction, int32 Group = INDEX_NONE) const
	{
		int32 Count = 0;
		for (const FDoorSocket& Socket : Sockets)
		{
			Count += (Socket.Direction == Direction && Socket.IsUsableVertical() && (Group == INDEX_NONE || Socket.ConnectivityGroup == Group)) ? 1 : 0;
		}
		return Count;
	}

	bool HasEntrySocket() const
	{
		return Sockets.ContainsByPredicate([](const FDoorSocket& S) { return S.IsEntry() && !S.IsVertical(); });
	}

	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId(GetAssetType(), GetFName());
	}
};
