#pragma once

#include "../core/math_types.hpp"
#include "../core/noise.hpp"
#include "pgrid.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace meridian {

enum class Faction {
    FMC,      // Free Meridian Compact (Neutral Freeport - Cobalt/Ochre)
    VHI,      // Valkyrie Heavy Industries (Corporate Mining - Yellow/Gunmetal)
    TOD,      // Terran Orbital Directorate (Naval Authority - Ceramic White/Orange)
    Helios,   // Helios Syndicate (Solar Collectors - Gold Kapton/Graphite)
    Driftborn,// Driftborn Clans (Outlaw Scavengers - Rust/Patchwork)
    Kestrel   // Kestrel Array (Corrupted Von Neumann Swarm - Obsidian/Amber-Red)
};

inline const char* factionTag(Faction f) {
    switch (f) {
        case Faction::FMC: return "FMC";
        case Faction::VHI: return "VHI";
        case Faction::TOD: return "TOD";
        case Faction::Helios: return "SOL";
        case Faction::Driftborn: return "DRF";
        case Faction::Kestrel: return "KST";
    }
    return "UNK";
}

enum class ShipArchetype {
    Calypso,     // MMC-100 Starter Utility Tug (Class S)
    Pebble,      // KHW-18 Prospector (Class S)
    Boreas,      // KHW-54 Medium Bulk Freighter (Class M)
    Broadsword,  // ALO-62 Patrol & Assault Corvette (Class M)
    Trencher,    // VHI-140 Bulk Ore-Hauler (Class L)
    Jackal,      // DRF-11 Driftborn Raider (Class S)
    Mantis       // K-03 Kestrel Swarm Interceptor (Class S)
};

struct ShipSpec {
    ShipArchetype archetype;
    const char* code;
    const char* name;
    const char* shipClass;
    const char* manufacturer;
    float lengthM;
    float maxAccel;
    float turnRate;
    float maxHull;
    float maxShield;
    int cargoSCU;
    float baseCS;
    int priceMC;
    float weaponDamage;
    float weaponHeat;
};

inline const ShipSpec& getShipSpec(ShipArchetype a) {
    static const std::array<ShipSpec, 7> specs = {{
        {ShipArchetype::Calypso,    "MMC-100", "CALYPSO",    "S", "Meridian Modular Consortium", 22.0f, 34.0f, 1.35f, 1200.0f,  600.0f,  12, 18.0f,  180000,  38.0f, 0.14f},
        {ShipArchetype::Pebble,     "KHW-18",  "PEBBLE",     "S", "Kovacs Heavy Works",          26.0f, 26.0f, 1.05f, 1650.0f,  750.0f,  24, 24.0f,  520000,  32.0f, 0.12f},
        {ShipArchetype::Boreas,     "KHW-54",  "BOREAS",     "M", "Kovacs Heavy Works",          58.0f, 21.0f, 0.72f, 4200.0f, 1800.0f, 160, 52.0f, 2450000,  65.0f, 0.22f},
        {ShipArchetype::Broadsword, "ALO-62",  "BROADSWORD", "M", "Ares-Lockheed Orbital",       64.0f, 30.0f, 0.95f, 5400.0f, 2600.0f,  32, 34.0f, 4800000, 185.0f, 0.45f},
        {ShipArchetype::Trencher,   "VHI-140", "TRENCHER",   "L", "Valkyrie Heavy Industries",  135.0f, 12.0f, 0.35f, 9500.0f, 3200.0f, 420,120.0f,21500000,  80.0f, 0.25f},
        {ShipArchetype::Jackal,     "DRF-11",  "JACKAL",     "S", "Driftborn Scrap-Yards",       21.0f, 42.0f, 1.65f,  780.0f,  320.0f,   4, 14.0f,  310000,  42.0f, 0.18f},
        {ShipArchetype::Mantis,     "K-03",    "MANTIS",     "S", "Kestrel Array",               19.0f, 48.0f, 1.85f,  680.0f,  420.0f,   0, 11.0f,  450000,  48.0f, 0.20f},
    }};
    return specs[static_cast<size_t>(a)];
}

enum class CommodityId : int {
    IronNickelOre = 0,
    RawSilicon = 1,
    WaterCoolant = 2,
    RefinedTitanium = 3,
    SiliconWafers = 4,
    Helium3Cells = 5,
    COUNT = 6
};

inline const char* commodityName(int idx) {
    static const char* names[6] = {
        "Iron-Nickel Ore",
        "Raw Silicon",
        "Water & Cryo-Coolant",
        "Refined Titanium",
        "Silicon Wafers",
        "Helium-3 Cells"
    };
    return (idx >= 0 && idx < 6) ? names[idx] : "Unknown";
}

inline int commodityBasePrice(int idx) {
    static const int prices[6] = {95, 140, 185, 360, 620, 540};
    return (idx >= 0 && idx < 6) ? prices[idx] : 100;
}

