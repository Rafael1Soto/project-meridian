#pragma once

#include "../core/math_types.hpp"
#include "../core/noise.hpp"
#include "campaign.hpp"
#include "empire.hpp"
#include "ew_crime_kestrel.hpp"
#include "galaxy.hpp"
#include "gear_fps.hpp"
#include "pgrid.hpp"
#include "ships_catalog.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace meridian {

struct ZoneInfo {
    int id = 0; // 1..7
    std::string name;
    std::string code;
    std::string security;
    std::string description;
    Faction owner = Faction::FMC;
    double orbitAU = 0.72;
    Vec3d anchorPos;
    Vec2 hexCoord;
    float ambientSolarHeat = 0.0f;
    float sensorClutter = 0.1f;
};

struct CelestialBody {
    std::string name;
    int zoneId = 2;
    Vec3d pos;
    float radius = 1000.0f;
    int bodyType = 0; // 0=Star, 1=Rust/Volcanic, 2=Cratered Moon, 3=Gas Giant, 4=Cryo Ice, 5=Bio World
    bool hasRings = false;
    float ringInner = 1.4f;
    float ringOuter = 2.4f;
    Vec3 ringTilt = {0.22f, 0.96f, 0.14f};
    Vec3 planetShineColor = {0.6f, 0.65f, 0.75f};
    float rotationAngle = 0.0f;
    float rotationSpeed = 0.004f;
};

struct StationMarketEntry {
    int stock = 100;
    int targetStock = 100;
    int buyPrice = 100;
    int sellPrice = 100;
    float productionPerMin = 0.0f;
    float consumptionPerMin = 0.0f;
};

struct Station {
    int id = 0;
    std::string name;
    std::string subtitle;
    int zoneId = 2;
    Faction faction = Faction::FMC;
    int stationKind = 0; // 0=Hub, 1=Stabilizer Ring, 2=Smelter, 3=Helios Array, 4=Ice Outpost, 5=Driftborn Scrapyard, 6=Kestrel Hive, 7=Player Station
    bool blackMarket = false;
    bool playerOwned = false;
    int playerStationId = -1;
    Vec3d pos;
    Quat rot = Quat::identity();
    float centrifugeAngle = 0.0f;
    float dockingRadius = 420.0f;
    std::array<StationMarketEntry, 19> market;

    void recomputePrices() {
        for (int i = 0; i < 19; ++i) {
            float ratio = static_cast<float>(market[i].stock) / std::max(1.0f, static_cast<float>(market[i].targetStock));
            float mult = clamp(1.85f - ratio * 0.85f, 0.55f, 2.60f);
            int base = commodityBasePrice(i);
            if (isContraband(i) && blackMarket) mult *= 1.35f;
            market[i].sellPrice = static_cast<int>(base * mult);
            market[i].buyPrice = static_cast<int>(base * mult * 1.08f);
        }
    }
};

struct Asteroid {
    int id = 0;
    int zoneId = 2;
    Vec3d pos;
    Quat rot;
    Vec3 spinAxis;
    float spinSpeed = 0.04f;
    float radius = 18.0f;
    int meshVariant = 0;
    int resourceType = 0; // 0=Iron-Nickel, 1=Raw Silicon, 2=Water Ice
    float integrity = 100.0f;
    float fissureGlow = 0.0f;
    bool cracked = false;
};

struct DerelictWreck {
    int id = 0;
    std::string name;
    int zoneId = 5;
    Vec3d pos;
    Quat rot;
    bool blackBoxExtracted = false;
    int hazardType = 0; // 0=Zero-G Debris, 1=Arcing Conduits, 2=Core Radiation, 3=Cryo Mist
    int salvageCommodity = 14; // MOD-01..MOD-05
    float salvageRemaining = 100.0f;
    float beaconPhase = 0.0f;
};

enum class FleetOrderType {
    Idle = 0,
    PatrolZone,
    MineAnvilBelt,
    TradeSiliconRoute,
    EscortPlayer,
    AttackHostiles,
    FlyToZone
};

inline const char* fleetOrderName(FleetOrderType o) {
    switch (o) {
        case FleetOrderType::Idle: return "HOLD POSITION";
        case FleetOrderType::PatrolZone: return "PATROL SECTOR";
        case FleetOrderType::MineAnvilBelt: return "MINE ASTEROID BELT";
        case FleetOrderType::TradeSiliconRoute: return "AUTO-TRADE ROUTE";
        case FleetOrderType::EscortPlayer: return "ESCORT FLAGSHIP";
        case FleetOrderType::AttackHostiles: return "ENGAGE HOSTILES";
        case FleetOrderType::FlyToZone: return "TRANSIT TO WAYPOINT";
    }
    return "IDLE";
}

struct NpcShip {
    int id = 0;
    std::string callsign;
    ShipArchetype archetype = ShipArchetype::Boreas;
    Faction faction = Faction::FMC;
    bool playerOwned = false;
    bool hostile = false;
    int zoneId = 2;
    Vec3d pos;
    Vec3d vel;
    Quat rot = Quat::identity();
    float hull = 1000.0f;
    float maxHull = 1000.0f;
    float shield = 500.0f;
    float maxShield = 500.0f;
    float radiatorGlow = 0.25f;
    float thrustVisual = 0.4f;
    float fireCooldown = 0.0f;
    bool softDead = false;
    bool coreExtracted = false; // EVA Kestrel Core / Salvage extraction!
    float repairProgress = 0.0f;
    float ewStunTimer = 0.0f;   // Kestrel Synapse Severing stun!

    FleetOrderType order = FleetOrderType::PatrolZone;
    int targetZoneId = 2;
    Vec3d waypointPos;
    int cargoCommodity = -1;
    int cargoQty = 0;
    float aiTimer = 0.0f;
};

struct Projectile {
    Vec3d pos;
    Vec3d vel;
    Vec3 color;
    float life = 2.5f;
    float damage = 40.0f;
    bool fromPlayer = false;
    bool isRailgun = false;
    bool isPersonalWeapon = false;
};

struct SpaceParticle {
    Vec3d pos;
    Vec3d vel;
    Vec3 color;
    float size = 1.0f;
    float life = 1.0f;
    float maxLife = 1.0f;
};

struct MissionContract {
    int id = 0;
    std::string title;
    std::string issuer;
    std::string description;
    int targetSystem = 14;
    int targetZone = 2;
    int rewardMC = 15000;
    float progress = 0.0f;
    bool active = true;
    bool completed = false;
};

struct CommsMessage {
    std::string sender;
    std::string text;
    float timestamp = 0.0f;
    Vec3 color = {0.95f, 0.68f, 0.22f};
};

// Complete 36-System 64-Bit Galactic Simulation World (Docs 00..22)
struct World {
    double simTime = 0.0;
    float setaMultiplier = 1.0f;
    Vec3d sunPos = {-2.2e7, 5.5e6, -1.6e7};
    Vec3 activeStarColor = {1.0f, 0.85f, 0.66f};
    PlanetaryBiome activeBiome = PlanetaryBiome::AirlessRegolith;

    // Full Galactic, Empire, Diplomacy, EW & Campaign States
    GalaxyState galaxy;
    CrimeLawState law;
    EmpireState empire;
    CampaignState campaign;

    // Active System High-Attention Entities
    std::vector<ZoneInfo> zones;
    std::vector<CelestialBody> bodies;
    std::vector<Station> stations;
    std::vector<Asteroid> asteroids;
    std::vector<DerelictWreck> derelicts;
    std::vector<NpcShip> ships;
    std::vector<EvaHostileUnit> evaHostiles;
    std::vector<Projectile> projectiles;
    std::vector<SpaceParticle> particles;
    std::vector<MissionContract> missions;
    std::vector<CommsMessage> commsLog;

    // Persistent Player Fleet Manifest (preserved across Interstellar Jump-Gates!)
    std::vector<NpcShip> playerFleetRoster;

    int64_t playerCredits = 25000;
    std::array<int, 19> playerCargo{};
    int playerActiveZone = 2;
    int selectedTargetShipId = -1;
    int selectedFleetShipId = 1;
    int selectedMapZoneId = 2;
    float siliconBottleneckSeverity = 0.85f;
    float vhiUnrestPct = 76.0f;

    // Active Slip-Eddy Distortion Pocket marker in current system
    bool eddyBeaconVisible = false;
    Vec3d eddyPos{420.0, 65.0, -480.0};

    // Physicalized Orbital Comms Relay Buoy (Sabotage/Destroy to blind CrimeStat!)
    struct CommsRelayState {
        bool active = false;
        Vec3d pos{460.0, 95.0, -540.0};
        float hp = 600.0f;
        float maxHp = 600.0f;
    };
    CommsRelayState commsRelay;

    void pushComms(const std::string& sender, const std::string& text, Vec3 col = {0.96f, 0.72f, 0.28f}) {
        commsLog.push_back({sender, text, static_cast<float>(simTime), col});
        if (commsLog.size() > 16) commsLog.erase(commsLog.begin());
    }

