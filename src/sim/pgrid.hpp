#pragma once

#include "../core/math_types.hpp"
#include <array>
#include <cmath>
#include <string>

namespace meridian {

// Doc 14 §1: Solo Pilot P-Grid EMCON Presets
enum class EmconPreset {
    FullBurn = 0,      // 100% reactor, shields active, radiators open, active radar
    LowObservable = 1, // 45% reactor, passive ESM only, 25% shields
    SilentRunning = 2  // Aux battery, shields off, radiator louvers slammed shut
};

// Doc 03 §3: P-Grid Topological Network (Power, Coolant, Data, Atmosphere)
struct PGridState {
    // 3-Axis Power Triangle (Drive / Weapons / Shields, sum = 1.0)
    float powerDrive = 0.34f;
    float powerWeapons = 0.33f;
    float powerShields = 0.33f;

    // Reactor & Busbars
    float reactorOutputPct = 100.0f; // 15% (idle) to 135% (overdrive)
    float maxReactorMW = 42.0f;
    float currentDrawMW = 24.0f;
    float batteryCharge = 1.0f;      // 0..1

    // Thermodynamics & Silent Running (Doc 03 §3.2 & Doc 14 §2)
    bool radiatorLouversOpen = true;
    bool activeRadar = true;
    bool shieldsEnabled = true;
    bool gravPlatingActive = true;
    bool floodlightsOn = true;
    bool emergencyRedAlert = false;

    float coolantTempK = 312.0f;     // Nominal ~295-330K; cherry-red radiators > 520K; SCRAM > 820K
    float heatSinkSaturation = 0.18f; // 0..1 (when louvers closed, climbs to 1.0 -> forced vent flare)
    float thermalVentFlare = 0.0f;    // 0..1 bursts when forced vent triggers
    float radiatorGlow = 0.22f;       // 0..1 drives cherry-red emissive shader

    // Physical Circuit Breakers (interactive in walkable P-Grid engineering corridor!)
    struct Breaker {
        std::string name;
        bool closed = true; // true = power flowing, false = tripped/open
        bool blown = false; // requires manual reset / repair
        float loadMW = 0.0f;
    };
    std::array<Breaker, 6> breakers = {{
        {"MAIN DRIVE BUS", true, false, 12.0f},
        {"SHIELD EMITTERS", true, false, 9.0f},
        {"WEAPONS CAPACITOR", true, false, 8.0f},
        {"CRYO COOLANT PUMP", true, false, 4.0f},
        {"GRAV-PLATING DECK", true, false, 2.5f},
        {"AVIONICS / RADAR", true, false, 2.0f}
    }};

    // Pressurization per compartment (Bar) — Doc 07 UI_Concept_02
    float flightDeckBar = 1.01f;
    float engineeringBar = 1.01f;
    float airlockBar = 1.01f; // Cycles to 0.00 BAR (VAC) when opening to EVA

    // 3-Axis Detection Signatures (Doc 14 §1)
    float sigIR = 48.0f; // Infrared MW equivalent
    float sigEM = 35.0f; // Electromagnetic RF leakage
    float sigCS = 24.0f; // Radar Cross-Section m^2
    EmconPreset emcon = EmconPreset::FullBurn;

    void applyPreset(EmconPreset preset) {
        emcon = preset;
        if (preset == EmconPreset::FullBurn) {
            reactorOutputPct = 100.0f;
            radiatorLouversOpen = true;
            activeRadar = true;
            shieldsEnabled = true;
            breakers[1].closed = true;
            breakers[5].closed = true;
        } else if (preset == EmconPreset::LowObservable) {
            reactorOutputPct = 50.0f;
            radiatorLouversOpen = true;
            activeRadar = false;
            shieldsEnabled = true;
            breakers[1].closed = true;
            breakers[5].closed = true;
        } else {
            reactorOutputPct = 20.0f;
            radiatorLouversOpen = false;
            activeRadar = false;
            shieldsEnabled = false;
            breakers[1].closed = false;
        }
    }

    void setPowerBias(float drive, float weapons, float shields) {
        float s = std::max(0.001f, drive + weapons + shields);
        powerDrive = drive / s;
        powerWeapons = weapons / s;
        powerShields = shields / s;
    }

