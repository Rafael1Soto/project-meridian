#pragma once

#include "../core/math_types.hpp"
#include "../graphics/font_2d.hpp"
#include "../graphics/npc_creator.hpp"
#include "../sim/player.hpp"
#include "../sim/world.hpp"
#include <cstdio>
#include <string>
#include <vector>

namespace meridian {

struct StudioButton {
    float x, y, w, h;
    int action = 0;
    int arg = 0;
};

// Interactive 3D Photorealistic NPC Renderer & Character Creator Studio UI ([N])
class NpcStudioUI {
public:
    std::vector<StudioButton> buttons;
    int selectedArmorIdx = 0;
    int applyCrewSlot = 1; // 1..4
    uint32_t randSeed = 1337u;

    void render(Canvas2D& ui, const NpcRendererCreator& creator, const PlayerState& player, int screenW, int screenH) {
        if (player.mode != PlayerMode::NpcStudio) return;
        buttons.clear();

        float W = static_cast<float>(screenW);
        float H = static_cast<float>(screenH);
        ui.begin(W, H);

        const Vec4 panelBg{0.040f, 0.052f, 0.070f, 0.88f};
        const Vec4 btnBg{0.078f, 0.105f, 0.145f, 0.94f};
        const Vec4 border{0.26f, 0.42f, 0.58f, 0.90f};
        const Vec4 amber{0.98f, 0.72f, 0.24f, 1.0f};
        const Vec4 cyan{0.32f, 0.86f, 0.98f, 1.0f};
        const Vec4 green{0.28f, 0.92f, 0.56f, 1.0f};
        const Vec4 white{0.95f, 0.97f, 1.0f, 1.0f};
        const Vec4 muted{0.62f, 0.70f, 0.78f, 1.0f};

        const NpcRecipe& rec = creator.studioRecipe;

        // Top-Left Subject Biometric Nameplate & Camera Framing Controls
        float lx = 26.0f, ly = 24.0f, lw = 470.0f;
        ui.fillRect(lx, ly, lw, 94.0f, panelBg);
        ui.strokeRect(lx, ly, lw, 94.0f, 1.5f, cyan);
        ui.textShadow(lx + 16, ly + 12, "MERIDIAN NPC RENDERER CREATOR  //  STUDIO BAY 01", 1.35f, cyan);
        ui.textShadow(lx + 16, ly + 38, rec.displayName + "  |  " + rec.roleTitle, 1.45f, amber);
        ui.textShadow(lx + 16, ly + 66, "19-BONE RIG  |  SSS SKIN  |  ANISO HAIR  |  4X MSAA HDR", 1.1f, muted);

        // Camera Quick-Framing Buttons under Nameplate
        struct CamPreset { const char* label; int id; };
        const CamPreset cams[4] = {{"FULL BODY", 1}, {"BUST PORTRAIT", 2}, {"MACRO FACE", 3}, {"ROTATE 180", 4}};
        float cx = lx, cy = ly + 104.0f;
        for (int i = 0; i < 4; ++i) {
            float bw = (i == 1) ? 132.0f : 108.0f;
            ui.fillRect(cx, cy, bw, 30.0f, btnBg);
            ui.strokeRect(cx, cy, bw, 30.0f, 1.2f, border);
            ui.textCenteredShadow(cx + bw * 0.5f, cy + 9.0f, cams[i].label, 1.08f, white);
            buttons.push_back({cx, cy, bw, 30.0f, 100, cams[i].id});
            cx += bw + 8.0f;
        }

        // Bottom-Left Interactive Hint
        ui.fillRect(lx, H - 50.0f, 540.0f, 30.0f, {0.03f, 0.04f, 0.06f, 0.78f});
        ui.strokeRect(lx, H - 50.0f, 540.0f, 30.0f, 1.0f, border);
        ui.textShadow(lx + 12, H - 41.0f, "DRAG RMB/WASD: ORBIT  |  SCROLL/Q-E: ZOOM  |  [N] EXIT STUDIO", 1.1f, amber);

        // Right-Side Streamlined NPC Creator Controls
        float pw = std::min(460.0f, W * 0.31f);
        float px = W - pw - 24.0f;
        float py = 24.0f;
        float ph = H - 48.0f;
        ui.fillRect(px, py, pw, ph, panelBg);
        ui.strokeRect(px, py, pw, ph, 1.6f, amber);

        ui.fillRect(px, py, pw, 38.0f, {0.09f, 0.13f, 0.19f, 1.0f});
        ui.textShadow(px + 14, py + 11, "CHARACTER CREATOR // LIVE PBR & RIG FABRICATOR", 1.25f, amber);

        float rowY = py + 48.0f;
        float rowH = std::min(40.0f, (ph - 135.0f) / 14.0f);
        float innerW = pw - 28.0f;

        auto drawCycleRow = [&](const char* label, const std::string& val, int actionId) {
            ui.textShadow(px + 14, rowY + 3.0f, label, 1.05f, muted);
            float bx = px + 150.0f;
            float bw = pw - 164.0f;
            // Left arrow
            ui.fillRect(bx, rowY, 28.0f, rowH - 6.0f, btnBg);
            ui.strokeRect(bx, rowY, 28.0f, rowH - 6.0f, 1.0f, border);
            ui.textCenteredShadow(bx + 14.0f, rowY + 6.0f, "<", 1.25f, cyan);
            buttons.push_back({bx, rowY, 28.0f, rowH - 6.0f, actionId, -1});

            // Center value readout
            ui.fillRect(bx + 32.0f, rowY, bw - 64.0f, rowH - 6.0f, {0.055f, 0.072f, 0.098f, 0.95f});
            ui.strokeRect(bx + 32.0f, rowY, bw - 64.0f, rowH - 6.0f, 1.0f, {0.20f, 0.30f, 0.42f, 0.8f});
            ui.textCenteredShadow(bx + bw * 0.5f, rowY + 7.0f, val, 1.05f, white);

            // Right arrow
            float rx = bx + bw - 28.0f;
            ui.fillRect(rx, rowY, 28.0f, rowH - 6.0f, btnBg);
            ui.strokeRect(rx, rowY, 28.0f, rowH - 6.0f, 1.0f, border);
            ui.textCenteredShadow(rx + 14.0f, rowY + 6.0f, ">", 1.25f, cyan);
            buttons.push_back({rx, rowY, 28.0f, rowH - 6.0f, actionId, +1});

            rowY += rowH;
        };

        auto drawSwatchRow = [&](const char* label, int count, int activeIdx, int actionId, auto getColor) {
            ui.textShadow(px + 14, rowY + 5.0f, label, 1.05f, muted);
            float bx = px + 150.0f;
            float avail = pw - 164.0f;
            float sw = (avail - (count - 1) * 6.0f) / count;
            for (int i = 0; i < count; ++i) {
                Vec3 c = getColor(i);
                float sx = bx + i * (sw + 6.0f);
                ui.fillRect(sx, rowY + 2.0f, sw, rowH - 10.0f, {c.x, c.y, c.z, 1.0f});
                ui.strokeRect(sx, rowY + 2.0f, sw, rowH - 10.0f, (i == activeIdx) ? 2.4f : 1.0f, (i == activeIdx) ? amber : border);
                buttons.push_back({sx, rowY + 2.0f, sw, rowH - 10.0f, actionId, i});
            }
            rowY += rowH;
        };

        char buf[64];
        std::snprintf(buf, sizeof(buf), "#%d %s", creator.studioPresetIdx + 1, rec.displayName.c_str());
        drawCycleRow("PRESET ARCHETYPE", buf, 1);
        drawCycleRow("OUTFIT / SUIT", NpcRecipe::outfitName(rec.outfit), 2);
        drawCycleRow("HELMET / VISOR", NpcRecipe::helmetName(rec.helmet), 3);
        drawCycleRow("BACKPACK RIG", NpcRecipe::backpackName(rec.backpack), 4);
        drawCycleRow("HANDHELD PROP", NpcRecipe::propName(rec.prop), 5);
        drawCycleRow("SKELETAL POSE", NpcRecipe::poseName(rec.pose), 6);

        drawSwatchRow("SKIN TONE (SSS)", 6, rec.skinToneIdx, 7, [](int i) { return NpcRecipe::skinPalette(i); });
        drawCycleRow("HAIR STYLE", NpcRecipe::hairStyleName(rec.hairStyle), 8);
        drawSwatchRow("HAIR PIGMENT", 6, rec.hairColorIdx, 9, [](int i) { return NpcRecipe::hairPalette(i); });
        drawCycleRow("FACIAL HAIR", NpcRecipe::facialHairName(rec.facialHair), 10);
        drawSwatchRow("IRIS EYE COLOR", 5, rec.eyeColorIdx, 11, [](int i) { return NpcRecipe::eyePalette(i); });

        static const Vec3 suitSwatches[6] = {
            {0.72f, 0.33f, 0.14f}, {0.22f, 0.31f, 0.44f}, {0.22f, 0.34f, 0.28f},
            {0.88f, 0.87f, 0.83f}, {0.58f, 0.48f, 0.24f}, {0.28f, 0.24f, 0.24f}
        };
        int activeSuitSw = -1;
        for (int i = 0; i < 6; ++i) {
            if ((rec.primaryColor - suitSwatches[i]).lengthSq() < 0.015f) activeSuitSw = i;
        }
        drawSwatchRow("SUIT COLORWAY", 6, activeSuitSw, 12, [&](int i) { return suitSwatches[i]; });

        std::snprintf(buf, sizeof(buf), "BUILD: %.0f%% SLIM  |  %.2f M", rec.buildSlimness * 100.0f, rec.heightScale * 1.80f);
        drawCycleRow("ANATOMY BUILD", buf, 13);

        const auto& aSpec = allArmorSets()[clamp(selectedArmorIdx, 0, 18)];
        drawCycleRow("19-ARMOR KIT", aSpec.name, 14);

        // Bottom Streamlined Action Bar
        float actY = py + ph - 82.0f;
        float halfW = (innerW - 10.0f) * 0.5f;

        ui.fillRect(px + 14.0f, actY, halfW, 32.0f, {0.14f, 0.20f, 0.28f, 1.0f});
        ui.strokeRect(px + 14.0f, actY, halfW, 32.0f, 1.4f, cyan);
        ui.textCenteredShadow(px + 14.0f + halfW * 0.5f, actY + 10.0f, "RANDOMIZE NPC", 1.15f, cyan);
        buttons.push_back({px + 14.0f, actY, halfW, 32.0f, 20, 0});

        char applyBuf[48];
        std::snprintf(applyBuf, sizeof(applyBuf), "ASSIGN TO CREW #%d", applyCrewSlot);
        ui.fillRect(px + 14.0f + halfW + 10.0f, actY, halfW, 32.0f, {0.12f, 0.24f, 0.16f, 1.0f});
        ui.strokeRect(px + 14.0f + halfW + 10.0f, actY, halfW, 32.0f, 1.4f, green);
        ui.textCenteredShadow(px + 14.0f + halfW + 10.0f + halfW * 0.5f, actY + 10.0f, applyBuf, 1.15f, green);
        buttons.push_back({px + 14.0f + halfW + 10.0f, actY, halfW, 32.0f, 21, 0});

        actY += 40.0f;
        ui.fillRect(px + 14.0f, actY, innerW, 32.0f, {0.22f, 0.14f, 0.08f, 0.96f});
        ui.strokeRect(px + 14.0f, actY, innerW, 32.0f, 1.4f, amber);
        ui.textCenteredShadow(px + 14.0f + innerW * 0.5f, actY + 10.0f, "RETURN TO SHIP / CONCOURSE  [N]", 1.15f, amber);
        buttons.push_back({px + 14.0f, actY, innerW, 32.0f, 22, 0});

        ui.flush();
    }

