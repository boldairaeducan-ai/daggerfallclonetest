#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "DungeonKit.generated.h"

class URoomModule;

/**
 * Pièces d'un type de donjon (crypte, grotte, fort...) et réglages de forme.
 * Docs/Design/Donjons.md, § 2.6. Rangement : /Game/Dungeons/<Kit>/DK_<Kit>.
 *
 * Le générateur de lieux (UDungeonSiteGenerator) choisit le kit dont Style figure dans
 * les styles autorisés du thème du donjon (UDungeonTheme::AllowedRoomStyles).
 */
UCLASS(BlueprintType)
class RPGDUNGEONGEN_API UDungeonKit : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static FPrimaryAssetType GetAssetType() { return FPrimaryAssetType(TEXT("DungeonKit")); }

	/** Style du kit (Room.Style.Crypt...). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kit", meta = (Categories = "Room.Style"))
	FGameplayTag Style;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kit")
	TArray<TObjectPtr<URoomModule>> Modules;

	/** Kits dont les pièces s'ajoutent à celles-ci (ex. DK_Shared : couloirs et entrée génériques). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kit")
	TArray<TObjectPtr<UDungeonKit>> IncludedKits;

	// --- Forme du donjon -------------------------------------------------------

	/** Part de couloirs entre deux salles (deux salles ne se touchent jamais : un couloir au moins). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kit|Shape", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float CorridorRatio = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kit|Shape", meta = (ClampMin = 1))
	int32 MaxBranchLength = 3;

	/** Chance qu'un couloir du chemin principal soit un escalier (le donjon descend d'un étage). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kit|Shape", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float StairsChance = 0.f;

	/** Distance minimale entrée -> objectif, en part de la longueur du chemin principal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kit|Shape", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float MinEntranceDistance = 0.6f;

	/** Pièces sans créature autour de l'entrée (0 : seulement le couloir d'entrée). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kit|Shape", meta = (ClampMin = 0))
	int32 SafeRadius = 1;

	// --- Acteurs posés sur les ouvertures ----------------------------------------

	/** Mur posé sur chaque ouverture Door/Wide inutilisée. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kit|Actors")
	TSubclassOf<AActor> SocketCapClass;

	/** Mur posé sur chaque ouverture Entry inutilisée (doit ressembler à un mur plein). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kit|Actors")
	TSubclassOf<AActor> EntryCapClass;

	/**
	 * Dalle posée sur chaque ouverture de plafond ou de sol inutilisée, au centre de la cellule,
	 * à la hauteur du plancher ou du plafond. Faite comme une dalle horizontale de 4 x 4 m.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kit|Actors")
	TSubclassOf<AActor> VerticalCapClass;

	/**
	 * Porte posée sur chaque passage verrouillé. Reçoit le tag "Lock_<id>".
	 * Elle ne doit pas découper le NavMesh (bCanEverAffectNavigation = false) : la
	 * vérification du chemin (V4) cherche un chemin portes ouvertes.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kit|Actors")
	TSubclassOf<AActor> LockedDoorClass;

	/** Remplit Modules avec toutes les fiches (DM_) du dossier du kit et de ses sous-dossiers. */
	UFUNCTION(CallInEditor, Category = "Kit", meta = (DisplayName = "Collecter le dossier"))
	void CollectModulesFromFolder();

	/** Pièces du kit et des kits inclus, sans doublon. */
	void GatherModules(TArray<URoomModule*>& OutModules) const;

	/** Premier acteur défini dans ce kit ou ses kits inclus. */
	TSubclassOf<AActor> GetSocketCapClass() const;
	TSubclassOf<AActor> GetEntryCapClass() const;
	TSubclassOf<AActor> GetLockedDoorClass() const;
	TSubclassOf<AActor> GetVerticalCapClass() const;

#if WITH_EDITOR
	/** Kit minimal (§ 2.6) : couloir, jonction, salle, objectif, entrée, couloir avec ouverture Entry. */
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId(GetAssetType(), GetFName());
	}

private:
	void GatherModulesRecursive(TArray<URoomModule*>& OutModules, TSet<const UDungeonKit*>& Visited) const;
};
