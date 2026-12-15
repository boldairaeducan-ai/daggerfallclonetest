#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "RoomModule.generated.h"

/** Ouverture d'un module, par laquelle il se connecte à un autre. */
USTRUCT(BlueprintType)
struct RPGDUNGEONGEN_API FDoorSocket
{
	GENERATED_BODY()

	/** Centre de l'ouverture, au sol, en espace local du module. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Socket")
	FVector Location = FVector::ZeroVector;

	/** Direction vers l'extérieur du module, en quarts de tour (0 = +X, 1 = +Y, 2 = -X, 3 = -Y). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Socket", meta = (ClampMin = 0, ClampMax = 3))
	int32 QuarterTurns = 0;

	/** Seuls deux sockets du même type se connectent (ex. "Door", "LargeDoor"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Socket")
	FName Type = TEXT("Door");

	float GetYaw() const { return QuarterTurns * 90.f; }
};

/**
 * Module de donjon fait à la main : un niveau (Level Instance) + ses ouvertures.
 *
 * Bonnes pratiques :
 * - Bounds doit englober toute la géométrie, ouvertures comprises, sans déborder.
 * - Les sockets sont sur la face de Bounds, orientés vers l'extérieur.
 * - Les rotations sont en quarts de tour : les Bounds restent alignés aux axes.
 * - Les tags Room.Style.* (Crypt, Cave, Fort...) permettent aux thèmes de choisir leurs salles.
 * - Pour la verticalité, utilisez des modules "Room.Vertical" dont les sockets sont à des hauteurs différentes.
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
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Module")
	TArray<FTransform> SpawnPoints;

	/** Probabilité relative d'être choisi parmi les candidats. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Module", meta = (ClampMin = 0.01))
	float Weight = 1.f;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId(GetAssetType(), GetFName());
	}
};
