#include "RPGAttributeSet.h"

#include "GameplayEffectExtension.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(RPGAttributeSet)

URPGAttributeSet::URPGAttributeSet()
{
	InitStrength(50.f);
	InitAgility(50.f);
	InitEndurance(50.f);
	InitIntellect(50.f);
	InitWillpower(50.f);
	InitCharisma(50.f);
	InitSpeed(50.f);
	InitLuck(50.f);

	InitMaxHealth(100.f);
	InitHealth(100.f);
	InitMaxMana(50.f);
	InitMana(50.f);
	InitMaxFatigue(100.f);
	InitFatigue(100.f);
}

const TArray<FGameplayAttribute>& URPGAttributeSet::GetPrimaryAttributes()
{
	static const TArray<FGameplayAttribute> Attributes =
	{
		GetStrengthAttribute(), GetAgilityAttribute(), GetEnduranceAttribute(), GetIntellectAttribute(),
		GetWillpowerAttribute(), GetCharismaAttribute(), GetSpeedAttribute(), GetLuckAttribute()
	};
	return Attributes;
}

const TArray<FGameplayAttribute>& URPGAttributeSet::GetAllAttributes()
{
	static const TArray<FGameplayAttribute> Attributes = []()
	{
		TArray<FGameplayAttribute> Result = GetPrimaryAttributes();
		Result.Append({
			GetMaxHealthAttribute(), GetHealthAttribute(),
			GetMaxManaAttribute(), GetManaAttribute(),
			GetMaxFatigueAttribute(), GetFatigueAttribute() });
		return Result;
	}();
	return Attributes;
}

void URPGAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	if (GetPrimaryAttributes().Contains(Attribute))
	{
		NewValue = FMath::Clamp(NewValue, MinPrimary, MaxPrimary);
	}
	else if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxHealth());
	}
	else if (Attribute == GetManaAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxMana());
	}
	else if (Attribute == GetFatigueAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxFatigue());
	}
}

void URPGAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	// Les effets instantanés modifient la valeur de base : on la borne ici.
	if (Data.EvaluatedData.Attribute == GetHealthAttribute())
	{
		SetHealth(FMath::Clamp(GetHealth(), 0.f, GetMaxHealth()));
		// TODO : si Health == 0, envoyer un GameplayEvent "Event.Death" au propriétaire.
	}
	else if (Data.EvaluatedData.Attribute == GetManaAttribute())
	{
		SetMana(FMath::Clamp(GetMana(), 0.f, GetMaxMana()));
	}
	else if (Data.EvaluatedData.Attribute == GetFatigueAttribute())
	{
		SetFatigue(FMath::Clamp(GetFatigue(), 0.f, GetMaxFatigue()));
	}
}
