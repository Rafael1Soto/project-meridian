#pragma once

#include "../core/math_types.hpp"
#include "galaxy.hpp"
#include "ships_catalog.hpp"
#include <algorithm>
#include <array>
#include <string>
#include <vector>

namespace meridian {

// Doc 15 §2 + Doc 22 §4: All 14 Walkable Modular Station Kits + MOD-18 Research Lab
struct StationModuleSpec {
    int id;
    const char* code;
    const char* name;
    const char* role;
    int buildCostMC;
    int incomePerMinMC;
    int producesCommodity; // -1 if utility/defense/admin
    bool grantsSovereignty; // MOD-06 Armored CIC / Administration Module (Doc 20 §4)
    bool enablesModBench;   // MOD-18 Research & Ship Modding Lab (Doc 22 §4)
    bool enablesShipyard;   // MOD-05 Capital Drydock Gantry
};

inline const std::array<StationModuleSpec, 15>& allStationModules() {
    static const std::array<StationModuleSpec, 15> mods = {{
        { 0, "MOD-01", "UDC-4 Docking Ring",        "4x S/M Pads & Freight Airlock",    120000,   450, -1, false, false, false},
        { 1, "MOD-02", "Commercial Concourse",      "Split-Flap Atrium & Cantina",      185000,   920, -1, false, false, false},
        { 2, "MOD-03", "Centrifuge Habitat Ring",   "0.8G Crew Quarters & Workforce",   240000,  1100, -1, false, false, false},
        { 3, "MOD-04", "Heavy Ore Smelter",         "Refines Ore -> Refined Titanium",  310000,  1850,  3, false, false, false},
        { 4, "MOD-05", "Capital Drydock Gantry",    "S/M/L/XL Hull Construction",       620000,  2600, -1, false, false, true },
        { 5, "MOD-06", "Armored CIC / Admin Core",  "CLAIMS SECTOR SOVEREIGNTY",        480000,  1400, -1, true,  false, false},
        { 6, "MOD-07", "Hydroponic Ag-Dome",        "Produces Water/Bio & Crew Rations",165000,   880,  2, false, false, false},
        { 7, "MOD-08", "Cryo-Gas Fuel Refinery",    "Produces Helium-3 Fuel Cells",     290000,  1750,  5, false, false, false},
        { 8, "MOD-09", "Micro-Fabricator Array",    "Produces High-Demand Si Wafers",   410000,  2950,  4, false, false, false},
        { 9, "MOD-10", "Automated SCU Warehouse",   "Expands Station Trade Storage",    110000,   520, -1, false, false, false},
        {10, "MOD-11", "Solar & Radiator Spine",    "Power Grid & Heat Dissipation",    140000,   640, -1, false, false, false},
        {11, "MOD-12", "Deep-Space Sensor Array",   "Live Radar Net & Eddy Detection",  195000,   720, -1, false, false, false},
        {12, "MOD-13", "Orbital Munitions Plant",   "Railgun Slugs & Ship Ordnance",    360000,  2100, -1, false, false, false},
        {13, "MOD-14", "Defense Turret Bastion",    "Heavy Railgun Sector Defense",     340000,   800, -1, false, false, false},
        {14, "MOD-18", "MOD-18 Research & Tuning",  "Ship Modding & Core Sanitization", 380000,  1250, -1, false, true,  false},
    }};
    return mods;
}

struct PlayerStation {
    int id = 0;
    std::string name;
    int systemId = 14;
    int zoneId = 2;
    Vec3d pos{0, 0, 0};
    std::vector<int> moduleIds; // Indices into allStationModules()
    float productionTimer = 0.0f;

    bool hasModule(int modIdx) const {
        for (int m : moduleIds) if (m == modIdx) return true;
        return false;
    }

