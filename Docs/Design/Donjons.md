# Génération des donjons

Ce document décrit comment un donjon est construit à partir de salles faites à la main
(les *prefabs*), comment ces prefabs sont rangés, et comment l'algorithme garantit
qu'on peut aller de l'entrée jusqu'à l'objet ou l'ennemi de quête.

Il part du code existant (`RPGDungeonGen`) : graphe logique, placement par retour en arrière,
Level Instances. Les écarts avec ce code sont listés au § 9.

---

## 1. Règles de base

| Règle | Conséquence |
|---|---|
| **Une quête par donjon.** Un donjon visé par une quête active ne peut pas en recevoir une autre. | Le donjon a une seule salle d'objectif, avec la difficulté de sa quête. |
| Le **type de donjon** (crypte, grotte, fort, mine…) choisit un **kit** de prefabs. | Une crypte n'utilise que des salles de crypte, plus les pièces génériques. |
| L'**entrée** est posée **au hasard sur un mur de couloir**, pas dans une salle dédiée. | Deux visites d'un même type de donjon ne commencent pas par la même pièce. |
| Le chemin **entrée → cible de quête** est **validé** avant que le joueur entre. | Un donjon sans chemin valide est rejeté et regénéré avec un autre essai. |
| Même lieu + même quête = **même donjon**. | Tout dérive de la seed du lieu et de l'identifiant de la quête. |

---

## 2. Les prefabs

### 2.1 Un prefab = un niveau + une fiche

Chaque pièce du kit est faite de deux assets :

- **`LI_…`** : un niveau (*Level Instance*) qui contient la géométrie, l'éclairage et le décor.
- **`DM_…`** : la fiche `URoomModule` (*Data Asset*) que lit l'algorithme : dimensions,
  ouvertures, emplacements de créatures, emplacements d'objectif, tags.

Le niveau est chargé en jeu. La fiche ne sert qu'au calcul, sans charger le niveau.

### 2.2 Catégories de pièces

Chaque fiche porte un tag de catégorie `Room.Kind.*`. L'algorithme demande une catégorie,
puis tire une pièce parmi celles du kit.

