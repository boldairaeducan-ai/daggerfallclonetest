#include "QuestSubsystem.h"

#include "Engine/AssetManager.h"
#include "Engine/GameInstance.h"
#include "FactionDefinition.h"
#include "GameTimeSubsystem.h"
#include "ProceduralNameGenerator.h"
#include "ReputationSubsystem.h"
#include "RPGSeed.h"
#include "LocationSubsystem.h"
#include "TravelSubsystem.h"
#include "WorldDeltaSubsystem.h"
#include "WorldMapSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(QuestSubsystem)

namespace
{
	constexpr uint32 SaltQuestDungeon = 0x51444E47; // "QDNG"
}

void UQuestSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	UGameTimeSubsystem* Time = Collection.InitializeDependency<UGameTimeSubsystem>();
	Collection.InitializeDependency<UReputationSubsystem>();
	Collection.InitializeDependency<UWorldMapSubsystem>();
	Collection.InitializeDependency<UTravelSubsystem>();
	ULocationSubsystem* Locations = Collection.InitializeDependency<ULocationSubsystem>();

	if (Time)
	{
		Time->OnHourChanged.AddDynamic(this, &UQuestSubsystem::HandleHourChanged);
	}
	if (Locations)
	{
		// Les donjons visés par une quête placent la bonne salle d'objectif.
		BuildContextHandle = Locations->OnBuildContext.AddUObject(this, &UQuestSubsystem::HandleBuildLocationContext);
	}
}

void UQuestSubsystem::Deinitialize()
{
	if (ULocationSubsystem* Locations = GetGameInstance()->GetSubsystem<ULocationSubsystem>())
	{
		Locations->OnBuildContext.Remove(BuildContextHandle);
	}
	if (UGameTimeSubsystem* Time = GetGameInstance()->GetSubsystem<UGameTimeSubsystem>())
	{
		Time->OnHourChanged.RemoveDynamic(this, &UQuestSubsystem::HandleHourChanged);
	}
	Super::Deinitialize();
}

