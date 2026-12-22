#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace meridian {

enum class Faction : int {
    FMC = 0,       // Free Meridian Compact (Neutral Freeport - Cobalt/Ochre)
    VHI = 1,       // Valkyrie Heavy Industries (Corporate Mining - Yellow/Gunmetal)
    TOD = 2,       // Terran Orbital Directorate (Naval Authority - Ceramic White/Orange)
    Helios = 3,    // Helios Syndicate (Solar Collectors - Gold Kapton/Graphite)
    Driftborn = 4, // Driftborn Clans (Outlaw Scavengers - Rust/Patchwork)
    Kestrel = 5,   // Kestrel Array (Corrupted Von Neumann Swarm - Obsidian/Amber-Red)
    Player = 6,    // Player Sovereign Empire (Emerald/Titanium)
    COUNT = 7
};

inline const char* factionTag(Faction f) {
    switch (f) {
        case Faction::FMC: return "FMC";
        case Faction::VHI: return "VHI";
        case Faction::TOD: return "TOD";
        case Faction::Helios: return "SOL";
        case Faction::Driftborn: return "DRF";
        case Faction::Kestrel: return "KST";
        case Faction::Player: return "EMP";
        default: return "UNK";
    }
}

inline const char* factionFullName(Faction f) {
    switch (f) {
        case Faction::FMC: return "Free Meridian Compact";
        case Faction::VHI: return "Valkyrie Heavy Industries";
        case Faction::TOD: return "Terran Orbital Directorate";
        case Faction::Helios: return "Helios Syndicate";
        case Faction::Driftborn: return "Driftborn Clans";
        case Faction::Kestrel: return "Kestrel Array Swarm";
        case Faction::Player: return "Independent Charter";
        default: return "Unclaimed";
    }
}

// Complete Canonical 38-Vessel Roster (Doc 09 — XS, S, M, L, XL, XXL)
enum class ShipArchetype : int {
    // Class XS (4)
    Mule4 = 0,
    Remora,
    Stiletto,
    WaspII,
    // Class S (8)
    Calypso,
    Jackal,
    Sparrow,
    Mantis,
    Pebble,
    KestrelIV,
    NautilusS,
    Corona,
    // Class M (9)
    Boreas,
    Drifter,
    Leech,
    Mastiff,
    Censor,
    Broadsword,
    Synapse,
    Horizon,
    HeliosDart,
    // Class L (9)
    Trencher,
    Homestead,
    HulkMother,
    Bastion,
    Centurion,
    Aegis,
    Samaritan,
    Prism,
    Mammoth,
    // Class XL (5)
    Goliath,
    NomadArk,
    Anvil,
    Vanguard,
    SolsticeIX,
    // Class XXL (3)
    Titan,
    Monolith,
    Sovereign,
    COUNT = 38
};

enum class HullVisualClass : int {
    SnubTug = 0,     // XS utility / breaching pod
    Shuttle = 1,     // S utility / prospector / sloop
    Fighter = 2,     // S combat interceptor / scout
    FreighterM = 3,  // M hauler / Q-ship / survey
    CorvetteM = 4,   // M combat corvette / gunship / EW yacht
    FrigateL = 5,    // L frigate / bulk hauler / cracker
    CapitalXL = 6,   // XL destroyer / super-freighter / ark
    FlagshipXXL = 7, // XXL fleet carrier / mobile refinery / monolith
    KestrelUnit = 8  // Asymmetric brutalist Kestrel Array truss-slab
};

struct ShipSpec {
    ShipArchetype archetype;
    const char* code;
    const char* name;
    const char* shipClass; // XS, S, M, L, XL, XXL
    const char* role;
    const char* manufacturer;
    Faction primaryFaction;
    HullVisualClass visualClass;
    float lengthM;
    float maxAccel;
    float turnRate;
    float maxHull;
    float maxShield;
    int cargoSCU;
    float baseCS;
    int64_t priceMC;
    float weaponDamage;
    float weaponHeat;
    int requiredRepTier; // 0=Neutral, 1=Friend(+10), 2=Ally(+20)
    bool hasFaradayHold;
    bool hasSpinalRailgun;
};

