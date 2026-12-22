#pragma once

#include "../core/math_types.hpp"
#include "ships_catalog.hpp"
#include <algorithm>
#include <array>
#include <string>
#include <vector>

namespace meridian {

// Doc 16 §2: Complete 19 Canonical Modular Armor Suites
struct ArmorSetSpec {
    int id;
    const char* name;
    Faction faction;
    const char* weightClass; // Light, Medium, Heavy
    float ballisticMitigation; // 0.10 .. 0.76
    float thermalMinC;
    float thermalMaxC;
    float radShieldMSv;
    bool fitsSmallCockpit; // Light/Utility fits XS-XXL; Medium fits M-XXL; Heavy locker-only (or EVA/boarding)
    int priceMC;
};

inline const std::array<ArmorSetSpec, 19>& allArmorSets() {
    static const std::array<ArmorSetSpec, 19> sets = {{
        { 0, "Apollo-9 Utility",     Faction::FMC,       "Light",  0.15f,  -90.0f, 110.0f,  150.0f, true,   4200},
        { 1, "Homestead-Ag Survey",  Faction::FMC,       "Medium", 0.28f, -110.0f, 135.0f,  400.0f, false,  6400},
        { 2, "Militia-Patch Heavy",  Faction::FMC,       "Heavy",  0.55f, -100.0f, 125.0f,  500.0f, false, 13200},
        { 3, "Aero-3 Flight IVA",    Faction::TOD,       "Light",  0.12f,  -65.0f,  90.0f,  180.0f, true,   3800},
        { 4, "Aegis-Sec Tactical",   Faction::TOD,       "Medium", 0.40f,  -80.0f, 100.0f,  300.0f, false, 11500},
        { 5, "Centurion-Siege",      Faction::TOD,       "Heavy",  0.68f, -105.0f, 130.0f,  580.0f, false, 18500},
        { 6, "Valkyrie-H Breacher",  Faction::TOD,       "Heavy",  0.70f, -110.0f, 140.0f,  600.0f, false, 28000},
        { 7, "Cinder-1 Refinery",    Faction::VHI,       "Light",  0.16f,  -85.0f, 180.0f,  280.0f, true,   3400},
        { 8, "Mastiff-Sec Corp",     Faction::VHI,       "Medium", 0.38f,  -90.0f, 125.0f,  320.0f, false,  9600},
        { 9, "Foundry-Pro Smelter",  Faction::VHI,       "Heavy",  0.35f, -120.0f, 240.0f,  850.0f, false, 14400},
        {10, "Corona-Gold Enviro",   Faction::Helios,    "Light",  0.10f, -210.0f, 320.0f, 2500.0f, true,  16800},
        {11, "Umbra Stealth EW",     Faction::Helios,    "Medium", 0.34f, -150.0f, 160.0f,  650.0f, false, 16800},
        {12, "Aegis-Sun Hard-Rad",   Faction::Helios,    "Heavy",  0.48f, -230.0f, 380.0f, 4200.0f, false, 21000},
        {13, "Tether 0G-Climber",    Faction::Driftborn, "Light",  0.14f,  -95.0f, 105.0f,  200.0f, true,   3100},
        {14, "Weld-Plate Salvage",   Faction::Driftborn, "Medium", 0.30f, -100.0f, 120.0f,  350.0f, false,  5900},
        {15, "Hulk-Breaker Heavy",   Faction::Driftborn, "Heavy",  0.62f, -115.0f, 135.0f,  520.0f, false, 14500},
        {16, "Wisp-Shell Recon",     Faction::Kestrel,   "Light",  0.24f, -160.0f, 190.0f,  750.0f, true,  19500},
        {17, "Synapse-Rig Drone",    Faction::Kestrel,   "Medium", 0.46f, -175.0f, 210.0f,  950.0f, false, 26000},
        {18, "Bastion-Exo Hardsuit", Faction::Kestrel,   "Heavy",  0.76f, -190.0f, 260.0f, 1800.0f, false, 38000},
    }};
    return sets;
}

// Doc 16 §3: Canonical Personal Weapons Catalog (Zero-G Recoil & Hull-Puncture)
struct PersonalWeaponSpec {
    int id;
    const char* name;
    const char* weaponClass;
    Faction faction;
    float damage;
    float fireInterval;
    float zeroGRecoil; // m/s impulse pushed backward in Zero-G when un-anchored!
    float rangeM;
    int magSize;
    int priceMC;
    bool isStun;
};

inline const std::array<PersonalWeaponSpec, 8>& allPersonalWeapons() {
    static const std::array<PersonalWeaponSpec, 8> wpns = {{
        {0, "ARC-SEALANT TORCH",    "Multi-Tool",  Faction::FMC,       18.0f, 0.12f, 0.00f,  16.0f, 999,    0, false},
        {1, "ALO M-14 Service",     "Sidearm",     Faction::TOD,       24.0f, 0.24f, 0.08f,  45.0f,  15,  850, false},
        {2, "MMC Vector-0G",        "Carbine",     Faction::FMC,       30.0f, 0.13f, 0.02f,  75.0f,  30, 2400, false},
        {3, "ALO BR-22 Garrison",   "Assault",     Faction::TOD,       44.0f, 0.15f, 0.42f, 180.0f,  25, 3100, false},
        {4, "VHI Breacher-8",       "Shotgun",     Faction::VHI,       78.0f, 0.65f, 1.15f,  28.0f,   8, 1950, false},
        {5, "TOD Arc-7 Stun",       "EM Stun",     Faction::TOD,       35.0f, 0.45f, 0.00f,  25.0f,  12, 2800, true },
        {6, "Driftborn Rivet-9",    "SMG",         Faction::Driftborn, 22.0f, 0.09f, 0.18f,  50.0f,  40, 1200, false},
        {7, "Helios Pulse-C",       "Thermal",     Faction::Helios,    52.0f, 0.28f, 0.00f, 120.0f,  20, 4500, false},
    }};
    return wpns;
}

// Hostile EVA / Boarding combat drone or raider spawned around derelicts & disabled hulls (Doc 04, Doc 13 §5, Doc 22 §3)
struct EvaHostileUnit {
    int id = 0;
    std::string label; // "K-04 TICK DRONE" or "DRIFTBORN BOARDER"
    bool isKestrelTick = true;
    Vec3d pos;
    Vec3d vel;
    float hp = 120.0f;
    float maxHp = 120.0f;
    float fireTimer = 0.0f;
    bool stunned = false;
    bool destroyed = false;
    int lootCommodity = 16; // MOD-03 Kestrel Alloy or ILL-05 Core
};

struct PersonalLoadoutState {
    int equippedArmorId = 0;      // Default: Apollo-9
    int equippedWeaponId = 2;     // Default: MMC Vector-0G Gyrojet Carbine
    std::array<bool, 19> ownedArmor{};
    std::array<bool, 8> ownedWeapons{};

