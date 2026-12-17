#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "WayfarerTestGameMode.generated.h"

class AWayfarerNPC;
class UFactionDefinition;
class UQuestTemplate;
class UWorldMapDefinition;

/**
 * Carte de test du MVP : parler à un PNJ, accepter une quête, ramasser l'objet, rendre la quête.
 *
 * Tout est construit en code au lancement, aucun asset n'est nécessaire :
 * - une petite carte du monde (deux régions, plusieurs donjons) : la quête ne cite
 *   que les donjons de la région où se trouve le joueur ;
 * - une faction et trois modèles de quête : récupérer un objet, sauver un captif, éliminer une cible ;
 * - un sol et une lumière si le niveau n'en a pas, puis un PNJ s'il n'y en a aucun.
 *
 * Usage : un niveau vide (ou Basic), World Settings > GameMode Override = WayfarerTestGameMode.
 * Pas de voyage, de donjon ni de combat dans ce mode : l'objet apparaît dans le niveau. Pour un
 * sauvetage ou une élimination, la commande console TestObjectiveDone simule l'objectif atteint.
 */
UCLASS()
class WAYFARER_API AWayfarerTestGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AWayfarerTestGameMode();

	virtual void StartPlay() override;

	/** Console : marque l'objectif des quêtes en cours comme atteint (sauvetage, élimination). */
	UFUNCTION(Exec)
	void TestObjectiveDone();

protected:
	/** Seed de la partie de test. 0 : différente à chaque lancement. */
	UPROPERTY(EditDefaultsOnly, Category = "Test")
	int32 TestSeed = 0;

	/** Si le niveau n'a pas de lumière directionnelle : poser sol, soleil et ciel. */
	UPROPERTY(EditDefaultsOnly, Category = "Test")
	bool bSpawnEnvironmentIfMissing = true;

private:
	UWorldMapDefinition* BuildTestMap(UObject* Outer) const;
	UFactionDefinition* BuildTestFaction(UObject* Outer) const;
	UQuestTemplate* BuildRetrieveTemplate(UObject* Outer) const;
	UQuestTemplate* BuildRescueTemplate(UObject* Outer) const;
	UQuestTemplate* BuildSlayTemplate(UObject* Outer) const;
	/** Récompenses communes aux modèles de test. */
	static void SetTestRewards(UQuestTemplate& Template);
	void SpawnEnvironment();
	AWayfarerNPC* SpawnQuestGiver(const TArray<UQuestTemplate*>& Templates);
};
