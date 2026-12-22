#pragma once

#include "../core/math_types.hpp"
#include "../core/noise.hpp"
#include "galaxy.hpp"
#include "world.hpp"
#include <cmath>
#include <string>

namespace meridian {

// Multi-Biome Planetary Surface Exploration, Mass-Driver Outpost & Playable ARV-6 Rover (Docs 04, 10, 21)
struct SurfaceState {
    PlanetaryBiome activeBiome = PlanetaryBiome::AirlessRegolith;
    std::string planetLabel = "VESPERA-II (SHACKLETON-4)";

    static float sampleHeight(float x, float z) {
        float distFromCenter = std::sqrt(x * x + (z + 20.0f) * (z + 20.0f));
        float outpostFlat = 1.0f - smoothstep(18.0f, 68.0f, std::sqrt((x - 42.0f) * (x - 42.0f) + (z + 26.0f) * (z + 26.0f)));
        float rimRise = smoothstep(85.0f, 230.0f, distFromCenter) * 44.0f;
        float broad = (noise::fbm2D(x * 0.0085f + 12.0f, z * 0.0085f + 7.0f, 4, 0, 3101u) - 0.5f) * 14.0f;
        float ridge = noise::fbm2D(x * 0.025f, z * 0.025f, 3, 0, 3209u) * 3.8f;
        float fine = (noise::fbm2D(x * 0.09f, z * 0.09f, 2, 0, 3307u) - 0.5f) * 0.65f;
        float roverKnoll = std::exp(-((x + 16.0f) * (x + 16.0f) + (z - 22.0f) * (z - 22.0f)) / 520.0f) * 4.8f;
        return (rimRise + broad + ridge + fine) * (1.0f - outpostFlat * 0.88f) + roverKnoll;
    }

    static Vec3 sampleNormal(float x, float z) {
        const float eps = 0.65f;
        float hL = sampleHeight(x - eps, z);
        float hR = sampleHeight(x + eps, z);
        float hD = sampleHeight(x, z - eps);
        float hU = sampleHeight(x, z + eps);
        return Vec3{hL - hR, 2.0f * eps, hD - hU}.normalized();
    }

    Vec3 roverPos{-16.0f, 4.8f, 22.0f};
    float roverYaw = -0.72f;
    float roverSpeed = 0.0f;
    float steerAngle = 0.0f;
    float wheelSpin = 0.0f;
    bool headlightsOn = true;
    bool chaseCamera = true;
    float camYawOffset = 0.42f;
    float camPitch = 0.16f;

    // Planetary Mass-Driver Ore Launcher cycle
    float massDriverCycle = 6.2f;
    Vec3 podPos{0, 0, 0};
    bool podLaunching = false;
    float launchFlash = 0.0f;

    // Surface POI Salvage Site (Drone / Rare Modding Core)
    Vec3 dronePos{-48.0f, 0.0f, -64.0f};
    bool droneRecovered = false;
    std::string contextPrompt;
    std::string hazardWarning;

    void init(PlanetaryBiome biome = PlanetaryBiome::AirlessRegolith, const std::string& label = "VESPERA-II (SHACKLETON-4)") {
        activeBiome = biome;
        planetLabel = label;
        roverPos = {-16.0f, sampleHeight(-16.0f, 22.0f), 22.0f};
        dronePos = {-48.0f, sampleHeight(-48.0f, -64.0f) + 0.8f, -64.0f};
        droneRecovered = false;
    }

    Quat getRoverOrientation() const {
        Vec3 up = sampleNormal(roverPos.x, roverPos.z);
        Vec3 flatFwd{-std::sin(roverYaw), 0.0f, -std::cos(roverYaw)};
        Vec3 right = flatFwd.cross(up).normalized();
        Vec3 fwd = up.cross(right).normalized();
        return Quat::lookRotation(fwd, up);
    }

    static Vec3 massDriverStart() { return {-4.0f, sampleHeight(-4.0f, -38.0f) + 2.5f, -38.0f}; }
    static Vec3 massDriverEnd()   { return {102.0f, sampleHeight(102.0f, -124.0f) + 46.0f, -124.0f}; }