    void update(float dt, float thrustFactor, float weaponHeatImpulse, float ambientSolarHeat, float hullBaseCS) {
        // Compute effective MW draw
        float driveMW = breakers[0].closed ? (4.0f + 18.0f * thrustFactor * (0.5f + powerDrive)) : 0.0f;
        float shieldMW = (breakers[1].closed && shieldsEnabled) ? (8.0f * (0.5f + powerShields)) : 0.0f;
        float wepMW = breakers[2].closed ? (3.0f + 10.0f * powerWeapons) : 0.0f;
        float coolMW = breakers[3].closed ? 4.0f : 0.0f;
        float gravMW = (breakers[4].closed && gravPlatingActive) ? 2.5f : 0.0f;
        float avioMW = breakers[5].closed ? (activeRadar ? 3.5f : 1.0f) : 0.0f;

        breakers[0].loadMW = driveMW;
        breakers[1].loadMW = shieldMW;
        breakers[2].loadMW = wepMW;
        breakers[3].loadMW = coolMW;
        breakers[4].loadMW = gravMW;
        breakers[5].loadMW = avioMW;

        currentDrawMW = driveMW + shieldMW + wepMW + coolMW + gravMW + avioMW;
        float heatGen = (currentDrawMW * 0.65f + weaponHeatImpulse * 65.0f + ambientSolarHeat * 25.0f)
                        * (reactorOutputPct / 100.0f);

        float coolingCapacity = 0.0f;
        if (radiatorLouversOpen && breakers[3].closed) {
            coolingCapacity = 28.0f + std::max(0.0f, (coolantTempK - 290.0f) * 0.12f);
            heatSinkSaturation = std::max(0.0f, heatSinkSaturation - dt * 0.08f);
        } else {
            // Silent running: trap waste heat in phase-change heat sinks
            coolingCapacity = 2.5f;
            float sinkFillRate = (heatGen * 0.0085f + 0.006f) * dt;
            heatSinkSaturation = clamp(heatSinkSaturation + sinkFillRate, 0.0f, 1.0f);
            if (heatSinkSaturation >= 0.995f) {
                // Forced thermal safety vent flare! (Doc 14 §2)
                radiatorLouversOpen = true;
                thermalVentFlare = 1.0f;
                emcon = EmconPreset::LowObservable;
            }
        }

        if (thermalVentFlare > 0.0f) {
            thermalVentFlare = std::max(0.0f, thermalVentFlare - dt * 0.14f);
            heatSinkSaturation = std::max(0.0f, heatSinkSaturation - dt * 0.35f);
        }

        float netHeat = heatGen - coolingCapacity;
        coolantTempK = clamp(coolantTempK + netHeat * dt * 1.45f, 220.0f, 890.0f);

        // Radiator visual glow (dull cherry red at 420K -> bright incandescent amber at 780K)
        float targetGlow = radiatorLouversOpen ? smoothstep(320.0f, 760.0f, coolantTempK) : 0.03f;
        radiatorGlow = lerp(radiatorGlow, targetGlow, clamp(dt * 3.0f, 0.0f, 1.0f));

        // Signatures (Doc 14 §1)
        float irFromRadiators = radiatorLouversOpen ? (10.0f + std::max(0.0f, coolantTempK - 260.0f) * 0.22f) : 2.5f;
        float irFromThrusters = thrustFactor * 65.0f;
        float irFromVent = thermalVentFlare * 260.0f;
        sigIR = irFromRadiators + irFromThrusters + irFromVent;

        float emShields = (shieldsEnabled && breakers[1].closed) ? 28.0f : 0.0f;
        float emRadar = (activeRadar && breakers[5].closed) ? 45.0f : 2.0f;
        float emBus = currentDrawMW * 0.45f; // MMC unshielded busbars bleed some EM
        sigEM = emShields + emRadar + emBus;

        sigCS = hullBaseCS * (radiatorLouversOpen ? 1.25f : 0.85f);

        // Battery drain if reactor < draw
        float availMW = maxReactorMW * (reactorOutputPct / 100.0f);
        if (currentDrawMW > availMW) {
            batteryCharge = std::max(0.0f, batteryCharge - (currentDrawMW - availMW) * 0.005f * dt);
        } else {
            batteryCharge = std::min(1.0f, batteryCharge + (availMW - currentDrawMW) * 0.008f * dt);
        }

        emergencyRedAlert = (coolantTempK > 680.0f) || (flightDeckBar < 0.4f);
    }
};

} // namespace meridian
