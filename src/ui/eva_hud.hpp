#pragma once

#include "../core/math_types.hpp"
#include "../graphics/font_2d.hpp"
#include "../sim/player.hpp"
#include "../sim/world.hpp"
#include <cmath>
#include <cstdio>
#include <string>

namespace meridian {

// Renders screen-space diegetic overlays:
// - Cockpit Collimated Combiner HUD & 3D Target/Station Brackets
// - Walkable Interior Smart Context Cone & Breaker Status
// - Zero-G EVA Curved Helmet Visor HUD (matching UI_Concept_01_Helmet_Visor_HUD_EVA.jpg!)
class HudRenderer {
public:
    static bool projectToScreen(const Vec3d& targetWorld, const Vec3d& camWorld, const Quat& camRot,
                                float fovDeg, float screenW, float screenH, Vec2& outPos, float& outDist) {
        Vec3 rel = (targetWorld - camWorld).toFloat();
        outDist = rel.length();
        Vec3 local = camRot.conjugate().rotate(rel);
        if (local.z >= -0.2f) return false; // Behind camera
        float aspect = screenW / std::max(1.0f, screenH);
        float f = 1.0f / std::tan(fovDeg * 0.5f * DEG2RADf);
        float ndcX = (local.x * (f / aspect)) / (-local.z);
        float ndcY = (local.y * f) / (-local.z);
        outPos.x = (ndcX * 0.5f + 0.5f) * screenW;
        outPos.y = (0.5f - ndcY * 0.5f) * screenH;
        return (ndcX >= -1.05f && ndcX <= 1.05f && ndcY >= -1.05f && ndcY <= 1.05f);
    }

