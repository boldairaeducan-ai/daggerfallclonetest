#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "WorldMapTypes.h"
#include "LocationGenerator.generated.h"

/**
 * Construit le contenu d'un lieu dans le niveau générique (L_Location) à l'arrivée du joueur.
 *
 * Règles :
 *   - tout l'aléa vient de MakeStream() (dérivé de Context.Seed) : même lieu = même résultat ;
 *   - les objets que le joueur peut modifier (coffres, portes, PNJ) passent par
 *     SpawnGenerated(..., bPersistent = true) : ils reçoivent un identifiant stable,
 *     et UPersistentIdComponent réapplique les modifications enregistrées.
 *
 * Les générateurs sont configurés dans un ULocationGeneratorSet (un par type de lieu)
 * et dupliqués à chaque construction : ils peuvent garder un état pendant Generate().
 */
UCLASS(Abstract, Blueprintable, EditInlineNew, DefaultToInstanced)
class RPGWORLDMAP_API ULocationGenerator : public UObject
{
	GENERATED_BODY()

public:
	/** Appelé par ULocationSubsystem. */
	void Build(UWorld* InWorld, const FLocationContext& InContext, FLocationBuildResult& OutResult);

	virtual UWorld* GetWorld() const override;

protected:
	/** À surcharger (C++ ou Blueprint). Renseigner PlayerStart et PlayableBounds. */
	UFUNCTION(BlueprintNativeEvent, Category = "Location")
	void Generate(const FLocationContext& InContext, FLocationBuildResult& Result);

	/** Sol, ciel, éclairage, PCG... Appelé par les sous-classes avant de placer le contenu. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Location")
	void BuildGround(const FLocationContext& InContext, const FBox& Bounds);

	/** Générateur d'aléa du lieu. Un Salt différent par usage (bâtiments, végétation...). */
	UFUNCTION(BlueprintPure, Category = "Location")
	FRandomStream MakeStream(int32 Salt) const;

	/**
	 * Fait apparaître un acteur généré.
	 * bPersistent : l'acteur reçoit un GUID stable en tag (lu par UPersistentIdComponent).
	 * L'ordre des appels doit être déterministe pour que les identifiants le soient.
	 */
	UFUNCTION(BlueprintCallable, Category = "Location", meta = (DeterminesOutputType = "ActorClass"))
	AActor* SpawnGenerated(TSubclassOf<AActor> ActorClass, const FTransform& Transform, bool bPersistent = false);

	/** Projette un point au sol (trace vers le bas). Renvoie le point inchangé si rien n'est touché. */
	UFUNCTION(BlueprintCallable, Category = "Location")
	FVector ProjectToGround(const FVector& Location, float TraceHalfHeight = 10000.f) const;

	UFUNCTION(BlueprintPure, Category = "Location")
	const FLocationContext& GetContext() const { return Context; }

private:
	TWeakObjectPtr<UWorld> TargetWorld;
	FLocationContext Context;
	uint32 PersistentCounter = 0;
};

USTRUCT(BlueprintType)
struct RPGWORLDMAP_API FLocationGeneratorEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Location")
	ELocationType Type = ELocationType::Village;

	UPROPERTY(EditAnywhere, Instanced, Category = "Location")
	TObjectPtr<ULocationGenerator> Generator;
};

/** Le générateur à utiliser pour chaque type de lieu. */
UCLASS(BlueprintType)
class RPGWORLDMAP_API ULocationGeneratorSet : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Location", meta = (TitleProperty = "Type"))
	TArray<FLocationGeneratorEntry> Generators;

	/** Lieux de rencontre et fouilles des environs d'un lieu caché. */
	UPROPERTY(EditAnywhere, Instanced, Category = "Location")
	TObjectPtr<ULocationGenerator> EncounterGenerator;

	ULocationGenerator* FindGenerator(ELocationType Type) const;
};
