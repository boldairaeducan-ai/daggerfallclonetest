#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "RPGSaveable.h"
#include "GameTimeSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGameHourChanged, int32, Hour);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGameDayChanged, int32, DayIndex);

/**
 * Horloge du jeu. Vit dans le GameInstance : elle continue d'un lieu à l'autre
 * (chaque lieu recharge le niveau) et avance pendant les voyages.
 *
 * Calendrier simple : 12 mois de 30 jours. Le temps ne s'écoule pas pendant la pause.
 * Repos, voyage et prison passent par AdvanceTime(), qui déclenche tous les
 * événements horaires intermédiaires (échéances de quêtes, boutiques, etc.).
 */
UCLASS(Config = Game)
class RPGWORLD_API UGameTimeSubsystem : public UGameInstanceSubsystem, public FTickableGameObject, public IRPGSaveable
{
	GENERATED_BODY()

public:
	static constexpr int32 HoursPerDay = 24;
	static constexpr int32 DaysPerMonth = 30;
	static constexpr int32 MonthsPerYear = 12;
	static constexpr double MinutesPerDay = 60.0 * HoursPerDay;

	/** Minutes de jeu par seconde réelle (0.2 = 12x le temps réel). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadWrite, Category = "Time")
	float GameMinutesPerRealSecond = 0.2f;

	UPROPERTY(BlueprintAssignable, Category = "Time")
	FOnGameHourChanged OnHourChanged;

	UPROPERTY(BlueprintAssignable, Category = "Time")
	FOnGameDayChanged OnDayChanged;

	UFUNCTION(BlueprintPure, Category = "Time")
	double GetTotalMinutes() const { return TotalMinutes; }

	UFUNCTION(BlueprintPure, Category = "Time")
	int32 GetDayIndex() const;

	UFUNCTION(BlueprintPure, Category = "Time")
	int32 GetHour() const;

	UFUNCTION(BlueprintPure, Category = "Time")
	int32 GetMinute() const;

	/** 1..30 */
	UFUNCTION(BlueprintPure, Category = "Time")
	int32 GetDayOfMonth() const;

	/** 1..12 */
	UFUNCTION(BlueprintPure, Category = "Time")
	int32 GetMonth() const;

	UFUNCTION(BlueprintPure, Category = "Time")
	int32 GetYear() const;

	UFUNCTION(BlueprintPure, Category = "Time")
	bool IsNight() const;

	/** Repos, voyage rapide, prison... Déclenche les événements de chaque heure écoulée. */
	UFUNCTION(BlueprintCallable, Category = "Time")
	void AdvanceTime(float Hours);

	UFUNCTION(BlueprintCallable, Category = "Time")
	void SetClockRunning(bool bRunning) { bClockRunning = bRunning; }

	UFUNCTION(BlueprintPure, Category = "Time")
	FText FormatDateTime(double AtTotalMinutes) const;

	// FTickableGameObject
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual ETickableTickType GetTickableTickType() const override;
	virtual bool IsTickable() const override { return bClockRunning; }
	virtual UWorld* GetTickableGameObjectWorld() const override { return GetWorld(); }

	// IRPGSaveable
	virtual FName GetSaveKey() const override { return TEXT("GameTime"); }

private:
	void AdvanceMinutes(double DeltaMinutes);

	/** Commence au jour 0 à 8h00. */
	UPROPERTY(SaveGame)
	double TotalMinutes = 8.0 * 60.0;

	bool bClockRunning = true;
};
