#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "RPGSaveable.generated.h"

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class URPGSaveable : public UInterface
{
	GENERATED_BODY()
};

/**
 * Implémenté par tout objet dont l'état doit être sauvegardé :
 * sous-systèmes du GameInstance, composants et acteur du joueur.
 *
 * Seules les propriétés marquées UPROPERTY(SaveGame) sont écrites
 * (voir URPGSaveSubsystem dans le module RPGSave).
 */
class RPGCORE_API IRPGSaveable
{
	GENERATED_BODY()

public:
	/** Clé unique dans la sauvegarde. Par défaut : le nom de la classe. */
	virtual FName GetSaveKey() const;

	/** Appelé juste avant la sérialisation : copier ici l'état non-SaveGame à conserver. */
	virtual void OnPreSave() {}

	/** Appelé après la désérialisation : reconstruire l'état dérivé (régénérer, réappliquer...). */
	virtual void OnPostLoad() {}
};
