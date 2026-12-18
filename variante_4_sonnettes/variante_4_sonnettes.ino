
 // ============================================================
//  Émetteur 433 MHz déclenché par détecteur PIR
//  Fait sonner 4 carillons sans fil (codage OOK 1T/3T)
//
//  Ordre d'émission :
//  - McKenzie    : 2 salves enchaînées, cycle de 4 positions
//        salve 1 : 24 bits, T = 317 µs, 43 trames
//        salve 2 : 32 bits, T = 498 µs, 19 trames
//        durée totale ≈ 2,84 s
//  - SilverCrest : 24 bits, T = 207 µs, 30 trames (≈ 0,80 s)
//  - TECKNET     : 24 bits, T = 476 µs, 30 trames (≈ 1,83 s)
//  - Sentinel    : 24 bits, T = 322 µs, 60 trames (≈ 2,11 s)
//
//  Codage d'un bit :  0 = HIGH 1T + LOW 3T
//                     1 = HIGH 3T + LOW 1T
//
//  Chaque trame = synchro (HIGH puis LOW) suivie des bits,
//  poids fort en premier.
//
//  Les durées de synchronisation sont exprimées directement
//  en microsecondes afin de permettre des durées qui ne sont
//  pas nécessairement des multiples entiers du TE.
//
//  Important : les récepteurs ne doivent pas être dans la même
//  pièce (des récepteurs proches se perturbent entre eux).
// ============================================================

#include <avr/sleep.h>

#define TEMPO   5                // pause en secondes après l'émission
#define SILENCE 15               // ms de silence entre deux sonnettes
                                 // (≥ plus longue synchro LOW :
                                 // 31 × 476 µs ≈ 14,8 ms)

#define PIR_PIN 2                // PD2 = PCINT18
#define OOK_PIN 7                // entrée DATA de l'émetteur

// ------------------------------------------------------------
//  Description d'une salve de trames identiques
// ------------------------------------------------------------
struct Trame {
  uint32_t code;       // code à émettre (jusqu'à 32 bits)
  uint8_t  nbBits;     // nombre de bits utiles du code
  uint16_t te;         // temps élémentaire T en µs
  uint16_t syncHaut;   // durée HIGH de la synchro en µs
  uint16_t syncBas;    // durée LOW de la synchro en µs
  uint8_t  repet;      // nombre de trames dans la salve
};

// ------------------------------------------------------------
//  Une sonnette = une ou plusieurs salves émises à la suite
// ------------------------------------------------------------
struct Sonnette {
  const char*  nom;
  const Trame* trames;
  uint8_t      nbTrames;
};

// --- McKenzie : cycle répétitif de 4 positions --------------
//  Comme le bouton d'origine, on passe à la position suivante
//  à chaque alerte (cycle vérifié par capture de 8 appuis) :
//
//    position   24 bits (ID EV1527 + commande)   32 bits
//       1         0x1541DA                       0x305B85D3
//       2         0x15B18E                       0x48C7D593
//       3         0x177246                       0x305B85D3
//       4         0x1FD23A                       0x48C7D593

const uint32_t mckCode24[4] = {
  0x1541DAUL,
  0x15B18EUL,
  0x177246UL,
  0x1FD23AUL
};

const uint32_t mckCode32[2] = {
  0x305B85D3UL,
  0x48C7D593UL
};                                     // positions impaires / paires

Trame trMckenzie[] = {                  // non const : les codes changent
  { 0x1541DAUL,   24, 317, 951, 3170, 43 },  // salve 1 (≈ 1,49 s)
  { 0x305B85D3UL, 32, 498, 498, 6972, 19 },  // salve 2 (≈ 1,35 s)
};

uint8_t mckPos = 0;                     // 0..3 = positions 1..4

// Charge la position courante dans trMckenzie puis avance le cycle
void avancerMckenzie() {
  trMckenzie[0].code = mckCode24[mckPos];
  trMckenzie[1].code = mckCode32[mckPos & 1];
  mckPos = (mckPos + 1) & 3;            // 0,1,2,3,0,1…
}

// --- SilverCrest --------------------------------------------
//  Synchro : HIGH = 1T, LOW = 31T
const Trame trSilvercrest[] = {
  { 0x053C81UL, 24, 207, 207, 6417, 30 },
};

// --- TECKNET ------------------------------------------------
//  Synchro : HIGH = 1T, LOW = 31T
const Trame trTecknet[] = {
  { 0x5EAD22UL, 24, 476, 476, 14756, 30 },
};

