#pragma once

#include "../core/math_types.hpp"
#include "../core/noise.hpp"
#include "../sim/gear_fps.hpp"
#include "gl_loader.hpp"
#include "mesh_builder.hpp"
#include "proc_textures.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace meridian {

// ============================================================================
//  PROJECT MERIDIAN — STREAMLINED PHOTOREALISTIC NPC RENDERER & CREATOR
//  Pure C++20 + OpenGL 3.3 Core:
//  - Parametric high-resolution anatomical head/face sculpting (sockets, nose,
//    lips, brow, jaw, ears, wet cornea eyeballs, sculpted eyebrows & hair)
//  - Smooth superellipse multi-ring organic body & clothing lofting
//  - 18-bone hierarchical skeletal rig with real-time breathing, contrapposto,
//    head tracking, and role-specific poses
//  - Layered NASA-punk outfits, 19 canonical armor mappings, clear polycarbonate
//    Fresnel visors (showing real sculpted faces inside!), PLSS packs & props
// ============================================================================

enum class NpcOutfitStyle : int {
    OfficerJacket = 0,
    FlightCoverall = 1,
    TacticalArmor = 2,
    EvaPressureSuit = 3,
    COUNT = 4
};

enum class NpcHelmetMode : int {
    None = 0,
    ClearBubble = 1,
    GoldEva = 2,
    TacticalSealed = 3,
    COUNT = 4
};

enum class NpcBackpackMode : int {
    None = 0,
    ToolRig = 1,
    TacPack = 2,
    PlssEva = 3,
    COUNT = 4
};

enum class NpcPropMode : int {
    None = 0,
    Datapad = 1,
    Welder = 2,
    Carbine = 3,
    Mug = 4,
    COUNT = 5
};

enum class NpcPose : int {
    IdleRelaxed = 0,
    DatapadInspect = 1,
    ArmsCrossed = 2,
    GuardRifle = 3,
    WeldingWork = 4,
    EvaZeroGFloat = 5,
    CommanderReady = 6,
    COUNT = 7
};

enum class NpcBone : int {
    Pelvis = 0,
    SpineLower = 1,
    SpineUpper = 2,
    Neck = 3,
    Head = 4,
    LShoulder = 5,
    LUpperArm = 6,
    LForearm = 7,
    LHand = 8,
    RShoulder = 9,
    RUpperArm = 10,
    RForearm = 11,
    RHand = 12,
    LThigh = 13,
    LShin = 14,
    LFoot = 15,
    RThigh = 16,
    RShin = 17,
    RFoot = 18,
    COUNT = 19
};

struct NpcRecipe {
    std::string displayName = "K. VANCE";
    std::string roleTitle = "CHIEF ENGINEER";
    float heightScale = 1.0f;       // 0.92 .. 1.08 (1.0 = 1.80m)
    float buildSlimness = 0.35f;    // 0.0 = broad athletic masculine, 1.0 = slender feminine/agile
    float jawWidth = 0.55f;         // 0.25 .. 0.85
    float cheekHeight = 0.50f;      // 0.20 .. 0.85

    int skinToneIdx = 2;            // 0..5 Fitzpatrick palette
    Vec3 skinTone = {0.82f, 0.62f, 0.50f};
    int eyeColorIdx = 0;            // 0..4
    Vec3 eyeColor = {0.34f, 0.23f, 0.14f};
    int hairStyle = 1;              // 0=Buzz, 1=OfficerSlick, 2=TiedBun, 3=SpacerCrop, 4=Shaved, 5=SnoopyComms
    int hairColorIdx = 0;           // 0..5
    Vec3 hairColor = {0.14f, 0.11f, 0.09f};
    int facialHair = 1;             // 0=Clean, 1=Stubble, 2=Goatee, 3=FullBeard

    NpcOutfitStyle outfit = NpcOutfitStyle::OfficerJacket;
    NpcHelmetMode helmet = NpcHelmetMode::None;
    NpcBackpackMode backpack = NpcBackpackMode::None;
    NpcPropMode prop = NpcPropMode::Datapad;
    NpcPose pose = NpcPose::DatapadInspect;

    Vec3 primaryColor = {0.72f, 0.32f, 0.14f};
    Vec3 secondaryColor = {0.20f, 0.23f, 0.27f};
    Vec3 accentColor = {0.92f, 0.66f, 0.22f};
    Vec3 visorGlowColor = {0.28f, 0.84f, 1.0f};
    bool hasEarpiece = true;
    float wear = 0.28f;
    float animPhase = 0.0f;

    static Vec3 skinPalette(int idx) {
        static const Vec3 p[6] = {
            {0.93f, 0.77f, 0.67f}, // 0: Fair / Nordic
            {0.88f, 0.69f, 0.56f}, // 1: Warm Peach
            {0.81f, 0.61f, 0.46f}, // 2: Olive / Mediterranean
            {0.68f, 0.47f, 0.34f}, // 3: Golden Tan / Latin / SE Asian
            {0.50f, 0.33f, 0.23f}, // 4: Rich Chestnut
            {0.34f, 0.22f, 0.16f}  // 5: Deep Espresso
        };
        return p[((idx % 6) + 6) % 6];
    }

    static Vec3 hairPalette(int idx) {
        static const Vec3 p[6] = {
            {0.11f, 0.09f, 0.08f}, // 0: Jet Black
            {0.24f, 0.16f, 0.11f}, // 1: Dark Chestnut
            {0.42f, 0.24f, 0.14f}, // 2: Auburn / Copper
            {0.66f, 0.54f, 0.34f}, // 3: Dirty Blonde
            {0.52f, 0.53f, 0.56f}, // 4: Salt & Pepper Steel
            {0.76f, 0.77f, 0.80f}  // 5: Veteran Silver
        };
        return p[((idx % 6) + 6) % 6];
    }

    static Vec3 eyePalette(int idx) {
        static const Vec3 p[5] = {
            {0.36f, 0.22f, 0.12f}, // 0: Warm Brown
            {0.26f, 0.52f, 0.76f}, // 1: Steel Blue
            {0.28f, 0.56f, 0.36f}, // 2: Emerald Hazel
            {0.64f, 0.44f, 0.16f}, // 3: Amber Gold
            {0.44f, 0.50f, 0.56f}  // 4: Slate Grey
        };
        return p[((idx % 5) + 5) % 5];
    }

    void syncPalettes() {
        skinTone = skinPalette(skinToneIdx);
        hairColor = hairPalette(hairColorIdx);
        eyeColor = eyePalette(eyeColorIdx);
    }

    static const char* outfitName(NpcOutfitStyle s) {
        switch (s) {
            case NpcOutfitStyle::OfficerJacket:   return "OFFICER JACKET";
            case NpcOutfitStyle::FlightCoverall:  return "FLIGHT COVERALL";
            case NpcOutfitStyle::TacticalArmor:   return "TACTICAL ARMOR";
            case NpcOutfitStyle::EvaPressureSuit: return "EVA PRESSURE SUIT";
            default: return "SUIT";
        }
    }
    static const char* helmetName(NpcHelmetMode m) {
        switch (m) {
            case NpcHelmetMode::None:           return "BARE HEAD";
            case NpcHelmetMode::ClearBubble:    return "CLEAR POLY VISOR";
            case NpcHelmetMode::GoldEva:        return "24K GOLD EVA VISOR";
            case NpcHelmetMode::TacticalSealed: return "TACTICAL SEALED";
            default: return "NONE";
        }
    }
    static const char* hairStyleName(int h) {
        static const char* n[6] = {"MILITARY FADE", "OFFICER SLICK", "TACTICAL BUN", "SPACER CROP", "BUZZ CUT", "SNOOPY COMMS CAP"};
        return n[((h % 6) + 6) % 6];
    }
    static const char* facialHairName(int f) {
        static const char* n[4] = {"CLEAN SHAVEN", "5-OCLOCK STUBBLE", "TRIMMED GOATEE", "FULL BEARD"};
        return n[((f % 4) + 4) % 4];
    }
    static const char* backpackName(NpcBackpackMode b) {
        switch (b) {
            case NpcBackpackMode::None:    return "NONE";
            case NpcBackpackMode::ToolRig: return "ENGINEERING RIG";
            case NpcBackpackMode::TacPack: return "TACTICAL PACK";
            case NpcBackpackMode::PlssEva: return "PLSS LIFE SUPPORT";
            default: return "NONE";
        }
    }
    static const char* propName(NpcPropMode p) {
        switch (p) {
            case NpcPropMode::None:    return "EMPTY HANDS";
            case NpcPropMode::Datapad: return "M-SLATE DATAPAD";
            case NpcPropMode::Welder:  return "ARC-SEALANT TORCH";
            case NpcPropMode::Carbine: return "MMC VECTOR-0G";
            case NpcPropMode::Mug:     return "CANTINA MUG";
            default: return "NONE";
        }
    }
    static const char* poseName(NpcPose p) {
        switch (p) {
            case NpcPose::IdleRelaxed:    return "RELAXED STANCE";
            case NpcPose::DatapadInspect: return "M-SLATE INSPECT";
            case NpcPose::ArmsCrossed:    return "ARMS CROSSED";
            case NpcPose::GuardRifle:     return "COMBAT READY";
            case NpcPose::WeldingWork:    return "ARC WELDING";
            case NpcPose::EvaZeroGFloat:  return "ZERO-G DRIFT";
            case NpcPose::CommanderReady: return "COMMAND POISE";
            default: return "IDLE";
        }
    }
};

struct BonePartBinding {
    NpcBone bone = NpcBone::Pelvis;
    MeshPart part;
};

struct NpcAsset {
    NpcRecipe recipe;
    std::vector<BonePartBinding> opaqueParts;
    std::vector<BonePartBinding> transparentParts; // Clear polycarbonate helmet domes

    void destroy() {
        auto freeList = [](std::vector<BonePartBinding>& list) {
            for (auto& b : list) {
                if (b.part.vao) gl::fn.DeleteVertexArrays(1, &b.part.vao);
                if (b.part.vbo) gl::fn.DeleteBuffers(1, &b.part.vbo);
                if (b.part.ebo) gl::fn.DeleteBuffers(1, &b.part.ebo);
                b.part.vao = b.part.vbo = b.part.ebo = 0;
            }
            list.clear();
        };
        freeList(opaqueParts);
        freeList(transparentParts);
    }
};

// ============================================================================
//  ORGANIC ANATOMICAL & HARD-SURFACE CHARACTER GEOMETRY BUILDER
// ============================================================================
struct OrganicLoftRing {
    Vec3 center;
    float rx = 0.08f;         // Half-width along X
    float rz = 0.08f;         // Half-depth along Z
    float superExp = 2.0f;    // 2.0 = ellipse, 2.6 = muscular squared, 1.7 = soft diamond
    float frontBulge = 0.0f;  // Extra -Z projection (chest, knee, chin)
    float backBulge = 0.0f;   // Extra +Z projection (glutes, calves, trapezius)
    float creaseAmp = 0.0f;   // Subtle fabric fold / Nomex baffle ripple
    float creaseFreq = 6.0f;
    float vCoord = 0.0f;
    Vec4 color = {1, 1, 1, 0};
};

class NpcMeshSculptor {
public:
    // Recompute smooth area-weighted vertex normals & tangents over a vertex range
    static void recomputeSmoothNormals(RawMeshBuilder& b, size_t vStart, size_t idxStart) {
        for (size_t i = vStart; i < b.verts.size(); ++i) {
            b.verts[i].normal = {0, 0, 0};
            b.verts[i].tangent = {0, 0, 0, 1};
        }
        for (size_t i = idxStart; i + 2 < b.indices.size(); i += 3) {
            uint32_t i0 = b.indices[i], i1 = b.indices[i + 1], i2 = b.indices[i + 2];
            const Vec3& p0 = b.verts[i0].pos;
            const Vec3& p1 = b.verts[i1].pos;
            const Vec3& p2 = b.verts[i2].pos;
            Vec3 e1 = p1 - p0;
            Vec3 e2 = p2 - p0;
            Vec3 fn = e1.cross(e2); // Area-weighted!
            b.verts[i0].normal += fn;
            b.verts[i1].normal += fn;
            b.verts[i2].normal += fn;

            Vec2 duv1 = b.verts[i1].uv - b.verts[i0].uv;
            Vec2 duv2 = b.verts[i2].uv - b.verts[i0].uv;
            float det = duv1.x * duv2.y - duv2.x * duv1.y;
            if (std::fabs(det) > 1e-7f) {
                float inv = 1.0f / det;
                Vec3 tang = (e1 * duv2.y - e2 * duv1.y) * inv;
                b.verts[i0].tangent.x += tang.x; b.verts[i0].tangent.y += tang.y; b.verts[i0].tangent.z += tang.z;
                b.verts[i1].tangent.x += tang.x; b.verts[i1].tangent.y += tang.y; b.verts[i1].tangent.z += tang.z;
                b.verts[i2].tangent.x += tang.x; b.verts[i2].tangent.y += tang.y; b.verts[i2].tangent.z += tang.z;
            }
        }
        for (size_t i = vStart; i < b.verts.size(); ++i) {
            Vec3 n = b.verts[i].normal.lengthSq() > 1e-10f ? b.verts[i].normal.normalized() : Vec3{0, 1, 0};
            b.verts[i].normal = n;
            Vec3 t{b.verts[i].tangent.x, b.verts[i].tangent.y, b.verts[i].tangent.z};
            t = t - n * n.dot(t);
            if (t.lengthSq() > 1e-8f) {
                t = t.normalized();
                b.verts[i].tangent = {t.x, t.y, t.z, 1.0f};
            } else {
                b.verts[i].tangent = RawMeshBuilder::computeTangentForNormal(n);
            }
        }
    }

