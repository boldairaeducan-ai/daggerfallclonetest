#include "GameTimeSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(GameTimeSubsystem)

int32 UGameTimeSubsystem::GetDayIndex() const
{
	return FMath::FloorToInt32(TotalMinutes / MinutesPerDay);
}

int32 UGameTimeSubsystem::GetHour() const
{
	return FMath::FloorToInt32(FMath::Fmod(TotalMinutes, MinutesPerDay) / 60.0);
}

int32 UGameTimeSubsystem::GetMinute() const
{
	return FMath::FloorToInt32(FMath::Fmod(TotalMinutes, 60.0));
}

int32 UGameTimeSubsystem::GetDayOfMonth() const
{
	return GetDayIndex() % DaysPerMonth + 1;
}

int32 UGameTimeSubsystem::GetMonth() const
{
	return (GetDayIndex() / DaysPerMonth) % MonthsPerYear + 1;
}

int32 UGameTimeSubsystem::GetYear() const
{
	return GetDayIndex() / (DaysPerMonth * MonthsPerYear) + 1;
}

bool UGameTimeSubsystem::IsNight() const
{
	const int32 Hour = GetHour();
	return Hour < 6 || Hour >= 20;
}

void UGameTimeSubsystem::AdvanceTime(float Hours)
{
	AdvanceMinutes(static_cast<double>(Hours) * 60.0);
}

void UGameTimeSubsystem::AdvanceMinutes(double DeltaMinutes)
{
	if (DeltaMinutes <= 0.0)
	{
		return;
	}

	const int64 OldHourIndex = FMath::FloorToInt64(TotalMinutes / 60.0);
	TotalMinutes += DeltaMinutes;
	const int64 NewHourIndex = FMath::FloorToInt64(TotalMinutes / 60.0);

	for (int64 HourIndex = OldHourIndex + 1; HourIndex <= NewHourIndex; ++HourIndex)
	{
		const int32 HourOfDay = static_cast<int32>(HourIndex % HoursPerDay);
		OnHourChanged.Broadcast(HourOfDay);
		if (HourOfDay == 0)
		{
			OnDayChanged.Broadcast(static_cast<int32>(HourIndex / HoursPerDay));
		}
	}
}

FText UGameTimeSubsystem::FormatDateTime(double AtTotalMinutes) const
{
	const int32 DayIndex = FMath::FloorToInt32(AtTotalMinutes / MinutesPerDay);
	const int32 Hour = FMath::FloorToInt32(FMath::Fmod(AtTotalMinutes, MinutesPerDay) / 60.0);
	const int32 Minute = FMath::FloorToInt32(FMath::Fmod(AtTotalMinutes, 60.0));

	FFormatNamedArguments Args;
	Args.Add(TEXT("Day"), DayIndex % DaysPerMonth + 1);
	Args.Add(TEXT("Month"), (DayIndex / DaysPerMonth) % MonthsPerYear + 1);
	Args.Add(TEXT("Year"), DayIndex / (DaysPerMonth * MonthsPerYear) + 1);
	Args.Add(TEXT("Time"), FText::FromString(FString::Printf(TEXT("%02d:%02d"), Hour, Minute)));
	return FText::Format(NSLOCTEXT("RPGWorld", "DateTimeFormat", "Jour {Day}, mois {Month}, an {Year} - {Time}"), Args);
}

void UGameTimeSubsystem::Tick(float DeltaTime)
{
	// Un FTickableGameObject ne tick pas quand le jeu est en pause (IsTickableWhenPaused = false).
	AdvanceMinutes(static_cast<double>(DeltaTime) * GameMinutesPerRealSecond);
}

TStatId UGameTimeSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UGameTimeSubsystem, STATGROUP_Tickables);
}

ETickableTickType UGameTimeSubsystem::GetTickableTickType() const
{
	// Le CDO ne doit jamais tick.
	return IsTemplate() ? ETickableTickType::Never : ETickableTickType::Conditional;
}
