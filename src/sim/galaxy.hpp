#pragma once

#include "../core/math_types.hpp"
#include "ships_catalog.hpp"
#include <algorithm>
#include <array>
#include <string>
#include <vector>

namespace meridian {

// Doc 21 §6: Canonical Planetary Surface Biomes
enum class PlanetaryBiome : int {
    AirlessRegolith = 0, // 0.12-0.30G, 0 atm, -118C (Vespera-II / Luna / Shackleton-4)
    VolcanicSulfur  = 1, // 0.85G, 1.8 atm, +310C corrosive SO2 (Foundry-09 / Pyre-7 / Corona-V)
    CryoIceGeyser   = 2, // 0.34G, 0.2 atm, -195C cryo-vents (Beacon-4 / Kestrel's Watch)
    HighlandBio     = 3, // 0.96G, 1.0 atm, +16C breathable sky (Tau Ceti / Verdant Shelf / Haven-6)
    IrradiatedHulk  = 4  // 0.22G, 0 atm, -90C + 950 mSv rads (Rigel-9 / Hollow-Moon / Deadzone)
};

inline const char* biomeName(PlanetaryBiome b) {
    switch (b) {
        case PlanetaryBiome::AirlessRegolith: return "AIRLESS CRATERED REGOLITH MOON";
        case PlanetaryBiome::VolcanicSulfur:  return "SCORCHED VOLCANIC SULFUR WORLD";
        case PlanetaryBiome::CryoIceGeyser:   return "CRYO-ICE GEYSER WORLD";
        case PlanetaryBiome::HighlandBio:     return "HIGHLAND BIO-COLONY";
        case PlanetaryBiome::IrradiatedHulk:  return "IRRADIATED CASCADE / KESTREL LATTICE";
    }
    return "REGOLITH";
}

struct BiomeEnv {
    float gravityG;
    float surfaceTempC;
    float radiationMSv;
    Vec3 skyHorizonColor;
    Vec3 skyZenithColor;
    Vec3 hazeColor;
    float hazeDensity;
    Vec3 terrainTint;
};

inline BiomeEnv getBiomeEnv(PlanetaryBiome b) {
    switch (b) {
        case PlanetaryBiome::AirlessRegolith:
            return {0.28f, -118.0f, 120.0f, {0.14f, 0.11f, 0.09f}, {0.01f, 0.01f, 0.02f}, {0.16f, 0.13f, 0.10f}, 0.0011f, {0.92f, 0.90f, 0.88f}};
        case PlanetaryBiome::VolcanicSulfur:
            return {0.88f,  310.0f, 340.0f, {0.58f, 0.28f, 0.09f}, {0.16f, 0.07f, 0.03f}, {0.52f, 0.26f, 0.08f}, 0.0042f, {0.62f, 0.44f, 0.30f}};
        case PlanetaryBiome::CryoIceGeyser:
            return {0.34f, -195.0f, 210.0f, {0.18f, 0.36f, 0.48f}, {0.02f, 0.06f, 0.12f}, {0.26f, 0.46f, 0.62f}, 0.0026f, {0.72f, 0.88f, 1.00f}};
        case PlanetaryBiome::HighlandBio:
            return {0.96f,   16.0f,  35.0f, {0.42f, 0.64f, 0.88f}, {0.09f, 0.22f, 0.48f}, {0.38f, 0.54f, 0.72f}, 0.0018f, {0.62f, 0.74f, 0.56f}};
        case PlanetaryBiome::IrradiatedHulk:
            return {0.22f,  -90.0f, 920.0f, {0.26f, 0.11f, 0.08f}, {0.02f, 0.01f, 0.02f}, {0.30f, 0.14f, 0.09f}, 0.0024f, {0.50f, 0.46f, 0.48f}};
    }
    return {0.28f, -118.0f, 120.0f, {0.14f, 0.11f, 0.09f}, {0.01f, 0.01f, 0.02f}, {0.16f, 0.13f, 0.10f}, 0.0011f, {0.92f, 0.90f, 0.88f}};
}

// Doc 21 §1-5: Complete 36-System Galactic Star-Chart Directory
struct StarSystemDef {
    int id;               // 1..36 (S-01 .. S-36)
    const char* code;     // "S-14"
    const char* name;     // "Cinder Reach"
    const char* cluster;  // 1 of 6 Regional Clusters
    const char* spectral; // "G2V", "K2V", "B8V", "M4V", "DA3"
    Vec3 starColor;       // Physical blackbody starlight tint
    Faction owner;
    bool unclaimed;
    bool playerClaimable;
    float security;       // -1.0 (Kestrel Deadzone) .. 1.0 (Sol Core)
    Vec2 mapPos;          // Normalized 2D Galactic Star-Chart position [-1, 1]
    PlanetaryBiome primaryBiome;
    const char* primaryHub;
    const char* economicSummary;
    int primaryExport;    // CommodityId index
    int primaryShortage;  // CommodityId index
    std::array<int, 5> links; // Connected system IDs (0 = unused)
    int collapsedLink;        // Optional collapsed Stabilizer Ring target (opened by Operation Relink!)
    int slipBuoyLink;         // Optional Slip-Eddy anchor buoy link
};

inline const std::array<StarSystemDef, 36>& allStarSystems() {
    static const std::array<StarSystemDef, 36> sys = {{
        // ==================== CLUSTER 1: COREWARD TERRAN RING (S-01..S-06, TOD) ====================
        { 1, "S-01", "Sol",              "Coreward Terran Ring", "G2V",    {1.00f, 0.97f, 0.90f}, Faction::TOD,       false, false,  1.00f, {-0.84f,  0.58f}, PlanetaryBiome::AirlessRegolith, "Luna Orbital / Meridian Prime", "Capital Ships, Avionics, Antimatter, ALO HQ",       4, 3, { 2,  3,  6,  0, 0},  0,  0},
        { 2, "S-02", "Alpha Centauri",   "Coreward Terran Ring", "G2V",    {1.00f, 0.94f, 0.85f}, Faction::TOD,       false, false,  0.95f, {-0.68f,  0.70f}, PlanetaryBiome::HighlandBio,     "Centauri Naval Academy",        "Micro-Fab, Naval Academy, 1st Stabilizer Ring",     4, 1, { 1,  4,  5,  0, 0},  0,  0},
        { 3, "S-03", "Barnard's Star",   "Coreward Terran Ring", "M4V",    {1.00f, 0.62f, 0.42f}, Faction::TOD,       false, false,  0.90f, {-0.76f,  0.34f}, PlanetaryBiome::AirlessRegolith, "Barnard Fleet Anchorage",       "Naval Ordnance, Railgun Slugs, Fleet Drydocks",     3, 0, { 1,  6, 11,  0, 0},  0,  0},
        { 4, "S-04", "Tau Ceti",         "Coreward Terran Ring", "G8V",    {1.00f, 0.90f, 0.78f}, Faction::TOD,       false, false,  0.85f, {-0.46f,  0.66f}, PlanetaryBiome::HighlandBio,     "Ceti Highland Ag-Orbital",      "Highland Agriculture, Rations, Medical Supplies",   2, 4, { 2,  6, 15,  0, 0},  0,  0},
        { 5, "S-05", "Epsilon Eridani",  "Coreward Terran Ring", "K2V",    {1.00f, 0.82f, 0.62f}, Faction::TOD,       false, false,  0.80f, {-0.54f,  0.84f}, PlanetaryBiome::VolcanicSulfur,  "Eridani Customs Bastion",       "Eastern Customs Bastion, Fuel Hub, Trade Toll",     5, 3, { 2,  7, 23,  0, 0},  0,  0},
        { 6, "S-06", "Sirius-Gate",      "Coreward Terran Ring", "A1V",    {0.84f, 0.92f, 1.00f}, Faction::TOD,       false, false,  0.85f, {-0.58f,  0.46f}, PlanetaryBiome::AirlessRegolith, "Sirius Drydock & Tartarus-IV",  "Capital Drydocks, Sovereign Keels, Penal Hulk",     3, 4, { 1,  3,  4, 17, 0},  0,  0},

        // ==================== CLUSTER 2: THE BELTLINE FORGE (S-07..S-13, VHI) ====================
        { 7, "S-07", "Ceres-IV",         "The Beltline Forge",   "K3V",    {1.00f, 0.80f, 0.56f}, Faction::VHI,       false, false,  0.75f, {-0.34f,  0.86f}, PlanetaryBiome::AirlessRegolith, "VHI Capital / KHW Mega-Yard",   "VHI Capital, KHW HQ, Mega-Drydocks, Titanium",      3, 2, { 5,  8,  9, 12, 0},  0,  0},
        { 8, "S-08", "Foundry-09",       "The Beltline Forge",   "K1V",    {1.00f, 0.82f, 0.60f}, Faction::VHI,       false, false,  0.60f, {-0.26f,  0.58f}, PlanetaryBiome::VolcanicSulfur,  "Foundry-09 Mega-Smelter",       "Mega-Smelter, Labor Strike Flashpoint, Titanium",   3, 8, { 7, 10, 14,  0, 0},  0,  0},
        { 9, "S-09", "Crucible Belt",    "The Beltline Forge",   "K5V",    {1.00f, 0.74f, 0.50f}, Faction::VHI,       false, false,  0.65f, {-0.14f,  0.82f}, PlanetaryBiome::AirlessRegolith, "Crucible Ore Exchange",         "Triple Metallic Belts, Titan Mobile Refineries",    0, 2, { 7, 10, 13,  0, 0},  0,  0},
        {10, "S-10", "Anvil Spur",       "The Beltline Forge",   "M1V",    {1.00f, 0.68f, 0.46f}, Faction::VHI,       false, false,  0.60f, {-0.10f,  0.64f}, PlanetaryBiome::VolcanicSulfur,  "Anvil He-3 Skimming Rig",       "Gas Giant He-3 Skimming, VHI Ordnance Assembly",    5, 1, { 8,  9, 11, 23, 0},  0,  0},
        {11, "S-11", "Ironclad Gate",    "The Beltline Forge",   "K0V",    {1.00f, 0.85f, 0.65f}, Faction::VHI,       false, false,  0.70f, {-0.50f,  0.22f}, PlanetaryBiome::AirlessRegolith, "Ironclad Bulk Transfer",        "Joint TOD-VHI Bulk Freight Transfer Hub",           0, 5, { 3, 10, 12,  0, 0},  0,  0},
        {12, "S-12", "Slag-Drift",       "The Beltline Forge",   "M2V",    {1.00f, 0.66f, 0.44f}, Faction::VHI,       false, false,  0.45f, {-0.24f,  0.94f}, PlanetaryBiome::VolcanicSulfur,  "Slag-Drift Quarry Depot",       "Toxic Slag Quarries, Rare Earths, Smuggling Leak",  1, 6, { 7, 11, 29,  0, 0},  0,  0},
        {13, "S-13", "Pyre-7",           "The Beltline Forge",   "K4V",    {1.00f, 0.76f, 0.52f}, Faction::VHI,       false, false,  0.55f, { 0.04f,  0.86f}, PlanetaryBiome::VolcanicSulfur,  "Pyre-7 Mastiff Gunship Yard",   "Sulfur Solvents, Mercenary HQ, Mastiff Yards",      3, 4, { 9,  0,  0,  0, 0}, 28, 24},

        // ==================== CLUSTER 3: FRONTIER DRIFT (S-14..S-21, FMC & UNCLAIMED) ====================
        {14, "S-14", "Cinder Reach",     "Frontier Drift",       "K2V",    {1.00f, 0.85f, 0.66f}, Faction::FMC,       false, false,  0.40f, {-0.14f,  0.22f}, PlanetaryBiome::AirlessRegolith, "Port Vesper / Shackleton-4",    "Starting Hub, Port Vesper, Silicon Wafer +180%",    0, 4, { 8, 15, 17, 26, 0},  0,  0},
        {15, "S-15", "Crossroads",       "Frontier Drift",       "G5V",    {1.00f, 0.94f, 0.84f}, Faction::FMC,       false, false,  0.65f, {-0.28f,  0.40f}, PlanetaryBiome::HighlandBio,     "Crossroads FMC Capital",        "FMC Capital, MMC HQ, Open-Source Drydocks",         4, 0, { 4, 14, 16, 18,21},  0,  0},
        {16, "S-16", "Verdant Shelf",    "Frontier Drift",       "G6V",    {1.00f, 0.93f, 0.82f}, Faction::FMC,       false, false,  0.60f, {-0.16f,  0.42f}, PlanetaryBiome::HighlandBio,     "Shelf Bio-Orbital",             "Highland Bio-Colony, Food Breadbasket, Water Ice",  2, 3, {15, 18, 19,  0, 0},  0,  0},
        {17, "S-17", "Bastion Watch",    "Frontier Drift",       "K1V",    {1.00f, 0.83f, 0.62f}, Faction::TOD,       false, false,  0.70f, {-0.38f,  0.04f}, PlanetaryBiome::CryoIceGeyser,   "Bastion Quarantine Fortress",   "Northern Kestrel Quarantine Chokepoint",            3, 5, { 6, 14, 33,  0, 0},  0,  0},
        {18, "S-18", "Meridian Drift",   "Frontier Drift",       "F9V",    {0.96f, 0.96f, 1.00f}, Faction::FMC,       true,  true,   0.15f, { 0.02f,  0.14f}, PlanetaryBiome::AirlessRegolith, "Unclaimed Survey Beacon",       "PRIME PLAYER-CLAIMABLE SECTOR, Rich Silicon/Ti",    1, 4, {15, 16, 19, 20,31},  0,  0},
        {19, "S-19", "Beacon-4",         "Frontier Drift",       "M0V",    {1.00f, 0.72f, 0.50f}, Faction::FMC,       false, false,  0.30f, {-0.08f, -0.10f}, PlanetaryBiome::CryoIceGeyser,   "Beacon-4 Prospector Hub",       "Cryo-Ice Geysers, Western Kestrel Watch",           2, 3, {16, 18, 32,  0, 0},  0,  0},
        {20, "S-20", "Redline Flats",    "Frontier Drift",       "K3V",    {1.00f, 0.78f, 0.54f}, Faction::Driftborn, true,  true,   0.10f, { 0.16f,  0.22f}, PlanetaryBiome::VolcanicSulfur,  "Redline Dust Blindspot",        "PRIME PLAYER-CLAIMABLE SMUGGLER HAVEN",             6, 5, {18, 26,  0,  0, 0}, 27,  0},
        {21, "S-21", "Haven-6",          "Frontier Drift",       "G9V",    {1.00f, 0.88f, 0.72f}, Faction::FMC,       false, false,  0.45f, { 0.10f,  0.42f}, PlanetaryBiome::HighlandBio,     "Haven-6 Shipbreakers",          "Terraforming Co-op, Shipbreakers, Helios Bridge",   3, 1, {15, 23, 29,  0, 0},  0,  0},

        // ==================== CLUSTER 4: HELIOS CORONA (S-22..S-25, HELIOS) ====================
        {22, "S-22", "Helios Prime",     "Helios Corona",        "B8V",    {0.78f, 0.88f, 1.00f}, Faction::Helios,    false, false,  0.90f, { 0.52f,  0.74f}, PlanetaryBiome::VolcanicSulfur,  "Helios Prime Solar Spire",      "Helios Capital, Solstice HQ, Superconductors",      4, 2, {23, 24, 25,  0, 0},  0,  0},
        {23, "S-23", "Sunward Gate",     "Helios Corona",        "A4V",    {0.86f, 0.92f, 1.00f}, Faction::Helios,    false, false,  0.85f, { 0.30f,  0.64f}, PlanetaryBiome::AirlessRegolith, "Sunward Licensing Spire",       "High-Tech Trade Gate, Blueprint Licensing",         4, 0, { 5, 10, 21, 22, 0},  0,  0},
        {24, "S-24", "Aetheris",         "Helios Corona",        "DA3",    {0.88f, 0.96f, 1.00f}, Faction::Helios,    false, false,  0.80f, { 0.58f,  0.90f}, PlanetaryBiome::IrradiatedHulk,  "Aetheris Black Labs",           "White Dwarf Labs, Kestrel Core Sanitization",       5,10, {22, 25,  0,  0, 0},  0, 13},
        {25, "S-25", "Corona-V",         "Helios Corona",        "A2V",    {0.82f, 0.90f, 1.00f}, Faction::Helios,    false, false,  0.75f, { 0.70f,  0.54f}, PlanetaryBiome::VolcanicSulfur,  "Corona-V CME Siphon Array",     "CME Solar Siphons, Exotic Isotopes, Helios Haze",   5, 2, {22, 24,  0,  0, 0},  0, 30},

        // ==================== CLUSTER 5: THE RUST EXPANSE (S-26..S-31, DRIFTBORN & CASCADE) ====================
        {26, "S-26", "Broken-Chain",     "The Rust Expanse",     "K2V",    {1.00f, 0.78f, 0.56f}, Faction::Driftborn, false, false,  0.05f, { 0.30f,  0.14f}, PlanetaryBiome::AirlessRegolith, "Nomad-Ark Chop-Shop",           "Driftborn Nomad-Ark Hub, Transponder Scrubbing",   12, 3, {14, 20, 27, 28, 0},  0,  0},
        {27, "S-27", "Rigel-9",          "The Rust Expanse",     "B9V",    {0.80f, 0.86f, 1.00f}, Faction::Driftborn, true,  true,   0.00f, { 0.44f,  0.02f}, PlanetaryBiome::IrradiatedHulk,  "Collapsed Stabilizer Ring #2",  "2261 Cascade Ground Zero, Operation Relink",       14, 4, {26, 30, 31,  0, 0}, 20,  0},
        {28, "S-28", "Rust-Market",      "The Rust Expanse",     "M3V",    {1.00f, 0.64f, 0.42f}, Faction::Driftborn, false, false,  0.05f, { 0.52f,  0.28f}, PlanetaryBiome::VolcanicSulfur,  "Freeport Rust Black-Market",    "Contraband Capital, Black-Market Fences",           8, 6, {26, 29, 30,  0, 0}, 13,  0},
        {29, "S-29", "Ash-Rim",          "The Rust Expanse",     "K5V",    {1.00f, 0.72f, 0.48f}, Faction::Driftborn, false, false,  0.10f, { 0.36f,  0.42f}, PlanetaryBiome::IrradiatedHulk,  "Ash-Rim Wreck Anchorage",       "Radioactive Wreck Fields, Isotope Smuggling",      11, 2, {12, 21, 28,  0, 0},  0,  0},
        {30, "S-30", "Dead-Tether",      "The Rust Expanse",     "M4V",    {1.00f, 0.60f, 0.40f}, Faction::Driftborn, true,  true,   0.00f, { 0.66f, -0.02f}, PlanetaryBiome::IrradiatedHulk,  "Severed Orbital Elevator",      "Collapsed Elevator, Southern Kestrel Front",        0, 5, {27, 28, 35,  0, 0},  0, 25},
        {31, "S-31", "Ghost-Spire",      "The Rust Expanse",     "K6V",    {1.00f, 0.70f, 0.46f}, Faction::FMC,       true,  true,   0.05f, { 0.24f, -0.22f}, PlanetaryBiome::IrradiatedHulk,  "Elysium-Zero Megacity",         "PRIME PLAYER-CLAIMABLE MEGASTRUCTURE SECTOR",      14, 3, {18, 27, 34,  0, 0},  0,  0},

        // ==================== CLUSTER 6: THE KESTREL DEADZONE (S-32..S-36, KESTREL ARRAY) ====================
        {32, "S-32", "Iron-Veil",        "Kestrel Deadzone",     "M1V",    {1.00f, 0.58f, 0.36f}, Faction::Kestrel,   false, false, -1.00f, {-0.14f, -0.44f}, PlanetaryBiome::IrradiatedHulk,  "Kestrel Strip-Mining Lattice",  "Kestrel Vanguard Strip-Mining, Synapse Patrols",   16, 0, {19, 33, 34,  0, 0},  0,  0},
        {33, "S-33", "Deadzone Breach",  "Kestrel Deadzone",     "K4V",    {1.00f, 0.62f, 0.38f}, Faction::Kestrel,   false, false, -1.00f, {-0.38f, -0.52f}, PlanetaryBiome::IrradiatedHulk,  "KH-1 Hive Fabricator",          "Stage 3 KH-1 Hive Fabricator, K-08 Anvil Lines",   10, 0, {17, 32, 36,  0, 0},  0,  0},
        {34, "S-34", "Hollow-Moon",      "Kestrel Deadzone",     "M2V",    {1.00f, 0.56f, 0.36f}, Faction::Kestrel,   false, false, -1.00f, { 0.14f, -0.58f}, PlanetaryBiome::IrradiatedHulk,  "KH-2 Moon-Stripping Lattice",   "Stage 3 KH-2 Lattice, Leech & Tick Swarms",        16, 0, {31, 32, 35, 36, 0},  0,  0},
        {35, "S-35", "Terminus-0",       "Kestrel Deadzone",     "M5V",    {1.00f, 0.52f, 0.32f}, Faction::Kestrel,   false, false, -1.00f, { 0.48f, -0.52f}, PlanetaryBiome::IrradiatedHulk,  "Geometric Ship-Grinder Maw",    "Ship-Grinder Maw, Gravimetric Jamming Beacons",    16, 0, {30, 34, 36,  0, 0},  0,  0},
        {36, "S-36", "Omega-Core",       "Kestrel Deadzone",     "K0V",    {1.00f, 0.72f, 0.40f}, Faction::Kestrel,   false, false, -1.00f, { 0.04f, -0.84f}, PlanetaryBiome::IrradiatedHulk,  "Directive 04-OMEGA Nexus",      "Omega Nexus, K-09 Monoliths, 2218 Terran Probe",   10, 0, {33, 34, 35,  0, 0},  0,  0},
    }};
    return sys;
}

inline const StarSystemDef& getStarSystem(int sysId) {
    int idx = clamp(sysId - 1, 0, 35);
    return allStarSystems()[static_cast<size_t>(idx)];
}

// Live mutable galaxy state per star system (sovereignty, Kestrel ecological stage, collapsed rings, Slip-Buoys)
struct StarSystemRuntime {
    int systemId = 14;
    Faction currentOwner = Faction::FMC;
    bool playerOwned = false;
    bool discovered = false;
    int kestrelStage = 0;         // 0=None, 1=Scout Wisps, 2=Strip-Mining, 3=Hive Fabricator, 4=Anvil Push, 5=Monolith Core
    float kestrelOreMass = 0.0f;  // Mass-conserving ecological stockpile (Doc 13)
    bool commsRelayIntact = true; // Physical Comms Relay Buoy (Doc 19 — sabotage for zero CrimeStat!)
    float commsRelayTimer = 0.0f;
    bool slipEddyActive = false;  // Transient Slip-Eddy Anomaly discovered via [G] Gravimetric Ping (Doc 22)
    int slipEddyArchetype = 0;    // 0=Convoy Graveyard, 1=Cryo-Pocket, 2=Smuggler Backdoor, 3=Kestrel Listening Cache
    float slipEddyLifetime = 0.0f;
};

struct GalaxyState {
    int activeSystemId = 14;       // Starts in S-14 Cinder Reach (or Game Start location)
    int selectedGalaxySysId = 14;
    bool relinkRing1Repaired = false; // S-13 Pyre-7 <-> S-28 Rust-Market
    bool relinkRing2Repaired = false; // S-20 Redline Flats <-> S-27 Rigel-9
    bool slipBuoy13_24Deployed = false;
    bool slipBuoy25_30Deployed = false;
    float kestrelAggression = 1.0f;
    std::array<StarSystemRuntime, 36> systems;

