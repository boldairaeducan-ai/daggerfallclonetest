#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "WorldMapTypes.generated.h"

class UDungeonTheme;
class ULocationGenerator;

UENUM(BlueprintType)
enum class EBiome : uint8
{
	Plains,
	Forest,
	Hills,
	Mountains,
	Swamp,
	Desert,
	Coast,
	Tundra
};

UENUM(BlueprintType)
enum class ELocationType : uint8
{
	City,
	Town,
	Village,
	Temple,
	Dungeon,
	/** Zone naturelle nommée : forêt, col, lac... */
	Wilderness,
	/** Point d'intérêt : ruines, pierre levée, camp. */
	Landmark
};

/** Visibilité de départ d'un lieu, choisie à la main dans la carte. */
UENUM(BlueprintType)
enum class EMapVisibility : uint8
{
	/** Visible et accessible dès le début. C'est le cas de la majorité des lieux. */
	Known,
	/** Sous le brouillard : il faut une rumeur, une quête ou l'exploration pour le révéler. */
	Hidden
};

/** Ce que le joueur sait d'un lieu, pendant la partie. L'ordre compte : on ne redescend jamais. */
UENUM(BlueprintType)
enum class ELocationKnowledge : uint8
{
	/** Invisible sur la carte. */
	Unknown,
	/** Zone approximative sur la carte. Y voyager génère les environs : il faut trouver l'entrée. */
	Rumored,
	/** Marqueur exact, voyage direct. */
	Known,
	Visited
};

UENUM(BlueprintType)
enum class ERouteType : uint8
{
	Road,
	Trail,
	SeaRoute
};

USTRUCT(BlueprintType)
struct RPGWORLDMAP_API FMapRegionDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Region")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Region")
	FText Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Region", meta = (Categories = "Faction"))
	FGameplayTag Faction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Region")
	EBiome DefaultBiome = EBiome::Plains;

	/**
	 * Région visible dès le début (le cas normal). Sinon, elle reste sous le brouillard
	 * jusqu'à ce qu'un de ses lieux soit révélé : à réserver aux contrées lointaines.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Region")
	bool bStartsRevealed = true;

	/** Probabilité d'une rencontre par tranche de 6 h de voyage dans la région. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Region", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float EncounterChancePer6h = 0.15f;

	/** Contour de la région sur la carte, en km. Sert à l'affichage et à trouver la région d'un point. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Region")
	TArray<FVector2D> Outline;
};

/** Un lieu de la carte, placé à la main. Son contenu est généré à l'arrivée. */
USTRUCT(BlueprintType)
struct RPGWORLDMAP_API FMapLocationDef
{
	GENERATED_BODY()

	/** Identifiant stable : clé des quêtes, de la sauvegarde et de la seed du lieu. Ne pas renommer après sortie. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Location")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Location")
	FText Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Location")
	ELocationType Type = ELocationType::Village;

	/** Position sur la carte, en km depuis le coin haut-gauche. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Location")
	FVector2D MapPosition = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Location")
	FName Region;

	/** Vrai : biome par défaut de la région. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Location")
	bool bUseRegionBiome = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Location", meta = (EditCondition = "!bUseRegionBiome"))
	EBiome Biome = EBiome::Plains;

	/** Faction qui contrôle le lieu. Vide : celle de la région. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Location", meta = (Categories = "Faction"))
	FGameplayTag Faction;

	/** 1 (hameau, petite grotte) à 5 (capitale, grand donjon). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Location", meta = (ClampMin = 1, ClampMax = 5))
	int32 Size = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Location")
	EMapVisibility Visibility = EMapVisibility::Known;

	/** Port : point de départ et d'arrivée des voyages en bateau. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Location")
	bool bIsPort = false;

	/** Tags libres lus par les générateurs (ex. Location.Walled, Location.Haunted). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Location")
	FGameplayTagContainer Tags;

	/** Donjon : familles de créatures et styles de salles. Vide : tiré selon le biome (UDungeonSiteGenerator). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Location", meta = (EditCondition = "Type == ELocationType::Dungeon"))
	TSoftObjectPtr<UDungeonTheme> DungeonTheme;

	/** Lieu fait main (capitale, lieu de scénario) : ce niveau est chargé tel quel, sans génération. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Location")
	TSoftObjectPtr<UWorld> HandcraftedLevel;

	/** Générateur propre à ce lieu. Vide : celui du type, dans ULocationGeneratorSet. */
	UPROPERTY(EditAnywhere, Instanced, BlueprintReadOnly, Category = "Location")
	TObjectPtr<ULocationGenerator> GeneratorOverride;
};