    bool handleClick(float mx, float my, NpcRendererCreator& creator, PlayerState& player, World& world) {
        if (player.mode != PlayerMode::NpcStudio) return false;
        for (const auto& b : buttons) {
            if (mx >= b.x && mx <= b.x + b.w && my >= b.y && my <= b.y + b.h) {
                NpcRecipe& rec = creator.studioRecipe;
                switch (b.action) {
                    case 1: creator.loadStudioPreset(creator.studioPresetIdx + b.arg); break;
                    case 2: {
                        int n = static_cast<int>(NpcOutfitStyle::COUNT);
                        rec.outfit = static_cast<NpcOutfitStyle>(((static_cast<int>(rec.outfit) + b.arg) % n + n) % n);
                        creator.studioDirty = true;
                        break;
                    }
                    case 3: {
                        int n = static_cast<int>(NpcHelmetMode::COUNT);
                        rec.helmet = static_cast<NpcHelmetMode>(((static_cast<int>(rec.helmet) + b.arg) % n + n) % n);
                        creator.studioDirty = true;
                        break;
                    }
                    case 4: {
                        int n = static_cast<int>(NpcBackpackMode::COUNT);
                        rec.backpack = static_cast<NpcBackpackMode>(((static_cast<int>(rec.backpack) + b.arg) % n + n) % n);
                        creator.studioDirty = true;
                        break;
                    }
                    case 5: {
                        int n = static_cast<int>(NpcPropMode::COUNT);
                        rec.prop = static_cast<NpcPropMode>(((static_cast<int>(rec.prop) + b.arg) % n + n) % n);
                        creator.studioDirty = true;
                        break;
                    }
                    case 6: {
                        int n = static_cast<int>(NpcPose::COUNT);
                        rec.pose = static_cast<NpcPose>(((static_cast<int>(rec.pose) + b.arg) % n + n) % n);
                        break;
                    }
                    case 7: rec.skinToneIdx = b.arg; rec.syncPalettes(); creator.studioDirty = true; break;
                    case 8: rec.hairStyle = ((rec.hairStyle + b.arg) % 6 + 6) % 6; creator.studioDirty = true; break;
                    case 9: rec.hairColorIdx = b.arg; rec.syncPalettes(); creator.studioDirty = true; break;
                    case 10: rec.facialHair = ((rec.facialHair + b.arg) % 4 + 4) % 4; creator.studioDirty = true; break;
                    case 11: rec.eyeColorIdx = b.arg; rec.syncPalettes(); creator.studioDirty = true; break;
                    case 12: {
                        static const Vec3 suitSwatches[6] = {
                            {0.72f, 0.33f, 0.14f}, {0.22f, 0.31f, 0.44f}, {0.22f, 0.34f, 0.28f},
                            {0.88f, 0.87f, 0.83f}, {0.58f, 0.48f, 0.24f}, {0.28f, 0.24f, 0.24f}
                        };
                        rec.primaryColor = suitSwatches[clamp(b.arg, 0, 5)];
                        creator.studioDirty = true;
                        break;
                    }
                    case 13:
                        rec.buildSlimness = clamp(rec.buildSlimness + b.arg * 0.20f, 0.05f, 0.95f);
                        rec.heightScale = clamp(rec.heightScale - b.arg * 0.02f, 0.92f, 1.08f);
                        creator.studioDirty = true;
                        break;
                    case 14:
                        selectedArmorIdx = ((selectedArmorIdx + b.arg) % 19 + 19) % 19;
                        rec = NpcRendererCreator::makeFromArmorSet(selectedArmorIdx, rec);
                        creator.studioDirty = true;
                        break;
                    case 20:
                        randSeed = randSeed * 1664525u + 1013904223u;
                        creator.randomizeStudio(randSeed);
                        break;
                    case 21:
                        creator.applyStudioToCrew(applyCrewSlot);
                        world.pushComms("NPC CREATOR", "Assigned " + rec.displayName + " to Port Vesper Crew Slot #" + std::to_string(applyCrewSlot) + "!", {0.32f, 0.94f, 0.56f});
                        applyCrewSlot = (applyCrewSlot % 4) + 1;
                        break;
                    case 22:
                        player.toggleNpcStudio(world);
                        break;
                    case 100:
                        if (b.arg == 1) { player.studioDist = 2.65f; player.studioTargetY = 0.96f; player.studioPitch = 0.04f; player.studioYaw = 0.22f; }
                        else if (b.arg == 2) { player.studioDist = 1.48f; player.studioTargetY = 1.38f; player.studioPitch = 0.03f; player.studioYaw = 0.26f; }
                        else if (b.arg == 3) { player.studioDist = 0.72f; player.studioTargetY = 1.62f; player.studioPitch = 0.02f; player.studioYaw = 0.18f; }
                        else if (b.arg == 4) { player.studioYaw += PIf; }
                        break;
                    default: break;
                }
                return true;
            }
        }
        return false;
    }
};

} // namespace meridian