inline const std::array<ShipSpec, static_cast<size_t>(ShipArchetype::COUNT)>& allShipSpecs() {
    static const std::array<ShipSpec, 38> specs = {{
        // ==================== CLASS XS (4) ====================
        {ShipArchetype::Mule4,      "KHW-04",  "MULE-4",      "XS",  "Orbital Work Tug",          "Kovacs Heavy Works",          Faction::VHI,       HullVisualClass::SnubTug,     11.0f, 38.0f, 1.90f,   580.0f,   200.0f,    4,  8.0f,     42000,   16.0f, 0.09f, 0, false, false},
        {ShipArchetype::Remora,     "DRF-02",  "REMORA",      "XS",  "Clamp-Boarding Skiff",      "Driftborn Kitbash",           Faction::Driftborn, HullVisualClass::SnubTug,     12.5f, 44.0f, 2.00f,   640.0f,   220.0f,    2,  9.0f,     55000,   22.0f, 0.11f, 0, false, false},
        {ShipArchetype::Stiletto,   "ALO-12",  "STILETTO",    "XS",  "Assault Breaching Pod",     "Ares-Lockheed Orbital",       Faction::TOD,       HullVisualClass::SnubTug,     14.0f, 48.0f, 1.80f,   920.0f,   360.0f,    0,  9.5f,     85000,   28.0f, 0.12f, 1, false, false},
        {ShipArchetype::WaspII,     "SOL-09",  "WASP-II",     "XS",  "Carrier Point Interceptor", "Solstice Aerospace",          Faction::Helios,    HullVisualClass::Fighter,     13.5f, 56.0f, 2.20f,   620.0f,   340.0f,    0,  7.5f,     95000,   34.0f, 0.13f, 1, false, false},

        // ==================== CLASS S (8) ====================
        {ShipArchetype::Calypso,    "MMC-100", "CALYPSO",     "S",   "Utility Tug & Starter",     "Meridian Modular Consortium", Faction::FMC,       HullVisualClass::Shuttle,     22.0f, 34.0f, 1.35f,  1200.0f,   600.0f,   16, 18.0f,    180000,   38.0f, 0.14f, 0, false, false},
        {ShipArchetype::Jackal,     "DRF-11",  "JACKAL",      "S",   "Twin-Engine Scrap-Fighter", "Driftborn Scrap-Yards",       Faction::Driftborn, HullVisualClass::Fighter,     21.0f, 44.0f, 1.70f,   820.0f,   340.0f,    4, 14.0f,    310000,   44.0f, 0.18f, 0, false, false},
        {ShipArchetype::Sparrow,    "FMC-14",  "SPARROW",     "S",   "Militia Escort Fighter",    "Meridian Modular Consortium", Faction::FMC,       HullVisualClass::Fighter,     20.0f, 46.0f, 1.75f,  1050.0f,   520.0f,    4, 15.0f,    390000,   52.0f, 0.17f, 0, false, false},
        {ShipArchetype::Mantis,     "K-03",    "MANTIS",      "S",   "Swarm Interceptor",         "Kestrel Array",               Faction::Kestrel,   HullVisualClass::KestrelUnit, 19.0f, 50.0f, 1.90f,   760.0f,   440.0f,    0, 11.0f,    450000,   50.0f, 0.20f, 2, false, false},
        {ShipArchetype::Pebble,     "KHW-18",  "PEBBLE",      "S",   "Asteroid Prospector",       "Kovacs Heavy Works",          Faction::VHI,       HullVisualClass::Shuttle,     26.0f, 26.0f, 1.05f,  1650.0f,   750.0f,   32, 24.0f,    520000,   34.0f, 0.12f, 0, false, false},
        {ShipArchetype::KestrelIV,  "ALO-44",  "KESTREL-IV",  "S",   "Space Superiority Fighter", "Ares-Lockheed Orbital",       Faction::TOD,       HullVisualClass::Fighter,     23.0f, 49.0f, 1.80f,  1450.0f,   820.0f,    2, 14.5f,    640000,   68.0f, 0.19f, 1, false, false},
        {ShipArchetype::NautilusS,  "NDS-21",  "NAUTILUS-S",  "S",   "Deep-Recon & Survey Sloop", "Nautilus Deep Systems",       Faction::FMC,       HullVisualClass::Shuttle,     28.0f, 36.0f, 1.30f,  1500.0f,   900.0f,   20, 16.0f,    780000,   42.0f, 0.14f, 0, false, false},
        {ShipArchetype::Corona,     "SOL-19",  "CORONA",      "S",   "Solar-Skimming Stealth",    "Solstice Aerospace",          Faction::Helios,    HullVisualClass::Fighter,     24.0f, 52.0f, 1.85f,  1250.0f,   960.0f,    6,  8.5f,    920000,   60.0f, 0.15f, 1, true,  false},

        // ==================== CLASS M (9) ====================
        {ShipArchetype::Boreas,     "KHW-54",  "BOREAS",      "M",   "Medium Bulk Freighter",     "Kovacs Heavy Works",          Faction::VHI,       HullVisualClass::FreighterM,  58.0f, 21.0f, 0.72f,  4200.0f,  1800.0f,  160, 52.0f,   2450000,   65.0f, 0.22f, 0, false, false},
        {ShipArchetype::Drifter,    "MMC-58",  "DRIFTER",     "M",   "Modular Q-Ship Hauler",     "Meridian Modular Consortium", Faction::Driftborn, HullVisualClass::FreighterM,  58.0f, 25.0f, 0.85f,  3900.0f,  1650.0f,  110, 44.0f,   2900000,   88.0f, 0.24f, 0, true,  false},
        {ShipArchetype::Leech,      "K-05",    "LEECH",       "M",   "P-Grid Parasite Siphon",    "Kestrel Array",               Faction::Kestrel,   HullVisualClass::KestrelUnit, 46.0f, 30.0f, 1.05f,  3400.0f,  1900.0f,   12, 30.0f,   3400000,   92.0f, 0.25f, 2, false, false},
        {ShipArchetype::Mastiff,    "VHI-52",  "MASTIFF",     "M",   "Corporate Escort Gunship",  "Kovacs Heavy Works",          Faction::VHI,       HullVisualClass::CorvetteM,   52.0f, 27.0f, 0.90f,  4900.0f,  2100.0f,   40, 38.0f,   3850000,  135.0f, 0.30f, 1, false, false},
        {ShipArchetype::Censor,     "TOD-50",  "CENSOR",      "M",   "Customs Interdictor",       "Ares-Lockheed Orbital",       Faction::TOD,       HullVisualClass::CorvetteM,   50.0f, 32.0f, 1.02f,  4600.0f,  2300.0f,   28, 32.0f,   4100000,  140.0f, 0.29f, 1, false, false},
        {ShipArchetype::Broadsword, "ALO-62",  "BROADSWORD",  "M",   "Patrol & Assault Corvette", "Ares-Lockheed Orbital",       Faction::TOD,       HullVisualClass::CorvetteM,   64.0f, 30.0f, 0.95f,  5400.0f,  2600.0f,   32, 34.0f,   4800000,  185.0f, 0.45f, 1, false, true },
        {ShipArchetype::Synapse,    "K-06",    "SYNAPSE",     "M",   "Autonomous EW Relay Node",  "Kestrel Array",               Faction::Kestrel,   HullVisualClass::KestrelUnit, 56.0f, 26.0f, 0.92f,  4800.0f,  3100.0f,    0, 28.0f,   5100000,  125.0f, 0.26f, 2, false, false},
        {ShipArchetype::Horizon,    "NDS-68",  "HORIZON",     "M",   "Survey & Salvage Cruiser",  "Nautilus Deep Systems",       Faction::FMC,       HullVisualClass::FreighterM,  68.0f, 26.0f, 0.80f,  5100.0f,  2800.0f,  120, 46.0f,   5400000,  110.0f, 0.24f, 0, false, false},
        {ShipArchetype::HeliosDart, "SOL-48",  "HELIOS DART", "M",   "Stealth EW Courier Yacht",  "Solstice Aerospace",          Faction::Helios,    HullVisualClass::CorvetteM,   48.0f, 40.0f, 1.32f,  3800.0f,  2950.0f,   48, 16.0f,   6200000,  155.0f, 0.22f, 1, true,  false},

        // ==================== CLASS L (9) ====================
        {ShipArchetype::Trencher,   "VHI-140", "TRENCHER",    "L",   "Armored Bulk Ore-Hauler",   "Valkyrie Heavy Industries",   Faction::VHI,       HullVisualClass::FrigateL,   135.0f, 12.0f, 0.35f,  9500.0f,  3200.0f,  420,120.0f,  21500000,   95.0f, 0.25f, 0, false, false},
        {ShipArchetype::Homestead,  "FMC-150", "HOMESTEAD",   "L",   "Hydroponic Ag-Ark",         "Nautilus / MMC",              Faction::FMC,       HullVisualClass::FrigateL,   150.0f, 11.0f, 0.32f,  9200.0f,  3600.0f,  460,130.0f,  23000000,   85.0f, 0.24f, 0, false, false},
        {ShipArchetype::HulkMother, "DRF-165", "HULK-MOTHER", "L",   "Heavy Salvage Cruiser",     "Driftborn Scrap-Yards",       Faction::Driftborn, HullVisualClass::FrigateL,   165.0f, 13.0f, 0.36f, 11800.0f,  3400.0f,  380,145.0f,  24800000,  190.0f, 0.35f, 1, true,  false},
        {ShipArchetype::Bastion,    "K-07",    "BASTION",     "L",   "Heavy Defense Frigate",     "Kestrel Array",               Faction::Kestrel,   HullVisualClass::KestrelUnit,155.0f, 14.0f, 0.42f, 14200.0f,  6800.0f,   40,115.0f,  27000000,  260.0f, 0.40f, 2, false, true },
        {ShipArchetype::Centurion,  "TOD-160", "CENTURION",   "L",   "Marine Drop-Carrier",       "Ares-Lockheed Orbital",       Faction::TOD,       HullVisualClass::FrigateL,   160.0f, 15.0f, 0.40f, 13800.0f,  5800.0f,  180,125.0f,  29500000,  220.0f, 0.38f, 2, false, false},
        {ShipArchetype::Aegis,      "ALO-155", "AEGIS",       "L",   "Guided Missile Frigate",    "Ares-Lockheed Orbital",       Faction::TOD,       HullVisualClass::FrigateL,   155.0f, 16.0f, 0.45f, 13400.0f,  6400.0f,   90,110.0f,  28500000,  295.0f, 0.48f, 2, false, true },
        {ShipArchetype::Samaritan,  "NDS-170", "SAMARITAN",   "L",   "Fleet Repair & Med Tender", "Nautilus Deep Systems",       Faction::FMC,       HullVisualClass::FrigateL,   170.0f, 13.0f, 0.36f, 12500.0f,  6200.0f,  240,135.0f,  31200000,  120.0f, 0.28f, 1, false, false},
        {ShipArchetype::Prism,      "SOL-165", "PRISM",       "L",   "Drone-Swarm Frigate",       "Solstice Aerospace",          Faction::Helios,    HullVisualClass::FrigateL,   165.0f, 17.0f, 0.48f, 11900.0f,  7400.0f,  100, 92.0f,  33500000,  270.0f, 0.34f, 2, true,  false},
        {ShipArchetype::Mammoth,    "KHW-195", "MAMMOTH",     "L",   "Heavy Asteroid Cracker",    "Kovacs Heavy Works",          Faction::VHI,       HullVisualClass::FrigateL,   195.0f, 10.0f, 0.28f, 16500.0f,  5200.0f,  620,165.0f,  34000000,  180.0f, 0.32f, 1, false, false},

        // ==================== CLASS XL (5) ====================
        {ShipArchetype::Goliath,    "KHW-440", "GOLIATH",     "XL",  "Super-Freighter & Ark",     "Kovacs Heavy Works",          Faction::VHI,       HullVisualClass::CapitalXL,  440.0f,  8.0f, 0.18f, 34000.0f, 14000.0f, 1800,320.0f, 118000000,  260.0f, 0.40f, 2, false, false},
        {ShipArchetype::NomadArk,   "DRF-410", "NOMAD-ARK",   "XL",  "Hollowed-Asteroid Carrier", "Driftborn Foundries",         Faction::Driftborn, HullVisualClass::CapitalXL,  410.0f,  9.0f, 0.20f, 38000.0f, 12500.0f, 1400,350.0f, 125000000,  340.0f, 0.46f, 2, true,  false},
        {ShipArchetype::Anvil,      "K-08",    "ANVIL",       "XL",  "Kinetic Bombard Cruiser",   "Kestrel Array",               Faction::Kestrel,   HullVisualClass::KestrelUnit,390.0f, 10.0f, 0.24f, 42000.0f, 19000.0f,  120,280.0f, 138000000,  520.0f, 0.55f, 2, false, true },
        {ShipArchetype::Vanguard,   "ALO-380", "VANGUARD",    "XL",  "Spinal Siege Destroyer",    "Ares-Lockheed Orbital",       Faction::TOD,       HullVisualClass::CapitalXL,  380.0f, 11.0f, 0.26f, 44000.0f, 21000.0f,  220,260.0f, 145000000,  580.0f, 0.62f, 2, false, true },
        {ShipArchetype::SolsticeIX, "SOL-360", "SOLSTICE-IX", "XL",  "Deep-Science Rail Cruiser", "Solstice Aerospace",          Faction::Helios,    HullVisualClass::CapitalXL,  360.0f, 12.5f, 0.30f, 39000.0f, 24500.0f,  260,210.0f, 162000000,  540.0f, 0.50f, 2, true,  true },

        // ==================== CLASS XXL (3) ====================
        {ShipArchetype::Titan,      "VHI-880", "TITAN",       "XXL", "Mobile Ore Refinery",       "Kovacs Heavy Works",          Faction::VHI,       HullVisualClass::FlagshipXXL,880.0f,  5.5f, 0.10f, 95000.0f, 42000.0f, 6000,720.0f, 590000000,  480.0f, 0.55f, 2, false, false},
        {ShipArchetype::Monolith,   "K-09",    "MONOLITH",    "XXL", "Autonomous Dreadnought",    "Kestrel Array",               Faction::Kestrel,   HullVisualClass::KestrelUnit,920.0f,  6.5f, 0.12f,120000.0f, 58000.0f,  400,680.0f, 640000000,  890.0f, 0.72f, 2, false, true },
        {ShipArchetype::Sovereign,  "ALO-960", "SOVEREIGN",   "XXL", "Fleet Carrier & Drydock",   "Ares-Lockheed Orbital",       Faction::TOD,       HullVisualClass::FlagshipXXL,960.0f,  6.0f, 0.11f,115000.0f, 54000.0f, 3200,740.0f, 680000000,  760.0f, 0.65f, 2, false, true },
    }};
    return specs;
}

