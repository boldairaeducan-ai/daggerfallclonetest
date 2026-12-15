#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "CreatureDefinition.h"
#include "DungeonTheme.h"
#include "BestiarySubsystem.generated.h"

/** D'où vient la créature choisie : utile pour déboguer l'équilibrage d'un thème. */
UENUM(BlueprintType)
enum class ECreaturePickSource : uint8
{
	None,
	/** Famille tirée (principale ou secondaire), au bon niveau. */
	Theme,
	/** La famille tirée n'avait rien : une autre famille du thème, au bon niveau. */
	ThemeFallback,
	/** Remplissage générique, au bon niveau. */
	Filler,
	/** Rien au bon niveau : famille du thème au niveau le plus proche (la cohérence passe avant). */
	ThemeOffLevel
};

USTRUCT(BlueprintType)
struct RPGBESTIARY_API FCreaturePick
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Bestiary")
	TObjectPtr<UCreatureDefinition> Creature;

	UPROPERTY(BlueprintReadOnly, Category = "Bestiary")
	ECreaturePickSource Source = ECreaturePickSource::None;
};

/**
 * Le bestiaire : toutes les UCreatureDefinition, chargées au démarrage,
 * et le choix d'une créature cohérente avec un thème de donjon.
 *
 * Le choix est déterministe : même thème, même niveau, même stream = même créature
 * (les créatures sont triées par nom d'asset, l'ordre de chargement ne compte pas).
 */
UCLASS()
class RPGBESTIARY_API UBestiarySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/**
	 * Choisit une créature du rang demandé pour un groupe.
	 * Boss : si le thème n'a aucun boss utilisable, se rabat sur une élite (niveau + 2).
	 */
	FCreaturePick PickCreature(const UDungeonTheme* Theme, int32 TargetLevel, ECreatureRank Rank, FRandomStream& Stream) const;

	UFUNCTION(BlueprintPure, Category = "Bestiary")
	TArray<UCreatureDefinition*> GetCreaturesInCategory(FGameplayTag Category) const;

	const TArray<TObjectPtr<UCreatureDefinition>>& GetAllCreatures() const { return Creatures; }

private:
	FCreaturePick PickForRank(const UDungeonTheme& Theme, int32 TargetLevel, ECreatureRank Rank, bool bAllowOffLevel, FRandomStream& Stream) const;

	/** Tirage pondéré : poids de la créature × poids de sa famille × proximité de niveau. */
	UCreatureDefinition* PickWeighted(const TArray<FThemeCategory>& Categories, int32 TargetLevel, int32 Tolerance,
		ECreatureRank Rank, bool bIgnoreLevel, FRandomStream& Stream) const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UCreatureDefinition>> Creatures;
};
