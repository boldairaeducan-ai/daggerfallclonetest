# Wayfarer — RPG procédural en monde ouvert (Unreal Engine 5)

Prototype d'un RPG en vue à la première personne, **inspiré des mécaniques** des grands RPG
procéduraux des années 90 : voyage sur une grande carte, lieux générés à l'arrivée, donjons
labyrinthiques, compétences qui progressent à l'usage, réputation entre factions, quêtes à durée limitée.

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

**La carte est fixe ; le contenu des lieux est généré à l'arrivée, à partir d'une seed ;
tout ce que le joueur modifie est stocké à part.**

- Pas de monde continu : le joueur choisit une destination sur la carte, le trajet est simulé
  (temps, coût, rencontres), puis le lieu est construit dans un niveau générique.
- Jamais de `FMath::Rand()` dans la génération : chaque lieu tire ses `FRandomStream`
  de la seed de la partie et de l'identifiant du lieu (`FRPGSeed`).
- Chaque entité générée a un identifiant stable (`FRPGSeed::MakeStableId`).
- La sauvegarde contient la seed, le brouillard et les modifications rangées par lieu
  (`UWorldDeltaSubsystem`), pas le contenu des lieux.

## Modules

| Module | Rôle | Classes principales |
|---|---|---|
| `RPGCore` | Personnage : attributs (GAS), compétences, classes, seeds, interface de sauvegarde | `URPGAttributeSet`, `USkillComponent`, `URPGClassDefinition`, `ARPGCharacterBase`, `URPGGameplayAbility`, `FRPGSeed`, `IRPGSaveable` |
| `RPGWorld` | Monde vivant : horloge, factions, réputation, justice | `UGameTimeSubsystem`, `UFactionDefinition`, `UReputationSubsystem`, `UJusticeSubsystem` |
| `RPGBestiary` | Créatures par familles, thèmes de donjon, choix cohérent des monstres | `UCreatureDefinition`, `UDungeonTheme`, `UBestiarySubsystem` |
| `RPGDungeonGen` | Donjons : graphe logique (clés/serrures) + placement de modules par backtracking | `FDungeonGraph`, `FDungeonLayoutSolver`, `URoomModule`, `ADungeonGenerator` |
| `RPGQuests` | Quêtes à emplacements, échéances, récompenses | `UQuestTemplate`, `UQuestSubsystem` |
| `RPGSave` | Sauvegarde SaveGame + modifications du monde | `URPGSaveSubsystem`, `UWorldDeltaSubsystem`, `UPersistentIdComponent` |
| `RPGWorldMap` | Carte fixe, brouillard, voyage simulé, génération des lieux à l'arrivée | `UWorldMapDefinition`, `UWorldMapSubsystem`, `UTravelSubsystem`, `ULocationSubsystem`, `USettlementGenerator`, `UWildernessGenerator`, `UDungeonSiteGenerator` |
| `Wayfarer` | Module de jeu : joueur FPS, GameMode, GameInstance | `AWayfarerCharacter`, `AWayfarerGameMode`, `UWayfarerGameInstance` |

Dépendances : `RPGCore` ← `RPGWorld`, `RPGBestiary` ← `RPGDungeonGen`, `RPGSave` ← `RPGWorldMap` ← `RPGQuests` ← `Wayfarer`.

## Les systèmes en bref

### Compétences (RPGCore)
- 19 compétences en tags natifs (`Skill.Combat.Blade`, `Skill.Stealth.Lockpicking`...).
- `USkillComponent::NotifySkillUsed(Skill, Weight)` à chaque action réussie.
- Gain = poids × taux × catégorie (majeure/mineure/autre) ÷ (difficulté de classe × (1 + niveau × falloff)).
- Anti-grind : une même compétence utilisée en rafale (< 2 s) ne rapporte que 10 %.
- 10 montées de compétences majeures/mineures = 1 niveau de personnage.
- Une classe avec beaucoup d'avantages progresse plus lentement (`GetDifficultyMultiplier`).

