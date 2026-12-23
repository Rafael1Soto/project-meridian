#pragma once

#include "../core/math_types.hpp"
#include "ew_crime_kestrel.hpp"
#include "gear_fps.hpp"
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
    WalkInterior = 1,    // Walking inside 1:1 ship flight deck & aft P-Grid engineering corridor
    ZeroGEVA = 2,        // Outside in vacuum with Helmet Visor HUD, RCS pack, Mag-Boots, Torch & Weapons
    ExternalOrbit = 3,   // Cinematic external orbit camera around player's spacecraft
    SurfaceRover = 4,    // Multi-biome planetary surface + Mass-Driver Outpost + ARV-6 6-Wheel Rover
    StationConcourse = 5,// Walkable station concourse, Drydock Gallery, Mag-Lev Tram & The Burnout
    NpcStudio = 6        // Interactive 3D Photorealistic NPC Renderer & Character Creator Studio
};

struct PlayerState {
    PlayerMode mode = PlayerMode::CockpitFlight;
    bool mainMenuOpen = true; // Interactive Title / 8 Game Starts Charter screen!
    bool mapOpen = false;
    bool helpOpen = false;

    // Player's active spacecraft (64-bit heliocentric coordinates!)
    ShipArchetype shipType = ShipArchetype::Calypso;
    Vec3d shipPos{0.0, 42.0, 260.0};
    Vec3d shipVel{0.0, 0.0, 0.0};
    Quat shipRot = Quat::fromEuler(-0.04f, -0.24f, 0.0f);
    Vec3 angularVel{0.0f, 0.0f, 0.0f};

    bool ifcsCoupled = true;
    float throttle = 0.0f;
    float thrustFactor = 0.0f;
    float hull = 1200.0f;
    float shield = 600.0f;
    float hullDamageVisual = 0.14f;
    float hullWeldVisual = 0.18f;
    float weaponCooldown = 0.0f;
    float damageFlash = 0.0f;
    bool miningLaserActive = false;
    Vec3d miningBeamHitPos{0, 0, 0};
    bool miningBeamHit = false;
    bool dockedAtStation = false;
    int dockedStationId = -1;

    // Slip-Drive Inter-Zone Fast Transit
    bool slipActive = false;
    int slipTargetZoneId = 2;
    float slipProgress = 0.0f;
    Vec3d slipStartPos;
    Vec3d slipEndPos;

    // Walkable Interior Local Physics Grid Coordinates
    Vec3 localPos{0.0f, -0.10f, 1.35f};
    float localYaw = 0.0f;
    float localPitch = 0.0f;
    int focusedBreakerIdx = -1;
    bool nearAirlock = false;
    bool nearPilotSeat = false;
    std::string contextPrompt;
    int pendingUiAction = 0; // 1=Market, 2=Factions/Law, 3=MOD-18 Bench

    // Zero-G EVA State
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

    // Interactive 3D NPC Studio Camera
    float studioYaw = 0.24f;
    float studioPitch = 0.05f;
    float studioDist = 1.95f;
    float studioTargetY = 1.24f;
    PlayerMode studioReturnMode = PlayerMode::StationConcourse;

    // All Subsystems
    PGridState pgrid;
    EwSuiteState ew;
    PersonalLoadoutState loadout;
    SurfaceState surface;
    StationConcourseState concourse;

    void initSubsystems() {
        loadout.initDefault();
        surface.init();
        concourse.init();
    }

    bool anyOverlayOpen() const {
        return mainMenuOpen || mapOpen || loadout.mSlateOpen || helpOpen;
    }

    void switchShip(ShipArchetype nextArch, const EmpireState* emp = nullptr) {
        shipType = nextArch;
        const auto& sp = getShipSpec(nextArch);
        float aM = 1, hM = 1, dM = 1, rM = 1, htM = 1, irM = 1, csM = 1, sM = 1;
        if (emp) emp->getRefitMultipliers(aM, hM, dM, rM, htM, irM, csM, sM);
        hull = sp.maxHull * hM;
        shield = sp.maxShield;
        hullDamageVisual = 0.08f;
        orbitDist = clamp(sp.lengthM * 0.72f + 18.0f, 24.0f, 320.0f);
    }

    // Launch any of the 8 Canonical World-Shaping Game Starts (Doc 12 §2)!
    void applyGameStart(World& world, GameStartId startId, float kestrelAggr = 1.0f) {
        world.initNewCampaign(startId, kestrelAggr);
        initSubsystems();
        const auto& st = allGameStarts()[static_cast<size_t>(startId)];
        world.empire.ownedShips.fill(false);
        world.empire.ownedShips[static_cast<size_t>(st.startShip)] = true;
        switchShip(st.startShip, &world.empire);

        // Start-specific gear & armor
        if (startId == GameStartId::TodNavalEnsign) {
            loadout.ownedArmor[4] = true; loadout.equippedArmorId = 4; // Aegis-Sec
            loadout.ownedWeapons[3] = true; loadout.equippedWeaponId = 3; // BR-22
        } else if (startId == GameStartId::ValkyrieMiner) {
            loadout.ownedArmor[9] = true; loadout.equippedArmorId = 9; // Foundry-Pro
        } else if (startId == GameStartId::DriftbornScion) {
            loadout.ownedArmor[14] = true; loadout.equippedArmorId = 14; // Weld-Plate
            loadout.ownedWeapons[6] = true; loadout.equippedWeaponId = 6; // Rivet-9
        } else if (startId == GameStartId::HeliosDefector) {
            loadout.ownedArmor[10] = true; loadout.equippedArmorId = 10; // Corona-Gold
            loadout.ownedWeapons[7] = true; loadout.equippedWeaponId = 7; // Helios Pulse-C
        } else if (startId == GameStartId::CustomArchitect) {
            world.empire.ownedShips.fill(true);
            loadout.ownedArmor[10] = true; loadout.ownedArmor[6] = true; loadout.equippedArmorId = 10;
            loadout.ownedWeapons[3] = true; loadout.ownedWeapons[7] = true; loadout.equippedWeaponId = 7;
        }

        const auto& z = world.zones[clamp(st.startZoneId - 1, 0, (int)world.zones.size() - 1)];
        shipPos = z.anchorPos + Vec3d{18.0, 48.0, -245.0};
        shipVel = {0, 0, 0};
        shipRot = Quat::fromEuler(-0.04f, -0.24f, 0.0f);
        dockedAtStation = false;
        mainMenuOpen = false;
        mapOpen = false;
        loadout.mSlateOpen = false;

        if (st.startsInEVA) {
            hull = getShipSpec(shipType).maxHull * 0.28f;
            hullDamageVisual = 0.78f;
            enterEVA(world);
            world.pushComms("EMERGENCY BEACON", "Zero-to-Hero Hardcore: Mule-4 hull breached! Use Arc-Welder [LMB] & salvage derelicts!", {0.98f, 0.36f, 0.22f});
        } else if (st.startsOnSurface) {
            toggleSurfaceLanding(world);
        } else {
            mode = PlayerMode::CockpitFlight;
        }
    }

