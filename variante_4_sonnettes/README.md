[🇫🇷 Version française](README_FR.md)

# 4 doorbells: PIR alert to four 433 MHz wireless chimes

This variant of the original project triggers four commercial wireless chimes (McKenzie, SilverCrest, TECKNET and SCS Sentinel) using a single PIR motion detector.

The ATmega328P microcontroller remains asleep when no motion is detected. When the PIR detects motion, the microcontroller wakes up and drives a 433.92 MHz radio transmitter to reproduce the signals of the original doorbell buttons using OOK modulation.

The addition of the McKenzie doorbell led to a more general program supporting multiple frame formats, different timings and synchronization patterns, and a code that changes with each alert.

The SCS Sentinel introduces another difference: its synchronization timings are not integer multiples of the elementary time T. Synchronization durations are now stored directly in microseconds, without changing the timings of the three previously supported doorbells.

## Hardware

| Component | Connection |
| --- | --- |
| ATmega328P-based Arduino (Uno, Nano, Pro Mini, etc.) | — |
| PIR motion detector (digital output) | Output → **D2** |
| 433 MHz OOK transmitter | DATA input → **D7** |

All grounds are connected together. The PIR and transmitter are powered according to their respective datasheets.

## How it works

1. **Sleep:** the microcontroller enters `SLEEP_MODE_PWR_DOWN`, with the ADC disabled. A pin-change interrupt on D2 (PCINT18) allows it to wake up.
2. **Wake-up:** a change of state on D2 wakes the microcontroller. The interrupt service routine (ISR) is empty; it is used only for wake-up.
3. **Alert:** if the PIR output is HIGH, the program loads the current McKenzie cycle position and prepares the next one, then transmits the signals for all four doorbells in sequence. It waits for `TEMPO` seconds afterwards.
4. **Return:** if the PIR output is still HIGH at the end of the delay, another alert is transmitted. Otherwise, the microcontroller returns to sleep.

Before entering sleep, the program checks the PIR state one last time with interrupts disabled. This avoids going to sleep while motion is already indicated by a persistent HIGH level. It does not guarantee detection of every very short pulse.

## Radio encoding shared by all four doorbells

OOK (*On-Off Keying*) modulation consists of switching the radio carrier on and off.

T (or TE, elementary time) denotes the reference duration used to construct the pulses. Each bit nominally lasts 4T:

| Bit | HIGH | LOW | Total duration |
| --- | --- | --- | --- |
| `0` | 1T | 3T | 4T |
| `1` | 3T | 1T | 4T |

In the program, each frame is transmitted as a synchronization pulse (HIGH followed by LOW), followed by the code bits, most significant bit first (MSB first).

A burst is a sequence of identical frames.

## Comparison of the four doorbells

| Feature | McKenzie | SilverCrest | TECKNET | SCS Sentinel |
| --- | --- | --- | --- | --- |
| Nominal frequency | 433.92 MHz | 433.92 MHz | 433.92 MHz | 433.92 MHz |
| Modulation | OOK | OOK | OOK | OOK |
| Bit encoding | 1T/3T | 1T/3T | 1T/3T | ≈ 1T/3T |
| Observed format | 24 bits, then 32 bits | 24 bits | 24 bits | 24 bits |
| Elementary time T | 317 µs, then 498 µs | 207 µs | 476 µs | ≈ 321.5 µs (322 µs in the program) |
| Synchronization HIGH | 3T, then 1T | 1T | 1T | 500 µs |
| Synchronization LOW | 10T, then 14T | 31T | 31T | 3,820 µs |
| Code between button presses | Four-position cycle | Fixed | Fixed | To be confirmed across independent presses |
| Protocol | Burst 1: EV1527-like; burst 2: unidentified | EV1527-compatible | EV1527-compatible | Unidentified; synchronization differs from standard EV1527 |

This comparison highlights three distinct concepts:

- **Modulation:** how the radio carrier conveys information.
- **Bit encoding:** how binary values 0 and 1 are represented.
- **Protocol:** the frame structure, length, synchronization and other conventions.

All four doorbells share the same modulation and basic bit-encoding principle, but do not necessarily use the same protocol.

## Transmission parameters

The transmission order is McKenzie, SilverCrest, TECKNET, then SCS Sentinel. The Sentinel is placed last to preserve the existing sequence for the other three chimes.

| Doorbell | Code | Bits | T | Synchronization (HIGH + LOW) | Frames | Nominal duration |
| --- | --- | ---: | ---: | --- | ---: | ---: |
| McKenzie, burst 1 | depends on cycle position | 24 | 317 µs | 951 + 3,170 µs | 43 | ≈ 1.486 s |
| McKenzie, burst 2 | depends on cycle position | 32 | 498 µs | 498 + 6,972 µs | 19 | ≈ 1.353 s |
| SilverCrest | `0x053C81` | 24 | 207 µs | 207 + 6,417 µs | 30 | ≈ 0.795 s |
| TECKNET | `0x5EAD22` | 24 | 476 µs | 476 + 14,756 µs | 30 | ≈ 1.828 s |
| SCS Sentinel | `0x4068B5` | 24 | 322 µs | 500 + 3,820 µs | 60 | ≈ 2.114 s |

The McKenzie frame counts (43 and 19) are based on observations of the original button; the second count is approximate.

For the Sentinel, 60 repetitions are programmed to approximate the original button capture (59 complete frames and one incomplete final frame).

The nominal duration of a burst is calculated as follows:

`duration (µs) = (syncHaut + syncBas + 4 × nbBits × te) × repet`

An additional 15 ms of silence (`SILENCE`) is inserted after every doorbell, including the last one. This is longer than the longest synchronization LOW period (TECKNET: 31 × 476 µs = 14,756 µs). This separates transmissions; its exact role in receiver frame validation has not been established.

### Nominal alert timeline

```text
t = 0          McKenzie (burst 1 followed by burst 2)
t ≈ 2.854 s    SilverCrest
t ≈ 3.664 s    TECKNET
t ≈ 5.507 s    SCS Sentinel
t ≈ 7.635 s    End of sequence, followed by TEMPO (5 s)
t ≈ 12.635 s   New alert if the PIR is still HIGH
```

These durations are theoretical and exclude instruction execution time, function-call overhead and possible interrupts.

## McKenzie: a four-position cycle

The original button changes its code on each press. A capture of eight consecutive presses confirmed the following cycle, always in the same order:

| Position | 24-bit code | ID (20 bits) | Command (4 bits) | 32-bit code |
| --- | --- | --- | --- | --- |
| 1 | `0x1541DA` | `0x1541D` | `0xA` | `0x305B85D3` |
| 2 | `0x15B18E` | `0x15B18` | `0xE` | `0x48C7D593` |
| 3 | `0x177246` | `0x17724` | `0x6` | `0x305B85D3` |
| 4 | `0x1FD23A` | `0x1FD23` | `0xA` | `0x48C7D593` |

### What one button press contains

Read this table one row at a time: **one press corresponds to a single position**. The code does not change during a press; the position advances from one press to the next.

One press transmits:

- 43 identical 24-bit frames containing the code for the current position;
- then approximately 19 identical 32-bit frames containing the 32-bit code for that same position.

The capture of eight successive presses illustrates this behavior:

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

The number of 32-bit frames is approximate: rtl_433 split each press into two records, and one or two frames are incomplete at the boundary.

### Observations

- The 24-bit burst is recognized by rtl_433 as an EV1527-like frame with a 20-bit identifier and a 4-bit command. The identifier changes with each position: the button behaves like four EV1527 transmitters used in turn. The device name displayed by rtl_433 (“Kerui-Security”) refers only to the recognized format.
- rtl_433 does not report presses at position 3: its decoder does not recognize command `0x6`, even though the signal is correctly received.
- The 32-bit code takes only two values, alternating between odd and even positions.

