#include "BestiarySubsystem.h"

#include "Algo/Sort.h"
#include "Engine/AssetManager.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(BestiarySubsystem)

DEFINE_LOG_CATEGORY_STATIC(LogBestiary, Log, All);

namespace
{
	FThemeCategory MakeCategory(const FGameplayTag& Tag)
	{
		FThemeCategory Category;
		Category.Category = Tag;
		Category.Weight = 1.f;
		return Category;
	}
}

void UBestiarySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (!UAssetManager::IsInitialized())
	{
		return;
	}
	UAssetManager& AssetManager = UAssetManager::Get();
	TArray<FPrimaryAssetId> Ids;
	AssetManager.GetPrimaryAssetIdList(UCreatureDefinition::GetAssetType(), Ids);

	// Des définitions légères : chargement synchrone. Les pions, eux, sont chargés au moment du spawn.
	for (const FPrimaryAssetId& Id : Ids)
	{
		if (UCreatureDefinition* Creature = Cast<UCreatureDefinition>(AssetManager.GetPrimaryAssetPath(Id).TryLoad()))
		{
			if (!Creature->Category.IsValid())
			{
				UE_LOG(LogBestiary, Warning, TEXT("%s n'a pas de catégorie : ignorée."), *Creature->GetName());
				continue;
			}
			Creatures.Add(Creature);
		}
	}
	// Ordre stable, indépendant du chargement : le tirage reste déterministe.
	Algo::Sort(Creatures, [](const TObjectPtr<UCreatureDefinition>& A, const TObjectPtr<UCreatureDefinition>& B)
	{
		return A->GetFName().LexicalLess(B->GetFName());
	});
	UE_LOG(LogBestiary, Log, TEXT("Bestiaire : %d créatures."), Creatures.Num());
}

TArray<UCreatureDefinition*> UBestiarySubsystem::GetCreaturesInCategory(FGameplayTag Category) const
{
	TArray<UCreatureDefinition*> Result;
	for (UCreatureDefinition* Creature : Creatures)
	{
		if (Creature->IsInCategory(Category))
		{
			Result.Add(Creature);
		}
	}
	return Result;
}

UCreatureDefinition* UBestiarySubsystem::PickWeighted(const TArray<FThemeCategory>& Categories, int32 TargetLevel, int32 Tolerance,
	ECreatureRank Rank, bool bIgnoreLevel, FRandomStream& Stream) const
{
	const int32 Low = TargetLevel - Tolerance;
	const int32 High = TargetLevel + Tolerance;

	struct FCandidate
	{
		UCreatureDefinition* Creature;
		float Weight;
		int32 Distance;
	};
	TArray<FCandidate> Candidates;
	int32 BestDistance = MAX_int32;

	for (UCreatureDefinition* Creature : Creatures)
	{
		if (Creature->Rank != Rank || Creature->PawnClass.IsNull())
		{
			continue;
		}
		// Une créature dans plusieurs familles demandées garde le poids de la plus favorable.
		float CategoryWeight = 0.f;
		for (const FThemeCategory& Category : Categories)
		{
			if (Creature->IsInCategory(Category.Category))
			{
				CategoryWeight = FMath::Max(CategoryWeight, Category.Weight);
			}
		}
		if (CategoryWeight <= 0.f)
		{
			continue;
		}
		if (!bIgnoreLevel && !Creature->FitsLevelWindow(Low, High))
		{
			continue;
		}
		const int32 Distance = Creature->LevelDistance(TargetLevel);
		BestDistance = FMath::Min(BestDistance, Distance);
		// Au bon niveau, les créatures dont la plage contient le niveau visé sont favorisées.
		Candidates.Add({ Creature, Creature->Weight * CategoryWeight / (1.f + Distance), Distance });
	}

	if (bIgnoreLevel)
	{
		// Hors niveau : seulement les plus proches.
		Candidates.RemoveAll([BestDistance](const FCandidate& C) { return C.Distance > BestDistance; });
	}

	float Total = 0.f;
	for (const FCandidate& Candidate : Candidates)
	{
		Total += Candidate.Weight;
	}
	if (Total <= 0.f)
	{
		return nullptr;
	}
	float Roll = Stream.FRand() * Total;
	for (const FCandidate& Candidate : Candidates)
	{
		Roll -= Candidate.Weight;
		if (Roll <= 0.f)
		{
			return Candidate.Creature;
		}
	}
	return Candidates.Last().Creature;
}

