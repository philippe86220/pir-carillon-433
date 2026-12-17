[🇬🇧 English version](README.md)


# 3 sonnettes : alerte PIR vers 3 carillons sans fil 433 MHz

Cette variante du projet initial permet de déclencher trois carillons sans fil du commerce (McKenzie, SilverCrest et TECKNET) à partir d'un seul détecteur de mouvement PIR.

Le microcontrôleur ATmega328P reste en sommeil en l'absence de mouvement. Lorsque le PIR détecte un mouvement, il se réveille et commande un émetteur radio à 433,92 MHz afin de reproduire les signaux des boutons d'origine, en modulation OOK.

L'ajout de la sonnette McKenzie a conduit à généraliser le programme pour prendre en charge plusieurs formats de trames, avec des durées et des synchronisations différentes.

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
3. **Alerte** : si le PIR est à l'état HIGH, les signaux des trois sonnettes sont émis successivement, puis le programme attend `TEMPO` secondes.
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

| Caractéristique      | McKenzie                              | SilverCrest       | TECKNET           |
| -------------------- | ------------------------------------- | ----------------- | ----------------- |
| Fréquence            | 433,92 MHz                            | 433,92 MHz        | 433,92 MHz        |
| Modulation           | OOK                                   | OOK               | OOK               |
| Codage des bits      | 1T/3T                                 | 1T/3T             | 1T/3T             |
| Format observé       | 24 et 32 bits                         | 24 bits           | 24 bits           |
| Temps élémentaire T  | 317 et 498 µs                         | 207 µs            | 476 µs            |
| Synchronisation HIGH | 3T et 1T                              | 1T                | 1T                |
| Synchronisation LOW  | 10T et 14T                            | 31T               | 31T               |
| Code à chaque appui  | Cycle de 4 positions                  | Fixe              | Fixe              |
| Protocole            | Format distinct de l'EV1527 classique | Compatible EV1527 | Compatible EV1527 |

Cette comparaison met en évidence trois notions distinctes :

- La **modulation**, qui définit la manière dont la porteuse radio transporte l'information.
- Le **codage des bits**, qui définit la représentation des valeurs binaires 0 et 1.
- Le **protocole**, qui définit notamment la structure des trames, leur longueur et leur synchronisation.

Les trois sonnettes utilisent la même modulation et le même principe de codage des bits, sans nécessairement utiliser le même protocole.

## Paramètres d'émission

L'ordre retenu à l'issue des essais est McKenzie, SilverCrest, puis TECKNET.

| Sonnette          | Code         | Bits | T      | Synchro (HIGH + LOW) | Trames | Durée nominale |
| ----------------- | ------------ | ----:| ------:| -------------------- | ------:| --------------:|
| McKenzie, salve 1 | `0x1541DA`   | 24   | 317 µs | 3T + 10T             | 12     | ≈ 0,415 s      |
| McKenzie, salve 2 | `0x305B85D3` | 32   | 498 µs | 1T + 14T             | 6      | ≈ 0,427 s      |
| SilverCrest       | `0x053C81`   | 24   | 207 µs | 1T + 31T             | 30     | ≈ 0,795 s      |
| TECKNET           | `0x5EAD22`   | 24   | 476 µs | 1T + 31T             | 30     | ≈ 1,828 s      |

La durée nominale d'une salve se calcule ainsi :

`durée = (syncHaut + syncBas + 4 × nbBits) × T × repet`

Un silence supplémentaire de 15 ms (`SILENCE`) est ajouté après chaque sonnette, y compris la dernière. Cette durée est supérieure à la plus longue synchronisation LOW (TECKNET : 31 × 476 µs = 14 756 µs). Ce silence permet de séparer les émissions ; son rôle exact dans la validation des trames par les récepteurs n'a pas été établi.

### Chronologie nominale d'une alerte

```text
t = 0          McKenzie (salve 1 puis salve 2)
t ≈ 0,857 s    SilverCrest
t ≈ 1,667 s    TECKNET
t ≈ 3,510 s    Fin de la séquence, puis TEMPO (5 s)
```

Ces durées sont théoriques : elles ne tiennent pas compte du temps d'exécution des instructions, des appels de fonctions et des interruptions éventuelles.

## Particularité de la McKenzie : cycle de quatre positions

Le bouton d'origine change de code à chaque appui, selon le cycle observé suivant :

| Position | Code sur 24 bits | Code sur 32 bits |
| -------- | ---------------- | ---------------- |
| 1        | `0x1541DA`       | `0x305B85D3`     |
| 2        | `0x15B18E`       | `0x48C7D593`     |
| 3        | `0x177246`       | `0x305B85D3`     |
| 4        | `0x1FD23A`       | `0x48C7D593`     |

Les essais ont montré que la répétition de la première position suffit à déclencher le carillon. Le programme conserve donc uniquement cette position, avec ses deux salves successives.

Les trois autres positions n'ont pas fait l'objet d'essais de réémission. La nécessité de chacune des deux salves, prise isolément, n'a pas été établie par les essais décrits ici.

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

Pour ajouter une sonnette utilisant le même principe de codage, avec des trames de 32 bits au maximum, il suffit de déclarer son tableau de `Trame` et de l'ajouter dans `sonnettes[]`. Le nombre de sonnettes est calculé automatiquement.

Un protocole utilisant un autre codage des bits ou une autre organisation des trames pourrait nécessiter une adaptation des fonctions d'émission.

## Observations expérimentales et limites

- **Proximité des récepteurs :** lors des essais, des sonneries ont été manquées lorsque les carillons étaient placés côte à côte. Dans des pièces séparées, le fonctionnement a été satisfaisant. La cause exacte de ce phénomène n'a pas été déterminée.
- **Nombre de répétitions :** une réduction excessive du nombre de trames dégrade la fiabilité de la réception. Les valeurs retenues dans le programme ont été validées lors des essais réalisés.
- **Ordre d'émission :** lorsque la McKenzie était émise en dernier, 6 trames de 24 bits et 4 trames de 32 bits suffisaient lors des essais. En première position, les valeurs retenues sont respectivement 12 et 6 trames. La cause de cette différence n'a pas été établie.

## Conclusion

Cette variante illustre la possibilité de commander plusieurs carillons sans fil à partir d'un seul détecteur PIR et d'un seul émetteur OOK à 433,92 MHz, malgré des différences dans la structure des trames radio.

La séparation entre les données décrivant les signaux et les fonctions chargées de leur émission facilite l'intégration de nouveaux modèles compatibles, sans modifier le principe de fonctionnement du montage initial.
