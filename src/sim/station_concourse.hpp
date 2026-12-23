#pragma once

#include "../core/math_types.hpp"
#include "world.hpp"
#include <cmath>
#include <string>
#include <vector>

namespace meridian {

// Doc 10 §3 & Doc 20: Hireable 0–5 Star NPC Crew Specialists at "The Burnout" Cantina (Port Vesper!)
struct CrewSpecialist {
    int id = 0;
    std::string name;
    std::string role;
    std::string bio;
    int stars = 3;          // 1..5 Star X4-style progression rating
    int hireCostMC = 4500;
    bool hired = false;
    Vec3 stationPos;        // Position inside Port Vesper Concourse / The Burnout Cantina
    float facingYaw = 0.0f;
    Vec3 suitTint = {0.85f, 0.42f, 0.16f};
};

// Walkable Port Vesper Concourse, Drydock Viewing Gallery, Mag-Lev Spine Tram & "The Burnout" Cantina
struct StationConcourseState {
    // Player walking coordinates inside Port Vesper Concourse (Z from -36m to +36m!)
    Vec3 walkPos{-3.4f, 1.72f, 22.0f};
    float walkYaw = 0.14f;
    float walkPitch = -0.04f;

    // Animated Mag-Lev Spine Tram gliding smoothly down the center rail!
    float tramZ = -18.0f;
    float tramDir = 1.0f;
    float weldingSparkTimer = 0.0f;

    // Crew Specialists available in Port Vesper Concourse & "The Burnout" Cantina
    std::vector<CrewSpecialist> crew;
    int focusedCrewId = -1;
    std::string contextPrompt;

    // Aggregate active crew bonuses applied live to player's ship!
    float repairBonusRate() const {
        float r = 0.0f;
        for (const auto& c : crew) if (c.hired && c.role == "CHIEF ENGINEER") r += 12.0f * c.stars;
        return r;
    }
    float coolingBonusMult() const {
        float m = 1.0f;
        for (const auto& c : crew) if (c.hired && c.role == "CHIEF ENGINEER") m += 0.22f;
        return m;
    }
    float weaponCoolingBonus() const {
        float m = 1.0f;
        for (const auto& c : crew) if (c.hired && c.role == "GUNNERY CHIEF") m += 0.25f;
        return m;
    }
    int hiredCount() const {
        int n = 0;
        for (const auto& c : crew) if (c.hired) n++;
        return n;
    }

    void init() {
        walkPos = {-3.4f, 1.72f, 22.0f};
        walkYaw = 0.14f;
        walkPitch = -0.04f;
        tramZ = -4.0f;

        crew = {
            {1, "K. VANCE", "CHIEF ENGINEER",
             "Ex-Foundry-09 P-Grid tech. Auto-repairs hull & boosts coolant loops by +22%.",
             4, 6500, false, {5.6f, 0.0f, 12.0f}, -1.55f, {0.86f, 0.36f, 0.14f}},
            {2, "M. ORLOV", "GUNNERY CHIEF",
             "Former TOD Broadsword turret lead. Cuts weapon heat & cycle cooldown by 25%.",
             3, 5200, false, {5.6f, 0.0f, 4.5f}, -1.60f, {0.22f, 0.34f, 0.48f}},
            {3, "S. CHEN", "EW / SENSOR OFFICER",
             "Solstice stealth signals veteran. Sharpens passive IR/EM tracking & lock range.",
             5, 9200, false, {-6.2f, 0.0f, 6.0f}, 1.45f, {0.34f, 0.44f, 0.36f}},
            {4, "R. KOWALSKI", "QUARTERMASTER",
             "FMC dock logistics boss. Streamlines SCU market transfers & fleet payroll.",
             3, 4400, false, {5.4f, 0.0f, -8.0f}, -1.40f, {0.82f, 0.64f, 0.16f}}
        };
    }

