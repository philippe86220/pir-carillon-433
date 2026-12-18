[🇬🇧 English version](README.md)

# 3 sonnettes : alerte PIR vers 3 carillons sans fil 433 MHz

Cette variante du projet initial permet de déclencher trois carillons sans fil du commerce (McKenzie, SilverCrest et TECKNET) à partir d'un seul détecteur de mouvement PIR.

Le microcontrôleur ATmega328P reste en sommeil en l'absence de mouvement. Lorsque le PIR détecte un mouvement, il se réveille et commande un émetteur radio à 433,92 MHz afin de reproduire les signaux des boutons d'origine, en modulation OOK.

L'ajout de la sonnette McKenzie a conduit à généraliser le programme pour prendre en charge plusieurs formats de trames, avec des durées et des synchronisations différentes, ainsi qu'un code qui change à chaque alerte.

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
3. **Alerte** : si le PIR est à l'état HIGH, le programme charge la position courante du cycle McKenzie et prépare la suivante, puis les signaux des trois sonnettes sont émis successivement. Le programme attend ensuite `TEMPO` secondes.
4. **Retour** : si le PIR est toujours à l'état HIGH à la fin de la temporisation, une nouvelle alerte est émise. Sinon, le microcontrôleur retourne en sommeil.

Avant la mise en sommeil, le programme vérifie une dernière fois l'état du PIR, avec les interruptions désactivées. Cette précaution évite de s'endormir alors qu'un mouvement est déjà signalé par un niveau HIGH persistant. Elle ne garantit pas la détection de toute impulsion très brève.

## Codage radio commun aux trois sonnettes

La modulation OOK (*On-Off Keying*) consiste à activer ou désactiver la porteuse radio.

On note T (ou TE, temps élémentaire) la durée de référence utilisée pour construire les impulsions. Chaque bit dure nominalement 4T :

| Bit | HIGH | LOW | Durée totale |
| --- | ---- | --- | ------------ |
| `0` | 1T   | 3T  | 4T           |
| `1` | 3T   | 1T  | 4T           |

Dans le programme, chaque trame est émise sous la forme d'une synchronisation (HIGH puis LOW), suivie des bits du code, poids fort en premier.

Une salve est une succession de trames identiques.

## Comparaison des trois sonnettes

| Caractéristique      | McKenzie                                                   | SilverCrest       | TECKNET           |
| -------------------- | ---------------------------------------------------------- | ----------------- | ----------------- |
| Fréquence            | 433,92 MHz                                                 | 433,92 MHz        | 433,92 MHz        |
| Modulation           | OOK                                                        | OOK               | OOK               |
| Codage des bits      | 1T/3T                                                      | 1T/3T             | 1T/3T             |
| Format observé       | 24 bits, puis 32 bits                                      | 24 bits           | 24 bits           |
| Temps élémentaire T  | 317 µs, puis 498 µs                                        | 207 µs            | 476 µs            |
| Synchronisation HIGH | 3T, puis 1T                                                | 1T                | 1T                |
| Synchronisation LOW  | 10T, puis 14T                                              | 31T               | 31T               |
| Code à chaque appui  | Cycle de 4 positions                                       | Fixe              | Fixe              |
| Protocole            | Salve 1 de type EV1527 ; salve 2 d'un format non identifié | Compatible EV1527 | Compatible EV1527 |

Cette comparaison met en évidence trois notions distinctes :

- La **modulation**, qui définit la manière dont la porteuse radio transporte l'information.
- Le **codage des bits**, qui définit la représentation des valeurs binaires 0 et 1.
- Le **protocole**, qui définit notamment la structure des trames, leur longueur et leur synchronisation.

Les trois sonnettes utilisent la même modulation et le même principe de codage des bits, sans nécessairement utiliser le même protocole.

## Paramètres d'émission

L'ordre retenu est McKenzie, SilverCrest, puis TECKNET.

