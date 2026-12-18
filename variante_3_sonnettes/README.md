[🇫🇷 Version française](README_FR.md)

# Three doorbells: PIR-triggered alert for three 433 MHz wireless chimes

This variant of the original project allows three commercially available wireless chimes (McKenzie, SilverCrest and TECKNET) to be triggered by a single PIR motion detector.

The ATmega328P microcontroller remains asleep when no motion is detected. When the PIR detects motion, it wakes up and controls a 433.92 MHz radio transmitter to reproduce the signals of the original push buttons using OOK modulation.

Adding the McKenzie doorbell led to a more generic program supporting multiple frame formats, different timings and synchronization patterns, and a code that changes with each alert.

## Hardware

| Component | Connection |
| --- | --- |
| ATmega328P-based Arduino (Uno, Nano, Pro Mini…) | — |
| PIR motion detector (digital output) | Output → **D2** |
| 433 MHz OOK transmitter | DATA input → **D7** |

All grounds are connected together. The PIR and transmitter are powered according to their respective datasheets.

## Operation

1. **Sleep**: the microcontroller is in `SLEEP_MODE_PWR_DOWN`, with the ADC disabled. The pin-change interrupt on D2 (PCINT18) allows it to wake up.
2. **Wake-up**: a change of state on D2 wakes the microcontroller. The interrupt service routine (ISR) is empty: its sole purpose is to wake the device.
3. **Alert**: if the PIR output is HIGH, the program loads the current McKenzie cycle position and prepares the next one, then transmits the signals for all three doorbells in succession. It then waits for `TEMPO` seconds.
4. **Return**: if the PIR output is still HIGH at the end of the delay, another alert is transmitted. Otherwise, the microcontroller returns to sleep.

Before entering sleep, the program checks the PIR state one last time with interrupts disabled. This precaution prevents it from going to sleep while motion is already indicated by a persistent HIGH level. It does not guarantee detection of every very short pulse.

## Radio encoding common to all three doorbells

OOK (*On-Off Keying*) modulation consists of switching the radio carrier on and off.

T (or TE, elementary time) denotes the reference duration used to construct the pulses. Each bit nominally lasts 4T:

| Bit | HIGH | LOW | Total duration |
| --- | --- | --- | --- |
| `0` | 1T | 3T | 4T |
| `1` | 3T | 1T | 4T |

In the program, each frame is transmitted as a synchronization pattern (HIGH followed by LOW), followed by the code bits, most significant bit first.

A burst is a sequence of identical frames.

## Comparison of the three doorbells

| Characteristic | McKenzie | SilverCrest | TECKNET |
| --- | --- | --- | --- |
| Frequency | 433.92 MHz | 433.92 MHz | 433.92 MHz |
| Modulation | OOK | OOK | OOK |
| Bit encoding | 1T/3T | 1T/3T | 1T/3T |
| Observed format | 24 bits, then 32 bits | 24 bits | 24 bits |
| Elementary time T | 317 µs, then 498 µs | 207 µs | 476 µs |
| Synchronization HIGH | 3T, then 1T | 1T | 1T |
| Synchronization LOW | 10T, then 14T | 31T | 31T |
| Code on each press | Four-position cycle | Fixed | Fixed |
| Protocol | EV1527-like first burst; unidentified second-burst format | EV1527-compatible | EV1527-compatible |

This comparison highlights three distinct concepts:

- **Modulation**, which defines how the radio carrier conveys information.
- **Bit encoding**, which defines how binary values 0 and 1 are represented.
- **Protocol**, which defines, among other things, frame structure, length and synchronization.

All three doorbells use the same modulation and bit encoding principle, but do not necessarily use the same protocol.

## Transmission parameters

The selected order is McKenzie, SilverCrest, then TECKNET.