struct ZoneInfo {
    int id = 0; // 1..7
    std::string name;
    std::string code;
    std::string security;
    std::string description;
    Faction owner = Faction::FMC;
    double orbitAU = 0.72;
    Vec3d anchorPos;     // 64-bit heliocentric world position (meters)
    Vec2 hexCoord;       // 2.5D Hex-Sector Tactical Map coordinates
    float ambientSolarHeat = 0.0f;
    float sensorClutter = 0.1f;
};

struct CelestialBody {
    std::string name;
    int zoneId = 2;
    Vec3d pos;
    float radius = 1000.0f;
    int bodyType = 0; // 0=Cinder Star, 1=Vespera Rust Planet, 2=Vespera-II Cratered Moon, 3=Brimstone Gas Giant, 4=Kestrel's Watch Ice Moon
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
    int buyPrice = 100;  // Station sells to player
    int sellPrice = 100; // Station buys from player
    float productionPerMin = 0.0f;
    float consumptionPerMin = 0.0f;
};

struct Station {
    int id = 0;
    std::string name;
    std::string subtitle;
    int zoneId = 2;
    Faction faction = Faction::FMC;
    int stationKind = 0; // 0=Port Vesper Hub, 1=Cinder-Gate Stabilizer Ring, 2=Foundry-09 Smelter, 3=Helios Array-7, 4=Kestrel's Watch Outpost, 5=Scrapyard Nine
    Vec3d pos;
    Quat rot = Quat::identity();
    float centrifugeAngle = 0.0f;
    float dockingRadius = 420.0f;
    std::array<StationMarketEntry, 6> market;

