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
