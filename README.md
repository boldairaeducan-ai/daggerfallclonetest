# Wayfarer — RPG procédural en monde ouvert (Unreal Engine 5)

Prototype d'un RPG en vue à la première personne, **inspiré des mécaniques** des grands RPG
procéduraux des années 90 : monde immense généré, donjons labyrinthiques, compétences qui
progressent à l'usage, réputation entre factions, quêtes à durée limitée.

L'univers, les noms et les assets sont **originaux** : ce dépôt ne contient et n'utilise
aucun contenu d'un jeu existant.

> État : **squelette C++**. Le code pose l'architecture des systèmes ; il reste à créer
> les assets (modules de donjon, factions, classes, quêtes, Blueprints) dans l'éditeur.
> Le code n'a pas encore été compilé : attendez-vous à quelques corrections à la première compilation.

---

## Démarrage

1. **Unreal Engine 5.5+** (changer `EngineAssociation` dans `Wayfarer.uproject` si besoin,
   ou clic droit sur le `.uproject` → *Switch Unreal Engine version*).
2. `git lfs install` (les `.uasset` / `.umap` passent par Git LFS, voir `.gitattributes`).
3. Clic droit sur `Wayfarer.uproject` → *Generate Visual Studio project files*, puis compiler
   la cible `WayfarerEditor` (Development Editor).
4. Plugins activés : Gameplay Abilities, Enhanced Input, PCG.

## Principe directeur

**Tout ce qui est généré dérive d'une seed ; tout ce que le joueur modifie est stocké à part.**

- Jamais de `FMath::Rand()` dans la génération : chaque élément tire son `FRandomStream`
  de `FRPGSeed::MakeStream(seed, cellule, sel)`.
- Chaque entité générée a un identifiant stable (`FRPGSeed::MakeStableId`).
- La sauvegarde contient la seed + les modifications (`UWorldDeltaSubsystem`), pas le monde.

## Modules

| Module | Rôle | Classes principales |
|---|---|---|
| `RPGCore` | Personnage : attributs (GAS), compétences, classes, seeds, interface de sauvegarde | `URPGAttributeSet`, `USkillComponent`, `URPGClassDefinition`, `ARPGCharacterBase`, `URPGGameplayAbility`, `FRPGSeed`, `IRPGSaveable` |
| `RPGWorld` | Monde vivant : horloge, factions, réputation, justice | `UGameTimeSubsystem`, `UFactionDefinition`, `UReputationSubsystem`, `UJusticeSubsystem` |
| `RPGWorldGen` | Génération du monde : relief, biomes, régions, lieux, routes ; streaming de cellules | `UWorldGenSubsystem`, `AWorldCellStreamer`, `AWorldCellActor`, `FProceduralNameGenerator` |
| `RPGDungeonGen` | Donjons : graphe logique (clés/serrures) + placement de modules par backtracking | `FDungeonGraph`, `FDungeonLayoutSolver`, `URoomModule`, `ADungeonGenerator` |
| `RPGQuests` | Quêtes à emplacements, échéances, récompenses | `UQuestTemplate`, `UQuestSubsystem` |
| `RPGSave` | Sauvegarde SaveGame + modifications du monde | `URPGSaveSubsystem`, `UWorldDeltaSubsystem`, `UPersistentIdComponent` |
| `Wayfarer` | Module de jeu : joueur FPS, GameMode, GameInstance | `AWayfarerCharacter`, `AWayfarerGameMode`, `UWayfarerGameInstance` |

Dépendances : `RPGCore` ← `RPGWorld`, `RPGWorldGen`, `RPGDungeonGen`, `RPGSave` ← `RPGQuests` ← `Wayfarer`.

## Les systèmes en bref

