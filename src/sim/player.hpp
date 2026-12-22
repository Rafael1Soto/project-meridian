#pragma once

#include "../core/math_types.hpp"
#include "pgrid.hpp"
#include "station_concourse.hpp"
#include "surface.hpp"
#include "world.hpp"
#include <algorithm>
#include <cmath>
#include <string>

namespace meridian {

enum class PlayerMode {
    CockpitFlight = 0,   // Seated at 5-panel NASA-punk flight deck (6-DOF Newtonian/Coupled)
    WalkInterior = 1,    // Walking inside 1:1 ship flight deck & aft P-Grid engineering corridor!
    ZeroGEVA = 2,        // Outside in vacuum with Helmet Visor HUD, RCS pack, Mag-Boots & Arc-Torch!
    ExternalOrbit = 3,   // Cinematic external orbit camera around player's spacecraft
    SurfaceRover = 4,    // Vespera-II Shackleton-4 Lunar Surface + Playable ARV-6 6-Wheel Rover!
    StationConcourse = 5 // Walkable Port Vesper Concourse, Drydock Gallery, Mag-Lev Tram & The Burnout!
};

struct PlayerState {
    PlayerMode mode = PlayerMode::CockpitFlight;
    bool mapOpen = false;
    bool helpOpen = false;

    // Player's active spacecraft (64-bit heliocentric coordinates!)
    ShipArchetype shipType = ShipArchetype::Calypso;
    Vec3d shipPos{0.0, 42.0, 260.0};
    Vec3d shipVel{0.0, 0.0, 0.0};
    Quat shipRot = Quat::fromEuler(-0.04f, -0.24f, 0.0f);
    Vec3 angularVel{0.0f, 0.0f, 0.0f};

    bool ifcsCoupled = true; // Coupled IFCS vs Pure Newtonian Decoupled [C]
    float throttle = 0.0f;
    float thrustFactor = 0.0f;
    float hull = 1200.0f;
    float shield = 600.0f;
    float hullDamageVisual = 0.14f; // Drives physicalized scorch/impact crater shader
    float hullWeldVisual = 0.18f;   // Drives unprimed zinc-chromate EVA field weld patches
    float weaponCooldown = 0.0f;
    float damageFlash = 0.0f;
    bool miningLaserActive = false;
    Vec3d miningBeamHitPos{0, 0, 0};
    bool miningBeamHit = false;
    bool dockedAtStation = false;
    int dockedStationId = -1;

    // Slip-Drive Inter-Zone Fast Transit (Doc 03 §4.2)
    bool slipActive = false;
    int slipTargetZoneId = 2;
    float slipProgress = 0.0f;
    Vec3d slipStartPos;
    Vec3d slipEndPos;

    // Walkable Interior Local Physics Grid Coordinates (Doc 08 §1.2)
    Vec3 localPos{0.0f, -0.10f, 1.35f};
    float localYaw = 0.0f;
    float localPitch = 0.0f;
    int focusedBreakerIdx = -1;
    bool nearAirlock = false;
    bool nearPilotSeat = false;
    std::string contextPrompt;

    // Zero-G EVA State (Doc 04 §2)
    Vec3d evaPos{0.0, 42.0, 275.0};
    Vec3d evaVel{0.0, 0.0, 0.0};
    Quat evaRot = Quat::identity();
    float suitO2 = 0.94f;
    float suitBattery = 0.88f;
    float suitTempC = 21.0f;
    bool magBootsLocked = false;
    bool arcTorchActive = false;
    Vec3d arcTorchHitPos{0, 0, 0};
    bool arcTorchHit = false;
    int evaAmmo = 30;
    int evaAmmoReserve = 120;

    // External Orbit Camera
    float orbitYaw = 0.62f;
    float orbitPitch = 0.24f;
    float orbitDist = 36.0f;

    // Cockpit Freelook offset
    float lookYaw = 0.0f;
    float lookPitch = 0.0f;

    PGridState pgrid;
    SurfaceState surface;
    StationConcourseState concourse;

    void initSubsystems() {
        surface.init();
        concourse.init();
    }

