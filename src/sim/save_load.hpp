#pragma once

#include "player.hpp"
#include "world.hpp"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

namespace meridian {

// Doc 08 §2: Complete Persistent Save / Load Engine (Slots 1..3 + QuickSave [F5] / QuickLoad [F9])
class SaveLoadManager {
public:
    static std::string getSavePath(int slot = 1) {
        const char* home = std::getenv("HOME");
        std::filesystem::path dir = home ? (std::filesystem::path(home) / ".local" / "share" / "project_meridian")
                                         : std::filesystem::path("./saves");
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        return (dir / ("save_slot_" + std::to_string(slot) + ".meridian")).string();
    }

    static bool hasSave(int slot = 1) {
        std::error_code ec;
        return std::filesystem::exists(getSavePath(slot), ec);
    }

    static bool saveGame(const World& world, const PlayerState& player, int slot = 1) {
        std::ofstream out(getSavePath(slot), std::ios::trunc);
        if (!out) return false;

        out << "MERIDIAN_SAVE_V3\n";
        out << "START " << static_cast<int>(world.campaign.activeStart) << "\n";
        out << "SYSTEM " << world.galaxy.activeSystemId << " " << world.playerActiveZone << "\n";
        out << "CREDITS " << world.playerCredits << " " << world.campaign.corporateDebtMC << "\n";
        out << "SHIP " << static_cast<int>(player.shipType) << " " << player.hull << " " << player.shield
            << " " << player.hullDamageVisual << " " << player.hullWeldVisual << "\n";
        out << "POS " << player.shipPos.x << " " << player.shipPos.y << " " << player.shipPos.z << "\n";
        out << "LOADOUT " << player.loadout.equippedArmorId << " " << player.loadout.equippedWeaponId
            << " " << player.loadout.health << " " << player.loadout.medPens << " " << player.loadout.antiRadInjectors << "\n";
        out << "LAW " << world.law.crimeStatTier << " " << world.law.bountyMC << " "
            << (world.law.globalInternalTradeOnly ? 1 : 0) << " " << (world.law.globalAvoidKestrel ? 1 : 0) << "\n";
        out << "PENAL " << (world.law.inPenalHulk ? 1 : 0) << " " << world.law.penalQuotaRemaining << "\n";
        out << "GALAXY_FLAGS " << (world.galaxy.relinkRing1Repaired ? 1 : 0) << " "
            << (world.galaxy.relinkRing2Repaired ? 1 : 0) << " "
            << (world.galaxy.slipBuoy13_24Deployed ? 1 : 0) << " "
            << (world.galaxy.slipBuoy25_30Deployed ? 1 : 0) << " "
            << world.galaxy.kestrelAggression << "\n";

        out << "CARGO";
        for (int c : world.playerCargo) out << " " << c;
        out << "\n";

        out << "FACTION_REP";
        for (int i = 0; i < 6; ++i) out << " " << world.law.factions[i].rep;
        out << "\n";

        out << "REFITS";
        for (int i = 0; i < 12; ++i) out << " " << (world.empire.installedRefits[i] ? 1 : 0);
        out << "\n";

        out << "ARCS";
        for (int i = 0; i < 6; ++i) out << " " << world.campaign.arcs[i].stage;
        out << "\n";

        out << "CREW";
        for (int i = 0; i < 4; ++i) out << " " << (player.concourse.crew[i].hired ? 1 : 0);
        out << "\n";

        out << "OWNED_ARMOR";
        for (int i = 0; i < 19; ++i) out << " " << (player.loadout.ownedArmor[i] ? 1 : 0);
        out << "\n";

        out << "OWNED_WPNS";
        for (int i = 0; i < 8; ++i) out << " " << (player.loadout.ownedWeapons[i] ? 1 : 0);
        out << "\n";

        out << "BLUEPRINTS";
        for (size_t i = 0; i < world.empire.unlockedBlueprints.size(); ++i) {
            out << " " << (world.empire.unlockedBlueprints[i] ? 1 : 0);
        }
        out << "\n";

        out << "OWNED_SHIPS";
        for (size_t i = 0; i < world.empire.ownedShips.size(); ++i) {
            out << " " << (world.empire.ownedShips[i] ? 1 : 0);
        }
        out << "\n";

        out << "FLEET_COUNT " << world.playerFleetRoster.size() << "\n";
        for (const auto& fs : world.playerFleetRoster) {
            out << "FLT " << fs.id << " " << static_cast<int>(fs.archetype) << " "
                << static_cast<int>(fs.order) << " " << fs.hull << " " << fs.maxHull << "\n";
        }

        out << "STATIONS " << world.empire.stations.size() << "\n";
        for (const auto& ps : world.empire.stations) {
            out << "ST " << ps.id << " " << ps.systemId << " " << ps.zoneId << " "
                << ps.pos.x << " " << ps.pos.y << " " << ps.pos.z << " " << ps.moduleIds.size();
            for (int m : ps.moduleIds) out << " " << m;
            out << "\n";
        }

        out << "SOVEREIGN";
        for (int i = 0; i < 36; ++i) out << " " << (world.galaxy.systems[i].playerOwned ? 1 : 0);
        out << "\n";

        return true;
    }