| Doorbell | Code | Bits | T | Synchronization (HIGH + LOW) | Frames | Nominal duration |
| --- | --- | ---: | ---: | --- | ---: | ---: |
| McKenzie, burst 1 | Depends on cycle position | 24 | 317 µs | 3T + 10T | 43 | ≈ 1.486 s |
| McKenzie, burst 2 | Depends on cycle position | 32 | 498 µs | 1T + 14T | 19 | ≈ 1.353 s |
| SilverCrest | `0x053C81` | 24 | 207 µs | 1T + 31T | 30 | ≈ 0.795 s |
| TECKNET | `0x5EAD22` | 24 | 476 µs | 1T + 31T | 30 | ≈ 1.828 s |

The McKenzie frame counts selected (43 and 19) correspond to observations of the original push button, with the second count being approximate.

The nominal duration of a burst is calculated as follows:

`duration = (syncHaut + syncBas + 4 × nbBits) × T × repet`

An additional 15 ms silence (`SILENCE`) is inserted after each doorbell, including the last one. This duration exceeds the longest synchronization LOW interval (TECKNET: 31 × 476 µs = 14,756 µs). This silence separates the transmissions; its exact role in frame validation by the receivers has not been established.

### Nominal alert timeline

```text
t = 0          McKenzie (burst 1 then burst 2)
t ≈ 2.854 s    SilverCrest
t ≈ 3.664 s    TECKNET
t ≈ 5.507 s    End of sequence, then TEMPO (5 s)
```

These durations are theoretical: they do not include instruction execution time, function calls or possible interrupts.

## McKenzie: four-position cycle

The original push button changes its code with each press. A capture of eight consecutive presses confirmed the following cycle, always traversed in the same order:

| Position | 24-bit code | ID (20 bits) | Command (4 bits) | 32-bit code |
| --- | --- | --- | --- | --- |
| 1 | `0x1541DA` | `0x1541D` | `0xA` | `0x305B85D3` |
| 2 | `0x15B18E` | `0x15B18` | `0xE` | `0x48C7D593` |
| 3 | `0x177246` | `0x17724` | `0x6` | `0x305B85D3` |
| 4 | `0x1FD23A` | `0x1FD23` | `0xA` | `0x48C7D593` |

### Contents of a button press

This table should be read row by row: **one press corresponds to a single position**. The code does not change during a press; the position advances from one press to the next.

One press transmits:

- 43 identical 24-bit frames carrying the code for the current position;
- followed by approximately 19 identical 32-bit frames carrying the 32-bit code for the same position.

The capture of eight consecutive presses illustrates this:

| Press | Position | 24-bit frames | 32-bit frames |
| --- | --- | --- | --- |
| 1 | 2 | 43 × `0x15B18E` | ≈ 19 × `0x48C7D593` |
| 2 | 3 | 43 × `0x177246` | ≈ 19 × `0x305B85D3` |
| 3 | 4 | 43 × `0x1FD23A` | ≈ 19 × `0x48C7D593` |
| 4 | 1 | 43 × `0x1541DA` | ≈ 19 × `0x305B85D3` |
| 5 | 2 | 43 × `0x15B18E` | ≈ 19 × `0x48C7D593` |
| 6 | 3 | 43 × `0x177246` | ≈ 19 × `0x305B85D3` |
| 7 | 4 | 43 × `0x1FD23A` | ≈ 19 × `0x48C7D593` |
| 8 | 1 | 43 × `0x1541DA` | ≈ 19 × `0x305B85D3` |

The number of 32-bit frames is approximate: rtl_433 split each press into two recordings, and one or two frames are incomplete at the boundary.

### Observations

- The 24-bit burst is recognized by rtl_433 as an EV1527-like frame: a 20-bit identifier and a 4-bit command. The identifier changes at each position: the button behaves like four EV1527 transmitters used in turn. The device name displayed by rtl_433 (“Kerui-Security”) refers only to the recognized format.
- rtl_433 does not display presses at position 3: their command (`0x6`) is not recognized by its decoder, even though the signal is received correctly.
- The 32-bit code takes only two values, alternating between odd and even positions.