    // Interstellar Jump-Gate Travel across all 36 Star Systems (Doc 21)!
    bool jumpToSystem(World& world, int targetSystemId, bool bypassAdjacency = false) {
        if (targetSystemId < 1 || targetSystemId > 36) return false;
        if (targetSystemId == world.galaxy.activeSystemId) return false;
        if (!bypassAdjacency && !world.galaxy.areSystemsConnected(world.galaxy.activeSystemId, targetSystemId)) {
            world.pushComms("JUMP-GATE NAV", "No direct Stabilizer Ring link to " + std::string(getStarSystem(targetSystemId).code) + ". Jump through an adjacent linked system!", {0.96f, 0.45f, 0.22f});
            return false;
        }

        world.hydrateSystem(targetSystemId);
        const auto& sdef = getStarSystem(targetSystemId);
        shipPos = {18.0, 48.0, -245.0};
        shipVel = {0, 0, 0};
        shipRot = Quat::fromEuler(-0.04f, -0.24f, 0.0f);
        dockedAtStation = false;
        if (mode == PlayerMode::SurfaceRover || mode == PlayerMode::StationConcourse) {
            mode = PlayerMode::CockpitFlight;
        }
        world.pushComms("STABILIZER GATE", std::string("Interstellar transit complete -> ") + sdef.code + " " + sdef.name + " [" + sdef.cluster + " | " + sdef.spectral + "].", {0.32f, 0.90f, 0.98f});

        // Advance relevant plotlines organically on arrival!
        std::string note;
        if (targetSystemId == 27 && world.campaign.arcs[0].stage == 1) {
            world.campaign.advanceArc(0, note);
            world.pushComms("PLOTLINE UPDATE", note, {0.98f, 0.78f, 0.24f});
        } else if (targetSystemId == 8 && world.campaign.arcs[1].stage == 1) {
            world.campaign.advanceArc(1, note);
            world.pushComms("PLOTLINE UPDATE", note, {0.98f, 0.78f, 0.24f});
        } else if (targetSystemId == 26 && world.campaign.arcs[4].stage == 1) {
            world.campaign.advanceArc(4, note);
            world.pushComms("PLOTLINE UPDATE", note, {0.98f, 0.78f, 0.24f});
        }
        return true;
    }

    // Trigger Active Radar Ping [P] ("flashlight in a dark room" — Doc 14 §2)
    void triggerActivePing(World& world) {
        ew.activePingRunning = true;
        ew.activePingTimer = 10.0f;
        int hostilesFound = 0;
        for (const auto& s : world.ships) if (s.hostile && !s.softDead) hostilesFound++;
        world.pushComms("EW SUITE", "ACTIVE RADAR PING: " + std::to_string(hostilesFound) + " hostile contacts illuminated! (EM spike +48)", {0.35f, 0.88f, 0.98f});
    }

    // Trigger Kestrel Synapse Mesh Severing [J] (Doc 13 §3 & Doc 14 §3)
    void triggerSynapseSever(World& world) {
        if (ew.synapseSeverCooldown > 0.0f) {
            world.pushComms("EW SUITE", "Synapse Cyber-Breach capacitors recharging...", {0.95f, 0.58f, 0.22f});
            return;
        }
        ew.synapseSeverCooldown = 32.0f;
        ew.synapseSeverActive = 22.0f;
        int stunned = 0;
        for (auto& s : world.ships) {
            if (s.faction == Faction::Kestrel && !s.softDead) {
                s.ewStunTimer = 22.0f;
                s.shield *= 0.45f;
                stunned++;
            }
        }
        world.pushComms("EW CYBER-BREACH", "SYNAPSE MESH SEVERED! " + std::to_string(stunned) + " Kestrel units desynced & shields halved for 22s!", {0.32f, 0.94f, 0.62f});
        if (stunned > 0 && world.campaign.arcs[2].stage == 1) {
            std::string note;
            world.campaign.advanceArc(2, note);
            world.pushComms("PLOTLINE UPDATE", note, {0.98f, 0.78f, 0.24f});
        }
    }

