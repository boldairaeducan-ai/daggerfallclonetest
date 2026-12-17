#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "WayfarerTestGameMode.generated.h"

class AShapedDungeonGenerator;
class AWayfarerNPC;
class UDungeonKit;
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
 * Pas de voyage ni de combat dans ce mode : l'objet apparaît aussi près du PNJ. Commandes console :
 * - TestDungeon [Seed] : génère le donjon de la quête en cours (kit de test construit en code, sous la
 *   carte) et y téléporte le joueur ; la cible de la quête y est posée. Sans quête : donjon au hasard.
 * - TestLeaveDungeon : retour à la surface, le donjon est détruit.
 * - TestObjectiveDone : objectif des quêtes en cours atteint (élimination : pas encore de combat).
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

	/**
	 * Console : génère le donjon de la première quête en cours qui en vise un (sa seed, sa salle
	 * d'objectif, sa difficulté), avec le kit de test, et y téléporte le joueur. Seed non nulle :
	 * l'impose (sans quête, donjon au hasard avec une salle d'objectif générique).
	 */
	UFUNCTION(Exec)
	void TestDungeon(int32 Seed = 0);

	/** Console : quitte le donjon de test (retour où l'on était) et le détruit. */
	UFUNCTION(Exec)
	void TestLeaveDungeon();

protected:
	/** Seed de la partie de test. 0 : différente à chaque lancement. */
	UPROPERTY(EditDefaultsOnly, Category = "Test")
	int32 TestSeed = 0;

	/** Si le niveau n'a pas de lumière directionnelle : poser sol, soleil et ciel. */
	UPROPERTY(EditDefaultsOnly, Category = "Test")
	bool bSpawnEnvironmentIfMissing = true;

	/** Où générer le donjon de test : sous la carte. */
	UPROPERTY(EditDefaultsOnly, Category = "Test")
	FVector TestDungeonOrigin = FVector(0.0, 0.0, -10000.0);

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

	/** Kit de test (WayfarerTestDungeon), construit au premier TestDungeon. */
	UPROPERTY(Transient)
	TObjectPtr<UDungeonKit> TestDungeonKit;

	UPROPERTY(Transient)
	TObjectPtr<AShapedDungeonGenerator> TestDungeonGenerator;

	/** Où était le joueur avant TestDungeon. */
	FTransform TestDungeonReturn;
	FRotator TestDungeonReturnRotation;
};