    void render(Canvas2D& ui, const World& world, const PlayerState& player,
                int screenW, int screenH, float timeSec) {
        if (player.mainMenuOpen || player.mapOpen || player.loadout.mSlateOpen) return;

        float W = static_cast<float>(screenW);
        float H = static_cast<float>(screenH);
        ui.begin(W, H);

        Vec3d camWorld;
        Quat camRot;
        player.getCameraPose(camWorld, camRot);
        float fovDeg = (player.mode == PlayerMode::CockpitFlight) ? 62.0f
                       : ((player.mode == PlayerMode::WalkInterior) ? 72.0f
                       : ((player.mode == PlayerMode::ZeroGEVA) ? 68.0f : 56.0f));

        const Vec4 amber{0.98f, 0.70f, 0.22f, 0.92f};
        const Vec4 amberDim{0.85f, 0.58f, 0.18f, 0.55f};
        const Vec4 amberBright{1.0f, 0.86f, 0.45f, 0.98f};
        const Vec4 cyan{0.34f, 0.86f, 0.96f, 0.92f};
        const Vec4 green{0.32f, 0.92f, 0.56f, 0.92f};
        const Vec4 crimson{0.98f, 0.28f, 0.18f, 0.95f};
        const Vec4 smokeBg{0.03f, 0.04f, 0.05f, 0.72f};

        // ==================== ZERO-G EVA HELMET VISOR HUD (UI_Concept_01!) ====================
        if (player.mode == PlayerMode::ZeroGEVA) {
            drawEvaHelmetVisorFrame(ui, W, H, player, world, camWorld, camRot, fovDeg, timeSec);
        } else if (player.mode == PlayerMode::CockpitFlight || player.mode == PlayerMode::ExternalOrbit) {
            drawWorldBrackets(ui, world, player, camWorld, camRot, fovDeg, W, H);

            Vec2 ctr{W * 0.5f, H * 0.5f};
            if (player.mode == PlayerMode::CockpitFlight) {
                ctr.y = H * 0.43f;
            }
            ui.line({ctr.x - 18, ctr.y}, {ctr.x - 6, ctr.y}, 1.8f, amber);
            ui.line({ctr.x + 6, ctr.y}, {ctr.x + 18, ctr.y}, 1.8f, amber);
            ui.line({ctr.x, ctr.y - 14}, {ctr.x, ctr.y - 5}, 1.8f, amber);
            ui.strokeCircle(ctr, 3.5f, 12, 1.5f, amberBright);

            double speed = player.shipVel.length();
            if (speed > 1.5) {
                Vec2 proScreen;
                float dummyD = 0.0f;
                if (projectToScreen(camWorld + player.shipVel.normalized() * 500.0, camWorld, camRot, fovDeg, W, H, proScreen, dummyD)) {
                    ui.strokeCircle(proScreen, 8.0f, 16, 1.6f, cyan);
                    ui.line({proScreen.x - 13, proScreen.y}, {proScreen.x - 8, proScreen.y}, 1.5f, cyan);
                    ui.line({proScreen.x + 8, proScreen.y}, {proScreen.x + 13, proScreen.y}, 1.5f, cyan);
                    ui.line({proScreen.x, proScreen.y - 13}, {proScreen.x, proScreen.y - 8}, 1.5f, cyan);
                }
            }

            // Compact Top-Left Flight Telemetry Pill (System, Ship, Credits, EW & CrimeStat!)
            const auto& sp = getShipSpec(player.shipType);
            const auto& sdef = getStarSystem(world.galaxy.activeSystemId);
            const auto& z = world.zones[clamp(world.playerActiveZone - 1, 0, (int)world.zones.size() - 1)];
            ui.fillRect(18, 16, 425, 92, smokeBg);
            ui.strokeRect(18, 16, 425, 92, 1.4f, amberDim);
            char buf[160];
            std::snprintf(buf, sizeof(buf), "%s %s // %s %s (%s)", sp.code, sp.name, sdef.code, sdef.name, z.code.c_str());
            ui.text(28, 24, buf, 1.45f, amberBright);
            std::snprintf(buf, sizeof(buf), "VEL: %.0f M/S | IFCS: %s | SETA: %.0fX | %s",
                          speed, player.ifcsCoupled ? "COUPLED" : "NEWTONIAN", world.setaMultiplier, sdef.spectral);
            ui.text(28, 45, buf, 1.3f, player.ifcsCoupled ? cyan : amber);
            std::snprintf(buf, sizeof(buf), "CREDITS: %lld MC | CARGO: %d/%d SCU | CS-%d",
                          (long long)world.playerCredits, world.totalPlayerCargoSCU(), sp.cargoSCU, world.law.crimeStatTier);
            ui.text(28, 65, buf, 1.3f, world.law.crimeStatTier > 0 ? crimson : green);

            // Live EW / Contamination Status Line
            std::string ewLine = "EW: PASSIVE  |  [P] PING  [J] SEVER  [G] EDDY  [X] DECOY  [I] M-SLATE";
            Vec4 ewCol = amberDim;
            if (player.ew.hasUnscrubbedKestrelCore) { ewLine = "ALERT: KESTREL CORE CONTAMINATION! SANITIZE AT MOD-18 [I]"; ewCol = crimson; }
            else if (player.ew.synapseSeverActive > 0.0f) { ewLine = "EW: KESTREL SYNAPSE MESH SEVERED!"; ewCol = green; }
            else if (player.ew.decoyActiveTimer > 0.0f) { ewLine = "COUNTERMEASURES: CHAFF/FLARE DECOY ACTIVE!"; ewCol = amberBright; }
            else if (player.ew.activePingRunning) { ewLine = "EW: ACTIVE RADAR PING BROADCASTING (+48 EM)"; ewCol = cyan; }
            ui.text(28, 84, ewLine, 1.05f, ewCol);

            // Top-Right Active Contract Card
            for (const auto& m : world.missions) {
                if (m.active && !m.completed) {
                    ui.fillRect(W - 388, 16, 370, 56, smokeBg);
                    ui.strokeRect(W - 388, 16, 370, 56, 1.4f, amberDim);
                    ui.text(W - 376, 25, "CONTRACT // " + m.title, 1.45f, amberBright);
                    std::snprintf(buf, sizeof(buf), "PAYOUT: %d MC  |  ZONE Z-0%d  |  %d%%",
                                  m.rewardMC, m.targetZone, static_cast<int>(m.progress * 100));
                    ui.text(W - 376, 46, buf, 1.35f, green);
                    break;
                }
            }

            // Docking Clearance Prompt when near a station!
            const Station* nearSt = world.findNearestStation(player.shipPos, 720.0);
            if (nearSt && !player.slipActive) {
                std::string dockMsg = player.dockedAtStation
                    ? ("DOCKED AT " + nearSt->name + "  |  [M] TRADE & FLEET COMMAND  |  [B] UNDOCK")
                    : ("NEAR " + nearSt->name + "  |  [B] REQUEST UDC-4 DOCKING  |  [M] SECTOR MAP");
                float pw = ui.textWidth(dockMsg, 1.55f) + 34.0f;
                ui.fillRect(W * 0.5f - pw * 0.5f, 18, pw, 30, smokeBg);
                ui.strokeRect(W * 0.5f - pw * 0.5f, 18, pw, 30, 1.4f, player.dockedAtStation ? green : amber);
                ui.textCentered(W * 0.5f, 27, dockMsg, 1.55f, player.dockedAtStation ? green : amberBright);
            }

            // Slip-Drive Spool Banner
            if (player.slipActive) {
                const auto& tz = world.zones[clamp(player.slipTargetZoneId - 1, 0, (int)world.zones.size() - 1)];
                ui.fillRect(W * 0.5f - 220, 70, 440, 52, {0.02f, 0.06f, 0.12f, 0.84f});
                ui.strokeRect(W * 0.5f - 220, 70, 440, 52, 1.6f, cyan);
                ui.textCentered(W * 0.5f, 80, "SLIP-DRIVE TRANSIT >> " + tz.name, 1.65f, cyan);
                ui.progressBar(W * 0.5f - 190, 102, 380, 10, player.slipProgress, cyan, {0.04f, 0.08f, 0.14f, 1.0f}, cyan);
            }

            // Subtle Single-Line Controls Strip (hidden in clean screenshot if desired via help toggle, ultra-compact)
            if (player.mode == PlayerMode::ExternalOrbit) {
                std::string bar = "[WASD/SPC/CTRL] 6-DOF THRUST  [C] COUPLED  [V] COCKPIT  [Y] WALK INTERIOR  [M] HEX MAP  [R] SILENT RUN  [F1] HELP";
                ui.fillRect(W * 0.5f - 480, H - 30, 960, 22, {0.02f, 0.03f, 0.04f, 0.65f});
                ui.textCentered(W * 0.5f, H - 24, bar, 1.25f, amberDim);
            }
        } else if (player.mode == PlayerMode::WalkInterior) {
            // Walkable 1:1 Interior Mode — Minimalist Cinema + Smart Context Cone (Doc 07 §1)
            Vec2 ctr{W * 0.5f, H * 0.5f};
            ui.fillCircle(ctr, 2.5f, 10, {1.0f, 0.88f, 0.62f, 0.75f});

            // Compartment Header Badge (top-left)
            std::string room = (player.localPos.z < 2.1f) ? "FLIGHT DECK // 1.01 BAR"
                               : ((player.localPos.z > 6.0f) ? "AFT UDC-4 AIRLOCK // PRESSURIZED" : "P-GRID ENGINEERING CORRIDOR // 1.01 BAR");
            ui.fillRect(18, 16, 380, 48, smokeBg);
            ui.strokeRect(18, 16, 380, 48, 1.3f, amberDim);
            ui.text(28, 25, room, 1.5f, amberBright);
            char gbuf[96];
            std::snprintf(gbuf, sizeof(gbuf), "GRAV-PLATING: %s  |  COOLANT: %.0f K  |  [Y] PILOT SEAT",
                          player.pgrid.gravPlatingActive ? "1.00 G" : "0.00 G", player.pgrid.coolantTempK);
            ui.text(28, 45, gbuf, 1.3f, player.pgrid.gravPlatingActive ? green : crimson);

            // Smart Context Prompt right below center reticle
            if (!player.contextPrompt.empty()) {
                float pw = ui.textWidth(player.contextPrompt, 1.6f) + 32.0f;
                ui.fillRect(ctr.x - pw * 0.5f, ctr.y + 34, pw, 32, {0.04f, 0.05f, 0.06f, 0.86f});
                ui.strokeRect(ctr.x - pw * 0.5f, ctr.y + 34, pw, 32, 1.5f, amberBright);
                ui.textCentered(ctr.x, ctr.y + 44, player.contextPrompt, 1.6f, amberBright);
            }

            // Show live P-Grid Breaker Panel Status Card when standing near the breaker cabinet!
            if (player.localPos.z > 2.8f && player.localPos.z < 6.0f) {
                ui.fillRect(W - 352, 18, 334, 212, smokeBg);
                ui.strokeRect(W - 352, 18, 334, 212, 1.5f, amber);
                ui.text(W - 340, 28, "P-GRID CIRCUIT BREAKER PANEL", 1.5f, amberBright);
                for (int k = 0; k < 6; ++k) {
                    const auto& br = player.pgrid.breakers[k];
                    char line[96];
                    std::snprintf(line, sizeof(line), "[%d] %-16s %4.1f MW  %s",
                                  k + 1, br.name.c_str(), br.loadMW, br.closed ? "ON" : "OPEN");
                    ui.text(W - 340, 56 + k * 25, line, 1.35f, br.closed ? green : crimson);
                }
            }
        } else if (player.mode == PlayerMode::SurfaceRover) {
            // Multi-Biome Planetary Surface & ARV-6 Pathfinder Rover Telemetry HUD
            const BiomeEnv bEnv = getBiomeEnv(player.surface.activeBiome);
            ui.fillRect(18, 16, 470, 96, smokeBg);
            ui.strokeRect(18, 16, 470, 96, 1.4f, amberDim);
            ui.text(28, 24, "ARV-6 PATHFINDER // " + player.surface.planetLabel, 1.38f, amberBright);
            char rbuf[160];
            std::snprintf(rbuf, sizeof(rbuf), "SPD: %4.1f KM/H | GRAV: %.2f G | TEMP: %+.0f C | RAD: %.0f mSv",
                          std::fabs(player.surface.roverSpeed) * 3.6f, bEnv.gravityG, bEnv.surfaceTempC, bEnv.radiationMSv);
            ui.text(28, 46, rbuf, 1.25f, cyan);
            std::snprintf(rbuf, sizeof(rbuf), "MASS-DRIVER: %s  |  CREDITS: %lld MC",
                          player.surface.podLaunching ? "LAUNCHING 16-SCU POD!" : "CHARGING COILS", (long long)world.playerCredits);
            ui.text(28, 66, rbuf, 1.25f, player.surface.podLaunching ? amberBright : green);
            if (!player.surface.hazardWarning.empty()) {
                ui.text(28, 86, player.surface.hazardWarning + " | SUIT: " + player.loadout.currentArmor().name, 1.05f, crimson);
            } else {
                ui.text(28, 86, std::string("SUIT: ") + player.loadout.currentArmor().name + " [NOMINAL] | [I] M-SLATE", 1.05f, green);
            }

            if (!player.contextPrompt.empty()) {
                float pw = ui.textWidth(player.contextPrompt, 1.45f) + 32.0f;
                ui.fillRect(W * 0.5f - pw * 0.5f, H - 54, pw, 30, smokeBg);
                ui.strokeRect(W * 0.5f - pw * 0.5f, H - 54, pw, 30, 1.4f, amber);
                ui.textCentered(W * 0.5f, H - 45, player.contextPrompt, 1.45f, amberBright);
            }
        } else if (player.mode == PlayerMode::StationConcourse) {
            Vec2 ctr{W * 0.5f, H * 0.5f};
            ui.fillCircle(ctr, 2.4f, 10, {1.0f, 0.88f, 0.62f, 0.75f});

            const auto& sdef = getStarSystem(world.galaxy.activeSystemId);
            ui.fillRect(18, 16, 445, 62, smokeBg);
            ui.strokeRect(18, 16, 445, 62, 1.4f, amberDim);
            ui.text(28, 25, std::string(sdef.primaryHub) + " // CONCOURSE SPINE (1.01 BAR)", 1.38f, amberBright);
            char cbuf[160];
            std::snprintf(cbuf, sizeof(cbuf), "HIRED CREW: %d / 4  |  CREDITS: %lld MC  |  [U] BOARD SHIP",
                          player.concourse.hiredCount(), (long long)world.playerCredits);
            ui.text(28, 48, cbuf, 1.28f, green);

            ui.fillRect(W - 392, 16, 374, 152, smokeBg);
            ui.strokeRect(W - 392, 16, 374, 152, 1.4f, amber);
            ui.text(W - 380, 25, "THE BURNOUT // CREW HIRING ROSTER", 1.45f, amberBright);
            for (size_t i = 0; i < player.concourse.crew.size(); ++i) {
                const auto& c = player.concourse.crew[i];
                char line[112];
                std::snprintf(line, sizeof(line), "%s (%d-STAR) %-15s %s",
                              c.name.c_str(), c.stars, c.role.c_str(),
                              c.hired ? "HIRED" : (std::to_string(c.hireCostMC) + " MC").c_str());
                ui.text(W - 380, 52 + static_cast<float>(i) * 26.0f, line, 1.25f,
                        c.hired ? green : (c.id == player.concourse.focusedCrewId ? amberBright : cyan));
            }

            if (!player.contextPrompt.empty()) {
                float pw = ui.textWidth(player.contextPrompt, 1.5f) + 32.0f;
                ui.fillRect(W * 0.5f - pw * 0.5f, H - 54, pw, 32, {0.04f, 0.05f, 0.06f, 0.86f});
                ui.strokeRect(W * 0.5f - pw * 0.5f, H - 54, pw, 32, 1.4f, amberBright);
                ui.textCentered(W * 0.5f, H - 44, player.contextPrompt, 1.5f, amberBright);
            }
        }

        // Complete Command Reference Overlay [F1]
        if (player.helpOpen) {
            float bx = W * 0.5f - 340, by = H * 0.5f - 255;
            ui.fillRect(bx, by, 680, 510, {0.03f, 0.04f, 0.06f, 0.95f});
            ui.strokeRect(bx, by, 680, 510, 2.0f, amber);
            ui.textCentered(W * 0.5f, by + 16, "PROJECT MERIDIAN COMPLETE // COMMAND REFERENCE [F1]", 1.85f, amberBright);
            const char* lines[] = {
                "WASD + SPACE/CTRL : 6-DOF THRUST / WALK / ROVER / ZERO-G EVA",
                "Q / E + MOUSE     : ROLL / STEER / FREELOOK / ORBIT / AIM",
                "LMB / RMB         : WEAPONS (OR EVA WEAPON/WELDER) / MINING LASER",
                "M                 : 2.5D HEX MAP + 36-SYSTEM GALAXY ATLAS + EMPIRE",
                "I                 : M-SLATE (19 ARMORS, 8 WEAPONS, MOD-18, 6 ARCS)",
                "C / R             : IFCS COUPLED-NEWTONIAN / SILENT RUNNING LOUVERS",
                "P / J / X / G     : RADAR PING / SYNAPSE SEVER / DECOY / EDDY PROBE",
                "Y / U / L         : SHIP CORRIDOR / STATION CONCOURSE / PLANET ROVER",
                "F / B / V / T     : INTERACT / DOCK-UNDOCK / CAMERA / CYCLE TARGET",
                "1 - 6             : FLIP PHYSICAL P-GRID CIRCUIT BREAKERS",
                "[ / ]             : SETA TIME COMPRESSION (1X - 10X)",
                "F5 / F9 / ESC     : QUICK-SAVE / QUICK-LOAD / 8-START CHARTER MENU",
                "F12               : SAVE 1080P PNG SCREENSHOT"
            };
            for (int i = 0; i < 13; ++i) {
                ui.text(bx + 24, by + 54 + i * 32, lines[i], 1.32f, i % 2 == 0 ? amberBright : cyan);
            }
        }

        ui.flush();
    }

private:
    void drawWorldBrackets(Canvas2D& ui, const World& world, const PlayerState& player,
                           const Vec3d& camWorld, const Quat& camRot, float fovDeg, float W, float H) {
        const Vec4 amber{0.98f, 0.72f, 0.24f, 0.85f};
        const Vec4 green{0.34f, 0.92f, 0.56f, 0.85f};
        const Vec4 cyan{0.34f, 0.84f, 0.96f, 0.82f};
        const Vec4 crimson{0.98f, 0.26f, 0.18f, 0.94f};

        auto bracket = [&](Vec2 p, float r, Vec4 col, const std::string& label, float distM) {
            // Crisp corner bracket (no clutter!)
            float s = r * 0.45f;
            ui.line({p.x - r, p.y - r}, {p.x - r + s, p.y - r}, 1.6f, col);
            ui.line({p.x - r, p.y - r}, {p.x - r, p.y - r + s}, 1.6f, col);
            ui.line({p.x + r, p.y - r}, {p.x + r - s, p.y - r}, 1.6f, col);
            ui.line({p.x + r, p.y - r}, {p.x + r, p.y - r + s}, 1.6f, col);
            ui.line({p.x - r, p.y + r}, {p.x - r + s, p.y + r}, 1.6f, col);
            ui.line({p.x - r, p.y + r}, {p.x - r, p.y + r - s}, 1.6f, col);
            ui.line({p.x + r, p.y + r}, {p.x + r - s, p.y + r}, 1.6f, col);
            ui.line({p.x + r, p.y + r}, {p.x + r, p.y + r - s}, 1.6f, col);

            char dbuf[48];
            if (distM >= 1000.0f) std::snprintf(dbuf, sizeof(dbuf), "%.2f KM", distM / 1000.0f);
            else std::snprintf(dbuf, sizeof(dbuf), "%.0f M", distM);
            ui.text(p.x + r + 6, p.y - 8, label, 1.25f, col);
            ui.text(p.x + r + 6, p.y + 4, dbuf, 1.15f, {col.x, col.y, col.z, 0.72f});
        };

        for (const auto& st : world.stations) {
            Vec2 sp; float d = 0;
            if ((st.pos - camWorld).length() < 16000.0 &&
                projectToScreen(st.pos, camWorld, camRot, fovDeg, W, H, sp, d)) {
                if (sp.y < H * 0.62f || player.mode == PlayerMode::ExternalOrbit) {
                    bracket(sp, 16.0f, amber, st.name, d);
                }
            }
        }
        for (const auto& sh : world.ships) {
            Vec2 sp; float d = 0;
            if ((sh.pos - camWorld).length() < 5500.0 &&
                projectToScreen(sh.pos, camWorld, camRot, fovDeg, W, H, sp, d)) {
                if (sp.y < H * 0.65f || player.mode == PlayerMode::ExternalOrbit) {
                    Vec4 col = sh.hostile ? crimson : (sh.playerOwned ? green : cyan);
                    float sz = (sh.id == world.selectedTargetShipId) ? 17.0f : 11.0f;
                    bracket(sp, sz, col, sh.callsign, d);
                }
            }
        }
    }

