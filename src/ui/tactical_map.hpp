#pragma once

#include "../core/math_types.hpp"
#include "../graphics/font_2d.hpp"
#include "../sim/player.hpp"
#include "../sim/world.hpp"
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace meridian {

struct MapClickButton {
    float x, y, w, h;
    // 1=SelectShip, 2=SelectZone, 3=SlipJump, 4=SetOrder, 5=BuyComm, 6=SellComm,
    // 7=SwitchShip, 8=Seta, 9=RightTab, 10=ToggleGalaxyView, 11=SelectGalaxySys,
    // 12=JumpGateSystem, 13=ShipClassFilter, 14=MarketFilter, 15=BuildModule, 16=EmpPage
    int actionType = 0;
    int argA = 0;
    int argB = 0;
};

// Complete X4-Style Dual Tactical Command: Local 2.5D Hex-Sector Map + 36-System Galactic Star-Chart,
// All 38 Ships Drydock, Legal/Contraband Market, & 15-Module Empire Station Construction (Docs 07, 09, 15, 20, 21!)
class TacticalMapUI {
public:
    std::vector<MapClickButton> buttons;
    bool galaxyMapMode = false; // false = Local Sector Hex Map, true = 36-System Galactic Star-Chart!
    int rightPanelTab = 0;      // 0=FLEET/JUMP, 1=MARKET, 2=SHIPYARD (38), 3=EMPIRE (15 Modules)
    int shipClassFilter = 0;    // 0=XS/S (12), 1=M (9), 2=L (9), 3=XL/XXL (8)
    int marketMode = 0;         // 0=LEGAL CORE (6), 1=CONTRABAND (8)
    int empirePage = 0;         // 0..1 across 15 station modules

    void render(Canvas2D& ui, const World& world, const PlayerState& player,
                int screenW, int screenH, float timeSec) {
        if (!player.mapOpen) return;
        buttons.clear();

        float W = static_cast<float>(screenW);
        float H = static_cast<float>(screenH);
        ui.begin(W, H);

        const Vec4 bgDark{0.042f, 0.056f, 0.078f, 0.95f};
        const Vec4 panelBg{0.064f, 0.084f, 0.112f, 0.96f};
        const Vec4 borderSlate{0.24f, 0.34f, 0.44f, 0.85f};
        const Vec4 textWhite{0.92f, 0.95f, 0.98f, 1.0f};
        const Vec4 textMuted{0.58f, 0.67f, 0.76f, 1.0f};
        const Vec4 emerald{0.22f, 0.86f, 0.50f, 1.0f};
        const Vec4 cyan{0.28f, 0.80f, 0.95f, 1.0f};
        const Vec4 amber{0.98f, 0.70f, 0.22f, 1.0f};
        const Vec4 orange{0.95f, 0.48f, 0.16f, 1.0f};
        const Vec4 crimson{0.95f, 0.26f, 0.22f, 1.0f};
        const Vec4 cobalt{0.28f, 0.56f, 0.96f, 1.0f};
        const Vec4 gold{0.98f, 0.84f, 0.34f, 1.0f};

        ui.fillRect(0, 0, W, H, bgDark);

        // ==================== TOP COMMAND HEADER BAR ====================
        const auto& activeSys = getStarSystem(world.galaxy.activeSystemId);
        ui.fillRect(0, 0, W, 46, {0.055f, 0.075f, 0.102f, 0.98f});
        ui.line({0, 46}, {W, 46}, 1.5f, borderSlate);
        std::string hdr = galaxyMapMode
                              ? "MERIDIAN GALACTIC ATLAS // 36 STAR SYSTEMS & JUMP-GATE NETWORK"
                              : (std::string("MERIDIAN SECTOR COMMAND // ") + activeSys.code + " " + activeSys.name + " [" + activeSys.cluster + "]");
        ui.text(18, 15, hdr, 1.65f, textWhite);

        char topR[160];
        std::snprintf(topR, sizeof(topR), "CREDITS: %lld MC  //  SETA: %.0fX  //  [M] CLOSE",
                      (long long)world.playerCredits, world.setaMultiplier);
        ui.text(W - ui.textWidth(topR, 1.45f) - 18, 16, topR, 1.45f, amber);

        // Dual Map View Toggle Bar (Local Sector Hex vs 36-System Galactic Star-Chart!)
        float lx = W * 0.5f - 280.0f;
        ui.fillRect(lx, 54, 270, 30, !galaxyMapMode ? Vec4{0.12f, 0.26f, 0.34f, 0.98f} : Vec4{0.07f, 0.10f, 0.14f, 0.90f});
        ui.strokeRect(lx, 54, 270, 30, 1.5f, !galaxyMapMode ? cyan : borderSlate);
        ui.textCentered(lx + 135, 63, "LOCAL SECTOR HEX MAP", 1.3f, !galaxyMapMode ? textWhite : textMuted);
        buttons.push_back({lx, 54, 270, 30, 10, 0, 0});

        ui.fillRect(lx + 286, 54, 274, 30, galaxyMapMode ? Vec4{0.26f, 0.18f, 0.06f, 0.98f} : Vec4{0.07f, 0.10f, 0.14f, 0.90f});
        ui.strokeRect(lx + 286, 54, 274, 30, 1.5f, galaxyMapMode ? amber : borderSlate);
        ui.textCentered(lx + 423, 63, "36-SYSTEM GALACTIC ATLAS", 1.3f, galaxyMapMode ? amber : textMuted);
        buttons.push_back({lx + 286, 54, 274, 30, 10, 1, 0});

        // ==================== CENTER MAP VIEWPORT ====================
        float lpW = 305.0f, rpW = 375.0f;
        float mapLeft = lpW + 28.0f, mapRight = W - rpW - 28.0f;
        Vec2 mapCtr{(mapLeft + mapRight) * 0.5f, H * 0.53f};
        float mapW = mapRight - mapLeft;
        float mapH = H - 150.0f;

        auto factionColor = [&](Faction f, bool playerOwned) -> Vec4 {
            if (playerOwned || f == Faction::Player) return emerald;
            switch (f) {
                case Faction::TOD: return cobalt;
                case Faction::VHI: return orange;
                case Faction::FMC: return cyan;
                case Faction::Helios: return gold;
                case Faction::Driftborn: return {0.82f, 0.44f, 0.30f, 1.0f};
                case Faction::Kestrel: return crimson;
                default: return textMuted;
            }
        };

        if (!galaxyMapMode) {
            // ==================== MODE A: LOCAL 2.5D HEX-SECTOR MAP ====================
            float hexR = std::min(mapW, mapH) * 0.41f;
            for (int i = 0; i < 6; ++i) {
                float a = (static_cast<float>(i) / 6.0f) * TAUf + PIf / 6.0f;
                Vec2 nc{mapCtr.x + std::cos(a) * hexR * 1.78f, mapCtr.y + std::sin(a) * hexR * 1.78f};
                ui.strokeHex(nc, hexR, 1.4f, {0.16f, 0.22f, 0.30f, 0.48f});
            }
            const auto& curRt = world.galaxy.systems[world.galaxy.activeSystemId - 1];
            Vec4 hexCol = factionColor(curRt.currentOwner, curRt.playerOwned);
            ui.fillHex(mapCtr, hexR, {hexCol.x * 0.14f, hexCol.y * 0.14f, hexCol.z * 0.14f, 0.42f});
            ui.strokeHex(mapCtr, hexR, 3.0f, hexCol);

            std::string secHdr = std::string(activeSys.code) + " " + activeSys.name + " [" +
                                 (curRt.playerOwned ? "PLAYER SOVEREIGN" : factionTag(curRt.currentOwner)) + "]";
            ui.fillRect(mapCtr.x - 185, mapCtr.y - hexR + 14, 370, 26, {0.08f, 0.13f, 0.19f, 0.92f});
            ui.strokeRect(mapCtr.x - 185, mapCtr.y - hexR + 14, 370, 26, 1.2f, hexCol);
            ui.textCentered(mapCtr.x, mapCtr.y - hexR + 21, secHdr, 1.3f, textWhite);

            auto zoneScreenPos = [&](int zoneId) -> Vec2 {
                const auto& z = world.zones[clamp(zoneId - 1, 0, (int)world.zones.size() - 1)];
                return {mapCtr.x + z.hexCoord.x * hexR * 1.15f, mapCtr.y - z.hexCoord.y * hexR * 1.15f};
            };

            for (size_t i = 0; i + 1 < world.zones.size(); ++i) {
                ui.dashedLine(zoneScreenPos(world.zones[i].id), zoneScreenPos(world.zones[i + 1].id), 2.0f, 10.0f, 7.0f, {0.26f, 0.56f, 0.72f, 0.65f});
            }
            if (world.zones.size() >= 6) {
                ui.dashedLine(zoneScreenPos(2), zoneScreenPos(5), 1.8f, 10.0f, 7.0f, {0.26f, 0.56f, 0.72f, 0.55f});
                ui.dashedLine(zoneScreenPos(4), zoneScreenPos(6), 1.8f, 10.0f, 7.0f, {0.26f, 0.56f, 0.72f, 0.55f});
            }

            for (const auto& z : world.zones) {
                Vec2 zp = zoneScreenPos(z.id);
                bool sel = (z.id == world.selectedMapZoneId);
                bool here = (z.id == world.playerActiveZone);
                ui.fillCircle(zp, sel ? 46.0f : 32.0f, 26, {0.15f, 0.52f, 0.68f, sel ? 0.16f : 0.08f});
                ui.strokeCircle(zp, sel ? 46.0f : 32.0f, 26, sel ? 2.0f : 1.1f, here ? emerald : (sel ? amber : cyan));
                ui.fillRect(zp.x - 8, zp.y - 8, 16, 16, here ? emerald : (sel ? amber : cobalt));
                ui.strokeRect(zp.x - 10, zp.y - 10, 20, 20, 1.5f, textWhite);
                ui.textCentered(zp.x, zp.y + 15, z.code + " " + z.name, 1.15f, sel ? amber : textWhite);
                buttons.push_back({zp.x - 40, zp.y - 34, 80, 68, 2, z.id, 0});
            }

            for (const auto& sh : world.ships) {
                if (sh.softDead) continue;
                Vec2 base = zoneScreenPos(sh.zoneId);
                float ang = static_cast<float>(sh.id) * 1.35f + timeSec * (sh.hostile ? 0.65f : 0.35f);
                Vec2 sp{base.x + std::cos(ang) * 28.0f, base.y + std::sin(ang) * 24.0f};
                Vec4 col = sh.hostile ? crimson : (sh.playerOwned ? emerald : cobalt);
                if (sh.hostile) {
                    ui.addTri({sp.x, sp.y - 7}, {sp.x + 7, sp.y}, {sp.x, sp.y + 7}, col);
                    ui.addTri({sp.x, sp.y - 7}, {sp.x, sp.y + 7}, {sp.x - 7, sp.y}, col);
                } else {
                    ui.fillCircle(sp, sh.playerOwned ? 5.5f : 4.0f, 10, col);
                    if (sh.id == world.selectedFleetShipId) ui.strokeCircle(sp, 11.0f, 16, 1.6f, amber);
                }
            }
            Vec2 pMapPos = zoneScreenPos(world.playerActiveZone);
            ui.strokeCircle(pMapPos, 15.0f + 3.0f * std::sin(timeSec * 4.0f), 20, 2.0f, amber);
        } else {
            // ==================== MODE B: COMPLETE 36-SYSTEM GALACTIC STAR-CHART (DOC 21!) ====================
            ui.fillRect(mapLeft, 92, mapW, mapH, {0.036f, 0.050f, 0.072f, 0.92f});
            ui.strokeRect(mapLeft, 92, mapW, mapH, 1.4f, borderSlate);

            const auto& sysDefs = allStarSystems();
            auto sysScreen = [&](int sysId) -> Vec2 {
                const auto& d = sysDefs[clamp(sysId - 1, 0, 35)];
                float sx = mapCtr.x + d.mapPos.x * (mapW * 0.45f);
                float sy = mapCtr.y - d.mapPos.y * (mapH * 0.44f);
                return {sx, sy};
            };

            // Cluster legend strip at top of star chart
            ui.text(mapLeft + 14, 102, "TOD CORE (BLUE) | VHI BELTLINE (ORANGE) | FMC DRIFT (CYAN) | HELIOS (GOLD) | DRIFTBORN (RUST) | KESTREL DEADZONE (RED) | PLAYER (GREEN)", 1.02f, textMuted);

            // 1. Draw all Interstellar Stabilizer Ring Jump-Gate Links!
            for (const auto& d : sysDefs) {
                Vec2 pA = sysScreen(d.id);
                for (int nb : d.links) {
                    if (nb > d.id) {
                        Vec2 pB = sysScreen(nb);
                        bool danger = (d.id >= 32 || nb >= 32);
                        ui.line(pA, pB, 1.5f, danger ? Vec4{0.68f, 0.18f, 0.16f, 0.55f} : Vec4{0.24f, 0.52f, 0.68f, 0.55f});
                    }
                }
                // Collapsed Stabilizer Rings (#1 S-13<->S-28, #2 S-20<->S-27)
                if (d.collapsedLink > d.id) {
                    bool open = world.galaxy.areSystemsConnected(d.id, d.collapsedLink);
                    if (open) ui.line(pA, sysScreen(d.collapsedLink), 2.4f, emerald);
                    else ui.dashedLine(pA, sysScreen(d.collapsedLink), 1.6f, 6.0f, 6.0f, crimson);
                }
                // Slip-Buoy shortcut lanes
                if (d.slipBuoyLink > d.id) {
                    bool open = world.galaxy.areSystemsConnected(d.id, d.slipBuoyLink);
                    ui.dashedLine(pA, sysScreen(d.slipBuoyLink), 1.4f, 5.0f, 6.0f, open ? cyan : Vec4{0.5f, 0.45f, 0.25f, 0.45f});
                }
            }

            // 2. Draw all 36 Star System Hex Nodes!
            for (const auto& d : sysDefs) {
                const auto& rt = world.galaxy.systems[d.id - 1];
                Vec2 p = sysScreen(d.id);
                bool here = (d.id == world.galaxy.activeSystemId);
                bool sel = (d.id == world.galaxy.selectedGalaxySysId);
                bool adj = world.galaxy.areSystemsConnected(world.galaxy.activeSystemId, d.id);
                Vec4 col = factionColor(rt.currentOwner, rt.playerOwned);

                if (rt.kestrelStage >= 2) {
                    ui.strokeCircle(p, 16.0f + 2.0f * std::sin(timeSec * 3.0f + d.id), 16, 1.2f, crimson);
                }
                ui.fillHex(p, sel ? 13.5f : 10.5f, {col.x * 0.42f, col.y * 0.42f, col.z * 0.42f, 0.92f});
                ui.strokeHex(p, sel ? 13.5f : 10.5f, (here || sel) ? 2.4f : (adj ? 1.8f : 1.1f),
                             here ? emerald : (sel ? amber : (adj ? textWhite : col)));

                if (here) {
                    ui.strokeCircle(p, 18.0f + 2.5f * std::sin(timeSec * 4.5f), 20, 2.0f, amber);
                }

                // Compact label: S-14 Cinder Reach
                ui.textCentered(p.x, p.y + 13.5f, d.code, 0.92f, here ? emerald : (sel ? amber : textWhite));
                if (sel || here || d.id == 1 || d.id == 14 || d.id == 18 || d.id == 22 || d.id == 27 || d.id == 36) {
                    ui.textCentered(p.x, p.y - 22.0f, d.name, 0.95f, sel ? amber : col);
                }
                buttons.push_back({p.x - 16, p.y - 16, 32, 32, 11, d.id, 0});
            }
        }

        // ==================== DOCKED LEFT PANEL: PROPERTY OWNED & FLEET TREE ====================
        float lpX = 16, lpY = 92, lpH = H - 146;
        ui.fillRect(lpX, lpY, lpW, lpH, panelBg);
        ui.strokeRect(lpX, lpY, lpW, lpH, 1.5f, borderSlate);
        ui.fillRect(lpX, lpY, lpW, 30, {0.10f, 0.14f, 0.19f, 1.0f});
        ui.text(lpX + 12, lpY + 9, "PROPERTY OWNED & EMPIRE ASSETS", 1.35f, textWhite);

        float cy = lpY + 40;
        const auto& pSp = getShipSpec(player.shipType);
        ui.fillRect(lpX + 10, cy, lpW - 20, 46, {0.12f, 0.17f, 0.22f, 0.95f});
        ui.strokeRect(lpX + 10, cy, lpW - 20, 46, 1.4f, amber);
        ui.text(lpX + 18, cy + 8, std::string("[FLAGSHIP] ") + pSp.code + " " + pSp.name, 1.25f, amber);
        ui.text(lpX + 18, cy + 26, std::string(activeSys.code) + " " + activeSys.name + " // Z-0" + std::to_string(world.playerActiveZone), 1.1f, emerald);
        cy += 54;

        ui.text(lpX + 12, cy, "AUTOMATED FLEET WINGS", 1.15f, cyan);
        cy += 18;
        for (const auto& sh : world.ships) {
            if (!sh.playerOwned || cy + 48 > lpY + lpH - 140) continue;
            bool sel = (sh.id == world.selectedFleetShipId);
            ui.fillRect(lpX + 10, cy, lpW - 20, 42, sel ? Vec4{0.14f, 0.22f, 0.30f, 0.96f} : Vec4{0.08f, 0.11f, 0.15f, 0.9f});
            ui.strokeRect(lpX + 10, cy, lpW - 20, 42, sel ? 1.5f : 1.0f, sel ? emerald : borderSlate);
            ui.text(lpX + 18, cy + 6, sh.callsign, 1.2f, textWhite);
            ui.text(lpX + 18, cy + 23, std::string(fleetOrderName(sh.order)) + " (Z-0" + std::to_string(sh.zoneId) + ")", 1.05f, sel ? amber : textMuted);
            buttons.push_back({lpX + 10, cy, lpW - 20, 42, 1, sh.id, 0});
            cy += 47;
        }

        // Player Owned Stations & Sovereign Sectors Summary
        cy += 8;
        int sovCount = 0;
        for (const auto& rt : world.galaxy.systems) if (rt.playerOwned) sovCount++;
        char empHdr[96];
        std::snprintf(empHdr, sizeof(empHdr), "EMPIRE: %zu STATIONS | %d SOVEREIGN SECTORS", world.empire.stations.size(), sovCount);
        ui.text(lpX + 12, cy, empHdr, 1.1f, emerald);
        cy += 20;
        for (const auto& ps : world.empire.stations) {
            if (cy + 38 > lpY + lpH - 60) break;
            ui.fillRect(lpX + 10, cy, lpW - 20, 34, {0.07f, 0.15f, 0.12f, 0.92f});
            ui.strokeRect(lpX + 10, cy, lpW - 20, 34, 1.0f, emerald);
            ui.text(lpX + 16, cy + 5, ps.name, 1.1f, emerald);
            char pi[64];
            std::snprintf(pi, sizeof(pi), "%zu MODULES | +%d MC/MIN", ps.moduleIds.size(), ps.totalIncomePerMin());
            ui.text(lpX + 16, cy + 19, pi, 1.0f, amber);
            cy += 38;
        }

        // ==================== DOCKED RIGHT PANEL: 4 COMMAND TABS ====================
        float rpX = W - rpW - 16, rpY = 92, rpH = H - 146;
        ui.fillRect(rpX, rpY, rpW, rpH, panelBg);
        ui.strokeRect(rpX, rpY, rpW, rpH, 1.5f, borderSlate);

        const char* tabNames[4] = {"JUMP/FLEET", "MARKET", "SHIPYARD", "EMPIRE"};
        for (int t = 0; t < 4; ++t) {
            float tx = rpX + t * (rpW / 4.0f);
            bool act = (rightPanelTab == t);
            ui.fillRect(tx, rpY, rpW / 4.0f, 32, act ? Vec4{0.14f, 0.22f, 0.30f, 1.0f} : Vec4{0.07f, 0.09f, 0.13f, 1.0f});
            ui.strokeRect(tx, rpY, rpW / 4.0f, 32, 1.2f, act ? amber : borderSlate);
            ui.textCentered(tx + rpW / 8.0f, rpY + 10, tabNames[t], 1.12f, act ? amber : textMuted);
            buttons.push_back({tx, rpY, rpW / 4.0f, 32, 9, t, 0});
        }

        float ry = rpY + 44;
        if (rightPanelTab == 0) {
            // ==================== TAB 0: INTERSTELLAR JUMP-GATE / SLIP-DRIVE + FLEET ORDERS ====================
            if (galaxyMapMode) {
                const auto& selS = getStarSystem(world.galaxy.selectedGalaxySysId);
                const auto& selRt = world.galaxy.systems[selS.id - 1];
                bool canJump = world.galaxy.areSystemsConnected(world.galaxy.activeSystemId, selS.id);
                ui.text(rpX + 14, ry, std::string("SYSTEM: ") + selS.code + " " + selS.name, 1.35f, amber); ry += 20;
                ui.text(rpX + 14, ry, std::string(selS.cluster) + "  |  STAR: " + selS.spectral, 1.12f, cyan); ry += 18;
                ui.text(rpX + 14, ry, std::string("OWNER: ") + (selRt.playerOwned ? "PLAYER EMPIRE" : factionFullName(selRt.currentOwner)), 1.12f, emerald); ry += 18;
                ui.text(rpX + 14, ry, std::string("BIOME: ") + biomeName(selS.primaryBiome), 1.05f, textMuted); ry += 18;
                ui.text(rpX + 14, ry, selS.economicSummary, 1.02f, textWhite); ry += 22;

                if (selRt.kestrelStage > 0) {
                    char ks[96];
                    std::snprintf(ks, sizeof(ks), "KESTREL HIVE STAGE %d  |  ORE MASS: %.0f T", selRt.kestrelStage, selRt.kestrelOreMass);
                    ui.text(rpX + 14, ry, ks, 1.12f, crimson); ry += 20;
                }

                ui.fillRect(rpX + 14, ry, rpW - 28, 38, canJump ? Vec4{0.10f, 0.28f, 0.36f, 0.98f} : Vec4{0.09f, 0.14f, 0.20f, 0.90f});
                ui.strokeRect(rpX + 14, ry, rpW - 28, 38, 1.6f, canJump ? cyan : amber);
                ui.textCentered(rpX + rpW * 0.5f, ry + 12,
                                selS.id == world.galaxy.activeSystemId ? "CURRENT ACTIVE SYSTEM" : (canJump ? ("JUMP STABILIZER GATE -> " + std::string(selS.code)) : ("DIRECT SLIP-JUMP -> " + std::string(selS.code))),
                                1.25f, textWhite);
                if (selS.id != world.galaxy.activeSystemId) buttons.push_back({rpX + 14, ry, rpW - 28, 38, 12, selS.id, canJump ? 0 : 1});
                ry += 50;
            } else {
                const auto& selZ = world.zones[clamp(world.selectedMapZoneId - 1, 0, (int)world.zones.size() - 1)];
                ui.text(rpX + 14, ry, "SELECTED ZONE: " + selZ.code + " " + selZ.name, 1.3f, cyan); ry += 20;
                ui.text(rpX + 14, ry, "JURISDICTION: " + selZ.security, 1.12f, textMuted); ry += 24;
                ui.fillRect(rpX + 14, ry, rpW - 28, 36, {0.10f, 0.26f, 0.36f, 0.96f});
                ui.strokeRect(rpX + 14, ry, rpW - 28, 36, 1.6f, cyan);
                ui.textCentered(rpX + rpW * 0.5f, ry + 11, "ENGAGE SLIP-DRIVE TO " + selZ.code, 1.35f, textWhite);
                buttons.push_back({rpX + 14, ry, rpW - 28, 36, 3, selZ.id, 0});
                ry += 48;
            }

            // Fleet Wing Orders
            const NpcShip* selShip = nullptr;
            for (const auto& s : world.ships) if (s.id == world.selectedFleetShipId) { selShip = &s; break; }
            ui.line({rpX + 12, ry}, {rpX + rpW - 12, ry}, 1.0f, borderSlate); ry += 12;
            ui.text(rpX + 14, ry, selShip ? ("FLEET ORDERS // " + selShip->callsign) : "SELECT A FLEET SHIP", 1.3f, amber); ry += 22;
            if (selShip) {
                const FleetOrderType orders[5] = {
                    FleetOrderType::EscortPlayer, FleetOrderType::TradeSiliconRoute,
                    FleetOrderType::MineAnvilBelt, FleetOrderType::AttackHostiles, FleetOrderType::FlyToZone
                };
                const char* ordLabels[5] = {
                    "ORDER: ESCORT MY FLAGSHIP", "ORDER: AUTO-TRADE ROUTE",
                    "ORDER: MINE ASTEROID BELT", "ORDER: INTERCEPT HOSTILES", "ORDER: DEPLOY TO ZONE"
                };
                for (int k = 0; k < 5; ++k) {
                    bool isCur = (selShip->order == orders[k]);
                    ui.fillRect(rpX + 14, ry, rpW - 28, 30, isCur ? Vec4{0.12f, 0.28f, 0.18f, 0.96f} : Vec4{0.08f, 0.11f, 0.15f, 0.92f});
                    ui.strokeRect(rpX + 14, ry, rpW - 28, 30, 1.2f, isCur ? emerald : borderSlate);
                    ui.text(rpX + 24, ry + 9, ordLabels[k], 1.18f, isCur ? emerald : textWhite);
                    buttons.push_back({rpX + 14, ry, rpW - 28, 30, 4, selShip->id, static_cast<int>(orders[k])});
                    ry += 35;
                }
            }
            ry += 10;
            ui.text(rpX + 14, ry, "ORBITAL TIME COMPRESSION (SETA)", 1.2f, amber); ry += 20;
            const int setaVals[4] = {1, 2, 5, 10};
            for (int k = 0; k < 4; ++k) {
                float bx = rpX + 14 + k * 88.0f;
                bool active = (static_cast<int>(world.setaMultiplier) == setaVals[k]);
                ui.fillRect(bx, ry, 80, 28, active ? Vec4{0.34f, 0.24f, 0.06f, 0.95f} : Vec4{0.08f, 0.10f, 0.14f, 0.92f});
                ui.strokeRect(bx, ry, 80, 28, 1.3f, active ? amber : borderSlate);
                ui.textCentered(bx + 40, ry + 8, std::to_string(setaVals[k]) + "X", 1.3f, active ? amber : textWhite);
                buttons.push_back({bx, ry, 80, 28, 8, setaVals[k], 0});
            }
        } else if (rightPanelTab == 1) {
            // ==================== TAB 1: LEGAL & BLACK-MARKET COMMODITY EXCHANGE (14 GOODS!) ====================
            const Station* st = world.findNearestStation(player.shipPos, 20000.0);
            if (!st && !world.stations.empty()) st = &world.stations[0];
            ui.text(rpX + 14, ry, st ? ("MARKET // " + st->name) : "NO STATION", 1.3f, amber); ry += 20;
            char capBuf[96];
            std::snprintf(capBuf, sizeof(capBuf), "HOLD: %d / %d SCU  |  %s",
                          world.totalPlayerCargoSCU(), getShipSpec(player.shipType).cargoSCU,
                          (st && st->blackMarket) ? "BLACK MARKET OPEN" : "REGULATED EXCHANGE");
            ui.text(rpX + 14, ry, capBuf, 1.12f, emerald); ry += 22;

            // Sub-toggle: Legal Core (6) vs Illicit Contraband ILL-01..08 (8)
            ui.fillRect(rpX + 14, ry, 170, 24, marketMode == 0 ? Vec4{0.10f, 0.25f, 0.18f, 1.0f} : Vec4{0.07f, 0.09f, 0.13f, 1.0f});
            ui.strokeRect(rpX + 14, ry, 170, 24, 1.1f, marketMode == 0 ? emerald : borderSlate);
            ui.textCentered(rpX + 99, ry + 6, "LEGAL GOODS (6)", 1.08f, marketMode == 0 ? emerald : textMuted);
            buttons.push_back({rpX + 14, ry, 170, 24, 14, 0, 0});

            ui.fillRect(rpX + 190, ry, 170, 24, marketMode == 1 ? Vec4{0.32f, 0.10f, 0.08f, 1.0f} : Vec4{0.07f, 0.09f, 0.13f, 1.0f});
            ui.strokeRect(rpX + 190, ry, 170, 24, 1.1f, marketMode == 1 ? crimson : borderSlate);
            ui.textCentered(rpX + 275, ry + 6, "CONTRABAND (ILL-01..08)", 1.02f, marketMode == 1 ? crimson : textMuted);
            buttons.push_back({rpX + 190, ry, 170, 24, 14, 1, 0});
            ry += 32;

            if (st) {
                int startC = (marketMode == 0) ? 0 : 6;
                int endC = (marketMode == 0) ? 6 : 14;
                float rH = (marketMode == 0) ? 62.0f : 50.0f;
                for (int c = startC; c < endC; ++c) {
                    const auto& m = st->market[c];
                    ui.fillRect(rpX + 12, ry, rpW - 24, rH - 4, {0.07f, 0.10f, 0.14f, 0.92f});
                    ui.strokeRect(rpX + 12, ry, rpW - 24, rH - 4, 1.0f, isContraband(c) ? crimson : borderSlate);
                    ui.text(rpX + 20, ry + 5, commodityName(c), 1.15f, isContraband(c) ? amber : textWhite);
                    char info[96];
                    std::snprintf(info, sizeof(info), "STK:%3d  BUY:%d  SELL:%d  YOU:%d",
                                  m.stock, m.buyPrice, m.sellPrice, world.playerCargo[c]);
                    ui.text(rpX + 20, ry + 20, info, 1.02f, m.stock < 40 ? orange : textMuted);

                    ui.fillRect(rpX + 20, ry + rH - 22, 155, 15, {0.08f, 0.24f, 0.16f, 0.95f});
                    ui.textCentered(rpX + 97, ry + rH - 19, "BUY 1 SCU", 1.02f, emerald);
                    buttons.push_back({rpX + 20, ry + rH - 22, 155, 15, 5, st->id, c});

                    ui.fillRect(rpX + 186, ry + rH - 22, 160, 15, {0.28f, 0.18f, 0.06f, 0.95f});
                    ui.textCentered(rpX + 266, ry + rH - 19, "SELL 1 SCU", 1.02f, amber);
                    buttons.push_back({rpX + 186, ry + rH - 22, 160, 15, 6, st->id, c});
                    ry += rH;
                }
            }
        } else if (rightPanelTab == 2) {
            // ==================== TAB 2: COMPLETE 38-SHIP DRYDOCK CATALOG (XS / S / M / L / XL / XXL!) ====================
            ui.text(rpX + 14, ry, "GALACTIC DRYDOCK // ALL 38 SHIPS (DOC 09)", 1.28f, amber); ry += 22;
            const char* clsTabs[4] = {"XS/S (12)", "M (9)", "L (9)", "XL/XXL (8)"};
            for (int f = 0; f < 4; ++f) {
                float fx = rpX + 12 + f * 89.0f;
                bool a = (shipClassFilter == f);
                ui.fillRect(fx, ry, 84, 24, a ? Vec4{0.14f, 0.24f, 0.34f, 1.0f} : Vec4{0.07f, 0.09f, 0.13f, 1.0f});
                ui.strokeRect(fx, ry, 84, 24, 1.1f, a ? cyan : borderSlate);
                ui.textCentered(fx + 42, ry + 6, clsTabs[f], 1.0f, a ? cyan : textMuted);
                buttons.push_back({fx, ry, 84, 24, 13, f, 0});
            }
            ry += 30;

            int sMin = (shipClassFilter == 0) ? 0 : (shipClassFilter == 1 ? 12 : (shipClassFilter == 2 ? 21 : 30));
            int sMax = (shipClassFilter == 0) ? 12 : (shipClassFilter == 1 ? 21 : (shipClassFilter == 2 ? 30 : 38));
            int count = sMax - sMin;
            float rowH = std::min(58.0f, (rpH - 108.0f) / static_cast<float>(count));
            const auto& specs = allShipSpecs();
            for (int idx = sMin; idx < sMax; ++idx) {
                const auto& sp = specs[idx];
                bool cur = (static_cast<int>(player.shipType) == idx);
                bool owned = world.empire.ownedShips[idx];
                bool canBuy = (world.playerCredits >= sp.priceMC);
                ui.fillRect(rpX + 12, ry, rpW - 24, rowH - 3, cur ? Vec4{0.10f, 0.26f, 0.18f, 0.96f} : Vec4{0.075f, 0.10f, 0.14f, 0.92f});
                ui.strokeRect(rpX + 12, ry, rpW - 24, rowH - 3, 1.1f, cur ? emerald : (owned ? cyan : borderSlate));
                char l1[128], l2[128];
                std::snprintf(l1, sizeof(l1), "[%s] %s %s", sp.shipClass, sp.code, sp.name);
                std::snprintf(l2, sizeof(l2), "%.0fM | %d SCU | %lldK MC", sp.lengthM, sp.cargoSCU, (long long)(sp.priceMC / 1000));
                ui.text(rpX + 18, ry + 5, l1, 1.05f, cur ? emerald : (owned ? cyan : amber));
                ui.text(rpX + 18, ry + 21, l2, 0.95f, textWhite);
                if (rowH >= 48.0f) ui.text(rpX + 18, ry + 35, sp.role, 0.90f, textMuted);

                // BOARD / BUY button
                float btnW = 58.0f, btnH = std::min(22.0f, rowH - 12.0f);
                float bx1 = rpX + rpW - 140.0f;
                float bx2 = rpX + rpW - 76.0f;
                float by = ry + (rowH - 3 - btnH) * 0.5f;
                const char* lbl = cur ? "ACTIVE" : (owned ? "BOARD" : "BUY");
                ui.fillRect(bx1, by, btnW, btnH, owned ? Vec4{0.10f, 0.26f, 0.22f, 1.0f} : (canBuy ? Vec4{0.26f, 0.18f, 0.06f, 1.0f} : Vec4{0.09f, 0.10f, 0.13f, 0.85f}));
                ui.strokeRect(bx1, by, btnW, btnH, 1.0f, owned ? emerald : (canBuy ? amber : borderSlate));
                ui.textCentered(bx1 + btnW * 0.5f, by + btnH * 0.5f - 4.0f, lbl, 0.90f, owned ? emerald : (canBuy ? amber : textMuted));
                buttons.push_back({bx1, by, btnW, btnH, 7, idx, 0});

                // +FLEET commission button
                ui.fillRect(bx2, by, btnW, btnH, (owned || canBuy) ? Vec4{0.08f, 0.20f, 0.30f, 1.0f} : Vec4{0.08f, 0.09f, 0.12f, 0.8f});
                ui.strokeRect(bx2, by, btnW, btnH, 1.0f, (owned || canBuy) ? cyan : borderSlate);
                ui.textCentered(bx2 + btnW * 0.5f, by + btnH * 0.5f - 4.0f, "+FLEET", 0.90f, (owned || canBuy) ? cyan : textMuted);
                buttons.push_back({bx2, by, btnW, btnH, 17, idx, 0});
                ry += rowH;
            }
        } else {
            // ==================== TAB 3: EMPIRE STATION BUILDER (14 MODULES + MOD-18) & SECTOR SOVEREIGNTY! ====================
            const auto& curRt = world.galaxy.systems[world.galaxy.activeSystemId - 1];
            ui.text(rpX + 14, ry, "MODULAR STATION CONSTRUCTION (DOC 15/20)", 1.25f, emerald); ry += 20;
            ui.text(rpX + 14, ry, std::string("SECTOR: ") + activeSys.code + " (" + (curRt.playerOwned ? "PLAYER SOVEREIGN" : (activeSys.playerClaimable ? "CLAIMABLE!" : factionTag(curRt.currentOwner))) + ")", 1.1f, curRt.playerOwned ? emerald : amber);

            // Page toggle (0..7 vs 8..14)
            ui.fillRect(rpX + rpW - 102, ry - 4, 88, 22, {0.10f, 0.18f, 0.26f, 1.0f});
            ui.strokeRect(rpX + rpW - 102, ry - 4, 88, 22, 1.0f, cyan);
            ui.textCentered(rpX + rpW - 58, ry + 1, empirePage == 0 ? "NEXT >" : "< PREV", 1.0f, cyan);
            buttons.push_back({rpX + rpW - 102, ry - 4, 88, 22, 16, 1 - empirePage, 0});
            ry += 26;

            const auto& mods = allStationModules();
            int mStart = empirePage * 8;
            int mEnd = std::min(15, mStart + 8);
            float mH = std::min(66.0f, (rpH - 104.0f) / 8.0f);
            for (int i = mStart; i < mEnd; ++i) {
                const auto& m = mods[i];
                bool canAfford = (world.playerCredits >= m.buildCostMC);
                ui.fillRect(rpX + 12, ry, rpW - 24, mH - 4, m.grantsSovereignty ? Vec4{0.10f, 0.22f, 0.16f, 0.95f} : Vec4{0.075f, 0.10f, 0.14f, 0.92f});
                ui.strokeRect(rpX + 12, ry, rpW - 24, mH - 4, 1.1f, m.grantsSovereignty ? emerald : (m.enablesModBench ? cyan : borderSlate));
                char ml1[128], ml2[128];
                std::snprintf(ml1, sizeof(ml1), "%s %s", m.code, m.name);
                std::snprintf(ml2, sizeof(ml2), "%s  (%dK MC | +%d/m)", m.role, m.buildCostMC / 1000, m.incomePerMinMC);
                ui.text(rpX + 18, ry + 7, ml1, 1.02f, m.grantsSovereignty ? emerald : amber);
                ui.text(rpX + 18, ry + 25, ml2, 0.88f, canAfford ? textWhite : textMuted);
                ui.fillRect(rpX + rpW - 82, ry + 11, 64, 26, canAfford ? Vec4{0.10f, 0.30f, 0.18f, 1.0f} : Vec4{0.08f, 0.09f, 0.12f, 0.8f});
                ui.strokeRect(rpX + rpW - 82, ry + 11, 64, 26, 1.0f, canAfford ? emerald : borderSlate);
                ui.textCentered(rpX + rpW - 50, ry + 18, "BUILD", 1.0f, canAfford ? emerald : textMuted);
                buttons.push_back({rpX + rpW - 82, ry + 11, 64, 26, 15, i, 0});
                ry += mH;
            }
        }

        // Bottom Status Bar
        ui.fillRect(0, H - 34, W, 34, {0.05f, 0.07f, 0.095f, 0.98f});
        ui.line({0, H - 34}, {W, H - 34}, 1.2f, borderSlate);
        char btm[220];
        std::snprintf(btm, sizeof(btm),
                      "MET %.0fS  //  SYSTEM %s %s  //  SHIPS: %zu  //  RELINK RINGS: %s  //  [I] M-SLATE & MOD-18  |  [F5] SAVE",
                      world.simTime, activeSys.code, activeSys.name, world.ships.size(),
                      world.galaxy.relinkRing1Repaired ? "ONLINE" : "COLLAPSED");
        ui.text(18, H - 22, btm, 1.2f, textMuted);

        ui.flush();
    }

    bool handleClick(float mx, float my, World& world, PlayerState& player) {
        for (const auto& b : buttons) {
            if (mx >= b.x && mx <= b.x + b.w && my >= b.y && my <= b.y + b.h) {
                if (b.actionType == 1) {
                    world.selectedFleetShipId = b.argA;
                } else if (b.actionType == 2) {
                    world.selectedMapZoneId = b.argA;
                } else if (b.actionType == 3) {
                    player.startSlipJump(world, b.argA);
                    player.mapOpen = false;
                } else if (b.actionType == 4) {
                    for (auto& s : world.ships) {
                        if (s.id == b.argA) {
                            s.order = static_cast<FleetOrderType>(b.argB);
                            if (s.order == FleetOrderType::FlyToZone) s.targetZoneId = world.selectedMapZoneId;
                            for (auto& rf : world.playerFleetRoster) if (rf.id == s.id) rf.order = s.order;
                            world.pushComms(s.callsign, std::string("Acknowledged: ") + fleetOrderName(s.order) + ".", {0.35f, 0.90f, 0.56f});
                            break;
                        }
                    }
                } else if (b.actionType == 5 || b.actionType == 6) {
                    Station* st = nullptr;
                    for (auto& s : world.stations) if (s.id == b.argA) st = &s;
                    if (st) {
                        int c = b.argB;
                        int cap = getShipSpec(player.shipType).cargoSCU;
                        if (b.actionType == 5) {
                            if (st->market[c].stock > 0 && world.totalPlayerCargoSCU() < cap && world.playerCredits >= st->market[c].buyPrice) {
                                world.playerCredits -= st->market[c].buyPrice;
                                st->market[c].stock--;
                                world.playerCargo[c]++;
                                st->recomputePrices();
                            }
                        } else {
                            if (world.playerCargo[c] > 0) {
                                int payout = st->market[c].sellPrice;
                                if (world.campaign.corporateDebtMC > 0 && c <= 3) {
                                    int garnish = payout / 5;
                                    world.campaign.corporateDebtMC = std::max<int64_t>(0, world.campaign.corporateDebtMC - garnish);
                                    payout -= garnish;
                                }
                                world.playerCredits += payout;
                                world.playerCargo[c]--;
                                st->market[c].stock++;
                                st->recomputePrices();
                                if (st->id == 1 && c == (int)CommodityId::SiliconWafers && !world.missions.empty() && !world.missions[0].completed) {
                                    world.missions[0].progress = std::min(1.0f, world.missions[0].progress + 0.5f);
                                    if (world.missions[0].progress >= 1.0f) {
                                        world.missions[0].completed = true;
                                        world.campaign.contractsCompleted++;
                                        world.playerCredits += world.missions[0].rewardMC;
                                        world.pushComms("PORT VESPER FMC", "Silicon bottleneck eased! Contract payout +" + std::to_string(world.missions[0].rewardMC) + " MC.", {0.38f, 0.94f, 0.58f});
                                    }
                                }
                            }
                        }
                    }
                } else if (b.actionType == 7) {
                    ShipArchetype arch = static_cast<ShipArchetype>(b.argA);
                    const auto& sp = getShipSpec(arch);
                    if (world.empire.ownedShips[b.argA]) {
                        player.switchShip(arch, &world.empire);
                        world.pushComms("DRYDOCK CONTROL", std::string("Command transferred to ") + sp.code + " " + sp.name + " (CLASS " + sp.shipClass + ").", {0.98f, 0.72f, 0.24f});
                    } else if (world.playerCredits >= sp.priceMC) {
                        world.playerCredits -= sp.priceMC;
                        world.empire.ownedShips[b.argA] = true;
                        player.switchShip(arch, &world.empire);
                        world.pushComms("DRYDOCK PURCHASE", std::string("Purchased & boarded ") + sp.code + " " + sp.name + " (-" + std::to_string(sp.priceMC) + " MC).", {0.34f, 0.94f, 0.58f});
                    } else {
                        world.pushComms("DRYDOCK CONTROL", "Insufficient credits for " + std::string(sp.name) + " (" + std::to_string(sp.priceMC) + " MC required).", {0.96f, 0.36f, 0.22f});
                    }
                } else if (b.actionType == 17) {
                    ShipArchetype arch = static_cast<ShipArchetype>(b.argA);
                    const auto& sp = getShipSpec(arch);
                    if (world.empire.ownedShips[b.argA] || world.playerCredits >= sp.priceMC) {
                        if (!world.empire.ownedShips[b.argA]) {
                            world.playerCredits -= sp.priceMC;
                            world.empire.ownedShips[b.argA] = true;
                        }
                        int newId = 500 + static_cast<int>(world.playerFleetRoster.size());
                        NpcShip ns;
                        ns.id = newId;
                        ns.callsign = std::string(sp.code) + " WING-" + std::to_string(world.playerFleetRoster.size() + 1);
                        ns.archetype = arch;
                        ns.faction = Faction::Player;
                        ns.playerOwned = true;
                        ns.hostile = false;
                        ns.zoneId = world.playerActiveZone;
                        ns.pos = player.shipPos + Vec3d{85.0 * (world.playerFleetRoster.size() + 1), 15.0, -90.0};
                        ns.hull = sp.maxHull; ns.maxHull = sp.maxHull;
                        ns.shield = sp.maxShield; ns.maxShield = sp.maxShield;
                        ns.order = FleetOrderType::EscortPlayer;
                        world.playerFleetRoster.push_back(ns);
                        world.ships.push_back(ns);
                        world.pushComms("FLEET COMMISSION", ns.callsign + " deployed to escort wing!", {0.35f, 0.92f, 0.98f});
                    } else {
                        world.pushComms("FLEET COMMISSION", "Insufficient credits to commission " + std::string(sp.name) + ".", {0.96f, 0.36f, 0.22f});
                    }
                } else if (b.actionType == 8) {
                    world.setaMultiplier = static_cast<float>(b.argA);
                } else if (b.actionType == 9) {
                    rightPanelTab = b.argA;
                } else if (b.actionType == 10) {
                    galaxyMapMode = (b.argA != 0);
                } else if (b.actionType == 11) {
                    world.galaxy.selectedGalaxySysId = b.argA;
                } else if (b.actionType == 12) {
                    if (player.jumpToSystem(world, b.argA, b.argB != 0)) {
                        player.mapOpen = false;
                    }
                } else if (b.actionType == 13) {
                    shipClassFilter = b.argA;
                } else if (b.actionType == 14) {
                    marketMode = b.argA;
                } else if (b.actionType == 15) {
                    world.buildPlayerStationModule(b.argA, player.shipPos);
                } else if (b.actionType == 16) {
                    empirePage = b.argA;
                }
                return true;
            }
        }
        return false;
    }
};

} // namespace meridian