### Reproducing the cycle in the program

During early tests, the program always repeated position 1. The chime rang on the first attempt but behaved inconsistently afterwards. The program now reproduces the original button's behavior: on each alert, `avancerMckenzie()` loads **one** position, transmits its 24-bit code 43 times, then its 32-bit code 19 times. The next alert uses the next position. With this version, the McKenzie chime was triggered on every alert during testing.

The receiver's exact mechanism has not been established. One hypothesis is that it ignores a code identical to the previous one. Tests showed that both the 24-bit and 32-bit bursts are required to trigger the McKenzie chime. The specific role of each remains to be determined.

This four-position cycle is not sufficient to establish the existence of a security mechanism such as a *rolling code*.

## Analysis of the SCS Sentinel

### Original signal acquisition

The `capture_sentinel.ook` file, recorded on December 18, 2026 using an RTL-SDR receiver, contains 1,499 HIGH/LOW duration pairs split into two blocks of 1,200 and 299 pairs.

| Parameter | Value |
| --- | --- |
| Center frequency | 433.920 MHz |
| Measured frequency (first block) | 433.932064 MHz |
| Sample rate | 250,000 Hz |
| Timing resolution | 4 µs |
| Signal-to-noise ratio (SNR) | 31.2 dB |
| Identical complete frames | 59/59 |

A final frame has an extended last LOW period: its normal ending is not fully observable.

### Bit encoding

Two distinct pulse categories can be identified:

| Bit | Median HIGH | Median LOW | Total duration | Programmed HIGH / LOW |
| --- | ---: | ---: | ---: | --- |
| 0 | 340 µs | 948 µs | 1,288 µs | 322 / 966 µs |
| 1 | 976 µs | 308 µs | 1,284 µs | 966 / 322 µs |

A bit lasts approximately 1,286 µs, giving TE ≈ 1,286 / 4 = 321.5 µs. The program uses 322 µs and retains the nominal 1T/3T bit encoding shared by all four chimes. The measured timings are therefore not reproduced exactly; the deviations may be partly due to demodulation.

### Synchronization and guard time

| Parameter | Minimum | Median | Maximum |
| --- | ---: | ---: | ---: |
| Synchronization HIGH | 496 µs | 500 µs | 504 µs |
| LOW (GT, guard time) | 3,816 µs | 3,820 µs | 3,828 µs |

The LOW/HIGH ratio is 7.64. Synchronization corresponds approximately to 1.56T + 11.88T, rather than the standard EV1527 pattern of 1T + 31T. An analyzer requiring a minimum LOW/HIGH ratio of 10 would not identify this separator.

In the capture, the bits precede the separator. In the program, synchronization precedes the bits, consistently with the shared architecture. Within a repeating burst, these conventions describe the same periodic sequence; only the start and end of the burst differ.

### Decoding

Using short HIGH = 0 and long HIGH = 1, most significant bit first:

```text
Binary      : 0100 0000 0110 1000 1011 0101
Hexadecimal : 0x4068B5
Decimal     : 4221109
```

The measured median duration of a complete frame is 35.184 ms (minimum 35.156 ms, maximum 35.228 ms). The capture represents approximately 2.117 s. The programmed burst of 60 frames has a nominal duration of 2.114 s.

A possible division into a 20-bit identifier (`0x4068B`) and a 4-bit command (`0x5`) remains a hypothesis. Repetition of the same code within one transmission does not prove that the code is fixed across separate button presses. The different synchronization pattern also prevents definitive identification as standard EV1527.

## Program architecture

The program separates burst-specific parameters from doorbell-specific parameters.

### The `Trame` structure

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

| Field | Purpose |
| --- | --- |
| `code` | Radio code to transmit, up to 32 bits |
| `nbBits` | Number of meaningful bits to transmit |
| `te` | Elementary time in microseconds |
| `syncHaut` | Synchronization HIGH duration in microseconds |
| `syncBas` | Synchronization LOW duration in microseconds |
| `repet` | Number of frame repetitions in the burst |

