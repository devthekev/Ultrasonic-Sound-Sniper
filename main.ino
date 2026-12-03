#include <Arduino.h>
#include "AudioTools.h"
#include "BluetoothA2DPSink.h"
#include <math.h>

// HARDWARE CONFIG

#define I2S_BCLK_PIN 26
#define I2S_LRCK_PIN 25
#define I2S_DOUT_PIN 22

#define DAC_UNMUTE_PIN 32       // XSMT (HIGH = Unmuted)
#define EXT_PWR_LED_PIN 2       // Power LED
#define EXT_AUDIO_LED_PIN 4     // Audio Activity LED

#define BTN_VOL_UP    33
#define BTN_VOL_DOWN  27
#define BTN_PLAY      14

// DSP & VOLUME/db CONSTANTS

constexpr int MAX_VOLUME_STEP = 16;
volatile int volume_step = 12; // Default volume

// Audio Detection
volatile unsigned long last_audio_time = 0;
constexpr int AUDIO_THRESHOLD = 1200; 

// Square Root LUT (Look-Up Table) Parameters
constexpr int LUT_SIZE = 1024;
int16_t sqrt_lut[LUT_SIZE]; 
int16_t lut_interp[65536]; // Pre-calculated interpolated LUT for maximum speed

// Filter Variables
int32_t lpf_state = 0;
constexpr int32_t LPF_ALPHA = 3; // Higher = less filtering. 1-pole IIR


// AUDIO
I2SStream i2s;
BluetoothA2DPSink a2dp_sink;
AudioInfo audio_info(192000, 2, 16); 

// BUTTON STATE
struct Button {
    uint8_t pin;
    unsigned long lastDebounceTime;
    unsigned long pressStartTime;
    bool isPressed;
    bool longPressHandled;
    void (*shortPressAction)();
    void (*longPressAction)();
};

void volumeUp();
void volumeDown();
void togglePlayPause();
void nextTrack();
void previousTrack();

Button btn_vol_up   = {BTN_VOL_UP,   0, 0, false, false, volumeUp, nextTrack};
Button btn_vol_down = {BTN_VOL_DOWN, 0, 0, false, false, volumeDown, previousTrack};
Button btn_play     = {BTN_PLAY,     0, 0, false, false, togglePlayPause, NULL};

// CORE DSP PROCESSOR
class ParametricProcessor : public AudioStream {
public:
    ParametricProcessor() : AudioStream() {}

    // IRAM_ATTR forces this function to run from fast RAM, not slow flash/memory
    size_t write(const uint8_t *data, size_t size) IRAM_ATTR override {
        int16_t *samples = (int16_t *)data;
        size_t num_samples = size / sizeof(int16_t);

        // Calculate volume multiplier (0 to 16 scaled to 0-255 for int, see journal for reference link)
        uint32_t vol_mult = (volume_step * volume_step * 255) / (MAX_VOLUME_STEP * MAX_VOLUME_STEP);
        int peak_amplitude = 0;

        for (size_t i = 0; i < num_samples; i++) {
            int32_t sample = samples[i];

            // Digital Volume Control (Controls the Amplitude)
            sample = (sample * vol_mult) >> 8;

            // Noise Reduction (Low-Pass Filter is used here)
            lpf_state = lpf_state + ((sample - lpf_state) / (LPF_ALPHA + 1));
            sample = lpf_state;

            // Soft Clipping (Integer approximation to prevent distortion from audio)
            if (sample > 28000) sample = 28000 + ((sample - 28000) / 4);
            if (sample < -28000) sample = -28000 + ((sample + 28000) / 4);
            if (sample > 32767) sample = 32767;
            if (sample < -32768) sample = -32768;

            // Activity Detection (for LED and debugging later on)
            int abs_val = abs(sample);
            if (abs_val > peak_amplitude) peak_amplitude = abs_val;

            // Square Root Pre-Distortion (Using ultra-fast LUT/look up table in RAM hopefully)
            int16_t sign = (sample < 0) ? -1 : 1;
            uint16_t abs_sample = abs(sample);
            
            // Get from interpolated LUT (0-65535 range)
            int16_t modulated = lut_interp[abs_sample];
            samples[i] = modulated * sign;
        }

        if (peak_amplitude > AUDIO_THRESHOLD) {
            last_audio_time = millis();
        }

        return AudioStream::write(data, size);
    }
};
ParametricProcessor processor;

