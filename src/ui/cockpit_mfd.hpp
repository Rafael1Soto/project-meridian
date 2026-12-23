#pragma once

#include "../core/math_types.hpp"
#include "../graphics/font_2d.hpp"
#include "../sim/pgrid.hpp"
#include "../sim/world.hpp"
#include <array>
#include <cmath>
#include <cstdio>
#include <string>

namespace meridian {

// Renders the 5 Live Diegetic Amber-Phosphor Cockpit MFDs (matching UI_Concept_02!)
// PLUS Slot 5: Port Vesper Concourse Mechanical Split-Flap Departure Board (matching Concept Art 12!)
class CockpitMfdRenderer {
public:
    static constexpr int W = 512;
    static constexpr int H = 384;
    static constexpr int NUM_SCREENS = 6;
    std::array<GLuint, NUM_SCREENS> fbo{};
    std::array<GLuint, NUM_SCREENS> tex{};

    void init() {
        for (int i = 0; i < NUM_SCREENS; ++i) {
            gl::fn.GenFramebuffers(1, &fbo[i]);
            gl::fn.BindFramebuffer(GL_FRAMEBUFFER, fbo[i]);

            glGenTextures(1, &tex[i]);
            glBindTexture(GL_TEXTURE_2D, tex[i]);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, W, H, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            gl::fn.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex[i], 0);
        }
        gl::fn.BindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void updateAll(Canvas2D& ui, const World& world, const PGridState& pgrid,
                   const Vec3d& shipPos, const Quat& shipRot, ShipArchetype playerArch,
                   float playerHull, float playerShield, float timeSec) {
        const Vec4 bg{0.025f, 0.020f, 0.012f, 1.0f};
        const Vec4 amber{1.0f, 0.68f, 0.16f, 1.0f};
        const Vec4 amberDim{0.58f, 0.36f, 0.09f, 0.72f};
        const Vec4 amberBright{1.0f, 0.85f, 0.42f, 1.0f};
        const Vec4 green{0.26f, 0.90f, 0.50f, 1.0f};
        const Vec4 cyan{0.28f, 0.84f, 0.95f, 1.0f};
        const Vec4 crimson{0.96f, 0.24f, 0.16f, 1.0f};

        auto beginScreen = [&](int idx, const std::string& header) {
            gl::fn.BindFramebuffer(GL_FRAMEBUFFER, fbo[idx]);
            glViewport(0, 0, W, H);
            glClearColor(bg.x, bg.y, bg.z, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
            ui.begin(static_cast<float>(W), static_cast<float>(H));
            // Subtle inner CRT/OLED border & header strip (matching UI_Concept_02!)
            ui.strokeRect(8, 8, W - 16, H - 16, 2.0f, amberDim);
            ui.fillRect(10, 10, W - 20, 34, {0.42f, 0.24f, 0.05f, 0.85f});
            ui.text(20, 19, header, 2.1f, amberBright);
        };

        auto endScreen = [&]() {
            ui.flush();
            gl::fn.BindFramebuffer(GL_FRAMEBUFFER, 0);
        };

        // ---- MFD 0 (Left Upper): TARGET LOCK & SHIELD QUADRANT TELEMETRY ----
        {
            const NpcShip* tgt = nullptr;
            for (const auto& s : world.ships) {
                if (s.id == world.selectedTargetShipId) { tgt = &s; break; }
            }
            if (!tgt && !world.ships.empty()) tgt = &world.ships[0];

            char hdr[96];
            if (tgt) {
                double dKm = (tgt->pos - shipPos).length() / 1000.0;
                std::snprintf(hdr, sizeof(hdr), "TARGET // %s // %.2f KM", tgt->callsign.c_str(), dKm);
            } else {
                std::snprintf(hdr, sizeof(hdr), "TARGET TELEMETRY // NO LOCK");
            }
            beginScreen(0, hdr);

            Vec2 c{220, 205};
            float shRatio = tgt ? (tgt->shield / std::max(1.0f, tgt->maxShield)) : 0.85f;
            float hullRatio = tgt ? (tgt->hull / std::max(1.0f, tgt->maxHull)) : 1.0f;
            Vec4 arcCol = (tgt && tgt->hostile) ? crimson : amber;

            // 4 Quadrant Shield Arcs
            ui.strokeArc(c, 92, -2.35f, -0.78f, 20, 10.0f, arcCol);
            ui.strokeArc(c, 92,  0.78f,  2.35f, 20, 10.0f, arcCol);
            ui.strokeArc(c, 92,  2.42f,  3.86f, 20, 10.0f, arcCol * (0.4f + 0.6f * shRatio));
            ui.strokeArc(c, 92, -0.70f,  0.70f, 20, 10.0f, arcCol * (0.4f + 0.6f * shRatio));
            ui.strokeCircle(c, 74, 36, 1.5f, amberDim);

            // Stylized wireframe corvette/target silhouette in center
            ui.line({c.x, c.y - 46}, {c.x + 22, c.y - 10}, 2.2f, amberBright);
            ui.line({c.x, c.y - 46}, {c.x - 22, c.y - 10}, 2.2f, amberBright);
            ui.strokeRect(c.x - 22, c.y - 10, 44, 42, 2.2f, amberBright);
            ui.strokeRect(c.x - 32, c.y + 18, 64, 20, 2.0f, amber);

            char buf[64];
            std::snprintf(buf, sizeof(buf), "FWD: %d%%", static_cast<int>(shRatio * 100));
            ui.textCentered(c.x, 78, buf, 2.0f, amberBright);
            std::snprintf(buf, sizeof(buf), "HULL: %d%%", static_cast<int>(hullRatio * 100));
            ui.textCentered(c.x, 318, buf, 2.0f, hullRatio < 0.35f ? crimson : amberBright);

            // Right-side subsystem bars
            ui.text(350, 76, "SUBSYSTEMS", 1.8f, amber);
            const char* subNames[4] = {"DRIVE", "P-GRID", "WEAP", "SENS"};
            float subVals[4] = {hullRatio, clamp(hullRatio + 0.1f, 0.0f, 1.0f), shRatio, 0.92f};
            for (int k = 0; k < 4; ++k) {
                ui.text(350, 114 + k * 54, subNames[k], 1.7f, amberDim);
                ui.progressBar(350, 134 + k * 54, 134, 16, subVals[k], amber, {0.10f, 0.07f, 0.03f, 1.0f}, amberDim);
            }
            if (tgt && tgt->softDead) {
                ui.fillRect(100, 182, 240, 40, {0.55f, 0.12f, 0.08f, 0.92f});
                ui.textCentered(220, 194, "SOFT-DEATH DERELICT", 2.0f, amberBright);
            }
            endScreen();
        }

        // ---- MFD 1 (Left Lower): P-GRID POWER TRIANGLE & THERMAL SATURATION ----
        {
            const char* emName = (pgrid.emcon == EmconPreset::SilentRunning) ? "SILENT RUN" :
                                 (pgrid.emcon == EmconPreset::LowObservable) ? "LOW-OBS" : "FULL BURN";
            beginScreen(1, std::string("P-GRID POWER // ") + emName);

            // Power Triangle (Drive top, Shields bottom-left, Weapons bottom-right)
            Vec2 vTop{132, 92}, vBL{44, 286}, vBR{220, 286};
            ui.line(vTop, vBL, 2.5f, amber);
            ui.line(vBL, vBR, 2.5f, amber);
            ui.line(vBR, vTop, 2.5f, amber);
            Vec2 triCenter = (vTop + vBL + vBR) * (1.0f / 3.0f);
            ui.line(triCenter, vTop, 1.2f, amberDim);
            ui.line(triCenter, vBL, 1.2f, amberDim);
            ui.line(triCenter, vBR, 1.2f, amberDim);
            // Current Power Dot inside triangle
            Vec2 pDot = vTop * pgrid.powerDrive + vBL * pgrid.powerShields + vBR * pgrid.powerWeapons;
            ui.fillCircle(pDot, 9.0f, 16, amberBright);
            ui.strokeCircle(pDot, 15.0f, 16, 2.0f, cyan);

            ui.textCentered(vTop.x, 66, "DRIVE", 1.9f, amberBright);
            ui.text(26, 298, "SHIELDS", 1.8f, amberBright);
            ui.text(178, 298, "WEAPONS", 1.8f, amberBright);

            // Thermal & Signature Gauges on right half
            char buf[64];
            std::snprintf(buf, sizeof(buf), "THERMAL SAT: %d%%", static_cast<int>(pgrid.heatSinkSaturation * 100));
            ui.text(254, 72, buf, 1.9f, pgrid.heatSinkSaturation > 0.7f ? crimson : amberBright);
            ui.progressBar(254, 98, 232, 22, pgrid.heatSinkSaturation,
                           pgrid.heatSinkSaturation > 0.7f ? crimson : amber, {0.1f, 0.06f, 0.02f, 1.0f}, amberDim);

            std::snprintf(buf, sizeof(buf), "COOLANT: %d K", static_cast<int>(pgrid.coolantTempK));
            ui.text(254, 142, buf, 1.9f, pgrid.coolantTempK > 580.0f ? crimson : amberBright);
            ui.progressBar(254, 168, 232, 22, clamp((pgrid.coolantTempK - 220.0f) / 600.0f, 0.0f, 1.0f),
                           pgrid.coolantTempK > 580.0f ? crimson : amber, {0.1f, 0.06f, 0.02f, 1.0f}, amberDim);

            std::snprintf(buf, sizeof(buf), "LOUVERS: %s", pgrid.radiatorLouversOpen ? "OPEN (VENT)" : "SEALED (STEALTH)");
            ui.text(254, 212, buf, 1.7f, pgrid.radiatorLouversOpen ? amber : cyan);

            std::snprintf(buf, sizeof(buf), "IR: %.0f  EM: %.0f  CS: %.0f", pgrid.sigIR, pgrid.sigEM, pgrid.sigCS);
            ui.text(254, 252, buf, 1.75f, amberBright);
            std::snprintf(buf, sizeof(buf), "REACTOR: %.0f%% (%.1f MW)", pgrid.reactorOutputPct, pgrid.currentDrawMW);
            ui.text(254, 292, buf, 1.7f, green);
            endScreen();
        }

        // ---- MFD 2 (Center Primary): 3D SPATIAL RADAR SPHERE ----
        {
            beginScreen(2, "3D SPATIAL RADAR // 15 KM");
            Vec2 c{W * 0.5f, 212.0f};
            float R = 142.0f;

            // Concentric radar dome rings & tilted ecliptic grid
            ui.strokeCircle(c, R, 48, 2.2f, amber);
            ui.strokeEllipse(c, R, R * 0.36f, 48, 2.0f, amber);
            ui.strokeEllipse(c, R * 0.65f, R * 0.23f, 36, 1.2f, amberDim);
            ui.strokeEllipse(c, R * 0.32f, R * 0.11f, 24, 1.2f, amberDim);
            ui.strokeEllipse(c, R * 0.42f, R, 36, 1.2f, amberDim);
            ui.line({c.x - R, c.y}, {c.x + R, c.y}, 1.2f, amberDim);
            ui.line({c.x, c.y - R}, {c.x, c.y + R}, 1.2f, amberDim);

            // Rotating passive/active sweep wedge
            float swAng = std::fmod(timeSec * (pgrid.activeRadar ? 1.8f : 0.55f), TAUf);
            ui.line(c, {c.x + std::cos(swAng) * R, c.y + std::sin(swAng) * R * 0.36f}, 2.2f,
                    pgrid.activeRadar ? amberBright : cyan);

            // Project nearby Stations & Ships into ship-local radar coordinates!
            Quat invRot = shipRot.conjugate();
            auto plotContact = [&](const Vec3d& wPos, Vec4 col, float sz, bool isStation) {
                Vec3 rel = invRot.rotate((wPos - shipPos).toFloat());
                float maxRange = 2200.0f;
                float dist = rel.length();
                if (dist > maxRange) {
                    rel = rel.normalized() * maxRange;
                }
                float nx = rel.x / maxRange;
                float ny = rel.y / maxRange;
                float nz = rel.z / maxRange; // -Z is forward -> top of ellipse
                Vec2 base{c.x + nx * (R * 0.88f), c.y + nz * (R * 0.34f)};
                Vec2 tip{base.x, base.y - ny * (R * 0.58f)};
                ui.line(base, tip, 1.6f, col);
                if (isStation) {
                    ui.strokeRect(tip.x - sz, tip.y - sz, sz * 2.0f, sz * 2.0f, 2.2f, col);
                } else {
                    ui.fillCircle(tip, sz, 10, col);
                }
            };

            for (const auto& st : world.stations) {
                if ((st.pos - shipPos).length() < 15000.0) plotContact(st.pos, amberBright, 7.0f, true);
            }
            for (const auto& sh : world.ships) {
                if ((sh.pos - shipPos).length() < 12000.0) {
                    Vec4 col = sh.hostile ? crimson : (sh.playerOwned ? green : cyan);
                    if (sh.softDead) col = amberDim;
                    plotContact(sh.pos, col, sh.id == world.selectedTargetShipId ? 6.5f : 4.2f, false);
                }
            }
            // Player center marker
            ui.fillCircle(c, 4.5f, 12, amberBright);
            endScreen();
        }

        // ---- MFD 3 (Right Upper): HULL STATUS & PRESSURIZATION SCHEMATIC ----
        {
            const auto& sp = getShipSpec(playerArch);
            beginScreen(3, std::string("HULL STATUS // ") + sp.code + " " + sp.name);

            // Top-down ship hull blueprint schematic (compact left half — zero text overlap!)
            float ox = 24.0f, oy = 185.0f;
            Vec4 hullCol = (playerHull / sp.maxHull < 0.4f) ? crimson : amberBright;
            ui.line({ox, oy - 22}, {ox + 48, oy - 44}, 2.5f, hullCol);
            ui.line({ox, oy + 22}, {ox + 48, oy + 44}, 2.5f, hullCol);
            ui.line({ox, oy - 22}, {ox, oy + 22}, 2.5f, hullCol);
            ui.fillRect(ox + 50, oy - 40, 52, 80, {0.32f, 0.20f, 0.05f, 0.7f});
            ui.strokeRect(ox + 50, oy - 40, 52, 80, 2.2f, hullCol);
            ui.fillRect(ox + 106, oy - 50, 62, 100, {0.26f, 0.16f, 0.04f, 0.6f});
            ui.strokeRect(ox + 106, oy - 50, 62, 100, 2.2f, amber);
            Vec4 airCol = (pgrid.airlockBar < 0.2f) ? crimson : cyan;
            ui.fillRect(ox + 172, oy - 34, 46, 68, {airCol.x * 0.3f, airCol.y * 0.3f, airCol.z * 0.3f, 0.7f});
            ui.strokeRect(ox + 172, oy - 34, 46, 68, 2.2f, airCol);
            ui.strokeRect(ox + 222, oy - 56, 36, 30, 2.0f, amber);
            ui.strokeRect(ox + 222, oy + 26, 36, 30, 2.0f, amber);

            char buf[64];
            std::snprintf(buf, sizeof(buf), "DECK: %.2f BAR", pgrid.flightDeckBar);
            ui.text(302, 78, buf, 1.75f, green);
            std::snprintf(buf, sizeof(buf), "AIRLOCK: %.2f BAR", pgrid.airlockBar);
            ui.text(302, 114, buf, 1.75f, pgrid.airlockBar < 0.2f ? crimson : cyan);
            std::snprintf(buf, sizeof(buf), "GRAV: %s", pgrid.gravPlatingActive ? "1.0G ON" : "0.0G OFF");
            ui.text(302, 150, buf, 1.75f, pgrid.gravPlatingActive ? amberBright : crimson);

            std::snprintf(buf, sizeof(buf), "HULL: %d%%", static_cast<int>(playerHull / sp.maxHull * 100.0f));
            ui.text(44, 294, buf, 2.0f, hullCol);
            ui.progressBar(44, 322, 195, 22, playerHull / sp.maxHull, hullCol, {0.1f, 0.06f, 0.02f, 1.0f}, amberDim);

            std::snprintf(buf, sizeof(buf), "SHIELD: %d%%", static_cast<int>(playerShield / sp.maxShield * 100.0f));
            ui.text(266, 294, buf, 2.0f, cyan);
            ui.progressBar(266, 322, 200, 22, playerShield / sp.maxShield, cyan, {0.04f, 0.08f, 0.12f, 1.0f}, amberDim);
            endScreen();
        }

        // ---- MFD 4 (Right Lower): COMMS LINK WAVEFORM & WING QUICK-STATUS ----
        {
            beginScreen(4, "COMMS LINK // ENCRYPTED // 142.08 MHZ");

            // Animated Amber Audio Spectrum Waveform (exact visual hook of UI_Concept_02!)
            int bars = 38;
            for (int b = 0; b < bars; ++b) {
                float u = static_cast<float>(b) / bars;
                float env = std::sin(u * PIf);
                float h = (0.15f + 0.85f * std::fabs(std::sin(timeSec * 6.5f + b * 0.72f) * std::cos(timeSec * 3.1f - b * 0.35f))) * env * 66.0f;
                ui.fillRect(24.0f + b * 12.2f, 108.0f - h * 0.5f, 8.0f, std::max(4.0f, h), amberBright);
            }

            // Player Wingmen Status Cards (2x2 grid)
            int shown = 0;
            for (const auto& s : world.ships) {
                if (!s.playerOwned || shown >= 3) continue;
                float cx = (shown % 2 == 0) ? 22.0f : 264.0f;
                float cy = (shown < 2) ? 166.0f : 246.0f;
                ui.strokeRect(cx, cy, 224, 66, 1.5f, amberDim);
                ui.text(cx + 10, cy + 10, s.callsign, 1.75f, amberBright);
                ui.text(cx + 10, cy + 32, fleetOrderName(s.order), 1.45f, green);
                ui.progressBar(cx + 10, cy + 50, 200, 8, s.hull / std::max(1.0f, s.maxHull), green, {0.08f, 0.06f, 0.02f, 1.0f}, amberDim);
                shown++;
            }

            // Latest Comms Log Transcript at bottom
            if (!world.commsLog.empty()) {
                const auto& m = world.commsLog.back();
                ui.text(22, 326, m.sender + ": " + m.text.substr(0, 34), 1.5f, {m.color.x, m.color.y, m.color.z, 1.0f});
            }
            endScreen();
        }

        // ---- SLOT 5: DYNAMIC CONCOURSE MECHANICAL SPLIT-FLAP DEPARTURE BOARD ----
        {
            const auto& sdef = getStarSystem(world.galaxy.activeSystemId);
            const auto& sp = getShipSpec(playerArch);
            std::string title = std::string(sdef.primaryHub).substr(0, 18) + " // DEPARTURES";
            beginScreen(5, title);
            int linkA = sdef.links[0] > 0 ? sdef.links[0] : 1;
            int linkB = sdef.links[1] > 0 ? sdef.links[1] : 14;
            std::string r0 = "DOCK-01  " + std::string(sp.code).substr(0, 10) + "  BOARDING  NOW";
            std::string r1 = "GATE-01  " + std::string(getStarSystem(linkA).code) + " " + std::string(getStarSystem(linkA).name).substr(0, 10) + " OPEN";
            std::string r2 = "GATE-02  " + std::string(getStarSystem(linkB).code) + " " + std::string(getStarSystem(linkB).name).substr(0, 10) + " ACTIVE";
            std::string r3 = "RELAY    " + std::string(world.galaxy.systems[sdef.id - 1].commsRelayIntact ? "SECTOR LAW ONLINE" : "SIGNAL LOST!!");
            std::string r4 = "SHORTAGE " + std::string(commodityName(clamp(sdef.primaryShortage, 0, 18))).substr(0, 14) + " HIGH !";
            std::string rows[5] = {r0, r1, r2, r3, r4};
            Vec4 rowCols[5] = {green, amberBright, cyan,
                               world.galaxy.systems[sdef.id - 1].commsRelayIntact ? amber : crimson, crimson};
            for (int r = 0; r < 5; ++r) {
                float ry = 66.0f + r * 58.0f;
                ui.fillRect(16, ry, W - 32, 46, {0.06f, 0.065f, 0.075f, 1.0f});
                ui.strokeRect(16, ry, W - 32, 46, 1.5f, amberDim);
                ui.line({16, ry + 23}, {W - 16, ry + 23}, 1.2f, {0.02f, 0.02f, 0.02f, 0.9f});
                ui.text(24, ry + 15, rows[r].substr(0, 29), 1.65f, rowCols[r]);
            }
            endScreen();
        }
    }
};

} // namespace meridian