bool UQuestSubsystem::OfferQuest(const UQuestTemplate* Template, FGameplayTag GiverFaction, FName GiverLocationId, int32 QuestSeed, FQuestInstance& OutQuest) const
{
	const UGameInstance* GameInstance = GetGameInstance();
	const UWorldMapSubsystem* WorldMap = GameInstance->GetSubsystem<UWorldMapSubsystem>();
	const UTravelSubsystem* Travel = GameInstance->GetSubsystem<UTravelSubsystem>();
	const UGameTimeSubsystem* Time = GameInstance->GetSubsystem<UGameTimeSubsystem>();
	const UReputationSubsystem* Reputation = GameInstance->GetSubsystem<UReputationSubsystem>();
	if (!Template || !WorldMap || !Travel || !Time || !Reputation)
	{
		return false;
	}

	if (!Template->AllowedGiverFactions.IsEmpty() && !GiverFaction.MatchesAny(Template->AllowedGiverFactions))
	{
		return false;
	}
	if (Reputation->GetReputation(GiverFaction) < Template->MinGiverReputation)
	{
		return false;
	}

	const FMapLocationDef* Origin = WorldMap->GetLocationDef(GiverLocationId);
	if (!Origin)
	{
		return false;
	}

	FRandomStream Stream(QuestSeed);
	FQuestInstance Quest;
	Quest.Id = FGuid(static_cast<uint32>(QuestSeed), FRPGSeed::NameKey(GiverLocationId), FRPGSeed::NameKey(Template->GetFName()), Stream.GetUnsignedInt());
	Quest.TemplateId = Template->GetPrimaryAssetId();
	Quest.GiverFaction = GiverFaction;
	Quest.GiverName = FProceduralNameGenerator::MakePersonName(Stream);

	float MaxTravelHours = 0.f;
	for (const FQuestSlotDefinition& Slot : Template->Slots)
	{
		FQuestSlotBinding& Binding = Quest.Bindings.AddDefaulted_GetRef();
		Binding.SlotName = Slot.SlotName;

		switch (Slot.Kind)
		{
		case EQuestSlotKind::Person:
			Binding.DisplayName = FProceduralNameGenerator::MakePersonName(Stream);
			break;

		case EQuestSlotKind::Location:
		{
			// Un donjon : un donjon libre de la région où l'on parle au PNJ (une seule quête par donjon).
			const bool bRegional = Slot.IsRegional();
			const bool bDungeon = Slot.LocationType == ELocationType::Dungeon;
			const float Radius = bRegional ? TNumericLimits<float>::Max() : Slot.MaxDistanceKm;
			TArray<FName> Candidates = WorldMap->FindLocationsNear(Origin->MapPosition, Radius, Slot.LocationType, false, Slot.bAllowUnknownLocations);
			Candidates.Remove(GiverLocationId);
			Candidates.RemoveAll([&](FName Id)
			{
				const FMapLocationDef* Def = WorldMap->GetLocationDef(Id);
				const bool bOutOfRegion = bRegional && (!Def || Def->Region != Origin->Region);
				const bool bTaken = bDungeon && (IsLocationTaken(Id) || Quest.Bindings.ContainsByPredicate([Id](const FQuestSlotBinding& B) { return B.LocationId == Id; }));
				return bOutOfRegion || bTaken;
			});
			// Ordre stable : le tirage ne dépend pas de l'ordre interne de la carte.
			Candidates.Sort([](const FName& A, const FName& B) { return A.Compare(B) < 0; });	// ordre alphabétique, stable d'une version à l'autre
			if (Candidates.IsEmpty())
			{
				return false;
			}
			const FName TargetId = Candidates[Stream.RandRange(0, Candidates.Num() - 1)];
			const FMapLocationDef* Target = WorldMap->GetLocationDef(TargetId);
			Binding.DisplayName = Target ? Target->Name.ToString() : TargetId.ToString();
			Binding.LocationId = TargetId;
			if (bDungeon)
			{
				// Disposition propre à cette quête : un autre contrat, un autre donjon.
				Binding.LocationSeed = static_cast<int32>(FRPGSeed::Hash(WorldMap->GetLocationSeed(TargetId),
					FIntPoint(static_cast<int32>(Quest.Id.A), static_cast<int32>(Quest.Id.D)), SaltQuestDungeon)) | 1;
			}
			MaxTravelHours = FMath::Max(MaxTravelHours, Travel->EstimateTravelHours(GiverLocationId, TargetId));
			break;
		}

		case EQuestSlotKind::Item:
			Binding.DisplayName = Slot.ItemNames.Num() > 0
				? Slot.ItemNames[Stream.RandRange(0, Slot.ItemNames.Num() - 1)].ToString()
				: NSLOCTEXT("RPGQuests", "DefaultItem", "un objet précieux").ToString();
			// Id propre à la quête : deux quêtes « l'amulette » ne se confondent pas dans l'inventaire.
			Binding.ItemId = FName(*FString::Printf(TEXT("Quest_%s_%s"), *Quest.Id.ToString(EGuidFormats::Digits), *Slot.SlotName.ToString()));
			break;
		}
	}

	if (Template->RewardItems.Num() > 0)
	{
		Quest.RewardItemName = Template->RewardItems[Stream.RandRange(0, Template->RewardItems.Num() - 1)];
	}

	// Difficulté : tirée parmi celles que le rang du joueur permet. Les récompenses sont fixées ici.
	FQuestDifficultyRule Rule;
	if (!PickDifficulty(*Template, GiverFaction, Stream, Rule))
	{
		return false;
	}
	Quest.Difficulty = Rule.Difficulty;
	Quest.GoldReward = FMath::Max(0, FMath::RoundToInt(Template->GoldReward * Rule.RewardMultiplier));
	Quest.ReputationReward = FMath::Max(0, FMath::RoundToInt(Template->ReputationReward * Rule.RewardMultiplier));
	if (Rule.bRareReward && Template->RareRewardItems.Num() > 0)
	{
		Quest.RareRewardItemName = Template->RareRewardItems[Stream.RandRange(0, Template->RareRewardItems.Num() - 1)];
	}

	Quest.StartMinutes = Time->GetTotalMinutes();
	const double DeadlineHours = Template->BaseDeadlineDays * UGameTimeSubsystem::HoursPerDay + MaxTravelHours * Template->TravelTimeMultiplier;
	Quest.DeadlineMinutes = Quest.StartMinutes + DeadlineHours * 60.0;
	Quest.State = EQuestState::Active;

	OutQuest = MoveTemp(Quest);
	return true;
}