    int totalIncomePerMin() const {
        const auto& catalog = allStationModules();
        int sum = 0;
        for (int m : moduleIds) {
            if (m >= 0 && m < 15) sum += catalog[m].incomePerMinMC;
        }
        return sum;
    }
};

// Doc 22 §5: All 12 Zero-RNG Deterministic Ship Engineering Refits
struct ShipRefitSpec {
    int id;
    const char* name;
    const char* tier; // Mk.I, Mk.II, Mk.III
    const char* slot; // Hull, Propulsion, P-Grid, Radiators, Weapons, Sensors
    const char* gainDesc;
    const char* tradeoffDesc;
    int reqModCommodity; // CommodityId (14..18 = MOD-01..MOD-05, or 3=Refined Titanium)
    int reqModQty;
    int craftCostMC;
    // Live Gameplay Modifiers
    float accelMult;
    float hullMult;
    float weaponDmgMult;
    float weaponFireRateMult;
    float heatGenMult;
    float stealthIrMult;
    float stealthCsMult;
    float radarRangeMult;
};

inline const std::array<ShipRefitSpec, 12>& allShipRefits() {
    static const std::array<ShipRefitSpec, 12> refits = {{
        { 0, "Driftborn Stripped Frame",      "Mk.I",   "Hull",       "+9% Linear Accel",             "-18% Hull HP",               3, 4,  18000, 1.09f, 0.82f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f},
        { 1, "Kestrel Whipple Applique",      "Mk.III", "Hull",       "+32% Hull Kinetic Armor",      "-6% Maneuver Accel",        16, 2,  65000, 0.94f, 1.32f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f},
        { 2, "Over-Pressurized Bell Nozzles", "Mk.I",   "Propulsion", "+12% Peak Thruster Output",    "+14% IR Plume Heat",         3, 5,  22000, 1.12f, 1.00f, 1.00f, 1.00f, 1.14f, 1.14f, 1.00f, 1.00f},
        { 3, "Pre-Desync Low-Noise CryoPump", "Mk.III", "Propulsion", "-28% Thruster IR Signature",   "-8% Max Burn Thrust",       14, 2,  72000, 0.92f, 1.00f, 1.00f, 1.00f, 0.82f, 0.72f, 1.00f, 1.00f},
        { 4, "Overclocked P-Grid Busbars",    "Mk.II",  "P-Grid",     "+15% Reactor & Weapon Output", "+18% P-Grid Heat",          18, 2,  48000, 1.06f, 1.00f, 1.15f, 1.08f, 1.18f, 1.08f, 1.00f, 1.00f},
        { 5, "Supercond Spinal Capacitors",   "Mk.II",  "P-Grid",     "-25% Railgun Recharge Time",   "+10% EM Signature",         14, 2,  54000, 0.98f, 1.00f, 1.12f, 1.25f, 1.08f, 1.00f, 1.06f, 1.00f},
        { 6, "Helios Phase-Change Baffles",   "Mk.II",  "Radiators",  "+24% Silent-Run Heat Buffer",  "-4% Accel (Fin Mass)",      15, 2,  52000, 0.96f, 1.00f, 1.00f, 1.00f, 0.78f, 0.82f, 1.00f, 1.00f},
        { 7, "Aux Liquid-Helium Cold Sink",   "Mk.III", "Radiators",  "-40% External IR Signature",   "-5% Accel (Tank Mass)",     17, 2,  68000, 0.95f, 1.00f, 1.00f, 1.00f, 0.70f, 0.60f, 1.00f, 1.00f},
        { 8, "Tungsten-Carbide Barrels",      "Mk.I",   "Weapons",    "+16% Kinetic Weapon Damage",   "+15% Weapon Heat",           3, 6,  26000, 1.00f, 1.00f, 1.16f, 1.00f, 1.15f, 1.00f, 1.00f, 1.00f},
        { 9, "Quick-Cycle Autoloader Drum",   "Mk.II",  "Weapons",    "-18% Autocannon Reload Time",  "+10% Thermal Load",         18, 2,  46000, 1.00f, 1.00f, 1.00f, 1.18f, 1.10f, 1.00f, 1.00f, 1.00f},
        {10, "High-Gain Passive ESM Mast",    "Mk.II",  "Sensors",    "+30% Passive Sensor Range",    "+5% Radar Cross-Section",   15, 2,  44000, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.05f, 1.30f},
        {11, "Faraday Stealth Shroud Coat",   "Mk.III", "Sensors",    "-35% Active Radar CS Return",  "+12% Heat Retention",       16, 2,  78000, 1.00f, 1.00f, 1.00f, 1.00f, 1.12f, 1.05f, 0.65f, 1.00f},
    }};
    return refits;
}

struct EmpireState {
    std::vector<PlayerStation> stations;
    std::array<bool, 12> installedRefits{};
    std::array<bool, static_cast<size_t>(ShipArchetype::COUNT)> unlockedBlueprints{};
    std::array<bool, static_cast<size_t>(ShipArchetype::COUNT)> ownedShips{};
    int nextStationId = 1;
    int coresSanitized = 0;

    void initDefault() {
        stations.clear();
        installedRefits.fill(false);
        unlockedBlueprints.fill(false);
        ownedShips.fill(false);
        nextStationId = 1;
        coresSanitized = 0;
        // Starter civilian/frontier blueprints unlocked by default
        unlockedBlueprints[static_cast<size_t>(ShipArchetype::Mule4)] = true;
        unlockedBlueprints[static_cast<size_t>(ShipArchetype::Calypso)] = true;
        unlockedBlueprints[static_cast<size_t>(ShipArchetype::Pebble)] = true;
        unlockedBlueprints[static_cast<size_t>(ShipArchetype::Sparrow)] = true;
        unlockedBlueprints[static_cast<size_t>(ShipArchetype::NautilusS)] = true;
        unlockedBlueprints[static_cast<size_t>(ShipArchetype::Boreas)] = true;
        unlockedBlueprints[static_cast<size_t>(ShipArchetype::Drifter)] = true;
        unlockedBlueprints[static_cast<size_t>(ShipArchetype::Horizon)] = true;
        ownedShips[static_cast<size_t>(ShipArchetype::Calypso)] = true;
    }

    // Aggregate deterministic refit multipliers for live ship physics & combat
    void getRefitMultipliers(float& accelM, float& hullM, float& dmgM, float& rofM,
                             float& heatM, float& irM, float& csM, float& sensorM) const {
        accelM = hullM = dmgM = rofM = heatM = irM = csM = sensorM = 1.0f;
        const auto& catalog = allShipRefits();
        for (int i = 0; i < 12; ++i) {
            if (!installedRefits[i]) continue;
            accelM  *= catalog[i].accelMult;
            hullM   *= catalog[i].hullMult;
            dmgM    *= catalog[i].weaponDmgMult;
            rofM    *= catalog[i].weaponFireRateMult;
            heatM   *= catalog[i].heatGenMult;
            irM     *= catalog[i].stealthIrMult;
            csM     *= catalog[i].stealthCsMult;
            sensorM *= catalog[i].radarRangeMult;
        }
    }

    bool hasMod18Lab() const {
        for (const auto& s : stations) {
            if (s.hasModule(14)) return true;
        }
        return false;
    }
};

} // namespace meridian
