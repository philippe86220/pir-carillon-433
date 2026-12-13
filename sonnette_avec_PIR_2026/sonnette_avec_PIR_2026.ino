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
  if (digitalRead(PIR_PIN) == HIGH) {     // présence : on avertit
    envoyerTrame();
    delay(TEMPO * 1000UL);
  } else {
    entrerEnSommeil();                    // personne : on dort
  }
}
