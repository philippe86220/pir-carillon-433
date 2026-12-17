[🇫🇷 Version française](README_FR.md)

# 3 doorbells: PIR alert using three 433 MHz wireless chimes

This variant of the original project allows three commercially available wireless chimes (McKenzie, SilverCrest and TECKNET) to be triggered by a single PIR motion detector.

The ATmega328P microcontroller remains asleep when no motion is detected. When the PIR detects motion, the microcontroller wakes up and controls a 433.92 MHz radio transmitter to reproduce the signals of the original push buttons using OOK modulation.

The addition of the McKenzie doorbell led to a more generic program supporting several frame formats with different timings and synchronization patterns.

## Hardware

| Component | Connection |
| --- | --- |
| ATmega328P-based Arduino (Uno, Nano, Pro Mini…) | — |
| PIR motion detector (digital output) | Output → **D2** |
| 433 MHz OOK transmitter | DATA input → **D7** |

All grounds are connected together. The PIR and transmitter are powered according to their respective datasheets.

## Operation

1. **Sleep**: the microcontroller is in `SLEEP_MODE_PWR_DOWN` mode, with the ADC disabled. The pin change interrupt on D2 (PCINT18) allows it to wake up.
2. **Wake-up**: a change of state on D2 wakes the microcontroller. The interrupt service routine (ISR) is empty: its sole purpose is to wake the microcontroller.
3. **Alert**: if the PIR output is HIGH, the signals for the three doorbells are transmitted successively, then the program waits for `TEMPO` seconds.
4. **Return to sleep**: if the PIR output is still HIGH at the end of the delay, another alert is transmitted. Otherwise, the microcontroller returns to sleep.

Before entering sleep mode, the program checks the PIR output one last time with interrupts disabled. This precaution prevents the microcontroller from going to sleep when motion is already indicated by a persistent HIGH level. It does not guarantee detection of every very short pulse.

## Radio encoding common to all three doorbells

OOK modulation (*On-Off Keying*) consists of switching the radio carrier on and off.

T (or TE, elementary time) denotes the reference duration used to construct the pulses. Each bit has a nominal duration of 4T:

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
| Observed format | 24 and 32 bits | 24 bits | 24 bits |
| Elementary time T | 317 and 498 µs | 207 µs | 476 µs |
| Synchronization HIGH | 3T and 1T | 1T | 1T |
| Synchronization LOW | 10T and 14T | 31T | 31T |
| Code on each button press | Four-position cycle | Fixed | Fixed |
| Protocol | Format distinct from conventional EV1527 | EV1527-compatible | EV1527-compatible |

This comparison highlights three distinct concepts:

- **Modulation**, which defines how the radio carrier conveys information.
- **Bit encoding**, which defines how binary values 0 and 1 are represented.
- **Protocol**, which defines, among other things, frame structure, length and synchronization.

All three doorbells use the same modulation and bit encoding principle, without necessarily using the same protocol.

## Transmission parameters

The transmission order selected following the tests is McKenzie, SilverCrest, then TECKNET.

| Doorbell | Code | Bits | T | Sync (HIGH + LOW) | Frames | Nominal duration |
| --- | --- | ---: | ---: | --- | ---: | ---: |
| McKenzie, burst 1 | `0x1541DA` | 24 | 317 µs | 3T + 10T | 12 | ≈ 0.415 s |
| McKenzie, burst 2 | `0x305B85D3` | 32 | 498 µs | 1T + 14T | 6 | ≈ 0.427 s |
| SilverCrest | `0x053C81` | 24 | 207 µs | 1T + 31T | 30 | ≈ 0.795 s |
| TECKNET | `0x5EAD22` | 24 | 476 µs | 1T + 31T | 30 | ≈ 1.828 s |

The nominal duration of a burst is calculated as follows:

`duration = (syncHaut + syncBas + 4 × nbBits) × T × repet`

An additional 15 ms silence (`SILENCE`) is inserted after each doorbell, including the last one. This duration exceeds the longest synchronization LOW interval (TECKNET: 31 × 476 µs = 14,756 µs). This silence separates the transmissions; its exact role in frame validation by the receivers has not been established.

### Nominal alert timeline

```text
t = 0          McKenzie (burst 1 followed by burst 2)
t ≈ 0.857 s    SilverCrest
t ≈ 1.667 s    TECKNET
t ≈ 3.510 s    End of the sequence, followed by TEMPO (5 s)
```

These durations are theoretical: they do not account for instruction execution time, function calls or possible interrupts.

## McKenzie specific feature: four-position cycle

The original push button changes its code on each press, following the observed cycle below:

| Position | 24-bit code | 32-bit code |
| --- | --- | --- |
| 1 | `0x1541DA` | `0x305B85D3` |
| 2 | `0x15B18E` | `0x48C7D593` |
| 3 | `0x177246` | `0x305B85D3` |
| 4 | `0x1FD23A` | `0x48C7D593` |

The tests showed that repeatedly transmitting the first position is sufficient to trigger the chime. The program therefore retains only this position, with its two successive bursts.

The other three positions were not tested by retransmission. Whether each of the two bursts is individually necessary has not been established by the tests described here.

This four-position cycle alone is not sufficient to characterize a *rolling code* security mechanism.

## Program architecture

The program distinguishes the parameters specific to a burst from those specific to a doorbell.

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

The transmission functions are shared by all three doorbells:

- `niveau()`: applies a logic level for a specified duration.
- `envoyerBit()`: encodes a bit according to the 1T/3T principle.
- `envoyerSalve()`: transmits the synchronization pattern and bits, then repeats the frame.
- `envoyerSonnette()`: transmits all bursts associated with a doorbell, then inserts a silence.

## Settings

| Constant or parameter | Value | Purpose |
| --- | --- | --- |
| `TEMPO` | 5 | Pause in seconds after transmission |
| `SILENCE` | 15 | Silence in milliseconds after each doorbell |
| `repet` | See table | Number of frames per burst |

To add a doorbell using the same bit encoding principle, with frames of up to 32 bits, simply declare its `Trame` array and add it to `sonnettes[]`. The number of doorbells is calculated automatically.

A protocol using a different bit encoding or frame organization may require changes to the transmission functions.

## Experimental observations and limitations

- **Receiver proximity:** during testing, some chimes failed to sound when placed side by side. In separate rooms, operation was satisfactory. The exact cause of this phenomenon has not been determined.
- **Number of repetitions:** reducing the number of frames too far degrades reception reliability. The values retained in the program were validated during the tests performed.
- **Transmission order:** when the McKenzie signal was transmitted last, 6 frames of 24 bits and 4 frames of 32 bits were sufficient during testing. When transmitted first, the selected values are 12 and 6 frames respectively. The cause of this difference has not been established.

## Conclusion

This variant illustrates how several wireless chimes can be controlled using a single PIR motion detector and a single 433.92 MHz OOK transmitter, despite differences in radio frame structure.

Separating the data describing the signals from the functions responsible for transmitting them makes it easier to integrate new compatible models without changing the operating principle of the original circuit.