### Compétences (RPGCore)
- 19 compétences en tags natifs (`Skill.Combat.Blade`, `Skill.Stealth.Lockpicking`...).
- `USkillComponent::NotifySkillUsed(Skill, Weight)` à chaque action réussie.
- Gain = poids × taux × catégorie (majeure/mineure/autre) ÷ (difficulté de classe × (1 + niveau × falloff)).
- Anti-grind : une même compétence utilisée en rafale (< 2 s) ne rapporte que 10 %.
- 10 montées de compétences majeures/mineures = 1 niveau de personnage.
- Une classe avec beaucoup d'avantages progresse plus lentement (`GetDifficultyMultiplier`).

### Monde (RPGWorldGen)
- Grille 256 × 256 cellules de 500 m (128 km de côté), réglable.
- Relief en bruit de Perlin fractal + atténuation vers les bords → continent.
- Biomes selon altitude, humidité, latitude.
- Régions par Voronoï bruité, rattachées à des factions régionales.
- Lieux : capitale, villes, villages, temples, donjons ; routes par arbre couvrant minimal.
- `AWorldCellStreamer` (à poser dans le niveau extérieur) crée/détruit les `AWorldCellActor`
  autour du joueur. Construisez le contenu des cellules dans un Blueprint enfant
  (idéalement avec un `PCGComponent` en *Generate at Runtime*).

### Donjons (RPGDungeonGen)
1. **Graphe** : chemin principal entrée → objectif, serrures, branche-clé toujours *avant*
   sa serrure, branches optionnelles (trésors, culs-de-sac).
2. **Placement** : modules faits main (`URoomModule` = Level Instance + Bounds + sockets),
   rotations par quarts de tour, rejet des chevauchements, retour en arrière.
3. **Spawn** : Level Instances, bouchons sur les ouvertures libres, portes verrouillées
   (tag `Lock_<id>`), événement `OnRoomPlaced` pour clés, trésors et ennemis.

Kit minimal conseillé pour que le placement réussisse : 1 entrée, 2–3 couloirs droits,
coudes gauche/droite, une jonction en T, une en croix, quelques salles, une salle d'objectif,
une salle au trésor.

### Quêtes (RPGQuests)
Un `UQuestTemplate` décrit des emplacements (`Person`, `Location`, `Item`) et des textes
avec `{Giver}`, `{Deadline}` et le nom de chaque emplacement. `OfferQuest` les remplit
avec le monde généré, calcule l'échéance selon la distance ; l'échec à l'échéance est
automatique (via l'horloge). `GetObjectiveTagsForLocation` indique au générateur de donjon
quelle salle d'objectif placer (ex. `Room.Prison`).

### Sauvegarde (RPGSave)
- Seules les propriétés `UPROPERTY(SaveGame)` sont écrites.
- Sous-systèmes et composants du joueur implémentent `IRPGSaveable`.
- Chargement : `ReadSave` → ouvrir le niveau renvoyé → `ApplyPendingSave`.

## Données à créer dans l'éditeur

| Asset | Classe | Dossier (scanné par l'Asset Manager) |
|---|---|---|
| Classes de personnage | `RPGClassDefinition` | `/Game/Data/Classes` |
| Factions | `FactionDefinition` | `/Game/Data/Factions` |
| Modules de donjon | `RoomModule` | `/Game/Data/Dungeons` |
| Modèles de quêtes | `QuestTemplate` | `/Game/Data/Quests` |

Plus : un Blueprint enfant de `AWayfarerCharacter` avec les Input Actions, un Blueprint
enfant de `UWayfarerGameInstance` (référencé dans *Project Settings → Maps & Modes*),
un Blueprint de `AWorldCellActor`.

## Feuille de route

1. **Prototype vertical** : compiler, un kit de modules de donjon, un donjon jouable.
2. Création de personnage (UI) + premières abilities (attaque, sort, crochetage).
3. Monde : contenu des cellules (PCG), villes générées, voyage rapide.
4. Quêtes + réputation branchées sur des PNJ.
5. Économie, logement, justice en jeu, maladies...

Pistes techniques notées en `TODO` dans le code : boucles dans les donjons, tracé des
routes par A*, événement de mort, temps de trajet selon les routes et biomes.
