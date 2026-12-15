#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "RPGSeed.generated.h"

/**
 * Hachage déterministe pour la génération procédurale.
 *
 * Règle d'or : ne jamais utiliser FMath::Rand() pendant la génération.
 * Chaque élément (cellule, donjon, PNJ...) tire son propre FRandomStream
 * dérivé de la seed du monde : le résultat ne dépend pas de l'ordre d'exploration.
 *
 * Le mélangeur est écrit à la main (finaliseur Murmur3) plutôt que GetTypeHash,
 * pour rester stable entre versions du moteur et plateformes.
 */
struct RPGCORE_API FRPGSeed
{
	static uint32 Mix(uint32 H);
	static uint32 Hash(int32 WorldSeed, FIntPoint Cell, uint32 Salt);
	static FRandomStream MakeStream(int32 WorldSeed, FIntPoint Cell, uint32 Salt);

	/** Identifiant stable d'une entité générée : identique à chaque régénération. */
	static FGuid MakeStableId(int32 WorldSeed, FIntPoint Cell, uint32 Salt, uint32 Index);
};

UCLASS()
class RPGCORE_API URPGSeedLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "RPG|Seed")
	static FRandomStream MakeSeededStream(int32 WorldSeed, FIntPoint Cell, int32 Salt);

	UFUNCTION(BlueprintPure, Category = "RPG|Seed")
	static FGuid MakeStableId(int32 WorldSeed, FIntPoint Cell, int32 Salt, int32 Index);
};
