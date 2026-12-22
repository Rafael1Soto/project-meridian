#pragma once

#include "../core/math_types.hpp"
#include "../graphics/font_2d.hpp"
#include "../sim/player.hpp"
#include "../sim/world.hpp"
#include <cstdio>
#include <string>
#include <vector>

namespace meridian {

struct SlateButton {
    float x, y, w, h;
    int action = 0; // 1=Tab, 2=BuyEquipArmor, 3=BuyEquipWpn, 4=UseMed, 5=UseAntiRad, 6=UseStim, 7=InstallRefit, 8=SanitizeCore, 9=AdvanceArc, 10=BuyLicense, 11=ClearBounty, 12=ToggleRule, 13=ArmorPage
    int argA = 0;
    int argB = 0;
};

// M-Slate Personal Wrist Computer [I]: Modular Armor (19), Weapons (8), MOD-18 Ship Modding Bench (12),
// All 6 Galactic Plotlines, Faction Diplomacy (-30..+30), CrimeStat & Global Fleet Rules! (Docs 12, 16, 19, 20, 22)
class MSlateUI {
public:
    std::vector<SlateButton> buttons;
    int armorPage = 0; // 0..1 (10 per page across 19 sets)

    void render(Canvas2D& ui, const World& world, const PlayerState& player, int screenW, int screenH) {
        if (!player.loadout.mSlateOpen) return;
        buttons.clear();

        float W = static_cast<float>(screenW);
        float H = static_cast<float>(screenH);
        ui.begin(W, H);

        const Vec4 dim{0.025f, 0.036f, 0.050f, 0.88f};
        const Vec4 bg{0.055f, 0.075f, 0.104f, 0.96f};
        const Vec4 border{0.28f, 0.42f, 0.56f, 0.92f};
        const Vec4 amber{0.98f, 0.72f, 0.24f, 1.0f};
        const Vec4 cyan{0.30f, 0.84f, 0.96f, 1.0f};
        const Vec4 emerald{0.24f, 0.90f, 0.54f, 1.0f};
        const Vec4 crimson{0.96f, 0.28f, 0.22f, 1.0f};
        const Vec4 white{0.94f, 0.96f, 0.99f, 1.0f};
        const Vec4 muted{0.60f, 0.68f, 0.76f, 1.0f};

        ui.fillRect(0, 0, W, H, dim);

        float px = W * 0.07f, py = H * 0.06f, pw = W * 0.86f, ph = H * 0.88f;
        ui.fillRect(px, py, pw, ph, bg);
        ui.strokeRect(px, py, pw, ph, 2.0f, cyan);

        // Header bar
        ui.fillRect(px, py, pw, 44, {0.08f, 0.12f, 0.17f, 1.0f});
        ui.text(px + 18, py + 13, "M-SLATE WRIST TERMINAL  //  LOADOUT, MOD-18 BENCH, PLOTLINES & DIPLOMACY", 1.6f, white);
        char cr[128];
        std::snprintf(cr, sizeof(cr), "CREDITS: %lld MC  |  HP: %.0f%%  |  RADS: %.0f  |  [I] CLOSE",
                      (long long)world.playerCredits, player.loadout.health, player.loadout.radiationDose);
        ui.text(px + pw - ui.textWidth(cr, 1.35f) - 18, py + 15, cr, 1.35f, amber);

        // 4 Main Tabs
        const char* tabs[4] = {"1. ARMOR / WEAPONS / MEDS", "2. MOD-18 SHIP MODDING BENCH", "3. 6 GALACTIC PLOTLINES", "4. FACTIONS, LAW & GLOBAL RULES"};
        float tw = pw / 4.0f;
        for (int t = 0; t < 4; ++t) {
            bool act = (player.loadout.mSlateTab == t);
            ui.fillRect(px + t * tw, py + 44, tw, 36, act ? Vec4{0.14f, 0.23f, 0.34f, 1.0f} : Vec4{0.065f, 0.088f, 0.12f, 1.0f});
            ui.strokeRect(px + t * tw, py + 44, tw, 36, 1.4f, act ? amber : border);
            ui.textCentered(px + (t + 0.5f) * tw, py + 55, tabs[t], 1.25f, act ? amber : muted);
            buttons.push_back({px + t * tw, py + 44, tw, 36, 1, t, 0});
        }

        float cy = py + 94.0f;
        float innerH = ph - 110.0f;

        if (player.loadout.mSlateTab == 0) {
            // ==================== TAB 0: 19 MODULAR ARMOR SUITES + 8 PERSONAL WEAPONS + MEDICAL ====================
            float leftW = pw * 0.54f - 24;
            ui.text(px + 18, cy, "MODULAR ARMOR SUITES (19 CANONICAL SETS — DOC 16)", 1.35f, cyan);
            // Page toggle
            ui.fillRect(px + leftW - 110, cy - 4, 120, 24, {0.10f, 0.16f, 0.24f, 0.95f});
            ui.strokeRect(px + leftW - 110, cy - 4, 120, 24, 1.1f, amber);
            ui.textCentered(px + leftW - 50, cy + 2, armorPage == 0 ? "NEXT PAGE >" : "< PREV PAGE", 1.1f, amber);
            buttons.push_back({px + leftW - 110, cy - 4, 120, 24, 13, 1 - armorPage, 0});

            const auto& armors = allArmorSets();
            int startA = armorPage * 10;
            int endA = std::min(19, startA + 10);
            float ay = cy + 28.0f;
            float aRowH = std::min(56.0f, (innerH - 36.0f) / 10.0f);
            for (int i = startA; i < endA; ++i) {
                const auto& a = armors[i];
                bool owned = player.loadout.ownedArmor[i];
                bool eq = (player.loadout.equippedArmorId == i);
                ui.fillRect(px + 18, ay, leftW, aRowH - 5, eq ? Vec4{0.10f, 0.26f, 0.18f, 0.96f} : Vec4{0.07f, 0.095f, 0.13f, 0.90f});
                ui.strokeRect(px + 18, ay, leftW, aRowH - 5, eq ? 1.6f : 1.0f, eq ? emerald : (owned ? cyan : border));

                char l1[140], l2[160];
                std::snprintf(l1, sizeof(l1), "[%s] %s (%s)", factionTag(a.faction), a.name, a.weightClass);
                std::snprintf(l2, sizeof(l2), "BALLISTIC %.0f%% | TEMP %.0f..+%.0fC | RAD %.0f mSv",
                              a.ballisticMitigation * 100.0f, a.thermalMinC, a.thermalMaxC, a.radShieldMSv);
                ui.text(px + 28, ay + 6, l1, 1.2f, eq ? emerald : white);
                ui.text(px + 28, ay + 24, l2, 1.05f, muted);

                const char* actLbl = eq ? "EQUIPPED" : (owned ? "EQUIP" : "BUY");
                char btnTxt[48];
                if (owned) std::snprintf(btnTxt, sizeof(btnTxt), "%s", actLbl);
                else std::snprintf(btnTxt, sizeof(btnTxt), "BUY %d", a.priceMC);
                ui.fillRect(px + leftW - 102, ay + 8, 108, aRowH - 22, eq ? Vec4{0.12f, 0.34f, 0.20f, 1.0f} : Vec4{0.14f, 0.20f, 0.28f, 1.0f});
                ui.strokeRect(px + leftW - 102, ay + 8, 108, aRowH - 22, 1.0f, eq ? emerald : amber);
                ui.textCentered(px + leftW - 48, ay + 15, btnTxt, 1.05f, eq ? emerald : amber);
                buttons.push_back({px + leftW - 102, ay + 8, 108, aRowH - 22, 2, i, 0});
                ay += aRowH;
            }

            // Right side: 8 Zero-G Personal Weapons + Medical / Trauma Triage
            float rx = px + leftW + 38, rw = pw - leftW - 56;
            ui.text(rx, cy, "ZERO-G PERSONAL WEAPONS (8 CANONICAL — DOC 16)", 1.35f, amber);
            const auto& wpns = allPersonalWeapons();
            float wy = cy + 28.0f;
            float wRowH = 44.0f;
            for (int i = 0; i < 8; ++i) {
                const auto& w = wpns[i];
                bool owned = player.loadout.ownedWeapons[i];
                bool eq = (player.loadout.equippedWeaponId == i);
                ui.fillRect(rx, wy, rw, wRowH - 4, eq ? Vec4{0.12f, 0.24f, 0.18f, 0.96f} : Vec4{0.07f, 0.095f, 0.13f, 0.90f});
                ui.strokeRect(rx, wy, rw, wRowH - 4, 1.1f, eq ? emerald : border);
                char wl[128];
                std::snprintf(wl, sizeof(wl), "%s (%s) | DMG %.0f | 0G-RECOIL %.2f", w.name, w.weaponClass, w.damage, w.zeroGRecoil);
                ui.text(rx + 10, wy + 12, wl, 1.1f, eq ? emerald : white);

                char wb[32];
                if (eq) std::snprintf(wb, sizeof(wb), "ACTIVE");
                else if (owned) std::snprintf(wb, sizeof(wb), "EQUIP");
                else std::snprintf(wb, sizeof(wb), "%d MC", w.priceMC);
                ui.fillRect(rx + rw - 92, wy + 6, 84, 28, {0.13f, 0.19f, 0.26f, 1.0f});
                ui.strokeRect(rx + rw - 92, wy + 6, 84, 28, 1.0f, eq ? emerald : amber);
                ui.textCentered(rx + rw - 50, wy + 13, wb, 1.05f, eq ? emerald : amber);
                buttons.push_back({rx + rw - 92, wy + 6, 84, 28, 3, i, 0});
                wy += wRowH;
            }

            // Medical & Trauma Triage Strip
            wy += 12.0f;
            ui.text(rx, wy, "TRAUMA TRIAGE & SURVIVAL CONSUMABLES", 1.3f, emerald);
            wy += 26.0f;
            float bw3 = (rw - 16.0f) / 3.0f;
            char m1[48], m2[48], m3[48];
            std::snprintf(m1, sizeof(m1), "MED-PEN (%d)", player.loadout.medPens);
            std::snprintf(m2, sizeof(m2), "ANTI-RAD (%d)", player.loadout.antiRadInjectors);
            std::snprintf(m3, sizeof(m3), "REDLINE STIM (%d)", world.playerCargo[6]);
            ui.fillRect(rx, wy, bw3, 42, {0.09f, 0.24f, 0.16f, 0.95f}); ui.strokeRect(rx, wy, bw3, 42, 1.3f, emerald);
            ui.textCentered(rx + bw3 * 0.5f, wy + 14, m1, 1.15f, white);
            buttons.push_back({rx, wy, bw3, 42, 4, 0, 0});

            ui.fillRect(rx + bw3 + 8, wy, bw3, 42, {0.09f, 0.20f, 0.28f, 0.95f}); ui.strokeRect(rx + bw3 + 8, wy, bw3, 42, 1.3f, cyan);
            ui.textCentered(rx + bw3 * 1.5f + 8, wy + 14, m2, 1.15f, white);
            buttons.push_back({rx + bw3 + 8, wy, bw3, 42, 5, 0, 0});

            ui.fillRect(rx + (bw3 + 8) * 2, wy, bw3, 42, {0.30f, 0.11f, 0.08f, 0.95f}); ui.strokeRect(rx + (bw3 + 8) * 2, wy, bw3, 42, 1.3f, amber);
            ui.textCentered(rx + bw3 * 2.5f + 16, wy + 14, m3, 1.15f, amber);
            buttons.push_back({rx + (bw3 + 8) * 2, wy, bw3, 42, 6, 0, 0});
        } else if (player.loadout.mSlateTab == 1) {
            // ==================== TAB 1: MOD-18 ZERO-RNG DETERMINISTIC SHIP MODDING BENCH (DOC 22 §4-5!) ====================
            // Rare Materials Inventory Header
            char matBar[256];
            std::snprintf(matBar, sizeof(matBar),
                          "SALVAGE STOCK:  TI:%d  |  MOD-01 SPOOLS:%d  |  MOD-02 FOIL:%d  |  MOD-03 KESTREL ALLOY:%d  |  MOD-04 LIQ-HE:%d  |  MOD-05 GYROS:%d",
                          world.playerCargo[3], world.playerCargo[14], world.playerCargo[15],
                          world.playerCargo[16], world.playerCargo[17], world.playerCargo[18]);
            ui.fillRect(px + 18, cy, pw - 36, 30, {0.08f, 0.13f, 0.19f, 0.95f});
            ui.strokeRect(px + 18, cy, pw - 36, 30, 1.1f, cyan);
            ui.text(px + 28, cy + 8, matBar, 1.2f, cyan);

            // Air-Gapped Kestrel Firmware Sanitization Rack (Doc 22 §4)
            int hotCores = world.playerCargo[static_cast<int>(CommodityId::KestrelCoreUnscrubbed)];
            float sanY = cy + 38.0f;
            ui.fillRect(px + 18, sanY, pw - 36, 44, hotCores > 0 ? Vec4{0.32f, 0.10f, 0.06f, 0.95f} : Vec4{0.07f, 0.10f, 0.13f, 0.92f});
            ui.strokeRect(px + 18, sanY, pw - 36, 44, 1.4f, hotCores > 0 ? crimson : border);
            char sanTxt[196];
            std::snprintf(sanTxt, sizeof(sanTxt), "AIR-GAPPED KESTREL FIRMWARE SANITIZATION RACK  |  HOT CORES (ILL-05): %d  |  SANITIZED TOTAL: %d",
                          hotCores, world.empire.coresSanitized);
            ui.text(px + 28, sanY + 14, sanTxt, 1.25f, hotCores > 0 ? amber : muted);
            ui.fillRect(px + pw - 265, sanY + 7, 235, 30, hotCores > 0 ? Vec4{0.12f, 0.34f, 0.22f, 1.0f} : Vec4{0.08f, 0.10f, 0.13f, 0.8f});
            ui.strokeRect(px + pw - 265, sanY + 7, 235, 30, 1.2f, hotCores > 0 ? emerald : border);
            ui.textCentered(px + pw - 147, sanY + 15, "SANITIZE CORE -> MOD-03 +38K", 1.1f, hotCores > 0 ? emerald : muted);
            if (hotCores > 0) buttons.push_back({px + pw - 265, sanY + 7, 235, 30, 8, 0, 0});

            // All 12 Deterministic Refits in a crisp 2-column grid!
            const auto& refits = allShipRefits();
            float colW = (pw - 52.0f) * 0.5f;
            float gy = sanY + 56.0f;
            float cardH = std::min(88.0f, (innerH - 110.0f) / 6.0f);
            for (int i = 0; i < 12; ++i) {
                const auto& r = refits[i];
                int col = i % 2;
                int row = i / 2;
                float cx = px + 18.0f + col * (colW + 16.0f);
                float ry = gy + row * cardH;
                bool inst = world.empire.installedRefits[i];
                bool canCraft = (world.playerCredits >= r.craftCostMC && world.playerCargo[r.reqModCommodity] >= r.reqModQty);

                ui.fillRect(cx, ry, colW, cardH - 8, inst ? Vec4{0.09f, 0.25f, 0.17f, 0.96f} : Vec4{0.07f, 0.095f, 0.135f, 0.92f});
                ui.strokeRect(cx, ry, colW, cardH - 8, inst ? 1.6f : 1.0f, inst ? emerald : border);

                char h1[128], h2[160], h3[128];
                std::snprintf(h1, sizeof(h1), "[%s | %s] %s", r.tier, r.slot, r.name);
                std::snprintf(h2, sizeof(h2), "GAIN: %s   //   TRADEOFF: %s", r.gainDesc, r.tradeoffDesc);
                std::snprintf(h3, sizeof(h3), "REQ: %dx %s  +  %d MC", r.reqModQty, commodityName(r.reqModCommodity), r.craftCostMC);
                ui.text(cx + 12, ry + 8, h1, 1.25f, inst ? emerald : white);
                ui.text(cx + 12, ry + 28, h2, 1.05f, amber);
                ui.text(cx + 12, ry + 48, h3, 1.05f, canCraft ? cyan : muted);

                ui.fillRect(cx + colW - 116, ry + 14, 104, 34, inst ? Vec4{0.12f, 0.36f, 0.22f, 1.0f} : (canCraft ? Vec4{0.12f, 0.24f, 0.34f, 1.0f} : Vec4{0.08f, 0.10f, 0.13f, 0.85f}));
                ui.strokeRect(cx + colW - 116, ry + 14, 104, 34, 1.2f, inst ? emerald : (canCraft ? cyan : border));
                ui.textCentered(cx + colW - 64, ry + 25, inst ? "INSTALLED" : "INSTALL", 1.15f, inst ? emerald : (canCraft ? white : muted));
                buttons.push_back({cx + colW - 116, ry + 14, 104, 34, 7, i, 0});
            }
        } else if (player.loadout.mSlateTab == 2) {
            // ==================== TAB 2: ALL 6 OPTIONAL GALACTIC & FACTION PLOTLINES (DOC 12 §4!) ====================
            float ay = cy + 4.0f;
            float aH = std::min(112.0f, (innerH - 12.0f) / 6.0f);
            for (int i = 0; i < 6; ++i) {
                const auto& a = world.campaign.arcs[i];
                bool done = (a.stage > a.maxStages);
                const auto& tgtSys = getStarSystem(a.targetSystemId);
                bool inTargetSys = (world.galaxy.activeSystemId == a.targetSystemId);

                ui.fillRect(px + 18, ay, pw - 36, aH - 8, done ? Vec4{0.08f, 0.22f, 0.14f, 0.94f} : Vec4{0.07f, 0.095f, 0.135f, 0.94f});
                ui.strokeRect(px + 18, ay, pw - 36, aH - 8, 1.4f, done ? emerald : (inTargetSys ? amber : border));

                char t1[160], t2[192];
                std::snprintf(t1, sizeof(t1), "%s  //  %s  [STAGE %d/%d]  —  REWARD: %d MC",
                              a.title.c_str(), a.factionLead.c_str(), std::min(a.stage, a.maxStages), a.maxStages, a.rewardMC);
                std::snprintf(t2, sizeof(t2), "TARGET: %s %s  |  OBJECTIVE: %s",
                              tgtSys.code, tgtSys.name, a.currentObjective.c_str());
                ui.text(px + 30, ay + 10, t1, 1.3f, done ? emerald : amber);
                ui.text(px + 30, ay + 34, t2, 1.15f, white);
                ui.text(px + 30, ay + 56, "UNLOCK: " + a.unlockReward, 1.1f, cyan);

                if (!done) {
                    ui.fillRect(px + pw - 236, ay + 18, 204, 44, inTargetSys ? Vec4{0.12f, 0.34f, 0.22f, 0.98f} : Vec4{0.10f, 0.18f, 0.26f, 0.94f});
                    ui.strokeRect(px + pw - 236, ay + 18, 204, 44, 1.4f, inTargetSys ? emerald : cyan);
                    ui.textCentered(px + pw - 134, ay + 33, inTargetSys ? "EXECUTE STAGE OBJECTIVE" : "JUMP TO TARGET FIRST", 1.15f, inTargetSys ? white : muted);
                    if (inTargetSys) buttons.push_back({px + pw - 236, ay + 18, 204, 44, 9, i, 0});
                }
                ay += aH;
            }
        } else {
            // ==================== TAB 3: FACTION DIPLOMACY (-30..+30), CRIMESTAT & GLOBAL ORDERS (DOCS 19 & 20!) ====================
            float leftW = pw * 0.56f - 24;
            ui.text(px + 18, cy, "FACTION RELATIONS (-30 TO +30) & LICENSES (DOC 20)", 1.35f, cyan);
            float fy = cy + 28.0f;
            for (int f = 0; f < 6; ++f) {
                const auto& st = world.law.factions[f];
                Faction fac = static_cast<Faction>(f);
                ui.fillRect(px + 18, fy, leftW, 74, {0.07f, 0.095f, 0.135f, 0.94f});
                ui.strokeRect(px + 18, fy, leftW, 74, 1.2f, border);

                char fl[128];
                std::snprintf(fl, sizeof(fl), "[%s] %s  //  REP: %+.0f (%s)",
                              factionTag(fac), factionFullName(fac), st.rep, repTierName(st.rep));
                Vec4 rCol = (st.rep >= 10.0f) ? emerald : ((st.rep <= -10.0f) ? crimson : white);
                ui.text(px + 30, fy + 10, fl, 1.25f, rCol);

                // Visual -30..+30 bar
                float barX = px + 30, barY = fy + 38, barW = leftW - 210;
                ui.fillRect(barX, barY, barW, 14, {0.04f, 0.06f, 0.08f, 1.0f});
                float norm = (st.rep + 30.0f) / 60.0f;
                ui.fillRect(barX, barY, barW * clamp(norm, 0.0f, 1.0f), 14, rCol);
                ui.line({barX + barW * 0.5f, barY - 3}, {barX + barW * 0.5f, barY + 17}, 1.5f, white);

                // License / Police License purchase button
                if (fac != Faction::Kestrel) {
                    const char* licTxt = st.policeLicense ? "POLICE LIC OK" : "BUY POLICE LIC (15K)";
                    ui.fillRect(px + leftW - 154, fy + 18, 160, 36, st.policeLicense ? Vec4{0.10f, 0.28f, 0.18f, 1.0f} : Vec4{0.12f, 0.20f, 0.30f, 1.0f});
                    ui.strokeRect(px + leftW - 154, fy + 18, 160, 36, 1.1f, st.policeLicense ? emerald : amber);
                    ui.textCentered(px + leftW - 74, fy + 29, licTxt, 1.05f, st.policeLicense ? emerald : amber);
                    if (!st.policeLicense) buttons.push_back({px + leftW - 154, fy + 18, 160, 36, 10, f, 0});
                }
                fy += 82.0f;
            }

            // Right Side: CrimeStat, Bounty Clearance & X4 Global Fleet Rules!
            float rx = px + leftW + 38, rw = pw - leftW - 56;
            ui.text(rx, cy, "CRIMESTAT, BOUNTY & TRANSPONDER LAW (DOC 19)", 1.35f, amber);
            ui.fillRect(rx, cy + 28, rw, 168, {0.08f, 0.09f, 0.13f, 0.94f});
            ui.strokeRect(rx, cy + 28, rw, 168, 1.4f, world.law.crimeStatTier > 0 ? crimson : emerald);

            char csBuf[128];
            std::snprintf(csBuf, sizeof(csBuf), "CRIMESTAT TIER: CS-%d   |   ACTIVE BOUNTY: %d MC",
                          world.law.crimeStatTier, world.law.bountyMC);
            ui.text(rx + 14, cy + 44, csBuf, 1.3f, world.law.crimeStatTier > 0 ? crimson : emerald);

            const auto& sysRt = world.galaxy.systems[world.galaxy.activeSystemId - 1];
            ui.text(rx + 14, cy + 70, std::string("SECTOR COMMS RELAY: ") + (sysRt.commsRelayIntact ? "ONLINE (CRIMES LOGGED)" : "OFFLINE / ANARCHY (ZERO REPORTING)"), 1.15f, sysRt.commsRelayIntact ? amber : cyan);
            ui.text(rx + 14, cy + 94, std::string("VHI CORPORATE DEBT: ") + std::to_string(world.campaign.corporateDebtMC) + " MC", 1.15f, world.campaign.corporateDebtMC > 0 ? amber : emerald);

            ui.fillRect(rx + 14, cy + 128, rw - 28, 44, {0.14f, 0.24f, 0.34f, 0.96f});
            ui.strokeRect(rx + 14, cy + 128, rw - 28, 44, 1.3f, amber);
            ui.textCentered(rx + rw * 0.5f, cy + 143,
                            world.law.crimeStatTier > 0 ? "SCRUB TRANSPONDER / PAY BOUNTY" : "RECORD CLEAN (ZERO BOUNTY)",
                            1.2f, amber);
            if (world.law.crimeStatTier > 0) buttons.push_back({rx + 14, cy + 128, rw - 28, 44, 11, 0, 0});

            // X4 Global Fleet Orders & Blacklists
            float gy = cy + 220.0f;
            ui.text(rx, gy, "X4 GLOBAL FLEET ORDERS & BLACKLISTS (DOC 20)", 1.35f, cyan);
            gy += 30.0f;
            auto drawRule = [&](int ruleId, const char* title, bool on) {
                ui.fillRect(rx, gy, rw, 44, on ? Vec4{0.10f, 0.25f, 0.18f, 0.95f} : Vec4{0.07f, 0.095f, 0.13f, 0.90f});
                ui.strokeRect(rx, gy, rw, 44, 1.2f, on ? emerald : border);
                ui.text(rx + 14, gy + 14, std::string(on ? "[ON ]  " : "[OFF]  ") + title, 1.2f, on ? emerald : muted);
                buttons.push_back({rx, gy, rw, 44, 12, ruleId, 0});
                gy += 52.0f;
            };
            drawRule(0, "INTERNAL EMPIRE TRADE ONLY (BLOCK NPC BUYERS)", world.law.globalInternalTradeOnly);
            drawRule(1, "BLACKLIST KESTREL DEADZONE FOR TRADERS/MINERS", world.law.globalAvoidKestrel);
            drawRule(2, "AVOID HOSTILE FACTION SECTORS AUTOMATICALLY", world.law.globalAvoidHostiles);
        }

        ui.flush();
    }

