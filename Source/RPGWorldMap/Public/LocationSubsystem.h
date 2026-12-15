#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RPGSaveable.h"
#include "TravelSubsystem.h"
#include "WorldMapTypes.h"
#include "LocationSubsystem.generated.h"

class ULocationGenerator;
class ULocationGeneratorSet;
struct FMapLocationDef;

/** Natif : permet à d'autres modules (quêtes) d'enrichir le contexte avant la génération. */
DECLARE_MULTICAST_DELEGATE_OneParam(FOnBuildLocationContext, FLocationContext& /*Context*/);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLocationBuilt, const FLocationContext&, Context);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnLeaveLocationRequested);

/**
 * Le lieu où se trouve le joueur.
 *
 * Cycle :
 *   1. EnterLocation(Id) ou EnterEncounter(Result) : prépare le contexte, ouvre le niveau
 *      générique (L_Location) ou le niveau fait main du lieu ;
 *   2. au StartPlay, AWayfarerGameMode appelle BuildPendingLocation : le générateur
 *      construit le lieu, puis le joueur est placé ;
 *   3. en sortant de la zone (ALocationBoundary), OnLeaveRequested : l'UI ouvre la carte,
 *      UTravelSubsystem fait le trajet, puis retour en 1.
 */
UCLASS(Config = Game)
class RPGWORLDMAP_API ULocationSubsystem : public UGameInstanceSubsystem, public IRPGSaveable
{
	GENERATED_BODY()

public:
	/** Niveau vide (ciel, lumière, post-process) dans lequel les lieux sont générés. */
	UPROPERTY(Config)
	TSoftObjectPtr<UWorld> LocationLevel;

	UPROPERTY(Config)
	TSoftObjectPtr<ULocationGeneratorSet> GeneratorSet;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/**
	 * Aller dans un lieu de la carte. S'il n'est connu que par rumeur, le joueur arrive
	 * dans les environs et doit trouver l'entrée.
	 * bOpenLevel = false : le lieu sera construit dans le niveau courant (lancement direct en PIE).
	 */
	UFUNCTION(BlueprintCallable, Category = "Location")
	bool EnterLocation(FName LocationId, bool bOpenLevel = true);

	/** Après un voyage interrompu : lieu de rencontre temporaire au point d'arrêt. */
	UFUNCTION(BlueprintCallable, Category = "Location")
	bool EnterEncounter(const FTravelResult& TravelResult, bool bOpenLevel = true);

	/**
	 * Raccourci pour l'UI de la carte : fait le voyage (UTravelSubsystem), puis entre dans
	 * la destination, ou dans le lieu de rencontre si le voyage est interrompu.
	 * L'or dépensé (Result.GoldSpent) reste à débiter par le jeu.
	 */
	UFUNCTION(BlueprintCallable, Category = "Location")
	FTravelResult TravelTo(const FTravelPlan& Plan);

	/** Après une rencontre : reprendre la route vers la destination prévue. */
	UFUNCTION(BlueprintCallable, Category = "Location")
	FTravelResult ResumeTravel();

	/** Construit le lieu en attente. Renvoie vrai et le point d'arrivée si le joueur doit y être placé. */
	bool BuildPendingLocation(UWorld* World, FTransform& OutPlayerStart);

	UFUNCTION(BlueprintPure, Category = "Location")
	bool HasPendingBuild() const { return bPendingBuild; }

	UFUNCTION(BlueprintPure, Category = "Location")
	bool IsInLocation() const { return bHasLocation; }

	UFUNCTION(BlueprintPure, Category = "Location")
	const FLocationContext& GetCurrentContext() const { return CurrentContext; }

	/** Appelé par ALocationBoundary. */
	void RequestLeave();

	FOnBuildLocationContext OnBuildContext;

	UPROPERTY(BlueprintAssignable, Category = "Location")
	FOnLocationBuilt OnLocationBuilt;

	/** Le joueur sort de la zone : ouvrir la carte. */
	UPROPERTY(BlueprintAssignable, Category = "Location")
	FOnLeaveLocationRequested OnLeaveRequested;

	// IRPGSaveable
	virtual FName GetSaveKey() const override { return TEXT("Location"); }
	virtual void OnPostLoad() override;

private:
	FTravelResult EnterAfterTravel(const FTravelResult& Result);
	void BeginLocation(FLocationContext&& Context, const TSoftObjectPtr<UWorld>& Level, bool bOpenLevel);
	ULocationGenerator* ResolveGenerator(const FLocationContext& Context, const FMapLocationDef* Def);

	UPROPERTY(SaveGame)
	FLocationContext CurrentContext;

	UPROPERTY(SaveGame)
	bool bHasLocation = false;

	bool bPendingBuild = false;

	UPROPERTY(Transient)
	TObjectPtr<ULocationGeneratorSet> LoadedGeneratorSet;
};