bool UQuestSubsystem::PickDifficulty(const UQuestTemplate& Template, FGameplayTag GiverFaction, FRandomStream& Stream, FQuestDifficultyRule& OutRule) const
{
	if (Template.Difficulties.IsEmpty())
	{
		OutRule = FQuestDifficultyRule();	// Normale, sans modificateur.
		return true;
	}

	// Faction sans rangs : seules les difficultés sans exigence de rang sont proposées.
	const UReputationSubsystem* Reputation = GetGameInstance()->GetSubsystem<UReputationSubsystem>();
	const int32 Rank = FMath::Max(0, Reputation ? Reputation->GetRankIndex(GiverFaction) : 0);

	float Total = 0.f;
	for (const FQuestDifficultyRule& Rule : Template.Difficulties)
	{
		if (Rank >= Rule.MinGiverRank)
		{
			Total += Rule.Weight;
		}
	}
	if (Total <= 0.f)
	{
		return false;
	}
	float Roll = Stream.FRand() * Total;
	for (const FQuestDifficultyRule& Rule : Template.Difficulties)
	{
		if (Rank >= Rule.MinGiverRank && Rule.Weight > 0.f)
		{
			OutRule = Rule;
			Roll -= Rule.Weight;
			if (Roll <= 0.f)
			{
				break;
			}
		}
	}
	return true;
}

bool UQuestSubsystem::AcceptQuest(const FQuestInstance& Quest)
{
	if (!Quest.Id.IsValid() || Quests.ContainsByPredicate([&](const FQuestInstance& Q) { return Q.Id == Quest.Id; }))
	{
		return false;
	}
	// Une seule quête par donjon : un autre PNJ a pu proposer le même donjon entre-temps.
	if (!IsOfferStillValid(Quest))
	{
		return false;
	}
	FQuestInstance& Added = Quests.Add_GetRef(Quest);
	Added.State = EQuestState::Active;
	RevealTargets(Added);
	OnQuestStarted.Broadcast(Added);
	return true;
}

bool UQuestSubsystem::IsOfferStillValid(const FQuestInstance& Quest) const
{
	const UWorldMapSubsystem* WorldMap = GetGameInstance()->GetSubsystem<UWorldMapSubsystem>();
	for (const FQuestSlotBinding& Binding : Quest.Bindings)
	{
		const FMapLocationDef* Def = WorldMap && !Binding.LocationId.IsNone() ? WorldMap->GetLocationDef(Binding.LocationId) : nullptr;
		if (Def && Def->Type == ELocationType::Dungeon && IsLocationTaken(Binding.LocationId))
		{
			return false;
		}
	}
	return true;
}

bool UQuestSubsystem::FindQuestForLocation(FName LocationId, FQuestInstance& OutQuest) const
{
	const FQuestInstance* Found = Quests.FindByPredicate([LocationId](const FQuestInstance& Q)
	{
		return Q.State == EQuestState::Active && !LocationId.IsNone()
			&& Q.Bindings.ContainsByPredicate([LocationId](const FQuestSlotBinding& B) { return B.LocationId == LocationId; });
	});
	if (Found)
	{
		OutQuest = *Found;
		return true;
	}
	return false;
}

bool UQuestSubsystem::IsLocationTaken(FName LocationId) const
{
	FQuestInstance Unused;
	return FindQuestForLocation(LocationId, Unused);
}

void UQuestSubsystem::RevealTargets(const FQuestInstance& Quest) const
{
	UWorldMapSubsystem* WorldMap = GetGameInstance()->GetSubsystem<UWorldMapSubsystem>();
	const UQuestTemplate* Template = GetTemplate(Quest.TemplateId);
	if (!WorldMap)
	{
		return;
	}
	const bool bRumorOnly = Template && !Template->bRevealTargetExactly;
	for (const FQuestSlotBinding& Binding : Quest.Bindings)
	{
		if (!Binding.LocationId.IsNone())
		{
			WorldMap->RevealLocation(Binding.LocationId, bRumorOnly);
		}
	}
}