    int totalPlayerCargoSCU() const {
        int sum = 0;
        for (int c : playerCargo) sum += c;
        return sum;
    }

    bool hasIllegalContraband(Faction jurisdiction) const {
        for (int i = 6; i <= 13; ++i) {
            if (playerCargo[i] > 0 && isContrabandIllegalIn(i, jurisdiction)) return true;
        }
        return false;
    }

    Vec3 getSunDirectionFrom(const Vec3d& worldPos) const {
        return (sunPos - worldPos).normalized().toFloat();
    }

    void getPlanetShine(const Vec3d& worldPos, Vec3& outDir, Vec3& outColor) const {
        outDir = {0.0f, -1.0f, 0.0f};
        outColor = {0.0f, 0.0f, 0.0f};
        double bestFactor = 0.0;
        for (const auto& b : bodies) {
            if (b.bodyType == 0) continue;
            Vec3d d = b.pos - worldPos;
            double dist = d.length();
            double ang = static_cast<double>(b.radius) / std::max(dist, 1.0);
            if (ang > bestFactor) {
                bestFactor = ang;
                outDir = d.normalized().toFloat();
                float strength = clamp(static_cast<float>(ang * 1.45), 0.03f, 0.38f);
                outColor = b.planetShineColor * strength;
            }
        }
    }

    // Initialize full galactic campaign (called for a new game start or default boot)
    void initNewCampaign(GameStartId startId = GameStartId::IndependentSpacer, float kestrelAggr = 1.0f) {
        simTime = 0.0;
        setaMultiplier = 1.0f;
        galaxy.init(kestrelAggr);
        law.initNeutral();
        empire.initDefault();
        campaign.initPlotlines();
        campaign.activeStart = startId;
        campaign.blackBoxesRecovered = 0;
        campaign.hostilesDestroyed = 0;
        campaign.sectorsVisited = 1;
        campaign.contractsCompleted = 0;
        campaign.totalPlayTimeSec = 0.0f;

        const auto& st = allGameStarts()[static_cast<size_t>(startId)];
        playerCredits = st.startCredits;
        campaign.corporateDebtMC = st.startDebt;
        playerCargo.fill(0);
        playerCargo[static_cast<int>(CommodityId::WaterCoolant)] = 2;
        playerCargo[static_cast<int>(CommodityId::SiliconWafers)] = 2;
        playerCargo[static_cast<int>(CommodityId::ModSupercondSpools)] = 1; // 1 starter MOD-01

        // Apply world-shaping start modifiers (Doc 12 §2)
        if (startId == GameStartId::TodNavalEnsign) {
            law.adjustRep(Faction::TOD, 20.0f);
            law.adjustRep(Faction::Driftborn, -20.0f);
            law.factions[static_cast<int>(Faction::TOD)].tier1License = true;
            law.factions[static_cast<int>(Faction::TOD)].policeLicense = true;
            empire.unlockedBlueprints[static_cast<size_t>(ShipArchetype::KestrelIV)] = true;
            empire.unlockedBlueprints[static_cast<size_t>(ShipArchetype::Broadsword)] = true;
        } else if (startId == GameStartId::ValkyrieMiner) {
            law.adjustRep(Faction::VHI, 15.0f);
            law.adjustRep(Faction::FMC, -10.0f);
            law.factions[static_cast<int>(Faction::VHI)].tier1License = true;
        } else if (startId == GameStartId::DriftbornScion) {
            law.adjustRep(Faction::Driftborn, 22.0f);
            law.adjustRep(Faction::TOD, -18.0f);
            law.crimeStatTier = 2;
            law.bountyMC = 14000;
            playerCargo[static_cast<int>(CommodityId::DriftSalt)] = 4;
        } else if (startId == GameStartId::HeliosDefector) {
            law.adjustRep(Faction::Helios, -25.0f);
            empire.unlockedBlueprints[static_cast<size_t>(ShipArchetype::HeliosDart)] = true;
            playerCargo[static_cast<int>(CommodityId::ModHeliosFoil)] = 2;
        } else if (startId == GameStartId::FrontierSmuggler) {
            law.adjustRep(Faction::Driftborn, 14.0f);
            playerCargo[static_cast<int>(CommodityId::RedlineStims)] = 6;
            playerCargo[static_cast<int>(CommodityId::DriftSalt)] = 6;
        } else if (startId == GameStartId::AdriftSurvivor) {
            playerCargo.fill(0);
        } else if (startId == GameStartId::CustomArchitect) {
            law.adjustRep(Faction::FMC, 22.0f);
            law.adjustRep(Faction::TOD, 12.0f);
            law.factions[static_cast<int>(Faction::FMC)].tier1License = true;
            law.factions[static_cast<int>(Faction::FMC)].tier2License = true;
            for (int m = 14; m <= 18; ++m) playerCargo[m] = 3; // Modding kit
            empire.unlockedBlueprints[static_cast<size_t>(ShipArchetype::Broadsword)] = true;
            empire.unlockedBlueprints[static_cast<size_t>(ShipArchetype::Aegis)] = true;
            empire.unlockedBlueprints[static_cast<size_t>(ShipArchetype::Vanguard)] = true;
            empire.unlockedBlueprints[static_cast<size_t>(ShipArchetype::Sovereign)] = true;
        }

        // Initial persistent player fleet roster
        playerFleetRoster.clear();
        auto makeFleetShip = [&](int id, const std::string& cs, ShipArchetype arch, FleetOrderType ord) {
            const auto& sp = getShipSpec(arch);
            NpcShip s;
            s.id = id;
            s.callsign = cs;
            s.archetype = arch;
            s.faction = Faction::Player;
            s.playerOwned = true;
            s.hostile = false;
            s.zoneId = 2;
            s.hull = sp.maxHull;
            s.maxHull = sp.maxHull;
            s.shield = sp.maxShield;
            s.maxShield = sp.maxShield;
            s.order = ord;
            s.targetZoneId = 2;
            playerFleetRoster.push_back(s);
        };
        if (startId != GameStartId::AdriftSurvivor) {
            makeFleetShip(1, "MMC BOREAS-03", ShipArchetype::Boreas, FleetOrderType::TradeSiliconRoute);
            makeFleetShip(2, "ALO ARCHER-02", ShipArchetype::Broadsword, FleetOrderType::EscortPlayer);
            makeFleetShip(3, "KHW MINER-01",  ShipArchetype::Pebble, FleetOrderType::MineAnvilBelt);
        }

        // Canonical starter contracts
        missions = {
            {1, "SILICON WAFER BOTTLENECK", "Port Vesper FMC",
             "Dock at Port Vesper [B] or trade Silicon Wafers to stabilize Station Fabrication (+180% payout).",
             14, 2, 18500, 0.25f, true, false},
            {2, "ANVIL BELT CORE-CRACKING", "Foundry-09 VHI",
             "Extract Raw Silicon/Iron-Nickel from asteroid fields using your Mining Laser [RMB].",
             14, 3, 24000, 0.0f, true, false},
            {3, "TNS INDOMITABLE BLACK BOX", "Retired TOD Cmdr",
             "Enter EVA in Zone 5 (Desync Graveyard) and recover the 2261 Flight Recorder [F].",
             14, 5, 42000, 0.0f, true, false},
            {4, "RAIDER & KESTREL INTERCEPT", "FMC Patrol Net",
             "Disable hostile Driftborn Raiders or Kestrel Swarm units threatening trade lanes.",
             14, 2, 31000, 0.0f, true, false}
        };

        hydrateSystem(st.startSystemId);
        playerActiveZone = st.startZoneId;
        selectedMapZoneId = st.startZoneId;
        pushComms("MERIDIAN CHARTER", std::string("Origin active: ") + st.name + " (" + st.subtitle + "). " + st.twistSummary, {0.35f, 0.92f, 0.62f});
    }

    // Backwards-compatible wrapper used by showcase/tests
    void initCinderReach() {
        initNewCampaign(GameStartId::IndependentSpacer, 1.0f);
    }