    // Deploy Countermeasure Chaff/Flares [X] (Doc 14 §4)
    void deployDecoy(World& world) {
        if (ew.chaffFlares <= 0) {
            world.pushComms("COUNTERMEASURES", "Chaff/Flare dispenser empty! Restock at station.", {0.95f, 0.36f, 0.24f});
            return;
        }
        ew.chaffFlares--;
        ew.decoyActiveTimer = 7.5f;
        world.spawnSparks(shipPos - Vec3d(shipRot.forward() * 14.0f), {1.0f, 0.85f, 0.45f}, 24, 48.0f);
        world.pushComms("COUNTERMEASURES", "Thermal/Radar Decoy deployed (" + std::to_string(ew.chaffFlares) + " left). Enemy locks broken 7.5s.", {0.98f, 0.78f, 0.28f});
    }

    // Deep-Space Gravimetric Discovery Ping [G] — Uncovers Slip-Eddies & Advances Plotlines (Doc 22 §1-2)!
    void triggerGravimetricPing(World& world) {
        if (ew.gravPingCooldown > 0.0f) return;
        ew.gravPingCooldown = 12.0f;
        ew.gravPingFlash = 2.5f;
        auto& sysRt = world.galaxy.systems[world.galaxy.activeSystemId - 1];
        sysRt.slipEddyActive = true;
        world.eddyBeaconVisible = true;
        world.eddyPos = shipPos + Vec3d(shipRot.forward() * 340.0f + Vec3{40.0f, 20.0f, 0.0f});

        static const char* eddyNames[4] = {
            "CONVOY GRAVEYARD (MOD-01 SPOOLS)",
            "CRYO-COMET POCKET (MOD-04 LIQUID-HE)",
            "SMUGGLER BACKDOOR SHORTCUT",
            "KESTREL LISTENING CACHE (MOD-03 ALLOY)"
        };
        int arch = sysRt.slipEddyArchetype % 4;
        int modReward = (arch == 0) ? 14 : (arch == 1 ? 17 : (arch == 2 ? 15 : 16));
        world.playerCargo[modReward]++;
        world.playerCredits += 6500;
        world.pushComms("ASTROMETRICS", std::string("SLIP-EDDY MAPPED: ") + eddyNames[arch] + "! Cartography +6,500 MC & 1x " + commodityName(modReward), {0.35f, 0.92f, 0.98f});

        // Advance Exploration/Stealth Plotlines when scanning in target systems!
        std::string note;
        int sid = world.galaxy.activeSystemId;
        if (sid == 27 && world.campaign.arcs[0].stage <= 2) {
            world.campaign.advanceArc(0, note);
            world.pushComms("OPERATION RELINK", note, {0.98f, 0.78f, 0.24f});
        } else if (sid == 13 && world.campaign.arcs[0].stage == 3) {
            world.galaxy.relinkRing1Repaired = true;
            world.galaxy.relinkRing2Repaired = true;
            world.playerCredits += world.campaign.arcs[0].rewardMC;
            world.campaign.advanceArc(0, note);
            world.pushComms("OPERATION RELINK", note, {0.32f, 0.96f, 0.58f});
        } else if ((sid == 31 || sid == 27) && world.campaign.arcs[3].stage >= 2 && world.campaign.arcs[3].stage <= 3) {
            world.playerCargo[14] += 2;
            world.campaign.advanceArc(3, note);
            world.pushComms("GHOSTS OF THE DESYNC", note, {0.98f, 0.78f, 0.24f});
        } else if ((sid == 22 || sid == 24) && pgrid.emcon == EmconPreset::SilentRunning && world.campaign.arcs[5].stage <= 3) {
            world.empire.unlockedBlueprints[static_cast<size_t>(ShipArchetype::HeliosDart)] = true;
            loadout.ownedArmor[10] = true;
            world.campaign.advanceArc(5, note);
            world.pushComms("HELIOS SHADOW LEDGER", note, {0.98f, 0.78f, 0.24f});
        }
    }

    void toggleSurfaceLanding(World& world) {
        const auto& sdef = getStarSystem(world.galaxy.activeSystemId);
        if (mode == PlayerMode::SurfaceRover) {
            mode = PlayerMode::CockpitFlight;
            world.playerActiveZone = 2;
            shipPos = {18.0, 48.0, -245.0};
            shipVel = {0, 0, 0};
            world.pushComms("ORBITAL ASCENT", std::string("Liftoff nominal. Back in ") + sdef.name + " low orbit.", {0.35f, 0.88f, 0.96f});
        } else {
            mode = PlayerMode::SurfaceRover;
            world.playerActiveZone = 2;
            dockedAtStation = false;
            std::string pName = (world.galaxy.activeSystemId == 14)
                                    ? "VESPERA-II (SHACKLETON-4)"
                                    : (std::string(sdef.name) + " PRIME (" + biomeName(sdef.primaryBiome) + ")");
            surface.init(sdef.primaryBiome, pName);
            world.pushComms("SURFACE LANDING", "Touchdown on " + pName + "! ARV-6 Pathfinder deployed.", {0.98f, 0.72f, 0.24f});
        }
    }

    void toggleStationConcourse(World& world) {
        const auto& sdef = getStarSystem(world.galaxy.activeSystemId);
        if (mode == PlayerMode::StationConcourse) {
            mode = PlayerMode::CockpitFlight;
            world.pushComms("STATION ATC", "UDC-4 airlock sealed. Flight deck pre-flight ready.", {0.35f, 0.88f, 0.96f});
        } else {
            mode = PlayerMode::StationConcourse;
            dockedAtStation = true;
            dockedStationId = 1;
            concourse.walkPos = {-4.2f, 1.72f, 19.0f};
            concourse.walkYaw = 0.20f;
            concourse.walkPitch = -0.02f;
            world.pushComms(sdef.primaryHub, "Welcome aboard Concourse Spine Alpha. Visit The Burnout east deck to hire crew.", {0.34f, 0.92f, 0.56f});
        }
    }