    // Medical & Survival Consumables (Doc 16 §4)
    float health = 100.0f;        // 0..100 HP
    float radiationDose = 0.0f;   // 0..100 accumulated rads
    float redlineStimTimer = 0.0f;// Active Redline High-G combat stim boost
    int medPens = 3;
    int antiRadInjectors = 2;
    int o2Canisters = 2;
    int batteryCells = 2;

    // Personal M-Slate UI open state
    bool mSlateOpen = false;
    int mSlateTab = 0; // 0=ARMOR/WEAPONS/MEDS, 1=MOD-18 BENCH, 2=PLOTLINES & LOG, 3=CONTRABAND/LAW

    void initDefault() {
        ownedArmor.fill(false);
        ownedWeapons.fill(false);
        ownedArmor[0] = true; // Apollo-9
        ownedWeapons[0] = true; // Arc-Sealant Torch
        ownedWeapons[1] = true; // M-14
        ownedWeapons[2] = true; // Vector-0G
        equippedArmorId = 0;
        equippedWeaponId = 2;
        health = 100.0f;
        radiationDose = 0.0f;
        redlineStimTimer = 0.0f;
        medPens = 3;
        antiRadInjectors = 2;
        o2Canisters = 2;
        batteryCells = 2;
    }

    const ArmorSetSpec& currentArmor() const {
        return allArmorSets()[clamp(equippedArmorId, 0, 18)];
    }

    const PersonalWeaponSpec& currentWeapon() const {
        return allPersonalWeapons()[clamp(equippedWeaponId, 0, 7)];
    }

    bool useMedPen() {
        if (medPens <= 0 || health >= 99.5f) return false;
        medPens--;
        health = std::min(100.0f, health + 48.0f);
        return true;
    }

    bool useAntiRad() {
        if (antiRadInjectors <= 0 || radiationDose < 1.0f) return false;
        antiRadInjectors--;
        radiationDose = std::max(0.0f, radiationDose - 65.0f);
        return true;
    }
};

} // namespace meridian