    void init(float aggression = 1.0f) {
        kestrelAggression = aggression;
        relinkRing1Repaired = false;
        relinkRing2Repaired = false;
        slipBuoy13_24Deployed = false;
        slipBuoy25_30Deployed = false;
        const auto& defs = allStarSystems();
        for (int i = 0; i < 36; ++i) {
            auto& r = systems[i];
            r.systemId = defs[i].id;
            r.currentOwner = defs[i].owner;
            r.playerOwned = false;
            r.discovered = (defs[i].id == 14 || defs[i].id == 15 || defs[i].id == 8 || defs[i].id == 17 || defs[i].id == 26);
            r.commsRelayIntact = (defs[i].security > 0.05f);
            r.commsRelayTimer = 0.0f;
            r.slipEddyActive = (defs[i].id == 14 || defs[i].id == 27 || defs[i].id == 18);
            r.slipEddyArchetype = defs[i].id % 4;
            r.slipEddyLifetime = 3600.0f;
            if (defs[i].id >= 32) {
                r.kestrelStage = (defs[i].id == 36) ? 5 : (defs[i].id >= 33 ? 3 : 2);
                r.kestrelOreMass = r.kestrelStage * 1200.0f;
            } else if (defs[i].id == 17 || defs[i].id == 19 || defs[i].id == 31) {
                r.kestrelStage = 1;
                r.kestrelOreMass = 240.0f;
            } else {
                r.kestrelStage = 0;
                r.kestrelOreMass = 0.0f;
            }
        }
    }