    void switchShip(ShipArchetype nextArch) {
        shipType = nextArch;
        const auto& sp = getShipSpec(nextArch);
        hull = sp.maxHull;
        shield = sp.maxShield;
        hullDamageVisual = 0.08f;
    }

    void toggleSurfaceLanding(World& world) {
        if (mode == PlayerMode::SurfaceRover) {
            mode = PlayerMode::CockpitFlight;
            world.playerActiveZone = 2;
            shipPos = {18.0, 48.0, -245.0};
            shipVel = {0, 0, 0};
            world.pushComms("SHACKLETON-4 ATC", "Orbital ascent nominal. Welcome back to Vespera-II low orbit.", {0.35f, 0.88f, 0.96f});
        } else {
            mode = PlayerMode::SurfaceRover;
            world.playerActiveZone = 2;
            dockedAtStation = false;
            surface.init();
            world.pushComms("SHACKLETON-4 ATC", "Touchdown confirmed at Shackleton Crater! ARV-6 Pathfinder deployed.", {0.98f, 0.72f, 0.24f});
        }
    }

    void toggleStationConcourse(World& world) {
        if (mode == PlayerMode::StationConcourse) {
            mode = PlayerMode::CockpitFlight;
            world.pushComms("PORT VESPER ATC", "UDC-4 airlock sealed. Flight deck pre-flight ready.", {0.35f, 0.88f, 0.96f});
        } else {
            mode = PlayerMode::StationConcourse;
            dockedAtStation = true;
            dockedStationId = 1;
            concourse.walkPos = {-4.2f, 1.72f, 19.0f};
            concourse.walkYaw = 0.20f;
            concourse.walkPitch = -0.02f;
            world.pushComms("PORT VESPER", "Welcome aboard Concourse Spine Alpha. Visit The Burnout east deck to hire crew.", {0.34f, 0.92f, 0.56f});
        }
    }

    void startSlipJump(const World& world, int zoneId) {
        if (zoneId < 1 || zoneId > static_cast<int>(world.zones.size())) return;
        const auto& z = world.zones[zoneId - 1];
        slipTargetZoneId = zoneId;
        slipStartPos = shipPos;
        if (zoneId == 2) slipEndPos = Vec3d{0.0, 42.0, 260.0};
        else if (zoneId == 6) slipEndPos = z.anchorPos + Vec3d{-140.0, 80.0, 220.0};
        else slipEndPos = z.anchorPos + Vec3d{0.0, 45.0, 240.0};
        slipProgress = 0.0f;
        slipActive = true;
        dockedAtStation = false;
        dockedStationId = -1;
        if (mode != PlayerMode::CockpitFlight && mode != PlayerMode::ExternalOrbit) {
            mode = PlayerMode::CockpitFlight;
        }
    }