### Carte et voyage (RPGWorldMap)
- **Carte fixe** (`UWorldMapDefinition`, faite à la main) : régions (faction, biome, contour,
  taux de rencontre), lieux (Id stable, type, position en km, taille 1–5, port, tags),
  routes (route, sentier, route maritime). La validation de l'asset signale les erreurs.
- **Brouillard léger** : la majorité des lieux sont visibles dès le départ. Seuls les lieux
  marqués `Hidden` (et les régions `bStartsRevealed = false`) sont cachés. Ils se révèlent :
  - par une rumeur (`PickRumor` + `RevealLocation(Id, true)`) : zone approximative ; y voyager
    génère les environs, et l'entrée (`ALocationEntrance`) est à trouver ;
  - par une quête : le lieu visé apparaît à l'acceptation (exact ou rumeur, selon le modèle) ;
  - en tombant sur l'entrée pendant l'exploration.
- **Voyage** (`UTravelSubsystem`) : plus court chemin sur les routes connues, raccourcis hors
  route plus lents selon le biome ; à pied, à cheval ou en bateau (de port à port) ;
  camping ou auberges (payant, moins de rencontres) ; option prudente. Le plan donne durée,
  nuits, coût et risque. Le trajet avance l'horloge et tire les rencontres par tranches de 6 h :
  une rencontre dépose le joueur dans une zone générée au point d'arrêt, puis il reprend la route.
- **Arrivée** (`ULocationSubsystem`) : ouvre `L_Location` (ou le niveau fait main du lieu),
  puis le générateur du type construit le lieu :
  - `USettlementGenerator` : damier d'îlots autour d'une place, bâtiments obligatoires
    (auberge, marchands, temple...) près du centre, maisons ensuite ; villages clairsemés,
    villes à remparts ;
  - `UWildernessGenerator` : végétation et rochers en instances (HISM) selon le biome,
    rencontre éventuelle, entrée d'un lieu caché ;
  - `UDungeonSiteGenerator` : petit extérieur + entrée ; l'intérieur (`ADungeonGenerator`)
    est généré sous la zone, avec la salle d'objectif des quêtes en cours.
- Sortir de la zone (`ALocationBoundary`) déclenche `OnLeaveRequested` : l'UI ouvre la carte,
  puis `ULocationSubsystem::TravelTo(Plan)`.

### Bestiaire et thèmes (RPGBestiary)
Un donjon n'est pas peuplé au hasard : son **thème** dit qui y vit.
- Chaque créature (`UCreatureDefinition`) a une **famille** en tag hiérarchique
  (`Creature.Undead.Skeleton`), un rang (sbire, élite, boss), une plage de niveaux,
  une taille de groupe et une rareté.
- Un thème (`UDungeonTheme`, ex. *Nécropole*) donne une famille **majoritaire**
  (`Creature.Undead`, 75 % des groupes), des familles **secondaires** liées
  (`Creature.Cultist`) et des familles de **remplissage** génériques
  (`Creature.Vermin`, `Creature.Beast.Scavenger`).
- Pour chaque groupe : famille tirée au bon niveau → autre famille du thème au bon niveau →
  remplissage au bon niveau → famille du thème au niveau le plus proche. Le remplissage ne sert
  donc que si le thème n'a rien d'adapté au joueur, et la cohérence passe avant l'équilibrage.
- Niveau visé : celui du joueur à la **première visite** (figé ensuite), + décalage du thème,
  + bonus de profondeur, + bonus de boss. Le journal indique combien de créatures viennent du
  thème, du remplissage ou d'un niveau inadapté, pour équilibrer le bestiaire.
- Placement : sbires dans les salles et parfois les couloirs, une élite devant le trésor,
  un boss et sa garde dans la salle d'objectif, sur les `SpawnPoints` des modules.
- Le thème choisit aussi les salles : `AllowedRoomStyles` (`Room.Style.Crypt`...) écarte
  les modules d'un autre style ; les modules sans style restent partout.
- Thème d'un donjon : fixé sur la carte, ou tiré selon le biome parmi les `DefaultThemes`
  du générateur de donjons.