    void update(float dt, float moveFwd, float moveRight, bool sprint, bool interact,
                float mouseDX, float mouseDY, World& world, bool& outClick, bool& outBoardShip,
                int* outOpenUiRequest = nullptr) {
        outClick = false;
        outBoardShip = false;
        if (outOpenUiRequest) *outOpenUiRequest = 0;
        contextPrompt.clear();
        focusedCrewId = -1;

        // First-person walking look inside Port Vesper Concourse
        walkYaw -= mouseDX * 0.0038f;
        walkPitch = clamp(walkPitch - mouseDY * 0.0038f, -1.05f, 1.05f);

        Vec3 fwd{-std::sin(walkYaw), 0.0f, -std::cos(walkYaw)};
        Vec3 right{std::cos(walkYaw), 0.0f, -std::sin(walkYaw)};
        float spd = sprint ? 6.8f : 4.2f;
        walkPos += (fwd * moveFwd + right * moveRight) * (spd * dt);

        // Keep player on the walkable catwalks, Drydock Viewing Gallery, Hydroponics & Burnout deck!
        walkPos.x = clamp(walkPos.x, -8.4f, 7.6f);
        walkPos.z = clamp(walkPos.z, -28.0f, 28.0f);
        walkPos.y = 1.72f + std::sin(world.simTime * 7.5) * (std::fabs(moveFwd) + std::fabs(moveRight) > 0.1f ? 0.032f : 0.0f);

        // Glide animated Mag-Lev Spine Tram down center rails
        tramZ += tramDir * 9.5f * dt;
        if (tramZ > 26.0f) tramDir = -1.0f;
        if (tramZ < -26.0f) tramDir = 1.0f;

        // Check proximity to NPC Crew Specialists in "The Burnout" Cantina & Concourse
        float bestD = 4.2f;
        for (auto& c : crew) {
            float d = std::sqrt((walkPos.x - c.stationPos.x) * (walkPos.x - c.stationPos.x) +
                                (walkPos.z - c.stationPos.z) * (walkPos.z - c.stationPos.z));
            if (d < bestD) {
                bestD = d;
                focusedCrewId = c.id;
            }
        }

        auto distXZ = [&](float kx, float kz) {
            return std::sqrt((walkPos.x - kx) * (walkPos.x - kx) + (walkPos.z - kz) * (walkPos.z - kz));
        };

        if (focusedCrewId >= 0) {
            for (auto& c : crew) {
                if (c.id == focusedCrewId) {
                    std::string starsStr(c.stars, '*');
                    if (c.hired) {
                        contextPrompt = c.name + " [" + c.role + " " + starsStr + "] — ACTIVE ON YOUR SHIP ROSTER";
                    } else {
                        contextPrompt = "[F] HIRE " + c.name + " (" + c.role + " " + starsStr + ") — " + std::to_string(c.hireCostMC) + " MC";
                        if (interact) {
                            if (world.playerCredits >= c.hireCostMC) {
                                world.playerCredits -= c.hireCostMC;
                                c.hired = true;
                                world.pushComms("THE BURNOUT", "Hired " + c.name + " (" + c.role + ", " + std::to_string(c.stars) + "-Star). Reporting to flight deck!", {0.34f, 0.92f, 0.56f});
                                outClick = true;
                            } else {
                                world.pushComms("THE BURNOUT", "Insufficient credits to hire " + c.name + " (" + std::to_string(c.hireCostMC) + " MC needed).", {0.98f, 0.42f, 0.18f});
                                outClick = true;
                            }
                        }
                    }
                    break;
                }
            }
        } else if (distXZ(-4.8f, -6.5f) < 3.4f) {
            contextPrompt = "[F] PORT VESPER MARKET TERMINAL — LEGAL & COMMODITY EXCHANGE";
            if (interact) { if (outOpenUiRequest) *outOpenUiRequest = 1; outClick = true; }
        } else if (distXZ(4.8f, -14.5f) < 3.4f) {
            contextPrompt = "[F] FACTION REP & BOUNTY DESK — STANDINGS / CRIMESTAT CLEARANCE";
            if (interact) { if (outOpenUiRequest) *outOpenUiRequest = 2; outClick = true; }
        } else if (distXZ(5.0f, 2.5f) < 3.4f) {
            contextPrompt = "[F] MOD-18 FIELD BENCH — INSTALL REFITS & SANITIZE KESTREL CORES";
            if (interact) { if (outOpenUiRequest) *outOpenUiRequest = 3; outClick = true; }
        } else if (walkPos.z > 21.0f) {
            contextPrompt = "[F] RETURN THROUGH UDC-4 AIRLOCK TO YOUR SHIP  |  [M] MARKET";
            if (interact) {
                outBoardShip = true;
                outClick = true;
            }
        } else if (walkPos.x < -5.2f) {
            contextPrompt = "DRYDOCK VIEWING GALLERY — BERTH 01  |  [U] RE-BOARD SHIP";
        } else {
            contextPrompt = "PORT VESPER CONCOURSE  |  KIOSKS: MARKET / REP / MOD-18  |  [U] BOARD SHIP";
        }
    }
};

} // namespace meridian
