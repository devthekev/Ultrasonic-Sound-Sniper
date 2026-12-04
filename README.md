# Ultrasonic-Sound-Sniper

<img width="237" height="374" alt="image" src="https://github.com/user-attachments/assets/c32cd6bd-a725-4afe-b277-1b8ff1ffc702" />

<img width="216" height="343" alt="image" src="https://github.com/user-attachments/assets/16aca6a5-a213-4667-b2bf-cfce240857a3" />

<img width="221" height="380" alt="image" src="https://github.com/user-attachments/assets/219e9a94-7df0-451f-aee4-1d921666a8f1" />

An ultra directional speaker made with ultrasonic frequency that self demodulates mid-air. Putting a low frequency sound into a 40khz carrier wave makes the speaker extremely directional, because ultrasonic doesn't ripple and spread as much as lower frequencies.

My basic 3D model is here, with the modules inside, the PCB array with cut out dimensions, the circuit PCB, and the battery along with the TPA3255: 

https://cad.onshape.com/documents/8142daa074df4f0a08ce9462/w/41a506cb47cd73587594e7fc/e/88bce35d9a422e409b4f8a1c?renderMode=0&uiState=6b1337352e1a71c0145a00c1

To use it, hold the handle at the back and aim it in the direction you want the sound to go. There are 3 buttons: volume up, volume down, and play/pause. Long press a volume button (800ms) to skip to the next or previous song.

The reason why I decided to make this was pure coincidence. I saw a Great Scott video explaining about a parametric array (small scale DIY with 555 IC) and compared to a bought one. I decided it would be a cool project to work with and a big challenge to overcome as my first hardware project that I put dedication into completing, so I hope you enjoy learning new stuff from this, and best of luck if you're making your own!

## How it works