    // Hydrate ANY of the 36 Canonical Star Systems (S-01 Sol through S-36 Omega-Core)!
    void hydrateSystem(int systemId) {
        systemId = clamp(systemId, 1, 36);
        galaxy.activeSystemId = systemId;
        galaxy.selectedGalaxySysId = systemId;
        auto& sysRt = galaxy.systems[systemId - 1];
        if (!sysRt.discovered) {
            sysRt.discovered = true;
            campaign.sectorsVisited++;
        }

        const auto& sdef = getStarSystem(systemId);
        activeStarColor = sdef.starColor;
        activeBiome = sdef.primaryBiome;

        zones.clear();
        bodies.clear();
        stations.clear();
        asteroids.clear();
        derelicts.clear();
        ships.clear();
        evaHostiles.clear();
        projectiles.clear();
        particles.clear();

        // Sync player fleet back into local system
        auto attachPlayerFleet = [&]() {
            int offsetIdx = 0;
            for (auto& fs : playerFleetRoster) {
                NpcShip copy = fs;
                copy.zoneId = (copy.order == FleetOrderType::MineAnvilBelt && zones.size() >= 3) ? 3 : 2;
                const auto& z = zones[clamp(copy.zoneId - 1, 0, (int)zones.size() - 1)];
                copy.pos = z.anchorPos + Vec3d{110.0 * (offsetIdx - 1), 16.0 * (offsetIdx % 2), -260.0 - 45.0 * offsetIdx};
                copy.vel = {0, 0, 0};
                copy.rot = Quat::fromEuler(0.04f, -0.35f, 0.02f);
                ships.push_back(copy);
                offsetIdx++;
            }
        };

        auto makeStation = [&](int id, const std::string& name, const std::string& sub, int zId, Faction f,
                               int kind, Vec3d pos, Quat rot, float dockR, bool bm = false) {
            Station s;
            s.id = id; s.name = name; s.subtitle = sub; s.zoneId = zId; s.faction = f;
            s.stationKind = kind; s.pos = pos; s.rot = rot; s.dockingRadius = dockR; s.blackMarket = bm;
            for (int c = 0; c < 19; ++c) {
                s.market[c].targetStock = (c < 6) ? 160 : 12;
                s.market[c].stock = (c < 6) ? 140 : (bm ? 14 : 4);
            }
            return s;
        };

        int nextAstId = 1;
        auto spawnField = [&](int zId, const Vec3d& center, int count, float minR, float maxR,
                              float minDist, float maxDist, uint32_t seed) {
            for (int i = 0; i < count; ++i) {
                float a = noise::hashFloat2(i, 1, seed) * TAUf;
                float elev = (noise::hashFloat2(i, 2, seed) - 0.5f) * 0.55f;
                float dist = lerp(minDist, maxDist, noise::hashFloat2(i, 3, seed));
                Vec3d offset{std::cos(a) * std::cos(elev) * dist, std::sin(elev) * dist * 0.55, std::sin(a) * std::cos(elev) * dist};
                Asteroid ast;
                ast.id = nextAstId++;
                ast.zoneId = zId;
                ast.pos = center + offset;
                ast.rot = Quat::fromEuler(noise::hashFloat2(i, 4, seed) * TAUf, noise::hashFloat2(i, 5, seed) * TAUf, noise::hashFloat2(i, 6, seed) * TAUf);
                ast.spinAxis = Vec3{noise::hashFloat2(i, 7, seed) - 0.5f, noise::hashFloat2(i, 8, seed) - 0.5f, noise::hashFloat2(i, 9, seed) - 0.5f}.normalized();
                ast.spinSpeed = 0.015f + 0.06f * noise::hashFloat2(i, 10, seed);
                ast.radius = lerp(minR, maxR, std::pow(noise::hashFloat2(i, 11, seed), 1.6f));
                ast.meshVariant = i % 4;
                ast.resourceType = (zId == 4) ? 2 : ((i % 3 == 0) ? 1 : 0);
                asteroids.push_back(ast);
            }
        };

        int nextShipId = 20;
        auto addShip = [&](const std::string& callsign, ShipArchetype arch, Faction fac,
                           bool hostile, int zId, Vec3d pos, Quat rot, FleetOrderType ord) {
            const auto& sp = getShipSpec(arch);
            NpcShip s;
            s.id = nextShipId++;
            s.callsign = callsign;
            s.archetype = arch;
            s.faction = fac;
            s.playerOwned = false;
            s.hostile = hostile;
            s.zoneId = zId;
            s.pos = pos;
            s.rot = rot;
            s.hull = sp.maxHull;
            s.maxHull = sp.maxHull;
            s.shield = sp.maxShield;
            s.maxShield = sp.maxShield;
            s.order = ord;
            s.targetZoneId = zId;
            s.waypointPos = pos;
            ships.push_back(s);
        };

        if (systemId == 14) {
            // ==================== CANONICAL S-14 CINDER REACH (7 ZONES, DOC 10) ====================
            zones = {
                {1, "Cinder Corona", "Z-01", "Corporate Lease (Helios)", "Scorched 0.18 AU inner corona hosting Helios Array-7 solar collectors.", Faction::Helios, 0.18, {-180000.0, 12000.0, -140000.0}, {-0.55f, 0.42f}, 0.85f, 0.55f},
                {2, "Vespera & Vespera-II", "Z-02", "Neutral Freeport (FMC)", "Port Vesper hub anchored above Vespera-II's ringed cratered horizon.", Faction::FMC, 0.72, {0.0, 0.0, 0.0}, {-0.15f, 0.12f}, 0.08f, 0.12f},
                {3, "The Anvil Belt", "Z-03", "Corporate Lease (VHI)", "Dense metallic M-type asteroid belt & VHI Foundry-09 arc-furnace smelter.", Faction::VHI, 1.45, {195000.0, -8000.0, -90000.0}, {0.26f, 0.30f}, 0.04f, 0.48f},
                {4, "Brimstone & Cryo-Moons", "Z-04", "Contested Frontier", "Banded ochre-violet ringed gas giant and Kestrel's Watch ice refinery.", Faction::FMC, 3.10, {360000.0, 18000.0, 160000.0}, {0.42f, -0.18f}, 0.01f, 0.35f},
                {5, "The Desync Graveyard", "Z-05", "Unclaimed Frontier (Lawless)", "2261 battlefield debris field: bisected TNS Indomitable & Driftborn ambushers.", Faction::Driftborn, 4.20, {-240000.0, -15000.0, 260000.0}, {-0.38f, -0.34f}, 0.01f, 0.40f},
                {6, "Cinder-Gate Stabilizer", "Z-06", "TOD Martial Law / Customs", "Colossal 14km superconducting jump-gate torus & TOD customs checkpoint.", Faction::TOD, 5.80, {120000.0, 24000.0, 460000.0}, {0.08f, -0.46f}, 0.01f, 0.10f},
                {7, "Driftborn Anchorage", "Z-07", "Outlaw Territory", "Scrapyard Nine welded mobile cruiser habitat deep in sensor-blind Oort dust.", Faction::Driftborn, 7.50, {-460000.0, -28000.0, 520000.0}, {-0.62f, -0.52f}, 0.00f, 0.72f}
            };

            bodies.push_back({"Vespera-II", 2, {1200.0, -23500.0, -18500.0}, 19800.0f, 2, true, 1.32f, 1.92f, Vec3{0.24f, 0.94f, 0.24f}.normalized(), {0.58f, 0.62f, 0.70f}, 0.3f, 0.0018f});
            bodies.push_back({"Vespera", 2, {-68000.0, 14000.0, -95000.0}, 28000.0f, 1, false, 1.4f, 2.0f, {0, 1, 0}, {0.82f, 0.44f, 0.28f}, 1.1f, 0.0012f});
            bodies.push_back({"Brimstone", 4, zones[3].anchorPos + Vec3d{36000.0, 14000.0, -78000.0}, 44000.0f, 3, true, 1.36f, 2.35f, Vec3{-0.18f, 0.96f, 0.21f}.normalized(), {0.88f, 0.68f, 0.44f}, 0.7f, 0.0025f});
            bodies.push_back({"Kestrel's Watch", 4, zones[3].anchorPos + Vec3d{-14000.0, -16500.0, -14000.0}, 12500.0f, 4, false, 1.4f, 2.0f, {0, 1, 0}, {0.55f, 0.76f, 0.94f}, 0.2f, 0.002f});
            bodies.push_back({"Gate-Shepherd Moon", 6, zones[5].anchorPos + Vec3d{-19500.0, -14500.0, -34000.0}, 16200.0f, 2, true, 1.38f, 2.12f, Vec3{0.34f, 0.91f, -0.22f}.normalized(), {0.64f, 0.68f, 0.74f}, 0.5f, 0.0015f});

            Station portVesper = makeStation(1, "PORT VESPER", "FMC Freeport & Drydock Hub", 2, Faction::FMC, 0, {260.0, 38.0, -780.0}, Quat::fromEuler(0.12f, -0.52f, 0.08f), 460.0f, false);
            portVesper.market[(int)CommodityId::SiliconWafers].stock = 14;
            portVesper.market[(int)CommodityId::SiliconWafers].consumptionPerMin = 6.0f;
            portVesper.market[(int)CommodityId::WaterCoolant].stock = 38;
            portVesper.market[(int)CommodityId::RefinedTitanium].stock = 65;
            portVesper.market[(int)CommodityId::IronNickelOre].stock = 180;
            portVesper.recomputePrices();
            stations.push_back(portVesper);

            Station foundry09 = makeStation(2, "FOUNDRY-09 SMELTER", "VHI Arc-Furnace Ore Refinery", 3, Faction::VHI, 2, zones[2].anchorPos + Vec3d{140.0, 20.0, -680.0}, Quat::fromEuler(0.05f, 0.35f, 0.0f), 480.0f, false);
            foundry09.market[(int)CommodityId::IronNickelOre].stock = 42;
            foundry09.market[(int)CommodityId::RefinedTitanium].stock = 290;
            foundry09.market[(int)CommodityId::SiliconWafers].stock = 220;
            foundry09.recomputePrices();
            stations.push_back(foundry09);

            Station helios7 = makeStation(3, "HELIOS ARRAY-7", "Solar Capacitor Collector Platform", 1, Faction::Helios, 3, zones[0].anchorPos + Vec3d{-120.0, 45.0, -620.0}, Quat::fromEuler(-0.08f, 0.4f, 0.12f), 420.0f, false);
            helios7.market[(int)CommodityId::Helium3Cells].stock = 310;
            helios7.recomputePrices();
            stations.push_back(helios7);

            Station kestrelWatch = makeStation(4, "KESTREL'S WATCH", "Cryo-Ice Refinery & Fuel Depot", 4, Faction::FMC, 4, zones[3].anchorPos + Vec3d{180.0, -40.0, -640.0}, Quat::fromEuler(0.08f, -0.45f, 0.0f), 400.0f, false);
            kestrelWatch.market[(int)CommodityId::WaterCoolant].stock = 340;
            kestrelWatch.recomputePrices();
            stations.push_back(kestrelWatch);

            Station cinderGate = makeStation(5, "CINDER-GATE RING", "14km Superconducting Stabilizer & TOD Shipyard", 6, Faction::TOD, 1, zones[5].anchorPos + Vec3d{0.0, 0.0, -1450.0}, Quat::fromEuler(0.06f, 0.34f, -0.05f), 950.0f, false);
            cinderGate.market[(int)CommodityId::Helium3Cells].stock = 48;
            cinderGate.recomputePrices();
            stations.push_back(cinderGate);

            Station scrapNine = makeStation(6, "SCRAPYARD NINE", "Driftborn Mobile Clan Anchorage [BLACK MARKET]", 7, Faction::Driftborn, 5, zones[6].anchorPos + Vec3d{0.0, 30.0, -720.0}, Quat::fromEuler(0.14f, -0.7f, 0.1f), 450.0f, true);
            scrapNine.recomputePrices();
            stations.push_back(scrapNine);

            spawnField(2, {180.0, 10.0, -560.0}, 52, 8.0f, 44.0f, 160.0f, 1350.0f, 1024u);
            spawnField(3, zones[2].anchorPos + Vec3d{0.0, 0.0, -420.0}, 95, 10.0f, 65.0f, 90.0f, 1650.0f, 3091u);
            spawnField(4, zones[3].anchorPos + Vec3d{0.0, 0.0, -450.0}, 45, 7.0f, 34.0f, 120.0f, 1250.0f, 4120u);
            spawnField(5, zones[4].anchorPos + Vec3d{0.0, 0.0, -400.0}, 40, 8.0f, 40.0f, 130.0f, 1200.0f, 5511u);
            spawnField(6, zones[5].anchorPos + Vec3d{0.0, 0.0, -1350.0}, 48, 9.0f, 48.0f, 420.0f, 2100.0f, 6612u);

            derelicts.push_back({1, "TNS INDOMITABLE (2261 WRECK)", 5, zones[4].anchorPos + Vec3d{-65.0, 14.0, -340.0}, Quat::fromEuler(0.28f, 0.65f, -0.35f), false, 2, 14, 100.0f, 0.0f});
            derelicts.push_back({2, "VHI DRIFT-POD 04 (SALVAGE)", 2, {-340.0, -26.0, -520.0}, Quat::fromEuler(-0.18f, 0.92f, 0.24f), false, 1, 18, 100.0f, 1.3f});

            attachPlayerFleet();
            addShip("VHI TRENCHER-07", ShipArchetype::Trencher, Faction::VHI, false, 2, {380.0, 72.0, -640.0}, Quat::fromEuler(0.03f, -1.1f, 0.0f), FleetOrderType::PatrolZone);
            addShip("TOD AEGIS-04", ShipArchetype::Aegis, Faction::TOD, false, 6, zones[5].anchorPos + Vec3d{220.0, 45.0, -1100.0}, Quat::fromEuler(0.0f, -0.6f, 0.0f), FleetOrderType::PatrolZone);
            addShip("VHI MAMMOTH-02", ShipArchetype::Mammoth, Faction::VHI, false, 3, zones[2].anchorPos + Vec3d{220.0, -25.0, -520.0}, Quat::identity(), FleetOrderType::PatrolZone);
            addShip("FMC ALBATROSS-01", ShipArchetype::Boreas, Faction::FMC, false, 6, zones[5].anchorPos + Vec3d{-120.0, -30.0, -1380.0}, Quat::fromEuler(0.0f, 0.2f, 0.0f), FleetOrderType::PatrolZone);
            addShip("DRF JACKAL-01", ShipArchetype::Jackal, Faction::Driftborn, true, 2, {-460.0, 60.0, -860.0}, Quat::identity(), FleetOrderType::PatrolZone);
            addShip("DRF JACKAL-02", ShipArchetype::Jackal, Faction::Driftborn, true, 5, zones[4].anchorPos + Vec3d{140.0, 40.0, -390.0}, Quat::identity(), FleetOrderType::PatrolZone);
            addShip("K-03 MANTIS-ALPHA", ShipArchetype::Mantis, Faction::Kestrel, true, 5, zones[4].anchorPos + Vec3d{-190.0, 55.0, -480.0}, Quat::identity(), FleetOrderType::PatrolZone);
            addShip("K-06 SYNAPSE-NODE", ShipArchetype::Synapse, Faction::Kestrel, true, 5, zones[4].anchorPos + Vec3d{-260.0, 30.0, -520.0}, Quat::identity(), FleetOrderType::PatrolZone);

            // Spawn EVA hostile K-04 Tick drones around TNS Indomitable!
            evaHostiles.push_back({1, "K-04 TICK DRONE", true, derelicts[0].pos + Vec3d{22.0, 6.0, 14.0}, {0,0,0}, 110.0f, 110.0f, 0.0f, false, false, 16});
            evaHostiles.push_back({2, "DRIFTBORN BOARDER", false, derelicts[0].pos + Vec3d{-18.0, -4.0, 20.0}, {0,0,0}, 100.0f, 100.0f, 0.0f, false, false, 14});
        } else {
            // ==================== PROCEDURAL HYDRATION FOR ALL OTHER 35 CANONICAL STAR SYSTEMS ====================
            uint32_t seed = static_cast<uint32_t>(systemId * 4999 + 773);
            std::string secLabel = (sdef.security >= 0.8f) ? "High Security" :
                                   (sdef.security >= 0.35f) ? "Moderate Security" :
                                   (sdef.security >= 0.0f) ? "Frontier / Lawless" : "KESTREL DEADZONE";

            zones = {
                {1, std::string(sdef.name) + " Inner Corona", "Z-01", secLabel, "Inner stellar flux zone & solar harvesters.", sysRt.currentOwner, 0.25, {-170000.0, 12000.0, -120000.0}, {-0.52f, 0.38f}, 0.65f, 0.45f},
                {2, std::string(sdef.primaryHub), "Z-02", secLabel, sdef.economicSummary, sysRt.currentOwner, 0.85, {0.0, 0.0, 0.0}, {-0.08f, 0.14f}, 0.06f, 0.14f},
                {3, std::string(sdef.name) + " Resource Belt", "Z-03", secLabel, "Rich metallic & silicon asteroid belt.", sysRt.currentOwner, 1.75, {185000.0, -9000.0, -85000.0}, {0.34f, 0.26f}, 0.03f, 0.46f},
                {4, std::string(sdef.name) + " Outer Rim", "Z-04", secLabel, "Gas giant / cryo-moon anchorage & wreckage.", sysRt.currentOwner, 3.40, {320000.0, 16000.0, 145000.0}, {0.36f, -0.26f}, 0.01f, 0.32f},
                {5, std::string(sdef.name) + " Stabilizer Gate", "Z-05", secLabel, "Interstellar Jump-Gate Stabilizer Ring.", sysRt.currentOwner, 5.20, {-140000.0, 22000.0, 380000.0}, {-0.26f, -0.42f}, 0.01f, 0.12f}
            };

            // Primary Planet matching the system's canonical Planetary Biome!
            int bType = (sdef.primaryBiome == PlanetaryBiome::VolcanicSulfur) ? 1 :
                        (sdef.primaryBiome == PlanetaryBiome::CryoIceGeyser) ? 4 :
                        (sdef.primaryBiome == PlanetaryBiome::HighlandBio) ? 5 : 2;
            Vec3 pShine = (bType == 1) ? Vec3{0.88f, 0.48f, 0.24f} :
                          (bType == 4) ? Vec3{0.52f, 0.82f, 0.98f} :
                          (bType == 5) ? Vec3{0.46f, 0.72f, 0.92f} : Vec3{0.62f, 0.64f, 0.68f};
            bodies.push_back({std::string(sdef.name) + " Prime", 2, {1800.0, -24000.0, -19500.0}, 20500.0f, bType, (systemId % 2 == 0), 1.34f, 1.96f, Vec3{0.22f, 0.94f, 0.24f}.normalized(), pShine, 0.4f, 0.0018f});
            bodies.push_back({std::string(sdef.name) + " Giant", 4, zones[3].anchorPos + Vec3d{34000.0, 12000.0, -76000.0}, 42000.0f, 3, true, 1.38f, 2.32f, Vec3{-0.20f, 0.95f, 0.22f}.normalized(), {0.82f, 0.66f, 0.48f}, 0.6f, 0.0022f});

            // Primary Hub Station (or Kestrel Hive in Deadzone!)
            int stKind = (sdef.owner == Faction::Kestrel) ? 6 :
                         (sdef.owner == Faction::Driftborn) ? 5 :
                         (sdef.owner == Faction::VHI) ? 2 :
                         (sdef.owner == Faction::Helios) ? 3 : 0;
            bool isBM = (sdef.owner == Faction::Driftborn || sdef.security <= 0.15f);
            Station hub = makeStation(1, sdef.primaryHub, sdef.economicSummary, 2, sysRt.currentOwner, stKind, {260.0, 38.0, -780.0}, Quat::fromEuler(0.10f, -0.48f, 0.06f), 480.0f, isBM);
            hub.market[clamp(sdef.primaryExport, 0, 18)].stock = 320;
            hub.market[clamp(sdef.primaryShortage, 0, 18)].stock = 12;
            hub.recomputePrices();
            stations.push_back(hub);

            // System Jump-Gate Stabilizer Ring in Zone 5
            Station gate = makeStation(2, std::string(sdef.name) + " STABILIZER RING", "14km Interstellar Jump-Gate", 5, sysRt.currentOwner, 1, zones[4].anchorPos + Vec3d{0.0, 0.0, -1350.0}, Quat::fromEuler(0.05f, 0.30f, -0.04f), 920.0f, false);
            gate.recomputePrices();
            stations.push_back(gate);

            spawnField(2, {190.0, 10.0, -560.0}, 40, 8.0f, 42.0f, 180.0f, 1280.0f, seed + 11u);
            spawnField(3, zones[2].anchorPos + Vec3d{0.0, 0.0, -400.0}, 75, 10.0f, 62.0f, 100.0f, 1600.0f, seed + 29u);
            spawnField(4, zones[3].anchorPos + Vec3d{0.0, 0.0, -420.0}, 40, 8.0f, 38.0f, 130.0f, 1200.0f, seed + 47u);

            // Procedural Derelict Wreck with rare MOD salvage
            int modSalvage = 14 + (systemId % 5);
            derelicts.push_back({1, std::string(sdef.code) + " CASCADE DERELICT", 3, zones[2].anchorPos + Vec3d{-95.0, 18.0, -360.0}, Quat::fromEuler(0.24f, 0.72f, -0.28f), false, systemId % 4, modSalvage, 100.0f, 0.0f});

            attachPlayerFleet();

            // Canonical Faction & Capital Ships matching the Cluster!
            if (sdef.owner == Faction::TOD) {
                addShip("TOD SOVEREIGN-FLAG", ShipArchetype::Sovereign, Faction::TOD, false, 2, {540.0, 110.0, -1120.0}, Quat::fromEuler(0.02f, -0.65f, 0.0f), FleetOrderType::PatrolZone);
                addShip("TOD VANGUARD-01", ShipArchetype::Vanguard, Faction::TOD, false, 2, {-280.0, 42.0, -720.0}, Quat::fromEuler(0.04f, 0.32f, 0.0f), FleetOrderType::PatrolZone);
                addShip("TOD CENSOR-09", ShipArchetype::Censor, Faction::TOD, false, 5, zones[4].anchorPos + Vec3d{160.0, 20.0, -980.0}, Quat::identity(), FleetOrderType::PatrolZone);
            } else if (sdef.owner == Faction::VHI) {
                addShip("VHI TITAN-REFINERY", ShipArchetype::Titan, Faction::VHI, false, 2, {480.0, 85.0, -1080.0}, Quat::fromEuler(0.02f, -0.5f, 0.0f), FleetOrderType::PatrolZone);
                addShip("VHI MASTIFF-SEC", ShipArchetype::Mastiff, Faction::VHI, false, 2, {-240.0, 35.0, -640.0}, Quat::identity(), FleetOrderType::PatrolZone);
                addShip("VHI GOLIATH-04", ShipArchetype::Goliath, Faction::VHI, false, 3, zones[2].anchorPos + Vec3d{220.0, -10.0, -560.0}, Quat::identity(), FleetOrderType::PatrolZone);
            } else if (sdef.owner == Faction::Helios) {
                addShip("SOL SOLSTICE-IX", ShipArchetype::SolsticeIX, Faction::Helios, false, 2, {440.0, 70.0, -960.0}, Quat::fromEuler(0.03f, -0.7f, 0.0f), FleetOrderType::PatrolZone);
                addShip("SOL PRISM-03", ShipArchetype::Prism, Faction::Helios, false, 2, {-220.0, 40.0, -660.0}, Quat::identity(), FleetOrderType::PatrolZone);
                addShip("SOL HELIOS-DART", ShipArchetype::HeliosDart, Faction::Helios, (law.factions[static_cast<int>(Faction::Helios)].rep <= -10.0f), 2, {-380.0, 20.0, -480.0}, Quat::identity(), FleetOrderType::PatrolZone);
            } else if (sdef.owner == Faction::Driftborn) {
                addShip("DRF NOMAD-ARK", ShipArchetype::NomadArk, Faction::Driftborn, false, 2, {440.0, 60.0, -980.0}, Quat::fromEuler(0.04f, -0.55f, 0.0f), FleetOrderType::PatrolZone);
                addShip("DRF HULK-MOTHER", ShipArchetype::HulkMother, Faction::Driftborn, false, 3, zones[2].anchorPos + Vec3d{180.0, 20.0, -520.0}, Quat::identity(), FleetOrderType::PatrolZone);
                addShip("DRF JACKAL-PACK", ShipArchetype::Jackal, Faction::Driftborn, true, 2, {-440.0, 50.0, -760.0}, Quat::identity(), FleetOrderType::PatrolZone);
            } else if (sdef.owner == Faction::Kestrel || sysRt.kestrelStage >= 2) {
                // Full Kestrel Deadzone Capital Armada!
                addShip("K-09 MONOLITH-PRIME", ShipArchetype::Monolith, Faction::Kestrel, true, 2, {340.0, 95.0, -1040.0}, Quat::fromEuler(0.05f, -0.62f, -0.04f), FleetOrderType::PatrolZone);
                addShip("K-08 ANVIL-CRUISER", ShipArchetype::Anvil, Faction::Kestrel, true, 2, {-260.0, 35.0, -780.0}, Quat::fromEuler(0.02f, 0.45f, 0.03f), FleetOrderType::PatrolZone);
                addShip("K-06 SYNAPSE-HUB", ShipArchetype::Synapse, Faction::Kestrel, true, 2, {-90.0, 48.0, -560.0}, Quat::identity(), FleetOrderType::PatrolZone);
                addShip("K-03 MANTIS-SWARM1", ShipArchetype::Mantis, Faction::Kestrel, true, 2, {-340.0, -20.0, -490.0}, Quat::identity(), FleetOrderType::PatrolZone);
                addShip("K-03 MANTIS-SWARM2", ShipArchetype::Mantis, Faction::Kestrel, true, 2, {210.0, -30.0, -510.0}, Quat::identity(), FleetOrderType::PatrolZone);
            } else {
                addShip("FMC HOMESTEAD-02", ShipArchetype::Homestead, Faction::FMC, false, 2, {340.0, 45.0, -780.0}, Quat::identity(), FleetOrderType::PatrolZone);
                addShip("NDS SAMARITAN-01", ShipArchetype::Samaritan, Faction::FMC, false, 2, {-210.0, 28.0, -610.0}, Quat::identity(), FleetOrderType::PatrolZone);
                addShip("DRF RAIDER-04", ShipArchetype::Jackal, Faction::Driftborn, true, 3, zones[2].anchorPos + Vec3d{-310.0, 40.0, -560.0}, Quat::identity(), FleetOrderType::PatrolZone);
            }

            evaHostiles.push_back({1, "K-04 TICK DRONE", true, derelicts[0].pos + Vec3d{18.0, 4.0, 12.0}, {0,0,0}, 115.0f, 115.0f, 0.0f, false, false, 16});
        }

        // Hydrate any Player-Built Modular Stations residing in this system!
        for (const auto& ps : empire.stations) {
            if (ps.systemId == systemId) {
                Station st = makeStation(100 + ps.id, ps.name, "PLAYER SOVEREIGN MODULAR STATION", ps.zoneId, Faction::Player, 7, ps.pos, Quat::identity(), 520.0f, true);
                st.playerOwned = true;
                st.playerStationId = ps.id;
                st.recomputePrices();
                stations.push_back(st);
            }
        }

        // Spawn physicalized Orbital Comms Relay Buoy in regulated systems
        if (sdef.security > 0.15f) {
            commsRelay.active = true;
            commsRelay.pos = {460.0, 95.0, -540.0};
            commsRelay.maxHp = 600.0f;
            commsRelay.hp = sysRt.commsRelayIntact ? 600.0f : 0.0f;
        } else {
            commsRelay.active = false;
            commsRelay.hp = 0.0f;
        }

        if (systemId != 14) {
            generateRadiantContracts(systemId);
        }

        eddyBeaconVisible = sysRt.slipEddyActive;
        eddyPos = {-380.0, 62.0, -460.0};
        playerActiveZone = 2;
        selectedMapZoneId = 2;
    }