### Reproduction by the program

During the initial tests, the program always repeated position 1. The chime rang on the first attempt but behaved inconsistently afterwards. The program now reproduces the behavior of the original button: on each alert, `avancerMckenzie()` loads **one** position, whose 24-bit code is transmitted 43 times, followed by its 32-bit code 19 times. The next alert uses the following position. With this version, the chime rings on every alert.

The exact receiver mechanism has not been established. One hypothesis is that it ignores a code identical to the previous one. Tests showed that both the 24-bit and 32-bit bursts are required to trigger the McKenzie chime. The respective role of each burst remains to be determined.

This four-position cycle alone is not sufficient to establish the existence of a *rolling code* security mechanism.

## Program architecture

The program distinguishes burst-specific parameters from doorbell-specific parameters.

### `Trame` structure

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

| Field | Purpose |
| --- | --- |
| `code` | Radio code to transmit, up to 32 bits |
| `nbBits` | Number of meaningful bits to transmit |
| `te` | Elementary time in microseconds |
| `syncHaut` | Synchronization HIGH duration, in multiples of T |
| `syncBas` | Synchronization LOW duration, in multiples of T |
| `repet` | Number of frame repetitions in the burst |

### `Sonnette` structure

```cpp
struct Sonnette {
  const char*  nom;
  const Trame* trames;
  uint8_t      nbTrames;
};
```

This structure associates a name with an array of bursts and its number of elements. A doorbell can therefore use a single burst, like SilverCrest and TECKNET, or several successive bursts, like McKenzie.

### McKenzie cycle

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

The `trMckenzie` array is not declared `const`, unlike the arrays for the other doorbells: `avancerMckenzie()` writes the codes for the current position into it, then advances to the next one. The position is stored in RAM; after a power cycle, the cycle restarts at position 1.

### Transmission functions

The transmission functions remain common to all three doorbells:

- `niveau()`: applies a logic level for a specified duration.
- `envoyerBit()`: encodes a bit using the 1T/3T principle.
- `envoyerSalve()`: transmits synchronization and bits, then repeats the frame.
- `envoyerSonnette()`: transmits all bursts associated with a doorbell, then inserts a silence.

## Settings

| Constant or parameter | Value | Purpose |
| --- | --- | --- |
| `TEMPO` | 5 | Delay in seconds after transmission |
| `SILENCE` | 15 | Silence in milliseconds after each doorbell |
| `repet` | See table | Number of frames per burst |

To add a fixed-code doorbell using the same bit encoding principle, with frames of up to 32 bits, simply declare its `Trame` array and add it to `sonnettes[]`. The number of doorbells is calculated automatically.

To retain only selected doorbells, simply comment out the unwanted entries in `sonnettes[]`.

A protocol using a different bit encoding or frame organization may require changes to the transmission functions.

## Experimental observations and limitations

- **Receiver proximity:** during testing, some chimes failed to ring when placed side by side. Operation was satisfactory in separate rooms. The exact cause of this phenomenon has not been determined.
- **Number of repetitions:** reducing the frame count excessively degrades reception reliability. For SilverCrest and TECKNET, the selected values were validated during testing. For McKenzie, the program uses the values observed on the original button, with an estimate for the second burst.
- **Earlier McKenzie tests:** repeating position 1 with reduced frame counts (6 + 4, then 12 + 6) produced inconsistent results. These tests do not distinguish the effect of the frame count from that of repeating the same code.
- **Latency:** with the current values, TECKNET transmission does not begin until approximately 3.7 s after detection.

## Conclusion

This variant illustrates how several wireless chimes can be controlled by a single PIR detector and a single 433.92 MHz OOK transmitter, despite differences in radio frame structure and the McKenzie code changing with each press.

Separating the data describing the signals from the functions responsible for transmission makes it easier to integrate new compatible models without changing the operating principle of the original project.