    static bool loadGame(World& world, PlayerState& player, int slot = 1) {
        std::ifstream in(getSavePath(slot));
        if (!in) return false;
        std::string header;
        std::getline(in, header);
        if (header != "MERIDIAN_SAVE_V2" && header != "MERIDIAN_SAVE_V3") return false;

        world.initNewCampaign(GameStartId::IndependentSpacer, 1.0f);
        player.initSubsystems();

        int loadedSys = 14;
        int loadedZone = 2;
        Vec3d loadedPos{18.0, 48.0, -245.0};
        bool hasOwnedShipsLine = false;
        bool hasFleetLine = false;
        std::vector<NpcShip> loadedRoster;
        std::string line;
        while (std::getline(in, line)) {
            std::istringstream iss(line);
            std::string tag;
            iss >> tag;
            if (tag == "START") {
                int s = 0; iss >> s;
                world.campaign.activeStart = static_cast<GameStartId>(clamp(s, 0, 7));
            } else if (tag == "SYSTEM") {
                iss >> loadedSys >> loadedZone;
            } else if (tag == "CREDITS") {
                iss >> world.playerCredits >> world.campaign.corporateDebtMC;
            } else if (tag == "SHIP") {
                int st = 4; iss >> st >> player.hull >> player.shield >> player.hullDamageVisual >> player.hullWeldVisual;
                player.shipType = static_cast<ShipArchetype>(clamp(st, 0, 37));
            } else if (tag == "POS") {
                iss >> loadedPos.x >> loadedPos.y >> loadedPos.z;
            } else if (tag == "LOADOUT") {
                iss >> player.loadout.equippedArmorId >> player.loadout.equippedWeaponId
                    >> player.loadout.health >> player.loadout.medPens >> player.loadout.antiRadInjectors;
            } else if (tag == "LAW") {
                int i1 = 0, i2 = 1;
                iss >> world.law.crimeStatTier >> world.law.bountyMC >> i1 >> i2;
                world.law.globalInternalTradeOnly = (i1 != 0);
                world.law.globalAvoidKestrel = (i2 != 0);
            } else if (tag == "PENAL") {
                int p = 0; iss >> p >> world.law.penalQuotaRemaining;
                world.law.inPenalHulk = (p != 0);
            } else if (tag == "GALAXY_FLAGS") {
                int r1 = 0, r2 = 0, b1 = 0, b2 = 0;
                iss >> r1 >> r2 >> b1 >> b2 >> world.galaxy.kestrelAggression;
                world.galaxy.relinkRing1Repaired = (r1 != 0);
                world.galaxy.relinkRing2Repaired = (r2 != 0);
                world.galaxy.slipBuoy13_24Deployed = (b1 != 0);
                world.galaxy.slipBuoy25_30Deployed = (b2 != 0);
            } else if (tag == "CARGO") {
                for (int i = 0; i < 19; ++i) iss >> world.playerCargo[i];
            } else if (tag == "FACTION_REP") {
                for (int i = 0; i < 6; ++i) iss >> world.law.factions[i].rep;
            } else if (tag == "REFITS") {
                for (int i = 0; i < 12; ++i) { int v = 0; iss >> v; world.empire.installedRefits[i] = (v != 0); }
            } else if (tag == "ARCS") {
                for (int i = 0; i < 6; ++i) iss >> world.campaign.arcs[i].stage;
            } else if (tag == "CREW") {
                for (int i = 0; i < 4; ++i) { int v = 0; iss >> v; player.concourse.crew[i].hired = (v != 0); }
            } else if (tag == "OWNED_ARMOR") {
                for (int i = 0; i < 19; ++i) { int v = 0; iss >> v; player.loadout.ownedArmor[i] = (v != 0); }
            } else if (tag == "OWNED_WPNS") {
                for (int i = 0; i < 8; ++i) { int v = 0; iss >> v; player.loadout.ownedWeapons[i] = (v != 0); }
            } else if (tag == "BLUEPRINTS") {
                for (size_t i = 0; i < world.empire.unlockedBlueprints.size(); ++i) {
                    int v = 0; iss >> v; world.empire.unlockedBlueprints[i] = (v != 0);
                }
            } else if (tag == "OWNED_SHIPS") {
                hasOwnedShipsLine = true;
                for (size_t i = 0; i < world.empire.ownedShips.size(); ++i) {
                    int v = 0; iss >> v; world.empire.ownedShips[i] = (v != 0);
                }
            } else if (tag == "FLEET_COUNT") {
                hasFleetLine = true;
            } else if (tag == "FLT") {
                int id = 1, arch = 0, ord = 0;
                float hp = 1000.0f, mhp = 1000.0f;
                iss >> id >> arch >> ord >> hp >> mhp;
                ShipArchetype a = static_cast<ShipArchetype>(clamp(arch, 0, 37));
                const auto& sp = getShipSpec(a);
                NpcShip ns;
                ns.id = id;
                ns.callsign = std::string(sp.code) + " WING-" + std::to_string(id);
                ns.archetype = a;
                ns.faction = Faction::Player;
                ns.playerOwned = true;
                ns.order = static_cast<FleetOrderType>(clamp(ord, 0, 6));
                ns.hull = hp; ns.maxHull = mhp;
                ns.shield = sp.maxShield; ns.maxShield = sp.maxShield;
                loadedRoster.push_back(ns);
            } else if (tag == "ST") {
                PlayerStation ps;
                size_t mCount = 0;
                iss >> ps.id >> ps.systemId >> ps.zoneId >> ps.pos.x >> ps.pos.y >> ps.pos.z >> mCount;
                ps.name = std::string(getStarSystem(ps.systemId).name) + " FREEPORT HQ";
                for (size_t k = 0; k < mCount; ++k) { int m = 0; iss >> m; ps.moduleIds.push_back(m); }
                world.empire.stations.push_back(ps);
                world.empire.nextStationId = std::max(world.empire.nextStationId, ps.id + 1);
            } else if (tag == "SOVEREIGN") {
                for (int i = 0; i < 36; ++i) {
                    int v = 0; iss >> v;
                    if (v != 0) {
                        world.galaxy.systems[i].playerOwned = true;
                        world.galaxy.systems[i].currentOwner = Faction::Player;
                    }
                }
            }
        }

        if (!hasOwnedShipsLine) {
            world.empire.ownedShips[static_cast<size_t>(player.shipType)] = true;
        }
        if (hasFleetLine) {
            world.playerFleetRoster = loadedRoster;
        }

        world.hydrateSystem(loadedSys);
        world.playerActiveZone = clamp(loadedZone, 1, static_cast<int>(world.zones.size()));
        player.shipPos = loadedPos;
        player.shipVel = {0, 0, 0};
        player.mode = PlayerMode::CockpitFlight;
        world.pushComms("MERIDIAN OS", "Save Slot " + std::to_string(slot) + " restored (" + getStarSystem(loadedSys).code + " " + getStarSystem(loadedSys).name + ").", {0.34f, 0.92f, 0.62f});
        return true;
    }
};

} // namespace meridian