inline const ShipSpec& getShipSpec(ShipArchetype a) {
    size_t idx = static_cast<size_t>(a);
    if (idx >= static_cast<size_t>(ShipArchetype::COUNT)) idx = static_cast<size_t>(ShipArchetype::Calypso);
    return allShipSpecs()[idx];
}

// Commodities: 6 Legal Core Commodities + 8 Contraband Items (Doc 11 + Doc 19) + 5 Rare Modding Materials (Doc 22)
enum class CommodityId : int {
    // Core Industrial (0..5)
    IronNickelOre = 0,
    RawSilicon = 1,
    WaterCoolant = 2,
    RefinedTitanium = 3,
    SiliconWafers = 4,
    Helium3Cells = 5,
    // Illicit Contraband ILL-01..ILL-08 (6..13)
    RedlineStims = 6,
    ValkyrieBurn = 7,
    DriftSalt = 8,
    HeliosHaze = 9,
    KestrelCoreUnscrubbed = 10,
    DivertedIsotopes = 11,
    ForgedTransponder = 12,
    UnregWeaponChips = 13,
    // Rare Exploration / Modding Salvage MOD-01..MOD-05 (14..18)
    ModSupercondSpools = 14,   // MOD-01
    ModHeliosFoil = 15,        // MOD-02
    ModKestrelAlloy = 16,      // MOD-03
    ModLiquidHelium = 17,      // MOD-04
    ModOpticalGyros = 18,      // MOD-05
    COUNT = 19
};

