#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RPGSaveable.h"
#include "WorldMapTypes.h"
#include "TravelSubsystem.generated.h"

class UWorldMapSubsystem;

UENUM(BlueprintType)
enum class ETravelMode : uint8
{
	Foot,
	Horse,
	/** D'un port à un autre, uniquement par les routes maritimes. */
	Ship
};

UENUM(BlueprintType)
enum class ETravelLodging : uint8
{
	/** Gratuit, plus d'heures de marche par jour, plus de rencontres. */
	Camp,
	/** Payant, moins de rencontres. */
	Inns
};

USTRUCT(BlueprintType)
struct RPGWORLDMAP_API FTravelOptions
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Travel")
	ETravelMode Mode = ETravelMode::Foot;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Travel")
	ETravelLodging Lodging = ETravelLodging::Camp;

	/** Plus lent, mais moitié moins de rencontres. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Travel")
	bool bCautious = false;
};

/** Le voyage tel qu'il est proposé au joueur avant de partir. */
USTRUCT(BlueprintType)
struct RPGWORLDMAP_API FTravelPlan
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Travel")
	bool bValid = false;

	UPROPERTY(BlueprintReadOnly, Category = "Travel")
	FName Destination;

	UPROPERTY(BlueprintReadOnly, Category = "Travel")
	FTravelOptions Options;

	/** Chemin sur la carte (km), départ et arrivée compris. */
	UPROPERTY(BlueprintReadOnly, Category = "Travel")
	TArray<FVector2D> Waypoints;

	/** Heures de déplacement pour chaque segment de Waypoints. */
	UPROPERTY(BlueprintReadOnly, Category = "Travel")
	TArray<float> SegmentHours;

	UPROPERTY(BlueprintReadOnly, Category = "Travel")
	float DistanceKm = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Travel")
	float MovingHours = 0.f;

	/** Durée totale, nuits comprises. */
	UPROPERTY(BlueprintReadOnly, Category = "Travel")
	float TotalHours = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Travel")
	int32 Nights = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Travel")
	int32 EstimatedGoldCost = 0;

	/** Probabilité d'au moins une rencontre, pour l'affichage. */
	UPROPERTY(BlueprintReadOnly, Category = "Travel")
	float EncounterRisk = 0.f;

	/** La destination n'est connue que par rumeur : on arrive dans les environs, à fouiller. */
	UPROPERTY(BlueprintReadOnly, Category = "Travel")
	bool bSearchArea = false;
};

UENUM(BlueprintType)
enum class ETravelOutcome : uint8
{
	Arrived,
	/** Rencontre en chemin : le joueur est déposé sur un lieu de rencontre généré. */
	Encounter,
	Failed
};

USTRUCT(BlueprintType)
struct RPGWORLDMAP_API FTravelResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Travel")
	ETravelOutcome Outcome = ETravelOutcome::Failed;

	UPROPERTY(BlueprintReadOnly, Category = "Travel")
	FName Destination;

	UPROPERTY(BlueprintReadOnly, Category = "Travel")
	FVector2D StopPosition = FVector2D::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Travel")
	float HoursElapsed = 0.f;

	/** Or réellement dépensé (auberges, traversée) : à débiter par le jeu. */
	UPROPERTY(BlueprintReadOnly, Category = "Travel")
	int32 GoldSpent = 0;

	/** Seed du lieu de rencontre. */
	UPROPERTY(BlueprintReadOnly, Category = "Travel")
	int32 EncounterSeed = 0;

	/** Rencontre en mer : le lieu généré est une côte (naufrage, crique de contrebandiers). */
	UPROPERTY(BlueprintReadOnly, Category = "Travel")
	bool bAtSea = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTravelFinished, const FTravelResult&, Result);

/**
 * Voyage sur la carte. Le trajet n'est pas joué : il est simulé.
 *   PlanTravel    -> durée, coût, risque, à montrer au joueur ;
 *   ExecuteTravel -> avance l'horloge, tire les rencontres par tranches de 6 h ;
 *   en cas de rencontre, ULocationSubsystem génère le lieu de l'arrêt, puis ResumeTravel.
 *
 * Chemin : plus court chemin (Dijkstra) sur les routes connues, avec des raccourcis
 * hors route plus lents selon le biome.
 */
