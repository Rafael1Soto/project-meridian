#pragma once

#include "../core/math_types.hpp"
#include "../graphics/font_2d.hpp"
#include "../sim/campaign.hpp"
#include "../sim/player.hpp"
#include "../sim/save_load.hpp"
#include "../sim/world.hpp"
#include <cstdio>
#include <string>
#include <vector>

namespace meridian {

struct MenuButton {
    float x, y, w, h;
    int action = 0; // 1=SelectStart, 2=LaunchNew, 3=LoadSave, 4=CycleKestrel
    int arg = 0;
};

// Interactive NASA-Punk Title & 8 World-Shaping Sandbox Game Starts Screen (Doc 12 §2!)
class MainMenuUI {
public:
    int selectedStartIdx = 0;
    int kestrelPreset = 1; // 0=Calm 0.5x, 1=Canonical 1.0x, 2=Aggressive 2.0x
    std::vector<MenuButton> buttons;

    float kestrelMultiplier() const {
        return (kestrelPreset == 0) ? 0.5f : ((kestrelPreset == 2) ? 2.0f : 1.0f);
    }

    void render(Canvas2D& ui, const World& world, const PlayerState& player, int screenW, int screenH, float timeSec) {
        if (!player.mainMenuOpen) return;
        buttons.clear();

        float W = static_cast<float>(screenW);
        float H = static_cast<float>(screenH);
        ui.begin(W, H);

        const Vec4 bgGrad{0.032f, 0.044f, 0.062f, 0.78f};
        const Vec4 panelBg{0.052f, 0.070f, 0.096f, 0.93f};
        const Vec4 border{0.28f, 0.40f, 0.52f, 0.88f};
        const Vec4 amber{0.98f, 0.72f, 0.24f, 1.0f};
        const Vec4 cyan{0.30f, 0.84f, 0.96f, 1.0f};
        const Vec4 emerald{0.24f, 0.90f, 0.54f, 1.0f};
        const Vec4 white{0.94f, 0.96f, 0.99f, 1.0f};
        const Vec4 muted{0.62f, 0.70f, 0.78f, 1.0f};

        // Subtle atmospheric vignette over live 3D orbiting Port Vesper scene!
        ui.fillRect(0, 0, W, H, bgGrad);
        ui.fillRect(0, 0, W, 92, {0.035f, 0.048f, 0.068f, 0.92f});
        ui.line({0, 92}, {W, 92}, 1.8f, amber);

        ui.text(36, 18, "PROJECT MERIDIAN", 3.4f, white);
        ui.text(38, 60, "COMPLETE EDITION // 36 STAR SYSTEMS  |  38 SHIPS (XS-XXL)  |  5 PLANETARY BIOMES  |  PURE C++20", 1.35f, amber);

        // Right-side technical badge
        ui.text(W - 355, 24, "2284 AD // POST-DESYNC ORION SPUR", 1.45f, cyan);
        ui.text(W - 355, 48, "64-BIT HELIOCENTRIC PBR + SSAO ENGINE", 1.25f, muted);

        // Left Panel: All 8 Canonical World-Shaping Game Starts (Doc 12 §2!)
        float lx = 36, ly = 116, lw = W * 0.50f - 48, lh = H - 156;
        ui.fillRect(lx, ly, lw, lh, panelBg);
        ui.strokeRect(lx, ly, lw, lh, 1.5f, border);
        ui.fillRect(lx, ly, lw, 34, {0.09f, 0.13f, 0.18f, 1.0f});
        ui.text(lx + 14, ly + 10, "SELECT SANDBOX ORIGIN CHARTER (8 WORLD-SHAPING GAME STARTS)", 1.45f, amber);

        const auto& starts = allGameStarts();
        float rowH = std::min(76.0f, (lh - 52.0f) / 8.0f);
        float ry = ly + 42.0f;
        for (int i = 0; i < 8; ++i) {
            bool sel = (i == selectedStartIdx);
            ui.fillRect(lx + 10, ry, lw - 20, rowH - 6, sel ? Vec4{0.13f, 0.21f, 0.30f, 0.96f} : Vec4{0.065f, 0.090f, 0.125f, 0.88f});
            ui.strokeRect(lx + 10, ry, lw - 20, rowH - 6, sel ? 1.8f : 1.0f, sel ? amber : border);
            ui.text(lx + 22, ry + 8, std::string(starts[i].name) + "  //  " + starts[i].subtitle, 1.35f, sel ? amber : white);
            const auto& sp = getShipSpec(starts[i].startShip);
            char sub[160];
            std::snprintf(sub, sizeof(sub), "%s  |  %s %s  |  %lld MC",
                          starts[i].location, sp.code, sp.name, (long long)starts[i].startCredits);
            ui.text(lx + 22, ry + 28, sub, 1.15f, sel ? cyan : muted);
            if (rowH >= 64.0f) {
                ui.text(lx + 22, ry + 45, starts[i].twistSummary, 1.05f, muted);
            }
            buttons.push_back({lx + 10, ry, lw - 20, rowH - 6, 1, i});
            ry += rowH;
        }

        // Right Panel: Selected Origin Dossier + Kestrel Ecology Preset + Launch / Load Buttons
        float rx = lx + lw + 24, rw = W - rx - 36;
        ui.fillRect(rx, ly, rw, lh, panelBg);
        ui.strokeRect(rx, ly, rw, lh, 1.5f, border);
        ui.fillRect(rx, ly, rw, 34, {0.09f, 0.13f, 0.18f, 1.0f});
        ui.text(rx + 14, ly + 10, "CHARTER DOSSIER & LAUNCH PARAMETERS", 1.45f, cyan);

        const auto& cur = starts[clamp(selectedStartIdx, 0, 7)];
        const auto& sp = getShipSpec(cur.startShip);
        const auto& sysDef = getStarSystem(cur.startSystemId);
        float dy = ly + 52.0f;

        ui.text(rx + 20, dy, cur.name, 2.0f, amber); dy += 34;
        ui.text(rx + 20, dy, std::string("ORIGIN CALLSIGN: ") + cur.subtitle, 1.35f, white); dy += 28;
        ui.text(rx + 20, dy, std::string("START SYSTEM: ") + sysDef.code + " " + sysDef.name + " [" + sysDef.cluster + "]", 1.3f, cyan); dy += 24;
        ui.text(rx + 20, dy, std::string("STAR SPECTRAL CLASS: ") + sysDef.spectral + "  |  BIOME: " + biomeName(sysDef.primaryBiome), 1.15f, muted); dy += 24;
        ui.text(rx + 20, dy, std::string("STARTING VESSEL: ") + sp.code + " " + sp.name + " (CLASS " + sp.shipClass + " — " + sp.role + ")", 1.25f, emerald); dy += 24;

        char finBuf[128];
        if (cur.startDebt > 0)
            std::snprintf(finBuf, sizeof(finBuf), "CAPITAL: %lld MC   |   VHI CORPORATE DEBT: -%lld MC", (long long)cur.startCredits, (long long)cur.startDebt);
        else
            std::snprintf(finBuf, sizeof(finBuf), "CAPITAL: %lld MC   |   CLEAN CREDIT CHARTER", (long long)cur.startCredits);
        ui.text(rx + 20, dy, finBuf, 1.25f, cur.startDebt > 0 ? Vec4{0.98f, 0.42f, 0.22f, 1.0f} : amber); dy += 34;

        ui.fillRect(rx + 18, dy, rw - 36, 70, {0.07f, 0.10f, 0.14f, 0.92f});
        ui.strokeRect(rx + 18, dy, rw - 36, 70, 1.0f, border);
        ui.text(rx + 28, dy + 12, "WORLD-SHAPING TWIST:", 1.2f, amber);
        ui.text(rx + 28, dy + 34, cur.twistSummary, 1.2f, white);
        dy += 92;

        // Kestrel Ecological Expansion Intensity selector (Doc 13 §7)
        const char* kNames[3] = {"KESTREL ECOLOGY: CALM (0.5X)", "KESTREL ECOLOGY: CANONICAL (1.0X)", "KESTREL ECOLOGY: AGGRESSIVE (2.0X)"};
        ui.fillRect(rx + 18, dy, rw - 36, 40, {0.10f, 0.14f, 0.20f, 0.95f});
        ui.strokeRect(rx + 18, dy, rw - 36, 40, 1.4f, cyan);
        ui.textCentered(rx + rw * 0.5f, dy + 13, kNames[kestrelPreset], 1.3f, cyan);
        buttons.push_back({rx + 18, dy, rw - 36, 40, 4, 0});
        dy += 58;

        // Features summary box
        ui.text(rx + 20, dy, "COMPLETE FULL-GAME SYSTEMS ACTIVE:", 1.2f, emerald); dy += 22;
        ui.text(rx + 24, dy, "- 36 Interstellar Star Systems & 6 Regional Clusters [M]", 1.1f, muted); dy += 19;
        ui.text(rx + 24, dy, "- All 38 Playable Ships (XS Snubs -> XXL Sovereign Carriers)", 1.1f, muted); dy += 19;
        ui.text(rx + 24, dy, "- 14 Walkable Modular Station Kits + Sector Sovereignty", 1.1f, muted); dy += 19;
        ui.text(rx + 24, dy, "- 19 Modular Armor Sets, 8 Zero-G Weapons & MOD-18 Bench [I]", 1.1f, muted); dy += 19;
        ui.text(rx + 24, dy, "- EW Jamming [J], Radar Ping [P], Slip-Eddy Probe [G], Decoys [X]", 1.1f, muted); dy += 19;
        ui.text(rx + 24, dy, "- All 6 Multi-Stage Galactic Plotlines + QuickSave [F5]/[F9]", 1.1f, muted);

        // Primary Launch & Load Action Buttons pinned to bottom of right panel
        float by = ly + lh - 122.0f;
        float pulse = 0.85f + 0.15f * std::sin(timeSec * 3.5f);
        ui.fillRect(rx + 18, by, rw - 36, 48, {0.12f * pulse, 0.36f * pulse, 0.22f * pulse, 0.98f});
        ui.strokeRect(rx + 18, by, rw - 36, 48, 2.0f, emerald);
        ui.textCentered(rx + rw * 0.5f, by + 15, "LAUNCH SANDBOX CHARTER [ENTER]", 1.65f, white);
        buttons.push_back({rx + 18, by, rw - 36, 48, 2, selectedStartIdx});

        by += 58.0f;
        bool hasSlot1 = SaveLoadManager::hasSave(1);
        ui.fillRect(rx + 18, by, rw - 36, 44, hasSlot1 ? Vec4{0.11f, 0.20f, 0.30f, 0.95f} : Vec4{0.07f, 0.08f, 0.10f, 0.75f});
        ui.strokeRect(rx + 18, by, rw - 36, 44, 1.5f, hasSlot1 ? cyan : border);
        ui.textCentered(rx + rw * 0.5f, by + 14,
                        hasSlot1 ? "RESUME SAVED CHARTER (SLOT 1) [F9]" : "NO SAVED CHARTER YET (USE F5 IN-GAME)",
                        1.35f, hasSlot1 ? cyan : muted);
        if (hasSlot1) buttons.push_back({rx + 18, by, rw - 36, 44, 3, 1});

        ui.flush();
    }

    bool handleClick(float mx, float my, World& world, PlayerState& player) {
        if (!player.mainMenuOpen) return false;
        for (const auto& b : buttons) {
            if (mx >= b.x && mx <= b.x + b.w && my >= b.y && my <= b.y + b.h) {
                if (b.action == 1) {
                    selectedStartIdx = b.arg;
                    return true;
                } else if (b.action == 2) {
                    player.applyGameStart(world, static_cast<GameStartId>(selectedStartIdx), kestrelMultiplier());
                    return true;
                } else if (b.action == 3) {
                    if (SaveLoadManager::loadGame(world, player, b.arg)) {
                        player.mainMenuOpen = false;
                    }
                    return true;
                } else if (b.action == 4) {
                    kestrelPreset = (kestrelPreset + 1) % 3;
                    return true;
                }
            }
        }
        return false;
    }
};

} // namespace meridian