    // World-space camera pose (64-bit eye pos + 32-bit orientation)
    void getCameraPose(Vec3d& outEyeWorld, Quat& outCamRot) const {
        if (mode == PlayerMode::CockpitFlight) {
            Vec3 eyeLocal{0.0f, 0.02f, -0.05f};
            outEyeWorld = shipPos + Vec3d(shipRot.rotate(eyeLocal));
            Quat lookQ = Quat::fromEuler(lookPitch, lookYaw, 0.0f);
            outCamRot = (shipRot * lookQ).normalized();
        } else if (mode == PlayerMode::WalkInterior) {
            outEyeWorld = shipPos + Vec3d(shipRot.rotate(localPos));
            Quat lookQ = Quat::fromEuler(localPitch, localYaw, 0.0f);
            outCamRot = (shipRot * lookQ).normalized();
        } else if (mode == PlayerMode::ZeroGEVA) {
            outEyeWorld = evaPos;
            outCamRot = evaRot;
        } else if (mode == PlayerMode::SurfaceRover) {
            Quat rRot = surface.getRoverOrientation();
            if (surface.chaseCamera) {
                float totalYaw = surface.roverYaw + surface.camYawOffset;
                float cp = std::cos(surface.camPitch), sp = std::sin(surface.camPitch);
                Vec3 camOff{std::sin(totalYaw) * cp * 12.5f, 3.1f + sp * 11.5f, std::cos(totalYaw) * cp * 12.5f};
                Vec3 eye = surface.roverPos + camOff;
                float minGround = SurfaceState::sampleHeight(eye.x, eye.z) + 1.4f;
                if (eye.y < minGround) eye.y = minGround;
                outEyeWorld = Vec3d(eye);
                Vec3 lookTgt = surface.roverPos + Vec3{0.0f, 2.3f, 0.0f} + rRot.forward() * 6.0f;
                outCamRot = Quat::lookRotation((lookTgt - eye).normalized(), {0, 1, 0});
            } else {
                Vec3 eye = surface.roverPos + rRot.rotate({0.0f, 2.35f, -1.6f});
                outEyeWorld = Vec3d(eye);
                outCamRot = (rRot * Quat::fromEuler(-0.04f, 0.0f, 0.0f)).normalized();
            }
        } else if (mode == PlayerMode::StationConcourse) {
            outEyeWorld = Vec3d(concourse.walkPos);
            outCamRot = Quat::fromEuler(concourse.walkPitch, concourse.walkYaw, 0.0f);
        } else {
            float cp = std::cos(orbitPitch), sp = std::sin(orbitPitch);
            Vec3 offsetLocal{
                std::sin(orbitYaw) * cp * orbitDist,
                sp * orbitDist,
                std::cos(orbitYaw) * cp * orbitDist
            };
            Vec3 offsetWorld = shipRot.rotate(offsetLocal);
            outEyeWorld = shipPos + Vec3d(offsetWorld);
            Vec3 fwd = (Vec3(0, 0, 0) - offsetWorld).normalized();
            outCamRot = Quat::lookRotation(fwd, shipRot.up());
        }
    }

    void toggleStandUpOrSit() {
        if (mode == PlayerMode::CockpitFlight) {
            mode = PlayerMode::WalkInterior;
            localPos = {0.0f, -0.08f, 1.45f};
            localYaw = PIf; // Face aft down the P-Grid corridor!
            localPitch = -0.05f;
        } else if (mode == PlayerMode::WalkInterior) {
            mode = PlayerMode::CockpitFlight;
            lookYaw = 0.0f;
            lookPitch = 0.0f;
        } else if (mode == PlayerMode::ZeroGEVA) {
            // Re-board ship if near the hull/airlock
            if ((evaPos - shipPos).length() < 90.0) {
                mode = PlayerMode::WalkInterior;
                localPos = {0.0f, -0.08f, 7.2f};
                localYaw = 0.0f; // Face forward back toward flight deck!
                localPitch = 0.0f;
                pgrid.airlockBar = 1.01f;
            }
        } else {
            mode = PlayerMode::CockpitFlight;
        }
    }

    void enterEVA(World& world) {
        mode = PlayerMode::ZeroGEVA;
        pgrid.airlockBar = 0.0f; // Airlock depressurized to VAC!
        // Airlock Velocity Inheritance (Doc 08 §1.2): inherit ship's exact velocity!
        evaVel = shipVel;
        // Place EVA astronaut gracefully beside the ship's port UDC-4 docking collar looking at the ship & moon!
        evaPos = shipPos + Vec3d(shipRot.rotate({-12.5f, 2.2f, -3.5f}));
        Vec3 toShip = (shipPos - evaPos).normalized().toFloat();
        evaRot = Quat::lookRotation(toShip, shipRot.up());
        world.pushComms("SUIT AVIONICS", "UDC-4 Airlock cycled to 0.00 BAR (VAC). Cold-gas EVA thrusters & Mag-Boots online.", {0.35f, 0.85f, 0.96f});
    }

    struct ControlInput {
        float moveForward = 0.0f; // W/S
        float moveRight = 0.0f;   // D/A
        float moveUp = 0.0f;      // Space/Ctrl
        float roll = 0.0f;        // Q/E
        float mouseDX = 0.0f;
        float mouseDY = 0.0f;
        bool boost = false;       // Shift
        bool firePrimary = false; // LMB
        bool fireMining = false;  // RMB
        bool interact = false;    // F
    };