// SETUP & INIT
void setup() {
    Serial.begin(115200);
    
    // Pre-calculate square soot LUT (sxecutes once at start for LUT later)
    Serial.println("Generating Square Root LUT...");
    for (int i = 0; i < LUT_SIZE; i++) {
        float x = (float)i / (float)(LUT_SIZE - 1); // normalized 0.0 to 1.0
        float sqrt_x = sqrtf(x);
        sqrt_lut[i] = (int16_t)(sqrt_x * 32767.0f);
    }
    
    // Generate interpolated LUT for 16-bit ints
    for (int i = 0; i < 65536; i++) {
        float norm = (float)i / 65535.0f * (LUT_SIZE - 1);
        int idx_low = (int)norm;
        int idx_high = (idx_low < LUT_SIZE - 1) ? idx_low + 1 : idx_low;
        float frac = norm - idx_low;
        
        // linear interpolation between LUT points
        lut_interp[i] = sqrt_lut[idx_low] + (sqrt_lut[idx_high] - sqrt_lut[idx_low]) * frac;
    }

    // Pin Setup
    pinMode(DAC_UNMUTE_PIN, OUTPUT);
    digitalWrite(DAC_UNMUTE_PIN, HIGH); // Unmute PCM5102A

    pinMode(EXT_PWR_LED_PIN, OUTPUT);
    pinMode(EXT_AUDIO_LED_PIN, OUTPUT);
    digitalWrite(EXT_PWR_LED_PIN, LOW); 
    digitalWrite(EXT_AUDIO_LED_PIN, LOW);

    pinMode(BTN_VOL_UP, INPUT_PULLUP);
    pinMode(BTN_VOL_DOWN, INPUT_PULLUP);
    pinMode(BTN_PLAY, INPUT_PULLUP);

    // i2s Setup
    auto config = i2s.defaultConfig(TX_MODE);
    config.copyFrom(audio_info);
    config.pin_bck = I2S_BCLK_PIN;
    config.pin_ws = I2S_LRCK_PIN;
    config.pin_data = I2S_DOUT_PIN;
    config.buffer_size = 8192; 
    config.buffer_count = 4;
    
    if (!i2s.begin(config)) {
        Serial.println("I2S Initialization Failed!");
        while (true); // Halt if audio hardware fails
    }

    // Audio Connection
    a2dp_sink.set_stream_reader(processor);
    processor.set_output(i2s);

    // Start Bluetooth
    Serial.println("Starting Bluetooth A2DP Sink...");
    a2dp_sink.start("Ultrasonic_Speaker");
    Serial.printf("System Ready. Volume: %d/%d\n", volume_step, MAX_VOLUME_STEP);
}

// Main Loop
void loop() {
    // buttons for control
    handleButton(btn_vol_up);
    handleButton(btn_vol_down);
    handleButton(btn_play);

    // led Logic
    if (a2dp_sink.is_connected()) {
        digitalWrite(EXT_PWR_LED_PIN, HIGH);
    } else {
        digitalWrite(EXT_PWR_LED_PIN, LOW);
    }

    if (millis() - last_audio_time < 150) {
        digitalWrite(EXT_AUDIO_LED_PIN, HIGH);
    } else {
        digitalWrite(EXT_AUDIO_LED_PIN, LOW);
    }

    delay(10); // yield to freeRTOS here
}

// Button Action Controls
void handleButton(Button &btn) {
    bool reading = digitalRead(btn.pin); 

    if (reading == LOW && (millis() - btn.lastDebounceTime) > 50) {
        btn.lastDebounceTime = millis();
        
        if (!btn.isPressed) {
            btn.isPressed = true;
            btn.pressStartTime = millis();
            btn.longPressHandled = false;
        } else {
            btn.isPressed = false;
            if (!btn.longPressHandled && (millis() - btn.pressStartTime < 800)) {
                if (btn.shortPressAction) btn.shortPressAction();
            }
        }
    }

    if (btn.isPressed && !btn.longPressHandled && (millis() - btn.pressStartTime > 800)) {
        if (btn.longPressAction) btn.longPressAction();
        btn.longPressHandled = true;
    }
}

void volumeUp() {
    if (volume_step < MAX_VOLUME_STEP) {
        volume_step++;
        Serial.printf("Volume: %d/%d\n", volume_step, MAX_VOLUME_STEP);
    }
}

void volumeDown() {
    if (volume_step > 0) {
        volume_step--;
        Serial.printf("Volume: %d/%d\n", volume_step, MAX_VOLUME_STEP);
    }
}

void togglePlayPause() {
    Serial.println("Play/Pause");
    if (a2dp_sink.is_playing()) a2dp_sink.pause();
    else a2dp_sink.play();
}

void nextTrack() {
    Serial.println("Next Track");
    a2dp_sink.next();
}

void previousTrack() {
    Serial.println("Previous Track");
    a2dp_sink.previous();
}