    // Smooth anatomical multi-ring lofted mesh (limbs, torso, neck, boots, jackets, pressure bellows!)
    static void addOrganicLoft(RawMeshBuilder& b, const std::vector<OrganicLoftRing>& rings,
                               int radialSegs = 22, bool capBottom = true, bool capTop = true,
                               float uRepeat = 1.0f) {
        if (rings.size() < 2) return;
        size_t vStart = b.verts.size();
        size_t idxStart = b.indices.size();
        int cols = radialSegs + 1;

        for (size_t r = 0; r < rings.size(); ++r) {
            const auto& rg = rings[r];
            float pInv = 2.0f / std::max(0.8f, rg.superExp);
            for (int s = 0; s <= radialSegs; ++s) {
                float uFrac = static_cast<float>(s) / radialSegs;
                float ang = uFrac * (2.0f * PIf); // 0 = +X, PI/2 = +Z (back), PI = -X, 3PI/2 = -Z (front)
                float ca = std::cos(ang);
                float sa = std::sin(ang);
                float sx = (ca >= 0.0f ? 1.0f : -1.0f) * std::pow(std::fabs(ca), pInv);
                float sz = (sa >= 0.0f ? 1.0f : -1.0f) * std::pow(std::fabs(sa), pInv);

                float x = sx * rg.rx;
                float z = sz * rg.rz;
                // Anterior (-Z) and posterior (+Z) anatomical fullness
                if (sa < 0.0f) z -= (-sa) * (-sa) * rg.frontBulge;
                else z += sa * sa * rg.backBulge;

                if (rg.creaseAmp > 0.0f) {
                    float rip = 1.0f + rg.creaseAmp * std::sin(ang * rg.creaseFreq + static_cast<float>(r) * 1.15f);
                    x *= rip;
                    z *= rip;
                }

                Vec3 pos = rg.center + Vec3{x, 0.0f, z};
                b.verts.push_back({pos, {0, 1, 0}, {uFrac * uRepeat, rg.vCoord}, {1, 0, 0, 1}, rg.color});
            }
        }

        // Outward-facing side quads (checked: ang increases +X -> +Z, going up rings => CCW outward!)
        for (size_t r = 0; r + 1 < rings.size(); ++r) {
            for (int s = 0; s < radialSegs; ++s) {
                uint32_t a = static_cast<uint32_t>(vStart + r * cols + s);
                uint32_t c = static_cast<uint32_t>(vStart + r * cols + s + 1);
                uint32_t d = static_cast<uint32_t>(vStart + (r + 1) * cols + s + 1);
                uint32_t e = static_cast<uint32_t>(vStart + (r + 1) * cols + s);
                // Ensure outward winding based on vertical direction
                bool goingUp = (rings.back().center.y >= rings.front().center.y);
                if (goingUp) {
                    b.indices.push_back(a); b.indices.push_back(e); b.indices.push_back(d);
                    b.indices.push_back(a); b.indices.push_back(d); b.indices.push_back(c);
                } else {
                    b.indices.push_back(a); b.indices.push_back(d); b.indices.push_back(e);
                    b.indices.push_back(a); b.indices.push_back(c); b.indices.push_back(d);
                }
            }
        }

        if (capBottom) {
            uint32_t centerIdx = static_cast<uint32_t>(b.verts.size());
            const auto& rg = rings.front();
            b.verts.push_back({rg.center, {0, -1, 0}, {0.5f, rg.vCoord}, {1, 0, 0, 1}, rg.color});
            bool goingUp = (rings.back().center.y >= rings.front().center.y);
            for (int s = 0; s < radialSegs; ++s) {
                uint32_t i0 = static_cast<uint32_t>(vStart + s);
                uint32_t i1 = static_cast<uint32_t>(vStart + s + 1);
                if (goingUp) {
                    b.indices.push_back(centerIdx); b.indices.push_back(i0); b.indices.push_back(i1);
                } else {
                    b.indices.push_back(centerIdx); b.indices.push_back(i1); b.indices.push_back(i0);
                }
            }
        }
        if (capTop) {
            uint32_t centerIdx = static_cast<uint32_t>(b.verts.size());
            const auto& rg = rings.back();
            size_t topRow = vStart + (rings.size() - 1) * cols;
            b.verts.push_back({rg.center, {0, 1, 0}, {0.5f, rg.vCoord}, {1, 0, 0, 1}, rg.color});
            bool goingUp = (rings.back().center.y >= rings.front().center.y);
            for (int s = 0; s < radialSegs; ++s) {
                uint32_t i0 = static_cast<uint32_t>(topRow + s);
                uint32_t i1 = static_cast<uint32_t>(topRow + s + 1);
                if (goingUp) {
                    b.indices.push_back(centerIdx); b.indices.push_back(i1); b.indices.push_back(i0);
                } else {
                    b.indices.push_back(centerIdx); b.indices.push_back(i0); b.indices.push_back(i1);
                }
            }
        }

        recomputeSmoothNormals(b, vStart, idxStart);
    }

    // Smooth corrugated pressure-suit accordion bellows along Y between y0 and y1
    static void addAccordionJoint(RawMeshBuilder& b, float y0, float y1, float rMin, float rMax, int ribs = 4) {
        std::vector<OrganicLoftRing> rings;
        int steps = ribs * 4 + 1;
        for (int i = 0; i <= steps; ++i) {
            float t = static_cast<float>(i) / steps;
            float wave = 0.5f - 0.5f * std::cos(t * ribs * (2.0f * PIf));
            float r = lerp(rMin, rMax, wave);
            rings.push_back({{0, lerp(y0, y1, t), 0}, r, r * 0.96f, 2.0f, 0, 0, 0, 0, t * 2.0f});
        }
        addOrganicLoft(b, rings, 18, false, false, 1.5f);
    }

    // High-resolution Parametric Sculpted Human Head & Face (faces -Z, origin at skull/neck pivot)
    // Includes cranium, brow ridge, recessed orbital sockets, eyelids, nasal bridge/tip/nostrils,
    // zygomatic cheekbones, philtrum, sculpted upper/lower lips, jawline, chin, and anatomically shaded vertex tones!
    static void addSculptedHumanHead(RawMeshBuilder& skin, RawMeshBuilder& eyes, RawMeshBuilder& brows,
                                     const NpcRecipe& rec) {
        const int stacks = 64;
        const int slices = 64;
        size_t vStart = skin.verts.size();
        size_t idxStart = skin.indices.size();

        float masc = 1.0f - clamp(rec.buildSlimness, 0.0f, 1.0f); // 1 = masculine, 0 = feminine/slender
        float jawW = lerp(0.84f, 1.08f, rec.jawWidth) * lerp(0.90f, 1.05f, masc);
        float cheekProm = lerp(0.75f, 1.25f, rec.cheekHeight);

        auto gauss = [](float x, float y, float x0, float y0, float sx, float sy) {
            float dx = (x - x0) / sx;
            float dy = (y - y0) / sy;
            return std::exp(-0.5f * (dx * dx + dy * dy));
        };

        const Vec3 headCenter{0.0f, 0.116f, 0.006f};

        for (int i = 0; i <= stacks; ++i) {
            float v = static_cast<float>(i) / stacks;
            float phi = v * PIf;
            float sp = std::sin(phi);
            float cp = std::cos(phi);

            for (int j = 0; j <= slices; ++j) {
                float u = static_cast<float>(j) / slices;
                float theta = (u - 0.5f) * (2.0f * PIf);
                float st = std::sin(theta);
                float ct = std::cos(theta);

                float yNorm = cp;
                float jawTaper = (yNorm < 0.0f) ? lerp(1.0f, 0.56f * jawW, clamp(-yNorm * 1.10f, 0.0f, 1.0f)) : 1.0f;
                float templePinch = 1.0f - 0.055f * gauss(std::fabs(theta), yNorm, 1.08f, 0.28f, 0.34f, 0.28f);

                float rx = 0.0805f * jawTaper * templePinch * lerp(0.95f, 1.05f, masc);
                float ry = 0.1135f;
                float rz = 0.0965f;

                float occiput = (ct < 0.0f) ? (1.0f + 0.075f * (-ct) * smoothstep(-0.35f, 0.35f, yNorm)) : 1.0f;
                float x = rx * sp * st;
                float y = ry * cp;
                float z = -rz * sp * ct * occiput;

                float frontMask = smoothstep(-0.15f, 0.55f, ct);
                if (frontMask > 0.001f) {
                    float ax = std::fabs(x);
                    float brow = gauss(ax, y, 0.025f, 0.030f, 0.025f, 0.0095f) * (0.0065f + 0.0045f * masc);
                    float glabella = gauss(ax, y, 0.0f, 0.027f, 0.012f, 0.0095f) * (0.0042f + 0.0025f * masc);

                    // Sculpted orbital cavity + organic almond upper/lower eyelid hoods directly in the 64x64 mesh!
                    float socket = gauss(ax, y, 0.0305f, 0.0105f, 0.0155f, 0.0120f) * 0.0175f;
                    float upperLid = gauss(ax, y, 0.0305f, 0.0182f, 0.0145f, 0.0048f) * 0.0105f;
                    float lowerLid = gauss(ax, y, 0.0305f, 0.0028f, 0.0130f, 0.0042f) * 0.0068f;

                    // Defined anatomical nose
                    float noseBridge = gauss(ax, y, 0.0f, 0.009f, 0.0085f, 0.019f) * 0.0185f;
                    float noseTip = gauss(ax, y, 0.0f, -0.0155f, 0.0098f, 0.0098f) * 0.0235f;
                    float noseWings = gauss(ax, y, 0.0128f, -0.0188f, 0.0068f, 0.0062f) * 0.0115f;
                    float nostrilPit = gauss(ax, y, 0.0072f, -0.0248f, 0.0042f, 0.0032f) * 0.0085f;

                    // Cheekbones & buccal contour
                    float cheekBone = gauss(ax, y, 0.044f, -0.004f, 0.020f, 0.015f) * (0.0095f * cheekProm);
                    float cheekHollow = gauss(ax, y, 0.041f, -0.035f, 0.017f, 0.016f) * (0.0050f + 0.0022f * masc);

                    // Philtrum & Cupid's bow sculpted lips
                    float philtrum = gauss(ax, y, 0.0f, -0.031f, 0.0048f, 0.0068f) * 0.0032f;
                    float mouthMound = gauss(ax, y, 0.0f, -0.046f, 0.025f, 0.015f) * 0.0088f;
                    float lipWidth = 0.0188f;
                    float cupidDip = 1.0f - 0.30f * gauss(ax, y, 0.0f, -0.0415f, 0.0042f, 0.0048f);
                    float upperLip = gauss(ax, y, 0.0f, -0.0415f, lipWidth, 0.0042f) * 0.0084f * cupidDip;
                    float mouthLine = gauss(ax, y, 0.0f, -0.0468f, lipWidth * 1.05f, 0.0020f) * 0.0078f;
                    float lowerLip = gauss(ax, y, 0.0f, -0.0520f, lipWidth * 0.88f, 0.0048f) * 0.0088f;
                    float lipCreaseBelow = gauss(ax, y, 0.0f, -0.0625f, 0.016f, 0.0055f) * 0.0054f;

                    float chin = gauss(ax, y, 0.0f, -0.080f, 0.019f + 0.004f * masc, 0.014f) * (0.0125f + 0.0048f * masc);
                    float jawCorner = gauss(ax, y, 0.054f, -0.056f, 0.016f, 0.018f) * (0.0058f + 0.0065f * masc);

                    float dFwd = (brow + glabella - socket + upperLid + lowerLid +
                                  noseBridge + noseTip + noseWings - nostrilPit +
                                  cheekBone - cheekHollow - philtrum + mouthMound +
                                  upperLip - mouthLine + lowerLip - lipCreaseBelow + chin) * frontMask;
                    z -= dFwd;
                    x += (x >= 0.0f ? 1.0f : -1.0f) * (cheekBone * 0.55f + jawCorner) * frontMask;
                }

                Vec3 vTint{1.0f, 1.0f, 1.0f};
                if (frontMask > 0.05f) {
                    float ax = std::fabs(x);
                    float lipMask = clamp(gauss(ax, y, 0.0f, -0.0418f, 0.0165f, 0.0044f) +
                                          gauss(ax, y, 0.0f, -0.0518f, 0.0150f, 0.0048f), 0.0f, 1.0f) * frontMask;
                    vTint = lerp(vTint, Vec3{0.84f, 0.54f, 0.52f}, lipMask * 0.65f);

                    float darkCrease = clamp(gauss(ax, y, 0.0f, -0.0468f, 0.019f, 0.0018f) * 0.58f +
                                             gauss(ax, y, 0.0072f, -0.0248f, 0.0044f, 0.0034f) * 0.72f +
                                             gauss(ax, y, 0.0305f, 0.0145f, 0.0145f, 0.0075f) * 0.24f, 0.0f, 0.78f) * frontMask;
                    vTint *= (1.0f - darkCrease);

                    float blush = clamp(gauss(ax, y, 0.040f, -0.005f, 0.022f, 0.018f) * 0.45f +
                                        gauss(ax, y, 0.0f, -0.015f, 0.012f, 0.010f) * 0.35f, 0.0f, 1.0f) * frontMask;
                    vTint.x *= (1.0f + 0.04f * blush);
                    vTint.y *= (1.0f - 0.035f * blush);
                    vTint.z *= (1.0f - 0.045f * blush);

                    if (rec.facialHair >= 1 && y < -0.026f) {
                        float jawZone = smoothstep(-0.026f, -0.036f, y) * (1.0f - smoothstep(0.056f, 0.072f, ax));
                        float mouthCut = 1.0f - clamp(lipMask * 1.25f, 0.0f, 1.0f);
                        float stub = jawZone * mouthCut * (rec.facialHair == 1 ? 0.26f : 0.36f);
                        vTint = lerp(vTint, Vec3{0.56f, 0.54f, 0.53f}, stub);
                    }
                }
                if (y < -0.088f) vTint *= lerp(1.0f, 0.76f, smoothstep(-0.088f, -0.112f, y));

                Vec3 pos = headCenter + Vec3{x, y, z};
                skin.verts.push_back({pos, {0, 1, 0}, {u * 2.0f, v * 2.0f}, {1, 0, 0, 1}, {vTint.x, vTint.y, vTint.z, 0.0f}});
            }
        }

        int cols = slices + 1;
        for (int i = 0; i < stacks; ++i) {
            for (int j = 0; j < slices; ++j) {
                uint32_t a = static_cast<uint32_t>(vStart + i * cols + j);
                uint32_t c = static_cast<uint32_t>(vStart + i * cols + j + 1);
                uint32_t d = static_cast<uint32_t>(vStart + (i + 1) * cols + j + 1);
                uint32_t e = static_cast<uint32_t>(vStart + (i + 1) * cols + j);
                skin.indices.push_back(a); skin.indices.push_back(c); skin.indices.push_back(d);
                skin.indices.push_back(a); skin.indices.push_back(d); skin.indices.push_back(e);
            }
        }
        recomputeSmoothNormals(skin, vStart, idxStart);

        // Sculpted Left & Right Anatomical Ears
        for (float sx : {-1.0f, 1.0f}) {
            std::vector<OrganicLoftRing> ear = {
                {headCenter + Vec3{sx * 0.078f, -0.018f, 0.008f}, 0.006f, 0.009f, 2.0f, 0, 0, 0, 0, 0.0f, {1.02f, 0.92f, 0.90f, 0}},
                {headCenter + Vec3{sx * 0.084f, -0.004f, 0.011f}, 0.008f, 0.014f, 2.0f, 0, 0.004f, 0, 0, 0.35f, {1.03f, 0.90f, 0.88f, 0}},
                {headCenter + Vec3{sx * 0.085f,  0.014f, 0.014f}, 0.009f, 0.016f, 2.0f, 0, 0.005f, 0, 0, 0.70f, {1.02f, 0.91f, 0.89f, 0}},
                {headCenter + Vec3{sx * 0.078f,  0.028f, 0.010f}, 0.006f, 0.011f, 2.0f, 0, 0, 0, 0, 1.0f, {1.0f, 0.94f, 0.92f, 0}},
            };
            addOrganicLoft(skin, ear, 12, true, true, 0.5f);
        }

        // Photorealistic Wet Cornea Eyeballs recessed cleanly inside the 64x64 sculpted eyelids!
        for (float sx : {-1.0f, 1.0f}) {
            Vec3 eyeCenter = headCenter + Vec3{sx * 0.0305f, 0.0105f, -0.0758f};
            float eyeR = 0.0118f;
            size_t ev0 = eyes.verts.size();
            size_t ei0 = eyes.indices.size();
            int eStacks = 14, eSlices = 20;
            for (int i = 0; i <= eStacks; ++i) {
                float p = static_cast<float>(i) / eStacks * PIf;
                float sp = std::sin(p), cp = std::cos(p);
                for (int j = 0; j <= eSlices; ++j) {
                    float a = static_cast<float>(j) / eSlices * (2.0f * PIf);
                    Vec3 dir{sp * std::cos(a), sp * std::sin(a), -cp};
                    float rUV = clamp((p / PIf) * 0.92f, 0.0f, 0.50f);
                    Vec2 uv{0.5f + rUV * std::cos(a), 0.5f + rUV * std::sin(a)};
                    Vec3 pos = eyeCenter + dir * eyeR;
                    eyes.verts.push_back({pos, dir, uv, RawMeshBuilder::computeTangentForNormal(dir), {1, 1, 1, 0}});
                }
            }
            int ec = eSlices + 1;
            for (int i = 0; i < eStacks; ++i) {
                for (int j = 0; j < eSlices; ++j) {
                    uint32_t a = static_cast<uint32_t>(ev0 + i * ec + j);
                    uint32_t c = static_cast<uint32_t>(ev0 + i * ec + j + 1);
                    uint32_t d = static_cast<uint32_t>(ev0 + (i + 1) * ec + j + 1);
                    uint32_t e = static_cast<uint32_t>(ev0 + (i + 1) * ec + j);
                    eyes.indices.push_back(a); eyes.indices.push_back(c); eyes.indices.push_back(d);
                    eyes.indices.push_back(a); eyes.indices.push_back(d); eyes.indices.push_back(e);
                }
            }
            recomputeSmoothNormals(eyes, ev0, ei0);

            // Sculpted Curved Eyebrows (HumanHair material)
            float browThick = 0.0036f + 0.0014f * masc;
            for (int seg = 0; seg < 5; ++seg) {
                float t0 = static_cast<float>(seg) / 5.0f;
                float t1 = static_cast<float>(seg + 1) / 5.0f;
                auto bPt = [&](float t) {
                    float bx = sx * lerp(0.0115f, 0.0505f, t);
                    float arch = std::sin(t * PIf) * (0.0038f + 0.0018f * (1.0f - masc));
                    float by = 0.0242f + arch - t * 0.0018f;
                    float bz = -0.0915f + t * t * 0.0165f;
                    return headCenter + Vec3{bx, by, bz};
                };
                float r0 = browThick * (1.0f - 0.42f * t0);
                float r1 = browThick * (1.0f - 0.42f * t1);
                brows.addCylinder(bPt(t0), bPt(t1), r0, r1, 8, true, {0.68f, 0.66f, 0.64f, 0});
            }
            // Ultra-fine dark upper lash line tucked right into the sculpted eyelid crease
            for (int seg = 0; seg < 4; ++seg) {
                float t0 = static_cast<float>(seg) / 4.0f;
                float t1 = static_cast<float>(seg + 1) / 4.0f;
                auto lPt = [&](float t) {
                    float lx = sx * lerp(0.0195f, 0.0420f, t);
                    float ly = 0.0138f + std::sin(t * PIf) * 0.0034f;
                    float lz = -0.0865f + (t - 0.5f) * (t - 0.5f) * 0.015f;
                    return headCenter + Vec3{lx, ly, lz};
                };
                brows.addCylinder(lPt(t0), lPt(t1), 0.0013f, 0.0011f, 6, true, {0.18f, 0.16f, 0.15f, 0});
            }
        }
    }

