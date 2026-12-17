#include "DungeonKit.h"

#include "DungeonTags.h"
#include "GameFramework/Actor.h"
#include "RoomModule.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Misc/DataValidation.h"
#include "Misc/MessageDialog.h"
#include "Misc/PackageName.h"
#include "Modules/ModuleManager.h"
#endif

#include UE_INLINE_GENERATED_CPP_BY_NAME(DungeonKit)

#define LOCTEXT_NAMESPACE "DungeonKit"

void UDungeonKit::GatherModules(TArray<URoomModule*>& OutModules) const
{
	TSet<const UDungeonKit*> Visited;
	GatherModulesRecursive(OutModules, Visited);
}

void UDungeonKit::GatherModulesRecursive(TArray<URoomModule*>& OutModules, TSet<const UDungeonKit*>& Visited) const
{
	if (Visited.Contains(this))
	{
		return;
	}
	Visited.Add(this);
	for (URoomModule* Module : Modules)
	{
		if (Module && !Module->Sockets.IsEmpty())
		{
			OutModules.AddUnique(Module);
		}
	}
	for (const UDungeonKit* Included : IncludedKits)
	{
		if (Included)
		{
			Included->GatherModulesRecursive(OutModules, Visited);
		}
	}
}

namespace
{
	/** Premier acteur défini, en largeur dans le kit puis ses kits inclus. */
	TSubclassOf<AActor> FindActorClass(const UDungeonKit* Root, TFunctionRef<TSubclassOf<AActor>(const UDungeonKit&)> Get)
	{
		TArray<const UDungeonKit*> Queue = { Root };
		TSet<const UDungeonKit*> Visited;
		while (!Queue.IsEmpty())
		{
			const UDungeonKit* Kit = Queue[0];
			Queue.RemoveAt(0);
			if (!Kit || Visited.Contains(Kit))
			{
				continue;
			}
			Visited.Add(Kit);
			if (const TSubclassOf<AActor> Found = Get(*Kit))
			{
				return Found;
			}
			for (const UDungeonKit* Included : Kit->IncludedKits)
			{
				Queue.Add(Included);
			}
		}
		return nullptr;
	}
}

TSubclassOf<AActor> UDungeonKit::GetSocketCapClass() const { return FindActorClass(this, [](const UDungeonKit& K) { return K.SocketCapClass; }); }
TSubclassOf<AActor> UDungeonKit::GetEntryCapClass() const { return FindActorClass(this, [](const UDungeonKit& K) { return K.EntryCapClass; }); }
TSubclassOf<AActor> UDungeonKit::GetLockedDoorClass() const { return FindActorClass(this, [](const UDungeonKit& K) { return K.LockedDoorClass; }); }
TSubclassOf<AActor> UDungeonKit::GetVerticalCapClass() const { return FindActorClass(this, [](const UDungeonKit& K) { return K.VerticalCapClass; }); }
TSubclassOf<AActor> UDungeonKit::GetVerticalPassageClass() const { return FindActorClass(this, [](const UDungeonKit& K) { return K.VerticalPassageClass; }); }
TSubclassOf<AActor> UDungeonKit::GetHiddenPassageClass() const { return FindActorClass(this, [](const UDungeonKit& K) { return K.HiddenPassageClass; }); }

void UDungeonKit::CollectModulesFromFolder()
{
#if WITH_EDITOR
	const FString Folder = FPackageName::GetLongPackagePath(GetOutermost()->GetName());
	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();

	FARFilter Filter;
	Filter.PackagePaths.Add(FName(*Folder));
	Filter.bRecursivePaths = true;
	Filter.ClassPaths.Add(URoomModule::StaticClass()->GetClassPathName());
	Filter.bRecursiveClasses = true;

	TArray<FAssetData> Assets;
	Registry.GetAssets(Filter, Assets);
	Assets.Sort([](const FAssetData& A, const FAssetData& B) { return A.AssetName.LexicalLess(B.AssetName); });

	TArray<TObjectPtr<URoomModule>> Found;
	for (const FAssetData& Asset : Assets)
	{
		if (URoomModule* Module = Cast<URoomModule>(Asset.GetAsset()))
		{
			Found.Add(Module);
		}
	}

	const int32 Before = Modules.Num();
	Modify();
	Modules = MoveTemp(Found);
	MarkPackageDirty();

	FMessageDialog::Open(EAppMsgType::Ok,
		FText::Format(LOCTEXT("Collected", "{0} pièce(s) trouvée(s) dans {1} (avant : {2}).\nLes kits inclus (IncludedKits) ne sont pas modifiés."),
			Modules.Num(), FText::FromString(Folder), Before),
		LOCTEXT("CollectTitle", "Collecter le dossier"));
#endif
}