    void update(float dt, const ControlInput& in, World& world,
                bool& outFiredWeapon, bool& outRcsActive, bool& outInteractClick) {
        outFiredWeapon = false;
        outRcsActive = false;
        outInteractClick = false;

        const auto& sp = getShipSpec(shipType);
        weaponCooldown = std::max(0.0f, weaponCooldown - dt);
        damageFlash = std::max(0.0f, damageFlash - dt * 1.8f);
        miningLaserActive = false;
        miningBeamHit = false;
        arcTorchActive = false;
        arcTorchHit = false;
        contextPrompt.clear();

        // Slip-Drive inter-zone jump execution
        if (slipActive) {
            slipProgress += dt * 0.28f; // ~3.5s visceral Slip-Drive warp!
            float ease = slipProgress * slipProgress * (3.0f - 2.0f * slipProgress);
            shipPos = lerp(slipStartPos, slipEndPos, static_cast<double>(clamp(ease, 0.0f, 1.0f)));
            Vec3 dir = (slipEndPos - slipStartPos).normalized().toFloat();
            if (dir.lengthSq() > 0.01f) {
                shipRot = Quat::slerp(shipRot, Quat::lookRotation(dir, {0, 1, 0}), clamp(dt * 4.0f, 0.0f, 1.0f));
            }
            shipVel = Vec3d(shipRot.forward() * 120.0f);
            thrustFactor = 1.0f;
            if (slipProgress >= 1.0f) {
                slipActive = false;
                shipPos = slipEndPos;
                shipVel = {0, 0, 0};
                world.playerActiveZone = slipTargetZoneId;
                const auto& z = world.zones[slipTargetZoneId - 1];
                world.pushComms("NAV COMPUTER", "Slip-Drive drop complete: " + z.name + " (" + z.code + ").", {0.38f, 0.86f, 0.96f});
            }
        } else {
            // Normal physics based on active PlayerMode
            if (mode == PlayerMode::CockpitFlight || mode == PlayerMode::ExternalOrbit) {
                if (mode == PlayerMode::ExternalOrbit) {
                    orbitYaw -= in.mouseDX * 0.0055f;
                    orbitPitch = clamp(orbitPitch + in.mouseDY * 0.0055f, -1.25f, 1.25f);
                } else if (!mapOpen) {
                    // Ship pitch/yaw steering via mouse
                    float turnMul = sp.turnRate * (pgrid.breakers[0].closed ? 1.0f : 0.2f);
                    angularVel.y -= in.mouseDX * 0.0022f * turnMul;
                    angularVel.x -= in.mouseDY * 0.0022f * turnMul;
                }

                // Roll via Q/E
                angularVel.z += in.roll * 2.2f * dt;
                // Angular damping
                angularVel *= std::max(0.0f, 1.0f - 4.8f * dt);

                if (!dockedAtStation) {
                    Quat dqYaw = Quat::fromAxisAngle({0, 1, 0}, angularVel.y * dt);
                    Quat dqPitch = Quat::fromAxisAngle({1, 0, 0}, angularVel.x * dt);
                    Quat dqRoll = Quat::fromAxisAngle({0, 0, 1}, angularVel.z * dt);
                    shipRot = (shipRot * dqYaw * dqPitch * dqRoll).normalized();

                    // 6-DOF Newtonian Linear Thrust
                    Vec3 inputLocal{in.moveRight, in.moveUp, -in.moveForward};
                    bool hasInput = (inputLocal.lengthSq() > 0.01f);
                    if (hasInput) outRcsActive = true;

                    float powerMul = pgrid.breakers[0].closed
                                         ? (0.55f + 0.90f * pgrid.powerDrive) * (pgrid.reactorOutputPct / 100.0f)
                                         : 0.12f;
                    float accel = sp.maxAccel * powerMul * (in.boost ? 2.4f : 1.0f);
                    Vec3 accelWorld = shipRot.rotate(inputLocal) * accel;
                    shipVel += Vec3d(accelWorld * dt);

                    if (ifcsCoupled && !hasInput) {
                        // Coupled IFCS automatically fires opposing RCS thrusters to damp drift
                        shipVel *= std::max(0.0, 1.0 - 2.2 * dt);
                    }
                    double maxSpd = in.boost ? 320.0 : 145.0;
                    if (shipVel.length() > maxSpd) shipVel = shipVel.normalized() * maxSpd;
                    shipPos += shipVel * dt;

                    thrustFactor = clamp(static_cast<float>(hasInput ? (in.boost ? 1.0f : 0.58f) : (shipVel.length() / 220.0)), 0.06f, 1.0f);
                } else {
                    shipVel = {0, 0, 0};
                    thrustFactor = 0.05f;
                }

                // Primary Weapons Fire [LMB]: Ballistic Autocannon / 120mm Spinal Railgun!
                if (in.firePrimary && !mapOpen && !dockedAtStation && weaponCooldown <= 0.0f && pgrid.breakers[2].closed) {
                    bool isRail = (shipType == ShipArchetype::Broadsword);
                    Vec3 fwd = shipRot.forward();
                    for (int side : {-1, 1}) {
                        Projectile pr;
                        pr.pos = shipPos + Vec3d(shipRot.rotate({side * 1.4f, -1.2f, -12.0f}));
                        pr.vel = shipVel + Vec3d(fwd * (isRail ? 1650.0f : 980.0f));
                        pr.color = isRail ? Vec3{0.42f, 0.88f, 1.0f} : Vec3{1.0f, 0.72f, 0.25f};
                        pr.damage = sp.weaponDamage * (isRail ? 1.0f : 0.5f);
                        pr.life = 2.4f;
                        pr.fromPlayer = true;
                        pr.isRailgun = isRail;
                        world.projectiles.push_back(pr);
                        if (isRail) break; // Single spinal 120mm slug!
                    }
                    weaponCooldown = isRail ? 0.85f : 0.16f;
                    outFiredWeapon = true;
                }

                // Mining / Salvage Seismic Laser [RMB]
                if (in.fireMining && !mapOpen && !dockedAtStation && pgrid.breakers[2].closed) {
                    miningLaserActive = true;
                    Vec3 rayDir = shipRot.forward();
                    double bestT = 360.0;
                    int hitAst = -1;
                    for (size_t i = 0; i < world.asteroids.size(); ++i) {
                        const auto& a = world.asteroids[i];
                        Vec3d oc = a.pos - shipPos;
                        double proj = oc.dot(Vec3d(rayDir));
                        if (proj > 0.0 && proj < bestT) {
                            double perpSq = oc.lengthSq() - proj * proj;
                            double r2 = static_cast<double>(a.radius * 1.15f) * (a.radius * 1.15f);
                            if (perpSq < r2) {
                                bestT = proj - std::sqrt(std::max(0.0, r2 - perpSq));
                                hitAst = static_cast<int>(i);
                            }
                        }
                    }
                    miningBeamHitPos = shipPos + Vec3d(rayDir * static_cast<float>(bestT));
                    if (hitAst >= 0) {
                        miningBeamHit = true;
                        auto& ast = world.asteroids[hitAst];
                        ast.fissureGlow = clamp(ast.fissureGlow + dt * 1.6f, 0.0f, 1.0f);
                        ast.integrity -= dt * 28.0f;
                        if (std::fmod(world.simTime, 0.14) < dt) {
                            world.spawnSparks(miningBeamHitPos, {1.0f, 0.58f, 0.14f}, 5, 24.0f);
                        }
                        if (ast.integrity <= 0.0f && !ast.cracked) {
                            ast.cracked = true;
                            ast.integrity = 100.0f;
                            int cap = sp.cargoSCU;
                            int freeSCU = std::max(0, cap - world.totalPlayerCargoSCU());
                            int mined = std::min(freeSCU, 3);
                            int comm = (ast.resourceType == 2) ? (int)CommodityId::WaterCoolant
                                       : ((ast.resourceType == 1) ? (int)CommodityId::RawSilicon : (int)CommodityId::IronNickelOre);
                            if (mined > 0) {
                                world.playerCargo[comm] += mined;
                                world.pushComms("MINING LASER", "Core cracked! Extracted +" + std::to_string(mined) + " SCU " + commodityName(comm) + ".", {0.98f, 0.68f, 0.22f});
                                if (world.missions.size() >= 2 && !world.missions[1].completed) {
                                    world.missions[1].progress = std::min(1.0f, world.missions[1].progress + 0.5f);
                                    if (world.missions[1].progress >= 1.0f) {
                                        world.missions[1].completed = true;
                                        world.playerCredits += world.missions[1].rewardMC;
                                        world.pushComms("FOUNDRY-09 VHI", "Contract complete: ANVIL BELT CORE-CRACKING (+" + std::to_string(world.missions[1].rewardMC) + " MC).", {0.4f, 0.95f, 0.58f});
                                    }
                                }
                            } else {
                                world.pushComms("CARGO BAY", "Cargo grid full (" + std::to_string(cap) + " SCU). Dock at Port Vesper to sell!", {0.98f, 0.42f, 0.18f});
                            }
                            world.spawnSparks(ast.pos, {1.0f, 0.65f, 0.25f}, 36, 65.0f);
                        }
                    }
                }
            } else if (mode == PlayerMode::WalkInterior) {
                // Ship continues coasting smoothly on Nested Local Physics Grid! (Doc 08 §1.2)
                shipPos += shipVel * dt;
                thrustFactor = 0.12f;

                if (!mapOpen) {
                    localYaw -= in.mouseDX * 0.0038f;
                    localPitch = clamp(localPitch - in.mouseDY * 0.0038f, -1.15f, 1.15f);
                }
                Vec3 fwd{-std::sin(localYaw), 0.0f, -std::cos(localYaw)};
                Vec3 right{std::cos(localYaw), 0.0f, -std::sin(localYaw)};
                float walkSpd = in.boost ? 3.2f : 2.1f;
                localPos += (fwd * in.moveForward + right * in.moveRight) * (walkSpd * dt);
                // Clamp smoothly inside walkable cockpit + P-Grid engineering corridor bounds
                localPos.x = clamp(localPos.x, -0.95f, 0.95f);
                localPos.z = clamp(localPos.z, 0.35f, 7.45f);
                localPos.y = pgrid.gravPlatingActive ? (-0.08f + std::sin(world.simTime * 7.0) * (std::fabs(in.moveForward) > 0.1f ? 0.028f : 0.0f))
                                                     : (-0.02f + std::sin(world.simTime * 1.4) * 0.14f);

                // Smart Context Cone (Doc 07 §1): Highlight nearby interactive hardware!
                nearPilotSeat = (localPos.z < 1.65f);
                nearAirlock = (localPos.z > 6.35f);
                bool nearBreakers = (localPos.z > 3.2f && localPos.z < 5.6f && localPos.x < -0.15f);

                if (nearPilotSeat) {
                    contextPrompt = "[F] STRAP INTO PILOT CRASH-COUCH";
                    if (in.interact) {
                        mode = PlayerMode::CockpitFlight;
                        lookYaw = 0.0f; lookPitch = 0.0f;
                        outInteractClick = true;
                    }
                } else if (nearAirlock) {
                    contextPrompt = "[F] CYCLE UDC-4 AIRLOCK TO VACUUM (ENTER ZERO-G EVA)";
                    if (in.interact) {
                        enterEVA(world);
                        outInteractClick = true;
                    }
                } else if (nearBreakers) {
                    contextPrompt = "[F] TOGGLE SILENT-RUNNING LOUVERS  |  [1-6] FLIP P-GRID BREAKERS";
                    if (in.interact) {
                        pgrid.radiatorLouversOpen = !pgrid.radiatorLouversOpen;
                        pgrid.emcon = pgrid.radiatorLouversOpen ? EmconPreset::FullBurn : EmconPreset::SilentRunning;
                        world.pushComms("P-GRID BUS", pgrid.radiatorLouversOpen ? "Radiator louvers OPENED — thermal venting active." : "Radiator louvers SEALED — Silent Running engaged.", {0.98f, 0.72f, 0.22f});
                        outInteractClick = true;
                    }
                }
            } else if (mode == PlayerMode::ZeroGEVA) {
                // Zero-G EVA 6-DOF Cold-Gas Thrusters + Mag-Boots + Arc-Sealant Torch!
                shipPos += shipVel * dt;
                if (!mapOpen) {
                    Quat dqY = Quat::fromAxisAngle({0, 1, 0}, -in.mouseDX * 0.0034f);
                    Quat dqP = Quat::fromAxisAngle({1, 0, 0}, -in.mouseDY * 0.0034f);
                    Quat dqR = Quat::fromAxisAngle({0, 0, 1}, in.roll * 1.8f * dt);
                    evaRot = (evaRot * dqY * dqP * dqR).normalized();
                }
                Vec3 evaIn{in.moveRight, in.moveUp, -in.moveForward};
                if (evaIn.lengthSq() > 0.01f) outRcsActive = true;
                float evaAccel = in.boost ? 22.0f : 11.5f;
                evaVel += Vec3d(evaRot.rotate(evaIn) * (evaAccel * dt));
                if (ifcsCoupled && evaIn.lengthSq() < 0.01f) {
                    // Relative velocity match toward player's ship when coupled
                    Vec3d relV = evaVel - shipVel;
                    evaVel -= relV * std::min(1.0, 2.5 * dt);
                }
                evaPos += evaVel * dt;

                // Suit life-support consumption (slow, realistic)
                suitO2 = std::max(0.05f, suitO2 - dt * 0.00045f);
                suitBattery = std::max(0.05f, suitBattery - dt * (outRcsActive ? 0.0012f : 0.0003f));

                double distToShip = (evaPos - shipPos).length();
                magBootsLocked = (distToShip < 16.0);

                // Check proximity to Derelict Wreck for Black-Box EVA Extraction (Doc 10 §5!)
                for (auto& der : world.derelicts) {
                    double dDer = (evaPos - der.pos).length();
                    if (dDer < 85.0 && !der.blackBoxExtracted) {
                        contextPrompt = "[F] EXTRACT 2261 BLACK-BOX FLIGHT RECORDER (" + der.name + ")";
                        if (in.interact) {
                            der.blackBoxExtracted = true;
                            world.playerCredits += 14000;
                            world.pushComms("EVA MULTI-TOOL", "Extracted intact 2261 Black-Box from " + der.name + " (+14,000 MC).", {0.32f, 0.92f, 0.56f});
                            if (world.missions.size() >= 3 && !world.missions[2].completed) {
                                world.missions[2].progress = 1.0f;
                                world.missions[2].completed = true;
                                world.playerCredits += world.missions[2].rewardMC;
                                world.pushComms("RETIRED TOD CMDR", "Black-Box decrypted! Contract payout +" + std::to_string(world.missions[2].rewardMC) + " MC.", {0.42f, 0.95f, 0.62f});
                            }
                            outInteractClick = true;
                        }
                    }
                }
                if (contextPrompt.empty() && distToShip < 48.0) {
                    contextPrompt = "[F] RE-ENTER UDC-4 AIRLOCK  |  [LMB] ARC-SEALANT HULL WELDER";
                    if (in.interact) {
                        mode = PlayerMode::WalkInterior;
                        localPos = {0.0f, -0.08f, 7.0f};
                        localYaw = 0.0f;
                        localPitch = 0.0f;
                        pgrid.airlockBar = 1.01f;
                        outInteractClick = true;
                    }
                }

                // Handheld Arc-Sealant Torch / Hull Welder [LMB] repairs player ship hull in EVA!
                if (in.firePrimary && !mapOpen) {
                    arcTorchActive = true;
                    arcTorchHitPos = evaPos + Vec3d(evaRot.forward() * 14.0f);
                    if (distToShip < 38.0) {
                        arcTorchHit = true;
                        arcTorchHitPos = shipPos + (evaPos - shipPos).normalized() * 8.0;
                        hull = std::min(sp.maxHull, hull + dt * 95.0f);
                        hullDamageVisual = std::max(0.0f, hullDamageVisual - dt * 0.25f);
                        hullWeldVisual = std::min(1.0f, hullWeldVisual + dt * 0.22f);
                        if (std::fmod(world.simTime, 0.12) < dt) {
                            world.spawnSparks(arcTorchHitPos, {0.45f, 0.85f, 1.0f}, 6, 12.0f);
                        }
                    }
                }
            } else if (mode == PlayerMode::SurfaceRover) {
                bool surfClick = false;
                surface.update(dt, in.moveForward, in.moveRight, in.boost, in.interact,
                               mapOpen ? 0.0f : in.mouseDX, mapOpen ? 0.0f : in.mouseDY, world, surfClick);
                if (surfClick) outInteractClick = true;
                contextPrompt = surface.contextPrompt;
                thrustFactor = clamp(std::fabs(surface.roverSpeed) / 18.0f, 0.05f, 0.65f);
            } else if (mode == PlayerMode::StationConcourse) {
                bool cClick = false, boardShip = false;
                concourse.update(dt, in.moveForward, in.moveRight, in.boost, in.interact,
                                 mapOpen ? 0.0f : in.mouseDX, mapOpen ? 0.0f : in.mouseDY, world, cClick, boardShip);
                if (cClick) outInteractClick = true;
                if (boardShip) toggleStationConcourse(world);
                contextPrompt = concourse.contextPrompt;
                thrustFactor = 0.04f;
            }
        }

        // Hired Chief Engineer NPC passively repairs hull & boosts cooling!
        if (concourse.repairBonusRate() > 0.0f) {
            hull = std::min(sp.maxHull, hull + concourse.repairBonusRate() * dt * 0.25f);
            hullDamageVisual = std::max(0.0f, hullDamageVisual - dt * 0.02f);
        }

        // Update P-Grid Thermodynamics, Breakers & Signatures
        float solarHeat = world.zones[clamp(world.playerActiveZone - 1, 0, (int)world.zones.size() - 1)].ambientSolarHeat;
        pgrid.update(dt, thrustFactor,
                     (outFiredWeapon ? sp.weaponHeat : (miningLaserActive ? 0.10f : 0.0f)) / concourse.weaponCoolingBonus(),
                     solarHeat / concourse.coolingBonusMult(), sp.baseCS);

        // Shield regeneration from P-Grid Shield Bus
        if (pgrid.shieldsEnabled && pgrid.breakers[1].closed) {
            float regen = sp.maxShield * (0.025f + 0.055f * pgrid.powerShields) * dt;
            shield = std::min(sp.maxShield, shield + regen);
        } else {
            shield = std::max(0.0f, shield - sp.maxShield * 0.18f * dt);
        }

        // Update active zone based on nearest zone anchor (when in space)
        if (mode != PlayerMode::SurfaceRover && mode != PlayerMode::StationConcourse) {
            double bestZDist = 1e18;
            for (const auto& z : world.zones) {
                double d = (z.anchorPos - shipPos).length();
                if (d < bestZDist) {
                    bestZDist = d;
                    world.playerActiveZone = z.id;
                }
            }
        }
    }

    void applyDamage(float dmg) {
        if (dmg <= 0.0f) return;
        damageFlash = clamp(damageFlash + 0.75f, 0.0f, 1.0f);
        if (shield > 0.0f) {
            float a = std::min(shield, dmg);
            shield -= a;
            float bleed = dmg - a;
            hull -= bleed;
            if (bleed > 0.0f) hullDamageVisual = clamp(hullDamageVisual + bleed / 650.0f, 0.0f, 1.0f);
        } else {
            hull -= dmg;
            hullDamageVisual = clamp(hullDamageVisual + dmg / 550.0f, 0.0f, 1.0f);
        }
        if (hull < 120.0f) {
            hull = 120.0f;
            pgrid.emergencyRedAlert = true;
        }
    }
};

} // namespace meridian
