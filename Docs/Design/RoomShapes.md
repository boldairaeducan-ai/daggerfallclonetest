# Formes de pièces générées

Module `RPGRoomShapes`, acteur `ADungeonRoomShape`.

Le module génère la **coque** d'une pièce de donjon : sol, murs et plafond, avec des ouvertures
dans les murs, au sol et au plafond. Tout est aligné sur la grille de 4 m. Le level designer
habille ensuite la pièce à la main. « Cuire la fiche » lit directement la forme, donc il n'y a
aucun repère d'ouverture à poser.

---

## 1. Utilisation

1. Créer le niveau de la pièce (`LI_Crypt_Room_Ossuary_3x3`) et y poser un **`ADungeonRoomShape`
   à l'origine**, sans rotation ni mise à l'échelle.
2. Régler la **forme** :
   - `SizeInCells` : taille en cellules de 4 m, par exemple 3 × 3.
   - `Floors` : hauteur en étages de 4 m. Une salle haute n'a pas de plancher intermédiaire.
   - `RemovedCells` : cellules retirées du rectangle, pour faire une pièce en L, en T ou en U.
3. Régler les **ouvertures**, à la main ou par tirage :
   - `Openings` : cellule, mur (+X, +Y, −X, −Y), étage, type (`Door`, `Wide`, `Entry`) et groupe
     de connexion.
   - `VerticalOpenings` : cellule, plafond ou sol, type (`Hatch` ou `Shaft`) et groupe.
   - Bouton **« Ouvertures au hasard »** : entre `RandomMinOpenings` et `RandomMaxOpenings`
     ouvertures dans les murs extérieurs. Les types sont tirés parmi `RandomTypes`. On peut
     ajouter `RandomFloorOpenings` ouvertures au sol et `RandomCeilingOpenings` au plafond. Le
     tirage est stable pour une graine (`RandomSeed`). **« Nouveau tirage »** change la graine.
   - Bouton **« Retirer les ouvertures »**.
4. Lire la liste **`Problems`**, qui signale les ouvertures inutilisables (§ 3).
5. Habiller la pièce : décor, éclairage, repères de créature (`ADungeonSpawnMarker`) et
   d'objectif (`ADungeonObjectiveMarker`). La coque en cubes peut rester telle quelle (elle a
   des collisions), recevoir des matériaux (`FloorMaterial`, `WallMaterial`,
   `CeilingMaterial`), ou être masquée une fois les vrais murs posés.
6. Sur la fiche `DM_` : poser les tags (`Room.Kind.*`…), puis cliquer sur **« Cuire la fiche »**.
   Les limites et les ouvertures viennent de la forme. Les repères ajoutés à la main s'y ajoutent.

## 2. Dimensions

| Élément | Valeur | Réglage |
|---|---|---|
| Cellule | 4 × 4 m | Grille commune (`DungeonGrid::CellSize`) |
| Étage | 4 m | `DungeonGrid::FloorHeight` |
| Murs | 20 cm, **à l'intérieur** de la cellule, contre sa face | `WallThickness` |
| Sol | dalle de 20 cm **sous** z = 0 | `SlabThickness` |
| Plafond | dalle de 20 cm **sous** le haut de la pièce | `SlabThickness`, `bGenerateCeiling` |
| `Door`, `Entry` | 2 m de large, 3 m de haut | `DoorHeight` |
| `Wide` | 4 m (tout le côté de cellule), 3,60 m de haut | `WideHeight` |
| `Hatch` | trou de 2 × 2 m au centre de la cellule | — |
| `Shaft` | toute la cellule (4 × 4 m) | — |

Les murs sont à l'intérieur de la cellule. Deux pièces accolées ont donc chacune leur mur,
sans chevauchement, et leurs ouvertures se font face.

## 3. Ouvertures utilisables

Le générateur accole les pièces par leurs **boîtes englobantes**. Une ouverture de mur doit
donc être sur une face de cette boîte :

- dans une pièce rectangulaire, tous les murs extérieurs conviennent ;
- dans une pièce en L, le mur au fond du renfoncement ne convient pas : aucune pièce ne peut
  s'y accoler sans entrer dans la boîte. Ces ouvertures sont signalées et ignorées par la
  cuisson. Le tirage au hasard ne les propose pas.

Une ouverture de plafond ou de sol peut être dans n'importe quelle cellule de la pièce.

## 4. Ouvertures au plafond et au sol dans le générateur de donjons

Règles décidées ensemble : on passe **comme avec une compétence** (option C), le retour est
**toujours** garanti, et les liaisons verticales servent au chemin principal, aux branches et
aux raccourcis cachés.

### 4.1 Comment on passe

| Sens | Comment | Pour la validation |
|---|---|---|
| **Descendre** | Chute par la trappe. Dégâts limités : **un étage au plus** | Toujours praticable |
| **Monter** | Escalade (compétence) ou corde (objet). Une corde posée **reste accrochée** : le passage devient praticable dans les deux sens | Arête **conditionnelle** : la validation ne l'emprunte jamais |

La validation suppose un joueur qui ne grimpe pas et n'a pas de corde. L'escalade n'ouvre donc
que du contenu optionnel ou des raccourcis.

### 4.2 Placement

- Une liaison verticale relie une ouverture `Down` d'une pièce à une ouverture `Up` **de même
  type** de la pièce du dessous, centres confondus. La pièce du dessous peut prendre les quatre
  orientations.