UCLASS(Config = Game)
class RPGWORLDMAP_API UTravelSubsystem : public UGameInstanceSubsystem, public IRPGSaveable
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	UFUNCTION(BlueprintCallable, Category = "Travel")
	FTravelPlan PlanTravel(FName Destination, const FTravelOptions& Options) const;

	UFUNCTION(BlueprintCallable, Category = "Travel")
	FTravelResult ExecuteTravel(const FTravelPlan& Plan);

	UFUNCTION(BlueprintPure, Category = "Travel")
	bool HasInterruptedTravel() const { return !PendingDestination.IsNone(); }

	UFUNCTION(BlueprintPure, Category = "Travel")
	FName GetPendingDestination() const { return PendingDestination; }

	/** Après une rencontre : replanifie depuis le point d'arrêt et repart. */
	UFUNCTION(BlueprintCallable, Category = "Travel")
	FTravelResult ResumeTravel();

	UFUNCTION(BlueprintCallable, Category = "Travel")
	void CancelInterruptedTravel() { PendingDestination = NAME_None; }

	/** Durée à pied entre deux lieux, routes inconnues comprises (échéances de quêtes). */
	UFUNCTION(BlueprintPure, Category = "Travel")
	float EstimateTravelHours(FName From, FName To) const;

	UPROPERTY(BlueprintAssignable, Category = "Travel")
	FOnTravelFinished OnTravelFinished;

	// --- Réglages (DefaultGame.ini) ----------------------------------------

	UPROPERTY(Config, EditAnywhere, Category = "Travel|Speed")
	float FootKmPerHour = 4.5f;

	UPROPERTY(Config, EditAnywhere, Category = "Travel|Speed")
	float HorseKmPerHour = 9.f;

	UPROPERTY(Config, EditAnywhere, Category = "Travel|Speed")
	float ShipKmPerHour = 11.f;

	UPROPERTY(Config, EditAnywhere, Category = "Travel|Speed")
	float TrailSpeedFactor = 0.85f;

	UPROPERTY(Config, EditAnywhere, Category = "Travel|Speed")
	float OffRoadSpeedFactor = 0.6f;

	UPROPERTY(Config, EditAnywhere, Category = "Travel|Speed")
	float CautiousSpeedFactor = 0.75f;

	UPROPERTY(Config, EditAnywhere, Category = "Travel|Days")
	float HoursPerDayCamping = 12.f;

	UPROPERTY(Config, EditAnywhere, Category = "Travel|Days")
	float HoursPerDayInns = 10.f;

	UPROPERTY(Config, EditAnywhere, Category = "Travel|Cost")
	int32 InnCostPerNight = 8;

	UPROPERTY(Config, EditAnywhere, Category = "Travel|Cost")
	float ShipCostPerKm = 0.4f;

	UPROPERTY(Config, EditAnywhere, Category = "Travel|Encounters")
	float InnEncounterFactor = 0.6f;

	UPROPERTY(Config, EditAnywhere, Category = "Travel|Encounters")
	float CautiousEncounterFactor = 0.5f;

	UPROPERTY(Config, EditAnywhere, Category = "Travel|Encounters")
	float HorseEncounterFactor = 0.8f;

	UPROPERTY(Config, EditAnywhere, Category = "Travel|Encounters")
	float SeaEncounterChancePer6h = 0.05f;

	// IRPGSaveable
	virtual FName GetSaveKey() const override { return TEXT("Travel"); }

private:
	/**
	 * bAllRoutes : ignorer le brouillard (estimation pour les quêtes).
	 * Renvoie un plan invalide si aucun chemin n'existe (ex. bateau hors d'un port).
	 */
	FTravelPlan PlanFrom(FVector2D StartPosition, FName StartLocation, FName Destination, const FTravelOptions& Options, bool bAllRoutes) const;

	float GetSpeedKmPerHour(const FTravelOptions& Options) const;
	float GetBiomeSpeedFactor(EBiome Biome) const;
	float GetHoursPerDay(const FTravelOptions& Options) const;
	float GetEncounterChance(const FTravelOptions& Options, FVector2D Position, float MovingHours) const;
	float ToTotalHours(float MovingHours, const FTravelOptions& Options, int32& OutNights) const;
	FVector2D GetPositionAt(const FTravelPlan& Plan, float MovingHours) const;
	int32 ComputeGold(const FTravelPlan& Plan, float MovingHours, int32 Nights) const;

	UWorldMapSubsystem* GetWorldMap() const;

	/** Destination d'un voyage interrompu par une rencontre. */
	UPROPERTY(SaveGame)
	FName PendingDestination;

	UPROPERTY(SaveGame)
	FTravelOptions PendingOptions;
};
