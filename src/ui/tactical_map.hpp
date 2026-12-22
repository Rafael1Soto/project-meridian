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
    int actionType = 0; // 1=SelectShip, 2=SelectZone, 3=SlipJump, 4=SetOrder, 5=BuyComm, 6=SellComm, 7=SwitchShip, 8=Seta
    int argA = 0;
    int argB = 0;
};

// X4-Style 2.5D Hex-Sector Tactical Map, Fleet Command, & Commodity Market (Matching UI_Concept_06_v2!)
class TacticalMapUI {
public:
    std::vector<MapClickButton> buttons;
    int rightPanelTab = 0; // 0=ORDERS/FLEET, 1=STATION MARKET, 2=SHIPYARD

    void render(Canvas2D& ui, const World& world, const PlayerState& player,
                int screenW, int screenH, float timeSec) {
        if (!player.mapOpen) return;
        buttons.clear();

        float W = static_cast<float>(screenW);
        float H = static_cast<float>(screenH);
        ui.begin(W, H);

        // Rich multi-color aerospace dark slate command backdrop (Doc 07 §1.4 & UI_Concept_06_v2!)
        const Vec4 bgDark{0.045f, 0.060f, 0.082f, 0.94f};
        const Vec4 panelBg{0.068f, 0.088f, 0.116f, 0.95f};
        const Vec4 borderSlate{0.24f, 0.34f, 0.44f, 0.85f};
        const Vec4 textWhite{0.92f, 0.95f, 0.98f, 1.0f};
        const Vec4 textMuted{0.58f, 0.67f, 0.76f, 1.0f};
        const Vec4 emerald{0.22f, 0.86f, 0.50f, 1.0f};
        const Vec4 cyan{0.28f, 0.80f, 0.95f, 1.0f};
        const Vec4 amber{0.98f, 0.70f, 0.22f, 1.0f};
        const Vec4 orange{0.95f, 0.48f, 0.16f, 1.0f};
        const Vec4 crimson{0.95f, 0.26f, 0.22f, 1.0f};
        const Vec4 cobalt{0.28f, 0.56f, 0.96f, 1.0f};

        ui.fillRect(0, 0, W, H, bgDark);

        // ==================== TOP COMMAND HEADER BAR ====================
        ui.fillRect(0, 0, W, 46, {0.055f, 0.075f, 0.102f, 0.98f});
        ui.line({0, 46}, {W, 46}, 1.5f, borderSlate);
        ui.text(18, 15, "MERIDIAN SECTOR COMMAND // TACTICAL HEX MAP // SYSTEM S-14: CINDER REACH", 1.8f, textWhite);

        char topR[128];
        std::snprintf(topR, sizeof(topR), "CREDITS: %d MC  //  SETA: %.0fX  //  [M] CLOSE", world.playerCredits, world.setaMultiplier);
        ui.text(W - ui.textWidth(topR, 1.6f) - 18, 16, topR, 1.6f, amber);

        // Filter lens pills bar
        const char* lenses[5] = {"TRADE LENS", "MINING LENS", "RADAR NET", "FACTIONS", "BOTTLENECKS"};
        Vec4 lensCols[5] = {emerald, orange, cyan, cobalt, amber};
        float lx = W * 0.5f - 310.0f;
        for (int i = 0; i < 5; ++i) {
            ui.fillRect(lx, 56, 118, 26, {0.08f, 0.11f, 0.15f, 0.9f});
            ui.strokeRect(lx, 56, 118, 26, 1.3f, lensCols[i]);
            ui.textCentered(lx + 59, 64, lenses[i], 1.25f, lensCols[i]);
            lx += 124.0f;
        }

        // ==================== CENTER 2.5D HEX-SECTOR MAP (CINDER REACH ZONES 1-7) ====================
        Vec2 mapCtr{W * 0.5f, H * 0.53f};
        float hexR = std::min(W, H) * 0.34f;

        // Outer surrounding ghost hexes (Orion Spur neighbor sectors matching UI_Concept_06!)
        for (int i = 0; i < 6; ++i) {
            float a = (static_cast<float>(i) / 6.0f) * TAUf + PIf / 6.0f;
            Vec2 nc{mapCtr.x + std::cos(a) * hexR * 1.78f, mapCtr.y + std::sin(a) * hexR * 1.78f};
            ui.strokeHex(nc, hexR, 1.4f, {0.16f, 0.22f, 0.30f, 0.48f});
        }
        // Primary Cinder Reach Hex Sector Boundary
        ui.fillHex(mapCtr, hexR, {0.065f, 0.095f, 0.135f, 0.42f});
        ui.strokeHex(mapCtr, hexR, 3.0f, cyan);
        ui.fillRect(mapCtr.x - 165, mapCtr.y - hexR + 14, 330, 26, {0.08f, 0.13f, 0.19f, 0.92f});
        ui.strokeRect(mapCtr.x - 165, mapCtr.y - hexR + 14, 330, 26, 1.2f, cyan);
        ui.textCentered(mapCtr.x, mapCtr.y - hexR + 21, "PRIMARY SECTOR: CINDER REACH [S-14]", 1.35f, textWhite);

        // Helper to map Zone hex coordinates to screen pixel
        auto zoneScreenPos = [&](int zoneId) -> Vec2 {
            const auto& z = world.zones[clamp(zoneId - 1, 0, (int)world.zones.size() - 1)];
            return {mapCtr.x + z.hexCoord.x * hexR * 1.15f, mapCtr.y - z.hexCoord.y * hexR * 1.15f};
        };

        // Slip-Drive Trade Highway Lanes connecting zones
        const int edges[7][2] = {{1, 2}, {2, 3}, {3, 4}, {2, 5}, {4, 6}, {5, 6}, {5, 7}};
        for (const auto& e : edges) {
            ui.dashedLine(zoneScreenPos(e[0]), zoneScreenPos(e[1]), 2.0f, 10.0f, 7.0f, {0.26f, 0.56f, 0.72f, 0.65f});
        }

        // Draw each of the 7 Cinder Reach Zones with radar circles, stations & trade offer pills!
        for (const auto& z : world.zones) {
            Vec2 zp = zoneScreenPos(z.id);
            bool sel = (z.id == world.selectedMapZoneId);
            bool here = (z.id == world.playerActiveZone);

            // Cyan Satellite Radar Coverage Ring
            ui.fillCircle(zp, sel ? 48.0f : 34.0f, 28, {0.15f, 0.52f, 0.68f, sel ? 0.16f : 0.08f});
            ui.strokeCircle(zp, sel ? 48.0f : 34.0f, 28, sel ? 2.0f : 1.1f, here ? emerald : (sel ? amber : cyan));

            // Zone Station Icon
            ui.fillRect(zp.x - 8, zp.y - 8, 16, 16, here ? emerald : (sel ? amber : cobalt));
            ui.strokeRect(zp.x - 10, zp.y - 10, 20, 20, 1.5f, textWhite);
            ui.textCentered(zp.x, zp.y + 15, z.code + " " + z.name, 1.2f, sel ? amber : textWhite);

            // Live Trade Offer Pills matching UI_Concept_06_v2!
            if (z.id == 2) {
                ui.fillRect(zp.x - 66, zp.y - 34, 132, 18, {0.42f, 0.14f, 0.06f, 0.92f});
                ui.strokeRect(zp.x - 66, zp.y - 34, 132, 18, 1.0f, orange);
                ui.textCentered(zp.x, zp.y - 29, "WAFERS: +180%!", 1.1f, amber);
            } else if (z.id == 3) {
                ui.fillRect(zp.x - 58, zp.y - 34, 116, 18, {0.08f, 0.30f, 0.18f, 0.92f});
                ui.strokeRect(zp.x - 58, zp.y - 34, 116, 18, 1.0f, emerald);
                ui.textCentered(zp.x, zp.y - 29, "TITANIUM ORE", 1.1f, emerald);
            } else if (z.id == 4) {
                ui.fillRect(zp.x - 54, zp.y - 34, 108, 18, {0.08f, 0.24f, 0.34f, 0.92f});
                ui.strokeRect(zp.x - 54, zp.y - 34, 108, 18, 1.0f, cyan);
                ui.textCentered(zp.x, zp.y - 29, "HE-3 // CRYO", 1.1f, cyan);
            } else if (z.id == 5) {
                ui.fillRect(zp.x - 58, zp.y - 34, 116, 18, {0.38f, 0.08f, 0.08f, 0.92f});
                ui.strokeRect(zp.x - 58, zp.y - 34, 116, 18, 1.0f, crimson);
                ui.textCentered(zp.x, zp.y - 29, "DERELICT + KST", 1.1f, crimson);
            }

            buttons.push_back({zp.x - 42, zp.y - 36, 84, 70, 2, z.id, 0});
        }

        // Draw Live Ships orbiting their zones on the Tactical Map!
        for (const auto& sh : world.ships) {
            if (sh.softDead) continue;
            Vec2 base = zoneScreenPos(sh.zoneId);
            float ang = static_cast<float>(sh.id) * 1.35f + timeSec * (sh.hostile ? 0.65f : 0.35f);
            Vec2 sp{base.x + std::cos(ang) * 28.0f, base.y + std::sin(ang) * 24.0f};
            Vec4 col = sh.hostile ? crimson : (sh.playerOwned ? emerald : cobalt);
            if (sh.hostile) {
                // Red hostile diamond
                ui.addTri({sp.x, sp.y - 7}, {sp.x + 7, sp.y}, {sp.x, sp.y + 7}, col);
                ui.addTri({sp.x, sp.y - 7}, {sp.x, sp.y + 7}, {sp.x - 7, sp.y}, col);
            } else {
                ui.fillCircle(sp, sh.playerOwned ? 5.5f : 4.0f, 10, col);
                if (sh.id == world.selectedFleetShipId) {
                    ui.strokeCircle(sp, 11.0f, 16, 1.6f, amber);
                }
            }
        }

        // Player Flagship Gold Marker
        Vec2 pMapPos = zoneScreenPos(world.playerActiveZone);
        ui.strokeCircle(pMapPos, 15.0f + 3.0f * std::sin(timeSec * 4.0f), 20, 2.0f, amber);

        // ==================== DOCKED LEFT PANEL: PROPERTY OWNED & FLEET HIERARCHY ====================
        float lpX = 16, lpY = 92, lpW = 315, lpH = H - 146;
        ui.fillRect(lpX, lpY, lpW, lpH, panelBg);
        ui.strokeRect(lpX, lpY, lpW, lpH, 1.5f, borderSlate);
        ui.fillRect(lpX, lpY, lpW, 30, {0.10f, 0.14f, 0.19f, 1.0f});
        ui.text(lpX + 12, lpY + 9, "PROPERTY OWNED & FLEET TREE", 1.45f, textWhite);

        float cy = lpY + 42;
        // Player Flagship entry
        const auto& pSp = getShipSpec(player.shipType);
        ui.fillRect(lpX + 10, cy, lpW - 20, 46, {0.12f, 0.17f, 0.22f, 0.95f});
        ui.strokeRect(lpX + 10, cy, lpW - 20, 46, 1.4f, amber);
        ui.fillCircle({lpX + 24, cy + 16}, 5.0f, 10, amber);
        ui.text(lpX + 36, cy + 8, std::string("[FLAGSHIP] ") + pSp.code + " " + pSp.name, 1.3f, amber);
        ui.text(lpX + 36, cy + 26, "ZONE Z-0" + std::to_string(world.playerActiveZone) + " // PLAYER HELM", 1.15f, emerald);
        cy += 56;

        ui.text(lpX + 12, cy, "AUTOMATED FLEET WINGS (CLICK TO ORDER)", 1.15f, cyan);
        cy += 20;
        for (const auto& sh : world.ships) {
            if (!sh.playerOwned) continue;
            bool sel = (sh.id == world.selectedFleetShipId);
            ui.fillRect(lpX + 10, cy, lpW - 20, 46, sel ? Vec4{0.14f, 0.22f, 0.30f, 0.96f} : Vec4{0.08f, 0.11f, 0.15f, 0.9f});
            ui.strokeRect(lpX + 10, cy, lpW - 20, 46, sel ? 1.6f : 1.0f, sel ? emerald : borderSlate);
            ui.fillCircle({lpX + 24, cy + 16}, 4.5f, 10, emerald);
            ui.text(lpX + 36, cy + 8, sh.callsign, 1.35f, textWhite);
            ui.text(lpX + 36, cy + 26, std::string(fleetOrderName(sh.order)) + " (Z-0" + std::to_string(sh.zoneId) + ")", 1.15f, sel ? amber : textMuted);
            buttons.push_back({lpX + 10, cy, lpW - 20, 46, 1, sh.id, 0});
            cy += 52;
        }

        // Active Contracts Summary in bottom of Left Panel
        cy += 10;
        ui.text(lpX + 12, cy, "ACTIVE CINDER REACH CONTRACTS", 1.2f, amber);
        cy += 20;
        for (const auto& m : world.missions) {
            if (cy + 42 > lpY + lpH) break;
            ui.fillRect(lpX + 10, cy, lpW - 20, 38, {0.07f, 0.09f, 0.12f, 0.88f});
            ui.strokeRect(lpX + 10, cy, lpW - 20, 38, 1.0f, m.completed ? emerald : borderSlate);
            ui.text(lpX + 16, cy + 7, m.title, 1.15f, m.completed ? emerald : textWhite);
            char mb[64];
            std::snprintf(mb, sizeof(mb), "%s  |  %d MC  |  Z-0%d", m.completed ? "DONE" : "ACTIVE", m.rewardMC, m.targetZone);
            ui.text(lpX + 16, cy + 22, mb, 1.05f, m.completed ? emerald : amber);
            cy += 44;
        }

        // ==================== DOCKED RIGHT PANEL: INSPECTOR, FLEET ORDERS, MARKET & SHIPYARD ====================
        float rpW = 355, rpX = W - rpW - 16, rpY = 92, rpH = H - 146;
        ui.fillRect(rpX, rpY, rpW, rpH, panelBg);
        ui.strokeRect(rpX, rpY, rpW, rpH, 1.5f, borderSlate);

        // 3 Tabs: FLEET & JUMP | MARKET | SHIPYARD
        const char* tabNames[3] = {"FLEET/JUMP", "MARKET", "SHIPYARD"};
        for (int t = 0; t < 3; ++t) {
            float tx = rpX + t * (rpW / 3.0f);
            bool act = (rightPanelTab == t);
            ui.fillRect(tx, rpY, rpW / 3.0f, 32, act ? Vec4{0.14f, 0.22f, 0.30f, 1.0f} : Vec4{0.07f, 0.09f, 0.13f, 1.0f});
            ui.strokeRect(tx, rpY, rpW / 3.0f, 32, 1.2f, act ? amber : borderSlate);
            ui.textCentered(tx + rpW / 6.0f, rpY + 10, tabNames[t], 1.25f, act ? amber : textMuted);
            buttons.push_back({tx, rpY, rpW / 3.0f, 32, 9, t, 0});
        }

        float ry = rpY + 46;
        if (rightPanelTab == 0) {
            // Selected Zone Slip-Drive Jump Button
            const auto& selZ = world.zones[clamp(world.selectedMapZoneId - 1, 0, (int)world.zones.size() - 1)];
            ui.text(rpX + 14, ry, "SELECTED ZONE: " + selZ.code + " " + selZ.name, 1.35f, cyan);
            ry += 20;
            ui.text(rpX + 14, ry, "JURISDICTION: " + selZ.security, 1.15f, textMuted);
            ry += 24;

            ui.fillRect(rpX + 14, ry, rpW - 28, 36, {0.10f, 0.26f, 0.36f, 0.96f});
            ui.strokeRect(rpX + 14, ry, rpW - 28, 36, 1.6f, cyan);
            ui.textCentered(rpX + rpW * 0.5f, ry + 11, "ENGAGE SLIP-DRIVE TO " + selZ.code, 1.45f, textWhite);
            buttons.push_back({rpX + 14, ry, rpW - 28, 36, 3, selZ.id, 0});
            ry += 50;

            // Selected Fleet Ship Orders
            const NpcShip* selShip = nullptr;
            for (const auto& s : world.ships) {
                if (s.id == world.selectedFleetShipId) { selShip = &s; break; }
            }
            ui.line({rpX + 12, ry}, {rpX + rpW - 12, ry}, 1.0f, borderSlate);
            ry += 14;
            ui.text(rpX + 14, ry, selShip ? ("FLEET ORDERS // " + selShip->callsign) : "SELECT A FLEET SHIP", 1.4f, amber);
            ry += 24;

            if (selShip) {
                const FleetOrderType orders[5] = {
                    FleetOrderType::EscortPlayer,
                    FleetOrderType::TradeSiliconRoute,
                    FleetOrderType::MineAnvilBelt,
                    FleetOrderType::AttackHostiles,
                    FleetOrderType::FlyToZone
                };
                const char* ordLabels[5] = {
                    "ORDER: ESCORT MY FLAGSHIP",
                    "ORDER: AUTO-TRADE SILICON LOOP",
                    "ORDER: MINE ANVIL BELT (Z-03)",
                    "ORDER: INTERCEPT HOSTILES",
                    "ORDER: DEPLOY TO SELECTED ZONE"
                };
                for (int k = 0; k < 5; ++k) {
                    bool isCur = (selShip->order == orders[k]);
                    ui.fillRect(rpX + 14, ry, rpW - 28, 32, isCur ? Vec4{0.12f, 0.28f, 0.18f, 0.96f} : Vec4{0.08f, 0.11f, 0.15f, 0.92f});
                    ui.strokeRect(rpX + 14, ry, rpW - 28, 32, 1.2f, isCur ? emerald : borderSlate);
                    ui.text(rpX + 24, ry + 10, ordLabels[k], 1.25f, isCur ? emerald : textWhite);
                    buttons.push_back({rpX + 14, ry, rpW - 28, 32, 4, selShip->id, static_cast<int>(orders[k])});
                    ry += 38;
                }
            }

            // SETA Time Acceleration Controls
            ry += 12;
            ui.text(rpX + 14, ry, "ORBITAL TIME COMPRESSION (SETA)", 1.25f, amber);
            ry += 22;
            const int setaVals[4] = {1, 2, 5, 10};
            for (int k = 0; k < 4; ++k) {
                float bx = rpX + 14 + k * 82.0f;
                bool active = (static_cast<int>(world.setaMultiplier) == setaVals[k]);
                ui.fillRect(bx, ry, 74, 30, active ? Vec4{0.34f, 0.24f, 0.06f, 0.95f} : Vec4{0.08f, 0.10f, 0.14f, 0.92f});
                ui.strokeRect(bx, ry, 74, 30, 1.3f, active ? amber : borderSlate);
                ui.textCentered(bx + 37, ry + 9, std::to_string(setaVals[k]) + "X", 1.4f, active ? amber : textWhite);
                buttons.push_back({bx, ry, 74, 30, 8, setaVals[k], 0});
            }
        } else if (rightPanelTab == 1) {
            // LIVE RESOURCE-HONEST STATION COMMODITY MARKET (Doc 10 & 11!)
            const Station* st = world.findNearestStation(player.shipPos, 20000.0);
            if (!st && !world.stations.empty()) st = &world.stations[0];
            ui.text(rpX + 14, ry, st ? ("MARKET // " + st->name) : "NO STATION", 1.4f, amber);
            ry += 20;
            char capBuf[64];
            std::snprintf(capBuf, sizeof(capBuf), "HOLD: %d / %d SCU  |  CREDITS: %d MC",
                          world.totalPlayerCargoSCU(), getShipSpec(player.shipType).cargoSCU, world.playerCredits);
            ui.text(rpX + 14, ry, capBuf, 1.2f, emerald);
            ry += 26;

            if (st) {
                for (int c = 0; c < 6; ++c) {
                    const auto& m = st->market[c];
                    ui.fillRect(rpX + 12, ry, rpW - 24, 58, {0.07f, 0.10f, 0.14f, 0.92f});
                    ui.strokeRect(rpX + 12, ry, rpW - 24, 58, 1.0f, borderSlate);
                    ui.text(rpX + 20, ry + 7, commodityName(c), 1.3f, textWhite);
                    char info[96];
                    std::snprintf(info, sizeof(info), "STK:%3d  BUY:%d  SELL:%d  YOU:%d",
                                  m.stock, m.buyPrice, m.sellPrice, world.playerCargo[c]);
                    ui.text(rpX + 20, ry + 25, info, 1.1f, m.stock < 40 ? orange : textMuted);

                    // BUY 1 SCU & SELL 1 SCU buttons
                    ui.fillRect(rpX + 20, ry + 39, 145, 16, {0.08f, 0.24f, 0.16f, 0.95f});
                    ui.textCentered(rpX + 92, ry + 42, "BUY 1 SCU", 1.1f, emerald);
                    buttons.push_back({rpX + 20, ry + 39, 145, 16, 5, st->id, c});

                    ui.fillRect(rpX + 178, ry + 39, 152, 16, {0.28f, 0.18f, 0.06f, 0.95f});
                    ui.textCentered(rpX + 254, ry + 42, "SELL 1 SCU", 1.1f, amber);
                    buttons.push_back({rpX + 178, ry + 39, 152, 16, 6, st->id, c});
                    ry += 64;
                }
            }
        } else {
            // ORBITAL DRYDOCK SHIPYARD (Switch / Commission Canonical MERIDIAN Hulls!)
            ui.text(rpX + 14, ry, "PORT VESPER DRYDOCK // HULL BAY", 1.4f, amber);
            ry += 26;
            const ShipArchetype fleetOpts[4] = {
                ShipArchetype::Calypso, ShipArchetype::Pebble, ShipArchetype::Boreas, ShipArchetype::Broadsword
            };
            for (int k = 0; k < 4; ++k) {
                const auto& sp = getShipSpec(fleetOpts[k]);
                bool cur = (player.shipType == fleetOpts[k]);
                ui.fillRect(rpX + 14, ry, rpW - 28, 86, cur ? Vec4{0.12f, 0.24f, 0.18f, 0.96f} : Vec4{0.08f, 0.11f, 0.15f, 0.92f});
                ui.strokeRect(rpX + 14, ry, rpW - 28, 86, 1.4f, cur ? emerald : borderSlate);
                ui.text(rpX + 24, ry + 10, std::string(sp.code) + " " + sp.name + " [CLASS " + sp.shipClass + "]", 1.4f, cur ? emerald : amber);
                char sb[96];
                std::snprintf(sb, sizeof(sb), "LEN:%.0fM  CARGO:%d SCU  HULL:%.0f", sp.lengthM, sp.cargoSCU, sp.maxHull);
                ui.text(rpX + 24, ry + 32, sb, 1.15f, textWhite);
                ui.text(rpX + 24, ry + 50, sp.manufacturer, 1.1f, textMuted);
                ui.text(rpX + 24, ry + 66, cur ? "ACTIVE COMMAND HULL" : "CLICK TO COMMISSION & BOARD", 1.15f, cur ? emerald : cyan);
                buttons.push_back({rpX + 14, ry, rpW - 28, 86, 7, static_cast<int>(fleetOpts[k]), 0});
                ry += 94;
            }
        }

        // Bottom Status Bar
        ui.fillRect(0, H - 34, W, 34, {0.05f, 0.07f, 0.095f, 0.98f});
        ui.line({0, H - 34}, {W, H - 34}, 1.2f, borderSlate);
        char btm[160];
        std::snprintf(btm, sizeof(btm), "MET %.0fS  //  ACTIVE SHIPS: %zu  //  SILICON SHORTAGE: %d%%  //  CLICK ZONES TO SELECT & SLIP-JUMP",
                      world.simTime, world.ships.size(), static_cast<int>(world.siliconBottleneckSeverity * 100));
        ui.text(18, H - 22, btm, 1.3f, textMuted);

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
                        if (b.actionType == 5) { // Buy 1 SCU
                            if (st->market[c].stock > 0 && world.totalPlayerCargoSCU() < cap && world.playerCredits >= st->market[c].buyPrice) {
                                world.playerCredits -= st->market[c].buyPrice;
                                st->market[c].stock--;
                                world.playerCargo[c]++;
                                st->recomputePrices();
                            }
                        } else { // Sell 1 SCU
                            if (world.playerCargo[c] > 0) {
                                world.playerCredits += st->market[c].sellPrice;
                                world.playerCargo[c]--;
                                st->market[c].stock++;
                                st->recomputePrices();
                                if (st->id == 1 && c == (int)CommodityId::SiliconWafers && !world.missions.empty() && !world.missions[0].completed) {
                                    world.missions[0].progress = std::min(1.0f, world.missions[0].progress + 0.5f);
                                    if (world.missions[0].progress >= 1.0f) {
                                        world.missions[0].completed = true;
                                        world.playerCredits += world.missions[0].rewardMC;
                                        world.pushComms("PORT VESPER FMC", "Silicon bottleneck eased! Contract payout +" + std::to_string(world.missions[0].rewardMC) + " MC.", {0.38f, 0.94f, 0.58f});
                                    }
                                }
                            }
                        }
                    }
                } else if (b.actionType == 7) {
                    player.switchShip(static_cast<ShipArchetype>(b.argA));
                    const auto& sp = getShipSpec(player.shipType);
                    world.pushComms("DRYDOCK CONTROL", std::string("Command transferred to ") + sp.code + " " + sp.name + ".", {0.98f, 0.72f, 0.24f});
                } else if (b.actionType == 8) {
                    world.setaMultiplier = static_cast<float>(b.argA);
                } else if (b.actionType == 9) {
                    rightPanelTab = b.argA;
                }
                return true;
            }
        }
        return false;
    }
};

} // namespace meridian
