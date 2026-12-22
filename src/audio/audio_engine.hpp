#pragma once

#include "../core/math_types.hpp"
#include <SDL2/SDL.h>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace meridian {

// Doc 06 §5: Pure C++20 Procedural Sim-Tactile Acoustic Synthesizer via SDL2 Audio!
// Models structural hull conduction, cold-gas RCS nitrogen bursts, mechanical toggle clicks,
// EVA helmet oxygen hiss, and an adaptive Interstellar-inspired analog modular synth + cello drone.
class AudioEngine {
public:
    SDL_AudioDeviceID dev = 0;
    bool enabled = false;

    std::atomic<float> thrustLevel{0.1f};
    std::atomic<float> rcsBurst{0.0f};
    std::atomic<float> weaponThump{0.0f};
    std::atomic<float> switchClick{0.0f};
    std::atomic<int> isEvaVacuum{0};
    std::atomic<int> redAlert{0};

    void init() {
        SDL_AudioSpec want{}, have{};
        want.freq = 44100;
        want.format = AUDIO_F32SYS;
        want.channels = 2;
        want.samples = 1024;
        want.callback = audioCallback;
        want.userdata = this;

        dev = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
        if (dev != 0) {
            enabled = true;
            SDL_PauseAudioDevice(dev, 0);
        }
    }

    void shutdown() {
        if (dev != 0) {
            SDL_CloseAudioDevice(dev);
            dev = 0;
            enabled = false;
        }
    }

    void triggerWeapon() { weaponThump.store(1.0f); }
    void triggerSwitchClick() { switchClick.store(1.0f); }
    void triggerRcs() { rcsBurst.store(1.0f); }

private:
    double phase = 0.0;
    uint32_t rng = 0x12345678u;
    float lpState = 0.0f;

    float nextNoise() {
        rng = rng * 1664525u + 1013904223u;
        return static_cast<float>(static_cast<int32_t>(rng)) / 2147483648.0f;
    }

    static void audioCallback(void* userdata, Uint8* stream, int len) {
        auto* self = static_cast<AudioEngine*>(userdata);
        float* out = reinterpret_cast<float*>(stream);
        int frames = len / (2 * sizeof(float));
        const double dt = 1.0 / 44100.0;

        float thrust = self->thrustLevel.load();
        float rcs = self->rcsBurst.load();
        float wep = self->weaponThump.load();
        float clk = self->switchClick.load();
        bool eva = (self->isEvaVacuum.load() != 0);
        bool alert = (self->redAlert.load() != 0);

        for (int i = 0; i < frames; ++i) {
            double t = self->phase;
            self->phase += dt;
            float n = self->nextNoise();

            // 1. Adaptive Lydian Analog Modular Pad + Warm Cello Drone (D2=73.4Hz, A2=110Hz, E3=164.8Hz)
            float swell = 0.55f + 0.45f * static_cast<float>(std::sin(t * 0.14));
            float drone = 0.045f * static_cast<float>(std::sin(t * TAU * 73.42))
                        + 0.032f * static_cast<float>(std::sin(t * TAU * 110.00 + 0.4 * std::sin(t * 0.4)))
                        + 0.018f * swell * static_cast<float>(std::sin(t * TAU * 164.81));

            // 2. Structural Hull-Conducted MPD Thruster Sub-Bass Rumble (or EVA O2 Regulator Hiss!)
            self->lpState += (n - self->lpState) * (eva ? 0.08f : 0.035f);
            float engineSnd = eva
                ? (self->lpState * 0.06f * (0.5f + 0.5f * static_cast<float>(std::sin(t * 1.45)))) // Measured EVA breathing/O2
                : (self->lpState * (0.04f + 0.16f * thrust) + 0.035f * thrust * static_cast<float>(std::sin(t * TAU * 54.0)));

            // 3. Cold-Gas Nitrogen RCS Burst ("PSST")
            float rcsSnd = (rcs > 0.005f) ? (n * rcs * 0.12f) : 0.0f;
            rcs *= 0.9992f;

            // 4. Hull-Conducted Autocannon / Railgun Mechanical Thump
            float wepSnd = (wep > 0.005f)
                ? (wep * 0.35f * static_cast<float>(std::sin(t * TAU * (65.0 + 180.0 * wep))) + n * wep * 0.14f)
                : 0.0f;
            wep *= 0.9986f;

            // 5. Heavy Spring-Loaded Mechanical Toggle Switch Click
            float clkSnd = (clk > 0.005f) ? (n * clk * 0.25f) : 0.0f;
            clk *= 0.985f;

            // 6. Subtle Boeing/Apollo Master Alarm Chime during Red Alert
            float alertSnd = alert
                ? (0.06f * static_cast<float>(std::sin(t * TAU * 880.0)) * (std::fmod(t, 0.85) < 0.18 ? 1.0f : 0.0f))
                : 0.0f;

            float sample = clamp(drone + engineSnd + rcsSnd + wepSnd + clkSnd + alertSnd, -0.85f, 0.85f);
            out[i * 2 + 0] = sample;
            out[i * 2 + 1] = sample;
        }

        self->rcsBurst.store(rcs);
        self->weaponThump.store(wep);
        self->switchClick.store(clk);
    }
};

} // namespace meridian