### Donjons (RPGDungeonGen)
1. **Graphe** : chemin principal entrée → objectif, serrures, branche-clé toujours *avant*
   sa serrure, branches optionnelles (trésors, culs-de-sac).
2. **Placement** : modules faits main (`URoomModule` = Level Instance + Bounds + sockets),
   rotations par quarts de tour, rejet des chevauchements, retour en arrière.
3. **Spawn** : Level Instances, bouchons sur les ouvertures libres, portes verrouillées
   (tag `Lock_<id>`), événement `OnRoomPlaced` pour clés, trésors et décor.
4. **Peuplement** : plan déterministe selon le thème, créatures posées une fois les salles chargées
   (tag GUID stable : une créature tuée le reste).

Kit minimal conseillé pour que le placement réussisse : 1 entrée, 2–3 couloirs droits,
coudes gauche/droite, une jonction en T, une en croix, quelques salles, une salle d'objectif,
une salle au trésor.

### Quêtes (RPGQuests)
Un `UQuestTemplate` décrit des emplacements (`Person`, `Location`, `Item`) et des textes
avec `{Giver}`, `{Deadline}` et le nom de chaque emplacement. `OfferQuest` les remplit
avec les lieux de la carte (connus ou non : la quête les révèle), calcule l'échéance selon le
temps de trajet ; l'échec à l'échéance est automatique (via l'horloge). Les tags d'objectif
(ex. `Room.Prison`) sont ajoutés au contexte du lieu visé : le donjon place la bonne salle.

### Sauvegarde (RPGSave)
- Seules les propriétés `UPROPERTY(SaveGame)` sont écrites.
- Sous-systèmes et composants du joueur implémentent `IRPGSaveable`.
- Modifications du joueur rangées par lieu ; celles d'un lieu de rencontre sont oubliées.
- Chargement : `ReadSave` → ouvrir le niveau renvoyé ; le GameMode applique la sauvegarde
  puis reconstruit le lieu.

## Données à créer dans l'éditeur

| Asset | Classe | Dossier (scanné par l'Asset Manager) |
|---|---|---|
| Classes de personnage | `RPGClassDefinition` | `/Game/Data/Classes` |
| Factions | `FactionDefinition` | `/Game/Data/Factions` |
| Modules de donjon | `RoomModule` | `/Game/Data/Dungeons` |
| Créatures | `CreatureDefinition` | `/Game/Data/Creatures` |
| Thèmes de donjon | `DungeonTheme` | `/Game/Data/DungeonThemes` |
| Modèles de quêtes | `QuestTemplate` | `/Game/Data/Quests` |
| Carte du monde | `WorldMapDefinition` | `/Game/Data/World/DA_WorldMap` (DefaultGame.ini) |
| Générateurs de lieux | `LocationGeneratorSet` | `/Game/Data/World/DA_LocationGenerators` (DefaultGame.ini) |

Plus :
- `/Game/Maps/L_Location` : niveau vide (ciel, lumière, post-process, NavMeshBoundsVolume large) ;
- un Blueprint enfant de `AWayfarerCharacter` avec les Input Actions ;
- des Blueprints de bâtiments (façade vers +X), d'entrée de donjon (`ADungeonEntrance`),
  d'entrée cachée (`ALocationEntrance`), et un `ADungeonGenerator` avec sa bibliothèque de modules ;
- l'UI de la carte : afficher `GetVisibleLocations`, demander `PlanTravel`, appeler `TravelTo`.

## Feuille de route

1. **Prototype vertical** : compiler, un kit de modules de donjon, un donjon jouable.
2. Création de personnage (UI) + premières abilities (attaque, sort, crochetage).
3. Carte : une première région, l'UI de voyage, un kit de bâtiments pour les villages.
4. Quêtes + réputation branchées sur des PNJ.
5. Économie, logement, justice en jeu, maladies...

Pistes techniques : boucles dans les donjons, routes en polylignes sur la carte, une salle
d'objectif par quête quand plusieurs visent le même donjon, intérieurs des bâtiments,
événement de mort.