USTRUCT(BlueprintType)
struct RPGWORLDMAP_API FMapRouteDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Route")
	FName From;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Route")
	FName To;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Route")
	ERouteType Type = ERouteType::Road;
};

/**
 * Tout ce qu'un générateur sait du lieu à construire.
 * Sauvegardé : après un chargement, le même lieu est reconstruit à l'identique.
 */
/**
 * Danger supplémentaire d'un lieu, imposé de l'extérieur (difficulté des quêtes qui le visent).
 * Rempli via ULocationSubsystem::OnBuildContext ; utilisé par UDungeonSiteGenerator.
 */
USTRUCT(BlueprintType)
struct RPGWORLDMAP_API FLocationDanger
{
	GENERATED_BODY()

	/** Ajouté au niveau du joueur pour choisir les monstres. */
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Danger")
	int32 LevelBonus = 0;

	/** Ajouté à la taille du lieu : chemin principal plus long, plus de branches. */
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Danger")
	int32 SizeBonus = 0;

	/** Chance qu'une salle ordinaire abrite aussi une élite. */
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Danger", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float RoomEliteChance = 0.f;

	/** Groupes de gardes en plus dans la salle d'objectif. */
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Danger", meta = (ClampMin = 0))
	int32 ExtraObjectiveGuardGroups = 0;

	/** Un boss dans la salle d'objectif, même si le générateur n'en prévoit pas. */
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Danger")
	bool bForceBoss = false;

	/** Pas d'élite devant les trésors. */
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Danger")
	bool bNoTreasureElite = false;
};

USTRUCT(BlueprintType)
struct RPGWORLDMAP_API FLocationContext
{
	GENERATED_BODY()

	/** None pour un lieu de rencontre (voyage interrompu). */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Location")
	FName LocationId;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Location")
	FText DisplayName;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Location")
	ELocationType Type = ELocationType::Wilderness;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Location")
	EBiome Biome = EBiome::Plains;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Location")
	FName RegionId;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Location")
	FGameplayTag Faction;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Location")
	int32 Size = 1;

	/** Toute la génération du lieu dérive de cette seed. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Location")
	int32 Seed = 0;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Location")
	FVector2D MapPosition = FVector2D::ZeroVector;

	/** Lieu de rencontre pendant un voyage : temporaire, ses modifications sont oubliées en repartant. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Location")
	bool bIsEncounter = false;

	/** Le joueur fouille les environs d'un lieu seulement connu par rumeur : l'entrée est cachée dans la zone. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Location")
	FName HiddenSiteId;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Location")
	FGameplayTagContainer LocationTags;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Location")
	TSoftObjectPtr<UDungeonTheme> DungeonTheme;

	/** Salles d'objectif exigées par les quêtes actives (remplies via ULocationSubsystem::OnBuildContext). */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Location")
	FGameplayTagContainer ObjectiveTags;

	/** Danger imposé par les quêtes actives (remplies via ULocationSubsystem::OnBuildContext). */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Location")
	FLocationDanger Danger;

	/** Portée des modifications du joueur dans UWorldDeltaSubsystem. */
	FName GetDeltaScope() const;
};

/** Ce que le générateur renvoie. */
USTRUCT(BlueprintType)
struct RPGWORLDMAP_API FLocationBuildResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "Location")
	FTransform PlayerStart;

	/** Zone jouable. En sortir propose de revenir à la carte. */
	UPROPERTY(BlueprintReadWrite, Category = "Location")
	FBox PlayableBounds = FBox(ForceInit);
};