inline bool isContraband(int idx) { return idx >= 6 && idx <= 13; }
inline bool isModMaterial(int idx) { return idx >= 14 && idx <= 18; }

inline const char* commodityName(int idx) {
    static const char* names[19] = {
        "Iron-Nickel Ore",
        "Raw Silicon",
        "Water & Cryo-Coolant",
        "Refined Titanium",
        "Silicon Wafers",
        "Helium-3 Cells",
        "ILL-01 Redline Stims",
        "ILL-02 Valkyrie-Burn",
        "ILL-03 Drift-Salt",
        "ILL-04 Helios Haze",
        "ILL-05 Kestrel Core [HOT]",
        "ILL-06 Diverted Isotopes",
        "ILL-07 Forged Transponder",
        "ILL-08 Unreg Weapon Chips",
        "MOD-01 Supercond Spools",
        "MOD-02 Helios Foil Sheets",
        "MOD-03 Kestrel Alloy",
        "MOD-04 Liquid-He Cells",
        "MOD-05 Optical Gyro-Chips"
    };
    return (idx >= 0 && idx < 19) ? names[idx] : "Unknown";
}

inline int commodityBasePrice(int idx) {
    static const int prices[19] = {
        95, 140, 185, 360, 620, 540,
        2100, 4060, 900, 7105, 26825, 20590, 12180, 8120,
        6400, 7200, 9800, 5600, 8400
    };
    return (idx >= 0 && idx < 19) ? prices[idx] : 100;
}

inline bool isContrabandIllegalIn(int commIdx, Faction jurisdiction) {
    if (!isContraband(commIdx)) return false;
    if (jurisdiction == Faction::Driftborn || jurisdiction == Faction::Player || jurisdiction == Faction::Kestrel) return false;
    if (jurisdiction == Faction::TOD || jurisdiction == Faction::VHI) return true;
    if (jurisdiction == Faction::FMC) {
        // Doc 19: FMC tolerates ILL-03 (Drift-Salt) and ILL-08 (Unreg Weapon Chips)
        return (commIdx != 8 && commIdx != 13);
    }
    if (jurisdiction == Faction::Helios) {
        // Doc 19: Helios bans ILL-02, ILL-06, ILL-07
        return (commIdx == 7 || commIdx == 11 || commIdx == 12);
    }
    return false;
}

} // namespace meridian