| Catégorie | Tag | Ouvertures | Rôle |
|---|---|---|---|
| Couloir droit | `Room.Kind.Corridor` | 2 opposées | Relie deux pièces |
| Coude | `Room.Kind.Corridor` + `Room.Shape.Corner` | 2 à 90° | Change de direction |
| Jonction en T | `Room.Kind.Junction` | 3 | Départ d'une branche |
| Carrefour | `Room.Kind.Junction` | 4 | Départ de deux branches |
| Escalier, puits | `Room.Kind.Stairs` | 2 à des hauteurs différentes | Change d'étage |
| Salle | `Room.Kind.Room` + `Room.Size.Small/Medium/Large` | 1 à 4 | Combat, exploration |
| Salle d'objectif | `Room.Function.Objective` + type de quête | 1 ou 2 | Cible de quête |
| Salle au trésor | `Room.Function.Treasure` | 1 | Fin de branche |
| Salle de clé | `Room.Function.Key` | 1 ou 2 | Fin de branche-clé |
| Pièce d'entrée | `Room.Function.Entrance` | 1 (de type `Entry`) | Escalier vers la surface, posé sur un mur de couloir |
| Bouchon | (classe d'acteur) | — | Ferme une ouverture inutilisée |
| Porte verrouillée | (classe d'acteur) | — | Posée sur un passage à clé |

Types de salle d'objectif selon la quête :

| Quête | Tag de salle | Cible posée sur l'emplacement d'objectif |
|---|---|---|
| Retrouver un objet | `Room.Objective.Relic` | L'objet de quête |
| Éliminer une cible | `Room.Objective.Lair` | L'ennemi de quête et sa garde |
| Sauvetage | `Room.Objective.Prison` | Le captif |

### 2.3 Grille et ouvertures

Les pièces s'emboîtent sur une grille. Sans grille commune, deux pièces s'emboîtent mal,
ou se chevauchent d'un centimètre et sont rejetées.

- **Cellule de 4 m** (400 unités) au sol et **étage de 4 m** de haut.
- Les dimensions d'une pièce sont des **multiples de 4 m**. Exemple : couloir de 4 × 8 m,
  salle de 12 × 12 m.
- Le **pivot** est au sol, au coin de la cellule (0, 0). Les rotations se font par quarts de
  tour, donc les dimensions restent alignées sur les axes.
- Une **ouverture** (*socket*) est au **milieu d'un côté de cellule**, au sol, et tournée vers
  l'extérieur.
- Types d'ouverture : deux ouvertures se connectent seulement si elles ont le même type.

| Type | Largeur | Usage |
|---|---|---|
| `Door` | 2 m | Cas général : couloirs et salles |
| `Wide` | 4 m | Grandes salles, galeries, cavernes |
| `Entry` | 2 m | Emplacement possible de l'entrée, sur un mur de couloir uniquement |
| `Hatch` | 2 m | Trappe au plafond ou au sol (`Direction` = `Up` / `Down`), au centre d'une cellule |
| `Shaft` | 4 m | Puits : toute la cellule, au plafond ou au sol |

Le générateur relie une ouverture `Down` à une ouverture `Up` de même type de la pièce du
dessous : on descend en tombant (un étage au plus), on monte en grimpant (compétence ou corde).
Une ouverture verticale inutilisée est fermée par `VerticalCapClass`. Règles complètes :
[Formes de pièces](RoomShapes.md), § 4.

Pour fabriquer la coque d'une pièce sans modéliser : `ADungeonRoomShape` (module
`RPGRoomShapes`), voir [Formes de pièces](RoomShapes.md).

### 2.4 Repères à poser dans le niveau

Le level designer ne saisit pas de coordonnées à la main. Il pose des **acteurs repères**
dans le niveau `LI_`, puis il clique sur **« Cuire la fiche »** dans le panneau de détails
du `DM_`. Ce bouton relit les repères et remplit la fiche.

| Repère | Ce qu'il donne à la fiche | Affichage |
|---|---|---|
| `ADungeonSocketMarker` (type, groupe) | Une ouverture : position, orientation, type, groupe | Flèche verte (orange pour `Entry`), étiquette « Door [0] » |
| `ADungeonSpawnMarker` | Un emplacement de créature ; dans une pièce d'entrée, le premier est l'arrivée du joueur | Flèche rouge |
| `ADungeonObjectiveMarker` (cible : `Item`, `Enemy`, `Captive`) | Un emplacement de cible de quête | Flèche jaune |
| `ADungeonBoundsVolume` (facultatif) | Les dimensions | Boîte cyan |

Les repères sont des acteurs d'éditeur : ils n'existent pas dans le jeu publié et restent
invisibles en jeu.

**Déroulé de la cuisson**

1. **Limites** : celles du volume s'il y en a un. Sinon, la boîte qui englobe la géométrie
   *avec collisions*, ce qui exclut lumières et décor. Elles sont arrondies à la grille de 4 m
   (au sol) et de 4 m de haut. Un arrondi de plus de 50 cm donne un avertissement : la
   géométrie n'est sans doute pas alignée, ou le pivot n'est pas au coin de la cellule.
2. **Ouvertures** : l'orientation est arrondie au quart de tour. Le repère doit être sur le
   bord vers lequel pointe sa flèche, au milieu d'un côté de cellule, et au sol d'un étage.
   Un écart de moins de 20 cm est corrigé et signalé. Au-delà, c'est une erreur.
3. **Emplacements** : position et orientation au sol, sans inclinaison.
4. **Écriture** : seulement s'il n'y a aucune erreur. Sinon la fiche reste inchangée.
5. **Contrôles de la fiche** : tag `Room.Kind.*` présent, nombre d'ouvertures d'un couloir (2)
   ou d'une jonction (3 ou plus), ouverture `Entry` et point d'arrivée dans une pièce
   d'entrée, emplacement d'objectif dans une salle d'objectif, ouvertures en double.
   Les mêmes contrôles tournent à l'enregistrement (`IsDataValid`).

Une fenêtre affiche le résumé, les erreurs, les avertissements et les corrections. Le
champ `LastBake` de la fiche garde la date et le résumé.

> Si le niveau range ses acteurs dans des fichiers séparés (*One File Per Actor*), ouvrez-le
> dans l'éditeur avant de cuire : sinon ses acteurs ne sont pas chargés. Sans volume de
> limites, il faut aussi que le niveau soit ouvert pour mesurer la géométrie.

### 2.5 Rangement

```
Content/Dungeons/
├── _Shared/                       pièces génériques, utilisables par tous les kits
│   ├── Corridors/                 LI_Shared_Corridor_Straight_1x2, DM_…
│   ├── Caps/                      BP_Cap_Door, BP_Cap_Wide, BP_Cap_Entry
│   ├── Doors/                     BP_LockedDoor_Iron
│   └── Entrances/                 LI_Shared_Entrance_Stairs, DM_…
├── Crypt/
│   ├── DK_Crypt                   le kit (UDungeonKit)
│   ├── Corridors/                 LI_Crypt_Corridor_Straight_1x2, LI_Crypt_Corridor_Corner_1x1
│   ├── Junctions/                 LI_Crypt_Junction_T_1x1, LI_Crypt_Junction_Cross_1x1
│   ├── Stairs/                    LI_Crypt_Stairs_Down_1x3
│   ├── Rooms/                     LI_Crypt_Room_Ossuary_3x3, LI_Crypt_Room_Chapel_3x4
│   ├── Special/                   LI_Crypt_Objective_Relic_3x3, LI_Crypt_Objective_Lair_4x4,
│   │                              LI_Crypt_Treasure_2x2, LI_Crypt_Key_2x2
│   ├── Entrances/                 LI_Crypt_Entrance_Stairs (variante propre au kit)
│   └── Materials/, Meshes/        assets propres au kit
├── Cave/
│   └── …                          même structure
└── Fort/
    └── …
```

Nommage : `<Préfixe>_<Kit>_<Catégorie>_<Variante>_<Largeur>x<Longueur>`, en cellules.
Le `LI_` et le `DM_` d'une pièce portent le même nom après le préfixe et sont dans le même
dossier. Les thèmes de créatures (`DT_`) restent dans `/Game/Data/DungeonThemes`.

### 2.6 Le kit (`UDungeonKit`)

Un kit regroupe les pièces d'un type de donjon et ses réglages de forme. Le kit porte un style
(`Room.Style.Crypt`) ; le thème de créatures (`UDungeonTheme`) liste les styles qu'il accepte
(`AllowedRoomStyles`). Le générateur de lieux (`UDungeonSiteGenerator::Kits`) prend un kit dont
le style convient : Nécropole → `Room.Style.Crypt` → Crypte.

| Champ | Exemple (Crypte) | Rôle |
|---|---|---|
| `Modules` | les `DM_` des dossiers du kit | Bouton « Collecter le dossier » : toutes les fiches du dossier du kit et de ses sous-dossiers |
| `IncludedKits` | `DK_Shared` | Ajoute les pièces d'autres kits (génériques) |
| `CorridorRatio` | 0,5 | Part de couloirs entre deux salles |
| `MaxBranchLength` | 3 | Longueur des branches |
| `StairsChance` | 0,15 | Chance de changer d'étage sur le chemin principal |
| `DropChance` | 0,2 | Chance d'une chute sur le chemin principal, avec boucle de retour par un escalier |
| `ClimbBranchChance` | 0,25 | Chance qu'une branche optionnelle soit un étage au-dessus (il faut grimper) |
| `MaxHiddenShortcuts`, `MinShortcutGain` | 2, 4 | Raccourcis cachés au plus, et pièces qu'un raccourci doit faire gagner |
| `SocketTypes` | `Door` | Types d'ouverture utilisés |
| `MinEntranceDistance` | 0,6 | Distance minimale entrée → objectif (part du chemin principal) |
| `SafeRadius` | 1 | Pièces sans créature autour de l'entrée |
| `SocketCapClass`, `EntryCapClass`, `LockedDoorClass` | `BP_Cap_Door`, `BP_Cap_Entry`, `BP_LockedDoor_Iron` | Acteurs posés sur les ouvertures (cherchés aussi dans les kits inclus) |
| `VerticalCapClass`, `VerticalPassageClass`, `HiddenPassageClass` | `BP_Cap_Slab`, `BP_Hatch`, `BP_SecretWall` | Dalle sur une trappe inutilisée ; trappe reliée (chute et escalade) ; passage secret d'un raccourci |

Les pièces d'entrée sont les pièces du kit qui portent `Room.Function.Entrance`.

Un kit de grotte aura plutôt `CorridorRatio` = 0,7, des ouvertures `Wide` et peu de jonctions
en croix. C'est le kit, et non le code, qui donne son caractère au donjon.

**Kit minimal** (vérifié par `IsDataValid` sur le kit) :

- un couloir droit, un coude, une jonction en T, un carrefour ;
- au moins deux couloirs avec une ouverture `Entry` sur un mur latéral ;
- deux salles de 2 à 4 ouvertures ;
- une salle d'objectif par type de quête que le kit accepte ;
- une salle au trésor et une salle de clé ;
- une pièce d'entrée.

### 2.7 Le kit de test, construit en code

Avant les vrais kits habillés, un kit de test (`WayfarerTestDungeon::BuildKit`, module `Wayfarer`)
fait tourner le générateur sans aucun asset : ses pièces sont des `UShapedRoomModule`
(RoomShapes.md, § 5), dont `AShapedDungeonGenerator` pose les coques grises.

| Pièce | Forme (cellules de 4 m) | Tags | Ouvertures |
|---|---|---|---|
| `DM_Test_CorridorShort` | 1 × 1 | `Kind.Corridor` | 2 portes en ligne, 2 `Entry` |
| `DM_Test_Corridor` | 2 × 1 | `Kind.Corridor` | 2 portes en ligne, 2 `Entry` |
| `DM_Test_CorridorLong` | 3 × 1 | `Kind.Corridor` | 2 portes en ligne, 2 `Entry` |
| `DM_Test_Corner` | 1 × 1 | `Kind.Corridor`, `Shape.Corner` | coude, 1 `Entry` |
| `DM_Test_JunctionT` | 1 × 1 | `Kind.Junction` | 3 portes, 1 `Entry` |
| `DM_Test_Crossroads` | 1 × 1 | `Kind.Junction` | 4 portes |
| `DM_Test_RoomSmall` | 2 × 2 | `Kind.Room`, `Size.Small` | 3 portes |
| `DM_Test_RoomMedium` | 3 × 3 | `Kind.Room`, `Size.Medium` | 4 portes |
| `DM_Test_RoomL` | 3 × 3 en L | `Kind.Room`, `Size.Medium` | 3 portes |
| `DM_Test_Treasure` | 2 × 2 | `Kind.Room`, `Function.Treasure` | 1 porte |
| `DM_Test_Entrance` | 1 × 1 | `Function.Entrance` | 1 `Entry` ; arrivée du joueur au centre |
| `DM_Test_Objective` | 3 × 3 | `Kind.Room`, `Function.Objective` | 2 portes ; emplacements Item, Captive, Enemy |
| `DM_Test_Prison` | 3 × 2 | `Function.Objective`, `Objective.Prison` | 2 portes ; captif au fond |
| `DM_Test_Lair` | 4 × 4 | `Function.Objective`, `Objective.Lair` | 2 portes ; cible au centre |

Pas de salle de clé (le donjon de test n'a pas de serrure : `LockCount` = 0), pas d'escalier ni de
trappe. Pas de thème non plus : aucune créature, donc pas de cible pour « Purger » tant que le
bestiaire n'a pas de données (la commande `TestObjectiveDone` la remplace).

Dans la carte test (`WayfarerTestGameMode`), la commande console **`TestDungeon`** génère le donjon
de la première quête en cours qui en vise un — sa seed (`LocationSeed`), sa salle d'objectif, sa
difficulté (`SizeBonus` allonge le chemin) — 100 m sous la carte, y téléporte le joueur et laisse
`UWayfarerQuestTargets::TrackDungeon` y poser l'objet ou le captif. `TestDungeon 1234` impose une
seed ; sans quête, le donjon a une salle d'objectif générique. **`TestLeaveDungeon`** ramène le
joueur où il était et détruit le donjon.

---

## 3. Vue d'ensemble de l'algorithme

```
Entrées : seed du lieu, taille, thème -> kit, quête (type d'objectif, difficulté)

 1. Kit         : pièces du kit + génériques, triées par catégorie et par nombre d'ouvertures
 2. Graphe      : arbre logique (chemin principal, chute, serrures, branches) -> FDungeonGraph
 3. Placement   : pièces posées dans l'espace, sans chevauchement, trappes et
                  boucle de retour comprises                                 -> FPlacedRoom[]
 4. Entrée      : choix d'une ouverture Entry sur un mur de couloir
 5. Raccourcis  : ouvertures libres qui se rejoignent -> passages secrets
 6. Cible       : choix de l'emplacement d'objectif dans la salle d'objectif
 7. Validation  : V1 logique (aller et retour) + V2 géométrique (+ V3, V4 : § 6)
                  -> échec : essai suivant (seed dérivée), jusqu'à MaxSeedRetries
 8. Construction: Level Instances, bouchons, portes, trappes, liens de navigation,
                  pièce d'entrée, cible, créatures
```

Chaque essai `n` utilise `MakeStream(seed de disposition, n)`. La seed de disposition est tirée
à l'offre de la quête, à partir de la seed du lieu et de l'identifiant de la quête (§ 8). Le
résultat est donc déterministe : le même lieu avec la même quête donne toujours le même donjon.

---

## 4. Le graphe logique

C'est un arbre de nœuds, plus quelques liaisons ajoutées au placement (boucle de retour,
raccourcis cachés : `FDungeonGraph::Links`). Il ne contient aucune géométrie.

1. **Chemin principal** : `C0 → … → Objectif`, avec `MainPathLength` nœuds (taille du lieu
   et bonus de difficulté). La racine `C0` est **un couloir** : elle accueillera peut-être
   l'entrée.
2. **Alternance** : deux salles ne se touchent jamais directement. Entre deux salles,
   l'algorithme insère au moins un couloir. Sinon, un nœud est un couloir avec la
   probabilité `CorridorRatio`.
3. **Escaliers** : avec la probabilité `StairsChance`, un couloir du chemin principal devient
   un escalier (`Room.Kind.Stairs`). Le donjon descend d'un étage.
4. **Serrures et clés** : comme aujourd'hui. Chaque serrure est sur le chemin principal, et
   sa branche-clé part **avant** la serrure.
5. **Branches optionnelles** : trésors et culs-de-sac. Avec la probabilité
   `ClimbBranchChance`, une branche est un étage au-dessus : il faut grimper pour y entrer.
6. **Chute** : avec la probabilité `DropChance`, une liaison du chemin principal devient une
   trappe dans le sol. Une boucle de retour (escalier, puis couloir qui touche l'étage du
   dessus) est ajoutée. Détails : [Formes de pièces](RoomShapes.md), § 4.
7. **Jonctions** : un nœud qui a des enfants demande une pièce avec assez d'ouvertures. Le
   placement choisira une jonction en T ou un carrefour quand c'est un couloir.

Le rôle `Entrance` disparaît du graphe. L'entrée n'est plus un nœud mais une pièce
**accrochée** à un couloir après le placement (§ 5).

---

## 5. L'entrée sur un mur de couloir

### 5.1 Principe

Les couloirs du kit ont, sur leurs murs latéraux, des ouvertures de type `Entry`. Par défaut,
chacune est fermée par un bouchon qui ressemble à un mur plein. Pour poser l'entrée,
l'algorithme choisit une de ces ouvertures et y accroche une pièce d'entrée (escalier vers la
surface) à la place du bouchon.

```
        mur        Entry (bouchon)        mur
   ═══════════════════[▓▓]═══════════════════
   Door ->     couloir droit 1x2         <- Door
   ═════════[  ]═════════════════════════════
             ↑
      Entry choisie : la pièce d'entrée (escalier) s'accroche ici
```

### 5.2 Choix de l'ouverture

1. Lister toutes les ouvertures `Entry` libres sur les couloirs placés.
2. Les mélanger avec le stream de l'essai.
3. Pour chacune, dans l'ordre :
   - tester si la pièce d'entrée y tient, avec le même test de chevauchement que le placement ;
   - lancer la **validation logique V1** (§ 6) depuis ce couloir ;
   - mesurer la **distance** jusqu'à l'objectif, en nombre de pièces sur le chemin.
4. Garder la première ouverture qui tient, qui passe V1, et dont la distance vaut au moins
   `MinEntranceDistance` (par défaut 60 % du chemin principal). Cela évite que l'objectif soit
   dans la pièce voisine de l'entrée.
5. Si aucune ne convient, l'essai échoue et l'algorithme passe au suivant.

L'entrée peut donc tomber dans une branche : le joueur commence alors par un cul-de-sac ou
une zone au trésor. La validation garantit que l'objectif reste atteignable.

### 5.3 Ce que l'entrée fournit

- Le **point d'arrivée** du joueur, au pied de l'escalier.
- Le **point de sortie** vers l'extérieur (`ADungeonEntrance` à la surface).
- Une **zone calme** : pas de créature dans le couloir d'entrée, ni dans les pièces à
  moins de `SafeRadius` (par défaut 1) de l'entrée.

---

## 6. Validation du chemin

Elle se fait en quatre niveaux, du moins coûteux au plus coûteux.

### V1 — Logique : le graphe est-il résoluble depuis l'entrée ?

Elle travaille sur le graphe, sans géométrie. Le graphe est parcouru dans les deux sens, car
l'entrée n'est plus forcément la racine. Une liaison verticale se descend toujours, mais ne se
monte qu'en grimpant : la validation suppose un joueur qui **ne grimpe pas**.

```
atteint  = { couloir de l'entrée }
clés     = { }
répéter :
    parcourir en largeur depuis « atteint » ;
    un passage à serrure n'est franchi que si sa clé est dans « clés » ;
    ajouter à « clés » les clés des nœuds atteints ;
jusqu'à ce que rien ne change.
succès si le nœud Objectif est atteint.
```

**Retour** : depuis chaque nœud atteint (objectif compris), on doit pouvoir revenir à l'entrée
sans grimper (`CheckReturn`). Une chute ne piège donc jamais le joueur.

Elle sert à choisir l'entrée (§ 5.2) et renvoie aussi la **distance** jusqu'à l'objectif.

### V2 — Géométrique : les pièces posées sont-elles vraiment reliées ?

Elle travaille sur les pièces placées, après le placement.

- Pour chaque arête de l'arbre, chaque boucle et chaque raccourci, les deux ouvertures doivent
  coïncider : écart de position inférieur à 1 cm, même type ; deux murs face à face, ou le sol
  de la pièce du dessus sur le plafond de celle du dessous (chute d'un étage au plus).
- Chaque ouverture non reliée reçoit un bouchon : aucun trou ne donne sur le vide.
- **Connexions internes** : une pièce peut contenir un obstacle, par exemple un gouffre qui
  sépare deux de ses ouvertures. Chaque ouverture appartient donc à un **groupe**
  (`ConnectivityGroup`). Par défaut, toutes sont dans le même groupe. Le placement ne relie un
  enfant que par une ouverture du même groupe que celle par laquelle on est entré dans la pièce.
- On refait ensuite V1 sur le graphe *des ouvertures*, et non plus des pièces, en partant de
  l'ouverture `Entry` jusqu'à l'**emplacement d'objectif** de la salle d'objectif.

V1 et V2 sont de simples calculs sur des données. Ils tournent à chaque génération et coûtent
quelques millisecondes.

### V3 — Hors jeu : chaque prefab est-il traversable ?

Un outil d'éditeur, en *commandlet*, charge chaque `LI_`, construit son NavMesh et vérifie
qu'on peut marcher :

- d'une ouverture à chaque autre ouverture du même groupe ;
- de chaque ouverture à chaque emplacement de créature et d'objectif.

Le résultat est écrit dans la fiche (`bNavValidated`, date de la vérification). Un prefab non
validé produit un avertissement au chargement du kit. L'outil se lance après chaque
modification d'un niveau de salle, et dans l'intégration continue.

V3 est ce qui permet à V2 de faire confiance aux groupes d'une pièce : V2 suppose qu'on
traverse une pièce, V3 le vérifie une fois pour toutes.

### V4 — En jeu : le NavMesh confirme-t-il le chemin ?

Une fois les salles chargées et le NavMesh dynamique construit, l'algorithme demande un
chemin du point d'arrivée jusqu'à la cible de quête (`FindPathToLocationSynchronously`).

- **Succès** : rien à faire.
- **Échec** : erreur dans le journal, avec la seed, l'essai et les pièces traversées. Puis
  repli : la cible est déplacée sur le point atteignable le plus proche dans la salle
  d'objectif. La quête reste faisable, et le bug de prefab est signalé.

Les portes verrouillées bloquent le NavMesh. V4 cherche donc un chemin **portes ouvertes** :
ce sont les clés, vérifiées par V1, qui garantissent qu'on peut les ouvrir.

Chaque chute reçoit un `NavLinkProxy` à sens unique, du bord du trou au sol du dessous. V4
cherche aussi le chemin **retour**, de la cible à l'entrée ; un échec est une erreur du journal.

### Test automatique

Un test d'automatisation génère, pour chaque kit, 200 seeds × chaque type de quête × chaque
difficulté. Il lance V1, V2 et V4 et liste les échecs avec leur seed. C'est le filet de
sécurité quand on ajoute des prefabs.

---

## 7. La cible de quête

- La salle d'objectif est choisie avec le tag de la quête (§ 2.2).
- Un emplacement `ADungeonObjectiveMarker` compatible est tiré : `Item` pour un objet, `Enemy`
  pour une cible à éliminer, `Captive` pour un sauvetage.
- La validation vise **cet emplacement**, et pas seulement la salle (V4).
- Quand le chemin est vérifié, le générateur diffuse `OnObjectiveReady`. `UWayfarerQuestTargets`
  (module `Wayfarer`) l'écoute pour la quête qui vise le donjon et pose la cible :

| Cible | Ce qui est posé | Objectif atteint quand… |
|---|---|---|
| **Objet** | `AQuestItemPickup` sur l'emplacement (un par objet de la quête, s'il n'est pas déjà dans le sac) | on le ramasse ; il reste à le rapporter |
| **Ennemi** | Rien de plus : le générateur a déjà posé un **boss du thème** sur l'emplacement (tag `DungeonObjective`, `GetObjectiveCreature`). Il remplace le boss ordinaire de la salle ; la garde prévue par la difficulté est là | sa Santé tombe à 0, ou le combat appelle `NotifyTargetKilled` |
| **Captif** | `AQuestCaptive`, au nom de l'emplacement Person de la quête | on le libère (E) ; il regagne la surface seul |

- L'objectif atteint est rangé dans la quête (`bObjectiveDone`, sauvegardé). La quête se rend
  ensuite au commanditaire : avec les objets pour une récupération, sans rien pour un sauvetage
  ou une élimination.
- **Revenir dans le donjon** : rien n'est reposé si l'objectif est déjà atteint. La créature
  cible tuée ne réapparaît pas : son identifiant stable vient de la seed du donjon, propre à la
  quête (§ 8).
- **Niveau de test** : il n'a pas de donjon jouable. Le PNJ de test garde l'ancien comportement
  (`bSpawnQuestItemNearGiver`) : l'objet apparaît autour de lui.

## 8. Une quête par donjon

- **À l'offre** (on parle au PNJ) : `OfferQuest` prend un donjon **de la région du PNJ**, au
  hasard parmi ceux qu'aucune quête en cours ne vise. Pour un emplacement de type donjon, c'est
  toujours le cas, quel que soit `bSameRegionOnly` ; la distance maximale est ignorée. Les
  donjons encore inconnus du joueur sont permis si `bAllowUnknownLocations` : la quête les révèle.
- **Seed de disposition** : l'offre tire aussi une seed propre à la quête
  (`FQuestSlotBinding::LocationSeed`). Un nouveau contrat dans le même donjon donne un autre
  plan.
- **Offre en attente** : un PNJ garde son offre tant qu'elle n'est pas acceptée. Si, entre-temps,
  une autre quête prend son donjon, il en prépare une nouvelle à la salutation suivante
  (`IsOfferStillValid`).
- **À l'acceptation** : `AcceptQuest` vérifie de nouveau et renvoie faux si le donjon est déjà
  pris. Le PNJ répond « Trop tard » et propose autre chose.
- **Plus aucun donjon libre** dans la région : le modèle de quête n'est pas proposé. Le PNJ
  essaie un autre modèle ou n'a rien à offrir. Une région doit donc avoir assez de donjons pour
  le nombre de quêtes simultanées prévu.
- **À l'entrée dans le donjon** : `UQuestSubsystem` remplace la seed du lieu par celle de la
  quête en cours, sinon par celle de la dernière quête (`DungeonLayoutSeeds`, sauvegardé), sinon
  garde la seed du lieu. Quand la disposition change, les modifications du joueur dans
  l'ancienne (créatures tuées, coffres ouverts) sont effacées.
- **Après la quête** (réussie, échouée ou abandonnée) : le donjon redevient libre et garde la
  disposition de la dernière quête jusqu'à la suivante. Revenir piller un donjon terminé ne le
  réarrange donc pas.
- **Difficulté** : il n'y a qu'une quête par donjon, donc le donjon applique directement la
  difficulté de *sa* quête.

---

## 9. État de l'implémentation

| Élément | État |
|---|---|
| Kit `UDungeonKit`, tags `Room.Kind.*` / `Room.Function.*` / `Room.Objective.*`, kit choisi par le style du thème | Fait |
| Vérification du kit minimal à l'enregistrement (`IsDataValid`) | Fait |
| Graphe : racine couloir, alternance salle / couloir, escaliers, au plus 4 voisins par pièce du chemin principal | Fait |
| Placement : groupes de connexion, ouvertures `Entry` réservées à l'entrée | Fait |
| Entrée sur une ouverture `Entry` d'un couloir (§ 5) | Fait |
| V1 et V2 à chaque essai, journal de l'échec | Fait (`FDungeonValidation`) |
| Cible : emplacement d'objectif selon le type de quête, `OnObjectiveReady` | Fait |
| V4 : chemin NavMesh, repli sur le point atteignable le plus proche | Fait |
| Peuplement compté depuis l'entrée, zone calme | Fait |
| Repères dans le niveau + bouton « Cuire la fiche » (§ 2.4) | Fait |
| Bouton « Collecter le dossier » du kit | Fait |
| Coques de pièces générées (`ADungeonRoomShape`), lues par la cuisson | Fait |
| Ouvertures au plafond et au sol : données, cuisson, dalle de fermeture | Fait |
| Ouvertures au plafond et au sol : chute sur le chemin principal avec boucle de retour, branches à escalader | Fait (RoomShapes.md, § 4) |
| Raccourcis cachés (passages secrets, trappes) | Fait |
| V1 aller et retour (aucun piège), V4 aller et retour, liens de navigation sur les chutes | Fait |
| Gameplay de la trappe : dégâts de chute, escalade (compétence), corde qui reste accrochée | À faire, dans `VerticalPassageClass` |
| V3 (commandlet NavMesh) et test automatique | À faire |
| Une quête par donjon (§ 8) : donjon libre de la région à l'offre, revérifié à l'acceptation, seed liée à la quête | Fait |
| La quête pose sa cible sur `OnObjectiveReady` (objet, ennemi, captif), objectif atteint sauvegardé | Fait (`UWayfarerQuestTargets`, `AQuestCaptive`) |
| Mort de la créature cible | Observée sur la Santé ; le combat n'est pas encore codé |
| Sortie du donjon depuis la pièce d'entrée | À brancher en Blueprint sur `OnEntrancePlaced` (appeler `ADungeonEntrance::ExitDungeon`) |
| Kit de test construit en code (§ 2.7), coques posées par `AShapedDungeonGenerator`, commandes `TestDungeon` / `TestLeaveDungeon` | Fait, pas encore compilé |

## 10. Suite proposée

1. **Compiler et jouer** le donjon de test (`TestDungeon`), corriger ce qui coince.
2. **Sortie du donjon** depuis la pièce d'entrée, plutôt que la commande console.
3. **Un thème de test** (quelques créatures en code) pour peupler le donjon et poser la cible de « Purger ».
4. **V3** (commandlet NavMesh) et le test automatique.
5. **Gameplay de la trappe** (chute, escalade, corde), RoomShapes.md § 4.5.

## 11. Questions ouvertes

- **Plusieurs étages** : une limite de profondeur par kit ? Une carte automatique par étage ?
- **Entrées multiples** : une seconde sortie dans les grands donjons ?
- **Pièges et énigmes** : comme des serrures (un levier = une clé), dans le même cadre que V1 ?