#if WITH_EDITOR
EDataValidationResult UDungeonKit::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	TArray<URoomModule*> All;
	GatherModules(All);

	auto Count = [&All](TFunctionRef<bool(const URoomModule&)> Predicate)
	{
		int32 N = 0;
		for (const URoomModule* Module : All)
		{
			N += Predicate(*Module) ? 1 : 0;
		}
		return N;
	};
	auto Require = [&](bool bOk, const FText& Message)
	{
		if (!bOk)
		{
			Context.AddError(Message);
			Result = EDataValidationResult::Invalid;
		}
	};

	Require(Count([](const URoomModule& M) { return M.Tags.HasTagExact(DungeonTags::Kind_Corridor) && M.CountConnectionSockets() == 2; }) > 0,
		LOCTEXT("NoCorridor", "Il faut au moins un couloir (Room.Kind.Corridor, 2 ouvertures)."));
	Require(Count([](const URoomModule& M) { return M.Tags.HasTagExact(DungeonTags::Kind_Junction) && M.CountConnectionSockets() >= 3; }) > 0,
		LOCTEXT("NoJunction", "Il faut au moins une jonction (Room.Kind.Junction, 3 ouvertures ou plus)."));
	Require(Count([](const URoomModule& M) { return (M.Tags.HasTagExact(DungeonTags::Kind_Corridor) || M.Tags.HasTagExact(DungeonTags::Kind_Junction)) && M.HasEntrySocket(); }) > 0,
		LOCTEXT("NoEntrySocket", "Il faut au moins un couloir avec une ouverture Entry sur un mur : l'entrée ne pourrait pas être posée."));
	Require(Count([](const URoomModule& M) { return M.Tags.HasTagExact(DungeonTags::Kind_Room) && !M.Tags.HasTag(DungeonTags::Function); }) > 0,
		LOCTEXT("NoRoom", "Il faut au moins une salle ordinaire (Room.Kind.Room, sans Room.Function)."));
	Require(Count([](const URoomModule& M) { return M.Tags.HasTagExact(DungeonTags::Function_Objective) && !M.ObjectiveSlots.IsEmpty(); }) > 0,
		LOCTEXT("NoObjective", "Il faut au moins une salle d'objectif (Room.Function.Objective) avec un emplacement d'objectif."));
	Require(Count([](const URoomModule& M) { return M.Tags.HasTagExact(DungeonTags::Function_Entrance) && M.HasEntrySocket(); }) > 0,
		LOCTEXT("NoEntrance", "Il faut une pièce d'entrée (Room.Function.Entrance) avec une ouverture Entry."));

	if (Count([](const URoomModule& M) { return M.Tags.HasTagExact(DungeonTags::Function_Treasure); }) == 0)
	{
		Context.AddWarning(LOCTEXT("NoTreasure", "Pas de salle au trésor : les branches de trésor deviendront des culs-de-sac."));
	}
	for (const URoomModule* Module : All)
	{
		if (Module->Tags.HasTagExact(DungeonTags::Function_Objective) && Module->ObjectiveSlots.IsEmpty())
		{
			Context.AddWarning(FText::Format(LOCTEXT("NoSlot", "{0} : salle d'objectif sans emplacement d'objectif (la cible sera posée au centre)."), FText::FromString(Module->GetName())));
		}
	}
	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