void UQuestSubsystem::HandleBuildLocationContext(FLocationContext& Context)
{
	if (Context.LocationId.IsNone())
	{
		return;
	}
	Context.ObjectiveTags.AppendTags(GetObjectiveTagsForLocation(Context.LocationId));
	Context.Danger = GetDangerForLocation(Context.LocationId);

	if (Context.Type != ELocationType::Dungeon)
	{
		return;
	}

	// Disposition : celle de la quête en cours ; sinon celle de la dernière quête ; sinon celle du lieu.
	int32 LayoutSeed = 0;
	FQuestInstance Quest;
	if (FindQuestForLocation(Context.LocationId, Quest))
	{
		const FQuestSlotBinding* Binding = Quest.Bindings.FindByPredicate([&](const FQuestSlotBinding& B) { return B.LocationId == Context.LocationId; });
		LayoutSeed = Binding ? Binding->LocationSeed : 0;
	}
	const int32* Previous = DungeonLayoutSeeds.Find(Context.LocationId);
	if (LayoutSeed == 0 && Previous)
	{
		LayoutSeed = *Previous;
	}
	if (LayoutSeed == 0)
	{
		return;
	}

	// Nouvelle disposition : ce que le joueur avait changé dans l'ancienne (créatures tuées,
	// coffres ouverts) n'a plus de sens.
	if (!Previous || *Previous != LayoutSeed)
	{
		if (UWorldDeltaSubsystem* Deltas = GetGameInstance()->GetSubsystem<UWorldDeltaSubsystem>())
		{
			Deltas->ClearScope(Context.GetDeltaScope());
		}
		DungeonLayoutSeeds.Add(Context.LocationId, LayoutSeed);
	}
	Context.Seed = LayoutSeed;
}

FQuestInstance* UQuestSubsystem::FindActiveQuest(const FGuid& QuestId)
{
	return Quests.FindByPredicate([&](const FQuestInstance& Q) { return Q.Id == QuestId && Q.State == EQuestState::Active; });
}

void UQuestSubsystem::EndQuest(FQuestInstance& Quest, EQuestState NewState)
{
	Quest.State = NewState;

	const UQuestTemplate* Template = GetTemplate(Quest.TemplateId);
	UReputationSubsystem* Reputation = GetGameInstance()->GetSubsystem<UReputationSubsystem>();
	if (Template && Reputation)
	{
		if (NewState == EQuestState::Completed)
		{
			Reputation->ModifyReputation(Quest.GiverFaction, GetReputationReward(Quest));
		}
		else if (NewState == EQuestState::Failed || NewState == EQuestState::Abandoned)
		{
			Reputation->ModifyReputation(Quest.GiverFaction, -Template->ReputationPenalty);
		}
	}

	// Copie : un listener peut modifier le tableau Quests.
	const FQuestInstance Snapshot = Quest;
	if (NewState == EQuestState::Completed)
	{
		OnQuestCompleted.Broadcast(Snapshot);
	}
	else
	{
		OnQuestFailed.Broadcast(Snapshot);
	}
}

void UQuestSubsystem::MarkObjectiveDone(const FGuid& QuestId)
{
	FQuestInstance* Quest = FindActiveQuest(QuestId);
	if (!Quest || Quest->bObjectiveDone)
	{
		return;
	}
	Quest->bObjectiveDone = true;
	const FQuestInstance Snapshot = *Quest;
	OnQuestObjectiveDone.Broadcast(Snapshot);
}

int32 UQuestSubsystem::CompleteQuest(const FGuid& QuestId)
{
	FQuestInstance* Quest = FindActiveQuest(QuestId);
	if (!Quest)
	{
		return 0;
	}
	const int32 Gold = GetGoldReward(*Quest);
	EndQuest(*Quest, EQuestState::Completed);
	return Gold;
}

