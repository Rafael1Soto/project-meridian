#pragma once

#include "../core/math_types.hpp"
#include "../core/noise.hpp"
#include "world.hpp"
#include <cmath>
#include <string>

namespace meridian {

// Vespera-II Surface — Shackleton-4 Crater Outpost, 3km Electromagnetic Mass-Driver
// & Playable ARV-6 "Pathfinder" 6-Wheel Surface Rover (Doc 04 §5 & Doc 10 §3 Zone 2!)
struct SurfaceState {
    // Deterministic heightfield for Shackleton Crater basin & surrounding basalt rim
    static float sampleHeight(float x, float z) {
        // Gentle crater bowl centered near (0, -20) with dramatic distant crater rim ridge!
        float distFromCenter = std::sqrt(x * x + (z + 20.0f) * (z + 20.0f));
        // Flat landing pad & outpost basin near (10..95, -55..20)
        float outpostFlat = 1.0f - smoothstep(18.0f, 68.0f, std::sqrt((x - 42.0f) * (x - 42.0f) + (z + 26.0f) * (z + 26.0f)));
        // Elevated crater rim wall rising behind the outpost & Mass-Driver ramp
        float rimRise = smoothstep(85.0f, 230.0f, distFromCenter) * 44.0f;
        // Rolling lunar ridges & small craters
        float broad = (noise::fbm2D(x * 0.0085f + 12.0f, z * 0.0085f + 7.0f, 4, 0, 3101u) - 0.5f) * 14.0f;
        float ridge = noise::fbm2D(x * 0.025f, z * 0.025f, 3, 0, 3209u) * 3.8f;
        float fine = (noise::fbm2D(x * 0.09f, z * 0.09f, 2, 0, 3307u) - 0.5f) * 0.65f;

        // Slight foreground hill crest at rover spawn (-18, 22) matching Concept Art 05 vantage!
        float roverKnoll = std::exp(-((x + 16.0f) * (x + 16.0f) + (z - 22.0f) * (z - 22.0f)) / 520.0f) * 4.8f;

        float h = (rimRise + broad + ridge + fine) * (1.0f - outpostFlat * 0.88f) + roverKnoll;
        return h;
    }

    static Vec3 sampleNormal(float x, float z) {
        const float eps = 0.65f;
        float hL = sampleHeight(x - eps, z);
        float hR = sampleHeight(x + eps, z);
        float hD = sampleHeight(x, z - eps);
        float hU = sampleHeight(x, z + eps);
        return Vec3{hL - hR, 2.0f * eps, hD - hU}.normalized();
    }

    // Playable ARV-6 "Pathfinder" 6-Wheel Pressurized Rover
    Vec3 roverPos{-16.0f, 4.8f, 22.0f};
    float roverYaw = -0.72f;   // Facing toward Shackleton-4 domes & Mass-Driver ramp!
    float roverSpeed = 0.0f;
    float steerAngle = 0.0f;
    float wheelSpin = 0.0f;
    bool headlightsOn = true;
    bool chaseCamera = true;   // Toggle chase / cabin view with [V]
    float camYawOffset = 0.42f;
    float camPitch = 0.16f;

    // Planetary Mass-Driver Ore Launcher cycle (fires glowing 16-SCU titanium pod into orbit!)
    float massDriverCycle = 6.2f; // 0..14s cycle; launches violently between 5.5s and 8.5s!
    Vec3 podPos{0, 0, 0};
    bool podLaunching = false;
    float launchFlash = 0.0f;

    // Downed VHI Telemetry Drone Salvage Site (Doc 10 §5 Hour 4.0!)
    Vec3 dronePos{-48.0f, 0.0f, -64.0f};
    bool droneRecovered = false;
    std::string contextPrompt;

    void init() {
        roverPos = {-16.0f, sampleHeight(-16.0f, 22.0f), 22.0f};
        dronePos = {-48.0f, sampleHeight(-48.0f, -64.0f) + 0.8f, -64.0f};
    }

    Quat getRoverOrientation() const {
        Vec3 up = sampleNormal(roverPos.x, roverPos.z);
        Vec3 flatFwd{-std::sin(roverYaw), 0.0f, -std::cos(roverYaw)};
        Vec3 right = flatFwd.cross(up).normalized();
        Vec3 fwd = up.cross(right).normalized();
        return Quat::lookRotation(fwd, up);
    }

    // Mass-Driver rail start & tip in Shackleton-4 surface coordinates (matching Concept Art 05!)
    static Vec3 massDriverStart() { return {-4.0f, sampleHeight(-4.0f, -38.0f) + 2.5f, -38.0f}; }
    static Vec3 massDriverEnd()   { return {102.0f, sampleHeight(102.0f, -124.0f) + 46.0f, -124.0f}; }

    void update(float dt, float throttleIn, float steerIn, bool boost, bool interact,
                float mouseDX, float mouseDY, World& world, bool& outClick) {
        outClick = false;
        contextPrompt.clear();

        // Orbit camera look around ARV-6 rover
        camYawOffset -= mouseDX * 0.0045f;
        camPitch = clamp(camPitch + mouseDY * 0.0040f, -0.15f, 0.78f);

        // Low-G (0.28g) 6-wheel independent suspension kinematics
        float maxSpd = boost ? 24.0f : 14.5f;
        float accel = 18.0f;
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

        // Animated Planetary Mass-Driver Ore Launcher (Doc 10 §3 — launches glowing 16-SCU pod into orbit!)
        massDriverCycle = std::fmod(massDriverCycle + dt, 14.0f);
        Vec3 railA = massDriverStart();
        Vec3 railB = massDriverEnd();
        Vec3 railDir = (railB - railA).normalized();
        if (massDriverCycle >= 5.0f && massDriverCycle <= 9.2f) {
            podLaunching = true;
            float u = (massDriverCycle - 5.0f) / 2.2f; // 0..1 on rail, >1 shooting into orbit!
            float ease = u < 1.0f ? (u * u * u) : (1.0f + (u - 1.0f) * 3.0f);
            podPos = railA + (railB - railA) * ease;
            launchFlash = std::exp(-std::pow((u - 1.0f) * 3.8f, 2.0f));
        } else {
            podLaunching = false;
            podPos = railA + railDir * 6.0f;
            launchFlash = 0.0f;
        }

        // Context prompts: Downed VHI Telemetry Drone & Return-to-Orbit Launch Pad
        float distDrone = (roverPos - dronePos).length();
        float distPad = (roverPos - Vec3{18.0f, sampleHeight(18.0f, -12.0f), -12.0f}).length();
        if (!droneRecovered && distDrone < 18.0f) {
            contextPrompt = "[F] EXTRACT ENCRYPTED VHI TELEMETRY DRONE CORE (+9,500 MC)";
            if (interact) {
                droneRecovered = true;
                world.playerCredits += 9500;
                world.pushComms("SHACKLETON-4 FMC", "VHI telemetry core recovered from Vespera-II canyon! +9,500 MC credited.", {0.34f, 0.92f, 0.56f});
                outClick = true;
            }
        } else if (distPad < 26.0f) {
            contextPrompt = "[L] BOARD CALYPSO & LAUNCH TO VESPERA-II ORBIT  |  [V] ROVER CAM";
        } else {
            contextPrompt = "[WASD] DRIVE ARV-6  |  [L] LAUNCH TO ORBIT  |  [V] CHASE/CABIN CAM";
        }
    }
};

} // namespace meridian
