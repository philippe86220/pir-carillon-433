
[🇬🇧 English version](README.md)

# 4 sonnettes : alerte PIR vers 4 carillons sans fil 433 MHz

Cette variante du projet initial permet de déclencher quatre carillons sans fil du commerce (McKenzie, SilverCrest, TECKNET et SCS Sentinel) à partir d'un seul détecteur de mouvement PIR.

Le microcontrôleur ATmega328P reste en sommeil en l'absence de mouvement. Lorsque le PIR détecte un mouvement, il se réveille et commande un émetteur radio à 433,92 MHz afin de reproduire les signaux des boutons d'origine, en modulation OOK.

L'ajout de la sonnette McKenzie a conduit à généraliser le programme pour prendre en charge plusieurs formats de trames, avec des durées et des synchronisations différentes, ainsi qu'un code qui change à chaque alerte.

L'ajout de la SCS Sentinel introduit une nouvelle particularité : ses durées de synchronisation ne correspondent pas à des multiples entiers du TE. Les champs de synchronisation sont désormais exprimés directement en microsecondes, sans modifier les durées des trois carillons précédents.

## Matériel

| Élément                                     | Branchement          |
| ------------------------------------------- | -------------------- |
| Arduino à ATmega328P (Uno, Nano, Pro Mini…) | —                    |
| Détecteur PIR (sortie numérique)            | Sortie → **D2**      |
| Émetteur 433 MHz OOK                        | Entrée DATA → **D7** |

Les masses sont communes. Le PIR et l'émetteur sont alimentés selon leurs fiches techniques.

## Fonctionnement

1. **Sommeil** : le microcontrôleur est en mode `SLEEP_MODE_PWR_DOWN`, ADC désactivé. L'interruption de changement d'état sur D2 (PCINT18) permet son réveil.
2. **Réveil** : un changement d'état sur D2 réveille le microcontrôleur. La routine d'interruption (ISR) est vide : elle ne sert qu'au réveil.
3. **Alerte** : si le PIR est à l'état HIGH, le programme charge la position courante du cycle McKenzie et prépare la suivante, puis les signaux des quatre sonnettes sont émis successivement. Le programme attend ensuite `TEMPO` secondes.
4. **Retour** : si le PIR est toujours à l'état HIGH à la fin de la temporisation, une nouvelle alerte est émise. Sinon, le microcontrôleur retourne en sommeil.

Avant la mise en sommeil, le programme vérifie une dernière fois l'état du PIR, avec les interruptions désactivées. Cette précaution évite de s'endormir alors qu'un mouvement est déjà signalé par un niveau HIGH persistant. Elle ne garantit pas la détection de toute impulsion très brève.

## Codage radio commun aux quatre sonnettes

La modulation OOK (*On-Off Keying*) consiste à activer ou désactiver la porteuse radio.

On note T (ou TE, temps élémentaire) la durée de référence utilisée pour construire les impulsions. Chaque bit dure nominalement 4T :

| Bit | HIGH | LOW | Durée totale |
| --- | ---- | --- | ------------ |
| `0` | 1T   | 3T  | 4T           |
| `1` | 3T   | 1T  | 4T           |

Dans le programme, chaque trame est émise sous la forme d'une synchronisation (HIGH puis LOW), suivie des bits du code, poids fort en premier.

Une salve est une succession de trames identiques.

## Comparaison des quatre sonnettes

| Caractéristique | McKenzie | SilverCrest | TECKNET | SCS Sentinel |
| --- | --- | --- | --- | --- |
| Fréquence nominale | 433,92 MHz | 433,92 MHz | 433,92 MHz | 433,92 MHz |
| Modulation | OOK | OOK | OOK | OOK |
| Codage des bits | 1T/3T | 1T/3T | 1T/3T | ≈ 1T/3T |
| Format observé | 24 bits, puis 32 bits | 24 bits | 24 bits | 24 bits |
| Temps élémentaire T | 317 µs, puis 498 µs | 207 µs | 476 µs | ≈ 321,5 µs (322 µs dans le programme) |
| Synchronisation HIGH | 3T, puis 1T | 1T | 1T | 500 µs |
| Synchronisation LOW | 10T, puis 14T | 31T | 31T | 3 820 µs |
| Code à chaque appui | Cycle de 4 positions | Fixe | Fixe | À confirmer sur plusieurs appuis |
| Protocole | Salve 1 de type EV1527 ; salve 2 non identifiée | Compatible EV1527 | Compatible EV1527 | Non identifié ; synchro différente de l'EV1527 classique |