    void recomputePrices() {
        for (int i = 0; i < 6; ++i) {
            float ratio = static_cast<float>(market[i].stock) / std::max(1.0f, static_cast<float>(market[i].targetStock));
            // Scarcity multiplier (Doc 10 Silicon Wafer shortage can spike to +180%!)
            float mult = clamp(1.85f - ratio * 0.85f, 0.55f, 2.60f);
            int base = commodityBasePrice(i);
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
    int meshVariant = 0; // 0..3
    int resourceType = 0; // 0=Iron-Nickel, 1=Raw Silicon, 2=Water Ice
    float integrity = 100.0f; // Mined/cracked by mining laser
    float fissureGlow = 0.0f; // 0..1 glowing heated seam when being mined
    bool cracked = false;
};

struct DerelictWreck {
    int id = 0;
    std::string name;
    int zoneId = 5;
    Vec3d pos;
    Quat rot;
    bool blackBoxExtracted = false;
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
        case FleetOrderType::MineAnvilBelt: return "MINE ANVIL BELT";
        case FleetOrderType::TradeSiliconRoute: return "AUTO-TRADE SILICON";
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
    bool softDead = false; // Doc 03 §5.2 Soft Death derelict state!
    float repairProgress = 0.0f;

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
    int targetZone = 2;
    int rewardMC = 15000;
    float progress = 0.0f; // 0..1
    bool active = true;
    bool completed = false;
};

struct CommsMessage {
    std::string sender;
    std::string text;
    float timestamp = 0.0f;
    Vec3 color = {0.95f, 0.68f, 0.22f};
};

// Complete 64-bit Cinder Reach (System S-14) Simulation World
struct World {
    double simTime = 0.0;
    float setaMultiplier = 1.0f; // 1x..10x SETA time compression (Doc 00 §2)
    Vec3d sunPos = {-2.2e7, 5.5e6, -1.6e7}; // Cinder K2V star heliocentric reference

    std::vector<ZoneInfo> zones;
    std::vector<CelestialBody> bodies;
    std::vector<Station> stations;
    std::vector<Asteroid> asteroids;
    std::vector<DerelictWreck> derelicts;
    std::vector<NpcShip> ships;
    std::vector<Projectile> projectiles;
    std::vector<SpaceParticle> particles;
    std::vector<MissionContract> missions;
    std::vector<CommsMessage> commsLog;

    int playerCredits = 25000; // Starter + operational capital
    std::array<int, 6> playerCargo = {0, 0, 2, 0, 2, 0}; // 4 SCU initial manifest
    int playerActiveZone = 2;
    int selectedTargetShipId = -1;
    int selectedFleetShipId = 1;
    int selectedMapZoneId = 2;
    float siliconBottleneckSeverity = 0.85f;
    float vhiUnrestPct = 76.0f;

    // Helper: push a diegetic radio transmission into the Comms MFD
    void pushComms(const std::string& sender, const std::string& text, Vec3 col = {0.96f, 0.72f, 0.28f}) {
        commsLog.push_back({sender, text, static_cast<float>(simTime), col});
        if (commsLog.size() > 14) commsLog.erase(commsLog.begin());
    }

    int totalPlayerCargoSCU() const {
        int sum = 0;
        for (int c : playerCargo) sum += c;
        return sum;
    }

    Vec3 getSunDirectionFrom(const Vec3d& worldPos) const {
        return (sunPos - worldPos).normalized().toFloat();
    }

    // Compute physically modeled planetshine bounce light from nearest celestial body (Doc 06 §3)
    void getPlanetShine(const Vec3d& worldPos, Vec3& outDir, Vec3& outColor) const {
        outDir = {0.0f, -1.0f, 0.0f};
        outColor = {0.0f, 0.0f, 0.0f};
        double bestFactor = 0.0;
        for (const auto& b : bodies) {
            if (b.bodyType == 0) continue; // skip star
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

    void initCinderReach() {
        zones.clear();
        bodies.clear();
        stations.clear();
        asteroids.clear();
        derelicts.clear();
        ships.clear();
        projectiles.clear();
        particles.clear();
        missions.clear();
        commsLog.clear();

        // 7 Canonical Zones of Cinder Reach (System S-14, Doc 10)
        // Each zone anchor sits in 64-bit double-precision space separated by 120,000 - 800,000 meters
        // so Slip-Drive jumps are visceral and local 1:1 station/moon vistas stay crystal-sharp.
        zones = {
            {1, "Cinder Corona", "Z-01", "Corporate Lease (Helios)",
             "Scorched 0.18 AU inner corona hosting Helios Array-7 solar collectors.",
             Faction::Helios, 0.18, {-180000.0, 12000.0, -140000.0}, {-0.55f, 0.42f}, 0.85f, 0.55f},
            {2, "Vespera & Vespera-II", "Z-02", "Neutral Freeport (FMC)",
             "Port Vesper hub anchored above Vespera-II's ringed cratered horizon.",
             Faction::FMC, 0.72, {0.0, 0.0, 0.0}, {-0.15f, 0.12f}, 0.08f, 0.12f},
            {3, "The Anvil Belt", "Z-03", "Corporate Lease (VHI)",
             "Dense metallic M-type asteroid belt & VHI Foundry-09 arc-furnace smelter.",
             Faction::VHI, 1.45, {195000.0, -8000.0, -90000.0}, {0.26f, 0.30f}, 0.04f, 0.48f},
            {4, "Brimstone & Cryo-Moons", "Z-04", "Contested Frontier",
             "Banded ochre-violet ringed gas giant and Kestrel's Watch ice refinery.",
             Faction::FMC, 3.10, {360000.0, 18000.0, 160000.0}, {0.42f, -0.18f}, 0.01f, 0.35f},
            {5, "The Desync Graveyard", "Z-05", "Unclaimed Frontier (Lawless)",
             "2261 battlefield debris field: bisected TNS Indomitable & Driftborn ambushers.",
             Faction::Driftborn, 4.20, {-240000.0, -15000.0, 260000.0}, {-0.38f, -0.34f}, 0.01f, 0.40f},
            {6, "Cinder-Gate Stabilizer", "Z-06", "TOD Martial Law / Customs",
             "Colossal 14km superconducting jump-gate torus & TOD customs checkpoint.",
             Faction::TOD, 5.80, {120000.0, 24000.0, 460000.0}, {0.08f, -0.46f}, 0.01f, 0.10f},
            {7, "Driftborn Anchorage", "Z-07", "Outlaw Territory",
             "Scrapyard Nine welded mobile cruiser habitat deep in sensor-blind Oort dust.",
             Faction::Driftborn, 7.50, {-460000.0, -28000.0, 520000.0}, {-0.62f, -0.52f}, 0.00f, 0.72f}
        };

        // Celestial Bodies framed dramatically at true 1:1 vistas per zone!
        // Zone 2: Vespera-II cratered ringed moon right below Port Vesper + Vespera rust planet
        bodies.push_back({
            "Vespera-II", 2, {1200.0, -23500.0, -18500.0}, 19800.0f, 2, true, 1.32f, 1.92f,
            Vec3{0.24f, 0.94f, 0.24f}.normalized(), {0.58f, 0.62f, 0.70f}, 0.3f, 0.0018f
        });
        bodies.push_back({
            "Vespera", 2, {-68000.0, 14000.0, -95000.0}, 28000.0f, 1, false, 1.4f, 2.0f,
            {0, 1, 0}, {0.82f, 0.44f, 0.28f}, 1.1f, 0.0012f
        });
        // Zone 4: Brimstone banded ringed gas giant + Kestrel's Watch ice moon
        bodies.push_back({
            "Brimstone", 4, zones[3].anchorPos + Vec3d{36000.0, 14000.0, -78000.0}, 44000.0f, 3, true, 1.36f, 2.35f,
            Vec3{-0.18f, 0.96f, 0.21f}.normalized(), {0.88f, 0.68f, 0.44f}, 0.7f, 0.0025f
        });
        bodies.push_back({
            "Kestrel's Watch", 4, zones[3].anchorPos + Vec3d{-14000.0, -16500.0, -14000.0}, 12500.0f, 4, false, 1.4f, 2.0f,
            {0, 1, 0}, {0.55f, 0.76f, 0.94f}, 0.2f, 0.002f
        });
        // Zone 6: Giant cratered ringed moon behind Cinder-Gate Stabilizer Ring (matching Concept Art 03!)
        bodies.push_back({
            "Gate-Shepherd Moon", 6, zones[5].anchorPos + Vec3d{-7500.0, 4200.0, -24500.0}, 17200.0f, 2, true, 1.38f, 2.12f,
            Vec3{0.34f, 0.91f, -0.22f}.normalized(), {0.64f, 0.68f, 0.74f}, 0.5f, 0.0015f
        });

        // Stations across Cinder Reach
        auto makeStation = [&](int id, const std::string& name, const std::string& sub, int zId, Faction f,
                               int kind, Vec3d pos, Quat rot, float dockR) {
            Station s;
            s.id = id; s.name = name; s.subtitle = sub; s.zoneId = zId; s.faction = f;
            s.stationKind = kind; s.pos = pos; s.rot = rot; s.dockingRadius = dockR;
            for (int c = 0; c < 6; ++c) {
                s.market[c].targetStock = 160;
                s.market[c].stock = 140;
            }
            return s;
        };

        // Port Vesper (Zone 2 Hub) - positioned heroically ahead of starting flight path
        Station portVesper = makeStation(
            1, "PORT VESPER", "FMC Freeport & Drydock Hub", 2, Faction::FMC, 0,
            {260.0, 38.0, -780.0}, Quat::fromEuler(0.12f, -0.52f, 0.08f), 460.0f
        );
        // Doc 10 Bottleneck: Chronic Silicon Wafer & Water shortage at Port Vesper!
        portVesper.market[(int)CommodityId::SiliconWafers].stock = 14;
        portVesper.market[(int)CommodityId::SiliconWafers].consumptionPerMin = 6.0f;
        portVesper.market[(int)CommodityId::WaterCoolant].stock = 38;
        portVesper.market[(int)CommodityId::WaterCoolant].consumptionPerMin = 5.0f;
        portVesper.market[(int)CommodityId::RefinedTitanium].stock = 65;
        portVesper.market[(int)CommodityId::IronNickelOre].stock = 180;
        portVesper.recomputePrices();
        stations.push_back(portVesper);

        // Foundry-09 Smelter Complex (Zone 3)
        Station foundry09 = makeStation(
            2, "FOUNDRY-09 SMELTER", "VHI Arc-Furnace Ore Refinery", 3, Faction::VHI, 2,
            zones[2].anchorPos + Vec3d{140.0, 20.0, -680.0}, Quat::fromEuler(0.05f, 0.35f, 0.0f), 480.0f
        );
        foundry09.market[(int)CommodityId::IronNickelOre].stock = 42;
        foundry09.market[(int)CommodityId::RawSilicon].stock = 35;
        foundry09.market[(int)CommodityId::RefinedTitanium].stock = 290;
        foundry09.market[(int)CommodityId::RefinedTitanium].productionPerMin = 8.0f;
        foundry09.market[(int)CommodityId::SiliconWafers].stock = 220;
        foundry09.market[(int)CommodityId::SiliconWafers].productionPerMin = 5.0f;
        foundry09.recomputePrices();
        stations.push_back(foundry09);

        // Helios Array-7 (Zone 1)
        Station helios7 = makeStation(
            3, "HELIOS ARRAY-7", "Solar Capacitor Collector Platform", 1, Faction::Helios, 3,
            zones[0].anchorPos + Vec3d{-120.0, 45.0, -620.0}, Quat::fromEuler(-0.08f, 0.4f, 0.12f), 420.0f
        );
        helios7.market[(int)CommodityId::WaterCoolant].stock = 22;
        helios7.market[(int)CommodityId::Helium3Cells].stock = 310;
        helios7.market[(int)CommodityId::Helium3Cells].productionPerMin = 9.0f;
        helios7.recomputePrices();
        stations.push_back(helios7);

        // Kestrel's Watch Outpost (Zone 4)
        Station kestrelWatch = makeStation(
            4, "KESTREL'S WATCH", "Cryo-Ice Refinery & Fuel Depot", 4, Faction::FMC, 4,
            zones[3].anchorPos + Vec3d{180.0, -40.0, -640.0}, Quat::fromEuler(0.08f, -0.45f, 0.0f), 400.0f
        );
        kestrelWatch.market[(int)CommodityId::WaterCoolant].stock = 340;
        kestrelWatch.market[(int)CommodityId::WaterCoolant].productionPerMin = 11.0f;
        kestrelWatch.market[(int)CommodityId::Helium3Cells].stock = 240;
        kestrelWatch.recomputePrices();
        stations.push_back(kestrelWatch);

        // Cinder-Gate Stabilizer Ring (Zone 6 - Concept Art 03!)
        Station cinderGate = makeStation(
            5, "CINDER-GATE RING", "14km Superconducting Stabilizer & TOD Shipyard", 6, Faction::TOD, 1,
            zones[5].anchorPos + Vec3d{0.0, 0.0, -1450.0}, Quat::fromEuler(0.06f, 0.34f, -0.05f), 950.0f
        );
        cinderGate.market[(int)CommodityId::Helium3Cells].stock = 48;
        cinderGate.market[(int)CommodityId::RefinedTitanium].stock = 54;
        cinderGate.market[(int)CommodityId::SiliconWafers].stock = 160;
        cinderGate.recomputePrices();
        stations.push_back(cinderGate);

        // Scrapyard Nine (Zone 7)
        Station scrapNine = makeStation(
            6, "SCRAPYARD NINE", "Driftborn Mobile Clan Anchorage", 7, Faction::Driftborn, 5,
            zones[6].anchorPos + Vec3d{0.0, 30.0, -720.0}, Quat::fromEuler(0.14f, -0.7f, 0.1f), 450.0f
        );
        scrapNine.market[(int)CommodityId::SiliconWafers].stock = 190;
        scrapNine.market[(int)CommodityId::RefinedTitanium].stock = 180;
        scrapNine.recomputePrices();
        stations.push_back(scrapNine);

        // Populate Cratered Asteroids around Port Vesper (Zone 2), Anvil Belt (Zone 3), Graveyard (Zone 5), Cinder-Gate (Zone 6)
        int nextAstId = 1;
        auto spawnField = [&](int zId, const Vec3d& center, int count, float minR, float maxR,
                              float minDist, float maxDist, uint32_t seed) {
            for (int i = 0; i < count; ++i) {
                float a = noise::hashFloat2(i, 1, seed) * TAUf;
                float elev = (noise::hashFloat2(i, 2, seed) - 0.5f) * 0.55f;
                float dist = lerp(minDist, maxDist, noise::hashFloat2(i, 3, seed));
                Vec3d offset{
                    std::cos(a) * std::cos(elev) * dist,
                    std::sin(elev) * dist * 0.55,
                    std::sin(a) * std::cos(elev) * dist
                };
                Asteroid ast;
                ast.id = nextAstId++;
                ast.zoneId = zId;
                ast.pos = center + offset;
                ast.rot = Quat::fromEuler(
                    noise::hashFloat2(i, 4, seed) * TAUf,
                    noise::hashFloat2(i, 5, seed) * TAUf,
                    noise::hashFloat2(i, 6, seed) * TAUf
                );
                ast.spinAxis = Vec3{
                    noise::hashFloat2(i, 7, seed) - 0.5f,
                    noise::hashFloat2(i, 8, seed) - 0.5f,
                    noise::hashFloat2(i, 9, seed) - 0.5f
                }.normalized();
                ast.spinSpeed = 0.015f + 0.06f * noise::hashFloat2(i, 10, seed);
                ast.radius = lerp(minR, maxR, std::pow(noise::hashFloat2(i, 11, seed), 1.6f));
                ast.meshVariant = i % 4;
                ast.resourceType = (zId == 4) ? 2 : ((i % 3 == 0) ? 1 : 0);
                asteroids.push_back(ast);
            }
        };

        // Scenic foreground & belt asteroids around Zone 2 (kept clear of immediate spawn corridor)
        spawnField(2, {180.0, 10.0, -560.0}, 52, 8.0f, 44.0f, 160.0f, 1350.0f, 1024u);
        // Dense Anvil Belt (Zone 3)
        spawnField(3, zones[2].anchorPos + Vec3d{0.0, 0.0, -420.0}, 95, 10.0f, 65.0f, 90.0f, 1650.0f, 3091u);
        // Ring ice rocks near Zone 4
        spawnField(4, zones[3].anchorPos + Vec3d{0.0, 0.0, -450.0}, 45, 7.0f, 34.0f, 120.0f, 1250.0f, 4120u);
        // Graveyard rocks & debris (Zone 5)
        spawnField(5, zones[4].anchorPos + Vec3d{0.0, 0.0, -400.0}, 40, 8.0f, 40.0f, 130.0f, 1200.0f, 5511u);
        // Ring rocks streaming through Cinder-Gate (Zone 6)
        spawnField(6, zones[5].anchorPos + Vec3d{0.0, 0.0, -1350.0}, 48, 9.0f, 48.0f, 420.0f, 2100.0f, 6612u);

        // Derelict Wreck: TNS Indomitable (Zone 5 - Desync Graveyard) + salvage hull in Zone 2 outer edge
        derelicts.push_back({
            1, "TNS INDOMITABLE (2261 WRECK)", 5,
            zones[4].anchorPos + Vec3d{-65.0, 14.0, -340.0},
            Quat::fromEuler(0.28f, 0.65f, -0.35f), false, 100.0f, 0.0f
        });
        derelicts.push_back({
            2, "VHI DRIFT-POD 04 (SALVAGE)", 2,
            {-340.0, -26.0, -520.0},
            Quat::fromEuler(-0.18f, 0.92f, 0.24f), false, 100.0f, 1.3f
        });

        // Living Universe NPC & Player Fleet Ships!
        int nextShipId = 1;
        auto addShip = [&](const std::string& callsign, ShipArchetype arch, Faction fac,
                           bool owned, bool hostile, int zId, Vec3d pos, Quat rot, FleetOrderType ord) {
            const auto& sp = getShipSpec(arch);
            NpcShip s;
            s.id = nextShipId++;
            s.callsign = callsign;
            s.archetype = arch;
            s.faction = fac;
            s.playerOwned = owned;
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

        // Player's initial autonomous FMC fleet wing (matches UI_Concept_06!)
        addShip("MMC BOREAS-03", ShipArchetype::Boreas, Faction::FMC, true, false, 2,
                {115.0, 18.0, -310.0}, Quat::fromEuler(0.05f, -0.45f, 0.03f), FleetOrderType::TradeSiliconRoute);
        addShip("ALO ARCHER-02", ShipArchetype::Broadsword, Faction::FMC, true, false, 2,
                {-95.0, -10.0, -240.0}, Quat::fromEuler(-0.02f, 0.22f, 0.06f), FleetOrderType::EscortPlayer);
        addShip("KHW MINER-01", ShipArchetype::Pebble, Faction::FMC, true, false, 3,
                zones[2].anchorPos + Vec3d{-140.0, 22.0, -320.0}, Quat::identity(), FleetOrderType::MineAnvilBelt);

        // Ambient Living Universe Traffic (VHI Haulers, TOD Patrols, Driftborn Raiders, Kestrel Swarm!)
        addShip("VHI TRENCHER-07", ShipArchetype::Trencher, Faction::VHI, false, false, 2,
                {380.0, 72.0, -640.0}, Quat::fromEuler(0.03f, -1.1f, 0.0f), FleetOrderType::PatrolZone);
        addShip("TOD VIGILANT", ShipArchetype::Broadsword, Faction::TOD, false, false, 6,
                zones[5].anchorPos + Vec3d{220.0, 45.0, -1100.0}, Quat::fromEuler(0.0f, -0.6f, 0.0f), FleetOrderType::PatrolZone);
        addShip("VHI HAULER-12", ShipArchetype::Boreas, Faction::VHI, false, false, 3,
                zones[2].anchorPos + Vec3d{220.0, -25.0, -520.0}, Quat::identity(), FleetOrderType::PatrolZone);
        addShip("FMC ALBATROSS-01", ShipArchetype::Boreas, Faction::FMC, false, false, 6,
                zones[5].anchorPos + Vec3d{-120.0, -30.0, -1380.0}, Quat::fromEuler(0.0f, 0.2f, 0.0f), FleetOrderType::PatrolZone);

        // Hostile Driftborn Raiders & Kestrel Array Mantis Swarm!
        addShip("DRF JACKAL-01", ShipArchetype::Jackal, Faction::Driftborn, false, true, 2,
                {-460.0, 60.0, -860.0}, Quat::identity(), FleetOrderType::PatrolZone);
        addShip("DRF JACKAL-02", ShipArchetype::Jackal, Faction::Driftborn, false, true, 5,
                zones[4].anchorPos + Vec3d{140.0, 40.0, -390.0}, Quat::identity(), FleetOrderType::PatrolZone);
        addShip("K-03 MANTIS-ALPHA", ShipArchetype::Mantis, Faction::Kestrel, false, true, 5,
                zones[4].anchorPos + Vec3d{-190.0, 55.0, -480.0}, Quat::identity(), FleetOrderType::PatrolZone);
        addShip("K-03 MANTIS-BETA", ShipArchetype::Mantis, Faction::Kestrel, false, true, 3,
                zones[2].anchorPos + Vec3d{-320.0, 40.0, -680.0}, Quat::identity(), FleetOrderType::PatrolZone);

        // Canonical Cinder Reach Onboarding Contracts (Doc 10 §5)
        missions = {
            {1, "SILICON WAFER BOTTLENECK", "Port Vesper FMC",
             "Dock at Port Vesper [B] or mine/trade Silicon Wafers to stabilize Station Fabrication (+180% payout).",
             2, 18500, 0.25f, true, false},
            {2, "ANVIL BELT CORE-CRACKING", "Foundry-09 VHI",
             "Slip-Jump to Zone 3 (Anvil Belt) and extract Raw Silicon/Iron-Nickel using your Mining Laser [RMB].",
             3, 24000, 0.0f, true, false},
            {3, "TNS INDOMITABLE BLACK BOX", "Retired TOD Cmdr",
             "Jump to Zone 5 (Desync Graveyard), enter EVA, and recover the 2261 Flight Recorder from the wreck.",
             5, 42000, 0.0f, true, false},
            {4, "DRIFTBORN RAIDER INTERCEPT", "FMC Patrol Net",
             "Disable hostile Driftborn Jackal or Kestrel Mantis raiders threatening Cinder Reach trade lanes.",
             2, 31000, 0.0f, true, false}
        };

        pushComms("PORT VESPER ATC", "MMC-100 Calypso cleared on departure vector 042. Watch traffic near Ring Alpha.", {0.95f, 0.72f, 0.28f});
        pushComms("FMC MARKET NET", "ALERT: Silicon Wafers at +180% shortage across Port Vesper Equipment Dock.", {0.98f, 0.48f, 0.18f});
        pushComms("ALO ARCHER-02", "Wingman online on escort vector. Ready for sector orders on Tactical Map [M].", {0.42f, 0.85f, 0.62f});
    }

    const Station* findNearestStation(const Vec3d& pos, double maxRange = 1e9) const {
        const Station* best = nullptr;
        double bestD = maxRange;
        for (const auto& s : stations) {
            double d = (s.pos - pos).length();
            if (d < bestD) {
                bestD = d;
                best = &s;
            }
        }
        return best;
    }

    Station* findNearestStationMut(const Vec3d& pos, double maxRange = 1e9) {
        Station* best = nullptr;
        double bestD = maxRange;
        for (auto& s : stations) {
            double d = (s.pos - pos).length();
            if (d < bestD) {
                bestD = d;
                best = &s;
            }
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
        if (particles.size() > 600) {
            particles.erase(particles.begin(), particles.begin() + (particles.size() - 600));
        }
    }

    // Dual-tier simulation update (High-Attention local physics + Low-Attention macro economy/fleet)
    void update(float rawDt, const Vec3d& playerPos, const Vec3d& playerVel, float& outPlayerDamageTaken) {
        float dt = rawDt * setaMultiplier;
        simTime += dt;
        outPlayerDamageTaken = 0.0f;

        // Rotate celestial bodies & station centrifuges
        for (auto& b : bodies) b.rotationAngle += b.rotationSpeed * dt;
        for (auto& s : stations) s.centrifugeAngle += 0.22f * dt;

        // Tumble asteroids
        for (auto& a : asteroids) {
            Quat dq = Quat::fromAxisAngle(a.spinAxis, a.spinSpeed * dt);
            a.rot = (dq * a.rot).normalized();
            if (a.fissureGlow > 0.0f) a.fissureGlow = std::max(0.0f, a.fissureGlow - rawDt * 0.45f);
        }

        // Derelict distress beacons
        for (auto& d : derelicts) d.beaconPhase += rawDt * 2.4f;

        // Macro Economy tick (resource-honest production/consumption every few seconds)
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
            // Update bottleneck metric
            if (!stations.empty()) {
                siliconBottleneckSeverity = clamp(1.0f - stations[0].market[(int)CommodityId::SiliconWafers].stock / 120.0f, 0.0f, 1.0f);
            }
        }

        // Update NPC & Player Fleet Ships
        for (auto& sh : ships) {
            if (sh.softDead) {
                // Soft-dead hulk tumbles gently in vacuum (Doc 03 §5.2)
                sh.pos += sh.vel * dt;
                sh.rot = (Quat::fromAxisAngle({0.4f, 0.7f, 0.2f}, 0.18f * dt) * sh.rot).normalized();
                sh.thrustVisual = 0.0f;
                sh.radiatorGlow = std::max(0.02f, sh.radiatorGlow - dt * 0.1f);
                continue;
            }

            const auto& sp = getShipSpec(sh.archetype);
            sh.shield = std::min(sh.maxShield, sh.shield + sp.maxShield * 0.025f * dt);
            sh.fireCooldown = std::max(0.0f, sh.fireCooldown - rawDt);
            sh.aiTimer += dt;

            // Choose desired waypoint based on FleetOrderType
            Vec3d targetPos = sh.waypointPos;
            bool engagePlayer = false;
            int engageNpcIdx = -1;

            if (sh.hostile) {
                double dPlayer = (playerPos - sh.pos).length();
                if (dPlayer < 1800.0) {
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
                    // Teleport slip-jump with player if player jumped to a new zone
                    if ((playerPos - sh.pos).length() > 8000.0) {
                        sh.pos = targetPos + Vec3d{140.0, 20.0, 180.0};
                        sh.vel = playerVel;
                    }
                    // Look for nearby hostile to shoot
                    for (size_t j = 0; j < ships.size(); ++j) {
                        if (ships[j].hostile && !ships[j].softDead && (ships[j].pos - sh.pos).length() < 1600.0) {
                            engageNpcIdx = static_cast<int>(j);
                            targetPos = ships[j].pos + Vec3d{180.0, 25.0, 180.0};
                            break;
                        }
                    }
                } else if (sh.order == FleetOrderType::TradeSiliconRoute) {
                    // Shuttle between Foundry-09 (Zone 3) and Port Vesper (Zone 2) generating real credits!
                    bool headingToVesper = (static_cast<int>(sh.aiTimer / 22.0f) % 2) == 0;
                    int stIdx = headingToVesper ? 0 : 1;
                    sh.zoneId = stations[stIdx].zoneId;
                    targetPos = stations[stIdx].pos + Vec3d{std::cos(sh.aiTimer * 0.25) * 320.0, 35.0, std::sin(sh.aiTimer * 0.25) * 320.0};
                    if ((targetPos - sh.pos).length() > 6000.0) {
                        sh.pos = targetPos + Vec3d{220.0, 15.0, 240.0};
                        if (headingToVesper) {
                            int profit = 2650;
                            playerCredits += profit;
                            stations[0].market[(int)CommodityId::SiliconWafers].stock = std::min(220, stations[0].market[(int)CommodityId::SiliconWafers].stock + 4);
                            stations[0].recomputePrices();
                            pushComms(sh.callsign, "Delivered 4 SCU Silicon Wafers to Port Vesper (+" + std::to_string(profit) + " MC).", {0.32f, 0.88f, 0.56f});
                        }
                    }
                } else if (sh.order == FleetOrderType::MineAnvilBelt) {
                    sh.zoneId = 3;
                    targetPos = zones[2].anchorPos + Vec3d{std::cos(sh.aiTimer * 0.18 + sh.id) * 420.0, 18.0, -400.0 + std::sin(sh.aiTimer * 0.18) * 420.0};
                    if ((targetPos - sh.pos).length() > 6000.0) sh.pos = targetPos;
                    if (std::fmod(sh.aiTimer, 18.0f) < dt) {
                        playerCredits += 1450;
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
                } else if (sh.order == FleetOrderType::FlyToZone || sh.order == FleetOrderType::PatrolZone) {
                    const auto& z = zones[clamp(sh.targetZoneId - 1, 0, (int)zones.size() - 1)];
                    sh.zoneId = z.id;
                    targetPos = z.anchorPos + Vec3d{std::cos(sh.aiTimer * 0.15 + sh.id) * 480.0, 28.0, -460.0 + std::sin(sh.aiTimer * 0.15 + sh.id) * 480.0};
                    if ((targetPos - sh.pos).length() > 8000.0) sh.pos = targetPos + Vec3d{240.0, 0.0, 240.0};
                }
            } else {
                // Civilian / Faction traffic orbiting their zone landmarks
                const auto& z = zones[clamp(sh.zoneId - 1, 0, (int)zones.size() - 1)];
                targetPos = z.anchorPos + Vec3d{std::cos(sh.aiTimer * 0.09 + sh.id * 1.9) * 580.0,
                                                std::sin(sh.aiTimer * 0.13 + sh.id) * 60.0,
                                                -620.0 + std::sin(sh.aiTimer * 0.09 + sh.id * 1.9) * 580.0};
            }

            // Steering & Newtonian thrust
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

            // Weapons fire
            if (engagePlayer && sh.fireCooldown <= 0.0f && (playerPos - sh.pos).length() < 1150.0) {
                Vec3 aim = (playerPos - sh.pos).normalized().toFloat();
                Projectile pr;
                pr.pos = sh.pos + Vec3d(aim * (sp.lengthM * 0.6f));
                pr.vel = sh.vel + Vec3d(aim * 780.0f);
                pr.color = (sh.faction == Faction::Kestrel) ? Vec3{1.0f, 0.35f, 0.12f} : Vec3{1.0f, 0.62f, 0.20f};
                pr.damage = sp.weaponDamage * 0.55f;
                pr.life = 2.2f;
                pr.fromPlayer = false;
                projectiles.push_back(pr);
                sh.fireCooldown = 1.15f;
            } else if (engageNpcIdx >= 0 && sh.fireCooldown <= 0.0f) {
                auto& tgt = ships[engageNpcIdx];
                if ((tgt.pos - sh.pos).length() < 1200.0) {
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

        // Update projectiles & collisions
        for (int i = static_cast<int>(projectiles.size()) - 1; i >= 0; --i) {
            auto& p = projectiles[i];
            p.pos += p.vel * rawDt;
            p.life -= rawDt;
            bool hit = false;

            if (p.fromPlayer) {
                for (auto& sh : ships) {
                    if (sh.playerOwned || sh.softDead) continue;
                    const auto& sp = getShipSpec(sh.archetype);
                    if ((sh.pos - p.pos).length() < sp.lengthM * 0.72) {
                        hit = true;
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
                            spawnSparks(sh.pos, {1.0f, 0.45f, 0.12f}, 42, 75.0f);
                            int bounty = sh.hostile ? 8500 : 0;
                            if (bounty > 0) {
                                playerCredits += bounty;
                                pushComms("FMC SECURITY", sh.callsign + " disabled (Soft-Death). Bounty +" + std::to_string(bounty) + " MC.", {0.35f, 0.92f, 0.55f});
                                if (missions.size() >= 4 && !missions[3].completed) {
                                    missions[3].progress = std::min(1.0f, missions[3].progress + 0.5f);
                                    if (missions[3].progress >= 1.0f) {
                                        missions[3].completed = true;
                                        playerCredits += missions[3].rewardMC;
                                        pushComms("FMC PATROL NET", "Contract complete: DRIFTBORN RAIDER INTERCEPT (+" + std::to_string(missions[3].rewardMC) + " MC).", {0.4f, 0.95f, 0.6f});
                                    }
                                }
                            }
                        }
                        break;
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
