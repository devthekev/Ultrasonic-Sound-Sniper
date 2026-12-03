# Ultrasonic-Sound-Sniper

An ultra directional speaker made with ultrasonic frequency that self demodulates mid-air. Putting a low frequency sound into a 40khz carrier wave makes the speaker extremely directional, because ultrasonic doesn't ripple and spread as much as lower frequencies.

My basic 3D model is here, with the modules inside, the PCB array with cut out dimensions, the circuit PCB, and the battery along with the TPA3255: https://www.tinkercad.com/things/eGxMjF0Q8EH-ultrasonic-sniper-cad?sharecode=Q6QK6M7jmhA02e-ACNADm48T_8ih3mYKFK7yHCT3XJc

To use it, hold the handle at the back and aim it in the direction you want the sound to go. There are 3 buttons: volume up, volume down, and play/pause. Long press a volume button (1-2 secs) to skip to the next or previous song.

## How it works

A 1 kHz tone is wavelength about 34 cm. A 40 kHz tone is 8.6 mm. Since the array is wider than that, the ultrasonic comes out as a narrow beam (thus why it's directional, and called sound sniper) instead of spreading everywhere.

You can't hear 40 kHz, but air isn't perfectly linear. If the ultrasonic is loud enough, the air itself demodulates the signal as the beam travels, and the audio shows up along the beam. So the sound is made in the air, not at the speaker.

The catch is that the air demodulates by squaring the envelope of the signal. If you just feed audio straight in, it comes out distorted. So my code in the above (for Arduino ino project) takes the square root first then the air squares it back to the original sound. There is also a frequency response issue. The demodulated sound gets louder as frequency goes up (about 12 dB per octave apparently after some research), so the audio needs some bass boost before modulation to sound flat enough to our ears.

I'm going with single sideband (SSB) instead of regular double sideband AM (DSB-AM) you might encounter online in other DIY kits. SSB gives less harmonic distortion and clearer audio, but DSB-AM makes higher pressure, so it depends, but the audio quality will be better.

## Circuit

I started with an ESP32-C5 in mind, but the C5 does not have Bluetooth Classic Audio, only Bluetooth Low Energy Audio, which is not supported on any iOS devices. So I went with the original ESP32-WROOM-32U-N16 for its capabilities. I picked an ESP32 because it is efficient and draws low current, it is cheap and mass produced, and it is easy to work with compared to other MCUs.

<img width="363" height="446" alt="Driver Board" src="https://github.com/user-attachments/assets/00bde2ab-d42e-4e83-a1c2-1bb26e9073bd" />

This is the driver PCB. It has:
- ESP32-WROOM-32U-N16 (microcontroller)
- AP63200WU-7 (buck IC)
- PCM5102A (digital to analog audio converter)

The ESP32 receives the Bluetooth audio from the connected device, then modulates it internally with 40 kHz in code. It makes an SSB signal with square root modulation, using lookup tables so it can keep up (and maybe splitting the work across both cores).

The PCM5102A takes the digital signal from the ESP32 (digital is just pre-agreed values, usually 1s and 0s, or on and off) and converts it to analog, which is a changing voltage. Any speaker, or the TPA3255 in this case, needs that analog signal. It supports sample rates up to 384 kHz, which matters because the modulated signal goes way above normal audio.

The AP63200 is a 2A buck converter. It steps the battery voltage down to what the ESP32 and the DAC run on, which is 3.3v/3v3 on the board.

The TPA3255 amplifies the analog signal from the PCM5102A to a high enough voltage and current to drive 160 transducers. It uses a resonant LC tank to get the voltage up to 100+ V peak (it's AC at 40 kHz). The array has a lot of capacitance, which can trigger the protection circuit on the TPA3255. That is why I use a 0.8 mh inductor and why the array is wired 4 in series with 40 of those in parallel. That way I don't need a super high voltage or a super high capacitance power supply.

## Transducer array

The array has 160 transducers. 4 are in series (+ to -), and 40 of those strings are in parallel (4 x 40 = 160). I ordered 200 so I have spares in case some are defective, especially with Aliexpress ones.

<img width="330" height="446" alt="image" src="https://github.com/user-attachments/assets/a069a883-dcb6-42dc-b2b7-bb79bc40d938" />

You can solder the wires directly for better mechanical stability, or use the screw terminal while prototyping, so it's flexible.

One 16mm transducer is roughly 2 nF, 4 in series is about 0.5 nF, and 40 of those in parallel is about 20 nF. With the 0.8 mH inductor:

f = 1 / (2 x pi x sqrt(0.8 mH x 20 nF)) = about 39.8 kHz (close enough to 40khz)

## Power

The battery is a 24V LiFePO4, 4000 mah, with a built-in BMS. The main switch goes between the battery and everything else, and an XT60 splitter feeds the TPA3255 and the driver board. I used 14 AWG for the power wires and 22 AWG for signals, as 14 AWG for signal wires would be way too stiff, unless it's for the connection to the array.

On this battery the TPA3255 is running at a pretty low supply voltage, so don't expect anything close to the 300W on its output. The resonant tank is what gets the voltage up across the array, which will increase distance range (audiable). The amp gets warm, but it has a heatsink included, I might need a fan, depending on heat, but that's for later.

## Parts

The full list with links and prices is in the BOM csv. In short: 200 transducers, the array PCB and driver board from JLCPCB, a TPA3255 mono board, the 0.8 mH inductor, 0.22 uF film caps for the amp mod, the battery, a power switch, XT60 (x3), screw terminals, a U.FL antenna, a USB to serial adapter for flashing (in my case CH341A, 5v), buttons, wire, heat shrink, thermal paste, flux, solder, M3 hardware, handles and an ABS junction box (about 35 x 25 x 15 cm). It comes to about CAD 738 (USD 546) with shipping and tax.

## Code

I decided to implement SSB with a square root LUT, as when the sound demodulates mid-air it reverses the square root, or basically squares the sound.

The signal path is:

Bluetooth audio -> mono -> volume -> filtering -> soft clip -> square root LUT -> SSB modulation on the 40 kHz carrier -> I2S -> PCM5102A -> TPA3255 -> transducers

A few notes:
- The LUT (look up table) is small and uses interpolation, so it fits in RAM next to Bluetooth.
- Volume is squared (step^2 / max^2) so each press feels about the same (see references in fallen journals).
- The output sample rate has to be way higher than the Bluetooth audio rate to fit a 40 kHz carrier plus sidebands. 192 kHz is the minimum I'd bother with, and 384 kHz is better. That means the audio has to be upsampled first. Higher is essentially better audio quality but more processing power needed.
- The Bluetooth callback runs in a time-critical task, so the processing code is kept short and in IRAM.
- Buttons use a debounce state machine. Short press does volume or play/pause, long press does next/previous.

Libraries: [arduino-audio-tools](https://github.com/pschatzmann/arduino-audio-tools) and [ESP32-A2DP](https://github.com/pschatzmann/ESP32-A2DP). (install these libraries in Arduino IDE!)

To flash it, install the ESP32 board package and both libraries, pick ESP32 Dev Module, and connect a 3.3V USB to serial adapter to TX, RX and GND. Hold IO0 low while resetting to get into flash mode. The serial monitor runs at 115200. Then pair with "Ultrasonic_Speaker" from your phone (bluetooth). Don't power the board from the adapter and the battery at the same time (otherwise something bad will happen)...
Also test before you use it, at low volume and a long distance in case issues pop up.

## Safety

Loud ultrasound can give some people headaches or nausea and the demodulated audio can still hurt your hearing if it's loud. Please keep the volume low and don't point it at anyone's head! Dogs and cats can hear ultrasonic too, so keep them out of the beam. Do not use this in a closed indoor space! It will bounce around and it will be loud.
The array also gets to 100+ V peak when it's running, so don't touch it while it's on, unless you're ElectroBOOM which of course can do that.