    void toggleNpcStudio(World& world) {
        if (mode == PlayerMode::NpcStudio) {
            mode = studioReturnMode;
            world.pushComms("NPC CREATOR", "Exited Photorealistic NPC Renderer Studio.", {0.35f, 0.88f, 0.96f});
        } else {
            studioReturnMode = mode;
            mode = PlayerMode::NpcStudio;
            studioYaw = 0.26f;
            studioPitch = 0.04f;
            studioDist = 1.85f;
            studioTargetY = 1.26f;
            world.pushComms("NPC CREATOR", "Opened Photorealistic NPC Renderer Creator! Drag mouse to orbit, scroll/buttons to customize.", {0.98f, 0.72f, 0.24f});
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
        } else if (mode == PlayerMode::NpcStudio) {
            // Character faces -Z, so camera starts at -Z looking toward +Z (bias target -X so subject sits cleanly centered left of right UI panel!)
            float cp = std::cos(studioPitch), sp = std::sin(studioPitch);
            Vec3 target{-0.22f * clamp(studioDist / 1.6f, 0.45f, 1.15f), studioTargetY, 0.0f};
            Vec3 eye{target.x + std::sin(studioYaw) * cp * studioDist,
                     target.y + sp * studioDist,
                     -std::cos(studioYaw) * cp * studioDist};
            outEyeWorld = Vec3d(eye);
            outCamRot = Quat::lookRotation((target - eye).normalized(), {0, 1, 0});
        } else {
            float cp = std::cos(orbitPitch), sp = std::sin(orbitPitch);
            Vec3 offsetLocal{std::sin(orbitYaw) * cp * orbitDist, sp * orbitDist, std::cos(orbitYaw) * cp * orbitDist};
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
            localYaw = PIf;
            localPitch = -0.05f;
        } else if (mode == PlayerMode::WalkInterior) {
            mode = PlayerMode::CockpitFlight;
            lookYaw = 0.0f;
            lookPitch = 0.0f;
        } else if (mode == PlayerMode::ZeroGEVA) {
            if ((evaPos - shipPos).length() < 95.0) {
                mode = PlayerMode::WalkInterior;
                localPos = {0.0f, -0.08f, 7.2f};
                localYaw = 0.0f;
                localPitch = 0.0f;
                pgrid.airlockBar = 1.01f;
            }
        } else {
            mode = PlayerMode::CockpitFlight;
        }
    }

    void enterEVA(World& world) {
        mode = PlayerMode::ZeroGEVA;
        pgrid.airlockBar = 0.0f;
        evaVel = shipVel;
        evaPos = shipPos + Vec3d(shipRot.rotate({-12.5f, 2.2f, -3.5f}));
        Vec3 toShip = (shipPos - evaPos).normalized().toFloat();
        evaRot = Quat::lookRotation(toShip, shipRot.up());
        world.pushComms("SUIT AVIONICS", "UDC-4 Airlock cycled to 0.00 BAR (VAC). " + std::string(loadout.currentArmor().name) + " sealed.", {0.35f, 0.85f, 0.96f});
    }

    struct ControlInput {
        float moveForward = 0.0f;
        float moveRight = 0.0f;
        float moveUp = 0.0f;
        float roll = 0.0f;
        float mouseDX = 0.0f;
        float mouseDY = 0.0f;
        bool boost = false;
        bool firePrimary = false;
        bool fireMining = false;
        bool interact = false;
    };

