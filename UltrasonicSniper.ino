// ultrasonic speaker main
// esp32 -> pcm5102a -> tpa3255 -> 40khz array
//
// gotchas i learned
// audio tools header first or a2dp sink wont use it
// i2s needs 384k for 40k carrier else chipmunk speed
// wait for audio before unmuting dac or massive pop

#include "AudioTools.h"
#include "BluetoothA2DPSink.h"
#include <atomic>
#include "ssb_dsp.h"

// pins
#define I2S_BCLK_PIN    26
#define I2S_LRCK_PIN    25
#define I2S_DOUT_PIN    22
#define DAC_UNMUTE_PIN  32      // xsmt high unmutes
#define PWR_LED_PIN     2       // solid when paired
#define AUDIO_LED_PIN   4       // flickers with music
#define BTN_VOL_UP      33
#define BTN_VOL_DOWN    27
#define BTN_PLAY        14

// audio settings
// start low or magic smoke
// resonant tank multiplies this voltage 
// watch scope on series string
const float OUTPUT_LEVEL = 0.20f;

const int MAX_VOLUME_STEP = 16;
const int DEFAULT_VOLUME_STEP = 4; 
const uint32_t DEBOUNCE_MS = 25;
const uint32_t LONG_PRESS_MS = 1000;
const uint32_t DAC_TIMEOUT_MS = 300; 
const float AUDIO_LED_LEVEL = 0.01f; 

// 1 to print dsp load
#define SHOW_LOAD 0 

I2SStream i2s;
BluetoothA2DPSink a2dp_sink;
ssb::SsbModulator dsp;

// stuff shared between bt task and loop
// must be atomic or corrupted
std::atomic<int> pending_rate(0);
std::atomic<uint32_t> last_write_ms(0);
std::atomic<uint32_t> last_audio_ms(0);

int volume_step = DEFAULT_VOLUME_STEP; 

class SsbOutput : public AudioStream {
public:
    void setOutput(Print& out) { p_out = &out; }

    // phone tells us rate here
    void setAudioInfo(AudioInfo info) override {
        AudioStream::setAudioInfo(info);
        pending_rate.store((int)info.sample_rate);
    }

    bool begin() override { return true; }
    void end() override {}

    size_t write(const uint8_t* data, size_t size) override {
        int want = pending_rate.exchange(0);
        if (want > 0 && want != current_rate) switchRate(want);

        last_write_ms.store(millis());
        if (!rate_ok || p_out == nullptr) return size; // throw away audio if not ready

        size_t frames = size / 4; // 16 bit stereo
        size_t done = 0;
        float peak = 0.0f;

        // 128 frames * 8 upsampled * 2 ch * 2 bytes
        // static so stack doesnt blow
        static int16_t out_buf[128 * 8 * 2]; 

        while (done < frames) {
            size_t n = frames - done;
            if (n > ssb::MAX_FRAMES) n = ssb::MAX_FRAMES;

            const int16_t* in_ptr = reinterpret_cast<const int16_t*>(data) + (done * 2);
            
            // throw audio through dsp
            dsp.process(in_ptr, n, out_buf);

            // check peak in cache
            for (size_t i = 0; i < n * 8 * 2; i++) {
                float val = abs(out_buf[i]) / 32768.0f;
                if (val > peak) peak = val;
            }

            // flush to dac
            p_out->write(reinterpret_cast<uint8_t*>(out_buf), n * 8 * 4);
            done += n;
        }

        if (peak > AUDIO_LED_LEVEL) {
            last_audio_ms.store(millis());
        }

        return size;
    }

private:
    Print* p_out = nullptr;
    int current_rate = 0;
    bool rate_ok = false;

    void switchRate(int rate) {
        current_rate = rate;
        rate_ok = true;
        
        // update dsp phase inc
        dsp.setSampleRate((float)rate);
        
        // reconfigure i2s to 8x input rate
        auto config = i2s.defaultConfig(TX_MODE);
        config.sample_rate = rate * 8;
        config.bits_per_sample = 16;
        config.channels = 2;
        config.pin_bck = I2S_BCLK_PIN;
        config.pin_ws = I2S_LRCK_PIN;
        config.pin_data = I2S_DOUT_PIN;
        i2s.begin(config);
    }
};

SsbOutput dsp_out;

// button state machine
// took ages to get long press working without firing short press on release
struct Button {
    uint8_t pin;
    uint32_t lastDebounceTime;
    uint32_t pressStartTime;
    bool isPressed;
    bool longPressHandled;
    void (*shortPressAction)();
    void (*longPressAction)();
};