// --- SCS Sentinel -------------------------------------------
//  Analyse de la capture RTL-SDR :
//    Code binaire : 010000000110100010110101
//    Code hexa    : 0x4068B5
//    TE           : ≈ 321,5 µs
//    Synchro HIGH : 500 µs
//    Synchro LOW  : 3820 µs
//
//  Contrairement aux autres sonnettes, les durées de
//  synchronisation ne sont pas des multiples entiers du TE.
//
//  60 répétitions pour reproduire approximativement
//  la durée de l'émission originale.
const Trame trSentinel[] = {
  { 0x4068B5UL, 24, 322, 500, 3820, 60 },
};

// ------------------------------------------------------------
//  Ordre d'émission des quatre sonnettes
// ------------------------------------------------------------
const Sonnette sonnettes[] = {
  { "McKenzie",    trMckenzie,    sizeof(trMckenzie)    / sizeof(Trame) },
  { "SilverCrest", trSilvercrest, sizeof(trSilvercrest) / sizeof(Trame) },
  { "TECKNET",     trTecknet,     sizeof(trTecknet)     / sizeof(Trame) },
  { "Sentinel",    trSentinel,    sizeof(trSentinel)    / sizeof(Trame) },
};

const uint8_t NB_SONNETTES =
  sizeof(sonnettes) / sizeof(sonnettes[0]);

// ------------------------------------------------------------
ISR(PCINT2_vect) {}              // réveil seulement

// ------------------------------------------------------------
//  Émission d'un niveau pendant une durée donnée.
//  Les durées supérieures à 16000 µs sont découpées.
// ------------------------------------------------------------
void niveau(uint8_t etat, uint32_t duree) {
  digitalWrite(OOK_PIN, etat);

  while (duree > 16000UL) {
    delayMicroseconds(16000);
    duree -= 16000UL;
  }

  delayMicroseconds((unsigned int)duree);
}

// ------------------------------------------------------------
//  Émission d'un bit : 0 = 1T/3T, 1 = 3T/1T
// ------------------------------------------------------------
void envoyerBit(bool bit, uint16_t te) {
  niveau(HIGH, bit ? 3UL * te : te);
  niveau(LOW,  bit ? te : 3UL * te);
}

// ------------------------------------------------------------
//  Émission d'une salve : (synchro + bits) x repet
//
//  Les durées de synchronisation sont désormais exprimées
//  directement en microsecondes.
// ------------------------------------------------------------
void envoyerSalve(const Trame& t) {
  for (uint8_t r = 0; r < t.repet; r++) {

    niveau(HIGH, t.syncHaut);          // synchro HIGH
    niveau(LOW,  t.syncBas);           // synchro LOW

    for (int8_t i = t.nbBits - 1; i >= 0; i--) {
      envoyerBit((t.code >> i) & 1UL, t.te);
    }
  }

  digitalWrite(OOK_PIN, LOW);
}

// ------------------------------------------------------------
//  Émission complète d'une sonnette (toutes ses salves),
//  suivie d'un silence pour que son récepteur valide
//  la dernière trame avant la sonnette suivante.
// ------------------------------------------------------------
void envoyerSonnette(const Sonnette& s) {
  for (uint8_t n = 0; n < s.nbTrames; n++) {
    envoyerSalve(s.trames[n]);
  }

  delay(SILENCE);
}

// ------------------------------------------------------------
//  Mise en sommeil (identique au code de base)
// ------------------------------------------------------------
void entrerEnSommeil() {
  digitalWrite(OOK_PIN, LOW);
  ADCSRA &= ~(1 << ADEN);
  set_sleep_mode(SLEEP_MODE_PWR_DOWN);

  noInterrupts();

  PCMSK2 = bit(PCINT18);                // surveiller D2 seulement
  PCIFR  = bit(PCIF2);                  // effacer un éventuel flag
  PCICR |= bit(PCIE2);

  if (digitalRead(PIR_PIN) == HIGH) {   // mouvement apparu entre-temps
    PCICR &= ~bit(PCIE2);               // on ne dort pas
    interrupts();
    return;
  }

  sleep_enable();
  // sleep_bod_disable();               // optionnel : DOIT rester ici
  interrupts();
  sleep_cpu();                          // dort jusqu'à un changement sur D2

  sleep_disable();
  PCICR &= ~bit(PCIE2);
}

// ------------------------------------------------------------
void setup() {
  pinMode(OOK_PIN, OUTPUT);
  digitalWrite(OOK_PIN, LOW);
  pinMode(PIR_PIN, INPUT);
}

// ------------------------------------------------------------
void loop() {
  if (digitalRead(PIR_PIN) == HIGH) {   // mouvement : on avertit

    avancerMckenzie();                 // position suivante du cycle

    for (uint8_t n = 0; n < NB_SONNETTES; n++) {
      envoyerSonnette(sonnettes[n]);
    }

    delay(TEMPO * 1000UL);

  } else {
    entrerEnSommeil();                  // aucun mouvement : on dort
  }
}