    void generateRadiantContracts(int systemId) {
        const auto& sdef = getStarSystem(systemId);
        missions.clear();
        std::string sysLabel = std::string(sdef.code) + " " + sdef.name;
        int expComm = clamp(sdef.primaryExport, 0, 18);
        int shoComm = clamp(sdef.primaryShortage, 0, 18);
        int baseReward = 14000 + (systemId % 5) * 3500;
        missions.push_back({100 + systemId * 4, "SUPPLY SHORTAGE: " + std::string(commodityName(shoComm)),
                            sdef.primaryHub, "Deliver 2x " + std::string(commodityName(shoComm)) + " to " + sysLabel + " market.",
                            systemId, 2, baseReward, 0.0f, true, false});
        missions.push_back({101 + systemId * 4, "BELT EXTRACTION: " + sysLabel,
                            factionTag(sdef.owner), "Crack asteroids in " + sysLabel + " Resource Belt (Z-03).",
                            systemId, 3, baseReward + 4000, 0.0f, true, false});
        missions.push_back({102 + systemId * 4, "BLACK-BOX SALVAGE (" + std::string(sdef.code) + ")",
                            "MERIDIAN ARCHIVE", "EVA extract Black-Box from " + std::string(sdef.code) + " Cascade Derelict.",
                            systemId, 3, baseReward + 9000, 0.0f, true, false});
        missions.push_back({103 + systemId * 4, "PATROL & INTERCEPT (" + std::string(commodityName(expComm)) + ")",
                            factionTag(sdef.owner), "Neutralize 2 hostile raiders/Kestrel units threatening " + sysLabel + ".",
                            systemId, 2, baseReward + 12000, 0.0f, true, false});
    }