    bool handleClick(float mx, float my, World& world, PlayerState& player) {
        if (!player.loadout.mSlateOpen) return false;
        for (const auto& b : buttons) {
            if (mx >= b.x && mx <= b.x + b.w && my >= b.y && my <= b.y + b.h) {
                if (b.action == 1) {
                    player.loadout.mSlateTab = b.argA;
                    return true;
                } else if (b.action == 13) {
                    armorPage = b.argA;
                    return true;
                } else if (b.action == 2) {
                    int idx = b.argA;
                    const auto& a = allArmorSets()[idx];
                    if (player.loadout.ownedArmor[idx]) {
                        player.loadout.equippedArmorId = idx;
                        world.pushComms("M-SLATE", std::string("Equipped modular armor: ") + a.name, {0.34f, 0.92f, 0.56f});
                    } else if (world.playerCredits >= a.priceMC) {
                        world.playerCredits -= a.priceMC;
                        player.loadout.ownedArmor[idx] = true;
                        player.loadout.equippedArmorId = idx;
                        world.pushComms("M-SLATE", std::string("Purchased & equipped ") + a.name + " (-" + std::to_string(a.priceMC) + " MC).", {0.34f, 0.92f, 0.56f});
                    }
                    return true;
                } else if (b.action == 3) {
                    int idx = b.argA;
                    const auto& w = allPersonalWeapons()[idx];
                    if (player.loadout.ownedWeapons[idx]) {
                        player.loadout.equippedWeaponId = idx;
                        world.pushComms("M-SLATE", std::string("Equipped EVA weapon: ") + w.name, {0.34f, 0.92f, 0.56f});
                    } else if (world.playerCredits >= w.priceMC) {
                        world.playerCredits -= w.priceMC;
                        player.loadout.ownedWeapons[idx] = true;
                        player.loadout.equippedWeaponId = idx;
                        world.pushComms("M-SLATE", std::string("Purchased & equipped ") + w.name + ".", {0.34f, 0.92f, 0.56f});
                    }
                    return true;
                } else if (b.action == 4) {
                    if (player.loadout.useMedPen()) world.pushComms("MED-PEN", "Administered Trauma Med-Pen (+48% HP).", {0.34f, 0.94f, 0.58f});
                    return true;
                } else if (b.action == 5) {
                    if (player.loadout.useAntiRad()) world.pushComms("CHELATION", "Administered Anti-Rad Injector (-65 mSv dose).", {0.34f, 0.88f, 0.98f});
                    return true;
                } else if (b.action == 6) {
                    if (world.playerCargo[6] > 0) {
                        world.playerCargo[6]--;
                        player.loadout.redlineStimTimer = 45.0f;
                        world.pushComms("REDLINE STIM", "ILL-01 Redline High-G Stim active (+35% EVA/walk speed for 45s)!", {0.98f, 0.65f, 0.22f});
                    }
                    return true;
                } else if (b.action == 7) {
                    int idx = b.argA;
                    const auto& r = allShipRefits()[idx];
                    if (!world.empire.installedRefits[idx] && world.playerCredits >= r.craftCostMC &&
                        world.playerCargo[r.reqModCommodity] >= r.reqModQty) {
                        world.playerCredits -= r.craftCostMC;
                        world.playerCargo[r.reqModCommodity] -= r.reqModQty;
                        world.empire.installedRefits[idx] = true;
                        world.pushComms("MOD-18 BENCH", std::string("Installed deterministic refit: ") + r.name + " (" + r.gainDesc + ")!", {0.32f, 0.95f, 0.58f});
                    }
                    return true;
                } else if (b.action == 8) {
                    int& hot = world.playerCargo[static_cast<int>(CommodityId::KestrelCoreUnscrubbed)];
                    if (hot > 0) {
                        hot--;
                        world.playerCargo[static_cast<int>(CommodityId::ModKestrelAlloy)] += 2;
                        world.playerCredits += 38000;
                        world.empire.coresSanitized++;
                        world.pushComms("MOD-18 AIR-GAP", "Kestrel Core scrubbed! +2x MOD-03 Kestrel Alloy & +38,000 MC clean telemetry!", {0.32f, 0.95f, 0.58f});
                    }
                    return true;
                } else if (b.action == 9) {
                    int arcIdx = b.argA;
                    std::string note;
                    auto& a = world.campaign.arcs[arcIdx];
                    if (a.stage == a.maxStages) {
                        world.playerCredits += a.rewardMC;
                        if (arcIdx == 0) { world.galaxy.relinkRing1Repaired = true; world.galaxy.relinkRing2Repaired = true; }
                        if (arcIdx == 1) { world.empire.unlockedBlueprints[(size_t)ShipArchetype::Mastiff] = true; player.loadout.ownedArmor[9] = true; }
                        if (arcIdx == 2) { world.empire.unlockedBlueprints[(size_t)ShipArchetype::Mantis] = true; world.empire.unlockedBlueprints[(size_t)ShipArchetype::Synapse] = true; world.law.adjustRep(Faction::TOD, 15.0f); }
                        if (arcIdx == 3) { world.playerCargo[14] += 3; world.empire.unlockedBlueprints[(size_t)ShipArchetype::Horizon] = true; }
                        if (arcIdx == 4) { world.empire.unlockedBlueprints[(size_t)ShipArchetype::HulkMother] = true; world.law.clearRecord(); }
                        if (arcIdx == 5) { world.empire.unlockedBlueprints[(size_t)ShipArchetype::HeliosDart] = true; player.loadout.ownedArmor[10] = true; }
                    }
                    world.campaign.advanceArc(arcIdx, note);
                    world.pushComms("PLOTLINE", note, {0.98f, 0.78f, 0.24f});
                    return true;
                } else if (b.action == 10) {
                    int f = b.argA;
                    if (world.playerCredits >= 15000) {
                        world.playerCredits -= 15000;
                        world.law.factions[f].policeLicense = true;
                        world.law.factions[f].tier1License = true;
                        world.pushComms("FACTION REP", std::string(factionTag(static_cast<Faction>(f))) + " Sector Police & Trade License issued!", {0.34f, 0.94f, 0.58f});
                    }
                    return true;
                } else if (b.action == 11) {
                    int cost = std::max(5000, world.law.bountyMC);
                    if (world.playerCredits >= cost) {
                        world.playerCredits -= cost;
                        world.law.clearRecord();
                        world.pushComms("TRANSPONDER", "Bounty settled & transponder scrubbed. CrimeStat cleared to CS-0.", {0.34f, 0.94f, 0.58f});
                    }
                    return true;
                } else if (b.action == 12) {
                    if (b.argA == 0) world.law.globalInternalTradeOnly = !world.law.globalInternalTradeOnly;
                    if (b.argA == 1) world.law.globalAvoidKestrel = !world.law.globalAvoidKestrel;
                    if (b.argA == 2) world.law.globalAvoidHostiles = !world.law.globalAvoidHostiles;
                    return true;
                }
            }
        }
        return false;
    }
};

} // namespace meridian
