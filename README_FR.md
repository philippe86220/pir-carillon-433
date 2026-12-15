![Debian 13 Trixie](https://img.shields.io/badge/Debian-13%20Trixie-A81D33?logo=debian&logoColor=white)
![Arduino](https://img.shields.io/badge/Arduino-008184.svg?logo=arduino)
![Arduino IDE 1.8.19](https://img.shields.io/badge/IDE%20Arduino-1.8.19-00878F)
![328p](https://img.shields.io/badge/328p-FFFF00)
![MIT License](https://img.shields.io/badge/MIT%20License-FFFFFF)

[English version](README.md)

# Détecteur de mouvement qui fait sonner un carillon sans fil 433 MHz

![Montage](images/montage.JPG)
> Ce montage fait partie de mes premiers projets, je le conserve ici pour garder une trace du code et du câblage.

## But du projet

Ce montage **avertit d'un mouvement en faisant sonner un ou plusieurs carillons sans fil du commerce**.

Un détecteur infrarouge passif (PIR) surveille une pièce ou un passage. Dès qu'il détecte un mouvement, un ATmega328P réveillé de son sommeil envoie par radio, sur 433,92 MHz, **exactement les mêmes trames que les boutons d'origine des sonnettes**. Chaque carillon sonne comme si on avait appuyé sur son bouton. Deux sonnettes de marques différentes sont actuellement utilisées (TECKNET et SilverCrest), et en ajouter une autre ne demande qu'une ligne dans le programme. Tant que les mouvements continuent, l'alerte est répétée toutes les ~15 s.

Le montage fonctionne sur batterie LiPo. Il passe l'essentiel de son temps en sommeil profond et ne consomme presque rien en dehors des alertes.

```
 ┌──────────┐  mouvement   ┌─────────────┐  trames OOK ┌──────────────┐  433,92 MHz  ┌──────────────────────┐
 │ PIR      │ ───────────► │ ATmega328P  │ ──────────► │ Émetteur     │ ~~~~~~~~~~~► │ Carillon TECKNET     │
 │ (AS312)  │   (D2)       │ (veille)    │   (D7)      │ 433 MHz      │      │       └──────────────────────┘
 └──────────┘              └─────────────┘             └──────────────┘      │       ┌──────────────────────┐
                                                                             └~~~~~► │ Carillon SilverCrest │
                                                                                     └──────────────────────┘
```

### Première sonnette : TECKNET sans fil

Le récepteur est le carillon d'une sonnette sans fil du commerce, la **TECKNET « Sonnette sans fil extérieur étanche »** ([fiche Amazon](https://www.amazon.fr/gp/product/B0CHVVL3SY)) :

| Caractéristique           | Valeur annoncée                                                          |
| ------------------------- | ------------------------------------------------------------------------ |
| Bouton-émetteur           | étanche IP66                                                             |
| Portée                    | jusqu'à 400 m (en champ libre)                                           |
| Récepteurs                | 2 fournis dans le kit (**un seul est utilisé ici**)                      |
| Mélodies / volume         | 60 mélodies, 5 niveaux de volume                                         |
| Signal lumineux           | anneau de LED RVB clignotantes (utile pour les personnes malentendantes) |
| Alimentation du récepteur | 3 piles AA (non fournies)                                                |

Le carillon n'a subi **aucune modification**. Tout le travail consiste à :

1. **capturer et décoder** la trame radio envoyée par le bouton d'origine (clé **0x5EAD22**) ;
2. **la reproduire** avec un ATmega328P et un petit émetteur 433 MHz.

Le carillon connaît déjà le code de son bouton : aucun appairage n'est nécessaire.

### À l'intérieur du bouton d'origine

![Circuit du bouton-émetteur TECKNET](images/emetteur-tecknet.jpg)


Le circuit du bouton (marqué **33TX V1.0**) est construit autour d'un **CMOSTEK CMT2150A** (U1). Ce composant réunit dans une seule puce un émetteur OOK de 240 à 480 MHz et un **encodeur compatible 1527** (le format de l'EV1527), réglé ici sur 433,92 MHz grâce au quartz de 26 MHz (Y1). L'antenne est le ressort doré visible à gauche.

C'est ce qui explique le format de la trame décodée plus loin : 24 bits, codage 1/3 – 3/1 TE et synchronisation 1 TE + 31 TE, exactement le format 1527.

Pour utiliser le montage avec un autre carillon de la même famille, il suffit de capturer la trame de son bouton et de remplacer dans le programme la clé et, si besoin, la valeur de TE. Autre solution : mettre ce carillon en mode appairage (voir sa notice) et déclencher le montage pour qu'il apprenne la clé.

### Seconde sonnette : SilverCrest (Lidl)

Un second carillon, d'une autre marque, sonne en même temps que le premier. C'est la **sonnette sans fil SilverCrest** vendue chez Lidl (modèle **HG01041B**, IAN 271697, version 06/2016) :

| Caractéristique   | Valeur annoncée                             |
| ----------------- | ------------------------------------------- |
| Fréquence         | 433 MHz                                     |
| Portée            | jusqu'à 100 m (sans obstacle)               |
| Signal            | acoustique, optique ou les deux             |
| Mélodies / volume | 36 sonneries, 5 niveaux sonores             |
| Émetteur          | protégé contre les projections d'eau (IPX4) |

Sa trame a été capturée et décodée exactement comme celle de la TECKNET (sections 2 à 4). Elle utilise le **même format 1527**, avec un TE beaucoup plus court :

|                            | TECKNET                    | SilverCrest                |
| -------------------------- | -------------------------- | -------------------------- |
| Clé                        | **0x5EAD22**               | **0x053C81**               |
| Bits                       | `010111101010110100100010` | `000001010011110010000001` |
| TE                         | 476 µs                     | **207 µs**                 |
| GT (31 TE)                 | 14 756 µs                  | 6 417 µs                   |
| Durée d'une trame (128 TE) | ≈ 61 ms                    | ≈ 26,5 ms                  |

**L'appairage.** Ce récepteur doit apprendre le code de son émetteur : on appuie sur sa touche de synchronisation, puis on déclenche l'émetteur. Comme le montage envoie la clé du bouton SilverCrest d'origine, un récepteur déjà appairé avec ce bouton sonne directement. Autre possibilité : synchroniser le récepteur directement avec le montage, en passant la main devant le PIR pendant que le récepteur est en mode synchronisation.

> **Des sonnettes à petit prix.** On trouve régulièrement des sonnettes sans fil 433 MHz en promotion pour moins de 10 €. Tant qu'elles utilisent un code fixe au format 1527, en ajouter une ne demande qu'une capture `rtl_433`, un décodage et **une ligne dans le programme** (voir section 6.2).

## Contenu de ce document

1. vocabulaire : OOK, TE, GT, trame ;
2. comment capturer la trame avec une clé RTL-SDR et `rtl_433` ;
3. comment la décoder **à la main** à partir des durées brutes ;
4. comment ont été déterminés **TE** et **GT**, ce qu'ils représentent, et la vérification que le montage reproduit fidèlement la trame ;
5. le matériel et son alimentation (schéma, choix des diodes) ;
6. comment le programme Arduino reproduit exactement cette trame (avec l'explication de l'opérateur ternaire) ;
7. comment fonctionne la mise en veille du 328P, en principe et dans le code ;
8. un résumé de la méthode, et comment ajouter une sonnette.

---

## 1. Un peu de vocabulaire

| Terme                                        | Signification                                                                                                                                                                   |
| -------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| **433,92 MHz**                               | Fréquence utilisée par la plupart des sonnettes, télécommandes et capteurs sans fil bon marché.                                                                                 |
| **OOK** (*On-Off Keying*)                    | La modulation la plus simple : l'émetteur envoie la porteuse (**on**) ou rien (**off**). C'est une modulation, pas une norme : elle ne dit rien sur la façon de coder les bits. |
| **PWM** (modulation par largeur d'impulsion) | La façon dont les bits sont codés ici : c'est la **durée** de l'impulsion (et du silence qui suit) qui indique si l'on transmet un 0 ou un 1.                                   |
| **TE** (*temps élémentaire*)                 | La durée de base. Toutes les autres durées en sont des multiples.                                                                                                               |
| **GT** (*guard time*, temps de garde)        | Le long silence qui sépare deux trames et permet au récepteur de savoir où une trame commence.                                                                                  |
| **Trame**                                    | Un envoi complet de la clé : une impulsion de synchronisation + le silence GT, puis les 24 bits. L'émetteur la répète de nombreuses fois.                                       |

La sonnette utilise un codage de la famille **EV1527** (puce d'encodage très répandue, et ses clones HS1527, RT1527…). Ce codage est fixe : seules la clé et la valeur exacte de TE changent d'un émetteur à l'autre.

---

## 2. Capturer la trame

Matériel : une clé USB **RTL-SDR** (récepteur radio logiciel à base de RTL2832U) et `rtl_433`.

Installation sous Debian 13 :

```bash
sudo apt install rtl-433 rtl-sdr
```

Capture des impulsions brutes dans un fichier :

```bash
rtl_433 -w capture_bouton.ook
```

On appuie sur le bouton de la sonnette (une ou deux fois), puis on arrête avec `Ctrl+C`. Pendant l'enregistrement, `rtl_433` affiche aussi en direct ce que ses décodeurs reconnaissent (voir 3.5).

### Les captures utilisées dans ce document

Les démonstrations s'appuient sur trois enregistrements, faits avec la même clé RTL-SDR :

| Capture | Émetteur enregistré                                                                                            | Utilisée dans                                                                                                    |
| ------- | -------------------------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------- |
| **A**   | **Le bouton TECKNET d'origine** (puce CMT2150A), deux appuis : `capture_bouton.ook`                            | Décodage manuel (section 3), mesure de TE (4.1), troncature du silence de fin (4.2), structure de la trame (4.3) |
| **B**   | **Le montage Arduino** (émetteur FS1000A), envoyant la clé TECKNET 0x5EAD22, 60 trames : `capture_montage.ook` | Mesure réelle de GT sur le montage (4.2), vérification que le montage reproduit fidèlement le bouton (4.4)       |
| **C**   | **Le bouton SilverCrest d'origine** : `capture_silvercrest.ook`                                                | Clé 0x053C81, TE ≈ 207 µs (seconde sonnette), mesure réelle de GT (4.2)                                          |

Les trois fichiers sont fournis dans le dépôt : chacun peut refaire les mesures.

La démarche suit l'ordre logique : on analyse d'abord le **bouton d'origine** (A), on écrit le programme qui le reproduit, puis on **vérifie** le montage (B) en le comparant au bouton.

### Format du fichier `.ook` (capture A)

Le fichier est découpé en **blocs**. Un bloc est tout ce que `rtl_433` écrit entre une ligne `;received` et la ligne `;end` qui suit : une suite d'impulsions qu'il a jugées liées, parce qu'aucun silence trop long ne les sépare. Dès qu'un silence dépasse sa limite de découpage (voir 4.2), il ferme le bloc et en commence un nouveau à l'impulsion suivante. La ligne `;ook N pulses` indique combien d'impulsions contient le bloc.

Pour un appui sur le bouton TECKNET, on trouve trois sortes de blocs :

| Bloc             | Contenu                                                                                         | Où                                                  |
| ---------------- | ----------------------------------------------------------------------------------------------- | --------------------------------------------------- |
| `;ook 1 pulses`  | l'impulsion de synchronisation seule (1 TE), suivie de GT                                       | au début de chaque appui                            |
| `;ook 25 pulses` | les 24 bits d'une trame, puis l'impulsion de synchronisation de la trame suivante, suivie de GT | tout le reste de l'appui : c'est le bloc « normal » |
| `;ook 24 pulses` | les 24 bits de la dernière trame, sans synchronisation après                                    | à la fin de chaque appui                            |

Un bloc ne correspond donc pas exactement à une trame : `rtl_433` coupe à chaque long silence, c'est-à-dire juste **après** chaque synchronisation. La synchronisation, qui annonce la trame suivante, se retrouve ainsi à la fin du bloc précédent.

Voici le début du deuxième bloc de la capture A, le premier bloc normal :

```
;received 2026-12-14 09:58:13.657314+0100
;ook 25 pulses
;freq1 433915904
;centerfreq 433920000 Hz
;samplerate 250000 Hz
...
508 1408
1448 464
488 1408
1448 456
...
484 14524
;end
```

- Les lignes qui commencent par `;` sont des informations : 25 impulsions, fréquence réelle de 433,916 MHz (l'émetteur est décalé d'environ -4 kHz, ce qui est normal et sans conséquence), etc.
- Chaque ligne de données contient **deux nombres en microsecondes** :
  **durée de l'impulsion** (porteuse présente) puis **durée du silence** qui suit.

La capture A contient deux appuis sur le bouton (à 09:58:13 et à 09:58:17), soit 74 blocs en tout. Les blocs semblent arriver par paquets, à environ 0,52 s d'intervalle. Ce n'est pas le signal : c'est simplement la taille des tampons de lecture de `rtl_433` (131 072 échantillons à 250 kHz ≈ 0,52 s).

---

## 3. Décoder la trame à la main (capture A)

### 3.1 Trier les durées

En regardant les 25 lignes d'un bloc, on remarque qu'il n'existe que **deux familles de durées** (plus un très long silence à la fin) :

- des durées **courtes**, autour de 450 à 510 µs ;
- des durées **longues**, autour de 1400 à 1460 µs, soit **environ 3 fois plus**.

Et sur chaque ligne, on trouve toujours **une courte et une longue** :

| Ligne      | Impulsion | Silence | Motif        |
| ---------- | --------- | ------- | ------------ |
| `508 1408` | courte    | longue  | court + long |
| `1448 464` | longue    | courte  | long + court |

### 3.2 La règle de décodage

> **Impulsion courte + silence long → bit 0**
> **Impulsion longue + silence court → bit 1**

Chaque bit dure donc toujours **4 TE** au total (1 + 3 ou 3 + 1). Seule la position de la « coupure » change :

```
Bit 0 :   ┌──┐
          │  │
        ──┘  └──────────    1 TE haut + 3 TE bas
          ←1→←────3────→

Bit 1 :   ┌────────┐
          │        │
        ──┘        └────    3 TE haut + 1 TE bas
          ←───3───→←1→
```

### 3.3 Application à un bloc

Deuxième bloc de la capture A (premier bloc complet) :

| #   | Impulsion (µs) | Silence (µs) | Motif                                                                                | Bit   |
| --- | -------------- | ------------ | ------------------------------------------------------------------------------------ | ----- |
| 1   | 508            | 1408         | court + long                                                                         | **0** |
| 2   | 1448           | 464          | long + court                                                                         | **1** |
| 3   | 488            | 1408         | court + long                                                                         | **0** |
| 4   | 1448           | 456          | long + court                                                                         | **1** |
| 5   | 1448           | 460          | long + court                                                                         | **1** |
| 6   | 1444           | 468          | long + court                                                                         | **1** |
| 7   | 1444           | 452          | long + court                                                                         | **1** |
| 8   | 500            | 1404         | court + long                                                                         | **0** |
| 9   | 1444           | 468          | long + court                                                                         | **1** |
| 10  | 488            | 1408         | court + long                                                                         | **0** |
| 11  | 1452           | 452          | long + court                                                                         | **1** |
| 12  | 500            | 1408         | court + long                                                                         | **0** |
| 13  | 1444           | 464          | long + court                                                                         | **1** |
| 14  | 1440           | 468          | long + court                                                                         | **1** |
| 15  | 484            | 1412         | court + long                                                                         | **0** |
| 16  | 1452           | 456          | long + court                                                                         | **1** |
| 17  | 496            | 1404         | court + long                                                                         | **0** |
| 18  | 500            | 1412         | court + long                                                                         | **0** |
| 19  | 1440           | 460          | long + court                                                                         | **1** |
| 20  | 496            | 1416         | court + long                                                                         | **0** |
| 21  | 484            | 1408         | court + long                                                                         | **0** |
| 22  | 504            | 1404         | court + long                                                                         | **0** |
| 23  | 1448           | 456          | long + court                                                                         | **1** |
| 24  | 500            | 1416         | court + long                                                                         | **0** |
| 25  | 484            | **14524**    | impulsion de synchronisation + **GT** (silence noté tronqué par `rtl_433`, voir 4.2) | —     |

### 3.4 Des bits à la clé

On regroupe les 24 bits par paquets de 4 (un chiffre hexadécimal) :

```
0101 1110 1010 1101 0010 0010
  5    E    A    D    2    2      →  clé = 0x5EAD22
```

Les 70 blocs complets de la capture A donnent exactement la même suite de bits.

### 3.5 Vérification avec le décodeur de rtl_433

Pendant l'enregistrement de la capture A, `rtl_433` affiche aussi le résultat de son décodeur *Generic-Remote* (famille EV1527), à chaque trame :

```
model     : Generic-Remote     House Code: 24237
Command   : 34                 Tri-State : ZZ1XXX1Z0X0X
```

- House Code 24237 en décimal = **0x5EAD** (les 16 premiers bits) ;
- Command 34 en décimal = **0x22** (les 8 derniers bits).

On retrouve bien **0x5EAD22**.

> **Attention avec `rtl_433 -A` :** l'analyseur affiche `codes : {25}a152dd8`. Ce n'est pas une autre clé : l'analyseur prend la convention inverse (impulsion courte = 1) et compte la 25e impulsion du bloc (l'impulsion de synchronisation de la trame suivante) comme un 25e bit. En inversant les bits, `a152dd` redonne `5ead22`.

---

## 4. Comment ont été déterminés TE et GT

### 4.1 TE, le temps élémentaire (capture A)

TE se mesure sur les durées enregistrées par `rtl_433`. Voici les moyennes sur les 70 trames complètes de la capture A (1680 bits) :

| Durée mesurée                              | Moyenne     | Plage       |
| ------------------------------------------ | ----------- | ----------- |
| Impulsion courte                           | 496 µs      | 484 – 512   |
| Silence court                              | 457 µs      | 448 – 468   |
| Impulsion longue                           | 1447 µs     | 1436 – 1456 |
| Silence long                               | 1410 µs     | 1400 – 1420 |
| **Période d'un bit** (impulsion + silence) | **1905 µs** | 1892 – 1928 |

On remarque que les **impulsions paraissent un peu plus longues** et les **silences un peu plus courts** qu'ils ne le sont réellement. C'est normal : le récepteur décide « porteuse présente » quand le signal dépasse un seuil, et selon le niveau du signal, ce seuil allonge ou raccourcit légèrement chaque impulsion. Ce qui est ajouté à l'impulsion est retiré au silence, donc **la somme reste juste**.

Deux façons fiables de calculer TE :

- **Par la période :** un bit dure 4 TE, donc TE = 1905 / 4 = **476 µs** ;
- **Par la moyenne impulsion courte / silence court**, qui compense l'effet de seuil : (496 + 457) / 2 = **476 µs**.

Les deux méthodes donnent **TE = 476 µs**, la valeur utilisée dans le programme.

> **TE n'est pas universel.** Il dépend de la puce d'encodage et de son réglage : résistance de l'oscillateur sur un EV1527, configuration interne sur un CMT2150A. Il varie d'un modèle à l'autre (en général entre 200 et 500 µs environ : 476 µs pour la TECKNET, 207 µs pour la SilverCrest), et un peu d'un exemplaire à l'autre. Il faut le mesurer pour chaque émetteur.

### 4.2 GT, le temps de garde (captures A, B et C)

GT est le long silence qui sépare deux trames. Sa valeur se démontre en deux temps : la capture A montre pourquoi on **ne peut pas**, en général, le lire dans le dernier silence d'un bloc `.ook`, et les captures B et C permettent de le **mesurer** réellement, sur le montage et sur la SilverCrest.

#### Le piège de la capture A (TECKNET)

À la fin de chaque bloc de la capture A, on trouve une impulsion courte suivie d'un très long silence, par exemple `484 14524`. On serait tenté d'en déduire GT : 14 524 / 476 ≈ 30,5 TE. **Ce serait une erreur : ce dernier silence n'est pas une vraie mesure.**

**Ce que fait `rtl_433` :** pour découper le signal en blocs d'acquisition, il considère qu'un bloc est terminé quand le silence dépasse **10 fois la plus longue impulsion du bloc en cours**, avec un minimum de 10 ms (10 004 µs dans les fichiers).

> **Source :** cette règle a d'abord été déduite des captures, puis vérifiée dans le code source de `rtl_433` ([`include/pulse_data.h`](https://github.com/merbanan/rtl_433/blob/master/include/pulse_data.h) et [`src/pulse_detect.c`](https://github.com/merbanan/rtl_433/blob/master/src/pulse_detect.c)). Les constantes qui la fixent sont :
> 
> ```c
> #define PD_MAX_PULSES     1200 // nombre maximal d'impulsions par bloc
> #define PD_MIN_GAP_MS     10   // silence minimal (ms) pour clore un bloc
> #define PD_MAX_GAP_MS     100  // au-delà de 100 ms, le bloc est toujours clos
> #define PD_MAX_GAP_RATIO  10   // rapport silence / plus longue impulsion
> ```
> 
> Un bloc est clos quand le silence dépasse **à la fois** 10 × la plus longue impulsion **et** 10 ms, ou dans tous les cas au-delà de 100 ms. `PD_MAX_PULSES` explique aussi les blocs de 1200 impulsions des captures B et C : quand `rtl_433` ne coupe pas entre les trames, il force la fin du bloc au bout de 1200 impulsions. Il clôt alors le bloc et inscrit comme dernier silence cette limite, et non la durée réelle du silence (il ne l'a pas mesurée jusqu'au bout). On le vérifie sur la capture A :

| Bloc (capture A) | Plus longue impulsion | × 10      | Dernier silence noté |
| ---------------- | --------------------- | --------- | -------------------- |
| 2                | 1452 µs               | 14 520 µs | 14 524 µs            |
| 4                | 1456 µs               | 14 560 µs | 14 564 µs            |
| 65               | 1448 µs               | 14 480 µs | 14 484 µs            |

Sur les 70 blocs complets, le dernier silence vaut **toujours** 10 × la plus longue impulsion + 4 µs : il ne prend d'ailleurs que trois valeurs, 14 484, 14 524 et 14 564 µs (sur 4, 46 et 20 blocs), selon que la plus longue impulsion mesure 1448, 1452 ou 1456 µs. Si c'était une vraie mesure, le silence varierait indépendamment des impulsions. Ce chiffre dit seulement que le vrai silence est **au moins** aussi long, sans donner sa valeur.

La valeur retenue, **31 TE**, vient du format 1527 lui-même, que le bouton TECKNET utilise (son encodeur, le CMT2150A, est compatible 1527). Dans ce format, la synchronisation qui sépare deux trames vaut **1 TE haut + 31 TE bas**. Le programme reproduit donc ce format :

```cpp
delayMicroseconds(31 * s.te);   // GT : 31 × 476 = 14 756 µs pour la TECKNET
```

Le carillon TECKNET sonne de façon fiable avec cette valeur.

#### Une mesure réelle sur la capture B (montage TECKNET)

Sur la capture B, faite sur le montage, le résultat est différent : `rtl_433` **ne coupe pas** entre les trames. Il les regroupe dans de grands blocs (`;ook 1200 pulses`, sa taille maximale de bloc), et le silence qui suit chaque impulsion de synchronisation est cette fois **réellement mesuré** :

```
504 14532     ← impulsion de synchronisation (1 TE) + silence (GT)
508 1384      ← premier bit de la trame suivante
```

Sur les 60 silences de synchronisation de la première alerte, la moyenne est de **14 453 µs** (de 14 400 à 14 564 µs), soit environ **30,7 TE** pour le TE de 471 µs mesuré sur ce montage. C'est bien les 31 TE programmés (14 756 µs), à l'effet de seuil près, qui raccourcit un peu les silences, et à l'horloge interne du 328P près, environ 1 % trop rapide.

Pourquoi `rtl_433` ne coupe-t-il pas ici ? Le vrai silence (environ 14 450 µs) est juste **en dessous** de la limite de découpage (10 × 1444 à 1464 µs, soit 14 440 à 14 640 µs selon le bloc), alors que celui du bouton est juste au-dessus. La limite et le silence sont si proches que de petites différences de mesure suffisent à faire basculer `rtl_433` d'un comportement à l'autre : une raison de plus pour ne jamais lire GT dans le dernier silence d'un bloc.

#### La mesure réelle sur la capture C (SilverCrest)

Sur la capture C (bouton SilverCrest d'origine), le TE est si court que le silence entre deux trames (31 × 208 ≈ 6 450 µs) reste **sous** la limite de découpage de `rtl_433`. Il est sous 10 × la plus longue impulsion (10 × 648 ≈ 6 480 µs), mais surtout **sous le minimum de 10 ms**. Même avec des impulsions plus courtes, qui abaisseraient la limite des 10 fois, `rtl_433` ne pourrait donc **jamais** couper entre les trames de cette sonnette : un GT d'environ 6,4 ms ne peut pas dépasser 10 ms. C'est ce qui rend cette capture particulièrement intéressante. `rtl_433` ne sépare donc plus les trames : il en regroupe 48 par bloc (`;ook 1200 pulses`), et le silence entre deux trames est cette fois **réellement mesuré** :

```
228 6436      ← impulsion de synchronisation (1 TE) + silence (GT)
236 604       ← premier bit de la trame suivante
```

6 436 µs pour un TE de 208 µs, soit **31 TE** : c'est la preuve expérimentale de la valeur de GT.

> **Pour mesurer le vrai silence d'une sonnette à TE long** comme la TECKNET, il faut regarder le signal brut au lieu du fichier `.ook` : enregistrer avec `rtl_433 -w capture.cu8`, puis ouvrir le fichier dans un logiciel comme **URH** (Universal Radio Hacker) ou dans le visualiseur en ligne de rtl_433 (triq.org/pdv).

#### Récapitulatif : pourquoi `rtl_433` coupe ou ne coupe pas

`rtl_433` lit les impulsions au fur et à mesure et retient la plus longue reçue depuis le début du bloc. Après chaque impulsion, il mesure le silence qui suit et **ferme le bloc** dans trois cas :

1. le silence dépasse **à la fois** 10 × la plus longue impulsion du bloc **et** 10 ms ;
2. le silence dépasse **100 ms**, quoi qu'il arrive ;
3. le bloc atteint **1200 impulsions** : la coupure est forcée.

![Règle de fin de bloc de rtl_433](images/diagramme_decoupage.png)

*Règle de fin de bloc appliquée à chaque silence (cas 1 et 2). Le cas 3 ne dépend pas du silence mais du nombre d'impulsions : il s'y ajoute indépendamment.*

| Capture             | Silence de synchronisation         | Plus longue impulsion × 10 | Coupure entre les trames ?                                           | Blocs obtenus                 |
| ------------------- | ---------------------------------- | -------------------------- | -------------------------------------------------------------------- | ----------------------------- |
| A (bouton TECKNET)  | au moins 14 500 µs (non mesurable) | 14 480 à 14 560 µs         | **Oui** (cas 1)                                                      | `;ook 1`, `25` et `24 pulses` |
| B (montage TECKNET) | ≈ 14 450 µs                        | ≈ 14 440 à 14 640 µs       | **Non** : le silence reste en dessous                                | `;ook 1200 pulses` (cas 3)    |
| C (SilverCrest)     | ≈ 6 436 µs                         | ≈ 6 480 µs                 | **Non** : sous 10 × l'impulsion, et surtout sous le minimum de 10 ms | `;ook 1200 pulses` (cas 3)    |

Dans tous les cas, la fin d'un envoi ferme le dernier bloc. Après la dernière trame, le silence dure plusieurs secondes (fin de l'appui ou attente `TEMPO`), mais `rtl_433` n'attend pas les 100 ms du cas 2 : le bloc est clos **dès que le cas 1 est rempli**, c'est-à-dire dès que le silence dépasse à la fois 10 × la plus longue impulsion et 10 ms. La valeur notée est alors cette limite : `504 14564` à la fin de la première alerte de la capture B (10 × 1456 + 4), `644 10004` à la fin de la capture C (minimum de 10 ms, puisque 10 × 648 = 6 480 µs est inférieur). Le cas 2 ne joue que si la plus longue impulsion dépasse 10 ms, ce qui n'arrive pas avec ces sonnettes. D'où les blocs plus courts de fin d'envoi, comme `;ook 299 pulses` (capture B) ou `;ook 600 pulses` (capture C).

**À retenir :** quand `rtl_433` coupe entre les trames (capture A), le dernier silence de chaque bloc n'est qu'une limite de découpage, pas une mesure. Quand il ne coupe pas (captures B et C), le silence de synchronisation est réellement mesuré à l'intérieur des blocs.

#### Rôle de GT dans la trame

C'est un silence beaucoup plus long que tout ce qui existe dans les bits (3 TE au maximum). Quand le récepteur le voit, il sait qu'une trame vient de se terminer et que la suivante va commencer. Sans ce repère, il ne pourrait pas savoir où se trouve le premier bit.

### 4.3 Structure complète d'une trame (format commun aux deux sonnettes)

La structure est la même pour toutes les sonnettes au format 1527. Seule la valeur de TE change :

```
│◄─ synchro ─►│◄──────────────────── 24 bits × 4 TE = 96 TE ────────────────────►│
 1 TE + GT (31 TE)  bit 1    bit 2    bit 3          ...             bit 24
 impulsion + silence 0        1        0                              0
```

**La synchronisation précède chaque trame.** La capture A le montre bien : chaque appui commence par un bloc d'**une seule impulsion** (`512 10004`), qui est l'impulsion de synchronisation suivie de son long silence, et se termine par un bloc de **24 impulsions** seulement, car la dernière trame n'est suivie d'aucune synchronisation. Ces 24 impulsions sont les 24 bits de la clé : décodées, elles redonnent bien 0x5EAD22. Le 24e bit est un 0 (impulsion courte, `496`) : son silence, normalement de 3 TE, se prolonge jusqu'à la fin de l'émission, et `rtl_433` y inscrit sa limite tronquée (`496 14524`) au lieu de 1 400 µs environ. Ce premier bloc contient donc **1 TE + GT** : l'impulsion de 512 µs est le TE (allongé par l'effet de seuil), et le silence de 10 004 µs est GT, **tronqué** lui aussi. Avec une seule impulsion de 512 µs, la règle des 10 fois donnerait 5 120 µs : c'est le minimum de 10 ms de `rtl_433` qui s'applique, d'où 10 004 µs. Le vrai silence est bien plus long : comme entre toutes les trames du bouton, il dépasse la limite de découpage des blocs suivants (au moins 14 500 µs environ, voir 4.2). On retrouve la même valeur à la fin de la capture C (`644 10004`), pour la même raison.

Le programme reproduit exactement cet ordre : synchronisation (1 TE haut + 31 TE bas), puis les 24 bits, pour chaque trame (voir 6.4). Ainsi, même la première trame est précédée de son repère de synchronisation.

Une trame dure 1 TE + 31 TE + 96 TE = **128 TE** :

| Sonnette    | TE     | Durée d'une trame | 60 répétitions |
| ----------- | ------ | ----------------- | -------------- |
| TECKNET     | 476 µs | ≈ 61 ms           | ≈ 3,6 s        |
| SilverCrest | 207 µs | ≈ 26,5 ms         | ≈ 1,6 s        |

**Pourquoi répéter la trame ?** Le récepteur d'un carillon a besoin de quelques trames pour régler son gain et « s'accrocher ». Il exige souvent de recevoir deux trames identiques avant de sonner. Le bouton TECKNET envoie lui-même **36 trames par appui** (environ 2,1 s) : c'est ce que montrent les deux appuis de la capture A. Lors des essais, le carillon ne sonnait de façon fiable qu'à partir d'une vingtaine de répétitions. Le programme en envoie 60, ce qui laisse une bonne marge.

### 4.4 Le montage reproduit-il fidèlement le bouton ? (captures A et B)

La capture B a été faite sur le montage, programmé pour envoyer uniquement la clé TECKNET (TE = 476 µs), avec la synchronisation avant les bits comme dans le programme final. On peut la comparer à celle du bouton d'origine (capture A) :

|                            | Bouton d'origine (capture A)                           | Montage (capture B)             |
| -------------------------- | ------------------------------------------------------ | ------------------------------- |
| Clé décodée                | 0x5EAD22                                               | **0x5EAD22**                    |
| Bit 0 (impulsion, silence) | `496 1410` (en moyenne)                                | `509 1376` (en moyenne)         |
| Bit 1 (impulsion, silence) | `1447 457` (en moyenne)                                | `1444 443` (en moyenne)         |
| Période d'un bit           | 1905 µs (TE = 476 µs)                                  | 1886 µs (TE = 471 µs)           |
| Début d'un envoi           | bloc d'une seule impulsion (synchronisation)           | **idem**                        |
| Fin d'un envoi             | dernière trame de 24 impulsions (sans synchronisation) | **idem**                        |
| Silence de synchronisation | non mesurable (tronqué par `rtl_433`)                  | 14 453 µs en moyenne (voir 4.2) |
| Trames envoyées            | 36 par appui                                           | 60 par alerte                   |

La clé est identique, et la période d'un bit ne diffère que d'environ 1 %. Ce petit écart vient de l'horloge interne du 328P, qui n'est pas aussi précise qu'un quartz, et de la durée d'exécution de `digitalWrite()`. Il reste largement dans la tolérance du carillon. La structure est également identique : chaque envoi commence par une impulsion de synchronisation isolée et se termine par une trame de 24 impulsions, exactement comme avec le bouton. Le programme reproduit donc le bouton jusque dans l'ordre de ses impulsions.

Pour la SilverCrest, la vérification s'est faite directement sur le récepteur : il sonne avec la trame envoyée par le montage.

---

## 5. Le matériel

### 5.1 Schéma

![Schéma du détecteur de mouvement](schema/schema.png)

### 5.2 Nomenclature

| Repère     | Composant                                        | Rôle / branchement                                                            |
| ---------- | ------------------------------------------------ | ----------------------------------------------------------------------------- |
| U1         | ATmega328P-PU                                    | Horloge **interne 8 MHz** (XTAL1/XTAL2 non câblés)                            |
| R1         | Résistance 10 kΩ                                 | Rappel de RESET (broche 1) au VCC                                             |
| C1, C2     | Condensateurs 100 nF                             | Découplage de VCC (broche 7) et AVCC (broche 20)                              |
| U2         | Shield PIR Wemos D1 mini (capteur AS312)         | Sortie D3 du shield → **PD2 / INT0 / PCINT18** (broche 4 du 328P, D2 Arduino) |
| D1, D2     | Diodes 1N4007 en série                           | Abaissent la tension d'alimentation du PIR (voir 5.3)                         |
| RF_433_MHZ | Émetteur 433,92 MHz OOK (type FS1000A, kwmobile) | DATA → **PD7** (broche 13 du 328P, D7 Arduino) ; VCC ; GND                    |
| —          | Carillons TECKNET et SilverCrest                 | Récepteurs du commerce, non modifiés (voir « But du projet »)                 |
| —          | Batterie LiPo 1S + module chargeur               | Sortie BAT du chargeur → interrupteur → VCC                                   |
| —          | Interrupteur à glissière                         | Coupe l'alimentation générale                                                 |

> Dans l'IDE, il faut choisir une définition de carte réglée sur **8 MHz interne** (par exemple MiniCore). Sinon, `delayMicroseconds()` calcule mal et toutes les durées sont fausses.

### 5.3 L'alimentation

Tout le montage fonctionne directement sur une batterie LiPo, sans régulateur. Sa tension varie de **4,2 V** (pleine) à environ **3,3 V** (à recharger).

| Élément            | Plage de fonctionnement                                           | Alimentation              |
| ------------------ | ----------------------------------------------------------------- | ------------------------- |
| ATmega328P à 8 MHz | 2,7 à 5,5 V                                                       | VCC directement           |
| Émetteur 433 MHz   | 3,5 à 12 V (plus la tension est haute, plus la portée est grande) | VCC directement           |
| Capteur PIR AS312  | 2,7 à 3,3 V conseillé, **3,6 V maximum absolu**                   | **VCC à travers D1 + D2** |

**Pourquoi deux diodes ?** Batterie pleine, le PIR recevrait 4,2 V, bien au-dessus de son maximum de 3,6 V. Chaque diode en série fait chuter la tension. Comme le PIR ne consomme qu'environ 15 µA, la chute d'une 1N4007 n'est que d'environ **0,4 V** (et non 0,7 V, valeur valable vers 10 mA). Une seule diode laisserait donc encore 3,75 V : il en faut deux.

Mesures réelles sur le montage, batterie à 4,16 V :

| Point                             | Tension                       |
| --------------------------------- | ----------------------------- |
| Batterie / VCC / broche 7 du 328P | 4,16 V                        |
| Émetteur 433 MHz                  | 4,16 V                        |
| PIR avec une seule diode          | 3,74 V ❌ (au-dessus de 3,6 V) |
| PIR, après D1 + D2                | **3,35 V** ✔                  |

Plage de fonctionnement qui en découle :

| Batterie | PIR (≈ batterie − 0,8 V)                                           |
| -------- | ------------------------------------------------------------------ |
| 4,2 V    | ≈ 3,35 V ✔                                                         |
| 3,7 V    | ≈ 2,9 V ✔                                                          |
| 3,5 V    | ≈ 2,7 V (limite basse du PIR et de l'émetteur : il faut recharger) |

**Pour une prochaine version de la carte**, un régulateur LDO à très faible consommation propre, comme le **MCP1700-3302** (environ 1,6 µA) ou le **HT7333**, remplacerait avantageusement les deux diodes. Il fournit 3,3 V stables tant que la batterie est au-dessus de 3,3 V, et le PIR reste dans sa plage sur toute la décharge.

> **Note sur la carte v1.0 :** sur le circuit d'origine, la broche 3V3 du PIR était reliée directement au VCC par deux pistes, une sur chaque face. Ces deux pistes ont été coupées, les diodes ajoutées en fil volant, et un fil rétablit la liaison entre l'interrupteur et le VCC du 328P, qui passait par cette pastille.

---

## 6. Le programme

### 6.1 Code complet

```cpp
#include <avr/sleep.h>

#define TEMPO 10                 // secondes

#define PIR_PIN 2                // PD2 = PCINT18
#define OOK_PIN 7

struct Sonnette {
  const char* code;      // 24 bits sous forme de texte
  uint16_t    te;        // temps élémentaire en µs
  uint8_t     repet;     // nombre de trames
};

const Sonnette sonnettes[] = {
  { "010111101010110100100010", 476, 60 },   // TECKNET 0x5EAD22
  { "000001010011110010000001", 207, 60 },   // SilverCrest 0x053C81
};

const uint8_t NB_SONNETTES = sizeof(sonnettes) / sizeof(sonnettes[0]);

ISR(PCINT2_vect) {}              // réveil seulement

void sendOOKBit(char bit, uint16_t te) {
  digitalWrite(OOK_PIN, HIGH);
  delayMicroseconds(bit == '1' ? 3 * te : te);
  digitalWrite(OOK_PIN, LOW);
  delayMicroseconds(bit == '1' ? te : 3 * te);
}

void envoyerTrame(const Sonnette& s) {
  for (uint8_t r = 0; r < s.repet; r++) {
    digitalWrite(OOK_PIN, HIGH);
    delayMicroseconds(s.te);       // impulsion de synchronisation
    digitalWrite(OOK_PIN, LOW);
    delayMicroseconds(31 * s.te);  // GT
    for (uint8_t i = 0; i < 24; i++) sendOOKBit(s.code[i], s.te);
  }
}

void entrerEnSommeil() {
  digitalWrite(OOK_PIN, LOW);
  ADCSRA &= ~(1 << ADEN);
  set_sleep_mode(SLEEP_MODE_PWR_DOWN);

  noInterrupts();
  PCMSK2 = bit(PCINT18);                  // surveiller D2 seulement
  PCIFR  = bit(PCIF2);                    // effacer un éventuel flag
  PCICR |= bit(PCIE2);

  if (digitalRead(PIR_PIN) == HIGH) {     // mouvement apparu entre-temps :
    PCICR &= ~bit(PCIE2);                 // on ne dort pas, loop() va sonner
    interrupts();
    return;                               // sortie immédiate de la fonction
  }

  sleep_enable();
  // sleep_bod_disable();                 // optionnel : DOIT rester juste ici
  interrupts();
  sleep_cpu();                            // dort jusqu'à un changement sur D2

  sleep_disable();
  PCICR &= ~bit(PCIE2);
}

void setup() {
  pinMode(OOK_PIN, OUTPUT);
  digitalWrite(OOK_PIN, LOW);
  pinMode(PIR_PIN, INPUT);
}

void loop() {
  if (digitalRead(PIR_PIN) == HIGH) {     // mouvement : on avertit
    for (uint8_t n = 0; n < NB_SONNETTES; n++) envoyerTrame(sonnettes[n]);
    delay(TEMPO * 1000UL);
  } else {
    entrerEnSommeil();                    // aucun mouvement : on dort
  }
}
```

### 6.2 La description des sonnettes

Chaque sonnette est décrite par trois informations : sa clé, son TE et le nombre de trames à envoyer. Plutôt que de multiplier les variables, on les regroupe dans une **structure** :

```cpp
struct Sonnette {
  const char* code;      // 24 bits sous forme de texte
  uint16_t    te;        // temps élémentaire en µs
  uint8_t     repet;     // nombre de trames
};
```

`struct` crée un nouveau type, `Sonnette`, qui contient ces trois champs. On accède ensuite à chacun avec un point : `s.code`, `s.te`, `s.repet`.

Les sonnettes sont rangées dans un **tableau** de structures :

```cpp
const Sonnette sonnettes[] = {
  { "010111101010110100100010", 476, 60 },   // TECKNET 0x5EAD22
  { "000001010011110010000001", 207, 60 },   // SilverCrest 0x053C81
};
```

- Chaque ligne entre accolades remplit les trois champs, dans l'ordre de la structure.
- La **clé** est écrite sous forme de **texte** : 24 caractères `'0'` ou `'1'`. Le premier caractère est le bit de poids fort, c'est-à-dire le premier bit envoyé. On recopie ainsi directement la suite de bits trouvée au décodage manuel. Le compilateur ajoute de lui-même le caractère nul `'\0'` qui termine toute chaîne en C.
- `const` indique que ces données ne changent jamais.

```cpp
const uint8_t NB_SONNETTES = sizeof(sonnettes) / sizeof(sonnettes[0]);
```

`sizeof` donne une taille en octets : celle du tableau entier, divisée par celle d'un élément, donne le **nombre de sonnettes**. Ce nombre se calcule à la compilation : on n'a jamais à le mettre à jour à la main.

**Ajouter une sonnette** ne demande donc qu'**une ligne** dans le tableau :

```cpp
  { "xxxxxxxxxxxxxxxxxxxxxxxx", TE_mesuré, 60 },   // marque, clé en hexadécimal
```

GT n'est plus une constante : il se calcule pour chaque sonnette à partir de son propre TE (`31 * s.te`).

### 6.3 L'opérateur ternaire `? :`

C'est la seule écriture un peu inhabituelle du programme. Sa forme générale est :

```
condition ? valeur_si_vrai : valeur_si_faux
```

C'est un **« si… alors… sinon » qui produit une valeur**. On peut donc le placer directement là où une valeur est attendue, ici comme argument de `delayMicroseconds()`.

```cpp
delayMicroseconds(bit == '1' ? 3 * te : te);
```

se lit : « attendre **3 TE si le bit vaut '1'**, **sinon** attendre **1 TE** ». Ici, `te` est le TE de la sonnette en cours d'envoi, transmis en paramètre à la fonction.

C'est exactement équivalent à :

```cpp
if (bit == '1') {
  delayMicroseconds(3 * te);
} else {
  delayMicroseconds(te);
}
```

La fonction complète, écrite sans opérateur ternaire, donnerait :

```cpp
void sendOOKBit(char bit, uint16_t te) {
  if (bit == '1') {
    digitalWrite(OOK_PIN, HIGH);  delayMicroseconds(3 * te);   // long
    digitalWrite(OOK_PIN, LOW);   delayMicroseconds(te);       // court
  } else {
    digitalWrite(OOK_PIN, HIGH);  delayMicroseconds(te);       // court
    digitalWrite(OOK_PIN, LOW);   delayMicroseconds(3 * te);   // long
  }
}
```

La version ternaire met en évidence ce qui est **commun** aux deux bits (toujours : HIGH, attente, LOW, attente) et ce qui **change** (seulement les deux durées, inversées). Elle se lit comme la règle de décodage :

|              | 1re attente (porteuse ON) | 2e attente (porteuse OFF) |
| ------------ | ------------------------- | ------------------------- |
| `bit == '1'` | `3 * te` → **long**       | `te` → **court**          |
| `bit == '0'` | `te` → **court**          | `3 * te` → **long**       |

Remarques :

- `bit == '1'` compare au **caractère** `'1'` (code ASCII 49), pas au nombre 1, car la clé est stockée sous forme de texte.
- Les deux valeurs de l'opérateur doivent être de types compatibles (ici deux entiers).

### 6.4 Comment `envoyerTrame()` reproduit les trames

```cpp
void envoyerTrame(const Sonnette& s) {
  for (uint8_t r = 0; r < s.repet; r++) {                             // répétitions
    digitalWrite(OOK_PIN, HIGH); delayMicroseconds(s.te);             // synchronisation (1 TE)
    digitalWrite(OOK_PIN, LOW);  delayMicroseconds(31 * s.te);        // silence GT (31 TE)
    for (uint8_t i = 0; i < 24; i++) sendOOKBit(s.code[i], s.te);     // 24 bits
  }
}
```

**Comme le bouton d'origine, le programme envoie la synchronisation avant les bits** (voir 4.3). Chaque trame, la première comprise, est ainsi précédée du repère qui permet au récepteur de trouver le premier bit. La dernière trame se termine sur son 24e bit : le silence qui suit est assuré par le passage à la sonnette suivante ou par l'attente `TEMPO`.

`const Sonnette& s` signifie que la fonction reçoit une **référence** (`&`) à la sonnette, et non une copie : elle lit directement l'élément du tableau, sans le dupliquer en mémoire. `const` garantit qu'elle ne peut pas le modifier.

Dans `loop()`, une boucle envoie les trames de chaque sonnette, l'une après l'autre :

```cpp
for (uint8_t n = 0; n < NB_SONNETTES; n++) envoyerTrame(sonnettes[n]);
```

**Une seule attente GT par trame.** Une ancienne version faisait `delayMicroseconds(GT)` **avant et après** chaque trame. Les trames étaient donc séparées par 2 × GT ≈ 62 TE au lieu de 31. Ça pouvait fonctionner, mais le programme reproduit maintenant fidèlement le bouton d'origine.

**Limite de `delayMicroseconds()` :** elle n'est précise que jusqu'à environ 16 383 µs. Avec `31 * s.te`, cela impose **TE ≤ 528 µs** : 31 × 476 = 14 756 µs et 31 × 207 = 6 417 µs restent en dessous. Pour une sonnette à TE plus long, il suffirait de découper l'attente :

```cpp
for (uint8_t k = 0; k < 31; k++) delayMicroseconds(s.te);   // GT = 31 × TE
```

**Durée d'une alerte :** 60 trames TECKNET (≈ 3,6 s) puis 60 trames SilverCrest (≈ 1,6 s), soit environ **5,2 s**. Le second carillon sonne donc environ 3,6 s après le premier. Pour réduire ce décalage, on peut diminuer `repet` (une vingtaine de trames suffit généralement) ou changer l'ordre des lignes du tableau. Avec un TE court comme 207 µs, le temps d'exécution de `digitalWrite()` (quelques µs à 8 MHz) pèse environ 2 %, ce qui reste largement dans la tolérance des récepteurs.

---

## 7. La mise en veille

### 7.1 Le principe

Le montage fonctionne sur batterie et passe l'essentiel de son temps à attendre un mouvement. Un 328P actif à 8 MHz consomme quelques mA. En **mode power-down**, sa consommation descend à **moins d'un µA**, plus environ 20 µA si le détecteur de sous-tension (BOD) reste actif.

En power-down :

- l'oscillateur principal est **arrêté** : plus aucune instruction n'est exécutée, `millis()` et les timers sont figés ;
- la RAM et l'état des broches sont **conservés** : la broche D7 reste à LOW, donc l'émetteur reste éteint ;
- seules quelques sources peuvent réveiller la puce, car elles fonctionnent **sans horloge** :
  - un **niveau bas** (`LOW`) sur INT0/INT1,
  - un **changement d'état** sur une broche surveillée par une interruption PCINT (*Pin Change Interrupt*),
  - le chien de garde (watchdog), le bus I²C (correspondance d'adresse), le RESET.

**Pourquoi pas `attachInterrupt(..., RISING)` ?** La détection d'un front (`RISING`, `FALLING`, `CHANGE`) sur INT0/INT1 a besoin de l'horloge des entrées/sorties, et celle-ci est arrêtée en power-down. Une interruption sur front montant **ne réveille donc pas** le 328P. Il ne reste que le niveau `LOW`, or le PIR passe à l'état **haut** quand il détecte un mouvement. La solution est l'**interruption PCINT** : elle réagit à tout changement d'état, montant ou descendant, même sans horloge.

Déroulement complet :

```
                 ┌────────────────────────┐
         ┌──────►│  PIR (D2) = HIGH ?     │◄─────────────────┐
         │       └───────┬───────────┬────┘                  │
         │          non  │           │ oui (mouvement)       │
         │               ▼           ▼                       │
         │   ┌──────────────┐   trames de chaque             │
         │   │   SOMMEIL    │   sonnette (~5,2 s)            │
         │   │ (power-down) │        │                       │
         │   └──────┬───────┘   attente TEMPO (10 s)         │
         │          │                │                       │
         │          │ changement     └───────────────────────┘
         │          │ sur D2
         └──────────┘
```

Tant que le PIR détecte du mouvement, les carillons sonnent toutes les ~15,2 s (5,2 s d'émission + 10 s de TEMPO). Dès que le PIR revient au repos (plus aucun mouvement depuis environ 2,3 s), le 328P s'endort.

### 7.2 Le code, ligne par ligne

```cpp
#include <avr/sleep.h>
```

Cette ligne est **indispensable**. Les fonctions de mise en sommeil ne font pas partie du langage Arduino : elles viennent de la bibliothèque **avr-libc**, la bibliothèque C standard des microcontrôleurs AVR, installée avec l'IDE Arduino. Le fichier `avr/sleep.h` définit :

| Élément                                                                                                 | Rôle                                                                                                                                                         |
| ------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `set_sleep_mode(mode)`                                                                                  | Choisit le mode de sommeil (bits `SM2..SM0` du registre `SMCR`)                                                                                              |
| `SLEEP_MODE_IDLE`, `SLEEP_MODE_ADC`, `SLEEP_MODE_PWR_SAVE`, `SLEEP_MODE_STANDBY`, `SLEEP_MODE_PWR_DOWN` | Les différents modes, du plus léger au plus profond                                                                                                          |
| `sleep_enable()` / `sleep_disable()`                                                                    | Autorise ou interdit le sommeil (bit `SE` de `SMCR`)                                                                                                         |
| `sleep_cpu()`                                                                                           | Exécute l'instruction assembleur `sleep` : c'est là que le processeur s'arrête                                                                               |
| `sleep_bod_disable()`                                                                                   | Désactive le BOD pendant le sommeil, avec la séquence chronométrée imposée par le matériel                                                                   |
| `sleep_mode()`                                                                                          | Raccourci de `sleep_enable()` + `sleep_cpu()` + `sleep_disable()` (non utilisé ici, car il ne permet pas de placer `interrupts()` juste avant `sleep_cpu()`) |

Sans cet `#include`, le compilateur s'arrête avec des erreurs du type `'set_sleep_mode' was not declared in this scope`.

Les autres éléments utilisés n'ont pas besoin d'`#include`, car `Arduino.h` (inclus automatiquement dans tout croquis) les charge déjà :

- les noms des registres et de leurs bits (`ADCSRA`, `ADEN`, `PCMSK2`, `PCINT18`, `PCIFR`, `PCICR`…) viennent de `avr/io.h` ;
- la macro `ISR()` et les vecteurs d'interruption (`PCINT2_vect`) viennent de `avr/interrupt.h` ;
- `bit()`, `noInterrupts()` et `interrupts()` sont des macros Arduino.

```cpp
ISR(PCINT2_vect) {}
```

La routine d'interruption du groupe PCINT2 (broches PD0 à PD7) est **vide**. Elle n'a rien à faire : le simple fait qu'une interruption se produise réveille le processeur. Il faut quand même la déclarer : sans elle, le processeur sauterait vers une routine par défaut qui redémarre le programme.

```cpp
digitalWrite(OOK_PIN, LOW);
```

Sécurité : l'émetteur est éteint pendant le sommeil.

```cpp
ADCSRA &= ~(1 << ADEN);
```

On coupe le convertisseur analogique-numérique, qui consommerait inutilement (environ 100 µA). `ADEN` est le bit « ADC Enable » du registre `ADCSRA`. `&= ~(1 << ADEN)` met ce seul bit à 0 sans toucher aux autres. L'ADC ne sert pas dans ce programme, on ne le rallume donc jamais.

```cpp
set_sleep_mode(SLEEP_MODE_PWR_DOWN);
```

On choisit le mode de sommeil le plus profond.

```cpp
noInterrupts();
```

On **bloque les interruptions** pendant la préparation. Sans cette précaution, si le PIR changeait d'état entre la configuration et l'endormissement, l'interruption serait traitée trop tôt et le 328P s'endormirait ensuite… sans plus rien pour le réveiller (« situation de compétition », *race condition*).

```cpp
PCMSK2 = bit(PCINT18);     // surveiller D2 seulement
PCIFR  = bit(PCIF2);       // effacer un éventuel flag
PCICR |= bit(PCIE2);       // activer le groupe PCINT2
```

Configuration de l'interruption de changement d'état, en trois registres :

| Registre | Rôle                                              | Ici                                                                                                                |
| -------- | ------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------ |
| `PCMSK2` | **Masque** : quelles broches du port D surveiller | seulement PCINT18 = PD2 = D2                                                                                       |
| `PCIFR`  | **Drapeaux** : « un changement a eu lieu »        | on efface le drapeau du groupe 2 (on écrit un 1 pour l'effacer), pour ne pas être réveillé par un vieux changement |
| `PCICR`  | **Activation** des groupes PCINT0/1/2             | on active le groupe 2 (port D)                                                                                     |

```cpp
if (digitalRead(PIR_PIN) == HIGH) {     // mouvement apparu entre-temps :
  PCICR &= ~bit(PCIE2);                 // on ne dort pas, loop() va sonner
  interrupts();
  return;                               // sortie immédiate de la fonction
}
```

**La vérification finale.** Entre la lecture de D2 dans `loop()` (qui a trouvé LOW) et l'effacement du drapeau `PCIFR`, il s'écoule quelques dizaines de microsecondes. Si le PIR passe à HIGH précisément pendant ce court instant, le drapeau qui signale ce changement est effacé par `PCIFR = bit(PCIF2)` : le front montant est perdu. Le 328P s'endormirait alors avec D2 déjà à HIGH. Comme l'AS312 est redéclenchable, sa sortie reste HIGH tant que la personne bouge : le prochain changement serait le front **descendant**, à la fin du mouvement, et `loop()` lirait alors LOW. **Tout l'épisode de mouvement passerait inaperçu.** Le cas est très rare, mais possible.

Pour fermer cette fenêtre, on relit D2 **après** avoir effacé le drapeau et activé l'interruption, les interruptions étant toujours bloquées :

- **Si D2 est déjà HIGH**, on ne s'endort pas. On désactive l'interruption PCINT, on réactive les interruptions, puis **`return` fait sortir immédiatement de la fonction** `entrerEnSommeil()` : les lignes qui suivent (`sleep_enable()`, `sleep_cpu()`…) ne sont pas exécutées. Le programme revient dans `loop()`, qui relit D2, le trouve à HIGH et sonne. Il est inutile d'appeler `sleep_disable()`, puisque `sleep_enable()` n'a pas encore été appelé.
- **Si D2 passe à HIGH juste après cette vérification**, l'interruption est déjà active : le drapeau se lève et l'interruption reste en attente, puisque les interruptions sont bloquées. Dès `interrupts()` puis `sleep_cpu()`, le 328P s'endort et se réveille aussitôt (voir ci-dessous).

```cpp
sleep_enable();
// sleep_bod_disable();
interrupts();
sleep_cpu();
```

- `sleep_enable()` autorise l'instruction de sommeil (bit `SE`).
- `sleep_bod_disable()` est **optionnel** et désactive le BOD pendant le sommeil (environ 20 µA d'économie). Le matériel ne laisse que **3 cycles d'horloge** entre cette désactivation et l'instruction `sleep`. C'est pourquoi la ligne doit rester exactement à cet endroit. Elle est laissée en commentaire : sans BOD, le comportement du 328P quand la batterie descend sous sa tension minimale n'est pas garanti.
- `interrupts()` réactive les interruptions. Le processeur AVR garantit que **l'instruction qui suit `sei` est toujours exécutée avant toute interruption**. `sleep_cpu()` s'exécute donc forcément : même si le PIR change d'état à cet instant précis, le 328P s'endort puis est immédiatement réveillé. Avec la vérification finale, aucun mouvement ne peut plus être perdu **au moment de l'endormissement** (les mouvements brefs pendant l'attente TEMPO restent ignorés, voir 7.3).
- `sleep_cpu()` : **le processeur s'arrête ici**.

```cpp
sleep_disable();
PCICR &= ~bit(PCIE2);
```

Au réveil, le processeur exécute la routine `ISR(PCINT2_vect)` (vide), puis **reprend juste après `sleep_cpu()`**. On interdit de nouveau le sommeil par sécurité et on désactive l'interruption PCINT, inutile pendant l'émission.

### 7.3 La boucle principale

```cpp
void loop() {
  if (digitalRead(PIR_PIN) == HIGH) {     // mouvement : on avertit
    for (uint8_t n = 0; n < NB_SONNETTES; n++) envoyerTrame(sonnettes[n]);
    delay(TEMPO * 1000UL);
  } else {
    entrerEnSommeil();                    // aucun mouvement : on dort
  }
}
```

Le montage sert à **avertir d'un mouvement** dans le champ du détecteur. Un capteur PIR ne détecte en effet que le mouvement : une personne ou un animal n'est repéré que s'il bouge (voir ci-dessous). Le carillon doit sonner à chaque mouvement, et continuer de sonner tant que les mouvements se poursuivent, pas seulement au premier.

- **On ne s'endort que si le PIR est au repos (LOW).** Si un mouvement est en cours (PIR à HIGH), on sonne immédiatement.
- **Au réveil**, `entrerEnSommeil()` se termine et `loop()` recommence. Le test de D2 est alors refait :
  - réveil sur un front montant (nouveau mouvement détecté) : D2 est HIGH, on sonne ;
  - réveil parasite ou sur un front descendant : D2 est LOW, on se rendort.
- **Ce que dit la fiche technique de l'AS312 :** sortie à l'état haut pendant **2,3 s** (*on-time*, TOH) après une détection, puis **2,3 s de verrouillage** (*lock time*, TOL, non réglable). La fiche ne précise pas si la temporisation est **redéclenchable**, c'est-à-dire si un nouveau mouvement pendant l'état haut la prolonge.
- **Ce que montre l'essai :** une LED (avec une résistance de 4,7 kΩ) a été branchée entre la sortie du PIR et GND, puis on a agité la main sans arrêt devant le capteur, dans une pièce obscure : avec si peu de courant (environ 0,3 mA), la LED éclaire faiblement. La LED est restée allumée **en continu** et ne s'est éteinte qu'environ 2 s après l'arrêt du mouvement. **L'AS312 est donc redéclenchable** : chaque mouvement relance sa temporisation, et sa sortie reste HAUTE tant que les mouvements continuent.
- **Mouvements continus :** à la fin des 10 s de TEMPO, D2 est encore HIGH, donc on sonne de nouveau. Les carillons retentissent **toutes les ~15,2 s** (5,2 s d'émission + 10 s de TEMPO) **tant que les mouvements se poursuivent**.
- **Personne immobile :** un capteur PIR ne détecte que les **variations** de rayonnement infrarouge (de chaleur), donc les mouvements, jamais une présence statique. Si la personne s'immobilise complètement (assise devant un écran, endormie…), la sortie repasse à LOW environ 2,3 s après le dernier mouvement. Le 328P s'endort et les sonneries s'arrêtent, jusqu'au prochain mouvement. C'est le comportement observé lors des essais : l'alerte n'est donnée que lorsqu'un mouvement se produit.
- **Prise en compte des mouvements persistants :** si un mouvement se produit pendant les 10 s de TEMPO et que la sortie du PIR est **encore HIGH à la fin de l'attente**, l'alerte est donnée tout de suite. Une version qui s'endormirait systématiquement après TEMPO attendrait au contraire un nouveau front montant, et manquerait ce mouvement.
- **Les mouvements brefs pendant TEMPO sont ignorés :** si un mouvement survient pendant l'attente mais que la sortie du PIR est revenue à LOW avant la fin de TEMPO (environ 2,3 s après le dernier mouvement), le programme ne le voit pas : pendant `delay()`, il ne lit pas D2. Ce n'est pas un défaut : c'est justement le rôle de TEMPO de neutraliser les nouvelles détections pendant un certain temps, pour ne pas sonner en continu. Mais il faut le savoir : toutes les détections ne déclenchent pas une alerte.
- **`delay(TEMPO * 1000UL)`** fixe l'intervalle entre deux alertes. Le suffixe `UL` (*unsigned long*) force le calcul sur 32 bits : avec `TEMPO` à 10, `10 * 1000` tiendrait sur 16 bits, mais avec `TEMPO` à 40 (40 000), le calcul déborderait sans ce suffixe. Pour espacer les alertes, il suffit d'augmenter `TEMPO` (30 ou 60 s, par exemple).

> Une conséquence à connaître : si le PIR est déjà HAUT à la mise sous tension (certains capteurs le sont pendant leur phase de démarrage), le carillon sonne une fois tout de suite.

---

## 8. En résumé

1. **Capturer** : `rtl_433 -w capture.ook`, puis déclencher l'émetteur.
2. **Décoder** : chaque ligne = impulsion + silence. Court + long = **0**, long + court = **1**. Les 24 bits regroupés par 4 donnent la clé en hexadécimal (ici **0x5EAD22**).
3. **Mesurer TE** : période d'un bit / 4, ou moyenne (impulsion courte + silence court) / 2. Ici ≈ **476 µs**.
4. **GT** : on prend **31 TE**, comme le prévoit le format 1527. Le **dernier** silence d'un bloc `.ook` n'est pas une mesure : c'est la limite de découpage de `rtl_433` (10 × la plus longue impulsion, avec un minimum de 10 ms). En revanche, un silence situé **à l'intérieur** d'un bloc est une vraie mesure : c'est ainsi que GT a été mesuré directement sur les captures B et C. Si `rtl_433` coupe entre toutes les trames, comme pour le bouton TECKNET, il faut passer par le signal brut (`.cu8`).
5. **Reproduire** : synchronisation (1 TE haut + GT bas), puis pour chaque bit, HIGH puis LOW avec des durées 1/3 ou 3/1 TE. Le tout répété 60 fois.
6. **Vérifier** : refaire une capture de l'émetteur Arduino et la comparer à celle du bouton d'origine.

Le même processus marche pour tout émetteur de la famille EV1527 : seules la clé et la valeur de TE changent.

### Ajouter une sonnette

1. Vérifier avec `rtl_433 -A`, en appuyant plusieurs fois sur le bouton, que le code est **fixe** (le même à chaque appui) et au format 1527 (24 bits, PWM 1/3 – 3/1).
2. Capturer la trame (`rtl_433 -w capture.ook`), la décoder à la main et mesurer TE.
3. Ajouter une ligne au tableau `sonnettes[]` : `{ "bits", TE, 60 },`.
4. Si TE dépasse 528 µs, découper l'attente de GT (voir 6.4).
5. Si le récepteur doit être appairé : le mettre en mode synchronisation, puis passer la main devant le PIR.

---

## Références

- **rtl_433** : dépôt officiel, documentation et code source — https://github.com/merbanan/rtl_433
  - règle de découpage des blocs : [`include/pulse_data.h`](https://github.com/merbanan/rtl_433/blob/master/include/pulse_data.h) et [`src/pulse_detect.c`](https://github.com/merbanan/rtl_433/blob/master/src/pulse_detect.c)
- **CMOSTEK CMT2150A** (encodeur-émetteur du bouton TECKNET), fiche technique : https://cdn.eicom.ru/media/PDF/CMT2150A.pdf
- **AS312** (capteur PIR du shield Wemos), fiche technique : https://www.makerguides.com/wp-content/uploads/2024/03/AS312-datasheet.pdf
- **Shield PIR Wemos D1 mini** : https://www.wemos.cc/en/latest/d1_mini_shield/pir.html
- **Émetteur 433 MHz** (type FS1000A / MX-FS-03V), caractéristiques : https://gotronic.fr/download-product-page/36883
- **Sonnette SilverCrest HG01041** (Lidl), notice : https://manualslib.fr/manual/320212/Silvercrest-Hg01041A.html
- **Fil d'origine du projet** sur le forum Arduino, « Arduino et carillon » : https://forum.arduino.cc/t/arduino-et-carillon/1348649