    // Sculpted Hairstyles + Facial Hair (Anisotropic HumanHair material)
    static void addSculptedHairAndBeard(RawMeshBuilder& hair, RawMeshBuilder& liner, const NpcRecipe& rec) {
        const Vec3 hc{0.0f, 0.116f, 0.006f};
        bool underHelmet = (rec.helmet == NpcHelmetMode::ClearBubble || rec.helmet == NpcHelmetMode::GoldEva);
        int style = underHelmet ? 5 : rec.hairStyle;

        if (style == 5) {
            // NASA Thermal "Snoopy" Comms Cap (quilted dark fabric skullcap + side earcups + boom mic)
            size_t v0 = liner.verts.size(), i0 = liner.indices.size();
            int stacks = 18, slices = 28;
            for (int i = 0; i <= stacks; ++i) {
                float v = static_cast<float>(i) / stacks;
                float phi = v * PIf * 0.68f;
                float sp = std::sin(phi), cp = std::cos(phi);
                for (int j = 0; j <= slices; ++j) {
                    float u = static_cast<float>(j) / slices;
                    float th = (u - 0.5f) * (2.0f * PIf);
                    // Cut out face opening in front (-Z)
                    float frontCut = smoothstep(0.30f, 0.85f, std::cos(th)) * smoothstep(0.18f, 0.55f, v);
                    float r = 0.084f;
                    float y = hc.y + cp * 0.118f + frontCut * 0.032f;
                    float x = sp * std::sin(th) * r;
                    float z = hc.z - sp * std::cos(th) * 0.104f + frontCut * 0.028f;
                    liner.verts.push_back({{x, y, z}, {0, 1, 0}, {u * 2.0f, v * 2.0f}, {1, 0, 0, 1}, {1, 1, 1, 0}});
                }
            }
            int cols = slices + 1;
            for (int i = 0; i < stacks; ++i) {
                for (int j = 0; j < slices; ++j) {
                    uint32_t a = static_cast<uint32_t>(v0 + i * cols + j);
                    uint32_t c = static_cast<uint32_t>(v0 + i * cols + j + 1);
                    uint32_t d = static_cast<uint32_t>(v0 + (i + 1) * cols + j + 1);
                    uint32_t e = static_cast<uint32_t>(v0 + (i + 1) * cols + j);
                    liner.indices.push_back(a); liner.indices.push_back(c); liner.indices.push_back(d);
                    liner.indices.push_back(a); liner.indices.push_back(d); liner.indices.push_back(e);
                }
            }
            recomputeSmoothNormals(liner, v0, i0);
            // Dual comm earcups & chin strap
            for (float sx : {-1.0f, 1.0f}) {
                liner.addCylinder(hc + Vec3{sx * 0.078f, 0.008f, 0.010f}, hc + Vec3{sx * 0.098f, 0.008f, 0.010f}, 0.028f, 0.024f, 14);
            }
            // Boom microphone curving near cheek
            liner.addCylinder(hc + Vec3{-0.088f, -0.004f, -0.002f}, hc + Vec3{-0.064f, -0.038f, -0.072f}, 0.004f, 0.0035f, 8);
            liner.addCylinder(hc + Vec3{-0.064f, -0.038f, -0.072f}, hc + Vec3{-0.026f, -0.044f, -0.098f}, 0.0035f, 0.0055f, 8);
            return;
        }

        // Sculpted Cranial Hair Cap (height & flow shaped by style 0..4!)
        if (style != 4) {
            size_t v0 = hair.verts.size(), i0 = hair.indices.size();
            int stacks = 22, slices = 34;
            float volTop = (style == 0) ? 0.012f : ((style == 1) ? 0.020f : ((style == 2) ? 0.014f : 0.024f));
            float volSide = (style == 0) ? 0.005f : ((style == 1) ? 0.012f : ((style == 2) ? 0.010f : 0.016f));
            float napeReach = (style == 0) ? 0.62f : ((style == 1) ? 0.72f : ((style == 2) ? 0.70f : 0.76f));

            for (int i = 0; i <= stacks; ++i) {
                float v = static_cast<float>(i) / stacks; // 0 = crown, 1 = hairline/nape
                for (int j = 0; j <= slices; ++j) {
                    float u = static_cast<float>(j) / slices;
                    float th = (u - 0.5f) * (2.0f * PIf); // 0 = front forehead
                    float ct = std::cos(th);
                    float st = std::sin(th);

                    // Hairline rides high over forehead (phi ~ 0.34*PI) and dips low down the back nape (phi ~ napeReach*PI)
                    float frontFactor = smoothstep(-0.20f, 0.80f, ct);
                    float maxPhi = lerp(napeReach * PIf, (style == 3 ? 0.38f : 0.33f) * PIf, frontFactor);
                    // Sideburn temple tabs
                    float sideTab = std::exp(-std::pow((std::fabs(th) - 1.25f) * 3.2f, 2.0f)) * 0.14f * PIf;
                    float phi = v * (maxPhi + sideTab);

                    float sp = std::sin(phi), cp = std::cos(phi);
                    // Natural sculpted lock ridges along hair flow
                    float lockWave = std::sin(th * 14.0f + v * 3.5f) * 0.0024f + std::sin(th * 23.0f - v * 2.0f) * 0.0014f;
                    float edgeTaper = 1.0f - smoothstep(0.82f, 1.0f, v) * 0.65f;
                    float topLift = smoothstep(0.15f, 0.85f, cp) * volTop;
                    float sideLift = sp * volSide;
                    // Swept-back wave for Officer Slick (style 1) or Asymmetric Fringe for Spacer Crop (style 3)
                    float styleBump = 0.0f;
                    if (style == 1) styleBump = smoothstep(0.2f, 0.9f, ct) * smoothstep(0.25f, 0.75f, cp) * 0.011f;
                    if (style == 3) styleBump = (0.5f + 0.5f * std::sin(th * 7.0f + 1.1f)) * smoothstep(0.15f, 0.8f, v) * 0.010f;

                    float rx = 0.080f + (sideLift + lockWave + styleBump * 0.5f) * edgeTaper;
                    float ry = 0.114f + (topLift + styleBump) * edgeTaper;
                    float rz = 0.098f + (sideLift * 0.9f + lockWave + styleBump * 0.6f) * edgeTaper;

                    Vec3 pos = hc + Vec3{rx * sp * st, ry * cp, -rz * sp * ct * (ct < 0.0f ? 1.07f : 1.0f)};
                    hair.verts.push_back({pos, {0, 1, 0}, {u * 3.0f, v * 2.0f}, {1, 0, 0, 1}, {1, 1, 1, 0}});
                }
            }
            int cols = slices + 1;
            for (int i = 0; i < stacks; ++i) {
                for (int j = 0; j < slices; ++j) {
                    uint32_t a = static_cast<uint32_t>(v0 + i * cols + j);
                    uint32_t c = static_cast<uint32_t>(v0 + i * cols + j + 1);
                    uint32_t d = static_cast<uint32_t>(v0 + (i + 1) * cols + j + 1);
                    uint32_t e = static_cast<uint32_t>(v0 + (i + 1) * cols + j);
                    hair.indices.push_back(a); hair.indices.push_back(c); hair.indices.push_back(d);
                    hair.indices.push_back(a); hair.indices.push_back(d); hair.indices.push_back(e);
                }
            }
            recomputeSmoothNormals(hair, v0, i0);

            // Style 2: Sculpted Tactical Tied-Back Bun at back of head (+Z)
            if (style == 2) {
                std::vector<OrganicLoftRing> bun = {
                    {hc + Vec3{0, 0.025f, 0.100f}, 0.024f, 0.022f, 2.0f, 0, 0, 0.04f, 8.0f, 0.0f},
                    {hc + Vec3{0, 0.032f, 0.125f}, 0.036f, 0.034f, 2.0f, 0, 0.012f, 0.05f, 10.0f, 0.5f},
                    {hc + Vec3{0, 0.024f, 0.148f}, 0.022f, 0.020f, 2.0f, 0, 0.008f, 0.04f, 8.0f, 1.0f}
                };
                addOrganicLoft(hair, bun, 18, true, true, 2.0f);
            }
        }

        // Sculpted 3D Facial Hair (Goatee = 2, Full Tactical Beard = 3)
        if (rec.facialHair == 2 || rec.facialHair == 3) {
            bool full = (rec.facialHair == 3);
            std::vector<OrganicLoftRing> beard = {
                {hc + Vec3{0, -0.095f, -0.056f}, full ? 0.042f : 0.024f, full ? 0.036f : 0.024f, 2.1f, 0.010f, 0, 0.05f, 10.0f, 0.0f},
                {hc + Vec3{0, -0.072f, -0.060f}, full ? 0.056f : 0.029f, full ? 0.044f : 0.028f, 2.1f, 0.014f, 0, 0.05f, 12.0f, 0.5f},
                {hc + Vec3{0, -0.052f, -0.056f}, full ? 0.060f : 0.026f, full ? 0.040f : 0.020f, 2.0f, 0.006f, 0, 0.04f, 10.0f, 1.0f}
            };
            addOrganicLoft(hair, beard, 18, true, false, 2.0f);
            // Mustache arch over upper lip
            for (float sx : {-1.0f, 1.0f}) {
                hair.addCylinder(hc + Vec3{0.0f, -0.036f, -0.094f}, hc + Vec3{sx * 0.023f, -0.043f, -0.084f}, 0.0055f, 0.0042f, 8, true);
            }
        }
    }