| Sonnette          | Code                       | Bits | T      | Synchro (HIGH + LOW) | Trames | Durée nominale |
| ----------------- | -------------------------- | ----:| ------:| -------------------- | ------:| --------------:|
| McKenzie, salve 1 | selon la position du cycle | 24   | 317 µs | 3T + 10T             | 43     | ≈ 1,486 s      |
| McKenzie, salve 2 | selon la position du cycle | 32   | 498 µs | 1T + 14T             | 19     | ≈ 1,353 s      |
| SilverCrest       | `0x053C81`                 | 24   | 207 µs | 1T + 31T             | 30     | ≈ 0,795 s      |
| TECKNET           | `0x5EAD22`                 | 24   | 476 µs | 1T + 31T             | 30     | ≈ 1,828 s      |

Les nombres de trames retenus pour la McKenzie (43 et 19) correspondent aux observations effectuées sur le bouton d'origine, le second nombre étant approximatif.

La durée nominale d'une salve se calcule ainsi :

`durée = (syncHaut + syncBas + 4 × nbBits) × T × repet`

Un silence supplémentaire de 15 ms (`SILENCE`) est ajouté après chaque sonnette, y compris la dernière. Cette durée est supérieure à la plus longue synchronisation LOW (TECKNET : 31 × 476 µs = 14 756 µs). Ce silence permet de séparer les émissions ; son rôle exact dans la validation des trames par les récepteurs n'a pas été établi.

### Chronologie nominale d'une alerte

```text
t = 0          McKenzie (salve 1 puis salve 2)
t ≈ 2,854 s    SilverCrest
t ≈ 3,664 s    TECKNET
t ≈ 5,507 s    Fin de la séquence, puis TEMPO (5 s)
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

## Architecture du programme

Le programme distingue les paramètres propres à une salve des paramètres propres à une sonnette.

### Structure `Trame`

```cpp
struct Trame {
  uint32_t code;
  uint8_t  nbBits;
  uint16_t te;
  uint8_t  syncHaut;
  uint8_t  syncBas;
  uint8_t  repet;
};
```

| Champ      | Rôle                                             |
| ---------- | ------------------------------------------------ |
| `code`     | Code radio à émettre, sur 32 bits au maximum     |
| `nbBits`   | Nombre de bits utiles à transmettre              |
| `te`       | Temps élémentaire en microsecondes               |
| `syncHaut` | Durée HIGH de synchronisation, en multiples de T |
| `syncBas`  | Durée LOW de synchronisation, en multiples de T  |
| `repet`    | Nombre de répétitions de la trame dans la salve  |

### Structure `Sonnette`

```cpp
struct Sonnette {
  const char*  nom;
  const Trame* trames;
  uint8_t      nbTrames;
};
```

Cette structure associe un nom à un tableau de salves et à son nombre d'éléments. Une sonnette peut ainsi utiliser une seule salve, comme la SilverCrest et la TECKNET, ou plusieurs salves successives, comme la McKenzie.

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

Les fonctions d'émission restent communes aux trois sonnettes :

- `niveau()` : applique un niveau logique pendant une durée donnée.
- `envoyerBit()` : encode un bit selon le principe 1T/3T.
- `envoyerSalve()` : émet la synchronisation et les bits, puis répète la trame.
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
- **Latence :** avec les valeurs actuelles, la TECKNET ne commence à être émise qu'environ 3,7 s après la détection.

## Conclusion

Cette variante illustre la possibilité de commander plusieurs carillons sans fil à partir d'un seul détecteur PIR et d'un seul émetteur OOK à 433,92 MHz, malgré des différences dans la structure des trames radio et le changement de code de la McKenzie à chaque appui.

La séparation entre les données décrivant les signaux et les fonctions chargées de leur émission facilite l'intégration de nouveaux modèles compatibles, sans modifier le principe de fonctionnement du montage initial.
