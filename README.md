# Ultrasonic-Sound-Sniper
A ultra directional speaker, made using ultrasonic frequency that self demodulates mid-air. Putting a low frequency sound into a 40khz carrier wave allows this speaker to be extremely directional, as ultrasonic doesn’t ripple and spread as much as lower frequencies. View my basic 3D model with modules inside, the PCB array with cut out dimensions, the circuit PCB, and battery along with TPA3255 here: https://www.tinkercad.com/things/eGxMjF0Q8EH-ultrasonic-sniper-cad?sharecode=Q6QK6M7jmhA02e-ACNADm48T_8ih3mYKFK7yHCT3XJc. You can use this by aiming and holding the handle at the back and aim towards the direction you want it to go to. The 3 buttons, are volume up, down, and play/pause. Long press (1-2 secs) volume buttons to skip to next/previous song.
## Circuit
I started with a ESP32-C5 in mind, but the C5 does not have Bluetooth Classic Audio, only Bluetooth Low Energy Audio which is not supported on any IOS devices. So I had to choose the original ESP32-WROOM-32U-N16 for its capabilities. The reason I chose a ESP32 is because it is efficient, drawing lower currents, it is also cheap and mass produced, and easy to work with compared to other MCUs.

<img width="363" height="446" alt="Driver Board" src="https://github.com/user-attachments/assets/00bde2ab-d42e-4e83-a1c2-1bb26e9073bd" />

Above is the driver PCB, which has the following components included:
  - ESP32-WROOM-32U-N16 (Microcontroller)
  - AP63200WU-7 (Buck IC)
  - PCM5102A (Digital to Analog Audio converter)

- The job of the ESP32 is pretty self explanatory, it receives the Bluetooth Audio signals from the connected device, then modulates it internally with 40 kHz with code. It creates a SSB (Single Sideband) with square root modulation (likely lookup tables/2 core separated for performance). Single-Sideband (SSB) modulation reduces harmonic distortion and improves audio clarity compared to standard Double-Sideband Amplitude Modulation (DSB-AM), though DSB-AM does create higher pressure.

- The job of the PCM5102A chip here is to receive digital signals from the ESP32 (digital is pre-agreed values that are usually 1 and 0s, or on and off) it converts that to analog, which is change in voltage amplitude, and is needed for any speaker or the TPA3255 in this case.

- The job of the TPA3255 is to amplify the analog signal from the PCM5102A output to a high enough voltage (using resonance LC tank to generate a higher voltage 100+ VDC) and high enough amperage to drive 160 transducers. It is also needed to be resilient enough against the high capacitance of the transducer array, which is also why the 0.8 mh inductor is used and which is also why a 4 in series and those in 40 parallel is used. It prevents to need of a too high voltage, nor a too high capacitance that can trigger the protection circuit on the TPA3255.
## Transducer Array
This transducer array has 160 transducers, with 4 in series (+ to -) and 40 of those series parts in parallel (4 x 40 = 160).
<img width="330" height="446" alt="image" src="https://github.com/user-attachments/assets/a069a883-dcb6-42dc-b2b7-bb79bc40d938" />

You can use either solder the wires directly for better mechanical stability and you can use the screw terminal for prototyping.
## Code
I decided to implement SSB with Square root LUT, as when the sound demodulates mid-air, it reverses the square root, it actually squares the sound.