    // Build all 19 bones of a photorealistic NPC according to NpcRecipe!
    static NpcAsset buildNpcAsset(const NpcRecipe& rawRec) {
        NpcAsset asset;
        asset.recipe = rawRec;
        const NpcRecipe& rec = asset.recipe;

        float slim = clamp(rec.buildSlimness, 0.0f, 1.0f);
        float shW = lerp(1.06f, 0.88f, slim);   // Shoulder/chest breadth
        float waistW = lerp(1.00f, 0.84f, slim);
        float hipW = lerp(0.96f, 1.04f, slim);
        float limbScale = lerp(1.05f, 0.90f, slim);
        bool isEva = (rec.outfit == NpcOutfitStyle::EvaPressureSuit);
        bool isTac = (rec.outfit == NpcOutfitStyle::TacticalArmor);
        bool isJacket = (rec.outfit == NpcOutfitStyle::OfficerJacket);
        bool bareHands = (rec.helmet == NpcHelmetMode::None && !isEva && !isTac);

        MaterialId suitMat = isEva ? MaterialId::QuiltedNomex : MaterialId::BallisticFabric;
        Vec3 suitCol = rec.primaryColor;
        Vec3 secCol = rec.secondaryColor;
        Vec3 accCol = rec.accentColor;

        auto emitPart = [&](NpcBone bone, RawMeshBuilder& b, MaterialId mat, const Vec3& tint,
                            float rough = 1.0f, float metal = 1.0f, float normStr = 1.0f,
                            const Vec3& emCol = {0, 0, 0}, float emBoost = 1.0f, float uvSc = 1.0f,
                            int flags = 0, bool isTransparent = false) {
            if (b.indices.empty()) return;
            MeshPart p = b.upload(mat, tint, rough, metal, normStr, emCol, emBoost, uvSc, false, false, -1, 0, flags);
            if (isTransparent) asset.transparentParts.push_back({bone, p});
            else asset.opaqueParts.push_back({bone, p});
        };

        // ==================== 1. PELVIS & HIPS ====================
        {
            RawMeshBuilder cloth, belt, buckle;
            float bulk = isEva ? 1.18f : (isTac ? 1.08f : 1.0f);
            std::vector<OrganicLoftRing> pelv = {
                {{0, -0.08f, 0.005f}, 0.158f * hipW * bulk, 0.112f * bulk, 2.2f, 0.012f, 0.024f, 0.015f, 6, 0.0f},
                {{0,  0.00f, 0.002f}, 0.172f * hipW * bulk, 0.118f * bulk, 2.2f, 0.010f, 0.026f, 0.012f, 6, 0.5f},
                {{0,  0.09f, 0.000f}, 0.160f * waistW * bulk, 0.108f * bulk, 2.3f, 0.008f, 0.012f, 0.010f, 6, 1.0f}
            };
            addOrganicLoft(cloth, pelv, 22, true, true, 1.5f);

            // Structured tactical/utility belt + side pouches + anodized buckle
            std::vector<OrganicLoftRing> beltRings = {
                {{0, 0.045f, 0}, 0.174f * waistW * bulk, 0.120f * bulk, 2.4f, 0.010f, 0.014f, 0, 0, 0.0f},
                {{0, 0.095f, 0}, 0.172f * waistW * bulk, 0.118f * bulk, 2.4f, 0.010f, 0.014f, 0, 0, 1.0f}
            };
            addOrganicLoft(belt, beltRings, 22, true, true, 2.0f);
            buckle.addChamferedBox({0.0f, 0.070f, -0.124f * bulk}, {0.036f, 0.026f, 0.014f}, 0.005f);
            for (float sx : {-1.0f, 1.0f}) {
                belt.addChamferedBox({sx * 0.168f * hipW * bulk, 0.055f, -0.025f}, {0.028f, 0.048f, 0.042f}, 0.008f);
                if (isTac || isEva) {
                    belt.addChamferedBox({sx * 0.145f * hipW * bulk, 0.050f, 0.065f}, {0.032f, 0.045f, 0.034f}, 0.008f);
                }
            }
            // Jacket lower coattail / hem flare
            if (isJacket) {
                std::vector<OrganicLoftRing> hem = {
                    {{0, -0.04f, 0.002f}, 0.184f * hipW, 0.128f, 2.3f, 0.010f, 0.022f, 0.015f, 8, 0.0f},
                    {{0,  0.09f, 0.000f}, 0.174f * waistW, 0.118f, 2.3f, 0.008f, 0.014f, 0.010f, 8, 1.0f}
                };
                addOrganicLoft(cloth, hem, 22, false, false, 1.6f);
            }

            emitPart(NpcBone::Pelvis, cloth, suitMat, isJacket ? secCol : suitCol, 0.92f, 0.25f, 1.0f, {0, 0, 0}, 1.0f, 1.4f, 4);
            emitPart(NpcBone::Pelvis, belt, MaterialId::DarkComposite, {0.36f, 0.37f, 0.40f}, 0.72f, 0.55f, 0.9f);
            emitPart(NpcBone::Pelvis, buckle, MaterialId::TitaniumTruss, accCol, 0.38f, 0.92f, 0.7f);
        }

        // ==================== 2. SPINE LOWER & UPPER (TORSO, JACKET/ARMOR/HUT & DCM) ====================
        {
            RawMeshBuilder torsoCloth, innerShirt, armor, trim, glow;
            float bulk = isEva ? 1.18f : (isTac ? 1.08f : 1.02f);

            // Lower Spine (abdominal waist taper)
            std::vector<OrganicLoftRing> absRings = {
                {{0, 0.00f, 0.000f}, 0.156f * waistW * bulk, 0.106f * bulk, 2.3f, 0.008f, 0.012f, 0.012f, 7, 0.0f},
                {{0, 0.11f, -0.004f}, 0.164f * waistW * bulk, 0.112f * bulk, 2.3f, 0.014f, 0.012f, 0.015f, 7, 0.6f},
                {{0, 0.20f, -0.005f}, 0.184f * shW * bulk, 0.124f * bulk, 2.4f, 0.022f, 0.016f, 0.014f, 7, 1.0f}
            };
            addOrganicLoft(torsoCloth, absRings, 24, true, true, 1.8f);
            emitPart(NpcBone::SpineLower, torsoCloth, suitMat, suitCol, 0.92f, 0.25f, 1.05f, {0, 0, 0}, 1.0f, 1.5f, 4);

            // Upper Spine (ribcage, pectorals, trapezius, collar, armor plates, or EVA HUT + DCM!)
            torsoCloth.clear();
            std::vector<OrganicLoftRing> chestRings = {
                {{0, 0.00f, -0.004f}, 0.182f * shW * bulk, 0.124f * bulk, 2.4f, 0.020f, 0.016f, 0.014f, 8, 0.0f},
                {{0, 0.11f, -0.006f}, 0.208f * shW * bulk, 0.134f * bulk, 2.5f, 0.030f * lerp(1.0f, 1.15f, slim), 0.022f, 0.014f, 8, 0.5f},
                {{0, 0.22f, -0.002f}, 0.218f * shW * bulk, 0.122f * bulk, 2.6f, 0.018f, 0.024f, 0.010f, 8, 0.85f},
                {{0, 0.28f,  0.006f}, 0.132f * shW * bulk, 0.092f * bulk, 2.1f, 0.005f, 0.012f, 0.008f, 6, 1.0f}
            };
            addOrganicLoft(torsoCloth, chestRings, 26, true, true, 2.0f);

            // Tailored High-Collar Spacer Jacket / Flight Coverall (no chunky floating blocks!)
            if (isJacket || rec.outfit == NpcOutfitStyle::FlightCoverall) {
                // Dark ribbed thermal turtleneck collar rising smoothly around neck base
                std::vector<OrganicLoftRing> collar = {
                    {{0, 0.245f, 0.006f}, 0.118f * shW, 0.095f, 2.2f, 0.008f, 0.010f, 0, 0, 0.0f},
                    {{0, 0.295f, 0.008f}, 0.086f, 0.082f, 2.1f, 0.002f, 0.008f, 0, 0, 0.6f},
                    {{0, 0.332f, 0.010f}, 0.076f, 0.074f, 2.0f, -0.004f, 0.008f, 0, 0, 1.0f}
                };
                addOrganicLoft(innerShirt, collar, 22, false, true, 1.6f);
                // Structured stand-up outer jacket collar framing the dark inner turtleneck
                std::vector<OrganicLoftRing> outerCollar = {
                    {{0, 0.258f, 0.008f}, 0.128f * shW, 0.104f, 2.2f, 0.006f, 0.012f, 0, 0, 0.0f},
                    {{0, 0.312f, 0.014f}, 0.102f, 0.094f, 2.1f, -0.010f, 0.014f, 0, 0, 1.0f}
                };
                addOrganicLoft(torsoCloth, outerCollar, 22, false, true, 1.4f);
                // Sleek contoured shoulder epaulettes, metallic center zipper & rank bar
                for (float sx : {-1.0f, 1.0f}) {
                    trim.addChamferedBox({sx * 0.148f * shW, 0.260f, 0.002f}, {0.052f, 0.011f, 0.024f}, 0.004f, Quat::fromEuler(0, 0, -sx * 0.24f));
                }
                trim.addChamferedBox({0.0f, 0.115f, -0.144f * bulk}, {0.008f, 0.145f, 0.006f}, 0.002f);
                armor.addChamferedBox({0.088f * shW, 0.175f, -0.146f}, {0.032f, 0.010f, 0.006f}, 0.002f);
                if (rec.outfit == NpcOutfitStyle::FlightCoverall) {
                    for (float sx : {-1.0f, 1.0f}) {
                        trim.addChamferedBox({sx * 0.096f * shW, 0.12f, -0.146f}, {0.019f, 0.148f, 0.008f}, 0.003f);
                        trim.addChamferedBox({sx * 0.096f * shW, 0.12f,  0.132f}, {0.019f, 0.148f, 0.008f}, 0.003f);
                    }
                    trim.addChamferedBox({0.0f, 0.11f, -0.150f}, {0.110f * shW, 0.016f, 0.008f}, 0.003f);
                }
            }

            // Tactical Ceramic Armor Breastplate + Sternum MOLLE + Shoulder Harness
            if (isTac) {
                armor.addChamferedBox({0.0f, 0.145f, -0.142f * bulk}, {0.155f * shW, 0.128f, 0.032f}, 0.014f, Quat::fromEuler(-0.08f, 0, 0));
                armor.addChamferedBox({0.0f, 0.025f, -0.134f * bulk}, {0.122f * shW, 0.056f, 0.026f}, 0.010f);
                armor.addChamferedBox({0.0f, 0.140f,  0.138f * bulk}, {0.148f * shW, 0.125f, 0.028f}, 0.014f);
                for (float sx : {-1.0f, 1.0f}) {
                    armor.addChamferedBox({sx * 0.112f * shW, 0.258f, 0.0f}, {0.044f, 0.024f, 0.115f}, 0.008f);
                    trim.addChamferedBox({sx * 0.072f * shW, 0.055f, -0.165f * bulk}, {0.030f, 0.042f, 0.020f}, 0.005f);
                }
                glow.addBox({0.0f, 0.215f, -0.172f * bulk}, {0.042f, 0.008f, 0.005f}, Quat::identity(), {rec.visorGlowColor.x, rec.visorGlowColor.y, rec.visorGlowColor.z, 1.0f});
            }

            // EVA Hard Upper Torso (HUT) + Detailed NASA Chest DCM + Machined Titanium Neck Ring
            if (isEva || rec.helmet == NpcHelmetMode::ClearBubble || rec.helmet == NpcHelmetMode::GoldEva) {
                // Sleek machined titanium helmet locking collar (not chunky rubber rings!)
                trim.addTorus({0.0f, 0.284f, 0.006f}, {0, 1, 0}, 0.124f, 0.012f, 28, 10);
                if (isEva) {
                    // Multi-layer NASA-punk Chest DCM (recessed bezel, anodized valves, switches & OLED telemetry)
                    armor.addChamferedBox({0.0f, 0.155f, -0.164f}, {0.104f, 0.082f, 0.038f}, 0.012f);
                    trim.addChamferedBox({0.0f, 0.175f, -0.198f}, {0.078f, 0.030f, 0.010f}, 0.003f);
                    trim.addCylinder({-0.064f, 0.118f, -0.196f}, {-0.064f, 0.118f, -0.222f}, 0.015f, 0.013f, 12);
                    trim.addCylinder({ 0.064f, 0.118f, -0.196f}, { 0.064f, 0.118f, -0.222f}, 0.015f, 0.013f, 12);
                    for (int sw = -1; sw <= 1; ++sw) {
                        trim.addChamferedBox({sw * 0.022f, 0.125f, -0.204f}, {0.005f, 0.012f, 0.009f}, 0.001f);
                    }
                    glow.addBox({0.0f, 0.180f, -0.209f}, {0.060f, 0.014f, 0.003f}, Quat::identity(), {1.0f, 0.68f, 0.16f, 1.0f});
                    glow.addBox({-0.060f, 0.152f, -0.204f}, {0.008f, 0.008f, 0.003f}, Quat::identity(), {0.26f, 0.94f, 0.56f, 1.0f});
                }
            }

            // Backpacks attached cleanly to SpineUpper!
            if (rec.backpack == NpcBackpackMode::PlssEva) {
                armor.addChamferedBox({0.0f, 0.135f, 0.225f}, {0.175f, 0.245f, 0.095f}, 0.028f);
                for (float sx : {-1.0f, 1.0f}) {
                    trim.addCylinder({sx * 0.135f, -0.04f, 0.265f}, {sx * 0.135f, 0.28f, 0.265f}, 0.042f, 0.042f, 14);
                    trim.addCylinder({sx * 0.115f, 0.34f, 0.21f}, {sx * 0.125f, 0.31f, 0.06f}, 0.015f, 0.015f, 10);
                    trim.addCylinder({sx * 0.125f, 0.31f, 0.06f}, {sx * 0.095f, 0.22f, -0.13f}, 0.015f, 0.014f, 10);
                }
                trim.addCylinder({0.145f, 0.36f, 0.25f}, {0.150f, 0.68f, 0.25f}, 0.008f, 0.004f, 8);
                glow.addBox({0.0f, 0.31f, 0.322f}, {0.065f, 0.012f, 0.005f}, Quat::identity(), {0.32f, 0.88f, 1.0f, 1.0f});
            } else if (rec.backpack == NpcBackpackMode::ToolRig) {
                armor.addChamferedBox({0.0f, 0.125f, 0.195f}, {0.142f, 0.175f, 0.068f}, 0.018f);
                trim.addChamferedBox({0.0f, 0.255f, 0.245f}, {0.118f, 0.032f, 0.024f}, 0.006f);
                glow.addBox({-0.08f, 0.255f, 0.270f}, {0.016f, 0.009f, 0.004f}, Quat::identity(), {1.0f, 0.66f, 0.14f, 1.0f});
            } else if (rec.backpack == NpcBackpackMode::TacPack) {
                armor.addChamferedBox({0.0f, 0.125f, 0.205f}, {0.145f, 0.195f, 0.078f}, 0.022f);
                for (float sx : {-1.0f, 1.0f}) {
                    trim.addCylinder({sx * 0.135f, 0.29f, 0.22f}, {sx * 0.155f, 0.32f, 0.24f}, 0.022f, 0.014f, 10);
                }
            }

            float clothUv = isEva ? 0.78f : 1.65f;
            emitPart(NpcBone::SpineUpper, torsoCloth, suitMat, suitCol, 0.92f, 0.22f, 0.95f, {0, 0, 0}, 1.0f, clothUv, 4);
            emitPart(NpcBone::SpineUpper, innerShirt, MaterialId::BallisticFabric, secCol * 0.52f, 0.96f, 0.12f, 0.9f, {0, 0, 0}, 1.0f, 2.0f, 4);
            emitPart(NpcBone::SpineUpper, armor, MaterialId::PaintedAlloy, isEva ? Vec3{0.82f, 0.83f, 0.85f} : (isTac ? secCol * 1.10f : accCol), 0.52f, 0.68f, 0.85f);
            emitPart(NpcBone::SpineUpper, trim, MaterialId::DarkComposite, {0.34f, 0.36f, 0.40f}, 0.52f, 0.78f, 0.85f);
            emitPart(NpcBone::SpineUpper, glow, MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {1, 1, 1}, 1.85f);
        }

        // ==================== 3. NECK (SEAMLESS TRAPEZIUS-TO-SKULL ANATOMY — ZERO GAP!) ====================
        {
            RawMeshBuilder neckMesh;
            bool skinNeck = (rec.helmet == NpcHelmetMode::None || rec.helmet == NpcHelmetMode::ClearBubble);
            float nr = lerp(0.056f, 0.048f, slim);
            std::vector<OrganicLoftRing> neckRings = {
                {{0, -0.055f, 0.010f}, nr * 1.38f, nr * 1.24f, 2.1f, 0.006f, 0.010f, 0, 0, 0.0f},
                {{0,  0.005f, 0.008f}, nr * 1.08f, nr * 1.06f, 2.0f, 0.005f, 0.006f, 0, 0, 0.30f},
                {{0,  0.058f, 0.006f}, nr * 0.97f, nr * 1.00f, 2.0f, 0.004f, 0.004f, 0, 0, 0.60f},
                {{0,  0.115f, 0.008f}, nr * 1.04f, nr * 1.08f, 2.0f, 0.002f, 0.006f, 0, 0, 0.85f},
                {{0,  0.160f, 0.012f}, nr * 0.94f, nr * 0.98f, 2.0f, 0.000f, 0.006f, 0, 0, 1.0f}
            };
            addOrganicLoft(neckMesh, neckRings, 22, true, true, 1.0f);
            if (skinNeck) {
                emitPart(NpcBone::Neck, neckMesh, MaterialId::HumanSkin, rec.skinTone, 0.98f, 0.0f, 0.72f, {0, 0, 0}, 1.0f, 1.0f, 8);
            } else {
                emitPart(NpcBone::Neck, neckMesh, MaterialId::DarkComposite, {0.26f, 0.28f, 0.30f}, 0.82f, 0.35f, 0.8f);
            }
        }

        // ==================== 4. HEAD, FACE, EYES, HAIR & HELMETS ====================
        {
            bool showFace = (rec.helmet == NpcHelmetMode::None || rec.helmet == NpcHelmetMode::ClearBubble);
            if (showFace) {
                RawMeshBuilder skin, eyes, hair, liner, earpiece, led;
                addSculptedHumanHead(skin, eyes, hair, rec);
                addSculptedHairAndBeard(hair, liner, rec);

                // Subtle NASA-punk titanium comms earpiece for bare-headed crew
                if (rec.helmet == NpcHelmetMode::None && rec.hasEarpiece) {
                    const Vec3 earPos{0.083f, 0.126f, 0.012f};
                    earpiece.addChamferedBox(earPos, {0.009f, 0.022f, 0.014f}, 0.003f);
                    earpiece.addCylinder(earPos + Vec3{0.002f, -0.014f, -0.006f}, earPos + Vec3{-0.014f, -0.036f, -0.056f}, 0.0026f, 0.0022f, 6);
                    led.addSphere(earPos + Vec3{0.009f, 0.006f, -0.006f}, 0.0032f, 6, 6, {rec.visorGlowColor.x, rec.visorGlowColor.y, rec.visorGlowColor.z, 1.0f});
                }

                emitPart(NpcBone::Head, skin, MaterialId::HumanSkin, rec.skinTone, 0.96f, 0.0f, 0.72f, {0, 0, 0}, 1.0f, 1.0f, 8);
                emitPart(NpcBone::Head, eyes, MaterialId::HumanEye, rec.eyeColor, 0.85f, 0.0f, 0.65f, {0, 0, 0}, 1.0f, 1.0f, 64);
                emitPart(NpcBone::Head, hair, MaterialId::HumanHair, rec.hairColor, 0.92f, 0.15f, 1.05f, {0, 0, 0}, 1.0f, 1.0f, 16);
                emitPart(NpcBone::Head, liner, MaterialId::BallisticFabric, {0.16f, 0.17f, 0.20f}, 0.92f, 0.12f, 0.95f, {0, 0, 0}, 1.0f, 1.5f, 4);
                emitPart(NpcBone::Head, earpiece, MaterialId::TitaniumTruss, {0.65f, 0.68f, 0.72f}, 0.35f, 0.92f, 0.6f);
                emitPart(NpcBone::Head, led, MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {1, 1, 1}, 5.5f);
            }

            // Helmet Shells & Visors!
            const Vec3 hc{0.0f, 0.122f, 0.008f};
            if (rec.helmet == NpcHelmetMode::ClearBubble || rec.helmet == NpcHelmetMode::GoldEva) {
                RawMeshBuilder shell, darkRim, lampGlow, goldVisor, clearDome;
                // Rear hard-shell EVA housing (wraps sides & back so front visor aperture frames face cleanly)
                size_t v0 = shell.verts.size(), i0 = shell.indices.size();
                int stacks = 20, slices = 30;
                for (int i = 0; i <= stacks; ++i) {
                    float v = static_cast<float>(i) / stacks;
                    float phi = lerp(0.06f * PIf, 0.88f * PIf, v);
                    float sp = std::sin(phi), cp = std::cos(phi);
                    for (int j = 0; j <= slices; ++j) {
                        float u = static_cast<float>(j) / slices;
                        // Wrap rear & side 225 degrees (+0.37*PI through +PI to +1.63*PI), leaving front visor open
                        float th = lerp(0.37f * PIf, 1.63f * PIf, u);
                        Vec3 pos = hc + Vec3{sp * std::sin(th) * 0.146f, cp * 0.152f, -sp * std::cos(th) * 0.158f};
                        shell.verts.push_back({pos, {0, 1, 0}, {u * 2.0f, v * 2.0f}, {1, 0, 0, 1}, {1, 1, 1, 0}});
                    }
                }
                int cols = slices + 1;
                for (int i = 0; i < stacks; ++i) {
                    for (int j = 0; j < slices; ++j) {
                        uint32_t a = static_cast<uint32_t>(v0 + i * cols + j);
                        uint32_t c = static_cast<uint32_t>(v0 + i * cols + j + 1);
                        uint32_t d = static_cast<uint32_t>(v0 + (i + 1) * cols + j + 1);
                        uint32_t e = static_cast<uint32_t>(v0 + (i + 1) * cols + j);
                        shell.indices.push_back(a); shell.indices.push_back(c); shell.indices.push_back(d);
                        shell.indices.push_back(a); shell.indices.push_back(d); shell.indices.push_back(e);
                    }
                }
                recomputeSmoothNormals(shell, v0, i0);

                // Sleek integrated sun-glare brow rim + machined neck ring + compact dual LED helmet lamps
                darkRim.addTorus(hc + Vec3{0.0f, -0.102f, 0.0f}, {0, 1, 0}, 0.120f, 0.011f, 28, 8);
                for (float sx : {-1.0f, 1.0f}) {
                    darkRim.addChamferedBox(hc + Vec3{sx * 0.142f, 0.018f, -0.022f}, {0.015f, 0.020f, 0.036f}, 0.005f);
                    lampGlow.addSphere(hc + Vec3{sx * 0.144f, 0.018f, -0.058f}, 0.009f, 8, 8, {0.95f, 0.96f, 1.0f, 1.0f});
                }

                // Curved Front Visor Dome (Clear Polycarbonate OR 24k Gold Vapor!)
                if (rec.helmet == NpcHelmetMode::ClearBubble) {
                    clearDome.addSphere(hc + Vec3{0.0f, 0.002f, -0.010f}, 0.136f, 24, 30);
                    emitPart(NpcBone::Head, clearDome, MaterialId::GlassCanopy, {0.95f, 0.98f, 1.0f}, 0.04f, 0.05f, 0.2f, {0, 0, 0}, 1.0f, 1.0f, 32, true);
                } else {
                    goldVisor.addSphere(hc + Vec3{0.0f, 0.002f, -0.012f}, 0.136f, 24, 30);
                    emitPart(NpcBone::Head, goldVisor, MaterialId::KaptonGold, {1.0f, 0.86f, 0.44f}, 0.10f, 1.0f, 0.16f);
                }

                emitPart(NpcBone::Head, shell, MaterialId::PaintedAlloy, isEva ? Vec3{0.86f, 0.86f, 0.84f} : suitCol * 1.10f, 0.42f, 0.55f, 0.72f);
                emitPart(NpcBone::Head, darkRim, MaterialId::TitaniumTruss, {0.58f, 0.62f, 0.66f}, 0.38f, 0.88f, 0.7f);
                emitPart(NpcBone::Head, lampGlow, MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.1f, 0.1f, 0.1f, {1, 1, 1}, 5.5f);
            } else if (rec.helmet == NpcHelmetMode::TacticalSealed) {
                RawMeshBuilder shell, darkMask, visorStrip;
                // Faceted Angular Ballistic Tactical Helmet (TOD Centurion / Driftborn Raider / Kestrel)
                shell.addOctagonalHull(hc + Vec3{0, 0.02f, 0.0f}, 0.145f, -0.138f, 0.125f, 0.118f, 0.095f, 0.092f, 0.32f, {1, 1, 1, 0}, 2.0f);
                darkMask.addChamferedBox(hc + Vec3{0, -0.045f, -0.095f}, {0.078f, 0.058f, 0.056f}, 0.016f, Quat::fromEuler(0.16f, 0, 0));
                for (float sx : {-1.0f, 1.0f}) {
                    darkMask.addCylinder(hc + Vec3{sx * 0.056f, -0.056f, -0.125f}, hc + Vec3{sx * 0.072f, -0.068f, -0.155f}, 0.022f, 0.020f, 12);
                }
                darkMask.addCylinder(hc + Vec3{0.118f, 0.02f, 0.02f}, hc + Vec3{0.125f, 0.24f, 0.02f}, 0.005f, 0.003f, 6);
                // Recessed glowing optical visor band
                visorStrip.addChamferedBox(hc + Vec3{0, 0.022f, -0.128f}, {0.088f, 0.022f, 0.022f}, 0.008f, Quat::identity(), {rec.visorGlowColor.x, rec.visorGlowColor.y, rec.visorGlowColor.z, 1.0f});

                emitPart(NpcBone::Head, shell, MaterialId::PaintedAlloy, secCol * 1.15f, 0.48f, 0.72f, 0.85f);
                emitPart(NpcBone::Head, darkMask, MaterialId::DarkComposite, {0.26f, 0.28f, 0.32f}, 0.62f, 0.68f, 0.9f);
                emitPart(NpcBone::Head, visorStrip, MaterialId::DarkComposite, {0.05f, 0.05f, 0.05f}, 0.08f, 0.2f, 0.1f, {1, 1, 1}, 4.8f);
            }
        }

        // ==================== 5. SHOULDERS, ARMS & ARTICULATED 5-FINGER HANDS ====================
        float armUv = isEva ? 0.78f : 1.5f;
        for (int side = 0; side < 2; ++side) {
            float sx = (side == 0) ? -1.0f : 1.0f;
            NpcBone bSh = (side == 0) ? NpcBone::LShoulder : NpcBone::RShoulder;
            NpcBone bUp = (side == 0) ? NpcBone::LUpperArm : NpcBone::RUpperArm;
            NpcBone bFo = (side == 0) ? NpcBone::LForearm  : NpcBone::RForearm;
            NpcBone bHa = (side == 0) ? NpcBone::LHand     : NpcBone::RHand;

            // Shoulder Cap / Pauldron (deltoid contour)
            {
                RawMeshBuilder shCloth, shArmor;
                float rS = 0.072f * limbScale * (isEva ? 1.16f : 1.0f);
                shCloth.addSphere({0, 0, 0}, rS, 14, 18);
                if (isTac || isEva) {
                    shArmor.addChamferedBox({sx * 0.032f, 0.018f, 0.0f}, {0.056f, 0.068f, 0.074f}, 0.020f, Quat::fromEuler(0, 0, -sx * 0.25f));
                }
                emitPart(bSh, shCloth, suitMat, suitCol, 0.92f, 0.22f, 0.95f, {0, 0, 0}, 1.0f, armUv, 4);
                emitPart(bSh, shArmor, MaterialId::PaintedAlloy, isEva ? Vec3{0.84f, 0.85f, 0.87f} : accCol * 0.85f, 0.50f, 0.65f, 0.85f);
            }

            // Upper Arm (origin at shoulder joint -> smooth rounded elbow cap at y = -0.285m)
            {
                RawMeshBuilder armCloth, stripe;
                float bulk = limbScale * (isEva ? 1.16f : (isJacket ? 1.08f : 1.02f));
                std::vector<OrganicLoftRing> ua = {
                    {{0,  0.00f, 0.000f}, 0.064f * bulk, 0.066f * bulk, 2.0f, 0.004f, 0.004f, 0.015f, 6, 0.0f},
                    {{0, -0.10f, -0.002f}, 0.059f * bulk, 0.062f * bulk, 2.1f, 0.006f, 0.006f, 0.020f, 7, 0.4f},
                    {{0, -0.21f,  0.000f}, 0.053f * bulk, 0.055f * bulk, 2.0f, 0.003f, 0.004f, 0.018f, 6, 0.8f},
                    {{0, -0.285f, 0.002f}, 0.050f * bulk, 0.051f * bulk, 2.0f, 0.000f, 0.004f, 0.010f, 6, 1.0f}
                };
                addOrganicLoft(armCloth, ua, 18, true, true, 1.2f);
                armCloth.addSphere({0, -0.285f, 0.002f}, 0.052f * bulk, 12, 16); // Seamless bent elbow ball!
                stripe.addChamferedBox({sx * 0.058f * bulk, -0.095f, 0.0f}, {0.007f, 0.032f, 0.026f}, 0.002f);

                emitPart(bUp, armCloth, suitMat, suitCol, 0.92f, 0.22f, 0.95f, {0, 0, 0}, 1.0f, armUv, 4);
                emitPart(bUp, stripe, MaterialId::PaintedAlloy, accCol, 0.55f, 0.45f, 0.6f);
            }

            // Forearm (origin at elbow -> wrist at y = -0.265m) + Left-Wrist M-Slate Display!
            {
                RawMeshBuilder faCloth, cuff, mslateGlow;
                float bulk = limbScale * (isEva ? 1.14f : 1.0f);
                std::vector<OrganicLoftRing> fa = {
                    {{0,  0.00f, 0.000f}, 0.051f * bulk, 0.052f * bulk, 2.0f, 0.004f, 0.004f, 0.014f, 6, 0.0f},
                    {{0, -0.09f, -0.002f}, 0.047f * bulk, 0.049f * bulk, 2.1f, 0.004f, 0.004f, 0.016f, 6, 0.4f},
                    {{0, -0.20f,  0.000f}, 0.039f * bulk, 0.040f * bulk, 2.0f, 0.002f, 0.002f, 0.012f, 6, 0.85f},
                    {{0, -0.265f, 0.000f}, 0.036f * bulk, 0.036f * bulk, 2.0f, 0.000f, 0.000f, 0.008f, 6, 1.0f}
                };
                addOrganicLoft(faCloth, fa, 18, true, true, 1.2f);
                cuff.addTorus({0, -0.245f, 0}, {0, 1, 0}, 0.040f * bulk, 0.007f, 16, 6);
                if (side == 0) {
                    cuff.addChamferedBox({-0.040f * bulk, -0.175f, -0.015f}, {0.012f, 0.044f, 0.026f}, 0.004f);
                    mslateGlow.addBox({-0.052f * bulk, -0.175f, -0.015f}, {0.003f, 0.032f, 0.018f}, Quat::identity(), {1.0f, 0.68f, 0.18f, 1.0f});
                }
                if (isTac) {
                    cuff.addChamferedBox({sx * 0.022f, -0.125f, 0.015f}, {0.038f * bulk, 0.088f, 0.044f * bulk}, 0.010f);
                }

                emitPart(bFo, faCloth, suitMat, suitCol, 0.92f, 0.22f, 0.95f, {0, 0, 0}, 1.0f, armUv, 4);
                emitPart(bFo, cuff, MaterialId::DarkComposite, {0.34f, 0.36f, 0.40f}, 0.52f, 0.78f, 0.8f);
                emitPart(bFo, mslateGlow, MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.1f, 0.1f, 0.1f, {1, 1, 1}, 1.75f);
            }

            // Articulated 5-Finger Hand (Skin or Insulated Tactical/EVA Glove) + Handheld Prop!
            {
                RawMeshBuilder hand;
                float hs = limbScale * (bareHands ? 0.96f : 1.08f);
                hand.addChamferedBox({0.0f, -0.046f * hs, -0.005f}, {0.020f * hs, 0.046f * hs, 0.040f * hs}, 0.009f);
                const float fZ[4] = {-0.028f, -0.009f, 0.010f, 0.028f};
                const float fLen[4] = {0.068f, 0.075f, 0.070f, 0.056f};
                for (int f = 0; f < 4; ++f) {
                    float fl = fLen[f] * hs;
                    Vec3 kn{0.0f, -0.086f * hs, fZ[f] * hs};
                    Vec3 mid{-sx * 0.012f * hs, kn.y - fl * 0.55f, fZ[f] * hs};
                    Vec3 tip{-sx * 0.028f * hs, kn.y - fl * 0.92f, fZ[f] * hs};
                    hand.addCylinder(kn, mid, 0.0095f * hs, 0.0085f * hs, 8);
                    hand.addCylinder(mid, tip, 0.0085f * hs, 0.0068f * hs, 8);
                }
                Vec3 th0{-sx * 0.010f * hs, -0.036f * hs, -0.036f * hs};
                Vec3 th1{-sx * 0.026f * hs, -0.066f * hs, -0.052f * hs};
                Vec3 th2{-sx * 0.032f * hs, -0.094f * hs, -0.044f * hs};
                hand.addCylinder(th0, th1, 0.011f * hs, 0.0095f * hs, 8);
                hand.addCylinder(th1, th2, 0.0095f * hs, 0.0080f * hs, 8);

                if (bareHands) {
                    emitPart(bHa, hand, MaterialId::HumanSkin, rec.skinTone, 0.96f, 0.0f, 0.72f, {0, 0, 0}, 1.0f, 1.0f, 8);
                } else {
                    emitPart(bHa, hand, MaterialId::DarkComposite, {0.34f, 0.36f, 0.40f}, 0.72f, 0.35f, 0.9f);
                }

                // Handheld Props (Datapad in Left Hand, Welder / Carbine / Mug in Right Hand!)
                if (side == 0 && rec.prop == NpcPropMode::Datapad) {
                    RawMeshBuilder frame, screen;
                    Quat padRot = Quat::fromEuler(-0.32f, 0.18f, -0.10f);
                    frame.addChamferedBox({0.032f, -0.088f, -0.032f}, {0.092f, 0.008f, 0.066f}, 0.004f, padRot);
                    screen.addBox({0.032f, -0.079f, -0.036f}, {0.078f, 0.003f, 0.052f}, padRot, {1.0f, 0.65f, 0.18f, 1.0f});
                    emitPart(bHa, frame, MaterialId::DarkComposite, {0.30f, 0.32f, 0.36f}, 0.45f, 0.78f, 0.7f);
                    emitPart(bHa, screen, MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.1f, 0.1f, 0.1f, {1, 1, 1}, 1.85f);
                } else if (side == 1 && rec.prop == NpcPropMode::Welder) {
                    RawMeshBuilder body, tip, arc;
                    body.addChamferedBox({0.0f, -0.08f, -0.09f}, {0.026f, 0.042f, 0.125f}, 0.008f);
                    tip.addCylinder({0.0f, -0.08f, -0.21f}, {0.0f, -0.08f, -0.34f}, 0.015f, 0.009f, 10);
                    arc.addSphere({0.0f, -0.08f, -0.35f}, 0.018f, 8, 8, {0.38f, 0.88f, 1.0f, 1.0f});
                    emitPart(bHa, body, MaterialId::PaintedAlloy, {0.90f, 0.56f, 0.14f}, 0.52f, 0.55f, 0.8f);
                    emitPart(bHa, tip, MaterialId::TitaniumTruss, {0.82f, 0.64f, 0.44f}, 0.32f, 0.95f, 0.7f);
                    emitPart(bHa, arc, MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.1f, 0.1f, 0.1f, {1, 1, 1}, 6.5f);
                } else if (side == 1 && rec.prop == NpcPropMode::Carbine) {
                    RawMeshBuilder rcv, bbl, optic;
                    // MMC Vector-0G / ALO BR-22 Carbine aligned along -Z from right hand grip!
                    rcv.addChamferedBox({0.0f, -0.04f, -0.14f}, {0.028f, 0.056f, 0.24f}, 0.008f);
                    rcv.addChamferedBox({0.0f, -0.10f, -0.18f}, {0.018f, 0.068f, 0.032f}, 0.005f, Quat::fromEuler(-0.18f, 0, 0)); // Magazine
                    rcv.addChamferedBox({0.0f, -0.045f, 0.16f}, {0.024f, 0.052f, 0.11f}, 0.008f); // Stock
                    bbl.addCylinder({0.0f, -0.025f, -0.38f}, {0.0f, -0.025f, -0.58f}, 0.013f, 0.011f, 10);
                    bbl.addChamferedBox({0.0f, 0.032f, -0.10f}, {0.018f, 0.024f, 0.068f}, 0.005f); // Optic rail
                    optic.addBox({0.0f, 0.032f, -0.169f}, {0.011f, 0.011f, 0.003f}, Quat::identity(), {1.0f, 0.56f, 0.14f, 1.0f});
                    emitPart(bHa, rcv, MaterialId::DarkComposite, {0.26f, 0.28f, 0.32f}, 0.58f, 0.62f, 0.85f);
                    emitPart(bHa, bbl, MaterialId::TitaniumTruss, {0.58f, 0.62f, 0.68f}, 0.38f, 0.90f, 0.7f);
                    emitPart(bHa, optic, MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.1f, 0.1f, 0.1f, {1, 1, 1}, 4.5f);
                } else if (side == 1 && rec.prop == NpcPropMode::Mug) {
                    RawMeshBuilder mug;
                    mug.addCylinder({0.0f, -0.11f, -0.03f}, {0.0f, -0.01f, -0.03f}, 0.038f, 0.042f, 16);
                    emitPart(bHa, mug, MaterialId::TitaniumTruss, {0.82f, 0.84f, 0.86f}, 0.32f, 0.92f, 0.5f);
                }
            }
        }

        // ==================== 6. LEGS, CORRUGATED KNEES & MOLDED MAGNETIC BOOTS ====================
        for (int side = 0; side < 2; ++side) {
            float sx = (side == 0) ? -1.0f : 1.0f;
            NpcBone bTh = (side == 0) ? NpcBone::LThigh : NpcBone::RThigh;
            NpcBone bSh = (side == 0) ? NpcBone::LShin  : NpcBone::RShin;
            NpcBone bFt = (side == 0) ? NpcBone::LFoot  : NpcBone::RFoot;
            Vec3 pantCol = isJacket ? secCol : suitCol;
            float bulk = limbScale * (isEva ? 1.18f : 1.02f);

            // Thigh (hip joint y=0 -> knee y=-0.43m)
            {
                RawMeshBuilder thighCloth, pocket;
                std::vector<OrganicLoftRing> th = {
                    {{0,  0.02f, 0.000f}, 0.095f * bulk, 0.098f * bulk, 2.1f, 0.010f, 0.012f, 0.015f, 6, 0.0f},
                    {{0, -0.14f, -0.004f}, 0.088f * bulk, 0.092f * bulk, 2.1f, 0.012f, 0.010f, 0.018f, 7, 0.35f},
                    {{0, -0.31f, -0.002f}, 0.072f * bulk, 0.075f * bulk, 2.0f, 0.006f, 0.006f, 0.016f, 6, 0.75f},
                    {{0, -0.43f,  0.000f}, 0.065f * bulk, 0.067f * bulk, 2.0f, 0.005f, 0.003f, 0.010f, 6, 1.0f}
                };
                addOrganicLoft(thighCloth, th, 20, true, true, 1.4f);
                // Tactical cargo thigh pocket or armor plate
                pocket.addChamferedBox({sx * 0.085f * bulk, -0.18f, 0.005f}, {0.018f, 0.076f, 0.056f}, 0.006f);
                emitPart(bTh, thighCloth, suitMat, pantCol, 0.92f, 0.22f, 1.0f, {0, 0, 0}, 1.0f, 1.5f, 4);
                emitPart(bTh, pocket, isTac ? MaterialId::PaintedAlloy : MaterialId::DarkComposite, isTac ? secCol * 1.1f : pantCol * 0.85f, 0.68f, isTac ? 0.65f : 0.25f, 0.9f);
            }

            // Shin / Calf (knee y=0 -> ankle y=-0.42m) + Sculpted Knee Pad + Greave
            {
                RawMeshBuilder shinCloth, kneePad;
                std::vector<OrganicLoftRing> sh = {
                    {{0,  0.01f, 0.000f}, 0.066f * bulk, 0.068f * bulk, 2.0f, 0.008f, 0.004f, 0.014f, 6, 0.0f},
                    {{0, -0.13f, 0.006f}, 0.068f * bulk, 0.072f * bulk, 2.0f, 0.004f, 0.016f, 0.016f, 6, 0.35f},
                    {{0, -0.30f, 0.004f}, 0.055f * bulk, 0.058f * bulk, 2.0f, 0.002f, 0.006f, 0.014f, 6, 0.78f},
                    {{0, -0.41f, 0.000f}, 0.052f * bulk, 0.054f * bulk, 2.0f, 0.002f, 0.002f, 0.010f, 6, 1.0f}
                };
                addOrganicLoft(shinCloth, sh, 18, true, true, 1.3f);
                if (isEva) addAccordionJoint(kneePad, 0.04f, -0.05f, 0.064f * bulk, 0.074f * bulk, 3);
                kneePad.addChamferedBox({0.0f, -0.015f, -0.072f * bulk}, {0.050f * bulk, 0.060f, 0.024f}, 0.010f);
                if (isTac) {
                    kneePad.addChamferedBox({0.0f, -0.21f, -0.062f * bulk}, {0.048f * bulk, 0.118f, 0.022f}, 0.008f);
                }
                emitPart(bSh, shinCloth, suitMat, pantCol, 0.92f, 0.22f, 1.0f, {0, 0, 0}, 1.0f, 1.5f, 4);
                emitPart(bSh, kneePad, MaterialId::DarkComposite, {0.32f, 0.34f, 0.38f}, 0.64f, 0.55f, 0.9f);
            }

            // Molded Magnetic Space-Boot (ankle y=0 -> sole bottom y=-0.105m)
            {
                RawMeshBuilder bootUpper, sole;
                bootUpper.addChamferedBox({0.0f, -0.032f, -0.025f}, {0.058f, 0.048f, 0.088f}, 0.016f);
                bootUpper.addChamferedBox({0.0f, -0.056f, -0.105f}, {0.055f, 0.032f, 0.056f}, 0.015f); // Molded toe cap
                sole.addChamferedBox({0.0f, -0.090f, -0.050f}, {0.063f, 0.018f, 0.128f}, 0.006f);      // Heavy tread sole
                emitPart(bFt, bootUpper, MaterialId::DarkComposite, {0.26f, 0.28f, 0.32f}, 0.58f, 0.45f, 0.9f);
                emitPart(bFt, sole, MaterialId::RoverTire, {0.55f, 0.56f, 0.58f}, 0.88f, 0.15f, 1.0f);
            }
        }

        return asset;
    }
};