    // Build or expand a Player Modular Station in the active system (Doc 15 & Doc 20 §4!)
    bool buildPlayerStationModule(int moduleIdx, const Vec3d& nearPos) {
        if (moduleIdx < 0 || moduleIdx >= 15) return false;
        const auto& mod = allStationModules()[moduleIdx];
        if (playerCredits < mod.buildCostMC) {
            pushComms("STATION BUILDER", "Insufficient credits for " + std::string(mod.name) + " (" + std::to_string(mod.buildCostMC) + " MC).", {0.95f, 0.35f, 0.28f});
            return false;
        }
        playerCredits -= mod.buildCostMC;

        PlayerStation* target = nullptr;
        for (auto& ps : empire.stations) {
            if (ps.systemId == galaxy.activeSystemId) { target = &ps; break; }
        }
        if (!target) {
            PlayerStation ps;
            ps.id = empire.nextStationId++;
            ps.name = std::string(getStarSystem(galaxy.activeSystemId).name) + " FREEPORT HQ";
            ps.systemId = galaxy.activeSystemId;
            ps.zoneId = playerActiveZone;
            ps.pos = nearPos + Vec3d{-220.0, 35.0, -340.0};
            ps.moduleIds.push_back(moduleIdx);
            empire.stations.push_back(ps);
            target = &empire.stations.back();

            Station st;
            st.id = 100 + ps.id;
            st.name = ps.name;
            st.subtitle = "PLAYER SOVEREIGN MODULAR STATION";
            st.zoneId = ps.zoneId;
            st.faction = Faction::Player;
            st.stationKind = 7;
            st.blackMarket = true;
            st.playerOwned = true;
            st.playerStationId = ps.id;
            st.pos = ps.pos;
            st.dockingRadius = 520.0f;
            for (int c = 0; c < 19; ++c) { st.market[c].targetStock = 160; st.market[c].stock = 140; }
            st.recomputePrices();
            stations.push_back(st);
        } else {
            target->moduleIds.push_back(moduleIdx);
        }

        pushComms("EMPIRE CONSTRUCTION", std::string("Constructed ") + mod.code + " " + mod.name + " at " + target->name + "!", {0.32f, 0.94f, 0.56f});

        // Doc 20 §4: Administration Module claims Sector Sovereignty!
        if (mod.grantsSovereignty) {
            auto& sysRt = galaxy.systems[galaxy.activeSystemId - 1];
            const auto& sdef = getStarSystem(galaxy.activeSystemId);
            if (sdef.playerClaimable || sysRt.kestrelStage == 0) {
                sysRt.playerOwned = true;
                sysRt.currentOwner = Faction::Player;
                pushComms("SOVEREIGNTY CLAIMED", std::string(sdef.code) + " " + sdef.name + " is now under YOUR EMPIRE'S SOVEREIGNTY! (0% tax)", {0.98f, 0.78f, 0.24f});
            }
        }
        return true;
    }