Cette comparaison met en évidence trois notions distinctes :

- La **modulation**, qui définit la manière dont la porteuse radio transporte l'information.
- Le **codage des bits**, qui définit la représentation des valeurs binaires 0 et 1.
- Le **protocole**, qui définit notamment la structure des trames, leur longueur et leur synchronisation.

Les quatre sonnettes utilisent la même modulation et le même principe de codage des bits, sans nécessairement utiliser le même protocole.

## Paramètres d'émission

L'ordre retenu est McKenzie, SilverCrest, TECKNET, puis SCS Sentinel. La Sentinel est placée en dernière position pour conserver l'enchaînement des trois carillons précédents.

| Sonnette | Code | Bits | T | Synchro (HIGH + LOW) | Trames | Durée nominale |
| --- | --- | ---: | ---: | --- | ---: | ---: |
| McKenzie, salve 1 | selon la position du cycle | 24 | 317 µs | 951 + 3 170 µs | 43 | ≈ 1,486 s |
| McKenzie, salve 2 | selon la position du cycle | 32 | 498 µs | 498 + 6 972 µs | 19 | ≈ 1,353 s |
| SilverCrest | `0x053C81` | 24 | 207 µs | 207 + 6 417 µs | 30 | ≈ 0,795 s |
| TECKNET | `0x5EAD22` | 24 | 476 µs | 476 + 14 756 µs | 30 | ≈ 1,828 s |
| SCS Sentinel | `0x4068B5` | 24 | 322 µs | 500 + 3 820 µs | 60 | ≈ 2,114 s |

Les nombres de trames retenus pour la McKenzie (43 et 19) correspondent aux observations effectuées sur le bouton d'origine, le second nombre étant approximatif.

Pour la Sentinel, 60 répétitions sont programmées pour reproduire approximativement la capture du bouton d'origine (59 trames complètes et une dernière incomplète).

La durée nominale d'une salve se calcule ainsi :

`durée (µs) = (syncHaut + syncBas + 4 × nbBits × te) × repet`

Un silence supplémentaire de 15 ms (`SILENCE`) est ajouté après chaque sonnette, y compris la dernière. Cette durée est supérieure à la plus longue synchronisation LOW (TECKNET : 31 × 476 µs = 14 756 µs). Ce silence permet de séparer les émissions ; son rôle exact dans la validation des trames par les récepteurs n'a pas été établi.

### Chronologie nominale d'une alerte

```text
t = 0          McKenzie (salve 1 puis salve 2)
t ≈ 2,854 s    SilverCrest
t ≈ 3,664 s    TECKNET
t ≈ 5,507 s    SCS Sentinel
t ≈ 7,635 s    Fin de la séquence, puis TEMPO (5 s)
t ≈ 12,635 s   Nouvelle alerte si le PIR est toujours HIGH
```

Ces durées sont théoriques : elles ne tiennent pas compte du temps d'exécution des instructions, des appels de fonctions et des interruptions éventuelles.

## Particularité de la McKenzie : cycle de quatre positions

Le bouton d'origine change de code à chaque appui. Une capture de huit appuis successifs a confirmé le cycle suivant, toujours parcouru dans le même ordre :

| Position | Code sur 24 bits | ID (20 bits) | Commande (4 bits) | Code sur 32 bits |
| -------- | ---------------- | ------------ | ----------------- | ---------------- |
| 1        | `0x1541DA`       | `0x1541D`    | `0xA`             | `0x305B85D3`     |
| 2        | `0x15B18E`       | `0x15B18`    | `0xE`             | `0x48C7D593`     |
| 3        | `0x177246`       | `0x17724`    | `0x6`             | `0x305B85D3`     |
| 4        | `0x1FD23A`       | `0x1FD23`    | `0xA`             | `0x48C7D593`     |

### Contenu d'un appui

Ce tableau se lit ligne par ligne : **un appui correspond à une seule position**. Le code ne change pas au cours d'un appui ; c'est d'un appui à l'autre que la position avance.

Un appui émet :

