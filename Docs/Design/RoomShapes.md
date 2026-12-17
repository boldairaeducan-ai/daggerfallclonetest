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

**Aujourd'hui** : les ouvertures verticales existent dans les fiches (`EDungeonSocketDirection`
`Up` / `Down`). Le générateur ne les relie pas encore : il les ferme avec la dalle du kit
(`UDungeonKit::VerticalCapClass`).

**À définir ensemble** : comment le joueur passe, et ce que la validation exige. Voici la
proposition de départ.

### 4.1 Placement

- Une liaison verticale relie une ouverture `Down` d'une pièce à une ouverture `Up` de même
  type de la pièce du dessous, centres alignés. L'orientation de la pièce du dessous est libre
  (quatre quarts de tour possibles).
- Dans le graphe, une liaison verticale remplace un escalier : avec la probabilité
  `VerticalChance` du kit, un passage du chemin principal devient vertical.
- Elle peut aussi servir de **raccourci caché** entre une branche et le chemin principal.

### 4.2 Comment on passe : trois options

| Option | Descente | Montée | Validation |
|---|---|---|---|
| **A. Toujours praticable** | Échelle ou corde posée par le kit | Même échelle | Arête ordinaire, à double sens |
| **B. Selon le type** | `Hatch` : échelle ; `Shaft` : chute | `Hatch` : échelle ; `Shaft` : impossible | Arête à **sens unique** pour `Shaft` |
| **C. Comme une compétence** | Chute (dégâts limités à un étage) | Escalade (compétence) ou corde (objet) | Arête **conditionnelle**, comme une serrure dont la clé est la compétence ou l'objet |

### 4.3 Règles de validation proposées

1. **Aller** : l'objectif reste atteignable depuis l'entrée (V1), en ne prenant que les
   arêtes franchissables dans le bon sens.
2. **Retour** : avec des arêtes à sens unique (options B et C), le joueur doit aussi pouvoir
   **revenir de l'objectif à l'entrée**. V1 est donc lancée dans les deux sens.
3. **Chute** : au plus un étage. Un puits plus profond doit être découpé en plusieurs pièces.
4. **NavMesh (V4)** : une liaison verticale ne se traverse pas à pied. Le générateur pose un
   lien de navigation (`NavLinkProxy`), à double sens ou dirigé selon l'option, pour que V4 et
   les créatures puissent l'emprunter.
5. **Condition (option C)** : une arête conditionnelle est traitée comme une serrure. Le
   chemin principal n'en contient jamais. Seuls les raccourcis et les branches optionnelles en
   ont.