    void update(float dt, float throttleIn, float steerIn, bool boost, bool interact,
                float mouseDX, float mouseDY, World& world, bool& outClick) {
        outClick = false;
        contextPrompt.clear();
        hazardWarning.clear();

        const auto env = getBiomeEnv(activeBiome);
        if (env.surfaceTempC > 150.0f) hazardWarning = "THERMAL HAZARD: +310 C SULFUR ATMOSPHERE";
        else if (env.surfaceTempC < -160.0f) hazardWarning = "CRYO HAZARD: -195 C NITROGEN GEYSERS";
        else if (env.radiationMSv > 500.0f) hazardWarning = "RADIATION HAZARD: 920 mSv CASCADE FLUX";

        camYawOffset -= mouseDX * 0.0045f;
        camPitch = clamp(camPitch + mouseDY * 0.0040f, -0.15f, 0.78f);

        float gravGrip = clamp(0.75f + env.gravityG * 0.45f, 0.85f, 1.25f);
        float maxSpd = (boost ? 24.0f : 14.5f) * gravGrip;
        float accel = 18.0f * gravGrip;
        if (std::fabs(throttleIn) > 0.05f) {
            roverSpeed = clamp(roverSpeed + throttleIn * accel * dt, -8.0f, maxSpd);
        } else {
            roverSpeed *= std::max(0.0f, 1.0f - 2.6f * dt);
        }

        steerAngle = lerp(steerAngle, steerIn * 0.55f, clamp(dt * 8.0f, 0.0f, 1.0f));
        if (std::fabs(roverSpeed) > 0.15f) {
            float dirSign = (roverSpeed >= 0.0f) ? 1.0f : -1.0f;
            roverYaw -= steerAngle * (std::fabs(roverSpeed) * 0.11f) * dirSign * dt;
        }

        Vec3 fwd{-std::sin(roverYaw), 0.0f, -std::cos(roverYaw)};
        roverPos.x = clamp(roverPos.x + fwd.x * roverSpeed * dt, -155.0f, 155.0f);
        roverPos.z = clamp(roverPos.z + fwd.z * roverSpeed * dt, -155.0f, 145.0f);
        roverPos.y = sampleHeight(roverPos.x, roverPos.z);
        wheelSpin += (roverSpeed / 1.05f) * dt;

        // Animated Planetary Mass-Driver Ore Launcher
        massDriverCycle = std::fmod(massDriverCycle + dt, 14.0f);
        Vec3 railA = massDriverStart();
        Vec3 railB = massDriverEnd();
        Vec3 railDir = (railB - railA).normalized();
        if (massDriverCycle >= 5.0f && massDriverCycle <= 9.2f) {
            podLaunching = true;
            float u = (massDriverCycle - 5.0f) / 2.2f;
            float ease = u < 1.0f ? (u * u * u) : (1.0f + (u - 1.0f) * 3.0f);
            podPos = railA + (railB - railA) * ease;
            launchFlash = std::exp(-std::pow((u - 1.0f) * 3.8f, 2.0f));
        } else {
            podLaunching = false;
            podPos = railA + railDir * 6.0f;
            launchFlash = 0.0f;
        }

        float distDrone = (roverPos - dronePos).length();
        float distPad = (roverPos - Vec3{18.0f, sampleHeight(18.0f, -12.0f), -12.0f}).length();
        if (!droneRecovered && distDrone < 18.0f) {
            contextPrompt = "[F] EXTRACT ENCRYPTED SURFACE TELEMETRY & MOD SALVAGE (+12,000 MC)";
            if (interact) {
                droneRecovered = true;
                world.playerCredits += 12000;
                int modIdx = 14 + (static_cast<int>(activeBiome) % 5);
                world.playerCargo[modIdx]++;
                world.pushComms("SURFACE OPS", "Recovered telemetry core + 1x " + std::string(commodityName(modIdx)) + " (+12,000 MC)!", {0.34f, 0.92f, 0.56f});
                outClick = true;
            }
        } else if (distPad < 26.0f) {
            contextPrompt = "[L] BOARD SHIP & LAUNCH TO ORBIT  |  [V] ROVER CAM";
        } else {
            contextPrompt = "[WASD] DRIVE ARV-6  |  [L] LAUNCH TO ORBIT  |  [V] CHASE/CABIN CAM";
        }
    }
};

} // namespace meridian
