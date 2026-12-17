# Design du combat

Document de référence pour le combat de Wayfarer. Il décrit **ce que le joueur vit** et les
règles du jeu, pas leur implémentation. Les valeurs chiffrées sont des **points de départ à
régler en jeu**, pas des engagements.

Statut : design validé, rien n'est encore codé.

---

## 1. Intention

- **Le personnage compte, le joueur aussi.** Un guerrier expert manie l'épée bien mieux qu'un
  mage, mais le combat ne se joue pas sur un jet de dé invisible.
- **Lire l'adversaire.** Chaque famille de créatures se combat différemment. Comme un donjon est
  peuplé selon son thème (voir le bestiaire), on peut préparer son équipement avant d'y entrer.
- **Des combats courts et dangereux.** Peu d'ennemis à la fois, chacun menaçant.
- **Perdre raconte une histoire.** La défaite a des conséquences dans le monde au lieu d'un écran
  de rechargement.

## 2. Résumé des choix

| Sujet | Choix |
|---|---|
| Toucher | **Hybride** : la visée décide si le coup porte, la compétence décide ce qu'il vaut |
| Attaques | **Mixte** : clic / clic chargé ; la direction du déplacement choisit la frappe |
| Défense | Garde, parade, esquive ; l'**endurance** est la ressource centrale |
| Dégâts | Types physiques et élémentaires ; résistances par famille |
| IA | Comportement et garde par famille ; moral pour les créatures vivantes |
| Défaite | **Pas de mort** : la suite dépend de qui a vaincu le joueur ; pertes plafonnées |
| Magie | **Par étapes** : sorts prédéfinis construits comme des effets, création de sorts plus tard |
| Niveaux | Les ennemis **suivent le niveau du joueur** ; la difficulté d'une quête module niveau et récompense |

---

## 3. Toucher : le modèle hybride

**Le joueur décide si le coup porte ; le personnage décide ce que vaut le coup.**

### 3.1 Toucher

- La zone de frappe de l'arme doit croiser la cible pendant le geste.
- **Aucun jet de dé pour toucher** : un coup qui passe visuellement à travers l'ennemi le touche.
- L'allonge dépend de l'arme : une lance porte loin, une dague demande le contact.

### 3.2 Qualité du coup

Elle dépend de la **compétence de l'arme** (Lame courte, Lame longue, Hache, Contondant, Arme
d'hast, Archerie…) et d'un attribut : Force pour les armes lourdes, Agilité pour les légères.

| Effet | Débutant | Expert |
|---|---|---|
| Dégâts | ~50 % des dégâts de l'arme | ~120 % |
| Vitesse du geste | Lente, facile à voir venir | Rapide |
| Coût en endurance | Élevé | Faible |
| Chance de critique | ~2 % | ~15 %, plus sur les points faibles |
| Chance de déséquilibrer | Presque nulle | Fréquente |
| Tenue en garde | Le blocage cède vite | L'adversaire rebondit sur la garde |

### 3.3 La part de hasard qui reste