- 43 trames de 24 bits identiques, portant le code de la position courante ;
- puis environ 19 trames de 32 bits identiques, portant le code de 32 bits de la même position.

La capture de huit appuis successifs l'illustre :

| Appui | Position | Trames de 24 bits | Trames de 32 bits   |
| ----- | -------- | ----------------- | ------------------- |
| 1     | 2        | 43 × `0x15B18E`   | ≈ 19 × `0x48C7D593` |
| 2     | 3        | 43 × `0x177246`   | ≈ 19 × `0x305B85D3` |
| 3     | 4        | 43 × `0x1FD23A`   | ≈ 19 × `0x48C7D593` |
| 4     | 1        | 43 × `0x1541DA`   | ≈ 19 × `0x305B85D3` |
| 5     | 2        | 43 × `0x15B18E`   | ≈ 19 × `0x48C7D593` |
| 6     | 3        | 43 × `0x177246`   | ≈ 19 × `0x305B85D3` |
| 7     | 4        | 43 × `0x1FD23A`   | ≈ 19 × `0x48C7D593` |
| 8     | 1        | 43 × `0x1541DA`   | ≈ 19 × `0x305B85D3` |

Le nombre de trames de 32 bits est approximatif : rtl_433 a découpé chaque appui en deux enregistrements, et une ou deux trames sont incomplètes à la jonction.

### Observations

- La salve de 24 bits est reconnue par rtl_433 comme une trame de type EV1527 : 20 bits d'identifiant et 4 bits de commande. L'identifiant change à chaque position : le bouton se comporte comme quatre émetteurs EV1527 utilisés à tour de rôle. Le nom d'appareil affiché par rtl_433 (« Kerui-Security ») ne correspond qu'au format reconnu.
- rtl_433 n'affiche pas les appuis de la position 3 : leur commande (`0x6`) n'est pas reconnue par son décodeur, bien que le signal soit correctement reçu.
- Le code de 32 bits ne prend que deux valeurs, qui alternent entre positions impaires et paires.

### Reproduction par le programme

Lors des premiers essais, le programme répétait toujours la position 1. Le carillon sonnait au premier essai, mais de façon irrégulière ensuite. Le programme reproduit désormais le comportement du bouton : à chaque alerte, la fonction `avancerMckenzie()` charge **une** position, dont le code de 24 bits est émis 43 fois, puis le code de 32 bits 19 fois. L'alerte suivante utilise la position d'après. Avec cette version, le carillon se déclenche à chaque alerte.

Le mécanisme exact du récepteur n'a pas été établi. Une hypothèse est qu'il ignore un code identique au précédent. Les essais ont montré que les deux salves, de 24 et de 32 bits, sont nécessaires au déclenchement du carillon McKenzie. Le rôle respectif de chacune d'elles reste cependant à déterminer.

Ce cycle de quatre positions ne suffit pas à caractériser un mécanisme de sécurité de type *rolling code*.

## Analyse de la SCS Sentinel

### Acquisition du signal d'origine

Le fichier `capture_sentinel.ook`, enregistré le 18 décembre 2026 avec une clé RTL-SDR, contient 1 499 couples de durées HIGH/LOW répartis en deux blocs de 1 200 et 299 couples.

| Paramètre | Valeur |
| --- | --- |
| Fréquence centrale | 433,920 MHz |
| Fréquence mesurée (premier bloc) | 433,932064 MHz |
| Fréquence d'échantillonnage | 250 000 Hz |
| Résolution temporelle | 4 µs |
| Rapport signal/bruit (SNR) | 31,2 dB |
| Trames complètes identiques | 59/59 |

Une dernière trame présente un dernier LOW prolongé : sa fin normale n'est pas entièrement observable.

### Codage des bits

Les deux catégories d'impulsions sont nettement distinctes :

| Bit | HIGH médian | LOW médian | Durée totale | HIGH / LOW programmés |
| --- | ---: | ---: | ---: | --- |
| 0 | 340 µs | 948 µs | 1 288 µs | 322 / 966 µs |
| 1 | 976 µs | 308 µs | 1 284 µs | 966 / 322 µs |

La durée d'un bit est proche de 1 286 µs, d'où TE ≈ 1 286 / 4 = 321,5 µs. Le programme retient 322 µs et conserve le codage nominal 1T/3T, commun aux quatre carillons. Les valeurs mesurées ne sont donc pas reproduites à l'identique ; les écarts peuvent notamment être liés à la démodulation.