// ============================================================================
//  STREAMLINED NPC RENDERER & CHARACTER CREATOR SYSTEM
// ============================================================================
class NpcRendererCreator {
public:
    std::unordered_map<std::string, NpcAsset> cache;

    // Live interactive Studio Character Creator state
    NpcRecipe studioRecipe;
    NpcAsset studioAsset;
    bool studioDirty = true;
    int studioPresetIdx = 0;

    void initDefaultRoster() {
        clear();
        // Register Port Vesper Concourse Named Crew Specialists (matching station_concourse.hpp IDs 1..4!)
        registerNpc("crew_1", makePreset(0)); // K. Vance — Chief Engineer (Bare head, Officer Jacket, Datapad)
        registerNpc("crew_2", makePreset(1)); // M. Orlov — Gunnery Chief (Bare head, TOD Tactical Armor, Carbine)
        registerNpc("crew_3", makePreset(2)); // S. Chen — EW / Sensor Officer (Bare head, Helios Jacket, Datapad)
        registerNpc("crew_4", makePreset(3)); // R. Kowalski — Quartermaster (Bare head, FMC Flight Coverall, Mug)

        // Port Vesper Concourse Drydock Dockhands (varied skin, hair, coveralls, clear helmets & welders!)
        registerNpc("docker_0", makePreset(4)); // Clear-Visor EVA Deckhand inspecting Berth 01
        registerNpc("docker_1", makePreset(5)); // Flight Coverall Welder
        registerNpc("docker_2", makePreset(6)); // Gold-Visor EVA Specialist

        // Shackleton-4 Surface Outpost Engineers (Clear polycarbonate visor + Gold EVA visor!)
        registerNpc("surface_0", makePreset(4));
        registerNpc("surface_1", makePreset(6));

        // Zero-G EVA Driftborn Boarders & Tactical Raiders
        registerNpc("raider_0", makePreset(7));

        // Initialize interactive Studio Creator to Preset 0 (Hero Portrait!)
        loadStudioPreset(0);
    }