FCreaturePick UBestiarySubsystem::PickForRank(const UDungeonTheme& Theme, int32 TargetLevel, ECreatureRank Rank, bool bAllowOffLevel, FRandomStream& Stream) const
{
	const int32 Tolerance = Theme.LevelTolerance;
	const TArray<FThemeCategory> Primary = { MakeCategory(Theme.PrimaryCategory) };
	TArray<FThemeCategory> Thematic = Primary;
	Thematic.Append(Theme.SecondaryCategories);

	// 1) Famille tirée : la principale la plupart du temps, sinon une secondaire.
	TArray<FThemeCategory> Rolled = Primary;
	if (!Theme.SecondaryCategories.IsEmpty() && Stream.FRand() >= Theme.PrimaryShare)
	{
		float Total = 0.f;
		for (const FThemeCategory& Category : Theme.SecondaryCategories)
		{
			Total += Category.Weight;
		}
		float Roll = Stream.FRand() * Total;
		for (const FThemeCategory& Category : Theme.SecondaryCategories)
		{
			Roll -= Category.Weight;
			if (Roll <= 0.f)
			{
				Rolled = { MakeCategory(Category.Category) };
				break;
			}
		}
	}

	FCreaturePick Pick;
	auto Try = [&](const TArray<FThemeCategory>& Categories, bool bIgnoreLevel, ECreaturePickSource Source)
	{
		if (!Pick.Creature)
		{
			Pick.Creature = PickWeighted(Categories, TargetLevel, Tolerance, Rank, bIgnoreLevel, Stream);
			Pick.Source = Pick.Creature ? Source : ECreaturePickSource::None;
		}
	};

	Try(Rolled, false, ECreaturePickSource::Theme);
	// 2) Une autre famille du thème au bon niveau : on garde la cohérence.
	Try(Thematic, false, ECreaturePickSource::ThemeFallback);
	// 3) Remplissage générique au bon niveau.
	Try(Theme.FillerCategories, false, ECreaturePickSource::Filler);
	// 4) Dernier recours : le thème, au niveau le plus proche (la principale d'abord).
	if (bAllowOffLevel)
	{
		Try(Primary, true, ECreaturePickSource::ThemeOffLevel);
		Try(Thematic, true, ECreaturePickSource::ThemeOffLevel);
	}
	return Pick;
}

FCreaturePick UBestiarySubsystem::PickCreature(const UDungeonTheme* Theme, int32 TargetLevel, ECreatureRank Rank, FRandomStream& Stream) const
{
	if (!Theme || !Theme->PrimaryCategory.IsValid())
	{
		return FCreaturePick();
	}

	// Rangs essayés : celui demandé, puis les inférieurs (un boss absent devient une élite plus forte).
	TArray<TPair<ECreatureRank, int32>> Ranks;
	Ranks.Emplace(Rank, TargetLevel);
	if (Rank == ECreatureRank::Boss)
	{
		Ranks.Emplace(ECreatureRank::Elite, TargetLevel + 2);
	}
	if (Rank != ECreatureRank::Minion)
	{
		Ranks.Emplace(ECreatureRank::Minion, TargetLevel + 2);
	}

	for (const TPair<ECreatureRank, int32>& Entry : Ranks)
	{
		const FCreaturePick Pick = PickForRank(*Theme, Entry.Value, Entry.Key, /*bAllowOffLevel*/ false, Stream);
		if (Pick.Creature)
		{
			return Pick;
		}
	}
	for (const TPair<ECreatureRank, int32>& Entry : Ranks)
	{
		const FCreaturePick Pick = PickForRank(*Theme, Entry.Value, Entry.Key, /*bAllowOffLevel*/ true, Stream);
		if (Pick.Creature)
		{
			return Pick;
		}
	}
	UE_LOG(LogBestiary, Warning, TEXT("Thème %s : aucune créature de la famille %s."), *Theme->GetName(), *Theme->PrimaryCategory.ToString());
	return FCreaturePick();
}
