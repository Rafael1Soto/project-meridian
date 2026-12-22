#pragma once

#include "ships_catalog.hpp"
#include <array>
#include <string>
#include <vector>

namespace meridian {

// Doc 12 §2: All 8 World-Shaping Sandbox Game Starts
enum class GameStartId : int {
    IndependentSpacer = 0, // Port Vesper (S-14), Calypso, 2,500 MC
    TodNavalEnsign    = 1, // Cinder-Gate (S-14), Kestrel-IV, 1,500 MC, TOD +20 / DRF -20
    ValkyrieMiner     = 2, // Foundry-09 (S-08), Pebble, -350,000 MC corporate debt
    DriftbornScion    = 3, // Broken-Chain (S-26), Drifter, 4,000 MC, DRF +22 / TOD CS-2
    HeliosDefector    = 4, // Helios Prime (S-22), Helios Dart, 5,000 MC, Helios -25
    FrontierSmuggler  = 5, // Shackleton-4 (S-14), Calypso + 12 SCU contraband, 3,200 MC
    AdriftSurvivor    = 6, // Desync Graveyard (S-14 Z-05), EVA + crippled Mule-4, 0 MC
    CustomArchitect   = 7, // Open Charter: choose ship, system, credits, Kestrel threat
    COUNT = 8
};

struct GameStartSpec {
    GameStartId id;
    const char* name;
    const char* subtitle;
    const char* location;
    int startSystemId;
    int startZoneId;
    ShipArchetype startShip;
    int64_t startCredits;
    int64_t startDebt;
    const char* twistSummary;
    bool startsInEVA;
    bool startsOnSurface;
};

inline const std::array<GameStartSpec, 8>& allGameStarts() {
    static const std::array<GameStartSpec, 8> starts = {{
        {GameStartId::IndependentSpacer, "1. INDEPENDENT SPACER",      "Fresh Charter",          "Port Vesper (S-14 Cinder Reach)",  14, 2, ShipArchetype::Calypso,    25000,      0, "Balanced baseline economy & standard Kestrel incursion timers.", false, false},
        {GameStartId::TodNavalEnsign,    "2. TOD NAVAL ENSIGN",        "Commissioned Patrol",    "Cinder-Gate Customs (S-14 Z-06)",  14, 6, ShipArchetype::KestrelIV,  15000,      0, "TOD +20 Rep, Driftborn -20. High-security patrol & interdiction.", false, false},
        {GameStartId::ValkyrieMiner,     "3. VALKYRIE INDENTURED",     "Company Debt",           "Foundry-09 Smelter (S-08)",         8, 2, ShipArchetype::Pebble,      8500, 350000, "350,000 MC VHI debt (20% ore garnish). Foundry-09 strike active!", false, false},
        {GameStartId::DriftbornScion,    "4. DRIFTBORN SALVAGE SCION", "Void-Born",              "Broken-Chain Ark (S-26)",          26, 2, ShipArchetype::Drifter,    40000,      0, "DRF +22 Rep, TOD CrimeStat-2. Black-market & wreck boarding.",    false, false},
        {GameStartId::HeliosDefector,    "5. HELIOS CORP DEFECTOR",    "Cold Run",               "Helios Prime Border (S-22)",       22, 2, ShipArchetype::HeliosDart, 50000,      0, "SOL -25 Rep, carrying encrypted heatsink telemetry. Hunted!",     false, false},
        {GameStartId::FrontierSmuggler,  "6. FRONTIER SMUGGLER",       "Off-Manifest",           "Shackleton-4 Outpost (S-14)",      14, 2, ShipArchetype::Calypso,    32000,      0, "Starts on Vespera-II w/ 12 SCU hot contraband & fence access.",   false, true },
        {GameStartId::AdriftSurvivor,    "7. THE ADRIFT SURVIVOR",     "Zero-to-Hero Hardcore",  "Desync Graveyard (S-14 Z-05)",     14, 5, ShipArchetype::Mule4,          0,      0, "0 MC, EVA outside crippled Mule-4. Salvage & weld to survive!",   true,  false},
        {GameStartId::CustomArchitect,   "8. CUSTOM SANDBOX ARCHITECT","Open Charter",           "Meridian Drift / Custom Sector",   18, 2, ShipArchetype::Broadsword, 850000,     0, "Corvette flagship, rich capital, ready to claim Meridian Drift!", false, false},
    }};
    return starts;
}

// Doc 12 §4: All 6 Major Optional Galactic & Faction Plotlines (Zero Hard-Locking!)
struct PlotlineArc {
    int id = 0; // 0..5
    std::string title;
    std::string factionLead;
    std::string summary;
    int stage = 0;       // 0=Available, 1..3=In Progress, 4=Completed
    int maxStages = 3;
    int targetSystemId = 14;
    int rewardMC = 45000;
    std::string currentObjective;
    std::string unlockReward;
};

struct CampaignState {
    GameStartId activeStart = GameStartId::IndependentSpacer;
    int64_t corporateDebtMC = 0;
    int blackBoxesRecovered = 0;
    int hostilesDestroyed = 0;
    int sectorsVisited = 1;
    int contractsCompleted = 0;
    float totalPlayTimeSec = 0.0f;

    std::array<PlotlineArc, 6> arcs;