    void clear() {
        for (auto& kv : cache) kv.second.destroy();
        cache.clear();
        studioAsset.destroy();
        studioDirty = true;
    }

    void registerNpc(const std::string& key, const NpcRecipe& recipe) {
        auto it = cache.find(key);
        if (it != cache.end()) it->second.destroy();
        cache[key] = NpcMeshSculptor::buildNpcAsset(recipe);
    }

    const NpcAsset* getNpc(const std::string& key) const {
        auto it = cache.find(key);
        return (it != cache.end()) ? &it->second : nullptr;
    }

    void ensureStudioBuilt() {
        if (studioDirty) {
            studioAsset.destroy();
            studioRecipe.syncPalettes();
            studioAsset = NpcMeshSculptor::buildNpcAsset(studioRecipe);
            studioDirty = false;
        }
    }

    void loadStudioPreset(int idx) {
        studioPresetIdx = ((idx % 8) + 8) % 8;
        studioRecipe = makePreset(studioPresetIdx);
        studioDirty = true;
    }

    void applyStudioToCrew(int crewSlotIdx) {
        std::string key = "crew_" + std::to_string(clamp(crewSlotIdx, 1, 4));
        registerNpc(key, studioRecipe);
    }

    void randomizeStudio(uint32_t seed) {
        auto h = [&](uint32_t s) {
            s ^= s >> 16; s *= 0x7feb352du; s ^= s >> 15; s *= 0x846ca68bu; s ^= s >> 16;
            return static_cast<float>(s & 0xFFFFu) / 65535.0f;
        };
        studioRecipe.displayName = "CUSTOM CREW #" + std::to_string((seed % 899) + 100);
        studioRecipe.roleTitle = "MERIDIAN SPECIALIST";
        studioRecipe.heightScale = lerp(0.94f, 1.06f, h(seed + 1));
        studioRecipe.buildSlimness = h(seed + 2);
        studioRecipe.jawWidth = lerp(0.30f, 0.80f, h(seed + 3));
        studioRecipe.cheekHeight = lerp(0.30f, 0.80f, h(seed + 4));
        studioRecipe.skinToneIdx = static_cast<int>(h(seed + 5) * 6.0f) % 6;
        studioRecipe.eyeColorIdx = static_cast<int>(h(seed + 6) * 5.0f) % 5;
        studioRecipe.hairStyle = static_cast<int>(h(seed + 7) * 5.0f) % 5;
        studioRecipe.hairColorIdx = static_cast<int>(h(seed + 8) * 6.0f) % 6;
        studioRecipe.facialHair = (studioRecipe.buildSlimness > 0.55f) ? 0 : (static_cast<int>(h(seed + 9) * 4.0f) % 4);
        studioRecipe.outfit = static_cast<NpcOutfitStyle>(static_cast<int>(h(seed + 10) * 4.0f) % 4);
        studioRecipe.helmet = static_cast<NpcHelmetMode>(static_cast<int>(h(seed + 11) * 4.0f) % 4);
        studioRecipe.backpack = static_cast<NpcBackpackMode>(static_cast<int>(h(seed + 12) * 4.0f) % 4);
        studioRecipe.prop = static_cast<NpcPropMode>(static_cast<int>(h(seed + 13) * 5.0f) % 5);
        studioRecipe.pose = static_cast<NpcPose>(static_cast<int>(h(seed + 14) * 7.0f) % 7);
        static const Vec3 primaries[6] = {
            {0.78f, 0.34f, 0.14f}, {0.20f, 0.30f, 0.44f}, {0.26f, 0.34f, 0.28f},
            {0.84f, 0.83f, 0.80f}, {0.42f, 0.22f, 0.18f}, {0.24f, 0.26f, 0.30f}
        };
        studioRecipe.primaryColor = primaries[static_cast<int>(h(seed + 15) * 6.0f) % 6];
        studioRecipe.syncPalettes();
        studioDirty = true;
    }