void UQuestSubsystem::FailQuest(const FGuid& QuestId)
{
	if (FQuestInstance* Quest = FindActiveQuest(QuestId))
	{
		EndQuest(*Quest, EQuestState::Failed);
	}
}

void UQuestSubsystem::AbandonQuest(const FGuid& QuestId)
{
	if (FQuestInstance* Quest = FindActiveQuest(QuestId))
	{
		EndQuest(*Quest, EQuestState::Abandoned);
	}
}

void UQuestSubsystem::HandleHourChanged(int32 /*Hour*/)
{
	const UGameTimeSubsystem* Time = GetGameInstance()->GetSubsystem<UGameTimeSubsystem>();
	if (!Time)
	{
		return;
	}

	TArray<FGuid> Expired;
	for (const FQuestInstance& Quest : Quests)
	{
		if (Quest.State == EQuestState::Active && Time->GetTotalMinutes() > Quest.DeadlineMinutes)
		{
			Expired.Add(Quest.Id);
		}
	}
	for (const FGuid& Id : Expired)
	{
		FailQuest(Id);
	}
}

TArray<FQuestInstance> UQuestSubsystem::GetActiveQuests() const
{
	return Quests.FilterByPredicate([](const FQuestInstance& Q) { return Q.State == EQuestState::Active; });
}

bool UQuestSubsystem::FindQuest(const FGuid& QuestId, FQuestInstance& OutQuest) const
{
	if (const FQuestInstance* Found = Quests.FindByPredicate([&](const FQuestInstance& Q) { return Q.Id == QuestId; }))
	{
		OutQuest = *Found;
		return true;
	}
	return false;
}

const UQuestTemplate* UQuestSubsystem::GetTemplate(const FPrimaryAssetId& TemplateId) const
{
	if (const TWeakObjectPtr<const UQuestTemplate>* Cached = TemplateCache.Find(TemplateId))
	{
		if (Cached->IsValid())
		{
			return Cached->Get();
		}
	}
	const UQuestTemplate* Template = nullptr;
	if (TemplateId.IsValid() && UAssetManager::IsInitialized())
	{
		Template = Cast<UQuestTemplate>(UAssetManager::Get().GetPrimaryAssetPath(TemplateId).TryLoad());
	}
	if (Template)
	{
		TemplateCache.Add(TemplateId, Template);
	}
	return Template;
}

FText UQuestSubsystem::FormatQuestText(const FQuestInstance& Quest, const FText& Format) const
{
	FFormatNamedArguments Args;
	Args.Add(TEXT("Giver"), FText::FromString(Quest.GiverName));
	for (const FQuestSlotBinding& Binding : Quest.Bindings)
	{
		Args.Add(Binding.SlotName.ToString(), FText::FromString(Binding.DisplayName));
	}
	if (const UGameTimeSubsystem* Time = GetGameInstance()->GetSubsystem<UGameTimeSubsystem>())
	{
		Args.Add(TEXT("Deadline"), Time->FormatDateTime(Quest.DeadlineMinutes));
	}
	const UReputationSubsystem* Reputation = GetGameInstance()->GetSubsystem<UReputationSubsystem>();
	const UFactionDefinition* Faction = Reputation ? Reputation->GetFaction(Quest.GiverFaction) : nullptr;
	Args.Add(TEXT("Faction"), Faction ? Faction->DisplayName : FText::FromString(Quest.GiverFaction.ToString()));
	FText Reward = Quest.RewardItemName;
	if (!Quest.RareRewardItemName.IsEmpty())
	{
		Reward = Reward.IsEmpty()
			? Quest.RareRewardItemName
			: FText::Format(NSLOCTEXT("RPGQuests", "RewardAndRare", "{0} et {1}"), Reward, Quest.RareRewardItemName);
	}
	Args.Add(TEXT("Reward"), Reward);
	Args.Add(TEXT("Gold"), FText::AsNumber(GetGoldReward(Quest)));
	Args.Add(TEXT("Difficulty"), GetDifficultyDisplayName(Quest.Difficulty));
	Args.Add(TEXT("Tone"), GetDifficultyTone(Quest));
	return FText::Format(Format, Args);
}