### The `Sonnette` structure

```cpp
struct Sonnette {
  const char*  nom;
  const Trame* trames;
  uint8_t      nbTrames;
};
```

This structure associates a name with an array of bursts and its number of elements. A doorbell can use a single burst, like SilverCrest, TECKNET and Sentinel, or several consecutive bursts, like McKenzie.

### Burst parameters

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

The `syncHaut` and `syncBas` fields are now of type `uint16_t`, in microseconds. In `envoyerSalve()`, the calls are now directly `niveau(HIGH, t.syncHaut)` and `niveau(LOW, t.syncBas)`, without multiplying by TE.

### The McKenzie cycle

```cpp
const uint32_t mckCode24[4] = { 0x1541DAUL, 0x15B18EUL, 0x177246UL, 0x1FD23AUL };
const uint32_t mckCode32[2] = { 0x305B85D3UL, 0x48C7D593UL };

Trame trMckenzie[] = { ... };   // non-const: the codes change

void avancerMckenzie() {
  trMckenzie[0].code = mckCode24[mckPos];
  trMckenzie[1].code = mckCode32[mckPos & 1];
  mckPos = (mckPos + 1) & 3;
}
```

Unlike the other doorbell arrays, `trMckenzie` is not declared `const`: `avancerMckenzie()` writes the codes for the current position, then advances to the next one. The position is stored in RAM; after a power cycle, the sequence starts again at position 1.

### Transmission functions

The transmission functions are shared by all four doorbells:

- `niveau()`: applies a logic level for a given duration.
- `envoyerBit()`: encodes a bit according to the 1T/3T principle.
- `envoyerSalve()`: transmits the synchronization durations directly in microseconds, then the bits, and repeats the frame.
- `envoyerSonnette()`: transmits all bursts associated with a doorbell, then inserts a period of silence.

## Settings

| Constant or parameter | Value | Purpose |
| --- | --- | --- |
| `TEMPO` | 5 | Pause in seconds after transmission |
| `SILENCE` | 15 | Silence in milliseconds after each doorbell |
| `repet` | See table | Number of frames in a burst |

To add a fixed-code doorbell using the same bit-encoding principle and frames of up to 32 bits, simply declare its `Trame` array and add it to `sonnettes[]`. The number of doorbells is calculated automatically.

To keep only certain doorbells, comment out the unwanted entries in `sonnettes[]`.

A protocol using different bit encoding or frame organization may require changes to the transmission functions.

## Experimental observations and limitations

- **Receiver proximity:** during tests, some alerts were missed when chimes were placed side by side. Operation was satisfactory in separate rooms. The exact cause has not been established.
- **Number of repetitions:** reducing the frame count too far degrades reception reliability. The selected values for SilverCrest and TECKNET were validated during tests. For McKenzie, the program uses the values observed on the original button, with an estimate for the second burst.
- **Earlier McKenzie tests:** with position 1 repeated and reduced frame counts (6 + 4, then 12 + 6), results were inconsistent. These tests do not distinguish the effect of the frame count from the effect of repeating the same code.
- **Latency:** with the current parameters, TECKNET transmission begins about 3.7 s after motion detection, and Sentinel transmission about 5.5 s after detection. A complete sequence nominally lasts 7.64 s, excluding the 5 s pause.
- **Sentinel:** the parameters are derived from the RTL-SDR capture; 60 repetitions and TE = 322 µs are reproduction choices. Code stability across separate presses and successful chime operation with these parameters remain to be confirmed experimentally.

## Conclusion

This variant demonstrates how multiple wireless chimes can be controlled from a single PIR detector and a single 433.92 MHz OOK transmitter, despite differences in radio frame structure and the McKenzie code changing on each button press.

Separating the signal descriptors from the transmission functions makes it easier to integrate further compatible models without changing the operating principle of the original circuit.

---

Capture analysis and writing assistance: ChatGPT.