    // Streamlined canonical presets covering Concourse Crew, Dockers, Surface EVA & Raiders!
    static NpcRecipe makePreset(int idx) {
        NpcRecipe r;
        switch (((idx % 8) + 8) % 8) {
            case 0: // K. VANCE — Chief Engineer (Hero Studio Default!)
                r.displayName = "K. VANCE";
                r.roleTitle = "CHIEF ENGINEER // 4-STAR";
                r.heightScale = 1.01f; r.buildSlimness = 0.28f; r.jawWidth = 0.65f;
                r.skinToneIdx = 2; r.eyeColorIdx = 3; r.hairStyle = 1; r.hairColorIdx = 1; r.facialHair = 1;
                r.outfit = NpcOutfitStyle::OfficerJacket;
                r.helmet = NpcHelmetMode::None;
                r.backpack = NpcBackpackMode::ToolRig;
                r.prop = NpcPropMode::Datapad;
                r.pose = NpcPose::DatapadInspect;
                r.primaryColor = {0.66f, 0.25f, 0.09f};   // Rich NASA-punk burnt-orange flight jacket
                r.secondaryColor = {0.20f, 0.22f, 0.26f}; // Slate charcoal trousers
                r.accentColor = {0.92f, 0.68f, 0.24f};
                r.animPhase = 0.4f;
                break;
            case 1: // M. ORLOV — Gunnery Chief (Ex-TOD Broadsword Turret Lead)
                r.displayName = "M. ORLOV";
                r.roleTitle = "GUNNERY CHIEF // TOD VET";
                r.heightScale = 1.04f; r.buildSlimness = 0.15f; r.jawWidth = 0.78f;
                r.skinToneIdx = 0; r.eyeColorIdx = 1; r.hairStyle = 0; r.hairColorIdx = 3; r.facialHair = 3;
                r.outfit = NpcOutfitStyle::TacticalArmor;
                r.helmet = NpcHelmetMode::None;
                r.backpack = NpcBackpackMode::TacPack;
                r.prop = NpcPropMode::Carbine;
                r.pose = NpcPose::GuardRifle;
                r.primaryColor = {0.22f, 0.31f, 0.44f};   // TOD naval blue-grey
                r.secondaryColor = {0.26f, 0.29f, 0.34f};
                r.accentColor = {0.76f, 0.80f, 0.86f};
                r.visorGlowColor = {0.32f, 0.86f, 1.0f};
                r.animPhase = 1.7f;
                break;
            case 2: // S. CHEN — 5-Star EW / Sensor Officer (Solstice Stealth Signals)
                r.displayName = "S. CHEN";
                r.roleTitle = "EW / SENSOR OFFICER // 5-STAR";
                r.heightScale = 0.96f; r.buildSlimness = 0.82f; r.jawWidth = 0.36f; r.cheekHeight = 0.72f;
                r.skinToneIdx = 1; r.eyeColorIdx = 0; r.hairStyle = 2; r.hairColorIdx = 0; r.facialHair = 0;
                r.outfit = NpcOutfitStyle::OfficerJacket;
                r.helmet = NpcHelmetMode::None;
                r.backpack = NpcBackpackMode::None;
                r.prop = NpcPropMode::Datapad;
                r.pose = NpcPose::CommanderReady;
                r.primaryColor = {0.22f, 0.32f, 0.28f};   // Deep Helios/sage officer jacket
                r.secondaryColor = {0.16f, 0.18f, 0.21f};
                r.accentColor = {0.94f, 0.74f, 0.26f};    // Gold Helios epaulettes
                r.visorGlowColor = {0.32f, 0.94f, 0.72f};
                r.animPhase = 2.9f;
                break;
            case 3: // R. KOWALSKI — FMC Quartermaster
                r.displayName = "R. KOWALSKI";
                r.roleTitle = "QUARTERMASTER // FMC DOCKS";
                r.heightScale = 0.99f; r.buildSlimness = 0.34f; r.jawWidth = 0.60f;
                r.skinToneIdx = 4; r.eyeColorIdx = 0; r.hairStyle = 3; r.hairColorIdx = 0; r.facialHair = 2;
                r.outfit = NpcOutfitStyle::FlightCoverall;
                r.helmet = NpcHelmetMode::None;
                r.backpack = NpcBackpackMode::None;
                r.prop = NpcPropMode::Mug;
                r.pose = NpcPose::IdleRelaxed;
                r.primaryColor = {0.58f, 0.48f, 0.24f};   // FMC ochre work coverall
                r.secondaryColor = {0.22f, 0.24f, 0.26f};
                r.accentColor = {0.92f, 0.64f, 0.16f};
                r.animPhase = 4.2f;
                break;
            case 4: // Clear-Polycarbonate Visor Astronaut (Photorealistic Face visible inside curved glass!)
                r.displayName = "A. REYES";
                r.roleTitle = "APOLLO-9 EVA SPECIALIST";
                r.heightScale = 1.00f; r.buildSlimness = 0.55f; r.jawWidth = 0.46f;
                r.skinToneIdx = 3; r.eyeColorIdx = 2; r.hairStyle = 5; r.hairColorIdx = 1; r.facialHair = 0;
                r.outfit = NpcOutfitStyle::EvaPressureSuit;
                r.helmet = NpcHelmetMode::ClearBubble;
                r.backpack = NpcBackpackMode::PlssEva;
                r.prop = NpcPropMode::Datapad;
                r.pose = NpcPose::DatapadInspect;
                r.primaryColor = {0.90f, 0.89f, 0.85f};   // Classic NASA cream-white Nomex
                r.secondaryColor = {0.24f, 0.26f, 0.30f};
                r.accentColor = {0.88f, 0.36f, 0.14f};    // International orange mission stripes
                r.animPhase = 0.9f;
                break;
            case 5: // Berth-01 Drydock Welder
                r.displayName = "T. OKAFOR";
                r.roleTitle = "BERTH-01 HULL WELDER";
                r.heightScale = 1.03f; r.buildSlimness = 0.22f; r.jawWidth = 0.70f;
                r.skinToneIdx = 5; r.eyeColorIdx = 0; r.hairStyle = 4; r.hairColorIdx = 0; r.facialHair = 1;
                r.outfit = NpcOutfitStyle::FlightCoverall;
                r.helmet = NpcHelmetMode::None;
                r.backpack = NpcBackpackMode::ToolRig;
                r.prop = NpcPropMode::Welder;
                r.pose = NpcPose::WeldingWork;
                r.primaryColor = {0.36f, 0.40f, 0.44f};   // Industrial titanium grey coverall
                r.secondaryColor = {0.20f, 0.21f, 0.23f};
                r.accentColor = {0.95f, 0.68f, 0.14f};
                r.animPhase = 2.1f;
                break;
            case 6: // Gold-Visor Deep-Space EVA Engineer (Shackleton-4 / High-Rad)
                r.displayName = "H. SATO";
                r.roleTitle = "SHACKLETON-4 EVA TECH";
                r.heightScale = 0.98f; r.buildSlimness = 0.45f; r.jawWidth = 0.50f;
                r.skinToneIdx = 2; r.eyeColorIdx = 0; r.hairStyle = 5; r.hairColorIdx = 0; r.facialHair = 0;
                r.outfit = NpcOutfitStyle::EvaPressureSuit;
                r.helmet = NpcHelmetMode::GoldEva;
                r.backpack = NpcBackpackMode::PlssEva;
                r.prop = NpcPropMode::Welder;
                r.pose = NpcPose::IdleRelaxed;
                r.primaryColor = {0.86f, 0.85f, 0.82f};
                r.secondaryColor = {0.25f, 0.27f, 0.30f};
                r.accentColor = {0.22f, 0.52f, 0.78f};
                r.animPhase = 3.3f;
                break;
            case 7: // Driftborn Zero-G Boarder / Tactical Raider
            default:
                r.displayName = "DRIFTBORN RAIDER";
                r.roleTitle = "HULK-BREAKER BOARDER";
                r.heightScale = 1.03f; r.buildSlimness = 0.20f; r.jawWidth = 0.72f;
                r.skinToneIdx = 3; r.eyeColorIdx = 4; r.hairStyle = 0; r.hairColorIdx = 0; r.facialHair = 1;
                r.outfit = NpcOutfitStyle::TacticalArmor;
                r.helmet = NpcHelmetMode::TacticalSealed;
                r.backpack = NpcBackpackMode::TacPack;
                r.prop = NpcPropMode::Carbine;
                r.pose = NpcPose::EvaZeroGFloat;
                r.primaryColor = {0.34f, 0.24f, 0.20f};
                r.secondaryColor = {0.22f, 0.20f, 0.20f};
                r.accentColor = {0.92f, 0.34f, 0.14f};
                r.visorGlowColor = {1.0f, 0.34f, 0.14f};
                r.animPhase = 5.1f;
                break;
        }
        r.syncPalettes();
        return r;
    }

    // Automatically convert any of the 19 canonical Design Bible Armor Sets into an NpcRecipe!
    static NpcRecipe makeFromArmorSet(int armorId, const NpcRecipe& baseIdentity) {
        const auto& spec = allArmorSets()[clamp(armorId, 0, 18)];
        NpcRecipe r = baseIdentity;
        r.roleTitle = std::string(spec.name) + " (" + spec.weightClass + ")";
        if (std::string(spec.weightClass) == "Heavy") {
            r.outfit = NpcOutfitStyle::TacticalArmor;
            r.helmet = NpcHelmetMode::TacticalSealed;
            r.backpack = NpcBackpackMode::TacPack;
        } else if (std::string(spec.weightClass) == "Medium") {
            r.outfit = NpcOutfitStyle::TacticalArmor;
            r.helmet = NpcHelmetMode::ClearBubble;
            r.backpack = NpcBackpackMode::ToolRig;
        } else {
            r.outfit = (armorId == 0 || armorId == 10) ? NpcOutfitStyle::EvaPressureSuit : NpcOutfitStyle::FlightCoverall;
            r.helmet = (armorId == 10) ? NpcHelmetMode::GoldEva : NpcHelmetMode::ClearBubble;
            r.backpack = NpcBackpackMode::PlssEva;
        }
        switch (spec.faction) {
            case Faction::TOD:       r.primaryColor = {0.22f, 0.34f, 0.52f}; r.accentColor = {0.82f, 0.86f, 0.92f}; r.visorGlowColor = {0.34f, 0.86f, 1.0f}; break;
            case Faction::VHI:       r.primaryColor = {0.58f, 0.34f, 0.18f}; r.accentColor = {0.96f, 0.66f, 0.16f}; r.visorGlowColor = {1.0f, 0.64f, 0.16f}; break;
            case Faction::Helios:    r.primaryColor = {0.82f, 0.72f, 0.42f}; r.accentColor = {0.98f, 0.86f, 0.42f}; r.visorGlowColor = {0.42f, 0.96f, 0.78f}; break;
            case Faction::Driftborn: r.primaryColor = {0.38f, 0.25f, 0.22f}; r.accentColor = {0.92f, 0.34f, 0.14f}; r.visorGlowColor = {1.0f, 0.32f, 0.14f}; break;
            case Faction::Kestrel:   r.primaryColor = {0.18f, 0.22f, 0.28f}; r.accentColor = {0.22f, 0.88f, 0.98f}; r.visorGlowColor = {0.24f, 0.92f, 1.0f}; break;
            default:                 r.primaryColor = {0.86f, 0.84f, 0.78f}; r.accentColor = {0.88f, 0.38f, 0.14f}; r.visorGlowColor = {1.0f, 0.72f, 0.24f}; break;
        }
        return r;
    }