void volumeUp(); void volumeDown(); void togglePlayPause(); void nextTrack(); void previousTrack();

Button btn_vol_up   = {BTN_VOL_UP, 0, 0, false, false, volumeUp, nextTrack};
Button btn_vol_down = {BTN_VOL_DOWN, 0, 0, false, false, volumeDown, previousTrack};
Button btn_play     = {BTN_PLAY, 0, 0, false, false, togglePlayPause, nullptr};

void setup() {
    Serial.begin(115200);

    // start muted unmute in loop
    pinMode(DAC_UNMUTE_PIN, OUTPUT);
    digitalWrite(DAC_UNMUTE_PIN, LOW);

    pinMode(PWR_LED_PIN, OUTPUT);
    pinMode(AUDIO_LED_PIN, OUTPUT);
    
    pinMode(BTN_VOL_UP, INPUT_PULLUP);
    pinMode(BTN_VOL_DOWN, INPUT_PULLUP);
    pinMode(BTN_PLAY, INPUT_PULLUP);

    // default i2s overwritten by switchRate
    auto config = i2s.defaultConfig(TX_MODE);
    config.pin_bck = I2S_BCLK_PIN;
    config.pin_ws = I2S_LRCK_PIN;
    config.pin_data = I2S_DOUT_PIN;
    i2s.begin(config);

    // wire a2dp through dsp then i2s
    a2dp_sink.set_stream_reader(dsp_out);
    dsp_out.setOutput(i2s);
    
    a2dp_sink.start("Ultrasonic_SSB");
    Serial.println("bluetooth started");
}

void loop() {
    handleButton(btn_vol_up);
    handleButton(btn_vol_down);
    handleButton(btn_play);

    // power led
    if (a2dp_sink.is_connected()) {
        digitalWrite(PWR_LED_PIN, HIGH);
    } else {
        digitalWrite(PWR_LED_PIN, LOW);
    }

    // dac safety only unmute if audio flows
    uint32_t time_since_write = millis() - last_write_ms.load();
    if (a2dp_sink.is_connected() && time_since_write < DAC_TIMEOUT_MS) {
        digitalWrite(DAC_UNMUTE_PIN, HIGH); 
    } else {
        digitalWrite(DAC_UNMUTE_PIN, LOW);  
    }

    // audio led
    uint32_t time_since_audio = millis() - last_audio_ms.load();
    if (time_since_audio < 150) {
        digitalWrite(AUDIO_LED_PIN, HIGH);
    } else {
        digitalWrite(AUDIO_LED_PIN, LOW);
    }

    delay(10);
}

void handleButton(Button &btn) {
    bool reading = digitalRead(btn.pin); 
    uint32_t now = millis();

    if (reading == LOW && (now - btn.lastDebounceTime) > DEBOUNCE_MS) {
        btn.lastDebounceTime = now;
        if (!btn.isPressed) {
            btn.isPressed = true;
            btn.pressStartTime = now;
            btn.longPressHandled = false;
        }
    } else if (reading == HIGH && btn.isPressed) {
        btn.isPressed = false;
        // quick tap fires short action
        if (!btn.longPressHandled && (now - btn.pressStartTime < LONG_PRESS_MS)) {
            if (btn.shortPressAction) btn.shortPressAction();
        }
    }

    // held down fires long action once
    if (btn.isPressed && !btn.longPressHandled && (now - btn.pressStartTime > LONG_PRESS_MS)) {
        if (btn.longPressAction) btn.longPressAction();
        btn.longPressHandled = true;
    }
}

// button actions
void volumeUp() { 
    if (volume_step < MAX_VOLUME_STEP) { 
        volume_step++; 
        // volume actually controlled inside dsp output scaling
        // hook this up multiply output in dsp.process by volume_step/16.0f
        // for now just use phone volume buttons
        Serial.printf("vol: %d\n", volume_step); 
    } 
}

void volumeDown() { 
    if (volume_step > 0) { 
        volume_step--; 
        Serial.printf("vol: %d\n", volume_step); 
    } 
}

void togglePlayPause() { 
    if (a2dp_sink.is_playing()) a2dp_sink.pause(); 
    else a2dp_sink.play(); 
}

void nextTrack() { a2dp_sink.next(); }
void previousTrack() { a2dp_sink.previous(); }
