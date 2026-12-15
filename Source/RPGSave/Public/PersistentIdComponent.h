#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WorldDeltaSubsystem.h"
#include "PersistentIdComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDeltaRestored, const FWorldDelta&, Delta);

/**
 * À ajouter sur tout acteur généré que le joueur peut modifier (coffre, porte, PNJ).
 * Au BeginPlay, réapplique la modification enregistrée :
 * Destroyed -> détruit l'acteur, Moved -> le déplace, autres -> OnDeltaRestored.
 *
 * L'identifiant vient de StableId, ou à défaut d'un tag de l'acteur contenant un GUID
 * (ULocationGenerator::SpawnGenerated le pose). Les modifications sont rangées dans
 * la portée du lieu actif au BeginPlay (UWorldDeltaSubsystem::SetActiveScope).
 */
UCLASS(ClassGroup = (RPG), meta = (BlueprintSpawnableComponent))
class RPGSAVE_API UPersistentIdComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPersistentIdComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Persistence")
	FGuid StableId;

	/** Lieu auquel appartient l'acteur. Vide : la portée active au BeginPlay. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Persistence")
	FName Scope;

	UPROPERTY(BlueprintAssignable, Category = "Persistence")
	FOnDeltaRestored OnDeltaRestored;

	UFUNCTION(BlueprintCallable, Category = "Persistence")
	void MarkDestroyed();

	UFUNCTION(BlueprintCallable, Category = "Persistence")
	void MarkMoved();

	UFUNCTION(BlueprintCallable, Category = "Persistence")
	void MarkState(EWorldDeltaType Type, const FString& Payload);

protected:
	virtual void BeginPlay() override;

private:
	UWorldDeltaSubsystem* GetDeltas() const;
};