A 1 kHz tone is wavelength about 34 cm. A 40 kHz tone is 8.6 mm. Since the array is wider than that, the ultrasonic comes out as a narrow beam (thus why it's directional, and called sound sniper) instead of spreading everywhere.

You can't hear 40 kHz, but air isn't perfectly linear. If the ultrasonic is loud enough, the air itself demodulates the signal as the beam travels and the audio shows up along the beam. So the audible sound is created mid-air, not at the speaker.

Air demodulates ultrasonic frequencies by squaring the envelope of the signal. If you just feed audio straight in, it comes out distorted, because it will be the original code but just squared. So my code in the above (for Arduino INO project) takes the square root first then the air squares it back to the original sound. There is also a frequency response issue, the demodulated sound gets louder as frequency goes up (about 12 dB per octave apparently after some research), so the audio needs some bass boost before modulation to sound flat enough to our ears otherwise it's pitched a bit too high and will sound eerie.

I'm going with single sideband (SSB) instead of regular double sideband AM (DSB-AM) you might encounter online in other DIY kits. SSB gives less harmonic distortion and clearer audio, but DSB-AM makes higher pressure, so it depends, but the audio quality will be better with SSB and it's less commonly used unless it's in professional applications, so I wanted to try something new out.

## Circuit

I started with an ESP32-C5 in mind, but the C5 does not have Bluetooth Classic Audio, only Bluetooth Low Energy Audio, which is not supported on any iOS devices. So I went with the original ESP32-WROOM-32U-N16 for its capabilities. I picked an ESP32 because it is efficient and draws low current, it is cheap and mass produced, and it is easy to work with compared to other MCUs.

<img width="370" height="451" alt="image" src="https://github.com/user-attachments/assets/510eebce-3d04-4480-a5b1-1d2f18fe5211" />

<img width="332" height="408" alt="image" src="https://github.com/user-attachments/assets/63c8bb2f-c93c-4dc7-9bd4-1e18de3e2a22" />

<img width="758" height="425" alt="image" src="https://github.com/user-attachments/assets/b8dbef0b-950d-4d24-a888-768c42978004" />

This is the driver PCB. It has:

- ESP32-WROOM-32U-N16 (microcontroller)

- AP63200WU-7 (buck IC)

- PCM5102A (digital to analog audio converter)

The ESP32 receives the Bluetooth audio from the connected device, then modulates it internally with 40 khz (carrier wave) in code. It makes an SSB signal with square root modulation, using lookup tables so it can keep up (and maybe splitting the work across both cores).

The PCM5102A takes the digital signal from the ESP32 (digital is just pre-agreed values, usually 1s and 0s, or on and off) and converts it to analog, which is a changing voltage (so difference in amplitude). Any speaker, or the TPA3255 in this case, needs that analog signal to output actual sound and not buzzing. 

The AP63200WU-7 is a 2A buck converter, it steps the battery voltage from 24v down to what the ESP32 and the DAC run on, which is 3.3v/3v3 on the board.

The TPA3255 amplifies the analog signal from the PCM5102A to a high enough voltage and current to drive 160 transducers. It uses a resonant LC tank to get the voltage up to 100+ V peak (it's AC at 40 kHz). The array has a lot of capacitance, which can trigger the protection circuit on the TPA3255. That is why I use a 0.8 mh inductor and why the array is wired 4 in series with 40 of those in parallel. That way I don't need a super high voltage or a super high capacitance resistant power supply which are pretty pricey.

## Transducer array

The array has 160 transducers. 4 are in series (+ to -), and 40 of those strings are in parallel (4 x 40 = 160). I ordered 200 so I have spares in case some are defective, especially with Aliexpress ones.

<img width="330" height="446" alt="image" src="https://github.com/user-attachments/assets/a069a883-dcb6-42dc-b2b7-bb79bc40d938" />

<img width="301" height="407" alt="image" src="https://github.com/user-attachments/assets/c68c4e44-32a4-4c4d-9d92-c77d68155241" />

<img width="731" height="367" alt="image" src="https://github.com/user-attachments/assets/b0937f7a-d013-413f-8772-c94ab2893f26" />

You can solder the wires directly for better mechanical stability, or use the screw terminal while prototyping, so it's flexible.

One 16mm transducer is roughly 2 nF, 4 in series is about 0.5 nF, and 40 of those in parallel is about 20 nF. With the 0.8 mH inductor:

f = 1 / (2 x pi x sqrt(0.8 mH x 20 nF)) = about 39.8 kHz (close enough to 40khz)

## Power

The battery is a 24V, 4000 mah, with a built-in BMS.  I used 14 AWG for the power wires and 22 AWG for signals, as 14 AWG for signal wires would be way too stiff, unless it's for the connection to the array.

On this battery the TPA3255 is running at a pretty low supply voltage, so don't expect anything close to the 300W on its output. The resonant tank is what gets the voltage up across the array, which will increase distance range (audiable). The amp gets warm, but it has a heatsink included, I might need a fan, depending on heat, but that's for later.

## Parts

The full list with links and prices is in the BOM csv. In short: 200 transducers, the array PCB and driver board from JLCPCB, a TPA3255 mono board, the 0.8 mH inductor, 0.22 uF film caps for the amp mod, the battery, a power switch, XT60 (x3), screw terminals, a U.FL antenna, a USB to serial adapter for flashing (in my case CH341A, 5v), buttons, wire, heat shrink, thermal paste, flux, solder, M3 hardware, handles and an ABS junction box (about 35 x 25 x 15 cm). It comes to about CAD 738 (USD 546) with shipping and tax.

## Code

<img width="959" height="539" alt="image" src="https://github.com/user-attachments/assets/20569d55-d76b-42c6-a773-4ee441a65a81" />

I decided to implement SSB with a square root LUT, as when the sound demodulates mid-air it reverses the square root, or basically squares the sound.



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

# Assembly & Build

For this project, I have decided to not use and 3D printed or acrylic with laser cutting. Those options are more custom and drive the price a lot higher. 3D printing a case that is oversized for standard printers with bed plate of 220mm will require bigger printer with higher cost. Laser cutting a cast acrylic sheet is around ~$100 per hour at FAB labs, so both are not viable or cheap options, especially when cost of just other materials is that high. 

## Testing Transducers

<img width="286" height="277" alt="image" src="https://github.com/user-attachments/assets/2ec4c10c-2e72-493a-b6c1-45c68973e761" />

Before getting directly to building (or soldering) in this case, if the transducers you bought are extremely cheap or less than $1.50 and comes from China, you might want to check a lot of things prior to use, as a lot of them come from left overs or ones that did not pass quality inspections or standards for automobiles, sonar, and other devices. Even though the quality is not as good, it suffices for this project, as the main purpose is sound, not measurements.

What needs to be checked includes:

- Polarity, even when marked, can be incorrect and the entire array will malfunction if even 1 is flipped.

- Centre frequency, the optimal frequency where it runs on.
  
- Efficiency, how well the power is used and transferred to sound.

We want all of the above to match pretty evenly for optimal performance, so I will be using a DIY tester with ESP32S3 and Arduino Uno I have on hand. (Code will be attached as developing) The Arduino Uno will create a 40 khz sine wave, then I will use a receiver transducer that is known to be good with the ESP32S3. 

The ESP32S3 will detect the sine wave, and if the pressure is inversed, you'll know this transducer is polarity swapped. It will also measure its accuracy and/or efficiency on 40 khz. If it drifts too much, it's a bad one and should not be used. If there is no output at all, then that means the piezo inside has either cracked or short circuited. 

## Soldering Transducers

Make sure you have completed the step above, as it will be extremely hard to debug if only one or two mismatched transducers are causing the issue!

If you do not use the flux attached in BOM, make sure to purchase or use a good quality NO-CLEAN flux! (Unless you want to have to clean each one of the 320 legs with alcohol) Apply a small drop of flux once you have put the transducer in. 

If you do not have experience soldering, please watch this video! (Non affiliated) https://www.youtube.com/shorts/PbAXsy-kIVU
But make sure to apply flux before applying heat or solder! 

Be aware of cold solder beads, where it looks like a ball and not a smooth crescent shaped tear drop shaped solder. Also be careful not to apply heat too high or for too long, otherwise the piezo can crack! 

## Case

<img width="313" height="257" alt="image" src="https://github.com/user-attachments/assets/80a82420-e14c-45d2-ae80-ac5b13368ea9" />

The ABS case included in the BOM is made primarily for junction box, but its dimensions match exactly what I need (35cm x 25cm x 15cm). Cut out the front section to fit the transducer array.

Mark through the PCBs M3 holes after aligning to know where to drill later.

# Work In Progress! The Build Instructions Will Be Updated.
