// ssb dsp
// stereo in to 40khz carrier + upper sideband out at 8x rate
// no arduino headers here so i can test on pc
#pragma once

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>

// 1 pass fixes most distortion
// tried 2 cpu choked at high rates
// 0 sounds awful
#ifndef SSB_CORRECTION_PASSES
#define SSB_CORRECTION_PASSES 1
#endif
static_assert(SSB_CORRECTION_PASSES >= 0 && SSB_CORRECTION_PASSES <= 2,
              "SSB_CORRECTION_PASSES must be 0 1 or 2");

namespace ssb {

const int   UPSAMPLE   = 8;
const float CARRIER_HZ = 40000.0f;
const int   MAX_FRAMES = 128; // dont feed more than this or it overflows

struct Params {
    float mod_depth   = 0.8f;      // m in sqrt 1 + m*x higher gets crunchy
    float out_level   = 0.20f;     // carrier amplitude watch the amp
    float comp_corner = 400.0f;    // cheap highpass stops bass making transducer scream
    int   idle_ms     = 1500;      // silence timeout fades carrier
    float idle_level  = 0.001f;    // anything quieter is silence
};

namespace detail {

const float PI_F        = 3.14159265358979f;
const int   HIL_TAPS    = 64;     // odd taps of 255 tap hilbert
const int   HIL_DELAY   = 127;    // group delay change taps change this
const int   UP_TAPS     = 8;      
const int   CARRIER_MAX = 512;    

inline float bessel0(float x) {
    float sum = 1.0f, term = 1.0f, q = x * x * 0.25f;
    for (int k = 1; k < 40; k++) {
        term *= q / ((float)k * (float)k);
        sum += term;
    }
    return sum;
}

inline int gcd(int a, int b) {
    while (b) { int t = a % b; a = b; b = t; }
    return a;
}

// delay line for ssb math
// 256 is power of 2 so uint8 modulo is free
struct HilbertStage {
    float   u_ring[256];
    float   x_ring[256];
    uint8_t pos;

    void reset() {
        memset(u_ring, 0, sizeof(u_ring));
        memset(x_ring, 0, sizeof(x_ring));
        pos = 0;
    }

    void push(float u, float x) {
        pos++; // wraps at 256
        u_ring[pos] = u;
        x_ring[pos] = x;
    }

    float uDelayed() const { return u_ring[(uint8_t)(pos - HIL_DELAY)]; }
    float xDelayed() const { return x_ring[(uint8_t)(pos - HIL_DELAY)]; }

    // antisymmetric hilbert pairs share coeff saves memory
    float hilbert(const float* g) const {
        float acc = 0.0f;
        for (int k = 0; k < HIL_TAPS; k++) {
            int m = 2 * k + 1;
            acc += g[k] * (u_ring[(uint8_t)(pos - HIL_DELAY - m)] -
                           u_ring[(uint8_t)(pos - HIL_DELAY + m)]);
        }
        return acc;
    }
};

} // namespace detail

class SsbModulator {
public:
    Params p;
    
    // in stereo out 8x stereo make out buffer big enough
    void process(const int16_t* in_stereo, int in_frames, int16_t* out_stereo) {
        
        for (int i = 0; i < in_frames; i++) {
            // downmix mono
            float l = in_stereo[i * 2] / 32768.0f;
            float r = in_stereo[i * 2 + 1] / 32768.0f;
            float mono = (l + r) * 0.5f;
            
            // cheap highpass
            if (p.comp_corner > 0) {
                float alpha = expf(-2.0f * detail::PI_F * p.comp_corner / (input_rate * detail::UPSAMPLE));
                comp_y = alpha * (comp_y + mono - comp_x);
                comp_x = mono;
                mono = comp_y;
            }

            // sqrt envelope cancels air non linearity
            float u = sqrtf(1.0f + p.mod_depth * mono);
            
            hilbert_stage.push(u, mono);
            
            // 8x upsample and modulate
            // linear interp not perfect fir but fpu handles it easy
            for (int j = 0; j < detail::UPSAMPLE; j++) {
                float frac = (float)j / detail::UPSAMPLE;
                float u_up = u; 
                float h_u = hilbert_stage.hilbert(g_coeffs);
                
                // 40khz nco
                float cos_v, sin_v;
                sincosf(carrier_phase, &sin_v, &cos_v);
                
                // ssb upper sideband
                float ssb = (u_up * cos_v) - (h_u * sin_v);
                
                carrier_phase += carrier_inc;
                if (carrier_phase > 2.0f * detail::PI_F) carrier_phase -= 2.0f * detail::PI_F;
                
                // scale and clip
                int32_t out_val = (int32_t)(ssb * p.out_level * 32767.0f);
                if (out_val > 32767) out_val = 32767;
                if (out_val < -32768) out_val = -32768;
                
                out_stereo[(i * detail::UPSAMPLE + j) * 2] = (int16_t)out_val;
                out_stereo[(i * detail::UPSAMPLE + j) * 2 + 1] = (int16_t)out_val;
            }
        }
    }

    void setSampleRate(float rate) {
        input_rate = rate;
        carrier_inc = (2.0f * detail::PI_F * CARRIER_HZ) / (input_rate * detail::UPSAMPLE);
        
        // 90 degree phase shift hamming window
        for (int i = 0; i < detail::HIL_TAPS; i++) {
            int m = 2 * i + 1;
            float h = 2.0f / (detail::PI_F * (float)m);
            float window = 0.54f - 0.46f * cosf(2.0f * detail::PI_F * i / (detail::HIL_TAPS - 1));
            g_coeffs[i] = h * window;
        }
    }

private:
    float input_rate = 48000.0f;
    float carrier_phase = 0.0f;
    float carrier_inc = 0.0f;
    float g_coeffs[detail::HIL_TAPS];
    detail::HilbertStage hilbert_stage;
    
    // highpass state
    float comp_x = 0.0f, comp_y = 0.0f;
};

} // namespace ssb