    const Station* findNearestStation(const Vec3d& pos, double maxRange = 1e9) const {
        const Station* best = nullptr;
        double bestD = maxRange;
        for (const auto& s : stations) {
            double d = (s.pos - pos).length();
            if (d < bestD) { bestD = d; best = &s; }
        }
        return best;
    }

    Station* findNearestStationMut(const Vec3d& pos, double maxRange = 1e9) {
        Station* best = nullptr;
        double bestD = maxRange;
        for (auto& s : stations) {
            double d = (s.pos - pos).length();
            if (d < bestD) { bestD = d; best = &s; }
        }
        return best;
    }

    void spawnSparks(const Vec3d& pos, const Vec3& color, int count, float speed = 35.0f) {
        for (int i = 0; i < count; ++i) {
            uint32_t s = static_cast<uint32_t>(particles.size() * 7919 + i * 313 + static_cast<int>(simTime * 1000.0));
            Vec3 dir{
                noise::hashFloat2(i, 1, s) * 2.0f - 1.0f,
                noise::hashFloat2(i, 2, s) * 2.0f - 1.0f,
                noise::hashFloat2(i, 3, s) * 2.0f - 1.0f
            };
            SpaceParticle p;
            p.pos = pos;
            p.vel = Vec3d(dir.normalized() * (speed * (0.3f + 0.7f * noise::hashFloat2(i, 4, s))));
            p.color = color;
            p.size = 0.55f + 1.2f * noise::hashFloat2(i, 5, s);
            p.maxLife = 0.45f + 0.85f * noise::hashFloat2(i, 6, s);
            p.life = p.maxLife;
            particles.push_back(p);
        }
        if (particles.size() > 650) {
            particles.erase(particles.begin(), particles.begin() + (particles.size() - 650));
        }
    }