FText UQuestSubsystem::GetQuestTitle(const FQuestInstance& Quest) const
{
	const UQuestTemplate* Template = GetTemplate(Quest.TemplateId);
	return Template ? FormatQuestText(Quest, Template->TitleFormat) : FText::GetEmpty();
}

FText UQuestSubsystem::GetQuestDescription(const FQuestInstance& Quest) const
{
	const UQuestTemplate* Template = GetTemplate(Quest.TemplateId);
	return Template ? FormatQuestText(Quest, Template->DescriptionFormat) : FText::GetEmpty();
}

float UQuestSubsystem::GetRemainingHours(const FQuestInstance& Quest) const
{
	const UGameTimeSubsystem* Time = GetGameInstance()->GetSubsystem<UGameTimeSubsystem>();
	return Time ? static_cast<float>(FMath::Max(0.0, Quest.DeadlineMinutes - Time->GetTotalMinutes()) / 60.0) : 0.f;
}

FGameplayTagContainer UQuestSubsystem::GetObjectiveTagsForLocation(FName LocationId) const
{
	FGameplayTagContainer Result;
	for (const FQuestInstance& Quest : Quests)
	{
		if (Quest.State != EQuestState::Active)
		{
			continue;
		}
		const bool bTargetsLocation = Quest.Bindings.ContainsByPredicate([&](const FQuestSlotBinding& B) { return B.LocationId == LocationId; });
		const UQuestTemplate* Template = bTargetsLocation ? GetTemplate(Quest.TemplateId) : nullptr;
		if (Template)
		{
			Result.AppendTags(Template->DungeonObjectiveTags);
		}
	}
	return Result;
}

bool UQuestSubsystem::FindActiveQuestFromGiver(FName GiverId, FQuestInstance& OutQuest) const
{
	const FQuestInstance* Found = Quests.FindByPredicate([GiverId](const FQuestInstance& Q)
	{
		return Q.State == EQuestState::Active && !GiverId.IsNone() && Q.GiverId == GiverId;
	});
	if (Found)
	{
		OutQuest = *Found;
		return true;
	}
	return false;
}

int32 UQuestSubsystem::CountQuestsFromGiver(FName GiverId) const
{
	return Quests.FilterByPredicate([GiverId](const FQuestInstance& Q) { return Q.GiverId == GiverId; }).Num();
}

void UQuestSubsystem::RegisterTemplate(UQuestTemplate* Template)
{
	if (Template)
	{
		RuntimeTemplates.AddUnique(Template);
		TemplateCache.Add(Template->GetPrimaryAssetId(), Template);
	}
}

FLocationDanger UQuestSubsystem::GetDangerForLocation(FName LocationId) const
{
	FQuestInstance Quest;
	const UQuestTemplate* Template = FindQuestForLocation(LocationId, Quest) ? GetTemplate(Quest.TemplateId) : nullptr;
	return Template ? Template->GetDifficultyRule(Quest.Difficulty).Danger : FLocationDanger();
}

FText UQuestSubsystem::GetDifficultyDisplayName(EQuestDifficulty Difficulty)
{
	return StaticEnum<EQuestDifficulty>()->GetDisplayNameTextByValue(static_cast<int64>(Difficulty));
}

FText UQuestSubsystem::GetDifficultyTone(const FQuestInstance& Quest) const
{
	const UQuestTemplate* Template = GetTemplate(Quest.TemplateId);
	return Template ? Template->GetDifficultyRule(Quest.Difficulty).Tone : FText::GetEmpty();
}

int32 UQuestSubsystem::GetGoldReward(const FQuestInstance& Quest) const
{
	if (Quest.GoldReward >= 0)
	{
		return Quest.GoldReward;
	}
	const UQuestTemplate* Template = GetTemplate(Quest.TemplateId);
	return Template ? Template->GoldReward : 0;
}

int32 UQuestSubsystem::GetReputationReward(const FQuestInstance& Quest) const
{
	if (Quest.ReputationReward >= 0)
	{
		return Quest.ReputationReward;
	}
	const UQuestTemplate* Template = GetTemplate(Quest.TemplateId);
	return Template ? Template->ReputationReward : 0;
}