### Synchronisation et temps de garde

| Paramètre | Minimum | Médiane | Maximum |
| --- | ---: | ---: | ---: |
| HIGH de synchronisation | 496 µs | 500 µs | 504 µs |
| LOW (GT, temps de garde) | 3 816 µs | 3 820 µs | 3 828 µs |

Le rapport LOW/HIGH est de 7,64. La synchronisation correspond approximativement à 1,56T + 11,88T, et non à 1T + 31T comme dans l'EV1527 classique. Un analyseur exigeant un rapport LOW/HIGH minimal de 10 ne détecterait pas ce séparateur.

Dans la capture, les bits précèdent le séparateur. Dans le programme, la synchronisation précède les bits, conformément à l'architecture commune. À l'intérieur d'une salve répétitive, ces deux conventions décrivent la même succession périodique ; seuls les débuts et fins de salve diffèrent.

### Décodage

En adoptant HIGH court = 0 et HIGH long = 1, poids fort en premier :

```text
Binaire     : 0100 0000 0110 1000 1011 0101
Hexadécimal : 0x4068B5
Décimal     : 4221109
```

La durée médiane d'une trame complète mesurée est de 35,184 ms (minimum 35,156 ms, maximum 35,228 ms). La capture représente environ 2,117 s. La salve programmée de 60 trames dure nominalement 2,114 s.

Le découpage éventuel en 20 bits d'identification (`0x4068B`) et 4 bits de commande (`0x5`) reste une hypothèse. La répétition du même code au sein d'une émission ne suffit pas à démontrer qu'il reste fixe entre appuis distincts. La différence de synchronisation ne permet pas non plus de conclure à un protocole EV1527 classique.

## Architecture du programme

Le programme distingue les paramètres propres à une salve des paramètres propres à une sonnette.

### Structure `Trame`

```cpp
struct Trame {
  uint32_t code;
  uint8_t  nbBits;
  uint16_t te;
  uint16_t syncHaut;
  uint16_t syncBas;
  uint8_t  repet;
};
```

| Champ      | Rôle                                             |
| ---------- | ------------------------------------------------ |
| `code`     | Code radio à émettre, sur 32 bits au maximum     |
| `nbBits`   | Nombre de bits utiles à transmettre              |
| `te`       | Temps élémentaire en microsecondes               |
| `syncHaut` | Durée HIGH de synchronisation, en microsecondes |
| `syncBas`  | Durée LOW de synchronisation, en microsecondes  |
| `repet`    | Nombre de répétitions de la trame dans la salve  |

### Structure `Sonnette`

```cpp
struct Sonnette {
  const char*  nom;
  const Trame* trames;
  uint8_t      nbTrames;
};
```

Cette structure associe un nom à un tableau de salves et à son nombre d'éléments. Une sonnette peut ainsi utiliser une seule salve, comme la SilverCrest, la TECKNET et la Sentinel, ou plusieurs salves successives, comme la McKenzie.

### Paramètres des salves

```cpp
Trame trMckenzie[] = {
  { 0x1541DAUL,   24, 317, 951, 3170, 43 },
  { 0x305B85D3UL, 32, 498, 498, 6972, 19 },
};

const Trame trSilvercrest[] = {
  { 0x053C81UL, 24, 207, 207, 6417, 30 },
};

const Trame trTecknet[] = {
  { 0x5EAD22UL, 24, 476, 476, 14756, 30 },
};

const Trame trSentinel[] = {
  { 0x4068B5UL, 24, 322, 500, 3820, 60 },
};

const Sonnette sonnettes[] = {
  { "McKenzie",    trMckenzie,    sizeof(trMckenzie)    / sizeof(Trame) },
  { "SilverCrest", trSilvercrest, sizeof(trSilvercrest) / sizeof(Trame) },
  { "TECKNET",     trTecknet,     sizeof(trTecknet)     / sizeof(Trame) },
  { "Sentinel",    trSentinel,    sizeof(trSentinel)    / sizeof(Trame) },
};
```

