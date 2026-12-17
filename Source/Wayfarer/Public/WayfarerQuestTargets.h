#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RoomModule.h"
#include "WorldMapTypes.h"
#include "WayfarerQuestTargets.generated.h"

class ADungeonGenerator;
class AQuestCaptive;
class AQuestItemPickup;
struct FOnAttributeChangeData;

/**
 * Pose la cible de la quête dans son donjon (Docs/Design/Donjons.md, § 7).
 *
 * À l'arrivée dans un donjon visé par une quête en cours, attend que le générateur ait vérifié
 * le chemin (ADungeonGenerator::OnObjectiveReady), puis, sur l'emplacement d'objectif :
 * - Item    : l'objet de quête (AQuestItemPickup), s'il n'est pas déjà dans le sac ;
 * - Captive : le captif (AQuestCaptive), à libérer ;
 * - Enemy   : rien à poser, le générateur a placé la créature cible (GetObjectiveCreature) ;
 *             sa mort (Santé à 0, ou NotifyTargetKilled) marque l'objectif atteint.
 * Rien n'est posé si l'objectif est déjà atteint.
 */
UCLASS(Config = Game)
class WAYFARER_API UWayfarerQuestTargets : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Pour un système de combat ou un Blueprint : la créature cible vient d'être tuée. */
	UFUNCTION(BlueprintCallable, Category = "Quests")
	void NotifyTargetKilled(APawn* Pawn);

	/**
	 * Pose la cible de cette quête dans ce donjon dès qu'il est prêt (OnObjectiveReady).
	 * Appelé à l'arrivée dans un donjon de la carte ; aussi par les donjons de test (TestDungeon).
	 * Un générateur nul ou une quête invalide : arrête le suivi en cours.
	 */
	void TrackDungeon(ADungeonGenerator* Generator, const FGuid& InQuestId);

	/** Classes posées (surcharge possible dans DefaultGame.ini). */
	UPROPERTY(Config)
	TSoftClassPtr<AQuestItemPickup> PickupClass;

	UPROPERTY(Config)
	TSoftClassPtr<AQuestCaptive> CaptiveClass;

private:
	UFUNCTION()
	void HandleLocationBuilt(const FLocationContext& Context);

	UFUNCTION()
	void HandleObjectiveReady(const FTransform& WorldTransform, EDungeonObjectiveTarget Target);

	void HandleTargetHealth(const FOnAttributeChangeData& Data);
	void WatchTarget(APawn* Pawn);
	void StopWatching();

	/** Quête dont on pose la cible, dans le donjon courant. */
	FGuid QuestId;
	TWeakObjectPtr<ADungeonGenerator> Dungeon;

	/** Créature cible observée (objectif Enemy). */
	TWeakObjectPtr<APawn> TargetPawn;
	FDelegateHandle HealthHandle;
};
