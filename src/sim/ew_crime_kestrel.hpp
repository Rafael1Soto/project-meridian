#pragma once

#include "../core/math_types.hpp"
#include "ships_catalog.hpp"
#include <algorithm>
#include <array>
#include <string>
#include <vector>

namespace meridian {

// Doc 14: Electronic Warfare (Submarine Warfare in Hard Vacuum)
struct EwSuiteState {
    bool activePingRunning = false;  // Active radar ping ("flashlight in a dark room")
    float activePingTimer = 0.0f;
    bool noiseJammerActive = false;  // Barrage EW noise jammer
    float synapseSeverCooldown = 0.0f;
    float synapseSeverActive = 0.0f; // Remaining seconds Kestrel mesh is severed in current zone!
    float gravPingCooldown = 0.0f;   // Deep-space gravimetric Slip-Eddy probe [G]
    float gravPingFlash = 0.0f;
    int chaffFlares = 16;            // Deployable thermal/radar decoys [X]
    int anchorBuoys = 2;             // Slip-Eddy navigation anchor buoys
    float decoyActiveTimer = 0.0f;   // Breaks enemy missile/gun tracking while active

    // Firmware Contamination ("The Ghost in the P-Grid" — Doc 13 §6)
    bool hasUnscrubbedKestrelCore = false;
    float contaminationGlitchTimer = 0.0f;

    void update(float dt, bool carryingUnscrubbedCore) {
        hasUnscrubbedKestrelCore = carryingUnscrubbedCore;
        if (activePingTimer > 0.0f) {
            activePingTimer = std::max(0.0f, activePingTimer - dt);
            if (activePingTimer <= 0.0f) activePingRunning = false;
        }
        if (synapseSeverCooldown > 0.0f) synapseSeverCooldown = std::max(0.0f, synapseSeverCooldown - dt);
        if (synapseSeverActive > 0.0f) synapseSeverActive = std::max(0.0f, synapseSeverActive - dt);
        if (gravPingCooldown > 0.0f) gravPingCooldown = std::max(0.0f, gravPingCooldown - dt);
        if (gravPingFlash > 0.0f) gravPingFlash = std::max(0.0f, gravPingFlash - dt);
        if (decoyActiveTimer > 0.0f) decoyActiveTimer = std::max(0.0f, decoyActiveTimer - dt);
    }

    float extraEmSignature() const {
        float em = 0.0f;
        if (activePingRunning) em += 48.0f;
        if (noiseJammerActive) em += 34.0f;
        return em;
    }
};

// Doc 19 & Doc 20: Physicalized CrimeStat, Faction Relations (-30..+30), Licenses & Global Orders
struct FactionStanding {
    float rep = 0.0f;            // -30.0 (Nemesis) to +30.0 (Honored Partner)
    bool tier1License = false;   // Friend (+10)
    bool tier2License = false;   // Ally (+20)
    bool policeLicense = false;  // Pays automated bounties in faction space
    bool tradeSubActive = false; // Live Trade Offer Subscription
};

inline const char* repTierName(float rep) {
    if (rep <= -20.0f) return "NEMESIS";
    if (rep <= -10.0f) return "HOSTILE";
    if (rep <  10.0f)  return "NEUTRAL";
    if (rep <  20.0f)  return "FRIEND";
    if (rep <  27.0f)  return "ALLY";
    return "HONORED";
}

struct CrimeLawState {
    int crimeStatTier = 0;      // 0=Clean, 1=Petty, 2=Felony, 3=Most Wanted, 4=Shoot-on-Sight
    int bountyMC = 0;
    float customsScanTimer = 0.0f;
    float customsScanProgress = 0.0f;
    bool customsAlert = false;
    bool inPenalHulk = false;   // Tartarus-IV (S-06 Sirius-Gate) penal mining loop!
    int penalQuotaRemaining = 0;

    std::array<FactionStanding, 6> factions; // FMC, VHI, TOD, Helios, Driftborn, Kestrel

    // X4 Global Orders (Doc 20 §3)
    bool globalInternalTradeOnly = false;
    bool globalAvoidKestrel = true;
    bool globalAvoidHostiles = true;
    int globalPirateResponse = 1; // 0=Comply, 1=Flee, 2=Retaliate

    void initNeutral() {
        crimeStatTier = 0;
        bountyMC = 0;
        customsScanTimer = 0.0f;
        customsScanProgress = 0.0f;
        customsAlert = false;
        inPenalHulk = false;
        penalQuotaRemaining = 0;
        for (int i = 0; i < 6; ++i) {
            factions[i] = FactionStanding{};
        }
        factions[static_cast<int>(Faction::Kestrel)].rep = -30.0f; // Directive 04-OMEGA always hostile
        factions[static_cast<int>(Faction::Driftborn)].rep = -5.0f;
    }

    void adjustRep(Faction f, float delta) {
        int idx = static_cast<int>(f);
        if (idx < 0 || idx >= 6 || f == Faction::Kestrel) return;
        factions[idx].rep = clamp(factions[idx].rep + delta, -30.0f, 30.0f);
    }

    void addCrime(int severity, int fineMC, bool relayIntact) {
        if (!relayIntact) return; // Physicalized Crime (Doc 19): dead Comms Relay = zero CrimeStat!
        crimeStatTier = clamp(crimeStatTier + severity, 0, 4);
        bountyMC += fineMC;
    }

    void clearRecord() {
        crimeStatTier = 0;
        bountyMC = 0;
        customsAlert = false;
        inPenalHulk = false;
        penalQuotaRemaining = 0;
    }
};

} // namespace meridian