Le hasard ne décide jamais du toucher, seulement de la qualité :
- **Critique** : chance liée à la compétence (et à la Chance si l'attribut est gardé).
- **Dégâts** : fourchette de ±15 % pour éviter la monotonie.
- **Déséquilibre** : compétence de l'attaquant contre **équilibre** de la cible. Un squelette se
  renverse facilement, un ogre presque jamais.

### 3.4 Défense de la cible

- **Garde** : la cible absorbe selon son équipement et sa compétence, et perd de l'endurance.
- **Esquive** : la cible se décale **réellement**, ce n'est pas un jet de dé. Un ennemi agile se
  touche en le coinçant ou en l'épuisant.
- **Armure** : elle réduit les dégâts **selon leur type**, elle n'empêche jamais le coup de porter.
  La cotte de mailles arrête bien le tranchant et moins le contondant.

### 3.5 Distance

- **Arc** : la flèche est un vrai projectile, avec sa chute. La compétence règle la tension
  maximale (portée, dégâts), la stabilité du viseur et la vitesse d'encochage.
- **Sorts projectiles** : ils se visent de la même façon (voir la magie).

### 3.6 Risques

- Les petites cibles rapides, comme les rats, sont pénibles à viser : il faut élargir un peu leur
  zone de frappe.
- Rater doit rester puni, même pour un expert : endurance dépensée, ouverture laissée à l'ennemi.

---

## 4. Attaques : le modèle mixte

### 4.1 Commandes

| Commande | Action |
|---|---|
| Clic gauche | Attaque rapide |
| Clic gauche maintenu puis relâché | Attaque chargée : plus lente, +60 % de dégâts, déséquilibre fort, coût en endurance ×2 |
| Clic droit maintenu | Garde (voir défense) |
| Direction du déplacement **au moment du coup** | Type de frappe |

On lit la **touche de direction enfoncée**, pas la vitesse du personnage : on peut choisir une
frappe sans être obligé de bouger beaucoup.

### 4.2 Les trois frappes

| Déplacement | Frappe | Forces | Faiblesse |
|---|---|---|---|
| Vers l'avant | **Estoc** | Allonge, perçant, passe les défauts d'armure | Une seule cible |
| Sur le côté | **Taille** | Large arc, peut toucher deux ennemis, tranchant | Moins efficace contre les mailles |
| Immobile ou en reculant | **Coup d'en haut** | Gros dégâts, déséquilibre fort | Le plus lent, le plus lisible |

Un indicateur discret près du viseur montre la frappe préparée tant que les animations ne
suffisent pas à la lire.

### 4.3 Armes

Chaque arme a un multiplicateur par frappe. Une frappe impossible est remplacée par la plus proche
(une masse en avançant fait une taille).

| Arme | Estoc | Taille | En haut | Dégâts |
|---|---|---|---|---|
| Dague | ×1,3 | ×0,9 | ×0,6 | Perçant / tranchant |
| Épée courte | ×1,2 | ×1,0 | ×0,8 | Perçant / tranchant |
| Épée longue | ×1,0 | ×1,1 | ×1,1 | Tranchant |
| Hache | ×0,6 | ×1,1 | ×1,4 | Tranchant |
| Masse, marteau | — | ×0,9 | ×1,4 | Contondant |
| Lance | ×1,4, très longue allonge | ×0,6 | — | Perçant |
| Bâton | ×0,8 | ×1,0 | ×1,1 | Contondant |

### 4.4 Gardes ennemies

Certains ennemis protègent un type de frappe, et leur **posture le montre** :

| Garde | Exemple | Comment la passer |
|---|---|---|
| Basse (bouclier) | Bandit au bouclier | Coup d'en haut, ou le contourner |
| Haute | Homme d'armes | Estoc |
| Aucune, esquive latérale | Loups, félins | Taille large |
| Aucune, encaisse | Morts-vivants lents | Le bon **type de dégâts** (contondant contre les squelettes) |

Les ennemis **adaptent leur garde** si le joueur répète la même frappe : la variété est
récompensée et le spam puni.

---

## 5. Défense et endurance

### 5.1 Garde

- Clic droit maintenu : réduit fortement les dégâts **frontaux** (~70 % avec une arme, ~90 % avec
  un bouclier) et coûte de l'endurance à chaque coup reçu.
- Le bouclier couvre un angle plus large.
- On se déplace lentement en garde. L'endurance se régénère lentement en garde, normalement en
  dehors.

### 5.2 Parade

- Entrer en garde **juste avant l'impact** annule le coup et **ouvre** l'attaquant : il est
  déséquilibré pendant un court instant et prend des dégâts accrus.
- La fenêtre de parade s'élargit avec la compétence de Blocage, d'environ 0,12 s à 0,30 s.

### 5.3 Esquive

- Pas rapide dans une direction : double appui ou touche dédiée (à trancher en test).
- Elle coûte de l'endurance et offre un très court instant où les coups ne touchent pas.
- **L'armure lourde raccourcit l'esquive.**

### 5.4 Endurance

L'endurance est la ressource centrale : attaquer, charger, bloquer, esquiver, courir et lancer
un sort la consomment.

- **À zéro** : la garde cède (le coup passe en entier) et le personnage est **essoufflé** pendant
  quelques secondes : déplacement plus lent, coups affaiblis, pas d'esquive.
- **Récupération** : rapide hors action, lente en garde, nulle en courant.
- Le **poids de l'armure** augmente les coûts : c'est le prix de la protection.

---

## 6. Dégâts et résistances

### 6.1 Types

| Famille de dégâts | Types |
|---|---|
| Physiques | Tranchant, contondant, perçant |
| Élémentaires | Feu, froid, choc |
| Spéciaux | Sacré (efficace contre les morts-vivants), poison |

### 6.2 Résistances par famille

Les résistances s'attachent aux **familles du bestiaire** (`Creature.*`). Chaque créature peut
les ajuster. Exemples :

| Famille | Résiste à | Vulnérable à |
|---|---|---|
| Squelettes | Tranchant, perçant | Contondant, sacré |
| Spectres | Tous les dégâts physiques (sauf armes en argent ou enchantées) | Sacré, magie |
| Goules | Poison | Feu |
| Bêtes | — | Feu |
| Créatures artificielles | Poison, perçant | Choc, contondant |
| Démons | Feu | Sacré, froid |

Conséquence voulue : **le nom du donjon est un indice.** On part en nécropole avec une masse et de
l'eau bénite.

### 6.3 Ordre de calcul d'un coup

1. Dégâts de base de l'arme, puis multiplicateur de la frappe (estoc, taille, en haut).
2. Multiplicateur de la compétence et de l'attribut, puis de l'attaque chargée.
3. Tirage de la fourchette (±15 %), puis du critique.
4. Garde ou parade de la cible.
5. Armure de la cible selon le type de dégâts.
6. Résistance ou vulnérabilité de la famille.
7. Tirage du déséquilibre.

---

## 7. IA par famille

Chaque famille du bestiaire reçoit un **profil de combat**. La cohérence d'un donjon passe ainsi
du bestiaire au comportement.

| Famille | Comportement | Garde | Moral |
|---|---|---|---|
| Morts-vivants | Lents, avancent groupés, ne reculent jamais | Aucune, encaissent | Aucun |
| Bêtes | Meute, contournent, harcèlent | Esquive latérale | Fuient blessées |
| Bandits | Bloquent, se replient, appellent à l'aide | Basse ou haute | Fuient ou se rendent |
| Cultistes | Gardent leurs distances, soignent, invoquent | Faible | Moyen |
| Vermine | Nombreuse, faible, harcèle | Aucune | Fuit vite |
| Créatures artificielles | Lentes, frappes lourdes, ne se lassent pas | Encaissent | Aucun |

- **Moral** : les créatures vivantes peuvent fuir ou se rendre quand leur groupe s'effondre ou
  que leur chef tombe. Les morts-vivants et les créatures artificielles n'ont pas de moral.
- **Pas d'encerclement injuste** : seuls deux ou trois ennemis attaquent à la fois, les autres
  se repositionnent. C'est le bon rythme pour des combats courts et dangereux.

---

## 8. Progression par l'usage

Un usage compte quand **le geste réussit**, pas quand il est tenté :

| Compétence | Progresse quand… |
|---|---|
| Compétence d'arme | un coup touche |
| Blocage | un coup est bloqué ; une parade compte double |
| Esquive | un coup est évité par une esquive |
| Armure (légère, lourde) | on encaisse un coup en la portant |
| École de magie | le sort produit son effet (un projectile touche, un soin rend des points de vie) |

Bonus : un coup qui contourne une garde, ou qui exploite une vulnérabilité, compte un peu plus.

Contre le farm :
- un ennemi trop faible par rapport au joueur ne fait presque pas progresser ;
- frapper un ennemi sans défense (rendu, paralysé, déjà vaincu) ne fait pas progresser ;
- les gains diminuent sur une même cible.

---

## 9. Défaite plutôt que mort

Quand sa santé tombe à zéro, le joueur **tombe inconscient**. Ce qui suit dépend de la **famille
de la créature qui a porté le coup final** : chaque famille a un comportement de victoire.

| Comportement | Familles | Conséquence |
|---|---|---|
| **Détrousser** | Bandits, voleurs | Une part de l'or et un objet du sac sont pris ; réveil à l'écart. L'objet se retrouve dans leur repaire |
| **Abandonner** | Morts-vivants, créatures artificielles, vermine | Réveil à l'entrée du lieu, blessé |
| **Capturer** | Gardes, factions, cultistes | Prison, amende ou quête d'évasion ; les cultistes peuvent préparer un rituel dont il faut s'échapper |
| **Laisser pour mort** | Bêtes, prédateurs | Recueilli par le village le plus proche contre de l'or, blessure plus lourde |

### 9.1 Blessure

C'est la pénalité temporaire commune à toutes les défaites :
- santé et endurance maximales réduites ;
- elle se soigne par le repos (du temps), un guérisseur (de l'or) ou une potion ;
- une nouvelle défaite en étant blessé l'aggrave, **sans jamais tuer**.

### 9.2 Garde-fous

- **Pertes plafonnées** : jamais l'équipement porté ni les objets de quête. Au maximum une part de
  l'or et un objet du sac.
- **Jamais de réveil au contact des ennemis.**
- **Du temps passe** (quelques heures) : une échéance de quête peut tomber.
- **La vraie mort** est réservée aux pièges mortels, à la lave et à un mode Hardcore optionnel.

### 9.3 Sauvegarde

Comme la défaite n'efface rien, la sauvegarde peut rester libre. La limiter aux lieux sûrs pour
renforcer la tension est une option à trancher plus tard.

---

## 10. Magie

### 10.1 Un sort est une liste d'effets

| Réglage | Valeurs |
|---|---|
| Effet | Dégâts (feu, froid, choc, sacré), soin, ralentir, paralyser, lumière, ouvrir, détecter, invoquer… |
| Portée | Soi, contact, projectile |
| Zone | Aucune, petite, grande |
| Magnitude et durée | Puissance et nombre de secondes |

Le **coût en magie se calcule** à partir de ces réglages, il n'est jamais fixé à la main. Les sorts
prédéfinis et les sorts créés suivent la même formule : c'est ce qui garde la création équilibrée.

### 10.2 Écoles

Destruction, Restauration, Altération, Illusion, Mysticisme, Invocation. Les noms sont
provisoires et pourront être adaptés à l'univers.

La compétence de l'école :
- augmente la puissance ;
- réduit le coût ;
- règle la **chance d'échec** (pour un sort trop avancé, l'incantation rate et la magie est
  dépensée).

### 10.3 Lien avec le combat

- Les projectiles se visent, comme l'arc : c'est le modèle hybride.
- Les sorts de contact et de zone touchent automatiquement dans leur rayon.
- Lancer un sort coûte aussi un peu d'**endurance** : un mage n'est pas inépuisable.
- Les résistances par famille s'appliquent : spectres vulnérables au sacré, élémentaires de feu
  immunisés au feu…

### 10.4 Déblocage par étapes

1. **Au début** : des sorts prédéfinis, achetés auprès des guildes et des temples. Chaque faction
   vend ses écoles, ce qui donne une raison de fréquenter plusieurs factions.
2. **Plus tard** : la **création de sorts** à l'atelier de la guilde des mages, accessible à partir
   d'un rang (réputation).
3. **Les effets se découvrent** : grimoires en donjon, maîtres de faction, récompenses de quête. On
   ne crée qu'avec les effets appris.

---

## 11. Niveaux et difficulté

### 11.1 Les ennemis suivent le joueur

Le niveau d'un lieu est **recalculé à chaque visite** :

> niveau visé = niveau du joueur + bonus de profondeur + bonus du thème + bonus de difficulté de la quête

- La mise à l'échelle change **quelles créatures apparaissent**, grâce aux plages de niveaux du
  bestiaire, et pas seulement leurs statistiques. Une nécropole passe des squelettes aux revenants,
  puis aux seigneurs-liches.
- Les créatures tuées **restent mortes** (identifiant stable). Les autres peuvent être remplacées
  par des créatures de plus haut niveau lors d'une visite bien plus tardive.

> **Implémenté** : `UDungeonSiteGenerator::ResolveTargetLevel` lit le niveau du joueur à chaque
> génération du lieu. Les salles occupées ne dépendent pas du niveau. Les créatures tuées restent
> mortes par emplacement. Le bonus de difficulté de la quête s'y ajoute (§ 11.2).

### 11.2 Difficulté des quêtes

Chaque quête reçoit une **difficulté** au moment où elle est proposée :

| Difficulté | Niveau des monstres | Récompense | Donjon | Accès |
|---|---|---|---|---|
| Facile | joueur − 1 | ×0,7 | Petit, peu d'élites | Toujours |
| Normale | joueur | ×1 | Standard | Toujours |
| Difficile | joueur + 2 | ×1,6 | Plus profond, plus d'élites | Rang intermédiaire dans la faction |
| Périlleuse | joueur + 4 | ×2,5 et un objet rare | Grand, boss garanti, gardes renforcées | Rang élevé |

- **La difficulté est annoncée** par le ton du PNJ et le montant de la récompense : le joueur
  choisit en connaissance de cause.
- **La réputation ouvre les quêtes dangereuses** : progresser dans une faction se sent dans les
  quêtes proposées.
- **Une quête par donjon** (voir [Donjons](Donjons.md), § 8) : le donjon applique la difficulté
  de sa quête.

> **Implémenté** : `FQuestDifficultyRule` (réglages par défaut dans `QuestTypes.cpp`) et
> `FLocationDanger` transmis au donjon. Accès : Difficile au rang 1, Périlleuse au rang 2.
> Écarts : le code accepte encore plusieurs quêtes sur un donjon et applique alors la plus haute
> difficulté (à retirer, Donjons.md § 8) ; « Facile = donjon petit » ne réduit pas un lieu déjà
> de taille 1.

### 11.3 Pour que la progression reste sensible

1. **L'équipement et les sorts ne suivent pas le niveau** : une bonne épée trouvée reste un vrai
   gain.
2. **La maîtrise des compétences fait la différence** : parade plus large, coups plus rapides,
   moins d'endurance dépensée.
3. **Des lieux scénarisés ont un niveau fixe**, élevé ou bas. Ils servent de repères.

---

## 12. Interactions avec les autres systèmes

| Système | Lien |
|---|---|
| Bestiaire | Familles : résistances, profil d'IA, comportement de victoire |
| Donjons | Le thème fixe les familles ; la difficulté de la quête module niveau, élites et boss |
| Factions | Attaquer un membre fait chuter la réputation, celle de ses alliés et celle de la région (justice) |
| Quêtes | Difficulté et récompense liées ; une défaite fait passer du temps, donc des échéances peuvent tomber |
| Temps | Blessure soignée par le repos ; prison ; trajet jusqu'au village qui recueille le joueur |
| Discrétion (plus tard) | Attaque sournoise : gros multiplicateur contre une cible qui n'a pas repéré le joueur |

---

## 13. Premier jalon (prototype du combat)

Le plus petit ensemble qui permet de juger le ressenti :

1. Mêlée hybride avec les trois frappes, l'attaque chargée et deux armes (épée longue, masse).
2. Garde, parade, endurance et essoufflement (l'esquive peut attendre).
3. Trois types de dégâts physiques, avec résistances.
4. Deux familles : morts-vivants (squelette) et bandits (au bouclier), avec leur profil d'IA.
5. Gain de compétence au coup réussi.
6. Défaite : comportements **Abandonner** et **Détrousser**, plus la blessure.

Hors jalon : magie, arc, esquive, moral, capture, difficulté des quêtes.

## 14. Questions ouvertes

- Esquive : double appui ou touche dédiée ?
- Sauvegarde libre ou limitée aux lieux sûrs ?
- Attribut Chance : le garder ou non ?
- Reculer : coup d'en haut, ou un futur coup défensif propre ?
- Noms définitifs des écoles de magie.