    void initPlotlines() {
        arcs[0] = {0, "ARC 1: OPERATION RELINK", "FMC / Coalition",
            "Re-open Collapsed Stabilizer Rings #1 (S-13<->S-28) & #2 (S-20<->S-27).",
            1, 3, 27, 120000,
            "Jump to S-27 Rigel-9 (Ground Zero) & scan Collapsed Stabilizer Ring #2 [G].",
            "Reopens Galactic Stabilizer Rings #1 & #2 permanently!"};

        arcs[1] = {1, "ARC 2: THE BELTLINE WILDCARDS", "VHI / Foundry Union",
            "Intervene in the Foundry-09 (S-08) orbital smelter labor standoff.",
            1, 3, 8, 85000,
            "Travel to S-08 Foundry-09 and deliver 4 SCU Silicon Wafers or clear raiders.",
            "Unlocks VHI-52 Mastiff Gunship blueprint & Foundry-Pro armor!"};

        arcs[2] = {2, "ARC 3: THE KESTREL QUARANTINE", "TOD / Bastion Watch",
            "Sever a K-06 Synapse mesh node and push back the KH-1 Hive in Deadzone Breach.",
            1, 3, 33, 180000,
            "Trigger EW Synapse Sever [J] against Kestrel forces or enter S-33 Deadzone Breach.",
            "Unlocks K-03/K-06 reverse-engineered blueprints & +15 TOD Rep!"};

        arcs[3] = {3, "ARC 4: GHOSTS OF THE DESYNC", "Nautilus Archaeology",
            "Recover 2261 Black-Box flight recorders from TNS Indomitable & Ghost-Spire.",
            1, 3, 14, 95000,
            "EVA to TNS Indomitable in Cinder Reach Z-05 and extract the 2261 Black-Box [F].",
            "Awards 3x MOD-01 Pre-Desync Superconducting Spools & Horizon BP!"};

        arcs[4] = {4, "ARC 5: THE DRIFTBORN COMPACT", "Driftborn Clans",
            "Broker an accord at Broken-Chain (S-26) to secure black-market immunity.",
            1, 3, 26, 75000,
            "Visit S-26 Broken-Chain or S-28 Rust-Market and trade contraband or clear bounty.",
            "Unlocks DRF-165 Hulk-Mother blueprint & free transponder scrubbing!"};

        arcs[5] = {5, "ARC 6: THE HELIOS SHADOW LEDGER", "Helios Syndicate",
            "Run silent-running espionage in S-22 Helios Prime & S-24 Aetheris Black Labs.",
            1, 3, 22, 110000,
            "Enter S-22 Helios Prime in Silent Running [R] and capture telemetry ping [G].",
            "Unlocks SOL-48 Helios Dart blueprint & Corona-Gold EVA Suit!"};
    }

    void advanceArc(int arcIdx, std::string& outNotify) {
        if (arcIdx < 0 || arcIdx >= 6) return;
        auto& a = arcs[arcIdx];
        if (a.stage > a.maxStages) return;
        a.stage++;
        if (a.stage == 2) {
            if (arcIdx == 0) { a.targetSystemId = 20; a.currentObjective = "Deliver 2x MOD-01 Spools or 6x Titanium at S-20 Redline Flats to power Ring #2."; }
            if (arcIdx == 1) { a.targetSystemId = 8;  a.currentObjective = "Neutralize corporate strikebreakers or escort ore convoys in S-08 Foundry-09."; }
            if (arcIdx == 2) { a.targetSystemId = 33; a.currentObjective = "Destroy Kestrel defenders in S-33 Deadzone Breach & sanitize 1 Core."; }
            if (arcIdx == 3) { a.targetSystemId = 31; a.currentObjective = "Survey S-31 Ghost-Spire (Elysium-Zero) with Gravimetric Ping [G]."; }
            if (arcIdx == 4) { a.targetSystemId = 28; a.currentObjective = "Deliver contraband or salvage to Freeport Rust in S-28 Rust-Market."; }
            if (arcIdx == 5) { a.targetSystemId = 24; a.currentObjective = "Transmit encrypted Helios telemetry from S-24 Aetheris Black Labs."; }
            outNotify = a.title + " — STAGE 2 ACTIVE!";
        } else if (a.stage == 3) {
            if (arcIdx == 0) { a.targetSystemId = 13; a.currentObjective = "Activate Final Synchronizer in S-13 Pyre-7 (or via Plotline Confirm) to relink Rings!"; }
            if (arcIdx == 1) { a.targetSystemId = 7;  a.currentObjective = "Report strike resolution to VHI Capital at S-07 Ceres-IV."; }
            if (arcIdx == 2) { a.targetSystemId = 36; a.currentObjective = "Strike Directive 04-OMEGA Nexus in S-36 Omega-Core!"; }
            if (arcIdx == 3) { a.targetSystemId = 27; a.currentObjective = "Decode final 2261 Rigel-9 Cascade Black-Box at S-27 Rigel-9."; }
            if (arcIdx == 4) { a.targetSystemId = 26; a.currentObjective = "Ratify the Driftborn Compact aboard Nomad-Ark in S-26 Broken-Chain."; }
            if (arcIdx == 5) { a.targetSystemId = 22; a.currentObjective = "Claim Helios Shadow Ledger vault reward in S-22 Helios Prime."; }
            outNotify = a.title + " — FINAL STAGE ACTIVE!";
        } else {
            a.currentObjective = "PLOTLINE COMPLETED — " + a.unlockReward;
            outNotify = a.title + " COMPLETED! " + a.unlockReward;
        }
    }
};

} // namespace meridian
