#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "WorldMapTypes.h"
#include "QuestTypes.generated.h"

UENUM(BlueprintType)
enum class EQuestState : uint8
{
	Active,
	Completed,
	Failed,
	Abandoned
};

UENUM(BlueprintType)
enum class EQuestSlotKind : uint8
{
	/** Un PNJ généré (nom). */
	Person,
	/** Un lieu du monde (donjon, ville...). */
	Location,
	/** Un objet, tiré d'une liste de noms. */
	Item
};

USTRUCT(BlueprintType)
struct RPGQUESTS_API FQuestSlotDefinition
{
	GENERATED_BODY()

	/** Nom utilisé dans les textes : {Victim}, {Place}... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FName SlotName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	EQuestSlotKind Kind = EQuestSlotKind::Person;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest", meta = (EditCondition = "Kind == EQuestSlotKind::Location"))
	ELocationType LocationType = ELocationType::Dungeon;

	/** Distance maximale depuis le lieu du commanditaire, en km sur la carte. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest", meta = (EditCondition = "Kind == EQuestSlotKind::Location"))
	float MaxDistanceKm = 120.f;

	/** Viser aussi des lieux que le joueur ne connaît pas encore : la quête les lui fait découvrir. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest", meta = (EditCondition = "Kind == EQuestSlotKind::Location"))
	bool bAllowUnknownLocations = true;

	/** Seulement des lieux de la région du commanditaire (MaxDistanceKm est alors ignorée). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest", meta = (EditCondition = "Kind == EQuestSlotKind::Location"))
	bool bSameRegionOnly = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest", meta = (EditCondition = "Kind == EQuestSlotKind::Item"))
	TArray<FText> ItemNames;
};

/**
 * Modèle de quête à emplacements. Exemple "Sauvetage" :
 *   Slots   : Victim (Person), Place (Location, Dungeon, <= 120 km)
 *   Titre   : "Sauver {Victim}"
 *   Texte   : "{Giver} vous demande de ramener {Victim}, retenu(e) à {Place}, avant le {Deadline}."
 *   Objectif donjon : Room.Prison
 */
UCLASS(BlueprintType)
class RPGQUESTS_API UQuestTemplate : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static FPrimaryAssetType GetAssetType() { return FPrimaryAssetType(TEXT("QuestTemplate")); }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest", meta = (Categories = "Quest"))
	FGameplayTag QuestType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FText TitleFormat;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest", meta = (MultiLine = true))
	FText DescriptionFormat;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	TArray<FQuestSlotDefinition> Slots;

	/** Factions qui peuvent proposer cette quête. Vide = toutes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest|Giver", meta = (Categories = "Faction"))
	FGameplayTagContainer AllowedGiverFactions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest|Giver")
	int32 MinGiverReputation = 0;

	/** Délai = BaseDeadlineDays + temps de trajet aller * TravelTimeMultiplier. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest|Deadline")
	float BaseDeadlineDays = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest|Deadline")
	float TravelTimeMultiplier = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest|Rewards")
	int32 GoldReward = 100;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest|Rewards")
	int32 ReputationReward = 5;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest|Rewards")
	int32 ReputationPenalty = 3;

	/** Objet offert en plus de l'or, tiré à l'offre (vide : pas d'objet). Utilisable dans les textes : {Reward}. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest|Rewards")
	TArray<FText> RewardItems;

	/**
	 * À l'acceptation, les lieux visés apparaissent sur la carte : position exacte (Known)
	 * ou simple rumeur (Rumored : il faudra fouiller les environs pour trouver l'entrée).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest|Map")
	bool bRevealTargetExactly = true;

	/** Transmis au générateur de donjon pour la salle d'objectif (ex. Room.Prison). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest|Dungeon", meta = (Categories = "Room"))
	FGameplayTagContainer DungeonObjectiveTags;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId(GetAssetType(), GetFName());
	}
};

USTRUCT(BlueprintType)
struct RPGQUESTS_API FQuestSlotBinding
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Quest")
	FName SlotName;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Quest")
	FString DisplayName;

	/** Pour un emplacement de type Location : Id du lieu sur la carte. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Quest")
	FName LocationId;

	/** Pour un emplacement de type Item : Id de l'objet dans l'inventaire, propre à cette quête. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Quest")
	FName ItemId;
};

USTRUCT(BlueprintType)
struct RPGQUESTS_API FQuestInstance
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Quest")
	FGuid Id;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Quest")
	FPrimaryAssetId TemplateId;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Quest")
	FGameplayTag GiverFaction;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Quest")
	FString GiverName;

	/** PNJ qui a donné la quête (c'est à lui qu'on la rend). */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Quest")
	FName GiverId;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Quest")
	FText RewardItemName;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Quest")
	TArray<FQuestSlotBinding> Bindings;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Quest")
	double StartMinutes = 0.0;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Quest")
	double DeadlineMinutes = 0.0;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Quest")
	EQuestState State = EQuestState::Active;

	/** Objets à rapporter (emplacements Item). */
	TArray<const FQuestSlotBinding*> GetItemBindings() const
	{
		TArray<const FQuestSlotBinding*> Result;
		for (const FQuestSlotBinding& Binding : Bindings)
		{
			if (!Binding.ItemId.IsNone())
			{
				Result.Add(&Binding);
			}
		}
		return Result;
	}

	const FQuestSlotBinding* FindBinding(FName SlotName) const
	{
		return Bindings.FindByPredicate([SlotName](const FQuestSlotBinding& B) { return B.SlotName == SlotName; });
	}
};