    // Dual-Tier Simulation Update (High-Attention local physics + Low-Attention 36-system galaxy/ecology/empire)
    void update(float rawDt, const Vec3d& playerPos, const Vec3d& playerVel,
                bool playerSilentRunning, bool playerFaradayHold, bool playerDecoyActive,
                float& outPlayerDamageTaken, float& outEvaDamageTaken) {
        float dt = rawDt * setaMultiplier;
        simTime += dt;
        campaign.totalPlayTimeSec += rawDt;
        outPlayerDamageTaken = 0.0f;
        outEvaDamageTaken = 0.0f;

        // Low-Attention 36-System Kestrel Ecology & Comms Relay recovery
        galaxy.updateEcology(dt);

        // Rotate celestial bodies & station centrifuges
        for (auto& b : bodies) b.rotationAngle += b.rotationSpeed * dt;
        for (auto& s : stations) s.centrifugeAngle += 0.22f * dt;

        // Tumble asteroids
        for (auto& a : asteroids) {
            Quat dq = Quat::fromAxisAngle(a.spinAxis, a.spinSpeed * dt);
            a.rot = (dq * a.rot).normalized();
            if (a.fissureGlow > 0.0f) a.fissureGlow = std::max(0.0f, a.fissureGlow - rawDt * 0.45f);
        }

        for (auto& d : derelicts) d.beaconPhase += rawDt * 2.4f;

        // Player Station passive industrial production & income tick
        for (auto& ps : empire.stations) {
            ps.productionTimer += dt;
            if (ps.productionTimer >= 15.0f) {
                ps.productionTimer = 0.0f;
                int inc = std::max(100, ps.totalIncomePerMin() / 4);
                playerCredits += inc;
            }
        }

        // Customs Scan logic in high-security TOD/VHI space (Doc 19 §5)
        const auto& curSysDef = getStarSystem(galaxy.activeSystemId);
        const auto& curSysRt = galaxy.systems[galaxy.activeSystemId - 1];
        if (curSysRt.commsRelayIntact && curSysDef.security >= 0.55f &&
            hasIllegalContraband(curSysRt.currentOwner) && !playerSilentRunning && !playerFaradayHold) {
            law.customsScanTimer += rawDt;
            law.customsScanProgress = clamp(law.customsScanTimer / 8.0f, 0.0f, 1.0f);
            if (law.customsScanTimer >= 8.0f) {
                law.customsScanTimer = 0.0f;
                law.customsAlert = true;
                law.addCrime(1, 6500, true);
                law.adjustRep(curSysRt.currentOwner, -4.0f);
                pushComms("CUSTOMS INTERDICTOR", "CONTRABAND DETECTED ON SCAN! CrimeStat escalated to CS-" + std::to_string(law.crimeStatTier) + " (+6,500 MC bounty).", {0.98f, 0.28f, 0.22f});
            }
        } else {
            law.customsScanTimer = std::max(0.0f, law.customsScanTimer - rawDt * 1.5f);
            law.customsScanProgress = clamp(law.customsScanTimer / 8.0f, 0.0f, 1.0f);
        }

        // Macro Economy tick
        static double econAccum = 0.0;
        econAccum += dt;
        if (econAccum >= 4.0) {
            econAccum = 0.0;
            for (auto& st : stations) {
                for (int c = 0; c < 6; ++c) {
                    float delta = (st.market[c].productionPerMin - st.market[c].consumptionPerMin) * (4.0f / 60.0f);
                    st.market[c].stock = clamp(st.market[c].stock + static_cast<int>(std::round(delta)), 4, 480);
                }
                st.recomputePrices();
            }
            if (!stations.empty()) {
                siliconBottleneckSeverity = clamp(1.0f - stations[0].market[(int)CommodityId::SiliconWafers].stock / 120.0f, 0.0f, 1.0f);
            }
        }

        // Update EVA Hostile Units (K-04 Ticks & Driftborn Boarders)
        for (auto& eh : evaHostiles) {
            if (eh.destroyed) continue;
            eh.fireTimer = std::max(0.0f, eh.fireTimer - rawDt);
            double dist = (playerPos - eh.pos).length();
            if (!eh.stunned && dist < 95.0) {
                Vec3d dir = (playerPos - eh.pos).normalized();
                if (dist > 14.0) eh.pos += dir * (4.5 * rawDt);
                if (eh.fireTimer <= 0.0f && dist < 55.0) {
                    eh.fireTimer = 1.6f;
                    outEvaDamageTaken += eh.isKestrelTick ? 7.5f : 11.0f;
                    spawnSparks(eh.pos + dir * 2.0, {1.0f, 0.35f, 0.15f}, 6, 18.0f);
                }
            }
        }

        // Update NPC & Player Fleet Ships
        for (auto& sh : ships) {
            if (sh.softDead) {
                sh.pos += sh.vel * dt;
                sh.rot = (Quat::fromAxisAngle({0.4f, 0.7f, 0.2f}, 0.18f * dt) * sh.rot).normalized();
                sh.thrustVisual = 0.0f;
                sh.radiatorGlow = std::max(0.02f, sh.radiatorGlow - dt * 0.1f);
                continue;
            }

            if (sh.ewStunTimer > 0.0f) {
                sh.ewStunTimer = std::max(0.0f, sh.ewStunTimer - rawDt);
                sh.vel *= std::max(0.0, 1.0 - 1.2 * rawDt);
                sh.pos += sh.vel * rawDt;
                sh.thrustVisual = 0.05f;
                continue;
            }

            const auto& sp = getShipSpec(sh.archetype);
            sh.shield = std::min(sh.maxShield, sh.shield + sp.maxShield * 0.025f * dt);
            sh.fireCooldown = std::max(0.0f, sh.fireCooldown - rawDt);
            sh.aiTimer += dt;

            Vec3d targetPos = sh.waypointPos;
            bool engagePlayer = false;
            int engageNpcIdx = -1;

            bool isEnemy = sh.hostile || (law.crimeStatTier >= 3 && sh.faction == Faction::TOD) ||
                           (sh.faction != Faction::Player && law.factions[static_cast<int>(sh.faction)].rep <= -20.0f);

            if (isEnemy) {
                double detectRange = playerSilentRunning ? 520.0 : 1850.0;
                double dPlayer = (playerPos - sh.pos).length();
                if (dPlayer < detectRange && !playerDecoyActive) {
                    engagePlayer = true;
                    targetPos = playerPos + Vec3d{std::cos(sh.aiTimer * 0.6) * 260.0, 40.0, std::sin(sh.aiTimer * 0.6) * 260.0};
                } else {
                    const auto& z = zones[clamp(sh.zoneId - 1, 0, (int)zones.size() - 1)];
                    targetPos = z.anchorPos + Vec3d{std::cos(sh.aiTimer * 0.14 + sh.id) * 650.0,
                                                    std::sin(sh.aiTimer * 0.21 + sh.id) * 90.0,
                                                    -420.0 + std::sin(sh.aiTimer * 0.14 + sh.id) * 650.0};
                }
            } else if (sh.playerOwned) {
                if (sh.order == FleetOrderType::EscortPlayer) {
                    sh.zoneId = playerActiveZone;
                    double ang = sh.id * 1.4 + 0.8;
                    targetPos = playerPos + Vec3d{std::cos(ang) * 95.0, 12.0, std::sin(ang) * 95.0};
                    if ((playerPos - sh.pos).length() > 8000.0) {
                        sh.pos = targetPos + Vec3d{140.0, 20.0, 180.0};
                        sh.vel = playerVel;
                    }
                    for (size_t j = 0; j < ships.size(); ++j) {
                        if (ships[j].hostile && !ships[j].softDead && (ships[j].pos - sh.pos).length() < 1600.0) {
                            engageNpcIdx = static_cast<int>(j);
                            targetPos = ships[j].pos + Vec3d{180.0, 25.0, 180.0};
                            break;
                        }
                    }
                } else if (sh.order == FleetOrderType::TradeSiliconRoute && stations.size() >= 2) {
                    bool headingTo0 = (static_cast<int>(sh.aiTimer / 22.0f) % 2) == 0;
                    int stIdx = headingTo0 ? 0 : 1;
                    sh.zoneId = stations[stIdx].zoneId;
                    targetPos = stations[stIdx].pos + Vec3d{std::cos(sh.aiTimer * 0.25) * 320.0, 35.0, std::sin(sh.aiTimer * 0.25) * 320.0};
                    if ((targetPos - sh.pos).length() > 6000.0) {
                        sh.pos = targetPos + Vec3d{220.0, 15.0, 240.0};
                        if (headingTo0) {
                            int profit = 2950;
                            playerCredits += profit;
                            stations[0].market[(int)CommodityId::SiliconWafers].stock = std::min(220, stations[0].market[(int)CommodityId::SiliconWafers].stock + 4);
                            stations[0].recomputePrices();
                            pushComms(sh.callsign, "Delivered 4 SCU Silicon Wafers (+" + std::to_string(profit) + " MC).", {0.32f, 0.88f, 0.56f});
                        }
                    }
                } else if (sh.order == FleetOrderType::MineAnvilBelt && zones.size() >= 3) {
                    sh.zoneId = 3;
                    targetPos = zones[2].anchorPos + Vec3d{std::cos(sh.aiTimer * 0.18 + sh.id) * 420.0, 18.0, -400.0 + std::sin(sh.aiTimer * 0.18) * 420.0};
                    if ((targetPos - sh.pos).length() > 6000.0) sh.pos = targetPos;
                    if (std::fmod(sh.aiTimer, 18.0f) < dt) {
                        int inc = 1650;
                        if (campaign.corporateDebtMC > 0) {
                            int garnish = inc / 5;
                            campaign.corporateDebtMC = std::max<int64_t>(0, campaign.corporateDebtMC - garnish);
                            inc -= garnish;
                        }
                        playerCredits += inc;
                    }
                } else if (sh.order == FleetOrderType::AttackHostiles) {
                    for (size_t j = 0; j < ships.size(); ++j) {
                        if (ships[j].hostile && !ships[j].softDead) {
                            engageNpcIdx = static_cast<int>(j);
                            sh.zoneId = ships[j].zoneId;
                            targetPos = ships[j].pos + Vec3d{220.0, 30.0, -180.0};
                            if ((targetPos - sh.pos).length() > 8000.0) sh.pos = targetPos + Vec3d{350.0, 40.0, 350.0};
                            break;
                        }
                    }
                } else {
                    const auto& z = zones[clamp(sh.targetZoneId - 1, 0, (int)zones.size() - 1)];
                    sh.zoneId = z.id;
                    targetPos = z.anchorPos + Vec3d{std::cos(sh.aiTimer * 0.15 + sh.id) * 480.0, 28.0, -460.0 + std::sin(sh.aiTimer * 0.15 + sh.id) * 480.0};
                    if ((targetPos - sh.pos).length() > 8000.0) sh.pos = targetPos + Vec3d{240.0, 0.0, 240.0};
                }
            } else {
                const auto& z = zones[clamp(sh.zoneId - 1, 0, (int)zones.size() - 1)];
                targetPos = z.anchorPos + Vec3d{std::cos(sh.aiTimer * 0.09 + sh.id * 1.9) * 580.0,
                                                std::sin(sh.aiTimer * 0.13 + sh.id) * 60.0,
                                                -620.0 + std::sin(sh.aiTimer * 0.09 + sh.id * 1.9) * 580.0};
            }

            Vec3d toTgt = targetPos - sh.pos;
            double dist = toTgt.length();
            if (dist > 6.0) {
                Vec3 dir = toTgt.normalized().toFloat();
                Quat desired = Quat::lookRotation(dir, {0, 1, 0});
                sh.rot = Quat::slerp(sh.rot, desired, clamp(sp.turnRate * dt, 0.0f, 1.0f));
                double desiredSpeed = std::min(dist * 0.35, static_cast<double>(sp.maxAccel * 3.8f));
                Vec3d desiredVel = toTgt.normalized() * desiredSpeed;
                Vec3d dv = desiredVel - sh.vel;
                double maxDv = sp.maxAccel * dt;
                if (dv.length() > maxDv) dv = dv.normalized() * maxDv;
                sh.vel += dv;
                sh.thrustVisual = clamp(static_cast<float>(desiredSpeed / 90.0), 0.15f, 1.0f);
            } else {
                sh.vel *= std::max(0.0, 1.0 - 1.5 * dt);
                sh.thrustVisual = 0.1f;
            }
            sh.pos += sh.vel * dt;

            if (engagePlayer && sh.fireCooldown <= 0.0f && (playerPos - sh.pos).length() < 1250.0) {
                Vec3 aim = (playerPos - sh.pos).normalized().toFloat();
                Projectile pr;
                pr.pos = sh.pos + Vec3d(aim * (sp.lengthM * 0.6f));
                pr.vel = sh.vel + Vec3d(aim * 780.0f);
                pr.color = (sh.faction == Faction::Kestrel) ? Vec3{1.0f, 0.35f, 0.12f} : Vec3{1.0f, 0.62f, 0.20f};
                pr.damage = sp.weaponDamage * 0.48f;
                pr.life = 2.2f;
                pr.fromPlayer = false;
                projectiles.push_back(pr);
                sh.fireCooldown = 1.25f;
            } else if (engageNpcIdx >= 0 && sh.fireCooldown <= 0.0f) {
                auto& tgt = ships[engageNpcIdx];
                if ((tgt.pos - sh.pos).length() < 1250.0) {
                    Vec3 aim = (tgt.pos - sh.pos).normalized().toFloat();
                    Projectile pr;
                    pr.pos = sh.pos + Vec3d(aim * (sp.lengthM * 0.6f));
                    pr.vel = sh.vel + Vec3d(aim * 920.0f);
                    pr.color = {0.42f, 0.85f, 1.0f};
                    pr.damage = sp.weaponDamage;
                    pr.life = 2.0f;
                    pr.fromPlayer = true;
                    projectiles.push_back(pr);
                    sh.fireCooldown = 0.65f;
                }
            }
        }

        // Update projectiles & collisions (both spacecraft & EVA hostiles!)
        for (int i = static_cast<int>(projectiles.size()) - 1; i >= 0; --i) {
            auto& p = projectiles[i];
            p.pos += p.vel * rawDt;
            p.life -= rawDt;
            bool hit = false;

            if (p.fromPlayer) {
                // Check EVA hostiles first
                for (auto& eh : evaHostiles) {
                    if (eh.destroyed) continue;
                    if ((eh.pos - p.pos).length() < 3.2) {
                        hit = true;
                        eh.hp -= p.damage;
                        spawnSparks(p.pos, {1.0f, 0.72f, 0.22f}, 10, 22.0f);
                        if (eh.hp <= 0.0f) {
                            eh.destroyed = true;
                            playerCargo[clamp(eh.lootCommodity, 0, 18)]++;
                            playerCredits += 4500;
                            pushComms("EVA COMBAT", eh.label + " neutralized! Salvaged 1x " + commodityName(eh.lootCommodity) + " (+4,500 MC).", {0.35f, 0.94f, 0.58f});
                        }
                        break;
                    }
                }
                // Check physicalized Orbital Comms Relay Buoy
                if (!hit && commsRelay.active && curSysRt.commsRelayIntact && (commsRelay.pos - p.pos).length() < 26.0) {
                    hit = true;
                    commsRelay.hp -= p.damage;
                    spawnSparks(p.pos, {0.35f, 0.85f, 1.0f}, 14, 38.0f);
                    if (commsRelay.hp <= 0.0f) {
                        commsRelay.hp = 0.0f;
                        galaxy.systems[galaxy.activeSystemId - 1].commsRelayIntact = false;
                        pushComms("EW SABOTAGE", "Orbital Comms Relay DESTROYED! Sector CrimeStat reporting OFFLINE.", {1.0f, 0.62f, 0.16f});
                        spawnSparks(commsRelay.pos, {1.0f, 0.55f, 0.12f}, 48, 82.0f);
                    }
                }
                if (!hit) {
                    for (auto& sh : ships) {
                        if (sh.playerOwned || sh.softDead) continue;
                        const auto& sp = getShipSpec(sh.archetype);
                        if ((sh.pos - p.pos).length() < sp.lengthM * 0.72) {
                            hit = true;
                            if (!sh.hostile) {
                                // Attacking civilian/faction ship triggers physicalized CrimeStat!
                                sh.hostile = true;
                                law.addCrime(1, 5000, curSysRt.commsRelayIntact);
                                law.adjustRep(sh.faction, -5.0f);
                            }
                            if (sh.shield > 0.0f) {
                                float absorb = std::min(sh.shield, p.damage);
                                sh.shield -= absorb;
                                sh.hull -= (p.damage - absorb);
                                spawnSparks(p.pos, {0.35f, 0.75f, 1.0f}, 12, 42.0f);
                            } else {
                                sh.hull -= p.damage;
                                spawnSparks(p.pos, {1.0f, 0.58f, 0.18f}, 18, 55.0f);
                            }
                            if (sh.hull <= 0.0f) {
                                sh.hull = 0.0f;
                                sh.softDead = true;
                                campaign.hostilesDestroyed++;
                                spawnSparks(sh.pos, {1.0f, 0.45f, 0.12f}, 42, 75.0f);
                                int bounty = static_cast<int>(std::min<int64_t>(125000, sp.priceMC / 30 + 6500));
                                if (sh.faction == Faction::Kestrel || sh.faction == Faction::Driftborn) {
                                    playerCredits += bounty;
                                    law.adjustRep(curSysRt.currentOwner, 2.5f);
                                    if (sh.faction == Faction::Kestrel) {
                                        // Reduce local Kestrel ecological mass!
                                        galaxy.systems[galaxy.activeSystemId - 1].kestrelOreMass =
                                            std::max(0.0f, galaxy.systems[galaxy.activeSystemId - 1].kestrelOreMass - 450.0f);
                                        if (galaxy.systems[galaxy.activeSystemId - 1].kestrelOreMass < 50.0f &&
                                            galaxy.systems[galaxy.activeSystemId - 1].kestrelStage > 0) {
                                            galaxy.systems[galaxy.activeSystemId - 1].kestrelStage--;
                                        }
                                        // Advance Arc 3 Kestrel Quarantine
                                        if (galaxy.activeSystemId >= 32 && campaign.arcs[2].stage <= 3) {
                                            std::string note;
                                            campaign.advanceArc(2, note);
                                            pushComms("PLOTLINE UPDATE", note, {0.32f, 0.94f, 0.62f});
                                        }
                                    }
                                    pushComms("COMBAT TELEMETRY", sh.callsign + " disabled (Soft-Death). Bounty +" + std::to_string(bounty) + " MC. EVA to extract core/salvage!", {0.35f, 0.92f, 0.55f});
                                    if (missions.size() >= 4 && !missions[3].completed) {
                                        missions[3].progress = std::min(1.0f, missions[3].progress + 0.5f);
                                        if (missions[3].progress >= 1.0f) {
                                            missions[3].completed = true;
                                            campaign.contractsCompleted++;
                                            playerCredits += missions[3].rewardMC;
                                            pushComms("FMC PATROL NET", "Contract complete: RAIDER & KESTREL INTERCEPT (+" + std::to_string(missions[3].rewardMC) + " MC).", {0.4f, 0.95f, 0.6f});
                                        }
                                    }
                                }
                            }
                            break;
                        }
                    }
                }
            } else {
                if ((playerPos - p.pos).length() < 18.0) {
                    hit = true;
                    outPlayerDamageTaken += p.damage;
                    spawnSparks(p.pos, {1.0f, 0.42f, 0.15f}, 14, 30.0f);
                }
            }

            if (hit || p.life <= 0.0f) {
                projectiles.erase(projectiles.begin() + i);
            }
        }

        // Update particles
        for (int i = static_cast<int>(particles.size()) - 1; i >= 0; --i) {
            auto& pt = particles[i];
            pt.pos += pt.vel * rawDt;
            pt.life -= rawDt;
            if (pt.life <= 0.0f) particles.erase(particles.begin() + i);
        }
    }
};

} // namespace meridian
