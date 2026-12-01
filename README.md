# Ultrasonic-Sound-Sniper
A ultra directional speaker, made using ultrasonic frequency that self demodulates mid-air. Putting a low frequency sound into a 40khz carrier wave allows this speaker to be extremely directional, as ultrasonic doesn’t ripple and spread as much as lower frequencies.
## Circuit
I started with a ESP32-C5 in mind, but the C5 does not have Bluetooth Classic Audio, only Bluetooth Low Energy Audio which is not supported on any IOS devices. So I had to choose the original ESP32-WROOM-32U-N16 for its capabilities. The reason I chose a ESP32 is because it is efficient, drawing lower currents, it is also cheap and mass produced, and easy to work with compared to other MCUs.

<img width="363" height="446" alt="Driver Board" src="https://github.com/user-attachments/assets/00bde2ab-d42e-4e83-a1c2-1bb26e9073bd" />

Above is the driver PCB, which has the following components included:
  - ESP32-WROOM-32U-N16 (Microcontroller)
  - AP63200WU-7 (Buck IC)
  - PCM5102A (Digital to Analog Audio converter)

The job of the ESP32 is pretty self explanatory, it receives the Bluetooth Audio signals from the connected device, then modulates it internally with 40 kHz with code. It creates a SSB (Single Sideband) with square root modulation (likely lookup tables/2 core separated for performance). Single-Sideband (SSB) modulation reduces harmonic distortion and improves audio clarity compared to standard Double-Sideband Amplitude Modulation (DSB-AM), though DSB-AM does create higher pressure.