Les champs `syncHaut` et `syncBas` sont désormais de type `uint16_t`, en microsecondes. Dans `envoyerSalve()`, on utilise directement `niveau(HIGH, t.syncHaut)` et `niveau(LOW, t.syncBas)`, sans multiplication par le TE.

### Cycle de la McKenzie

```cpp
const uint32_t mckCode24[4] = { 0x1541DAUL, 0x15B18EUL, 0x177246UL, 0x1FD23AUL };
const uint32_t mckCode32[2] = { 0x305B85D3UL, 0x48C7D593UL };

Trame trMckenzie[] = { ... };   // non const : les codes changent

void avancerMckenzie() {
  trMckenzie[0].code = mckCode24[mckPos];
  trMckenzie[1].code = mckCode32[mckPos & 1];
  mckPos = (mckPos + 1) & 3;
}
```

Le tableau `trMckenzie` n'est pas déclaré `const`, contrairement à ceux des autres sonnettes : `avancerMckenzie()` y écrit les codes de la position courante, puis passe à la suivante. La position est conservée en mémoire vive ; après une remise sous tension, le cycle repart de la position 1.

### Fonctions d'émission

Les fonctions d'émission restent communes aux quatre sonnettes :

- `niveau()` : applique un niveau logique pendant une durée donnée.
- `envoyerBit()` : encode un bit selon le principe 1T/3T.
- `envoyerSalve()` : émet directement les durées de synchronisation en microsecondes, puis les bits, et répète la trame.
- `envoyerSonnette()` : émet toutes les salves associées à une sonnette, puis ajoute un silence.

## Réglages

| Constante ou paramètre | Valeur       | Rôle                                           |
| ---------------------- | ------------ | ---------------------------------------------- |
| `TEMPO`                | 5            | Pause en secondes après l'émission             |
| `SILENCE`              | 15           | Silence en millisecondes après chaque sonnette |
| `repet`                | Voir tableau | Nombre de trames par salve                     |

Pour ajouter une sonnette à code fixe utilisant le même principe de codage, avec des trames de 32 bits au maximum, il suffit de déclarer son tableau de `Trame` et de l'ajouter dans `sonnettes[]`. Le nombre de sonnettes est calculé automatiquement.

Pour ne garder que certaines sonnettes, il suffit de commenter leur ligne dans `sonnettes[]`.

Un protocole utilisant un autre codage des bits ou une autre organisation des trames pourrait nécessiter une adaptation des fonctions d'émission.

## Observations expérimentales et limites

- **Proximité des récepteurs :** lors des essais, des sonneries ont été manquées lorsque les carillons étaient placés côte à côte. Dans des pièces séparées, le fonctionnement a été satisfaisant. La cause exacte de ce phénomène n'a pas été déterminée.
- **Nombre de répétitions :** une réduction excessive du nombre de trames dégrade la fiabilité de la réception. Pour la SilverCrest et la TECKNET, les valeurs retenues ont été validées lors des essais. Pour la McKenzie, le programme reprend les valeurs observées sur le bouton d'origine, avec une estimation pour la seconde salve.
- **Essais antérieurs de la McKenzie :** avec la position 1 répétée et un nombre de trames réduit (6 + 4, puis 12 + 6), les résultats étaient irréguliers. Ces essais ne permettent pas de distinguer l'effet du nombre de trames de celui de la répétition d'un même code.
- **Latence :** avec les valeurs actuelles, la TECKNET commence à être émise environ 3,7 s après la détection et la Sentinel environ 5,5 s après celle-ci. Une séquence complète dure nominalement 7,64 s, hors pause de 5 s.

- **Sentinel :** les paramètres proviennent de la capture RTL-SDR ; les 60 répétitions et le TE de 322 µs sont des choix de reproduction. La stabilité entre appuis indépendants et le fonctionnement du carillon avec ces paramètres restent à confirmer expérimentalement.

## Conclusion

Cette variante illustre la possibilité de commander plusieurs carillons sans fil à partir d'un seul détecteur PIR et d'un seul émetteur OOK à 433,92 MHz, malgré des différences dans la structure des trames radio et le changement de code de la McKenzie à chaque appui.

La séparation entre les données décrivant les signaux et les fonctions chargées de leur émission facilite l'intégration de nouveaux modèles compatibles, sans modifier le principe de fonctionnement du montage initial.

---

Analyse des captures et assistance à la rédaction : ChatGPT.
