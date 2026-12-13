![Arduino](https://img.shields.io/badge/Arduino-008184.svg?logo=arduino)
![Arduino IDE 1.8.19](https://img.shields.io/badge/IDE%20Arduino-1.8.19-00878F)
![328p](https://img.shields.io/badge/328p-FFFF00)
![MIT License](https://img.shields.io/badge/MIT%20License-FFFFFF)

# Détecteur de mouvement qui fait sonner un carillon sans fil 433 MHz

![Montage](images/montage.JPG)

> Ce montage fait partie de mes premiers projets, je le conserve ici pour garder une trace du code et du câblage.

## But du projet

Ce montage **avertit d'un mouvement en faisant sonner un carillon sans fil du commerce**.

Un détecteur infrarouge passif (PIR) surveille une pièce ou un passage. Dès qu'il détecte un mouvement, un ATmega328P réveillé de son sommeil envoie par radio, sur 433,92 MHz, **exactement la même trame que le bouton d'origine de la sonnette**. Le carillon ne fait pas la différence : il sonne comme si on avait appuyé sur le bouton. Tant que les mouvements continuent, l'alerte est répétée toutes les ~13,6 s.

Le montage fonctionne sur batterie LiPo. Il passe l'essentiel de son temps en sommeil profond et ne consomme presque rien en dehors des alertes.

```
 ┌──────────┐  mouvement   ┌─────────────┐  trame OOK  ┌──────────────┐  433,92 MHz  ┌──────────────────┐
 │ PIR      │ ───────────► │ ATmega328P  │ ──────────► │ Émetteur     │ ~~~~~~~~~~~► │ Carillon sans fil│
 │ (AS312)  │   (D2)       │ (veille)    │   (D7)      │ 433 MHz      │              │ (récepteur)      │
 └──────────┘              └─────────────┘             └──────────────┘              └──────────────────┘
```

### La sonnette utilisée : TECKNET sans fil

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

## Contenu de ce document

1. vocabulaire : OOK, TE, GT, trame ;
2. comment capturer la trame avec une clé RTL-SDR et `rtl_433` ;
3. comment la décoder **à la main** à partir des durées brutes ;
4. comment ont été déterminés **TE** et **GT**, et ce qu'ils représentent ;
5. le matériel et son alimentation (schéma, choix des diodes) ;
6. comment le programme Arduino reproduit exactement cette trame (avec l'explication de l'opérateur ternaire) ;
7. comment fonctionne la mise en veille du 328P, en principe et dans le code ;
8. un résumé de la méthode.

---

## 1. Un peu de vocabulaire

| Terme                                        | Signification                                                                                                                                                                   |
| -------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| **433,92 MHz**                               | Fréquence utilisée par la plupart des sonnettes, télécommandes et capteurs sans fil bon marché.                                                                                 |
| **OOK** (*On-Off Keying*)                    | La modulation la plus simple : l'émetteur envoie la porteuse (**on**) ou rien (**off**). C'est une modulation, pas une norme : elle ne dit rien sur la façon de coder les bits. |
| **PWM** (modulation par largeur d'impulsion) | La façon dont les bits sont codés ici : c'est la **durée** de l'impulsion (et du silence qui suit) qui indique si l'on transmet un 0 ou un 1.                                   |
| **TE** (*temps élémentaire*)                 | La durée de base. Toutes les autres durées en sont des multiples.                                                                                                               |
| **GT** (*guard time*, temps de garde)        | Le long silence qui sépare deux trames et permet au récepteur de savoir où une trame commence.                                                                                  |
| **Trame**                                    | Un envoi complet de la clé : 24 bits + une impulsion de fin + le silence GT. L'émetteur la répète de nombreuses fois.                                                           |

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
rtl_433 -w capture.ook
```

On déclenche l'émetteur, puis on arrête avec `Ctrl+C`.

### Format du fichier `.ook`

Le fichier contient un bloc par trame détectée. Voici le début du premier bloc de la capture :

```
;received 2026-12-12 09:04:17.726617+0100
;ook 25 pulses
;freq1 433871712
;centerfreq 433920000 Hz
;samplerate 250000 Hz
...
472 1424
1400 492
468 1424
1408 492
...
460 14124
;end
```

- Les lignes qui commencent par `;` sont des informations : 25 impulsions, fréquence réelle de 433,872 MHz (l'émetteur est décalé d'environ -48 kHz, ce qui est normal et sans conséquence), etc.
- Chaque ligne de données contient **deux nombres en microsecondes** :
  **durée de l'impulsion** (porteuse présente) puis **durée du silence** qui suit.

La capture complète contient **60 blocs identiques**. Ce sont les 60 répétitions envoyées par le programme. Les blocs semblent arriver par paquets d'environ 18, à 0,52 s d'intervalle. Ce n'est pas le signal : c'est simplement la taille des tampons de lecture de `rtl_433` (131 072 échantillons à 250 kHz ≈ 0,52 s).

---

## 3. Décoder la trame à la main

### 3.1 Trier les durées

En regardant les 25 lignes d'un bloc, on remarque qu'il n'existe que **deux familles de durées** (plus un très long silence à la fin) :

- des durées **courtes**, autour de 460 à 490 µs ;
- des durées **longues**, autour de 1400 à 1420 µs, soit **environ 3 fois plus**.

Et sur chaque ligne, on trouve toujours **une courte et une longue** :

| Ligne      | Impulsion | Silence | Motif        |
| ---------- | --------- | ------- | ------------ |
| `472 1424` | courte    | longue  | court + long |
| `1400 492` | longue    | courte  | long + court |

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

### 3.3 Application au premier bloc de la capture

| #   | Impulsion (µs) | Silence (µs) | Motif                                                                    | Bit   |
| --- | -------------- | ------------ | ------------------------------------------------------------------------ | ----- |
| 1   | 472            | 1424         | court + long                                                             | **0** |
| 2   | 1400           | 492          | long + court                                                             | **1** |
| 3   | 468            | 1424         | court + long                                                             | **0** |
| 4   | 1408           | 492          | long + court                                                             | **1** |
| 5   | 1404           | 488          | long + court                                                             | **1** |
| 6   | 1408           | 496          | long + court                                                             | **1** |
| 7   | 1408           | 488          | long + court                                                             | **1** |
| 8   | 464            | 1444         | court + long                                                             | **0** |
| 9   | 1404           | 492          | long + court                                                             | **1** |
| 10  | 456            | 1436         | court + long                                                             | **0** |
| 11  | 1408           | 496          | long + court                                                             | **1** |
| 12  | 456            | 1440         | court + long                                                             | **0** |
| 13  | 1400           | 496          | long + court                                                             | **1** |
| 14  | 1400           | 492          | long + court                                                             | **1** |
| 15  | 456            | 1436         | court + long                                                             | **0** |
| 16  | 1388           | 504          | long + court                                                             | **1** |
| 17  | 456            | 1432         | court + long                                                             | **0** |
| 18  | 464            | 1428         | court + long                                                             | **0** |
| 19  | 1392           | 488          | long + court                                                             | **1** |
| 20  | 476            | 1428         | court + long                                                             | **0** |
| 21  | 472            | 1428         | court + long                                                             | **0** |
| 22  | 472            | 1424         | court + long                                                             | **0** |
| 23  | 1412           | 484          | long + court                                                             | **1** |
| 24  | 468            | 1436         | court + long                                                             | **0** |
| 25  | 460            | **14124**    | impulsion de fin + **GT** (silence noté tronqué par `rtl_433`, voir 4.2) | —     |

### 3.4 Des bits à la clé

On regroupe les 24 bits par paquets de 4 (un chiffre hexadécimal) :

```
0101 1110 1010 1101 0010 0010
  5    E    A    D    2    2      →  clé = 0x5EAD22
```

Les 60 blocs de la capture donnent exactement la même suite de bits.

### 3.5 Vérification avec le décodeur de rtl_433

En lançant simplement `rtl_433`, le décodeur *Generic-Remote* (famille EV1527) affiche :

```
model     : Generic-Remote     House Code: 24237
Command   : 34
```

- House Code 24237 en décimal = **0x5EAD** (les 16 premiers bits) ;
- Command 34 en décimal = **0x22** (les 8 derniers bits).

On retrouve bien **0x5EAD22**.

> **Attention avec `rtl_433 -A` :** l'analyseur affiche `codes : {25}a152dd8`. Ce n'est pas une autre clé : l'analyseur prend la convention inverse (impulsion courte = 1) et compte l'impulsion de fin comme un 25e bit. En inversant les bits, `a152dd` redonne `5ead22`.

---

## 4. Comment ont été déterminés TE et GT

### 4.1 TE, le temps élémentaire

TE se mesure sur les durées enregistrées par `rtl_433`. Voici les moyennes sur les 60 trames de la capture (1440 bits) :

| Durée mesurée                              | Moyenne     | Plage       |
| ------------------------------------------ | ----------- | ----------- |
| Impulsion courte                           | 463 µs      | 452 – 492   |
| Silence court                              | 489 µs      | 476 – 508   |
| Impulsion longue                           | 1396 µs     | 1372 – 1416 |
| Silence long                               | 1421 µs     | 1396 – 1444 |
| **Période d'un bit** (impulsion + silence) | **1884 µs** | 1856 – 1912 |

On remarque que les **impulsions paraissent un peu plus courtes** et les **silences un peu plus longs** qu'ils ne le sont réellement. C'est normal : le récepteur décide « porteuse présente » quand le signal dépasse un seuil, ce qui rogne légèrement chaque impulsion. Ce qui est rogné sur l'impulsion est ajouté au silence, donc **la somme reste juste**.

Deux façons fiables de calculer TE :

- **Par la période :** un bit dure 4 TE, donc TE = 1884 / 4 = **471 µs** ;
- **Par la moyenne impulsion courte / silence court**, qui compense l'effet de seuil : (463 + 489) / 2 = **476 µs**.

Sur le bouton d'origine, la même mesure donnait une période de 1920 µs, soit TE ≈ 480 µs. Les récepteurs de carillon tolèrent quelques pourcents d'écart : **476 µs convient parfaitement**.

> **TE n'est pas universel.** Il dépend de la puce d'encodage et de son réglage : résistance de l'oscillateur sur un EV1527, configuration interne sur un CMT2150A. Il varie d'un modèle à l'autre (en général entre 250 et 500 µs environ), et un peu d'un exemplaire à l'autre. Il faut le mesurer pour chaque émetteur.

### 4.2 GT, le temps de garde

À la fin de chaque bloc, on trouve une impulsion courte suivie d'un très long silence, par exemple `460 14124`. On serait tenté d'en déduire GT : 14 124 / 471 ≈ 30 TE. **Ce serait une erreur : ce dernier silence n'est pas une vraie mesure.**

**Ce que fait `rtl_433` :** pour découper le signal en trames, il considère qu'une trame est terminée quand le silence dépasse **10 fois la plus longue impulsion de la trame**. Il clôt alors le bloc et inscrit comme dernier silence cette limite, et non la durée réelle du silence (il ne l'a pas mesurée jusqu'au bout). On le vérifie facilement sur la capture :

| Bloc | Plus longue impulsion | × 10      | Dernier silence noté |
| ---- | --------------------- | --------- | -------------------- |
| 1    | 1412 µs               | 14 120 µs | 14 124 µs            |
| 3    | 1404 µs               | 14 040 µs | 14 044 µs            |
| 9    | 1400 µs               | 14 000 µs | 14 004 µs            |
| 11   | 1396 µs               | 13 960 µs | 13 964 µs            |

Sur les 60 blocs, le dernier silence vaut **toujours** 10 × la plus longue impulsion + 4 µs. La capture du bouton d'origine donnait de même 14 164 µs, soit 10 × sa plus longue impulsion. Ce chiffre dit seulement que le vrai silence est **au moins** aussi long, sans donner sa valeur.

**D'où vient alors la valeur de 31 TE ?** Du format 1527 lui-même, que le bouton d'origine utilise : son encodeur, le CMT2150A, est compatible 1527. Dans ce format, la synchronisation qui sépare deux trames vaut **1 TE haut + 31 TE bas**. Le programme reproduit donc ce format :

```cpp
#define TE 476
#define GT (TE * 31)   // 14 756 µs
```

Le fait que le carillon sonne de façon fiable confirme que cette valeur convient.

> **Pour mesurer le vrai silence**, il faut regarder le signal brut au lieu du fichier `.ook` : enregistrer avec `rtl_433 -w capture.cu8`, puis ouvrir le fichier dans un logiciel comme **URH** (Universal Radio Hacker) ou dans le visualiseur en ligne de rtl_433 (triq.org/pdv). Le silence entre deux trames y est visible et mesurable directement.

**Rôle de GT dans la trame :** c'est un silence beaucoup plus long que tout ce qui existe dans les bits (3 TE au maximum). Quand le récepteur le voit, il sait qu'une trame vient de se terminer et que la suivante va commencer. Sans ce repère, il ne pourrait pas savoir où se trouve le premier bit.

### 4.3 Structure complète d'une trame

```
│◄──────────────────── 24 bits × 4 TE = 96 TE ────────────────────►│◄─ fin ─►│
 bit 1    bit 2    bit 3          ...             bit 24             1 TE + GT (31 TE)
 0        1        0                              0                  impulsion + silence
```

Une trame dure environ 96 TE + 1 TE + 31 TE = **128 TE ≈ 61 ms**. Les 60 répétitions durent donc environ **3,6 s**, ce que confirment les horodatages de la capture (de 09:04:17,7 à 09:04:21,4).

**Pourquoi répéter la trame ?** Le récepteur du carillon a besoin de quelques trames pour régler son gain et « s'accrocher ». Il exige souvent de recevoir deux trames identiques avant de sonner. Les boutons et télécommandes de ce type répètent la trame plusieurs fois à chaque appui. Lors des essais, un carillon ne sonnait de façon fiable qu'à partir d'une vingtaine de répétitions. 60 laissent une bonne marge.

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

#define TE 476
#define GT (TE * 31)
#define TEMPO 10                 // secondes

#define PIR_PIN 2                // PD2 = PCINT18
#define OOK_PIN 7

const char code[25] = "010111101010110100100010";   // 0x5EAD22

ISR(PCINT2_vect) {}              // réveil seulement

void sendOOKBit(char bit) {
  digitalWrite(OOK_PIN, HIGH);
  delayMicroseconds(bit == '1' ? 3 * TE : TE);
  digitalWrite(OOK_PIN, LOW);
  delayMicroseconds(bit == '1' ? TE : 3 * TE);
}

void envoyerTrame() {
  for (uint8_t r = 0; r < 60; r++) {
    for (uint8_t i = 0; i < 24; i++) sendOOKBit(code[i]);
    digitalWrite(OOK_PIN, HIGH);          // impulsion de synchro/fin
    delayMicroseconds(TE);
    digitalWrite(OOK_PIN, LOW);
    delayMicroseconds(GT);                // un seul GT entre trames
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
    envoyerTrame();
    delay(TEMPO * 1000UL);
  } else {
    entrerEnSommeil();                    // aucun mouvement : on dort
  }
}
```

### 6.2 Les constantes

```cpp
#define TE 476
#define GT (TE * 31)
```

`#define` est une substitution de texte faite avant la compilation : partout où le compilateur lit `GT`, il le remplace par `(476 * 31)`, soit 14 756. Les parenthèses sont importantes : sans elles, `2 * GT` deviendrait `2 * 476 * 31`, ce qui donne le même résultat, mais `1000000 / GT` deviendrait `1000000 / 476 * 31`, ce qui est faux.

```cpp
const char code[25] = "010111101010110100100010";
```

La clé est stockée sous forme de **texte** : 24 caractères `'0'` ou `'1'`, plus le caractère nul `'\0'` qui termine toute chaîne en C, d'où la taille 25. Le premier caractère est le bit de poids fort, c'est-à-dire le premier bit envoyé. On peut ainsi recopier directement la suite de bits trouvée au décodage manuel.

### 6.3 L'opérateur ternaire `? :`

C'est la seule écriture un peu inhabituelle du programme. Sa forme générale est :

```
condition ? valeur_si_vrai : valeur_si_faux
```

C'est un **« si… alors… sinon » qui produit une valeur**. On peut donc le placer directement là où une valeur est attendue, ici comme argument de `delayMicroseconds()`.

```cpp
delayMicroseconds(bit == '1' ? 3 * TE : TE);
```

se lit : « attendre **3 TE si le bit vaut '1'**, **sinon** attendre **1 TE** ».

C'est exactement équivalent à :

```cpp
if (bit == '1') {
  delayMicroseconds(3 * TE);
} else {
  delayMicroseconds(TE);
}
```

La fonction complète, écrite sans opérateur ternaire, donnerait :

```cpp
void sendOOKBit(char bit) {
  if (bit == '1') {
    digitalWrite(OOK_PIN, HIGH);  delayMicroseconds(3 * TE);   // long
    digitalWrite(OOK_PIN, LOW);   delayMicroseconds(TE);       // court
  } else {
    digitalWrite(OOK_PIN, HIGH);  delayMicroseconds(TE);       // court
    digitalWrite(OOK_PIN, LOW);   delayMicroseconds(3 * TE);   // long
  }
}
```

La version ternaire met en évidence ce qui est **commun** aux deux bits (toujours : HIGH, attente, LOW, attente) et ce qui **change** (seulement les deux durées, inversées). Elle se lit comme la règle de décodage :

|              | 1re attente (porteuse ON) | 2e attente (porteuse OFF) |
| ------------ | ------------------------- | ------------------------- |
| `bit == '1'` | `3 * TE` → **long**       | `TE` → **court**          |
| `bit == '0'` | `TE` → **court**          | `3 * TE` → **long**       |

Remarques :

- `bit == '1'` compare au **caractère** `'1'` (code ASCII 49), pas au nombre 1, car la clé est stockée sous forme de texte.
- Les deux valeurs de l'opérateur doivent être de types compatibles (ici deux entiers).

### 6.4 Comment `envoyerTrame()` reproduit la trame

```cpp
for (uint8_t r = 0; r < 60; r++) {                        // 60 répétitions
  for (uint8_t i = 0; i < 24; i++) sendOOKBit(code[i]);   // 24 bits
  digitalWrite(OOK_PIN, HIGH); delayMicroseconds(TE);     // impulsion de fin (1 TE)
  digitalWrite(OOK_PIN, LOW);  delayMicroseconds(GT);     // silence GT (31 TE)
}
```

Correspondance avec la capture :

| Programme                                      | Ce que voit `rtl_433 -w`                                                                                                              |
| ---------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------- |
| `sendOOKBit('0')` : HIGH 476, LOW 1428         | ligne `463 1421` (en moyenne)                                                                                                         |
| `sendOOKBit('1')` : HIGH 1428, LOW 476         | ligne `1396 489` (en moyenne)                                                                                                         |
| impulsion de fin HIGH 476 puis LOW GT = 14 756 | dernière ligne `462 ~14 040` : l'impulsion est bien là, mais le silence noté n'est que la limite de découpage de `rtl_433` (voir 4.2) |
| 24 bits + 1 impulsion de fin                   | `;ook 25 pulses`                                                                                                                      |
| boucle de 60 répétitions                       | 60 blocs dans le fichier                                                                                                              |

Les petits écarts (environ 1 % sur la période d'un bit) viennent de l'horloge interne du 328P, qui n'est pas aussi précise qu'un quartz, et de la durée d'exécution de `digitalWrite()`. Ils restent largement dans la tolérance du carillon.

**Une seule attente GT par trame.** Une ancienne version faisait `delayMicroseconds(GT)` **avant et après** chaque trame. Les trames étaient donc séparées par 2 × GT ≈ 62 TE au lieu de 31. Ça peut fonctionner, mais autant reproduire fidèlement le bouton d'origine.

**Limite de `delayMicroseconds()` :** elle n'est précise que jusqu'à environ 16 383 µs. GT = 14 756 µs reste en dessous. Pour un TE plus grand, il faudrait découper l'attente ou utiliser `delay()`.

---

## 7. La mise en veille

### 7.1 Le principe

Le montage fonctionne sur batterie et passe 99,9 % de son temps à attendre un mouvement. Un 328P actif à 8 MHz consomme quelques mA. En **mode power-down**, sa consommation descend à **moins d'un µA**, plus environ 20 µA si le détecteur de sous-tension (BOD) reste actif.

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
         │   ┌──────────────┐   60 trames (~3,6 s)           │
         │   │   SOMMEIL    │        │                       │
         │   │ (power-down) │   attente TEMPO (10 s)         │
         │   └──────┬───────┘        │                       │
         │          │ changement     └───────────────────────┘
         │          │ sur D2
         └──────────┘
```

Tant que le PIR détecte du mouvement, le carillon sonne toutes les ~13,6 s (3,6 s d'émission + 10 s de TEMPO). Dès que le PIR revient au repos (plus aucun mouvement depuis environ 2,3 s), le 328P s'endort.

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
sleep_enable();
// sleep_bod_disable();
interrupts();
sleep_cpu();
```

- `sleep_enable()` autorise l'instruction de sommeil (bit `SE`).
- `sleep_bod_disable()` est **optionnel** et désactive le BOD pendant le sommeil (environ 20 µA d'économie). Le matériel ne laisse que **3 cycles d'horloge** entre cette désactivation et l'instruction `sleep`. C'est pourquoi la ligne doit rester exactement à cet endroit. Elle est laissée en commentaire : sans BOD, le comportement du 328P quand la batterie descend sous sa tension minimale n'est pas garanti.
- `interrupts()` réactive les interruptions. Le processeur AVR garantit que **l'instruction qui suit `sei` est toujours exécutée avant toute interruption**. `sleep_cpu()` s'exécute donc forcément : même si le PIR change d'état à cet instant précis, le 328P s'endort puis est immédiatement réveillé. Aucun mouvement ne peut être perdu.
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
    envoyerTrame();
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
- **Mouvements continus :** à la fin des 10 s de TEMPO, D2 est encore HIGH, donc on sonne de nouveau. Le carillon retentit **toutes les ~13,6 s** (3,6 s d'émission + 10 s de TEMPO) **tant que les mouvements se poursuivent**.
- **Personne immobile :** un capteur PIR ne détecte que les **variations** de rayonnement infrarouge (de chaleur), donc les mouvements, jamais une présence statique. Si la personne s'immobilise complètement (assise devant un écran, endormie…), la sortie repasse à LOW environ 2,3 s après le dernier mouvement. Le 328P s'endort et les sonneries s'arrêtent, jusqu'au prochain mouvement. C'est le comportement observé lors des essais : l'alerte n'est donnée que lorsqu'un mouvement se produit.
- **Pas de détection perdue :** si un mouvement se produit pendant les 10 s de TEMPO, le PIR est HIGH à la fin de l'attente et l'alerte est donnée tout de suite. Une version qui s'endormirait systématiquement après TEMPO attendrait au contraire un nouveau front montant, et pourrait manquer cette présence.
- **`delay(TEMPO * 1000UL)`** fixe l'intervalle entre deux alertes. Le suffixe `UL` (*unsigned long*) force le calcul sur 32 bits : avec `TEMPO` à 10, `10 * 1000` tiendrait sur 16 bits, mais avec `TEMPO` à 40 (40 000), le calcul déborderait sans ce suffixe. Pour espacer les alertes, il suffit d'augmenter `TEMPO` (30 ou 60 s, par exemple).

> Une conséquence à connaître : si le PIR est déjà HAUT à la mise sous tension (certains capteurs le sont pendant leur phase de démarrage), le carillon sonne une fois tout de suite.

---

## 8. En résumé

1. **Capturer** : `rtl_433 -w capture.ook`, puis déclencher l'émetteur.
2. **Décoder** : chaque ligne = impulsion + silence. Court + long = **0**, long + court = **1**. Les 24 bits regroupés par 4 donnent la clé en hexadécimal (ici **0x5EAD22**).
3. **Mesurer TE** : période d'un bit / 4, ou moyenne (impulsion courte + silence court) / 2. Ici ≈ **476 µs**.
4. **GT** : on prend **31 TE**, comme le prévoit le format 1527. Le dernier silence d'un bloc `.ook` n'est pas une mesure : c'est la limite de découpage de `rtl_433` (10 × la plus longue impulsion). Pour mesurer le vrai silence, il faut passer par le signal brut (`.cu8`).
5. **Reproduire** : pour chaque bit, HIGH puis LOW avec des durées 1/3 ou 3/1 TE. Puis 1 TE haut + GT bas. Le tout répété 60 fois.
6. **Vérifier** : refaire une capture de l'émetteur Arduino et la comparer à celle du bouton d'origine.

Le même processus marche pour tout émetteur de la famille EV1527 : seules la clé et la valeur de TE changent.