    void update(float dt, const ControlInput& in, World& world,
                bool& outFiredWeapon, bool& outRcsActive, bool& outInteractClick) {
        outFiredWeapon = false;
        outRcsActive = false;
        outInteractClick = false;

        if (mainMenuOpen) {
            // Gently orbit camera in live main menu backdrop
            orbitYaw += dt * 0.12f;
            return;
        }

        const auto& sp = getShipSpec(shipType);
        float aM = 1, hM = 1, dM = 1, rM = 1, htM = 1, irM = 1, csM = 1, sM = 1;
        world.empire.getRefitMultipliers(aM, hM, dM, rM, htM, irM, csM, sM);
        float effMaxHull = sp.maxHull * hM;

        // Update EW suite & Kestrel Firmware Contamination ("Ghost in the P-Grid", Doc 13 §6)
        bool carryingHotCore = (world.playerCargo[static_cast<int>(CommodityId::KestrelCoreUnscrubbed)] > 0);
        ew.update(dt, carryingHotCore);
        if (carryingHotCore) {
            ew.contaminationGlitchTimer += dt;
            if (ew.contaminationGlitchTimer > 28.0f) {
                ew.contaminationGlitchTimer = 0.0f;
                int bIdx = static_cast<int>(world.simTime) % 6;
                pgrid.breakers[bIdx].closed = false;
                world.pushComms("P-GRID WARNING", "FIRMWARE CONTAMINATION! Unscrubbed Kestrel Core tripped Breaker [" + std::to_string(bIdx + 1) + "]! Sanitize at MOD-18!", {0.98f, 0.28f, 0.20f});
            }
        }

        if (loadout.redlineStimTimer > 0.0f) loadout.redlineStimTimer = std::max(0.0f, loadout.redlineStimTimer - dt);

        weaponCooldown = std::max(0.0f, weaponCooldown - dt);
        damageFlash = std::max(0.0f, damageFlash - dt * 1.8f);
        miningLaserActive = false;
        miningBeamHit = false;
        arcTorchActive = false;
        arcTorchHit = false;
        contextPrompt.clear();

        if (slipActive) {
            slipProgress += dt * 0.28f;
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
                const auto& z = world.zones[clamp(slipTargetZoneId - 1, 0, (int)world.zones.size() - 1)];
                world.pushComms("NAV COMPUTER", "Slip-Drive drop complete: " + z.name + " (" + z.code + ").", {0.38f, 0.86f, 0.96f});
            }
        } else {
            bool uiBlocked = anyOverlayOpen();
            if (mode == PlayerMode::CockpitFlight || mode == PlayerMode::ExternalOrbit) {
                if (mode == PlayerMode::ExternalOrbit && !uiBlocked) {
                    orbitYaw -= in.mouseDX * 0.0055f;
                    orbitPitch = clamp(orbitPitch + in.mouseDY * 0.0055f, -1.25f, 1.25f);
                } else if (!uiBlocked) {
                    float turnMul = sp.turnRate * aM * (pgrid.breakers[0].closed ? 1.0f : 0.2f);
                    angularVel.y -= in.mouseDX * 0.0022f * turnMul;
                    angularVel.x -= in.mouseDY * 0.0022f * turnMul;
                }

                angularVel.z += in.roll * 2.2f * dt;
                angularVel *= std::max(0.0f, 1.0f - 4.8f * dt);

                if (!dockedAtStation) {
                    Quat dqYaw = Quat::fromAxisAngle({0, 1, 0}, angularVel.y * dt);
                    Quat dqPitch = Quat::fromAxisAngle({1, 0, 0}, angularVel.x * dt);
                    Quat dqRoll = Quat::fromAxisAngle({0, 0, 1}, angularVel.z * dt);
                    shipRot = (shipRot * dqYaw * dqPitch * dqRoll).normalized();

                    Vec3 inputLocal{in.moveRight, in.moveUp, -in.moveForward};
                    bool hasInput = (inputLocal.lengthSq() > 0.01f);
                    if (hasInput) outRcsActive = true;

                    float powerMul = pgrid.breakers[0].closed
                                         ? (0.55f + 0.90f * pgrid.powerDrive) * (pgrid.reactorOutputPct / 100.0f)
                                         : 0.12f;
                    float accel = sp.maxAccel * aM * powerMul * (in.boost ? 2.4f : 1.0f);
                    shipVel += Vec3d(shipRot.rotate(inputLocal) * (accel * dt));

                    if (ifcsCoupled && !hasInput) {
                        shipVel *= std::max(0.0, 1.0 - 2.2 * dt);
                    }
                    double maxSpd = (in.boost ? 340.0 : 155.0) * aM;
                    if (shipVel.length() > maxSpd) shipVel = shipVel.normalized() * maxSpd;
                    shipPos += shipVel * dt;

                    thrustFactor = clamp(static_cast<float>(hasInput ? (in.boost ? 1.0f : 0.58f) : (shipVel.length() / 220.0)), 0.06f, 1.0f);
                } else {
                    shipVel = {0, 0, 0};
                    thrustFactor = 0.05f;
                }

                // Primary Weapons Fire [LMB]: Autocannons or Spinal Railgun (scaled by MOD-18 refits!)
                if (in.firePrimary && !uiBlocked && !dockedAtStation && weaponCooldown <= 0.0f && pgrid.breakers[2].closed) {
                    bool isRail = sp.hasSpinalRailgun;
                    Vec3 fwd = shipRot.forward();
                    for (int side : {-1, 1}) {
                        Projectile pr;
                        pr.pos = shipPos + Vec3d(shipRot.rotate({side * 1.4f, -1.2f, -12.0f}));
                        pr.vel = shipVel + Vec3d(fwd * (isRail ? 1750.0f : 980.0f));
                        pr.color = isRail ? Vec3{0.42f, 0.88f, 1.0f} : Vec3{1.0f, 0.72f, 0.25f};
                        pr.damage = sp.weaponDamage * dM * (isRail ? 1.0f : 0.55f);
                        pr.life = 2.4f;
                        pr.fromPlayer = true;
                        pr.isRailgun = isRail;
                        world.projectiles.push_back(pr);
                        if (isRail) break;
                    }
                    weaponCooldown = (isRail ? 0.85f : 0.16f) / rM;
                    outFiredWeapon = true;
                }

                // Seismic Mining Laser [RMB]
                if (in.fireMining && !uiBlocked && !dockedAtStation && pgrid.breakers[2].closed) {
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
                                if (world.law.inPenalHulk && world.law.penalQuotaRemaining > 0) {
                                    world.law.penalQuotaRemaining = std::max(0, world.law.penalQuotaRemaining - mined);
                                    if (world.law.penalQuotaRemaining == 0) {
                                        world.law.clearRecord();
                                        world.pushComms("TARTARUS-IV WARDEN", "Penal mining quota COMPLETE. Record cleared — released to Sirius-Gate!", {0.34f, 0.94f, 0.58f});
                                    } else {
                                        world.pushComms("TARTARUS-IV WARDEN", "Penal ore quota remaining: " + std::to_string(world.law.penalQuotaRemaining) + " SCU.", {0.98f, 0.72f, 0.24f});
                                    }
                                }
                                if (world.missions.size() >= 2 && !world.missions[1].completed) {
                                    world.missions[1].progress = std::min(1.0f, world.missions[1].progress + 0.5f);
                                    if (world.missions[1].progress >= 1.0f) {
                                        world.missions[1].completed = true;
                                        world.campaign.contractsCompleted++;
                                        world.playerCredits += world.missions[1].rewardMC;
                                        world.pushComms("FOUNDRY-09 VHI", "Contract complete: ANVIL BELT CORE-CRACKING (+" + std::to_string(world.missions[1].rewardMC) + " MC).", {0.4f, 0.95f, 0.58f});
                                    }
                                }
                            } else {
                                world.pushComms("CARGO BAY", "Cargo grid full (" + std::to_string(cap) + " SCU). Dock to sell!", {0.98f, 0.42f, 0.18f});
                            }
                            world.spawnSparks(ast.pos, {1.0f, 0.65f, 0.25f}, 36, 65.0f);
                        }
                    }
                }
            } else if (mode == PlayerMode::WalkInterior) {
                shipPos += shipVel * dt;
                thrustFactor = 0.12f;

                if (!uiBlocked) {
                    localYaw -= in.mouseDX * 0.0038f;
                    localPitch = clamp(localPitch - in.mouseDY * 0.0038f, -1.15f, 1.15f);
                }
                Vec3 fwd{-std::sin(localYaw), 0.0f, -std::cos(localYaw)};
                Vec3 right{std::cos(localYaw), 0.0f, -std::sin(localYaw)};
                float walkSpd = (in.boost ? 3.2f : 2.1f) * (loadout.redlineStimTimer > 0.0f ? 1.35f : 1.0f);
                localPos += (fwd * in.moveForward + right * in.moveRight) * (walkSpd * dt);
                localPos.x = clamp(localPos.x, -0.95f, 0.95f);
                localPos.z = clamp(localPos.z, 0.35f, 7.45f);
                localPos.y = pgrid.gravPlatingActive ? (-0.08f + std::sin(world.simTime * 7.0) * (std::fabs(in.moveForward) > 0.1f ? 0.028f : 0.0f))
                                                     : (-0.02f + std::sin(world.simTime * 1.4) * 0.14f);

                nearPilotSeat = (localPos.z < 1.65f);
                nearAirlock = (localPos.z > 6.35f);
                bool nearBreakers = (localPos.z > 3.2f && localPos.z < 5.6f && localPos.x < -0.15f);

                if (nearPilotSeat) {
                    contextPrompt = "[F] STRAP INTO PILOT CRASH-COUCH";
                    if (in.interact) { mode = PlayerMode::CockpitFlight; lookYaw = 0.0f; lookPitch = 0.0f; outInteractClick = true; }
                } else if (nearAirlock) {
                    contextPrompt = "[F] CYCLE UDC-4 AIRLOCK TO VACUUM (ENTER ZERO-G EVA)";
                    if (in.interact) { enterEVA(world); outInteractClick = true; }
                } else if (nearBreakers) {
                    contextPrompt = "[F] TOGGLE SILENT-RUNNING LOUVERS  |  [1-6] FLIP P-GRID BREAKERS";
                    if (in.interact) {
                        pgrid.radiatorLouversOpen = !pgrid.radiatorLouversOpen;
                        pgrid.emcon = pgrid.radiatorLouversOpen ? EmconPreset::FullBurn : EmconPreset::SilentRunning;
                        world.pushComms("P-GRID BUS", pgrid.radiatorLouversOpen ? "Radiator louvers OPENED." : "Radiator louvers SEALED — Silent Running engaged.", {0.98f, 0.72f, 0.22f});
                        outInteractClick = true;
                    }
                }
            } else if (mode == PlayerMode::ZeroGEVA) {
                shipPos += shipVel * dt;
                if (!uiBlocked) {
                    Quat dqY = Quat::fromAxisAngle({0, 1, 0}, -in.mouseDX * 0.0034f);
                    Quat dqP = Quat::fromAxisAngle({1, 0, 0}, -in.mouseDY * 0.0034f);
                    Quat dqR = Quat::fromAxisAngle({0, 0, 1}, in.roll * 1.8f * dt);
                    evaRot = (evaRot * dqY * dqP * dqR).normalized();
                }
                Vec3 evaIn{in.moveRight, in.moveUp, -in.moveForward};
                if (evaIn.lengthSq() > 0.01f) outRcsActive = true;
                float evaAccel = (in.boost ? 22.0f : 11.5f) * (loadout.redlineStimTimer > 0.0f ? 1.35f : 1.0f);
                evaVel += Vec3d(evaRot.rotate(evaIn) * (evaAccel * dt));
                if (ifcsCoupled && evaIn.lengthSq() < 0.01f) {
                    Vec3d relV = evaVel - shipVel;
                    evaVel -= relV * std::min(1.0, 2.5 * dt);
                }
                evaPos += evaVel * dt;

                suitO2 = std::max(0.05f, suitO2 - dt * 0.00045f);
                suitBattery = std::max(0.05f, suitBattery - dt * (outRcsActive ? 0.0012f : 0.0003f));

                double distToShip = (evaPos - shipPos).length();
                magBootsLocked = (distToShip < 16.0);

                // EVA Comms Relay Buoy Sabotage / Hack (Doc 19 Physicalized Crime!)
                auto& curSysRt = world.galaxy.systems[world.galaxy.activeSystemId - 1];
                if (world.commsRelay.active && curSysRt.commsRelayIntact && (evaPos - world.commsRelay.pos).length() < 85.0) {
                    contextPrompt = "[F] HACK & DISABLE SECTOR COMMS RELAY BUOY (BLIND CRIMESTAT)";
                    if (in.interact) {
                        curSysRt.commsRelayIntact = false;
                        world.commsRelay.hp = 0.0f;
                        world.spawnSparks(world.commsRelay.pos, {0.35f, 0.85f, 1.0f}, 24, 28.0f);
                        world.pushComms("EW SABOTAGE", "Sector Comms Relay hacked OFFLINE! CrimeStat reporting blinded in " + std::string(getStarSystem(world.galaxy.activeSystemId).code) + ".", {0.98f, 0.68f, 0.22f});
                        outInteractClick = true;
                    }
                }

                // EVA Core Extraction & Non-Kestrel Soft-Death Ship Capture!
                for (auto& sh : world.ships) {
                    if (sh.softDead && !sh.coreExtracted && (evaPos - sh.pos).length() < 65.0) {
                        if (sh.faction == Faction::Kestrel) {
                            contextPrompt = "[F] EXTRACT KESTREL CORE FROM " + sh.callsign;
                        } else {
                            contextPrompt = "[F] BOARD & CAPTURE " + sh.callsign + " (+FLEET & SALVAGE)";
                        }
                        if (in.interact) {
                            sh.coreExtracted = true;
                            if (sh.faction == Faction::Kestrel) {
                                world.playerCargo[static_cast<int>(CommodityId::KestrelCoreUnscrubbed)]++;
                                world.playerCargo[static_cast<int>(CommodityId::ModKestrelAlloy)]++;
                                world.pushComms("EVA CORE EXTRACTION", "Extracted ILL-05 Unscrubbed Kestrel Core + MOD-03 Alloy! WARNING: Firmware contamination risk — sanitize at MOD-18!", {0.98f, 0.45f, 0.16f});
                            } else {
                                sh.faction = Faction::Player;
                                sh.playerOwned = true;
                                sh.hostile = false;
                                sh.softDead = false;
                                sh.hull = sh.maxHull * 0.35f;
                                sh.order = FleetOrderType::EscortPlayer;
                                world.playerFleetRoster.push_back(sh);
                                world.empire.ownedShips[static_cast<size_t>(sh.archetype)] = true;
                                world.playerCargo[static_cast<int>(CommodityId::ModOpticalGyros)]++;
                                world.playerCredits += 8500;
                                world.pushComms("BOARDING COMPLETE", sh.callsign + " captured & commissioned into your escort fleet (+1x MOD-05, +8,500 MC)!", {0.35f, 0.94f, 0.58f});
                            }
                            outInteractClick = true;
                        }
                    }
                }

                // Derelict Wreck Black-Box & Rare MOD Salvage
                for (auto& der : world.derelicts) {
                    double dDer = (evaPos - der.pos).length();
                    if (dDer < 85.0 && !der.blackBoxExtracted) {
                        contextPrompt = "[F] EXTRACT 2261 BLACK-BOX & MOD SALVAGE (" + der.name + ")";
                        if (in.interact) {
                            der.blackBoxExtracted = true;
                            world.campaign.blackBoxesRecovered++;
                            world.playerCredits += 14000;
                            world.playerCargo[clamp(der.salvageCommodity, 14, 18)] += 2;
                            world.pushComms("EVA MULTI-TOOL", "Extracted 2261 Black-Box + 2x " + std::string(commodityName(der.salvageCommodity)) + " (+14,000 MC)!", {0.32f, 0.92f, 0.56f});
                            if (world.missions.size() >= 3 && !world.missions[2].completed) {
                                world.missions[2].progress = 1.0f;
                                world.missions[2].completed = true;
                                world.campaign.contractsCompleted++;
                                world.playerCredits += world.missions[2].rewardMC;
                            }
                            if (world.campaign.arcs[3].stage == 1) {
                                std::string note;
                                world.campaign.advanceArc(3, note);
                                world.pushComms("GHOSTS OF THE DESYNC", note, {0.98f, 0.78f, 0.24f});
                            }
                            outInteractClick = true;
                        }
                    }
                }
                if (contextPrompt.empty() && distToShip < 48.0) {
                    contextPrompt = "[F] RE-ENTER UDC-4 AIRLOCK  |  [LMB] " + std::string(loadout.currentWeapon().name) + "  |  [I] M-SLATE";
                    if (in.interact) {
                        mode = PlayerMode::WalkInterior;
                        localPos = {0.0f, -0.08f, 7.0f};
                        localYaw = 0.0f; localPitch = 0.0f;
                        pgrid.airlockBar = 1.01f;
                        outInteractClick = true;
                    }
                }

                // [LMB] in EVA: Either Arc-Sealant Hull Welder OR Equipped Zero-G Personal Weapon!
                if (in.firePrimary && !uiBlocked) {
                    const auto& wpn = loadout.currentWeapon();
                    if (wpn.id == 0 || distToShip < 24.0) {
                        arcTorchActive = true;
                        arcTorchHitPos = evaPos + Vec3d(evaRot.forward() * 14.0f);
                        if (distToShip < 38.0) {
                            arcTorchHit = true;
                            arcTorchHitPos = shipPos + (evaPos - shipPos).normalized() * 8.0;
                            hull = std::min(effMaxHull, hull + dt * 95.0f);
                            hullDamageVisual = std::max(0.0f, hullDamageVisual - dt * 0.25f);
                            hullWeldVisual = std::min(1.0f, hullWeldVisual + dt * 0.22f);
                            if (std::fmod(world.simTime, 0.12) < dt) {
                                world.spawnSparks(arcTorchHitPos, {0.45f, 0.85f, 1.0f}, 6, 12.0f);
                            }
                        }
                    } else if (weaponCooldown <= 0.0f) {
                        // Fire Zero-G Personal Weapon with authentic physical recoil!
                        Vec3 fwd = evaRot.forward();
                        Projectile pr;
                        pr.pos = evaPos + Vec3d(fwd * 1.2f);
                        pr.vel = evaVel + Vec3d(fwd * 240.0f);
                        pr.color = wpn.isStun ? Vec3{0.35f, 0.82f, 1.0f} : Vec3{1.0f, 0.78f, 0.25f};
                        pr.damage = wpn.damage;
                        pr.life = 1.4f;
                        pr.fromPlayer = true;
                        pr.isPersonalWeapon = true;
                        world.projectiles.push_back(pr);
                        weaponCooldown = wpn.fireInterval;
                        if (!magBootsLocked && wpn.zeroGRecoil > 0.0f) {
                            evaVel -= Vec3d(fwd * wpn.zeroGRecoil);
                        }
                        outFiredWeapon = true;
                    }
                }
            } else if (mode == PlayerMode::SurfaceRover) {
                bool surfClick = false;
                surface.update(dt, in.moveForward, in.moveRight, in.boost, in.interact,
                               uiBlocked ? 0.0f : in.mouseDX, uiBlocked ? 0.0f : in.mouseDY, world, surfClick);
                if (surfClick) outInteractClick = true;
                contextPrompt = surface.contextPrompt;
                thrustFactor = clamp(std::fabs(surface.roverSpeed) / 18.0f, 0.05f, 0.65f);

                // Biome radiation check against equipped modular armor!
                const auto env = getBiomeEnv(surface.activeBiome);
                const auto& arm = loadout.currentArmor();
                if (env.radiationMSv > arm.radShieldMSv) {
                    loadout.radiationDose = std::min(100.0f, loadout.radiationDose + dt * 1.4f);
                }
            } else if (mode == PlayerMode::StationConcourse) {
                bool cClick = false, boardShip = false;
                int uiReq = 0;
                concourse.update(dt, in.moveForward, in.moveRight, in.boost, in.interact,
                                 uiBlocked ? 0.0f : in.mouseDX, uiBlocked ? 0.0f : in.mouseDY, world, cClick, boardShip, &uiReq);
                if (cClick) outInteractClick = true;
                if (uiReq != 0) pendingUiAction = uiReq;
                if (boardShip) toggleStationConcourse(world);
                contextPrompt = concourse.contextPrompt;
                thrustFactor = 0.04f;
            }
        }

        if (concourse.repairBonusRate() > 0.0f) {
            hull = std::min(effMaxHull, hull + concourse.repairBonusRate() * dt * 0.25f);
            hullDamageVisual = std::max(0.0f, hullDamageVisual - dt * 0.02f);
        }

        // Update P-Grid Thermodynamics & Signatures (with MOD-18 refit multipliers + EW emissions!)
        float solarHeat = world.zones[clamp(world.playerActiveZone - 1, 0, (int)world.zones.size() - 1)].ambientSolarHeat;
        pgrid.update(dt, thrustFactor,
                     ((outFiredWeapon ? sp.weaponHeat : (miningLaserActive ? 0.10f : 0.0f)) * htM) / concourse.weaponCoolingBonus(),
                     (solarHeat * htM) / concourse.coolingBonusMult(), sp.baseCS * csM);
        pgrid.sigIR *= irM;
        pgrid.sigEM += ew.extraEmSignature();

        if (pgrid.shieldsEnabled && pgrid.breakers[1].closed) {
            float regen = sp.maxShield * (0.025f + 0.055f * pgrid.powerShields) * dt;
            shield = std::min(sp.maxShield, shield + regen);
        } else {
            shield = std::max(0.0f, shield - sp.maxShield * 0.18f * dt);
        }

        if (mode != PlayerMode::SurfaceRover && mode != PlayerMode::StationConcourse) {
            double bestZDist = 1e18;
            for (const auto& z : world.zones) {
                double d = (z.anchorPos - shipPos).length();
                if (d < bestZDist) { bestZDist = d; world.playerActiveZone = z.id; }
            }
        }

        if (hull <= 0.0f && mode != PlayerMode::StationConcourse && mode != PlayerMode::SurfaceRover) {
            handleShipLoss(world);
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
        if (hull < 0.0f) hull = 0.0f;
        pgrid.emergencyRedAlert = (hull < 200.0f);
    }

    // Real Ship-Loss Consequence Loop: Arrest to Tartarus-IV Penal Hulk (S-06) or Escape Pod Insurance Rescue!
    void handleShipLoss(World& world) {
        const auto& sdef = getStarSystem(world.galaxy.activeSystemId);
        if (world.law.crimeStatTier >= 2 && sdef.security > 0.15f) {
            world.law.inPenalHulk = true;
            world.law.penalQuotaRemaining = 6;
            world.hydrateSystem(6); // S-06 Sirius-Gate (Tartarus-IV Penal Hulk)
            switchShip(ShipArchetype::Pebble, &world.empire);
            hull = getShipSpec(ShipArchetype::Pebble).maxHull * 0.45f;
            hullDamageVisual = 0.55f;
            shipPos = {18.0, 48.0, -245.0};
            shipVel = {0, 0, 0};
            dockedAtStation = false;
            mode = PlayerMode::CockpitFlight;
            pgrid.emergencyRedAlert = false;
            world.pushComms("TOD PROVOST", "HULL BREACH! Arrested & remanded to TARTARUS-IV (S-06). Mine 6 SCU ore to clear sentence!", {0.98f, 0.30f, 0.18f});
        } else {
            int64_t fee = world.playerCredits / 10;
            world.playerCredits = std::max<int64_t>(0, world.playerCredits - fee);
            const auto& sp = getShipSpec(shipType);
            hull = sp.maxHull;
            shield = sp.maxShield;
            hullDamageVisual = 0.25f;
            hullWeldVisual = 0.35f;
            if (!world.stations.empty()) {
                shipPos = world.stations[0].pos + Vec3d{0.0, 40.0, 260.0};
                dockedAtStation = true;
                dockedStationId = world.stations[0].id;
            }
            shipVel = {0, 0, 0};
            mode = PlayerMode::CockpitFlight;
            pgrid.emergencyRedAlert = false;
            world.pushComms("ESCAPE POD RESCUE", "Pod recovered to nearest friendly dock. Insurance deductible: -" + std::to_string(fee) + " MC.", {0.98f, 0.72f, 0.24f});
        }
    }

    void applyEvaDamage(float dmg) {
        if (dmg <= 0.0f) return;
        float mitigated = dmg * (1.0f - loadout.currentArmor().ballisticMitigation);
        loadout.health = std::max(5.0f, loadout.health - mitigated);
        damageFlash = clamp(damageFlash + 0.55f, 0.0f, 1.0f);
    }
};

} // namespace meridian