    bool areSystemsConnected(int a, int b) const {
        if (a < 1 || a > 36 || b < 1 || b > 36 || a == b) return false;
        const auto& da = getStarSystem(a);
        for (int l : da.links) if (l == b) return true;
        if (da.collapsedLink == b) {
            if ((a == 13 && b == 28) || (a == 28 && b == 13)) return relinkRing1Repaired;
            if ((a == 20 && b == 27) || (a == 27 && b == 20)) return relinkRing2Repaired;
        }
        if (da.slipBuoyLink == b) {
            if ((a == 13 && b == 24) || (a == 24 && b == 13)) return slipBuoy13_24Deployed;
            if ((a == 25 && b == 30) || (a == 30 && b == 25)) return slipBuoy25_30Deployed;
        }
        return false;
    }

    // Mass-conserving Low-Attention Kestrel ecological expansion tick (Doc 13 §2)
    void updateEcology(float dtSim) {
        const auto& defs = allStarSystems();
        for (int i = 0; i < 36; ++i) {
            auto& r = systems[i];
            if (!r.commsRelayIntact && defs[i].security > 0.25f) {
                r.commsRelayTimer += dtSim;
                if (r.commsRelayTimer > 240.0f) {
                    r.commsRelayIntact = true;
                    r.commsRelayTimer = 0.0f;
                }
            }
            if (r.kestrelStage > 0 && kestrelAggression > 0.01f) {
                // Harvest asteroid mass proportional to stage
                r.kestrelOreMass += dtSim * (2.5f * r.kestrelStage) * kestrelAggression;
                if (r.kestrelStage < 5 && r.kestrelOreMass > (r.kestrelStage + 1) * 1600.0f) {
                    r.kestrelStage++;
                }
                // Stage 3+ Hive Fabricator dispatches Stage 1 Wisps to an adjacent unguarded system
                if (r.kestrelStage >= 3 && r.kestrelOreMass > 4200.0f) {
                    for (int nb : defs[i].links) {
                        if (nb >= 1 && nb <= 36 && systems[nb - 1].kestrelStage == 0 && defs[nb - 1].security < 0.75f) {
                            systems[nb - 1].kestrelStage = 1;
                            systems[nb - 1].kestrelOreMass = 180.0f;
                            r.kestrelOreMass -= 1400.0f;
                            break;
                        }
                    }
                }
            }
        }
    }
};

} // namespace meridian