- **Un étage au plus** : une ouverture `Up` n'est utilisée que si elle est à 4 m au plus du sol
  de sa pièce (`Location.Z` ≤ 4,2 m). La fiche avertit sinon (« Cuire la fiche »).
- Les ouvertures verticales suivent les groupes de connexion, comme les autres.
- Une ouverture verticale inutilisée reçoit la dalle du kit (`VerticalCapClass`).

### 4.3 Où le générateur en met

| Endroit | Réglage du kit | Ce qui est fait |
|---|---|---|
| **Chemin principal** | `DropChance` | Une liaison du chemin principal devient une **chute**. Une **boucle de retour** est ajoutée depuis la pièce d'arrivée : un escalier, puis un couloir dont une ouverture doit toucher une pièce de l'étage du dessus. Le placement refuse la disposition si la boucle ne se ferme pas. Jamais de serrure sur la chute, et la boucle ne rejoint jamais une pièce séparée de la chute par une serrure : on ne peut pas contourner une porte. |
| **Branches** | `ClimbBranchChance` | Une branche optionnelle (trésor, cul-de-sac) est **un étage au-dessus** : on y monte en grimpant, on en redescend en sautant. Jamais une branche en contrebas : on y tomberait sans pouvoir remonter. Jamais une branche de clé. |
| **Raccourcis cachés** | `MaxHiddenShortcuts`, `MinShortcutGain` | Après le placement, deux ouvertures libres qui se rejoignent entre deux pièces non reliées (mur contre mur, ou trappe sur trappe) deviennent un passage secret, s'il fait gagner au moins `MinShortcutGain` pièces, s'il relie deux pièces derrière les mêmes serrures, et s'il ne piège personne. |

Conditions du kit : il faut des pièces avec trappe au sol et au plafond, et un escalier pour
les chutes du chemin principal. Sinon, le réglage est ignoré, avec un avertissement.

### 4.4 Règles de validation

1. **Aller** (V1) : l'objectif est atteignable depuis l'entrée, sans grimper, avec les clés.
2. **Retour** (V1, `CheckReturn`) : depuis **chaque** pièce atteignable, objectif compris, on
   revient à l'entrée sans grimper. Une chute n'est donc acceptée que s'il existe un autre
   chemin pour remonter. L'entrée elle-même n'est posée qu'à un endroit qui respecte cette règle.
3. **Géométrie** (V2) : chaque liaison verticale est une ouverture `Down` sur une ouverture `Up`
   de même type, à 1 cm près, chute d'un étage au plus.
4. **NavMesh** (V4) : chaque chute reçoit un `NavLinkProxy` **à sens unique**, du bord du trou
   au sol du dessous (la montée n'est pas navigable : les créatures ne grimpent pas). V4
   vérifie le chemin aller **et** retour.
5. **Pas de condition sur le chemin principal** : aucune escalade n'y est jamais exigée.

### 4.5 Ce qui reste au Blueprint de la trappe

`UDungeonKit::VerticalPassageClass` est posé au sol de la pièce du dessus, sur chaque liaison
verticale (tag `DungeonDrop`, plus `Hidden` pour un raccourci). C'est lui qui fera :

- la chute : dégâts d'un étage, atténués par la compétence d'acrobatie si elle existe ;
- l'escalade : test de compétence pour monter depuis la pièce du dessous ;
- la corde : objet consommé une fois, puis corde accrochée pour la visite.

Ce gameplay n'est pas encore codé.

## 5. Pièces construites en code (sans niveau)

Pour tester le générateur avant d'avoir des niveaux habillés, une pièce peut n'être qu'une forme :

- `FRoomShapeDesc` : taille, étages, cellules retirées, ouvertures, ouvertures verticales. C'est la
  forme de `ADungeonRoomShape`, sans acteur (`GetShapeDesc`, `SetShapeDesc`). `GetLayout` donne
  les limites et les ouvertures exactement comme la cuisson les lit. En code, on l'écrit en chaîne :
  `FRoomShapeDesc(2, 1).Open(0, 0, ERoomShapeSide::NegX).Open(1, 0, ERoomShapeSide::PosX)`.
- `UShapedRoomModule` : une fiche `URoomModule` sans `Level`, qui porte une `FRoomShapeDesc`.
  « Appliquer la forme » (ou tout changement de `Shape` dans l'éditeur) remplit `Bounds` et
  `Sockets`. Tags, points d'apparition et emplacements d'objectif se règlent comme d'habitude.
- `AShapedDungeonGenerator` : un `ADungeonGenerator` qui pose, pour chaque pièce
  `UShapedRoomModule` (entrée comprise), un `ADungeonRoomShape` à composants mobiles, et une
  lumière ponctuelle sous le plafond (`bLightRooms`). Les pièces à niveau sont chargées comme
  d'habitude : on peut mélanger les deux.
- `ARoomShapeWallCap` (pan de mur de 4 × 4 m) et `ARoomShapeSlabCap` (dalle de 4 × 4 m) : bouchons
  des ouvertures inutilisées, pour `SocketCapClass` / `EntryCapClass` et `VerticalCapClass`.

`OnRoomPlaced` et `OnEntrancePlaced` sont des `BlueprintNativeEvent` : surchargeables en C++
(`_Implementation`) comme en Blueprint.

Le premier kit qui s'en sert est le kit de test du jeu (Donjons.md, § 2.7).

