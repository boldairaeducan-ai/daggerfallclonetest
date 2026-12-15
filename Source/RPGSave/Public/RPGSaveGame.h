#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "RPGSaveGame.generated.h"

/** Octets d'un objet sérialisé (TMap ne peut pas contenir directement un TArray). */
USTRUCT()
struct RPGSAVE_API FRPGSaveBlob
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<uint8> Bytes;
};

/**
 * Contenu d'un fichier de sauvegarde. Le monde n'y est pas : seulement sa seed
 * (blob "WorldMap"), le brouillard, le lieu courant (blob "Location") et les
 * modifications du joueur rangées par lieu (blob "WorldDeltas").
 */
UCLASS()
class RPGSAVE_API URPGSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr int32 CurrentVersion = 1;

	UPROPERTY()
	int32 SaveVersion = CurrentVersion;

	UPROPERTY()
	FDateTime Timestamp;

	/** Niveau à ouvrir avant d'appliquer la sauvegarde (L_Location ou niveau fait main). */
	UPROPERTY()
	FString LevelName;

	UPROPERTY()
	FTransform PlayerTransform;

	UPROPERTY()
	TMap<FName, FRPGSaveBlob> Subsystems;

	/** Pion du joueur et ses composants sauvegardables. */
	UPROPERTY()
	TMap<FName, FRPGSaveBlob> PlayerObjects;
};
