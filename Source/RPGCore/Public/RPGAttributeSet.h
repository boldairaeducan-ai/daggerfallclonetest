#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "RPGAttributeSet.generated.h"

#define RPG_ATTRIBUTE_ACCESSORS(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_GETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_SETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_INITTER(PropertyName)

/**
 * Attributs du personnage (solo : pas de réplication).
 *
 * Les attributs primaires (1-100) évoluent lentement, à la montée de niveau.
 * Les jauges (Santé, Mana, Fatigue) ont un maximum dérivé des primaires :
 * calculez-le avec un GameplayEffect infini + un Modifier Magnitude Calculation.
 */
UCLASS()
class RPGCORE_API URPGAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	URPGAttributeSet();

	// --- Primaires ---
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Primary")
	FGameplayAttributeData Strength;
	RPG_ATTRIBUTE_ACCESSORS(URPGAttributeSet, Strength)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Primary")
	FGameplayAttributeData Agility;
	RPG_ATTRIBUTE_ACCESSORS(URPGAttributeSet, Agility)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Primary")
	FGameplayAttributeData Endurance;
	RPG_ATTRIBUTE_ACCESSORS(URPGAttributeSet, Endurance)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Primary")
	FGameplayAttributeData Intellect;
	RPG_ATTRIBUTE_ACCESSORS(URPGAttributeSet, Intellect)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Primary")
	FGameplayAttributeData Willpower;
	RPG_ATTRIBUTE_ACCESSORS(URPGAttributeSet, Willpower)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Primary")
	FGameplayAttributeData Charisma;
	RPG_ATTRIBUTE_ACCESSORS(URPGAttributeSet, Charisma)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Primary")
	FGameplayAttributeData Speed;
	RPG_ATTRIBUTE_ACCESSORS(URPGAttributeSet, Speed)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Primary")
	FGameplayAttributeData Luck;
	RPG_ATTRIBUTE_ACCESSORS(URPGAttributeSet, Luck)

	// --- Jauges ---
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Vitals")
	FGameplayAttributeData Health;
	RPG_ATTRIBUTE_ACCESSORS(URPGAttributeSet, Health)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Vitals")
	FGameplayAttributeData MaxHealth;
	RPG_ATTRIBUTE_ACCESSORS(URPGAttributeSet, MaxHealth)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Vitals")
	FGameplayAttributeData Mana;
	RPG_ATTRIBUTE_ACCESSORS(URPGAttributeSet, Mana)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Vitals")
	FGameplayAttributeData MaxMana;
	RPG_ATTRIBUTE_ACCESSORS(URPGAttributeSet, MaxMana)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Vitals")
	FGameplayAttributeData Fatigue;
	RPG_ATTRIBUTE_ACCESSORS(URPGAttributeSet, Fatigue)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Vitals")
	FGameplayAttributeData MaxFatigue;
	RPG_ATTRIBUTE_ACCESSORS(URPGAttributeSet, MaxFatigue)

	static const TArray<FGameplayAttribute>& GetPrimaryAttributes();

	/** Tous les attributs, dans un ordre stable (utilisé par la sauvegarde). */
	static const TArray<FGameplayAttribute>& GetAllAttributes();

	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

	static constexpr float MinPrimary = 1.f;
	static constexpr float MaxPrimary = 100.f;
};
