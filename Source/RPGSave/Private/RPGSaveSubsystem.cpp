#include "RPGSaveSubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "RPGSaveable.h"
#include "RPGSaveGame.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"
#include "UObject/UObjectIterator.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(RPGSaveSubsystem)

DEFINE_LOG_CATEGORY_STATIC(LogRPGSave, Log, All);

void URPGSaveSubsystem::SerializeObject(UObject* Object, TArray<uint8>& OutBytes)
{
	FMemoryWriter Writer(OutBytes, true);
	FObjectAndNameAsStringProxyArchive Archive(Writer, false);
	Archive.ArIsSaveGame = true; // seules les propriétés SaveGame
	Object->Serialize(Archive);
}

void URPGSaveSubsystem::DeserializeObject(UObject* Object, const TArray<uint8>& Bytes)
{
	FMemoryReader Reader(Bytes, true);
	FObjectAndNameAsStringProxyArchive Archive(Reader, true);
	Archive.ArIsSaveGame = true;
	Object->Serialize(Archive);
}

TArray<UObject*> URPGSaveSubsystem::GatherSubsystemSaveables() const
{
	// Parcourt les classes plutôt que GetSubsystemArray(), dont l'API a changé entre versions du moteur.
	TArray<UObject*> Result;
	for (TObjectIterator<UClass> It; It; ++It)
	{
		UClass* Class = *It;
		if (Class->IsChildOf(UGameInstanceSubsystem::StaticClass())
			&& !Class->HasAnyClassFlags(CLASS_Abstract)
			&& Class->ImplementsInterface(URPGSaveable::StaticClass()))
		{
			if (UGameInstanceSubsystem* Subsystem = GetGameInstance()->GetSubsystemBase(Class))
			{
				Result.Add(Subsystem);
			}
		}
	}
	return Result;
}

TArray<UObject*> URPGSaveSubsystem::GatherPlayerSaveables() const
{
	// Ordre important : composants d'abord, acteur ensuite
	// (ARPGCharacterBase::OnPostLoad lit la classe restaurée par USkillComponent).
	TArray<UObject*> Result;
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(GetGameInstance()->GetWorld(), 0);
	if (!Pawn)
	{
		return Result;
	}
	for (UActorComponent* Component : Pawn->GetComponents())
	{
		if (Component && Component->Implements<URPGSaveable>())
		{
			Result.Add(Component);
		}
	}
	if (Pawn->Implements<URPGSaveable>())
	{
		Result.Add(Pawn);
	}
	return Result;
}

bool URPGSaveSubsystem::SaveToSlot(const FString& SlotName, int32 UserIndex)
{
	URPGSaveGame* Save = Cast<URPGSaveGame>(UGameplayStatics::CreateSaveGameObject(URPGSaveGame::StaticClass()));
	if (!Save)
	{
		return false;
	}

	Save->Timestamp = FDateTime::UtcNow();
	if (const UWorld* World = GetGameInstance()->GetWorld())
	{
		Save->LevelName = UGameplayStatics::GetCurrentLevelName(World, true);
	}

	for (UObject* Subsystem : GatherSubsystemSaveables())
	{
		IRPGSaveable* Saveable = CastChecked<IRPGSaveable>(Subsystem);
		Saveable->OnPreSave();
		SerializeObject(Subsystem, Save->Subsystems.FindOrAdd(Saveable->GetSaveKey()).Bytes);
	}

	for (UObject* Object : GatherPlayerSaveables())
	{
		IRPGSaveable* Saveable = CastChecked<IRPGSaveable>(Object);
		Saveable->OnPreSave();
		SerializeObject(Object, Save->PlayerObjects.FindOrAdd(Saveable->GetSaveKey()).Bytes);
	}
	if (const APawn* Pawn = UGameplayStatics::GetPlayerPawn(GetGameInstance()->GetWorld(), 0))
	{
		Save->PlayerTransform = Pawn->GetActorTransform();
	}

	const bool bSaved = UGameplayStatics::SaveGameToSlot(Save, SlotName, UserIndex);
	UE_LOG(LogRPGSave, Log, TEXT("Sauvegarde '%s' : %s"), *SlotName, bSaved ? TEXT("OK") : TEXT("ÉCHEC"));
	return bSaved;
}

FString URPGSaveSubsystem::ReadSave(const FString& SlotName, int32 UserIndex)
{
	PendingSave = Cast<URPGSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, UserIndex));
	if (!PendingSave)
	{
		return FString();
	}
	if (PendingSave->SaveVersion > URPGSaveGame::CurrentVersion)
	{
		UE_LOG(LogRPGSave, Error, TEXT("Sauvegarde '%s' trop récente (version %d)."), *SlotName, PendingSave->SaveVersion);
		PendingSave = nullptr;
		return FString();
	}
	return PendingSave->LevelName;
}

bool URPGSaveSubsystem::ApplyPendingSave()
{
	if (!PendingSave)
	{
		return false;
	}

	// 1) Sous-systèmes : tout désérialiser, puis seulement ensuite les OnPostLoad
	//    (un sous-système peut en lire un autre pendant son OnPostLoad).
	TArray<IRPGSaveable*> Loaded;
	for (UObject* Subsystem : GatherSubsystemSaveables())
	{
		IRPGSaveable* Saveable = CastChecked<IRPGSaveable>(Subsystem);
		if (const FRPGSaveBlob* Blob = PendingSave->Subsystems.Find(Saveable->GetSaveKey()))
		{
			DeserializeObject(Subsystem, Blob->Bytes);
			Loaded.Add(Saveable);
		}
	}
	for (IRPGSaveable* Saveable : Loaded)
	{
		Saveable->OnPostLoad();
	}

	// 2) Joueur.
	for (UObject* Object : GatherPlayerSaveables())
	{
		IRPGSaveable* Saveable = CastChecked<IRPGSaveable>(Object);
		if (const FRPGSaveBlob* Blob = PendingSave->PlayerObjects.Find(Saveable->GetSaveKey()))
		{
			DeserializeObject(Object, Blob->Bytes);
			Saveable->OnPostLoad();
		}
	}
	if (APawn* Pawn = UGameplayStatics::GetPlayerPawn(GetGameInstance()->GetWorld(), 0))
	{
		Pawn->SetActorTransform(PendingSave->PlayerTransform, false, nullptr, ETeleportType::TeleportPhysics);
	}

	PendingSave = nullptr;
	return true;
}

bool URPGSaveSubsystem::DoesSaveExist(const FString& SlotName, int32 UserIndex) const
{
	return UGameplayStatics::DoesSaveGameExist(SlotName, UserIndex);
}