    // Faithful Helmet Visor HUD matching UI_Concept_01_Helmet_Visor_HUD_EVA.jpg!
    void drawEvaHelmetVisorFrame(Canvas2D& ui, float W, float H, const PlayerState& player,
                                 const World& world, const Vec3d& camWorld, const Quat& camRot,
                                 float fovDeg, float timeSec) {
        const Vec4 rimOuter{0.07f, 0.075f, 0.08f, 0.96f};
        const Vec4 rimInner{0.16f, 0.17f, 0.18f, 0.92f};
        const Vec4 amber{0.98f, 0.72f, 0.24f, 0.94f};
        const Vec4 amberDim{0.82f, 0.56f, 0.18f, 0.58f};
        const Vec4 amberBright{1.0f, 0.88f, 0.48f, 1.0f};
        const Vec4 smoke{0.04f, 0.045f, 0.05f, 0.76f};

        // Curved EVA Helmet Gasket Frame around outer viewport perimeter
        float bx = W * 0.042f;
        float by = H * 0.048f;
        ui.fillRect(0, 0, W, by, rimOuter);
        ui.fillRect(0, H - by, W, by, rimOuter);
        ui.fillRect(0, by, bx, H - 2 * by, rimOuter);
        ui.fillRect(W - bx, by, bx, H - 2 * by, rimOuter);
        // Chamfered corner helmet seals
        float cSz = W * 0.068f;
        ui.addTri({bx, by}, {bx + cSz, by}, {bx, by + cSz}, rimOuter);
        ui.addTri({W - bx, by}, {W - bx, by + cSz}, {W - bx - cSz, by}, rimOuter);
        ui.addTri({bx, H - by}, {bx, H - by - cSz}, {bx + cSz, H - by}, rimOuter);
        ui.addTri({W - bx, H - by}, {W - bx - cSz, H - by}, {W - bx, H - by - cSz}, rimOuter);
        ui.strokeRect(bx, by, W - 2 * bx, H - 2 * by, 3.0f, rimInner);

        // Helmet Internal Boom Microphone on lower-left (signature UI_Concept_01 detail!)
        ui.line({bx, H * 0.62f}, {W * 0.165f, H * 0.715f}, 7.0f, {0.10f, 0.10f, 0.11f, 0.95f});
        ui.fillCircle({W * 0.175f, H * 0.720f}, 16.0f, 16, {0.06f, 0.065f, 0.07f, 0.98f});
        ui.strokeCircle({W * 0.175f, H * 0.720f}, 16.0f, 16, 1.5f, {0.22f, 0.23f, 0.25f, 0.8f});

        // Top-Center Horizontal Heading Tape (060 070 080 E 100 110)
        Vec3 fwd = camRot.forward();
        float yawDeg = std::fmod(std::atan2(fwd.x, -fwd.z) * static_cast<float>(RAD2DEG) + 360.0f, 360.0f);
        float tapeW = 420.0f;
        float tx0 = W * 0.5f - tapeW * 0.5f;
        float ty = by + 26.0f;
        ui.line({tx0, ty + 24}, {tx0 + tapeW, ty + 24}, 1.4f, amberDim);
        for (int deg = -30; deg <= 30; deg += 5) {
            float d = std::floor((yawDeg + deg) / 5.0f) * 5.0f;
            float px = W * 0.5f + ((d - yawDeg) / 30.0f) * (tapeW * 0.5f);
            if (px < tx0 || px > tx0 + tapeW) continue;
            bool major = (static_cast<int>(d) % 10 == 0);
            ui.line({px, ty + (major ? 14 : 18)}, {px, ty + 24}, 1.5f, amber);
            if (major) {
                int nd = ((static_cast<int>(d) % 360) + 360) % 360;
                char lbl[8];
                if (nd == 0) std::snprintf(lbl, sizeof(lbl), "N");
                else if (nd == 90) std::snprintf(lbl, sizeof(lbl), "E");
                else if (nd == 180) std::snprintf(lbl, sizeof(lbl), "S");
                else if (nd == 270) std::snprintf(lbl, sizeof(lbl), "W");
                else std::snprintf(lbl, sizeof(lbl), "%03d", nd);
                ui.textCentered(px, ty - 2, lbl, 1.5f, amberBright);
            }
        }
        // Center heading caret
        ui.line({W * 0.5f, ty + 27}, {W * 0.5f - 6, ty + 35}, 2.0f, amberBright);
        ui.line({W * 0.5f, ty + 27}, {W * 0.5f + 6, ty + 35}, 2.0f, amberBright);

        // Miniature 3D Attitude Nav-Ball Sphere right below heading tape!
        Vec2 nb{W * 0.5f, ty + 96.0f};
        float nbR = 46.0f;
        ui.fillCircle(nb, nbR, 32, {0.04f, 0.03f, 0.02f, 0.45f});
        ui.strokeCircle(nb, nbR, 36, 1.8f, amber);
        ui.strokeEllipse(nb, nbR, nbR * 0.32f, 32, 1.4f, amber);
        ui.strokeEllipse(nb, nbR * 0.45f, nbR, 32, 1.2f, amberDim);
        ui.line({nb.x - nbR - 10, nb.y}, {nb.x + nbR + 10, nb.y}, 1.4f, amberBright);
        ui.line({nb.x, nb.y - nbR - 8}, {nb.x, nb.y + nbR + 8}, 1.2f, amberDim);

        // Projected Ship UDC-4 Collar & Station Waypoint Markers on Visor
        Vec2 sp; float d = 0;
        if (projectToScreen(player.shipPos, camWorld, camRot, fovDeg, W, H, sp, d)) {
            char b[64];
            std::snprintf(b, sizeof(b), "UDC-4 DOCKING COLLAR - %.0fM", d);
            ui.textCentered(sp.x, sp.y - 24, b, 1.45f, amberBright);
            ui.strokeCircle(sp, 9.0f, 16, 1.8f, amber);
        }
        const Station* nearSt = world.findNearestStation(player.evaPos, 15000.0);
        if (nearSt && projectToScreen(nearSt->pos, camWorld, camRot, fovDeg, W, H, sp, d)) {
            char b[64];
            std::snprintf(b, sizeof(b), "%s - %.1f KM", nearSt->name.c_str(), d / 1000.0f);
            ui.text(sp.x + 12, sp.y - 6, b, 1.4f, amber);
        }

        // Bottom-Left Smoked-Glass Life Support Telemetry Box (UI_Concept_01!)
        float lx = W * 0.16f, ly = H - by - 134.0f;
        ui.fillRect(lx, ly, 365, 114, smoke);
        ui.strokeRect(lx, ly, 365, 114, 1.6f, amberDim);
        char buf[64];
        std::snprintf(buf, sizeof(buf), "O2: %2d%%", static_cast<int>(player.suitO2 * 100));
        ui.text(lx + 14, ly + 14, buf, 1.55f, amberBright);
        ui.progressBar(lx + 114, ly + 14, 128, 12, player.suitO2, amberBright, {0.1f, 0.08f, 0.04f, 1.0f}, amberDim);
        ui.text(lx + 252, ly + 14, "2.4 HRS", 1.45f, amber);

        std::snprintf(buf, sizeof(buf), "BATT: %2d%%", static_cast<int>(player.suitBattery * 100));
        ui.text(lx + 14, ly + 38, buf, 1.55f, amberBright);
        ui.progressBar(lx + 114, ly + 38, 178, 12, player.suitBattery, amber, {0.1f, 0.08f, 0.04f, 1.0f}, amberDim);

        std::snprintf(buf, sizeof(buf), "THERMAL:   %.0f C  [NOMINAL]", player.suitTempC);
        ui.text(lx + 14, ly + 64, buf, 1.55f, amber);

        std::snprintf(buf, sizeof(buf), "MAG-BOOTS: %s", player.magBootsLocked ? "LOCKED [0.38G]" : "FREE DRIFT [0.00G]");
        ui.text(lx + 14, ly + 88, buf, 1.55f, player.magBootsLocked ? amberBright : Vec4{0.34f, 0.86f, 0.96f, 1.0f});

        // Bottom-Right Smoked-Glass Tool / Weapon Box (UI_Concept_01!)
        float rx = W - W * 0.18f - 305.0f, ry = H - by - 118.0f;
        ui.fillRect(rx, ry, 305, 98, smoke);
        ui.strokeRect(rx, ry, 305, 98, 1.6f, amberDim);
        ui.text(rx + 14, ry + 14, "ARC-TORCH // BR-22 GARRISON", 1.5f, amberBright);
        ui.text(rx + 14, ry + 40, "MODE: WELDER / 6.5MM AP", 1.4f, amber);
        std::snprintf(buf, sizeof(buf), "%02d / %03d   [LMB] ACTIVATE", player.evaAmmo, player.evaAmmoReserve);
        ui.text(rx + 14, ry + 66, buf, 1.65f, amberBright);

        // Center minimalist EVA reticle & context prompt
        Vec2 ctr{W * 0.5f, H * 0.5f};
        ui.strokeCircle(ctr, 5.0f, 16, 1.4f, amber);
        if (!player.contextPrompt.empty()) {
            float pw = ui.textWidth(player.contextPrompt, 1.55f) + 30.0f;
            ui.fillRect(ctr.x - pw * 0.5f, ctr.y + 38, pw, 30, smoke);
            ui.strokeRect(ctr.x - pw * 0.5f, ctr.y + 38, pw, 30, 1.5f, amberBright);
            ui.textCentered(ctr.x, ctr.y + 47, player.contextPrompt, 1.55f, amberBright);
        }
        (void)timeSec;
    }
};

} // namespace meridian