    // Evaluate Hierarchical 19-Bone Skeletal Transforms in Character Local Space (feet planted at Y = 0!)
    static void evaluateSkeleton(const NpcRecipe& rec, float timeSec, float headTrackYaw, float headTrackPitch,
                                 std::array<Mat4, static_cast<size_t>(NpcBone::COUNT)>& outMats) {
        float t = timeSec + rec.animPhase;
        float breath = std::sin(t * 1.85f);
        float sway = std::sin(t * 0.72f);
        float headIdleYaw = std::sin(t * 0.48f) * 0.10f + clamp(headTrackYaw, -0.58f, 0.58f);
        float headIdlePitch = std::sin(t * 0.65f + 1.1f) * 0.04f + clamp(headTrackPitch, -0.32f, 0.28f);

        float slim = clamp(rec.buildSlimness, 0.0f, 1.0f);
        float hipHalf = lerp(0.102f, 0.108f, slim);
        float shHalf = lerp(0.194f, 0.168f, slim);

        // Pose-specific joint Euler angles (pitch around X, yaw around Y, roll around Z; +pitch tilts top backward / limb forward)
        Vec3 pelvisOff{0.0f, 0.945f + breath * 0.004f, 0.0f};
        Quat qPelvis = Quat::fromEuler(0.0f, sway * 0.03f, 0.025f); // Natural contrapposto weight shift
        Quat qSpineL = Quat::fromEuler(-0.02f + breath * 0.012f, -sway * 0.02f, -0.02f);
        Quat qSpineU = Quat::fromEuler(-0.02f + breath * 0.018f, 0.03f, -0.01f);
        Quat qNeck   = Quat::fromEuler(headIdlePitch * 0.35f, headIdleYaw * 0.35f, 0.0f);
        Quat qHead   = Quat::fromEuler(headIdlePitch * 0.65f, headIdleYaw * 0.65f, std::sin(t * 0.52f) * 0.025f);

        // Default relaxed natural arms & stance legs
        Quat qLSh = Quat::identity(), qRSh = Quat::identity();
        Quat qLUp = Quat::fromEuler(0.08f, 0.0f, -0.10f - breath * 0.015f);
        Quat qLFo = Quat::fromEuler(0.26f, 0.0f,  0.04f);
        Quat qLHa = Quat::fromEuler(0.05f, 0.0f,  0.04f);

        Quat qRUp = Quat::fromEuler(0.06f, 0.0f,  0.11f + breath * 0.015f);
        Quat qRFo = Quat::fromEuler(0.28f, 0.0f, -0.04f);
        Quat qRHa = Quat::fromEuler(0.05f, 0.0f, -0.04f);

        Quat qLTh = Quat::fromEuler( 0.05f, -0.07f, -0.035f);
        Quat qLShn = Quat::fromEuler(-0.07f, 0.0f,  0.020f);
        Quat qLFt = Quat::fromEuler( 0.02f,  0.0f,  0.015f);

        Quat qRTh = Quat::fromEuler(-0.04f,  0.09f,  0.035f);
        Quat qRShn = Quat::fromEuler(-0.03f, 0.0f, -0.020f);
        Quat qRFt = Quat::fromEuler( 0.07f,  0.0f, -0.015f);

        switch (rec.pose) {
            case NpcPose::DatapadInspect:
                // Left hand holds glowing M-Slate tablet cleanly in front of chest; right hand reaches inward to tap!
                qSpineU = Quat::fromEuler(-0.04f + breath * 0.012f, -0.05f, 0.0f);
                qHead = Quat::fromEuler(-0.10f + headIdlePitch * 0.5f, headIdleYaw * 0.65f, 0.02f);
                qLUp = Quat::fromEuler(0.38f, -0.18f, -0.10f);
                qLFo = Quat::fromEuler(1.12f, -0.42f,  0.00f);
                qLHa = Quat::fromEuler(-0.12f, -0.15f, 0.15f);
                qRUp = Quat::fromEuler(0.32f,  0.22f,  0.10f);
                qRFo = Quat::fromEuler(1.06f + std::sin(t * 2.4f) * 0.05f, 0.48f, 0.00f);
                break;
            case NpcPose::ArmsCrossed:
                qLUp = Quat::fromEuler(0.42f, -0.36f, -0.12f);
                qLFo = Quat::fromEuler(1.22f, -0.68f,  0.00f);
                qRUp = Quat::fromEuler(0.40f,  0.38f,  0.12f);
                qRFo = Quat::fromEuler(1.26f,  0.65f,  0.00f);
                break;
            case NpcPose::GuardRifle:
                // Low-ready tactical carbine held naturally across front of chest!
                qPelvis = Quat::fromEuler(0.0f, 0.22f, 0.0f);
                qSpineU = Quat::fromEuler(-0.04f + breath * 0.012f, -0.16f, 0.0f);
                qRUp = Quat::fromEuler(0.44f,  0.16f,  0.12f);
                qRFo = Quat::fromEuler(1.08f,  0.26f,  0.00f);
                qRHa = Quat::fromEuler(-0.10f, -0.25f, 0.00f);
                qLUp = Quat::fromEuler(0.56f, -0.30f, -0.10f);
                qLFo = Quat::fromEuler(0.92f, -0.44f,  0.00f);
                qLTh = Quat::fromEuler( 0.12f, -0.12f, -0.05f);
                qLShn = Quat::fromEuler(-0.16f, 0.0f, 0.03f);
                qRTh = Quat::fromEuler(-0.08f,  0.14f,  0.05f);
                break;
            case NpcPose::WeldingWork:
                qSpineL = Quat::fromEuler(-0.08f, 0.05f, 0.0f);
                qRUp = Quat::fromEuler(0.76f + std::sin(t * 1.9f) * 0.05f, 0.14f + std::cos(t * 1.3f) * 0.05f, 0.08f);
                qRFo = Quat::fromEuler(0.66f,  0.18f, 0.00f);
                qLUp = Quat::fromEuler(0.44f, -0.22f, -0.12f);
                qLFo = Quat::fromEuler(0.88f, -0.32f,  0.00f);
                break;
            case NpcPose::EvaZeroGFloat:
                pelvisOff.y = 0.98f + std::sin(t * 1.1f) * 0.06f;
                qPelvis = Quat::fromEuler(-0.16f + std::sin(t * 0.8f) * 0.05f, std::cos(t * 0.6f) * 0.08f, std::sin(t * 0.5f) * 0.05f);
                qLTh = Quat::fromEuler(0.32f, -0.08f, -0.08f);
                qLShn = Quat::fromEuler(-0.46f, 0.0f, 0.02f);
                qRTh = Quat::fromEuler(0.22f, 0.10f, 0.08f);
                qRShn = Quat::fromEuler(-0.34f, 0.0f, -0.02f);
                qRUp = Quat::fromEuler(0.58f,  0.16f, 0.20f);
                qRFo = Quat::fromEuler(0.84f,  0.22f, 0.00f);
                qLUp = Quat::fromEuler(0.52f, -0.20f, -0.22f);
                qLFo = Quat::fromEuler(0.74f, -0.26f, 0.00f);
                break;
            case NpcPose::CommanderReady:
                qPelvis = Quat::fromEuler(0.0f, -0.10f, 0.03f);
                qSpineU = Quat::fromEuler(0.02f + breath * 0.015f, 0.08f, -0.02f);
                qRUp = Quat::fromEuler(0.06f, 0.12f, 0.24f);
                qRFo = Quat::fromEuler(0.52f, 0.35f, -0.32f);
                qLUp = Quat::fromEuler(0.42f, -0.14f, -0.10f);
                qLFo = Quat::fromEuler(0.98f, -0.34f, 0.00f);
                break;
            case NpcPose::IdleRelaxed:
            default:
                if (rec.prop == NpcPropMode::Mug) {
                    qRUp = Quat::fromEuler(0.34f, 0.16f, 0.08f);
                    qRFo = Quat::fromEuler(1.06f, 0.34f, 0.00f);
                }
                break;
        }

        // Compose hierarchical forward kinematics
        auto setBone = [&](NpcBone b, const Mat4& m) { outMats[static_cast<size_t>(b)] = m; };
        auto getBone = [&](NpcBone b) -> const Mat4& { return outMats[static_cast<size_t>(b)]; };

        float hs = rec.heightScale;
        Mat4 mRoot = Mat4::scale({hs, hs, hs});
        setBone(NpcBone::Pelvis,     mRoot * Mat4::trs(pelvisOff, qPelvis, {1, 1, 1}));
        setBone(NpcBone::SpineLower, getBone(NpcBone::Pelvis)     * Mat4::trs({0, 0.085f, 0}, qSpineL, {1, 1, 1}));
        setBone(NpcBone::SpineUpper, getBone(NpcBone::SpineLower) * Mat4::trs({0, 0.195f, 0}, qSpineU, {1, 1, 1}));
        setBone(NpcBone::Neck,       getBone(NpcBone::SpineUpper) * Mat4::trs({0, 0.274f, 0.005f}, qNeck, {1, 1, 1}));
        setBone(NpcBone::Head,       getBone(NpcBone::Neck)       * Mat4::trs({0, 0.044f, -0.003f}, qHead, {1.12f, 1.10f, 1.10f}));

        setBone(NpcBone::LShoulder,  getBone(NpcBone::SpineUpper) * Mat4::trs({-shHalf, 0.225f, 0.002f}, qLSh, {1, 1, 1}));
        setBone(NpcBone::LUpperArm,  getBone(NpcBone::LShoulder)  * Mat4::trs({0, 0, 0}, qLUp, {1, 1, 1}));
        setBone(NpcBone::LForearm,   getBone(NpcBone::LUpperArm)  * Mat4::trs({0, -0.285f, 0}, qLFo, {1, 1, 1}));
        setBone(NpcBone::LHand,      getBone(NpcBone::LForearm)   * Mat4::trs({0, -0.265f, 0}, qLHa, {1, 1, 1}));

        setBone(NpcBone::RShoulder,  getBone(NpcBone::SpineUpper) * Mat4::trs({ shHalf, 0.225f, 0.002f}, qRSh, {1, 1, 1}));
        setBone(NpcBone::RUpperArm,  getBone(NpcBone::RShoulder)  * Mat4::trs({0, 0, 0}, qRUp, {1, 1, 1}));
        setBone(NpcBone::RForearm,   getBone(NpcBone::RUpperArm)  * Mat4::trs({0, -0.285f, 0}, qRFo, {1, 1, 1}));
        setBone(NpcBone::RHand,      getBone(NpcBone::RForearm)   * Mat4::trs({0, -0.265f, 0}, qRHa, {1, 1, 1}));

        setBone(NpcBone::LThigh,     getBone(NpcBone::Pelvis)     * Mat4::trs({-hipHalf, -0.020f, 0}, qLTh, {1, 1, 1}));
        setBone(NpcBone::LShin,      getBone(NpcBone::LThigh)     * Mat4::trs({0, -0.430f, 0}, qLShn, {1, 1, 1}));
        setBone(NpcBone::LFoot,      getBone(NpcBone::LShin)      * Mat4::trs({0, -0.415f, 0}, qLFt, {1, 1, 1}));

        setBone(NpcBone::RThigh,     getBone(NpcBone::Pelvis)     * Mat4::trs({ hipHalf, -0.020f, 0}, qRTh, {1, 1, 1}));
        setBone(NpcBone::RShin,      getBone(NpcBone::RThigh)     * Mat4::trs({0, -0.430f, 0}, qRShn, {1, 1, 1}));
        setBone(NpcBone::RFoot,      getBone(NpcBone::RShin)      * Mat4::trs({0, -0.415f, 0}, qRFt, {1, 1, 1}));
    }

    // Cast real solar shadow map geometry for all opaque bones of an NPC
    static void drawNpcShadow(const NpcAsset& asset, const Mat4& worldModel,
                              const std::array<Mat4, static_cast<size_t>(NpcBone::COUNT)>& boneMats,
                              GLuint progShadow) {
        GLint locModel = gl::fn.GetUniformLocation(progShadow, "uModel");
        for (const auto& b : asset.opaqueParts) {
            Mat4 m = worldModel * boneMats[static_cast<size_t>(b.bone)];
            gl::fn.UniformMatrix4fv(locModel, 1, GL_FALSE, m.data());
            gl::fn.BindVertexArray(b.part.vao);
            glDrawElements(GL_TRIANGLES, b.part.indexCount, GL_UNSIGNED_INT, nullptr);
        }
    }

    // Render all opaque + transparent (clear polycarbonate visor) parts of an NPC with PBR/SSS/Hair/Eye shaders!
    static void drawNpc(const NpcAsset& asset, const Mat4& worldModel,
                        const std::array<Mat4, static_cast<size_t>(NpcBone::COUNT)>& boneMats,
                        GLuint progPbr, const MaterialLibrary& materials, bool isInterior) {
        auto drawPart = [&](const BonePartBinding& b) {
            const MeshPart& part = b.part;
            Mat4 m = worldModel * boneMats[static_cast<size_t>(b.bone)];
            int flags = part.materialFlags;
            if (part.material == MaterialId::HumanSkin) flags |= 8;
            if (part.material == MaterialId::HumanHair) flags |= 16;
            if (part.material == MaterialId::HumanEye)  flags |= 64;

            gl::fn.UniformMatrix4fv(gl::fn.GetUniformLocation(progPbr, "uModel"), 1, GL_FALSE, m.data());
            gl::fn.Uniform3f(gl::fn.GetUniformLocation(progPbr, "uTint"), part.tint.x, part.tint.y, part.tint.z);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPbr, "uRoughnessScale"), part.roughnessScale);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPbr, "uMetallicScale"), part.metallicScale);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPbr, "uNormalStrength"), part.normalStrength);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPbr, "uUVScale"), part.uvScale);
            gl::fn.Uniform1i(gl::fn.GetUniformLocation(progPbr, "uIsInterior"), isInterior ? 1 : 0);
            gl::fn.Uniform1i(gl::fn.GetUniformLocation(progPbr, "uIsMfdScreen"), 0);
            gl::fn.Uniform1i(gl::fn.GetUniformLocation(progPbr, "uMaterialFlags"), flags);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPbr, "uWearAmount"), asset.recipe.wear);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPbr, "uDamageAmount"), 0.0f);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPbr, "uWeldAmount"), 0.0f);
            gl::fn.Uniform3f(gl::fn.GetUniformLocation(progPbr, "uEmissiveColor"), part.emissiveColor.x, part.emissiveColor.y, part.emissiveColor.z);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPbr, "uEmissiveBoost"), part.emissiveBoost);

            const auto& mat = materials.mats[static_cast<size_t>(part.material)];
            gl::fn.ActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, mat.albedo);
            gl::fn.ActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, mat.normal);
            gl::fn.ActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, mat.orm);
            gl::fn.ActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, mat.emissive);

            gl::fn.BindVertexArray(part.vao);
            glDrawElements(GL_TRIANGLES, part.indexCount, GL_UNSIGNED_INT, nullptr);
        };

        for (const auto& b : asset.opaqueParts) drawPart(b);

        if (!asset.transparentParts.empty()) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glDepthMask(GL_FALSE);
            for (const auto& b : asset.transparentParts) drawPart(b);
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
        }
    }
};

} // namespace meridian
