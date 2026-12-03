# Ultrasonic-Sound-Sniper

An ultra-directional Bluetooth speaker built on **ultrasonic frequency that self-demodulates in mid-air**. Low-frequency audio is modulated onto a 40 kHz carrier wave. Ultrasound has a very short wavelength, so it doesn't ripple and spread out the way ordinary audible sound does, and the result is a tight beam of sound that you can aim like a flashlight.

View my basic 3D model with the modules inside, the PCB array with cut-out dimensions, the circuit PCB, and the battery along with the TPA3255 here: [Tinkercad model](https://www.tinkercad.com/things/eGxMjF0Q8EH-ultrasonic-sniper-cad?sharecode=Q6QK6M7jmhA02e-ACNADm48T_8ih3mYKFK7yHCT3XJc)

## Table of contents
- [How it works](#how-it-works)
- [Using it](#using-it)
- [System overview](#system-overview)
- [Circuit](#circuit)
- [Transducer array](#transducer-array)
- [Power](#power)
- [Enclosure](#enclosure)
- [Bill of materials](#bill-of-materials)
- [Code](#code)
- [Building and flashing](#building-and-flashing)
- [Safety](#safety)
- [Status and roadmap](#status-and-roadmap)

## How it works

A normal speaker is small compared to the wavelengths it plays, so sound spreads out in all directions. A 1 kHz tone has a wavelength of about 34 cm, while a 40 kHz tone has a wavelength of only about 8.6 mm. A flat array of 16 mm transducers is many ultrasonic wavelengths wide, so it radiates a narrow beam.

You can't hear 40 kHz, but you can hear what the air does to it:

1. The audio is shaped and **modulated onto a 40 kHz carrier**.
2. The array radiates that ultrasonic signal as a tight beam.
3. At high amplitude, air is slightly **non-linear**, so the beam **demodulates itself** as it travels. The audible sound is created *in the air along the beam*, not at the speaker face.
4. You hear the audio only when you're in (or near) the beam, or when it bounces off a surface.

### Why the square root?
The air demodulates by effectively **squaring** the envelope of the ultrasonic signal. If you send the audio straight into the carrier, you hear the audio *plus* a lot of distortion. To cancel this, the firmware takes the **square root** of the audio envelope before modulating, so that when the air squares it back, you get the original audio.

In the standard far-field model of a parametric array, the demodulated sound also rises with frequency (it follows the *second time-derivative* of the squared envelope, about +12 dB per octave). That means a good design also needs bass boost / double integration on the audio before modulation to get a flat response.

### Why single-sideband (SSB)?
Single-sideband modulation sends only one sideband of the carrier instead of both. Compared with standard double-sideband AM (DSB-AM), SSB reduces harmonic distortion and improves audio clarity, at the cost of less output. DSB-AM creates higher sound pressure but with more distortion.

## Using it

Hold the handle at the back and aim the front of the unit in the direction you want the sound to go.

| Button | Short press | Long press (about 1 second) |
|---|---|---|
| Volume up | Volume +1 | Next song |
| Volume down | Volume −1 | Previous song |
| Play / pause | Play / pause | (none) |

- 17 volume steps (0 to 16).
- **Power LED:** on while a Bluetooth device is connected.
- **Audio LED:** blinks when audio is playing.
- Pair with the Bluetooth device name **`Ultrasonic_Speaker`**.

## System overview

```
 Phone / laptop
      │  Bluetooth Classic (A2DP)
      ▼
┌───────────────────────── Driver PCB ─────────────────────────┐
│ ESP32-WROOM-32U-N16 ──I2S──▶ PCM5102A DAC ──analog──┐        │
│   (decode, DSP, 40 kHz modulation, buttons, LEDs)    │        │
│ AP63200 buck (battery → logic rail)                  │        │
└──────────────────────────────────────────────────────┼────────┘
                                                       ▼
                         TPA3255 amplifier (mono PBTL, modified output filter)
                                                       │
                                    0.8 mH inductor ── LC resonance at 40 kHz
                                                       │
                                  160 transducers (4 in series × 40 in parallel)
```

## Circuit

I started with an ESP32-C5 in mind, but the C5 does not have Bluetooth Classic audio, only Bluetooth Low Energy audio, which is not supported on iOS devices. So I chose the original **ESP32-WROOM-32U-N16**, which has Bluetooth Classic (A2DP). I picked the ESP32 family because it is efficient and draws low current, it is cheap and mass produced, and it is easy to work with compared to other MCUs. The "U" variant uses an external antenna through a U.FL connector.

<img width="363" height="446" alt="Driver Board" src="https://github.com/user-attachments/assets/00bde2ab-d42e-4e83-a1c2-1bb26e9073bd" />

Above is the driver PCB, which has the following components:
  - **ESP32-WROOM-32U-N16** (microcontroller)
  - **AP63200WU-7** (buck IC)
  - **PCM5102A** (digital-to-analog audio converter)

### What each part does

- **ESP32:** receives the Bluetooth audio from the connected device, then modulates it internally onto a 40 kHz carrier in code. It creates a single sideband (SSB) signal using square-root modulation, using lookup tables (and, if needed, splitting the work between both cores) for performance. It also handles the buttons and LEDs.

- **PCM5102A:** receives the digital audio from the ESP32 over I2S (digital audio is a stream of pre-agreed numbers sent as on/off signals, i.e. 1s and 0s) and converts it to analog, a continuously varying voltage. That analog signal is what the TPA3255 needs. This DAC supports sample rates up to 384 kHz, which matters here because the modulated signal contains frequencies well above the audible range.

- **AP63200WU-7:** a 2 A step-down (buck) converter that brings the battery voltage down to the low voltage the ESP32 and DAC run on.

- **TPA3255:** amplifies the analog signal from the PCM5102A. It supplies enough current to drive 160 transducers, and a resonant LC tank (the 0.8 mH inductor plus the array's own capacitance) boosts the voltage to 100+ V peak (AC at 40 kHz) across the array. The amplifier must also survive the high capacitance of the transducer array, which is why the 0.8 mH inductor is used and why the array is wired 4 in series with 40 of those strings in parallel. This avoids needing either a too-high voltage or a too-high capacitance, either of which can trigger the TPA3255's protection circuit.

### Pin map (from the firmware)

| Function | ESP32 GPIO |
|---|---|
| I2S bit clock (BCLK) → PCM5102A | 26 |
| I2S word select (LRCK) → PCM5102A | 25 |
| I2S data out (DOUT) → PCM5102A | 22 |
| DAC unmute (XSMT, HIGH = unmuted) | 32 |
| Power / Bluetooth-connected LED | 2 |
| Audio activity LED | 4 |
| Button: volume up | 33 |
| Button: volume down | 27 |
| Button: play / pause | 14 |

The buttons use the internal pull-ups, so each button connects its GPIO to ground when pressed.

## Transducer array

This transducer array has **160 transducers**: 4 in series (+ to −), and 40 of those series strings in parallel (4 × 40 = 160). The parts are 16 mm, 40 kHz open-type ultrasonic transducers.

<img width="330" height="446" alt="image" src="https://github.com/user-attachments/assets/a069a883-dcb6-42dc-b2b7-bb79bc40d938" />

You can either solder the wires directly for better mechanical stability, or use the screw terminal for prototyping.

### Why 4 series × 40 parallel?

A typical 16 mm transducer has a capacitance of roughly 2 nF (check your datasheet). That gives:

| Wiring | Capacitance |
|---|---|
| 4 in series | ≈ 0.5 nF |
| 40 such strings in parallel | ≈ 20 nF |

Series-resonating that 20 nF with the 0.8 mH inductor gives:

```
f0 = 1 / (2π √(L·C)) = 1 / (2π √(0.8 mH × 20 nF)) ≈ 39.8 kHz
```

which lands right on the 40 kHz carrier.

- A **single big parallel bank** would present a very large capacitance (and a heavy reactive load) to the amplifier, which can trip its protection.
- **Everything in series** would need a very high drive voltage.
- **4 series × 40 parallel** is the compromise: each transducer sees about a quarter of the array voltage, and the total capacitance stays in a range the amp and the 0.8 mH inductor can resonate with.

Because it's a resonant circuit, the array is most efficient right at 40 kHz. If the real capacitance differs from the estimate, tune the inductor (or the carrier frequency) until the current peaks, and don't drive it hard off-resonance.

Each transducer has a maximum drive rating (commonly around 20 Vrms for this size; check yours), so don't exceed it per series string.

## Power

- **Battery:** 24 V LiFePO4, 4000 mAh, with a built-in BMS (works over roughly 22.2–25.5 V).
- **Main power switch** is wired between the battery and the rest of the circuit.
- An **XT60 splitter** feeds the TPA3255 board and the driver PCB's buck converter.
- **Heavy wiring** (14 AWG) carries the amplifier current. **22 AWG** wire is used for signals.
- The TPA3255 runs well below its maximum rated supply on this battery, so the output power is far below the headline "300 W" figure. The resonant tank is what raises the voltage across the array.
- The amplifier gets hot: use a heatsink with thermal paste.

## Enclosure

The unit is housed in an ABS junction box (about 35 × 25 × 15 cm) with handles on the case so it can be held and aimed. The array PCB sits at the front, the driver PCB, battery, and TPA3255 are inside, and the three buttons and the two LEDs are on the case. M3 hardware secures the PCBs and the case. See the Tinkercad model above for the layout.

## Bill of materials

The full list with links, quantities, and costs is in the BOM CSV in this repo. Summary by subsystem:

| Subsystem | Main parts |
|---|---|
| Acoustic array | 200× 16 mm 40 kHz open-type transducers (160 used, 40 spares), custom array PCB (JLCPCB) |
| Amplifier | TPA3255 mono PBTL board, 0.22 µF film capacitors for the output-filter modification |
| Resonance | 0.8 mH inductor (≥ 3 A) |
| Power | 24 V LiFePO4 battery, high-current rocker switch, XT60 connectors, 14 AWG wire |
| Control | Driver PCB assembled by JLCPCB (ESP32-WROOM-32U-N16, AP63200WU-7, PCM5102A), 2.4 GHz U.FL antenna |
| Programming | USB-to-serial adapter (3.3 V) |
| Connectors / misc | 5.08 mm screw terminals, buttons, 22 AWG signal wire, heat shrink, thermal paste |
| Assembly | No-clean flux, 0.8 mm solder, M3 screws and nuts |
| Enclosure | ABS junction box, handles |

Estimated total at the time of writing: about **CAD 738** (about USD 546) including shipping and 12% tax.

## Code

I decided to implement SSB with a square-root lookup table (LUT). When the sound demodulates in mid-air, the air squares the envelope, so the square root applied in firmware is reversed by the air, and the original audio comes out.

### Signal chain

```
Bluetooth A2DP (44.1 / 48 kHz, 16-bit stereo)
   → downmix to mono
   → digital volume (squared curve, 17 steps)
   → filtering / bass compensation
   → soft clip
   → square-root LUT (pre-distortion)
   → SSB modulation onto the 40 kHz carrier, at a much higher sample rate
   → I2S → PCM5102A → TPA3255 → LC resonance → transducers
```

### Design notes

- **Square-root LUT:** a table is much faster than calling `sqrt()` for every sample. Use a small table with interpolation so that it fits comfortably in the ESP32's RAM alongside Bluetooth.
- **Volume:** the volume curve is squared (step² / max²) so that each button press sounds like an even change in loudness.
- **Sample rate:** to carry a 40 kHz carrier plus audio sidebands, the output rate must be much higher than the audio rate. 192 kHz is the minimum worth considering, and 384 kHz (the PCM5102A's maximum) gives a smoother carrier. The Bluetooth audio therefore has to be **upsampled** before modulation.
- **Real-time work:** the audio callback runs in the Bluetooth task, so the processing code is kept in fast IRAM and kept free of floating point and long loops.
- **Activity LED:** driven by the signal peak level, with a short hold time.
- **Buttons:** a debounced state machine distinguishes short presses (volume / play-pause) from long presses (next / previous track).

## Building and flashing

**Libraries**
- [arduino-audio-tools](https://github.com/pschatzmann/arduino-audio-tools)
- [ESP32-A2DP](https://github.com/pschatzmann/ESP32-A2DP)

**Steps**
1. Install the ESP32 board package and the two libraries above (Arduino IDE or PlatformIO).
2. Select the **ESP32 Dev Module** (or equivalent) board with an app partition large enough for Bluetooth Classic.
3. Connect a **3.3 V** USB-to-serial adapter to the ESP32's TX/RX/GND pins. Do not power the board from the adapter and the battery at the same time.
4. Hold the boot pin (IO0) low while resetting to enter flash mode, then upload.
5. Open the serial monitor at **115200 baud**. You should see `System Ready` and the current volume.
6. Pair a phone or laptop with `Ultrasonic_Speaker`.

**Bring-up order (recommended):** test the firmware with a tone and an oscilloscope on the DAC output first, then the amplifier with a dummy load, and only then connect the array, at low volume.

## Safety

- **Hearing and health:** high-level ultrasound can cause discomfort, headaches, or nausea in some people, and strong audible demodulated sound can damage hearing. Keep the volume low, never aim the beam at people's heads or ears, and do not run it at close range for long periods.
- **Pets and animals:** many animals hear well into the ultrasonic range. Keep them out of the beam.
- **High voltage:** the array sees 100+ V peak at 40 kHz when running. Do not touch the array wiring while powered.
- **Battery:** LiFePO4 is the safer lithium chemistry, but a short circuit can still start a fire. Use the built-in BMS, add an inline fuse on the battery line, and use properly rated connectors.
- **Heat:** the amplifier needs a heatsink and airflow.
- **Use responsibly:** this device is for experiments and fun. Do not use it to annoy, harass, or harm anyone.

## Status and roadmap

- [x] Driver PCB, array PCB, and enclosure design
- [x] Bluetooth audio, I2S output, volume and playback buttons, status LEDs
- [ ] 40 kHz carrier and SSB modulation stage
- [ ] Upsampling to a 192–384 kHz output rate
- [ ] Bass compensation for the air demodulation response
- [ ] Beam pattern and output-level measurements
- [ ] Inline fuse and heatsink added to the design
