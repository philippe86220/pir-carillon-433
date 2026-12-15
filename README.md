![Debian 13 Trixie](https://img.shields.io/badge/Debian-13%20Trixie-A81D33?logo=debian&logoColor=white)
![Arduino](https://img.shields.io/badge/Arduino-008184.svg?logo=arduino)
![Arduino IDE 1.8.19](https://img.shields.io/badge/IDE%20Arduino-1.8.19-00878F)
![328p](https://img.shields.io/badge/328p-FFFF00)
![MIT License](https://img.shields.io/badge/MIT%20License-FFFFFF)

[Version française](README_FR.md)

# Motion detector that rings a 433 MHz wireless doorbell

![Circuit assembly](images/montage.JPG)

> This circuit is one of my earliest projects. I am keeping it here to retain a record of the code and wiring.

## Project objective

This circuit **alerts you to movement by ringing one or more commercially available wireless doorbell chimes**.

A passive infrared (PIR) detector monitors a room or passageway. As soon as it detects movement, an ATmega328P wakes from sleep and transmits over radio, at 433.92 MHz, **exactly the same frames as the original doorbell push buttons**. Each chime rings as if its button had been pressed. Two doorbells of different brands are currently used (TECKNET and SilverCrest), and adding another requires only one line in the program. As long as movement continues, the alert is repeated approximately every 15 s.

The circuit runs on a LiPo battery. It spends most of its time in deep sleep and consumes almost nothing outside alerts.

```
 ┌──────────┐  movement   ┌─────────────┐  OOK frames ┌──────────────┐  433.92 MHz  ┌──────────────────────┐
 │ PIR      │ ───────────► │ ATmega328P  │ ──────────► │ Transmitter  │ ~~~~~~~~~~~► │ TECKNET chime        │
 │ (AS312)  │   (D2)       │ (sleep)     │   (D7)      │ 433 MHz      │      │       └──────────────────────┘
 └──────────┘              └─────────────┘             └──────────────┘      │       ┌──────────────────────┐
                                                                             └~~~~~► │ SilverCrest chime    │
                                                                                     └──────────────────────┘
```

### First doorbell: wireless TECKNET

The receiver is the chime of a commercially available wireless doorbell, the **TECKNET “Waterproof Outdoor Wireless Doorbell”** ([Amazon listing](https://www.amazon.fr/gp/product/B0CHVVL3SY)):

| Feature                 | Advertised value                                                       |
| ----------------------- | ---------------------------------------------------------------------- |
| Push-button transmitter | IP66 waterproof                                                        |
| Range                   | Up to 400 m (in open space)                                            |
| Receivers               | 2 supplied in the kit (**only one is used here**)                      |
| Melodies / volume       | 60 melodies, 5 volume levels                                           |
| Visual signal           | Ring of flashing RGB LEDs (useful for people with hearing impairments) |
| Receiver power supply   | 3 AA batteries (not included)                                          |

The chime has **not been modified in any way**. The entire task consists of:

1. **capturing and decoding** the radio frame transmitted by the original button (key **0x5EAD22**);
2. **reproducing it** using an ATmega328P and a small 433 MHz transmitter.

The chime already knows its button's code: no pairing is required.

### Inside the original button

![TECKNET push-button transmitter circuit](images/emetteur-tecknet.jpg)

The button circuit (marked **33TX V1.0**) is built around a **CMOSTEK CMT2150A** (U1). This component combines a 240 to 480 MHz OOK transmitter and a **1527-compatible encoder** (the EV1527 format) in a single chip, set here to 433.92 MHz using the 26 MHz crystal (Y1). The antenna is the golden spring visible on the left.

This explains the format of the frame decoded below: 24 bits, 1/3 – 3/1 TE encoding and 1 TE + 31 TE synchronization, exactly the 1527 format.

To use the circuit with another chime from the same family, simply capture its button's frame and replace the key and, if necessary, the TE value in the program. Alternatively, put that chime into pairing mode (see its manual) and trigger the circuit so that it learns the key.

### Second doorbell: SilverCrest (Lidl)

A second chime, from a different brand, rings along with the first. It is the **SilverCrest wireless doorbell** sold by Lidl (model **HG01041B**, IAN 271697, version 06/2016):

| Feature           | Advertised value                |
| ----------------- | ------------------------------- |
| Frequency         | 433 MHz                         |
| Range             | Up to 100 m (without obstacles) |
| Signal            | Audible, visual or both         |
| Melodies / volume | 36 ringtones, 5 volume levels   |
| Transmitter       | Splash-resistant (IPX4)         |

Its frame was captured and decoded in exactly the same way as the TECKNET frame (sections 2 to 4). It uses the **same 1527 format**, with a much shorter TE:

|                         | TECKNET                    | SilverCrest                |
| ----------------------- | -------------------------- | -------------------------- |
| Key                     | **0x5EAD22**               | **0x053C81**               |
| Bits                    | `010111101010110100100010` | `000001010011110010000001` |
| TE                      | 476 µs                     | **207 µs**                 |
| GT (31 TE)              | 14 756 µs                  | 6 417 µs                   |
| Frame duration (128 TE) | ≈ 61 ms                    | ≈ 26.5 ms                  |

**Pairing.** This receiver must learn its transmitter's code: press its synchronization button, then trigger the transmitter. Since the circuit sends the key of the original SilverCrest button, a receiver already paired with that button rings immediately. Alternatively, pair the receiver directly with the circuit by moving your hand in front of the PIR while the receiver is in synchronization mode.

> **Low-cost doorbells.** Wireless 433 MHz doorbells are regularly available on sale for less than €10. As long as they use a fixed code in the 1527 format, adding one requires only a `rtl_433` capture, decoding and **one line in the program** (see section 6.2).

## Contents

1. terminology: OOK, TE, GT, frame;
2. how to capture the frame using an RTL-SDR dongle and `rtl_433`;
3. how to decode it **manually** from the raw durations;
4. how **TE** and **GT** were determined, what they represent, and verification that the circuit faithfully reproduces the frame;
5. hardware and power supply (schematic, choice of diodes);
6. how the Arduino program reproduces this frame exactly (including an explanation of the ternary operator);
7. how the 328P sleep mechanism works, in principle and in code;
8. a summary of the method and how to add a doorbell.

---

## 1. Some terminology

| Term                                          | Meaning                                                                                                                                                                   |
| --------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| **433.92 MHz**                                | Frequency used by most inexpensive wireless doorbells, remote controls and sensors.                                                                                       |
| **OOK** (*On-Off Keying*)                     | The simplest modulation: the transmitter sends the carrier (**on**) or nothing (**off**). It is a modulation, not a standard: it says nothing about how bits are encoded. |
| **PWM** (pulse-width modulation)              | The way bits are encoded here: the **duration** of the pulse (and the gap that follows) indicates whether a 0 or a 1 is transmitted.                                      |
| **TE** (*temps élémentaire*, elementary time) | The basic duration. All other durations are multiples of it.                                                                                                              |
| **GT** (*guard time*)                         | The long gap separating two frames, allowing the receiver to identify where a frame begins.                                                                               |
| **Frame**                                     | One complete transmission of the key: a synchronization pulse + the GT gap, followed by the 24 bits. The transmitter repeats it many times.                               |

The doorbell uses encoding from the **EV1527** family (a widely used encoder chip and its clones HS1527, RT1527, etc.). This encoding is fixed: only the key and the exact TE value vary from one transmitter to another.

---

## 2. Capturing the frame

Equipment: a USB **RTL-SDR** dongle (software-defined radio receiver based on the RTL2832U) and `rtl_433`.

Installation on Debian 13:

```bash
sudo apt install rtl-433 rtl-sdr
```

Capture raw pulses to a file:

```bash
rtl_433 -w capture_bouton.ook
```

Press the doorbell button once or twice, then stop with `Ctrl+C`. During recording, `rtl_433` also displays what its decoders recognize in real time (see 3.5).

### Captures used in this document

The demonstrations are based on three recordings made with the same RTL-SDR dongle:

| Capture | Transmitter recorded                                                                                          | Used in                                                                                                          |
| ------- | ------------------------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------- |
| **A**   | **Original TECKNET button** (CMT2150A chip), two presses: `capture_bouton.ook`                                | Manual decoding (section 3), TE measurement (4.1), truncation of the final gap (4.2), frame structure (4.3)      |
| **B**   | **Arduino circuit** (FS1000A transmitter), sending the TECKNET key 0x5EAD22, 60 frames: `capture_montage.ook` | Actual GT measurement on the circuit (4.2), verification that the circuit faithfully reproduces the button (4.4) |
| **C**   | **Original SilverCrest button**: `capture_silvercrest.ook`                                                    | Key 0x053C81, TE ≈ 207 µs (second doorbell), actual GT measurement (4.2)                                         |

All three files are provided in the repository: anyone can repeat the measurements.

The approach follows a logical sequence: first analyze the **original button** (A), write the program that reproduces it, then **verify** the circuit (B) by comparing it with the button.

### `.ook` file format (capture A)

The file is divided into **blocks**. A block is everything `rtl_433` writes between a `;received` line and the following `;end` line: a sequence of pulses it considers related because no excessively long gap separates them. As soon as a gap exceeds its splitting threshold (see 4.2), it closes the block and starts a new one at the next pulse. The `;ook N pulses` line indicates how many pulses the block contains.

For one press of the TECKNET button, three kinds of blocks are found:

| Block            | Contents                                                                                 | Where                                                |
| ---------------- | ---------------------------------------------------------------------------------------- | ---------------------------------------------------- |
| `;ook 1 pulses`  | Synchronization pulse alone (1 TE), followed by GT                                       | At the beginning of each press                       |
| `;ook 25 pulses` | The 24 bits of a frame, then the synchronization pulse of the next frame, followed by GT | Throughout the rest of the press: the “normal” block |
| `;ook 24 pulses` | The 24 bits of the last frame, with no synchronization afterwards                        | At the end of each press                             |

A block therefore does not correspond exactly to a frame: `rtl_433` splits at every long gap, that is, immediately **after** each synchronization. The synchronization announcing the next frame thus ends up at the end of the preceding block.

Here is the beginning of the second block of capture A, the first normal block:

```
;received 2026-12-14 09:58:13.657314+0100
;ook 25 pulses
;freq1 433915904
;centerfreq 433920000 Hz
;samplerate 250000 Hz
...
508 1408
1448 464
488 1408
1448 456
...
484 14524
;end
```

- Lines beginning with `;` contain information: 25 pulses, actual frequency of 433.916 MHz (the transmitter is offset by approximately -4 kHz, which is normal and has no consequences), etc.
- Each data line contains **two numbers in microseconds**: **pulse duration** (carrier present), followed by the **duration of the gap** that follows it.

Capture A contains two button presses (at 09:58:13 and 09:58:17), giving 74 blocks in total. The blocks appear to arrive in batches at intervals of approximately 0.52 s. This is not the signal: it is simply the size of the `rtl_433` read buffers (131 072 samples at 250 kHz ≈ 0.52 s).

---

## 3. Decoding the frame manually (capture A)

### 3.1 Sorting the durations

Looking at the 25 lines of a block, we notice that there are only **two groups of durations** (plus a very long gap at the end):

- **short** durations, around 450 to 510 µs;
- **long** durations, around 1400 to 1460 µs, approximately **3 times longer**.

And each line always contains **one short and one long duration**:

| Line       | Pulse | Gap   | Pattern      |
| ---------- | ----- | ----- | ------------ |
| `508 1408` | short | long  | short + long |
| `1448 464` | long  | short | long + short |

### 3.2 The decoding rule

> **Short pulse + long gap → bit 0**
> **Long pulse + short gap → bit 1**

Each bit therefore always lasts **4 TE** in total (1 + 3 or 3 + 1). Only the position of the transition changes:

```
Bit 0 :   ┌──┐
          │  │
        ──┘  └──────────    1 TE high + 3 TE low
          ←1→←────3────→

Bit 1 :   ┌────────┐
          │        │
        ──┘        └────    3 TE high + 1 TE low
          ←───3───→←1→
```

### 3.3 Applying the rule to a block

Second block of capture A (first complete block):

| #   | Pulse (µs) | Gap (µs)  | Pattern                                                                       | Bit   |
| --- | ---------- | --------- | ----------------------------------------------------------------------------- | ----- |
| 1   | 508        | 1408      | short + long                                                                  | **0** |
| 2   | 1448       | 464       | long + short                                                                  | **1** |
| 3   | 488        | 1408      | short + long                                                                  | **0** |
| 4   | 1448       | 456       | long + short                                                                  | **1** |
| 5   | 1448       | 460       | long + short                                                                  | **1** |
| 6   | 1444       | 468       | long + short                                                                  | **1** |
| 7   | 1444       | 452       | long + short                                                                  | **1** |
| 8   | 500        | 1404      | short + long                                                                  | **0** |
| 9   | 1444       | 468       | long + short                                                                  | **1** |
| 10  | 488        | 1408      | short + long                                                                  | **0** |
| 11  | 1452       | 452       | long + short                                                                  | **1** |
| 12  | 500        | 1408      | short + long                                                                  | **0** |
| 13  | 1444       | 464       | long + short                                                                  | **1** |
| 14  | 1440       | 468       | long + short                                                                  | **1** |
| 15  | 484        | 1412      | short + long                                                                  | **0** |
| 16  | 1452       | 456       | long + short                                                                  | **1** |
| 17  | 496        | 1404      | short + long                                                                  | **0** |
| 18  | 500        | 1412      | short + long                                                                  | **0** |
| 19  | 1440       | 460       | long + short                                                                  | **1** |
| 20  | 496        | 1416      | short + long                                                                  | **0** |
| 21  | 484        | 1408      | short + long                                                                  | **0** |
| 22  | 504        | 1404      | short + long                                                                  | **0** |
| 23  | 1448       | 456       | long + short                                                                  | **1** |
| 24  | 500        | 1416      | short + long                                                                  | **0** |
| 25  | 484        | **14524** | synchronization pulse + **GT** (recorded gap truncated by `rtl_433`, see 4.2) | —     |

### 3.4 From bits to the key

Group the 24 bits into groups of 4 (one hexadecimal digit):

```
0101 1110 1010 1101 0010 0010
  5    E    A    D    2    2      →  key = 0x5EAD22
```

All 70 complete blocks of capture A yield exactly the same bit sequence.

### 3.5 Verification using the rtl_433 decoder

While recording capture A, `rtl_433` also displays the result of its *Generic-Remote* decoder (EV1527 family) for each frame:

```
model     : Generic-Remote     House Code: 24237
Command   : 34                 Tri-State : ZZ1XXX1Z0X0X
```

- House Code 24237 in decimal = **0x5EAD** (the first 16 bits);
- Command 34 in decimal = **0x22** (the last 8 bits).

This gives us **0x5EAD22**, as expected.

> **Be careful with `rtl_433 -A`:** the analyzer displays `codes : {25}a152dd8`. This is not a different key: the analyzer uses the opposite convention (short pulse = 1) and counts the 25th pulse of the block (the synchronization pulse of the next frame) as a 25th bit. Inverting the bits of `a152dd` gives `5ead22`.

---

## 4. How TE and GT were determined

### 4.1 TE, the elementary time (capture A)

TE is measured using the durations recorded by `rtl_433`. Here are the averages over the 70 complete frames of capture A (1680 bits):

| Measured duration            | Average     | Range       |
| ---------------------------- | ----------- | ----------- |
| Short pulse                  | 496 µs      | 484 – 512   |
| Short gap                    | 457 µs      | 448 – 468   |
| Long pulse                   | 1447 µs     | 1436 – 1456 |
| Long gap                     | 1410 µs     | 1400 – 1420 |
| **Bit period** (pulse + gap) | **1905 µs** | 1892 – 1928 |

Notice that the **pulses appear slightly longer** and the **gaps slightly shorter** than they actually are. This is normal: the receiver decides that the carrier is present when the signal exceeds a threshold, and depending on the signal level, this threshold slightly lengthens or shortens each pulse. What is added to the pulse is subtracted from the gap, so **the sum remains accurate**.

Two reliable ways to calculate TE:

- **From the period:** a bit lasts 4 TE, so TE = 1905 / 4 = **476 µs**;
- **From the average of the short pulse and short gap**, which compensates for the threshold effect: (496 + 457) / 2 = **476 µs**.

Both methods give **TE = 476 µs**, the value used in the program.

> **TE is not universal.** It depends on the encoder chip and its settings: oscillator resistor on an EV1527, internal configuration on a CMT2150A. It varies from one model to another (generally around 200 to 500 µs: 476 µs for TECKNET, 207 µs for SilverCrest), and slightly from one unit to another. It must be measured for each transmitter.

### 4.2 GT, the guard time (captures A, B and C)

GT is the long gap separating two frames. Its value is demonstrated in two stages: capture A shows why it **cannot**, in general, be read from the final gap of an `.ook` block, and captures B and C allow it to be **actually measured**, on the circuit and on the SilverCrest.

#### The pitfall of capture A (TECKNET)

At the end of each block in capture A, there is a short pulse followed by a very long gap, for example `484 14524`. One might be tempted to derive GT from this: 14 524 / 476 ≈ 30.5 TE. **That would be a mistake: this final gap is not an actual measurement.**

**What `rtl_433` does:** to divide the signal into acquisition blocks, it considers a block complete when the gap exceeds **10 times the longest pulse in the current block**, with a minimum of 10 ms (10 004 µs in the files).

> **Source:** this rule was first inferred from the captures, then verified in the `rtl_433` source code ([`include/pulse_data.h`](https://github.com/merbanan/rtl_433/blob/master/include/pulse_data.h) and [`src/pulse_detect.c`](https://github.com/merbanan/rtl_433/blob/master/src/pulse_detect.c)). The constants defining it are:
> 
> ```c
> #define PD_MAX_PULSES     1200 // maximum number of pulses per block
> #define PD_MIN_GAP_MS     10   // minimum gap (ms) to close a block
> #define PD_MAX_GAP_MS     100  // beyond 100 ms, the block is always closed
> #define PD_MAX_GAP_RATIO  10   // ratio of gap to longest pulse
> ```
> 
> A block is closed when the gap exceeds **both** 10 × the longest pulse **and** 10 ms, or in all cases beyond 100 ms. `PD_MAX_PULSES` also explains the 1200-pulse blocks in captures B and C: when `rtl_433` does not split between frames, it forces the end of the block after 1200 pulses. It then closes the block and records this threshold as the final gap, rather than the actual gap duration (it has not measured it to the end). This can be verified in capture A:

| Block (capture A) | Longest pulse | × 10      | Recorded final gap |
| ----------------- | ------------- | --------- | ------------------ |
| 2                 | 1452 µs       | 14 520 µs | 14 524 µs          |
| 4                 | 1456 µs       | 14 560 µs | 14 564 µs          |
| 65                | 1448 µs       | 14 480 µs | 14 484 µs          |

Across all 70 complete blocks, the final gap is **always** 10 × the longest pulse + 4 µs: in fact, it takes only three values, 14 484, 14 524 and 14 564 µs (in 4, 46 and 20 blocks), depending on whether the longest pulse is 1448, 1452 or 1456 µs. If this were an actual measurement, the gap would vary independently of the pulses. This number merely tells us that the actual gap is **at least** this long, without giving its value.

The chosen value, **31 TE**, comes from the 1527 format itself, which the TECKNET button uses (its encoder, the CMT2150A, is 1527-compatible). In this format, synchronization separating two frames is **1 TE high + 31 TE low**. The program therefore reproduces this format:

```cpp
delayMicroseconds(31 * s.te);   // GT: 31 × 476 = 14 756 µs for TECKNET
```

The TECKNET chime rings reliably with this value.

#### An actual measurement in capture B (TECKNET circuit)

In capture B, recorded from the circuit, the result is different: `rtl_433` **does not split** between frames. It groups them into large blocks (`;ook 1200 pulses`, its maximum block size), and this time the gap following each synchronization pulse is **actually measured**:

```
504 14532     ← synchronization pulse (1 TE) + gap (GT)
508 1384      ← first bit of the next frame
```

Across the 60 synchronization gaps of the first alert, the average is **14 453 µs** (from 14 400 to 14 564 µs), or approximately **30.7 TE** for the TE of 471 µs measured on this circuit. This corresponds to the programmed 31 TE (14 756 µs), allowing for the threshold effect, which slightly shortens the gaps, and the 328P internal clock, which is approximately 1% too fast.

Why does `rtl_433` not split here? The actual gap (approximately 14 450 µs) is just **below** the splitting threshold (10 × 1444 to 1464 µs, or 14 440 to 14 640 µs depending on the block), whereas the button's gap is just above it. The threshold and the gap are so close that small measurement differences are enough to switch `rtl_433` from one behavior to another: another reason never to read GT from the final gap of a block.

#### The actual measurement in capture C (SilverCrest)

In capture C (original SilverCrest button), TE is so short that the gap between two frames (31 × 208 ≈ 6 450 µs) remains **below** the `rtl_433` splitting threshold. It is below 10 × the longest pulse (10 × 648 ≈ 6 480 µs), but above all **below the 10 ms minimum**. Even with shorter pulses, which would lower the tenfold threshold, `rtl_433` could therefore **never** split between the frames of this doorbell: a GT of approximately 6.4 ms cannot exceed 10 ms. This is what makes this capture particularly interesting. `rtl_433` therefore no longer separates the frames: it groups 48 of them per block (`;ook 1200 pulses`), and this time the gap between frames is **actually measured**:

```
228 6436      ← synchronization pulse (1 TE) + gap (GT)
236 604       ← first bit of the next frame
```

6 436 µs for a TE of 208 µs, or **31 TE**: this is experimental proof of the GT value.

> **To measure the actual gap of a doorbell with a long TE**, such as TECKNET, examine the raw signal instead of the `.ook` file: record using `rtl_433 -w capture.cu8`, then open the file in software such as **URH** (Universal Radio Hacker) or the rtl_433 online viewer (triq.org/pdv).

#### Recap: why `rtl_433` splits or does not split

`rtl_433` reads pulses as they arrive and retains the longest one received since the beginning of the block. After each pulse, it measures the following gap and **closes the block** in three cases:

1. the gap exceeds **both** 10 × the longest pulse in the block **and** 10 ms;
2. the gap exceeds **100 ms**, regardless of other conditions;
3. the block reaches **1200 pulses**: splitting is forced.

![rtl_433 end-of-block rule](images/diagramme_decoupage.png)

*End-of-block rule applied to each gap (cases 1 and 2). Case 3 depends not on the gap but on the number of pulses: it applies independently in addition to the others.*

| Capture             | Synchronization gap                 | Longest pulse × 10    | Split between frames?                                               | Blocks obtained                |
| ------------------- | ----------------------------------- | --------------------- | ------------------------------------------------------------------- | ------------------------------ |
| A (TECKNET button)  | At least 14 500 µs (not measurable) | 14 480 to 14 560 µs   | **Yes** (case 1)                                                    | `;ook 1`, `25` and `24 pulses` |
| B (TECKNET circuit) | ≈ 14 450 µs                         | ≈ 14 440 to 14 640 µs | **No**: the gap remains below the threshold                         | `;ook 1200 pulses` (case 3)    |
| C (SilverCrest)     | ≈ 6 436 µs                          | ≈ 6 480 µs            | **No**: below 10 × the pulse, and above all below the 10 ms minimum | `;ook 1200 pulses` (case 3)    |

In all cases, the end of a transmission closes the last block. After the last frame, the gap lasts several seconds (end of the button press or `TEMPO` delay), but `rtl_433` does not wait for the 100 ms of case 2: the block is closed **as soon as case 1 is satisfied**, that is, as soon as the gap exceeds both 10 × the longest pulse and 10 ms. The recorded value is then this threshold: `504 14564` at the end of the first alert in capture B (10 × 1456 + 4), `644 10004` at the end of capture C (10 ms minimum, since 10 × 648 = 6 480 µs is lower). Case 2 only comes into play if the longest pulse exceeds 10 ms, which does not happen with these doorbells. Hence the shorter blocks at the end of a transmission, such as `;ook 299 pulses` (capture B) or `;ook 600 pulses` (capture C).

**Remember:** when `rtl_433` splits between frames (capture A), the final gap of each block is merely a splitting threshold, not a measurement. When it does not split (captures B and C), the synchronization gap is actually measured inside the blocks.

#### Role of GT in the frame

It is a gap much longer than anything found within the bits (3 TE at most). When the receiver sees it, it knows that a frame has just ended and the next one is about to begin. Without this marker, it would not know where the first bit is located.

### 4.3 Complete frame structure (format common to both doorbells)

The structure is the same for all doorbells using the 1527 format. Only the TE value changes:

```
│◄── sync ──►│◄──────────────────── 24 bits × 4 TE = 96 TE ────────────────────►│
 1 TE + GT (31 TE)  bit 1    bit 2    bit 3          ...             bit 24
 pulse + gap          0        1        0                              0
```

**Synchronization precedes each frame.** Capture A clearly shows this: each press starts with a block containing **a single pulse** (`512 10004`), which is the synchronization pulse followed by its long gap, and ends with a block containing only **24 pulses**, because the last frame is not followed by any synchronization. These 24 pulses are the 24 bits of the key: when decoded, they give 0x5EAD22. The 24th bit is a 0 (short pulse, `496`): its gap, normally 3 TE, extends until the end of the transmission, and `rtl_433` records its truncated threshold (`496 14524`) instead of approximately 1 400 µs. This first block therefore contains **1 TE + GT**: the 512 µs pulse is TE (lengthened by the threshold effect), and the 10 004 µs gap is GT, also **truncated**. With a single 512 µs pulse, the tenfold rule would give 5 120 µs: the `rtl_433` 10 ms minimum applies instead, hence 10 004 µs. The actual gap is much longer: as between all the button's frames, it exceeds the splitting threshold of the subsequent blocks (at least approximately 14 500 µs, see 4.2). The same value is found at the end of capture C (`644 10004`), for the same reason.

The program reproduces exactly this order: synchronization (1 TE high + 31 TE low), then the 24 bits, for each frame (see 6.4). Thus even the first frame is preceded by its synchronization marker.

A frame lasts 1 TE + 31 TE + 96 TE = **128 TE**:

| Doorbell    | TE     | Frame duration | 60 repetitions |
| ----------- | ------ | -------------- | -------------- |
| TECKNET     | 476 µs | ≈ 61 ms        | ≈ 3.6 s        |
| SilverCrest | 207 µs | ≈ 26.5 ms      | ≈ 1.6 s        |

**Why repeat the frame?** A chime receiver needs a few frames to adjust its gain and lock onto the signal. It often requires two identical frames before ringing. The TECKNET button itself sends **36 frames per press** (approximately 2.1 s): this is what the two presses in capture A show. During testing, the chime only rang reliably from about twenty repetitions onwards. The program sends 60, providing a good margin.

### 4.4 Does the circuit faithfully reproduce the button? (captures A and B)

Capture B was recorded from the circuit, programmed to send only the TECKNET key (TE = 476 µs), with synchronization before the bits as in the final program. It can be compared with the original button capture (A):

|                       | Original button (capture A)                       | Circuit (capture B)            |
| --------------------- | ------------------------------------------------- | ------------------------------ |
| Decoded key           | 0x5EAD22                                          | **0x5EAD22**                   |
| Bit 0 (pulse, gap)    | `496 1410` (average)                              | `509 1376` (average)           |
| Bit 1 (pulse, gap)    | `1447 457` (average)                              | `1444 443` (average)           |
| Bit period            | 1905 µs (TE = 476 µs)                             | 1886 µs (TE = 471 µs)          |
| Start of transmission | Single-pulse block (synchronization)              | **Same**                       |
| End of transmission   | Last frame of 24 pulses (without synchronization) | **Same**                       |
| Synchronization gap   | Not measurable (truncated by `rtl_433`)           | 14 453 µs on average (see 4.2) |
| Frames sent           | 36 per press                                      | 60 per alert                   |

The key is identical, and the bit period differs by only approximately 1%. This small difference comes from the 328P internal clock, which is not as accurate as a crystal, and the execution time of `digitalWrite()`. It remains well within the chime's tolerance. The structure is also identical: each transmission starts with an isolated synchronization pulse and ends with a frame of 24 pulses, exactly as with the button. The program therefore reproduces the button even down to the order of its pulses.

For SilverCrest, verification was performed directly on the receiver: it rings with the frame transmitted by the circuit.

---

## 5. Hardware

### 5.1 Schematic

![Motion detector schematic](schema/schema.png)

### 5.2 Bill of materials

| Reference  | Component                                           | Role / connection                                                    |
| ---------- | --------------------------------------------------- | -------------------------------------------------------------------- |
| U1         | ATmega328P-PU                                       | **Internal 8 MHz** clock (XTAL1/XTAL2 not connected)                 |
| R1         | 10 kΩ resistor                                      | RESET (pin 1) pull-up to VCC                                         |
| C1, C2     | 100 nF capacitors                                   | Decoupling of VCC (pin 7) and AVCC (pin 20)                          |
| U2         | Wemos D1 mini PIR shield (AS312 sensor)             | Shield D3 output → **PD2 / INT0 / PCINT18** (328P pin 4, Arduino D2) |
| D1, D2     | 1N4007 diodes in series                             | Reduce PIR supply voltage (see 5.3)                                  |
| RF_433_MHZ | 433.92 MHz OOK transmitter (FS1000A type, kwmobile) | DATA → **PD7** (328P pin 13, Arduino D7); VCC; GND                   |
| —          | TECKNET and SilverCrest chimes                      | Unmodified commercial receivers (see “Project objective”)            |
| —          | 1S LiPo battery + charger module                    | Charger BAT output → switch → VCC                                    |
| —          | Slide switch                                        | Disconnects the main power supply                                    |

> In the IDE, select a board definition configured for **internal 8 MHz** (for example MiniCore). Otherwise, `delayMicroseconds()` calculates incorrectly and all durations are wrong.

### 5.3 Power supply

The entire circuit runs directly from a LiPo battery, without a regulator. Its voltage varies from **4.2 V** (fully charged) to approximately **3.3 V** (needs recharging).

| Component           | Operating range                                             | Power supply            |
| ------------------- | ----------------------------------------------------------- | ----------------------- |
| ATmega328P at 8 MHz | 2.7 to 5.5 V                                                | Directly from VCC       |
| 433 MHz transmitter | 3.5 to 12 V (the higher the voltage, the greater the range) | Directly from VCC       |
| AS312 PIR sensor    | 2.7 to 3.3 V recommended, **3.6 V absolute maximum**        | **VCC through D1 + D2** |

**Why two diodes?** With the battery fully charged, the PIR would receive 4.2 V, well above its 3.6 V maximum. Each series diode reduces the voltage. Since the PIR consumes only approximately 15 µA, the voltage drop across a 1N4007 is only about **0.4 V** (not 0.7 V, which applies at around 10 mA). A single diode would therefore still leave 3.75 V: two are required.

Actual measurements on the circuit, with the battery at 4.16 V:

| Point                      | Voltage                |
| -------------------------- | ---------------------- |
| Battery / VCC / 328P pin 7 | 4.16 V                 |
| 433 MHz transmitter        | 4.16 V                 |
| PIR with one diode         | 3.74 V ❌ (above 3.6 V) |
| PIR after D1 + D2          | **3.35 V** ✔           |

Resulting operating range:

| Battery | PIR (≈ battery − 0.8 V)                                             |
| ------- | ------------------------------------------------------------------- |
| 4.2 V   | ≈ 3.35 V ✔                                                          |
| 3.7 V   | ≈ 2.9 V ✔                                                           |
| 3.5 V   | ≈ 2.7 V (lower limit of the PIR and transmitter: recharge required) |

**For a future board revision**, an LDO regulator with very low quiescent current, such as the **MCP1700-3302** (approximately 1.6 µA) or the **HT7333**, would be a worthwhile replacement for the two diodes. It provides a stable 3.3 V as long as the battery is above 3.3 V, and the PIR remains within its operating range throughout discharge.

> **Note on board v1.0:** on the original PCB, the PIR's 3V3 pin was connected directly to VCC by two traces, one on each side. Both traces were cut, the diodes were added using flying leads, and a wire restores the connection between the switch and the 328P VCC, which previously passed through that pad.

---

## 6. The program

### 6.1 Complete code

```cpp
#include <avr/sleep.h>

#define TEMPO 10                 // seconds

#define PIR_PIN 2                // PD2 = PCINT18
#define OOK_PIN 7

struct Sonnette {
  const char* code;      // 24 bits as text
  uint16_t    te;        // elementary time in µs
  uint8_t     repet;     // number of frames
};

const Sonnette sonnettes[] = {
  { "010111101010110100100010", 476, 60 },   // TECKNET 0x5EAD22
  { "000001010011110010000001", 207, 60 },   // SilverCrest 0x053C81
};

const uint8_t NB_SONNETTES = sizeof(sonnettes) / sizeof(sonnettes[0]);

ISR(PCINT2_vect) {}              // wake-up only

void sendOOKBit(char bit, uint16_t te) {
  digitalWrite(OOK_PIN, HIGH);
  delayMicroseconds(bit == '1' ? 3 * te : te);
  digitalWrite(OOK_PIN, LOW);
  delayMicroseconds(bit == '1' ? te : 3 * te);
}

void envoyerTrame(const Sonnette& s) {
  for (uint8_t r = 0; r < s.repet; r++) {
    digitalWrite(OOK_PIN, HIGH);
    delayMicroseconds(s.te);       // synchronization pulse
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
  PCMSK2 = bit(PCINT18);                  // monitor D2 only
  PCIFR  = bit(PCIF2);                    // clear any pending flag
  PCICR |= bit(PCIE2);

  if (digitalRead(PIR_PIN) == HIGH) {     // movement detected in the meantime:
    PCICR &= ~bit(PCIE2);                 // do not sleep; loop() will ring
    interrupts();
    return;                               // exit the function immediately
  }

  sleep_enable();
  // sleep_bod_disable();                 // optional: MUST remain right here
  interrupts();
  sleep_cpu();                            // sleep until a change on D2

  sleep_disable();
  PCICR &= ~bit(PCIE2);
}

void setup() {
  pinMode(OOK_PIN, OUTPUT);
  digitalWrite(OOK_PIN, LOW);
  pinMode(PIR_PIN, INPUT);
}

void loop() {
  if (digitalRead(PIR_PIN) == HIGH) {     // movement: send alert
    for (uint8_t n = 0; n < NB_SONNETTES; n++) envoyerTrame(sonnettes[n]);
    delay(TEMPO * 1000UL);
  } else {
    entrerEnSommeil();                    // no movement: sleep
  }
}
```

### 6.2 Describing the doorbells

Each doorbell is described by three pieces of information: its key, its TE and the number of frames to send. Rather than multiplying variables, we group them into a **structure**:

```cpp
struct Sonnette {
  const char* code;      // 24 bits as text
  uint16_t    te;        // elementary time in µs
  uint8_t     repet;     // number of frames
};
```

`struct` creates a new type, `Sonnette`, containing these three fields. Each can then be accessed using a dot: `s.code`, `s.te`, `s.repet`.

The doorbells are stored in an **array** of structures:

```cpp
const Sonnette sonnettes[] = {
  { "010111101010110100100010", 476, 60 },   // TECKNET 0x5EAD22
  { "000001010011110010000001", 207, 60 },   // SilverCrest 0x053C81
};
```

- Each line enclosed in braces initializes the three fields in the order of the structure.
- The **key** is written as **text**: 24 characters `'0'` or `'1'`. The first character is the most significant bit, that is, the first bit transmitted. This allows the bit sequence found during manual decoding to be copied directly. The compiler automatically adds the null character `'\0'` that terminates every C string.
- `const` indicates that these data never change.

```cpp
const uint8_t NB_SONNETTES = sizeof(sonnettes) / sizeof(sonnettes[0]);
```

`sizeof` gives a size in bytes: the size of the entire array divided by the size of one element gives the **number of doorbells**. This number is calculated at compile time: it never needs to be updated manually.

**Adding a doorbell** therefore requires only **one line** in the array:

```cpp
  { "xxxxxxxxxxxxxxxxxxxxxxxx", TE_mesuré, 60 },   // brand, hexadecimal key
```

GT is no longer a constant: it is calculated for each doorbell from its own TE (`31 * s.te`).

### 6.3 The ternary operator `? :`

This is the only slightly unusual notation in the program. Its general form is:

```
condition ? value_if_true : value_if_false
```

It is an **“if… then… else” that produces a value**. It can therefore be placed directly wherever a value is expected, here as an argument to `delayMicroseconds()`.

```cpp
delayMicroseconds(bit == '1' ? 3 * te : te);
```

This reads: “wait **3 TE if the bit is '1'**, **otherwise** wait **1 TE**”. Here, `te` is the TE of the doorbell currently being transmitted to, passed as a parameter to the function.

This is exactly equivalent to:

```cpp
if (bit == '1') {
  delayMicroseconds(3 * te);
} else {
  delayMicroseconds(te);
}
```

The complete function, written without the ternary operator, would be:

```cpp
void sendOOKBit(char bit, uint16_t te) {
  if (bit == '1') {
    digitalWrite(OOK_PIN, HIGH);  delayMicroseconds(3 * te);   // long
    digitalWrite(OOK_PIN, LOW);   delayMicroseconds(te);       // short
  } else {
    digitalWrite(OOK_PIN, HIGH);  delayMicroseconds(te);       // short
    digitalWrite(OOK_PIN, LOW);   delayMicroseconds(3 * te);   // long
  }
}
```

The ternary version highlights what is **common** to both bits (always HIGH, delay, LOW, delay) and what **changes** (only the two durations, reversed). It reads like the decoding rule:

|              | First delay (carrier ON) | Second delay (carrier OFF) |
| ------------ | ------------------------ | -------------------------- |
| `bit == '1'` | `3 * te` → **long**      | `te` → **short**           |
| `bit == '0'` | `te` → **short**         | `3 * te` → **long**        |

Notes:

- `bit == '1'` compares against the **character** `'1'` (ASCII code 49), not the number 1, because the key is stored as text.
- The two values of the operator must have compatible types (here, two integers).

### 6.4 How `envoyerTrame()` reproduces the frames

```cpp
void envoyerTrame(const Sonnette& s) {
  for (uint8_t r = 0; r < s.repet; r++) {                             // repetitions
    digitalWrite(OOK_PIN, HIGH); delayMicroseconds(s.te);             // synchronization (1 TE)
    digitalWrite(OOK_PIN, LOW);  delayMicroseconds(31 * s.te);        // GT gap (31 TE)
    for (uint8_t i = 0; i < 24; i++) sendOOKBit(s.code[i], s.te);     // 24 bits
  }
}
```

**Like the original button, the program sends synchronization before the bits** (see 4.3). Every frame, including the first, is therefore preceded by the marker that allows the receiver to locate the first bit. The last frame ends with its 24th bit: the following gap is provided by the transition to the next doorbell or by the `TEMPO` delay.

`const Sonnette& s` means that the function receives a **reference** (`&`) to the doorbell, rather than a copy: it reads the array element directly without duplicating it in memory. `const` guarantees that it cannot modify it.

In `loop()`, a loop sends the frames for each doorbell in succession:

```cpp
for (uint8_t n = 0; n < NB_SONNETTES; n++) envoyerTrame(sonnettes[n]);
```

**Only one GT delay per frame.** An earlier version called `delayMicroseconds(GT)` **before and after** each frame. Frames were therefore separated by 2 × GT ≈ 62 TE instead of 31. This could work, but the program now faithfully reproduces the original button.

**Limit of `delayMicroseconds()`:** it is only accurate up to approximately 16 383 µs. With `31 * s.te`, this imposes **TE ≤ 528 µs**: 31 × 476 = 14 756 µs and 31 × 207 = 6 417 µs remain below this limit. For a doorbell with a longer TE, simply split the delay:

```cpp
for (uint8_t k = 0; k < 31; k++) delayMicroseconds(s.te);   // GT = 31 × TE
```

**Alert duration:** 60 TECKNET frames (≈ 3.6 s) followed by 60 SilverCrest frames (≈ 1.6 s), giving approximately **5.2 s**. The second chime therefore rings approximately 3.6 s after the first. To reduce this offset, decrease `repet` (around twenty frames are generally sufficient) or change the order of the lines in the array. With a short TE such as 207 µs, the execution time of `digitalWrite()` (a few µs at 8 MHz) accounts for approximately 2%, which remains well within the receivers' tolerance.

---

## 7. Sleep mode

### 7.1 The principle

The circuit runs on a battery and spends most of its time waiting for movement. An active 328P at 8 MHz consumes a few mA. In **power-down mode**, its consumption drops to **less than one µA**, plus approximately 20 µA if the brown-out detector (BOD) remains active.

In power-down:

- the main oscillator is **stopped**: no more instructions are executed, `millis()` and the timers are frozen;
- RAM and pin states are **retained**: pin D7 remains LOW, so the transmitter remains off;
- only a few sources can wake the chip, because they operate **without a clock**:
  - a **low level** (`LOW`) on INT0/INT1,
  - a **change of state** on a pin monitored by a PCINT (*Pin Change Interrupt*),
  - the watchdog, the I²C bus (address match), RESET.

**Why not `attachInterrupt(..., RISING)`?** Edge detection (`RISING`, `FALLING`, `CHANGE`) on INT0/INT1 requires the I/O clock, which is stopped in power-down. A rising-edge interrupt therefore **does not wake** the 328P. Only the `LOW` level remains, but the PIR goes **high** when it detects movement. The solution is the **PCINT interrupt**: it responds to any change of state, rising or falling, even without a clock.

Complete sequence:

```
                 ┌────────────────────────┐
         ┌──────►│  PIR (D2) = HIGH ?     │◄─────────────────┐
         │       └───────┬───────────┬────┘                  │
         │           no  │           │ yes (movement)       │
         │               ▼           ▼                       │
         │   ┌──────────────┐   frames for each              │
         │   │    SLEEP     │   doorbell (~5.2 s)            │
         │   │ (power-down) │        │                       │
         │   └──────┬───────┘   TEMPO delay (10 s)           │
         │          │                │                       │
         │          │ change         └───────────────────────┘
         │          │ on D2
         └──────────┘
```

As long as the PIR detects movement, the chimes ring approximately every 15.2 s (5.2 s of transmission + 10 s of TEMPO). As soon as the PIR returns to its idle state (no movement for approximately 2.3 s), the 328P goes to sleep.

### 7.2 The code, line by line

```cpp
#include <avr/sleep.h>
```

This line is **essential**. The sleep functions are not part of the Arduino language: they come from **avr-libc**, the standard C library for AVR microcontrollers, installed with the Arduino IDE. The `avr/sleep.h` file defines:

| Element                                                                                                 | Role                                                                                                                                                                     |
| ------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `set_sleep_mode(mode)`                                                                                  | Selects the sleep mode (bits `SM2..SM0` of the `SMCR` register)                                                                                                          |
| `SLEEP_MODE_IDLE`, `SLEEP_MODE_ADC`, `SLEEP_MODE_PWR_SAVE`, `SLEEP_MODE_STANDBY`, `SLEEP_MODE_PWR_DOWN` | The different modes, from lightest to deepest                                                                                                                            |
| `sleep_enable()` / `sleep_disable()`                                                                    | Enables or disables sleep (`SE` bit of `SMCR`)                                                                                                                           |
| `sleep_cpu()`                                                                                           | Executes the `sleep` assembly instruction: this is where the processor stops                                                                                             |
| `sleep_bod_disable()`                                                                                   | Disables the BOD during sleep, using the timed sequence required by the hardware                                                                                         |
| `sleep_mode()`                                                                                          | Shortcut for `sleep_enable()` + `sleep_cpu()` + `sleep_disable()` (not used here because it does not allow `interrupts()` to be placed immediately before `sleep_cpu()`) |

Without this `#include`, the compiler stops with errors such as `'set_sleep_mode' was not declared in this scope`.

The other elements used do not require an `#include`, because `Arduino.h` (automatically included in every sketch) already loads them:

- the register and bit names (`ADCSRA`, `ADEN`, `PCMSK2`, `PCINT18`, `PCIFR`, `PCICR`…) come from `avr/io.h`;
- the `ISR()` macro and interrupt vectors (`PCINT2_vect`) come from `avr/interrupt.h`;
- `bit()`, `noInterrupts()` and `interrupts()` are Arduino macros.

```cpp
ISR(PCINT2_vect) {}
```

The interrupt service routine for the PCINT2 group (pins PD0 to PD7) is **empty**. It has nothing to do: the mere occurrence of an interrupt wakes the processor. It must still be declared: without it, the processor would jump to a default routine that restarts the program.

```cpp
digitalWrite(OOK_PIN, LOW);
```

Safety: the transmitter is off during sleep.

```cpp
ADCSRA &= ~(1 << ADEN);
```

The analog-to-digital converter is disabled, as it would consume power unnecessarily (approximately 100 µA). `ADEN` is the “ADC Enable” bit of the `ADCSRA` register. `&= ~(1 << ADEN)` clears this bit alone without affecting the others. The ADC is not used in this program, so it is never enabled again.

```cpp
set_sleep_mode(SLEEP_MODE_PWR_DOWN);
```

The deepest sleep mode is selected.

```cpp
noInterrupts();
```

Interrupts are **disabled** during preparation. Without this precaution, if the PIR changed state between configuration and entering sleep, the interrupt would be handled too early and the 328P would then go to sleep… with nothing left to wake it (a *race condition*).

```cpp
PCMSK2 = bit(PCINT18);     // monitor D2 only
PCIFR  = bit(PCIF2);       // clear any pending flag
PCICR |= bit(PCIE2);       // enable the PCINT2 group
```

Configuration of the pin change interrupt, using three registers:

| Register | Role                                   | Here                                                                                              |
| -------- | -------------------------------------- | ------------------------------------------------------------------------------------------------- |
| `PCMSK2` | **Mask**: which port D pins to monitor | Only PCINT18 = PD2 = D2                                                                           |
| `PCIFR`  | **Flags**: “a change has occurred”     | Clear the group 2 flag (write a 1 to clear it), so that an old change does not wake the processor |
| `PCICR`  | **Enable** PCINT0/1/2 groups           | Enable group 2 (port D)                                                                           |

```cpp
if (digitalRead(PIR_PIN) == HIGH) {     // movement detected in the meantime:
  PCICR &= ~bit(PCIE2);                 // do not sleep; loop() will ring
  interrupts();
  return;                               // exit the function immediately
}
```

**The final check.** Between reading D2 in `loop()` (which found LOW) and clearing the `PCIFR` flag, a few tens of microseconds elapse. If the PIR goes HIGH at precisely this brief moment, the flag indicating this change is cleared by `PCIFR = bit(PCIF2)`: the rising edge is lost. The 328P would then go to sleep with D2 already HIGH. Since the AS312 is retriggerable, its output remains HIGH as long as the person moves: the next change would be the **falling** edge at the end of movement, and `loop()` would then read LOW. **The entire episode of movement would go unnoticed.** This case is very rare, but possible.

To close this window, D2 is read again **after** clearing the flag and enabling the interrupt, while interrupts are still disabled:

- **If D2 is already HIGH**, do not enter sleep. Disable the PCINT interrupt, re-enable interrupts, then **`return` immediately exits the function** `entrerEnSommeil()`: the following lines (`sleep_enable()`, `sleep_cpu()`…) are not executed. The program returns to `loop()`, which reads D2 again, finds it HIGH and rings. There is no need to call `sleep_disable()`, since `sleep_enable()` has not yet been called.
- **If D2 goes HIGH just after this check**, the interrupt is already enabled: the flag is set and the interrupt remains pending because interrupts are disabled. Upon `interrupts()` followed by `sleep_cpu()`, the 328P goes to sleep and immediately wakes up (see below).

```cpp
sleep_enable();
// sleep_bod_disable();
interrupts();
sleep_cpu();
```

- `sleep_enable()` enables the sleep instruction (`SE` bit).
- `sleep_bod_disable()` is **optional** and disables the BOD during sleep (saving approximately 20 µA). The hardware allows only **3 clock cycles** between this disabling operation and the `sleep` instruction. This is why the line must remain exactly here. It is commented out: without the BOD, the behavior of the 328P when the battery falls below its minimum voltage is not guaranteed.
- `interrupts()` re-enables interrupts. The AVR processor guarantees that **the instruction following `sei` is always executed before any interrupt**. `sleep_cpu()` is therefore necessarily executed: even if the PIR changes state at that precise moment, the 328P goes to sleep and is immediately awakened. With the final check, no movement can now be lost **when entering sleep** (brief movements during the TEMPO delay remain ignored, see 7.3).
- `sleep_cpu()`: **the processor stops here**.

```cpp
sleep_disable();
PCICR &= ~bit(PCIE2);
```

Upon waking, the processor executes the (empty) `ISR(PCINT2_vect)` routine, then **resumes immediately after `sleep_cpu()`**. Sleep is disabled again for safety, and the PCINT interrupt is disabled because it is unnecessary during transmission.

### 7.3 The main loop

```cpp
void loop() {
  if (digitalRead(PIR_PIN) == HIGH) {     // movement: send alert
    for (uint8_t n = 0; n < NB_SONNETTES; n++) envoyerTrame(sonnettes[n]);
    delay(TEMPO * 1000UL);
  } else {
    entrerEnSommeil();                    // no movement: sleep
  }
}
```

The circuit is intended to **alert you to movement** within the detector's field of view. A PIR sensor only detects movement: a person or animal is detected only if they move (see below). The chime must ring whenever movement occurs and continue ringing as long as movement continues, not just on the first detection.

- **Sleep is entered only when the PIR is idle (LOW).** If movement is ongoing (PIR HIGH), the chime rings immediately.
- **Upon waking**, `entrerEnSommeil()` ends and `loop()` starts again. D2 is then checked again:
  - wake-up on a rising edge (new movement detected): D2 is HIGH, the chime rings;
  - spurious wake-up or wake-up on a falling edge: D2 is LOW, the processor goes back to sleep.
- **What the AS312 datasheet says:** output remains high for **2.3 s** (*on-time*, TOH) after detection, followed by a **2.3 s lockout** (*lock time*, TOL, not adjustable). The datasheet does not specify whether the timer is **retriggerable**, that is, whether new movement during the high state extends it.
- **What the test shows:** an LED (with a 4.7 kΩ resistor) was connected between the PIR output and GND, then a hand was moved continuously in front of the sensor in a dark room: with so little current (approximately 0.3 mA), the LED glows faintly. The LED remained lit **continuously** and only went out approximately 2 s after movement stopped. **The AS312 is therefore retriggerable**: each movement restarts its timer, and its output remains HIGH as long as movement continues.
- **Continuous movement:** at the end of the 10 s TEMPO delay, D2 is still HIGH, so the chimes ring again. They ring **approximately every 15.2 s** (5.2 s of transmission + 10 s of TEMPO) **as long as movement continues**.
- **Motionless person:** a PIR sensor detects only **changes** in infrared radiation (heat), hence movement, never static presence. If the person becomes completely motionless (sitting in front of a screen, asleep, etc.), the output returns to LOW approximately 2.3 s after the last movement. The 328P goes to sleep and the chimes stop until the next movement. This is the behavior observed during testing: an alert is given only when movement occurs.
- **Handling persistent movement:** if movement occurs during the 10 s TEMPO delay and the PIR output is **still HIGH at the end of the delay**, an alert is given immediately. A version that always entered sleep after TEMPO would instead wait for a new rising edge and would miss this movement.
- **Brief movements during TEMPO are ignored:** if movement occurs during the delay but the PIR output has returned to LOW before the end of TEMPO (approximately 2.3 s after the last movement), the program does not see it: during `delay()`, it does not read D2. This is not a defect: the purpose of TEMPO is precisely to suppress new detections for a certain period to prevent continuous ringing. However, it is important to know that not every detection triggers an alert.
- **`delay(TEMPO * 1000UL)`** sets the interval between two alerts. The `UL` suffix (*unsigned long*) forces 32-bit arithmetic: with `TEMPO` set to 10, `10 * 1000` would fit in 16 bits, but with `TEMPO` set to 40 (40 000), the calculation would overflow without this suffix. To space alerts further apart, simply increase `TEMPO` (30 or 60 s, for example).

> One consequence to be aware of: if the PIR is already HIGH at power-up (some sensors are during their startup phase), the chime rings once immediately.

---

## 8. Summary

1. **Capture**: `rtl_433 -w capture.ook`, then trigger the transmitter.
2. **Decode**: each line = pulse + gap. Short + long = **0**, long + short = **1**. The 24 bits grouped in fours give the hexadecimal key (here **0x5EAD22**).
3. **Measure TE**: bit period / 4, or average (short pulse + short gap) / 2. Here ≈ **476 µs**.
4. **GT**: use **31 TE**, as specified by the 1527 format. The **final** gap of an `.ook` block is not a measurement: it is the `rtl_433` splitting threshold (10 × the longest pulse, with a minimum of 10 ms). However, a gap located **inside** a block is an actual measurement: this is how GT was measured directly in captures B and C. If `rtl_433` splits between all frames, as with the TECKNET button, the raw signal (`.cu8`) must be used.
5. **Reproduce**: synchronization (1 TE high + GT low), then for each bit, HIGH followed by LOW with durations of 1/3 or 3/1 TE. Repeat the entire sequence 60 times.
6. **Verify**: record another capture from the Arduino transmitter and compare it with the original button capture.

The same process works for any transmitter in the EV1527 family: only the key and the TE value change.

### Adding a doorbell

1. Verify using `rtl_433 -A`, by pressing the button several times, that the code is **fixed** (the same on every press) and uses the 1527 format (24 bits, 1/3 – 3/1 PWM).
2. Capture the frame (`rtl_433 -w capture.ook`), decode it manually and measure TE.
3. Add a line to the `sonnettes[]` array: `{ "bits", TE, 60 },`.
4. If TE exceeds 528 µs, split the GT delay (see 6.4).
5. If the receiver needs pairing: put it into synchronization mode, then move your hand in front of the PIR.

---

## References

- **rtl_433**: official repository, documentation and source code — https://github.com/merbanan/rtl_433
  - block splitting rule: [`include/pulse_data.h`](https://github.com/merbanan/rtl_433/blob/master/include/pulse_data.h) and [`src/pulse_detect.c`](https://github.com/merbanan/rtl_433/blob/master/src/pulse_detect.c)
- **CMOSTEK CMT2150A** (TECKNET button encoder-transmitter), datasheet: https://cdn.eicom.ru/media/PDF/CMT2150A.pdf
- **AS312** (PIR sensor on the Wemos shield), datasheet: https://www.makerguides.com/wp-content/uploads/2024/03/AS312-datasheet.pdf
- **Wemos D1 mini PIR shield**: https://www.wemos.cc/en/latest/d1_mini_shield/pir.html
- **433 MHz transmitter** (FS1000A / MX-FS-03V type), specifications: https://gotronic.fr/download-product-page/36883
- **SilverCrest HG01041 doorbell** (Lidl), manual: https://manualslib.fr/manual/320212/Silvercrest-Hg01041A.html
- **Original project thread** on the Arduino forum, “Arduino et carillon”: https://forum.arduino.cc/t/arduino-et-carillon/1348649
