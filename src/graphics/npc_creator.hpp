#pragma once

#include "../core/math_types.hpp"
#include "../core/noise.hpp"
#include "../sim/gear_fps.hpp"
#include "gl_loader.hpp"
#include "mesh_builder.hpp"
#include "npc_anatomy.hpp"
#include "proc_textures.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace meridian {

// ============================================================================
//  PROJECT MERIDIAN — STREAMLINED PHOTOREALISTIC NPC RENDERER & CREATOR
//  Pure C++20 + OpenGL 3.3 Core:
//  - Signed-distance-field anatomical sculpting (skull, orbits, eyelids, nose,
//    lips, ears, hands, boots) meshed with sparse Surface Nets + Newton projection
//  - Wet corneal eyeballs, strand-card brows & lashes, flow-mapped hair volumes
//  - Draped SDF garments & face/neck skin GPU-skinned to the rig (4 weights/vertex)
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
    struct SkinnedPart {
        MeshPart part;
        GLuint skinVbo = 0; // bone indices + weights (attribs 5/6)
    };
    NpcRecipe recipe;
    std::vector<BonePartBinding> opaqueParts;
    std::vector<BonePartBinding> transparentParts; // Clear polycarbonate helmet domes
    std::vector<SkinnedPart> skinnedParts;          // GPU-skinned skin & garments
    std::array<Mat4, 19> bindInv{};                 // inverse bind matrices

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
        for (auto& s : skinnedParts) {
            if (s.part.vao) gl::fn.DeleteVertexArrays(1, &s.part.vao);
            if (s.part.vbo) gl::fn.DeleteBuffers(1, &s.part.vbo);
            if (s.part.ebo) gl::fn.DeleteBuffers(1, &s.part.ebo);
            if (s.skinVbo) gl::fn.DeleteBuffers(1, &s.skinVbo);
        }
        skinnedParts.clear();
    }
};

// ============================================================================
//  SDF-SCULPTED PHOTOREAL CHARACTER BUILDER
//  Every organic surface (head, face, neck, hair, beard, hands, garments, boots,
//  armour) is sculpted as a signed distance field in npc_anatomy.hpp, meshed
//  with Surface Nets + Newton projection, painted per-vertex (pigment, cavity
//  AO, flow UVs) and either GPU-skinned (skin & cloth) or rigidly bound to a bone.
// ============================================================================
class NpcMeshSculptor {
public:
    struct Res {
        float head, hair, hand, cloth, boot, plate;
    };
    // detail 1 = hero (studio / named crew close-ups), 0 = background extras
    static Res resolution(float detail) {
        float d = clamp(detail, 0.0f, 1.0f);
        return {lerp(0.0024f, 0.0015f, d), lerp(0.0028f, 0.0017f, d), lerp(0.0021f, 0.0012f, d),
                lerp(0.0085f, 0.0046f, d), lerp(0.0048f, 0.0032f, d), lerp(0.0048f, 0.0034f, d)};
    }

    static AnatomyParams anatomyFor(const NpcRecipe& r) {
        AnatomyParams ap;
        ap.slim = clamp(r.buildSlimness, 0.0f, 1.0f);
        ap.masc = 1.0f - ap.slim;
        ap.jaw = r.jawWidth;
        ap.cheek = r.cheekHeight;
        ap.hairStyle = r.hairStyle;
        ap.facialHair = r.facialHair;
        uint32_t h = 2166136261u;
        for (char c : r.displayName) h = (h ^ static_cast<uint8_t>(c)) * 16777619u;
        ap.seed = h;
        return ap;
    }

    // ---------------------------------------------------------------- upload helpers
    static void emitRigid(NpcAsset& a, NpcBone bone, const RawMeshBuilder& b, MaterialId mat, const Vec3& tint,
                          float rough = 1.0f, float metal = 1.0f, float normStr = 1.0f, const Vec3& emCol = {0, 0, 0},
                          float emBoost = 1.0f, float uvSc = 1.0f, int flags = 0, bool transparent = false) {
        if (b.indices.empty()) return;
        MeshPart p = b.upload(mat, tint, rough, metal, normStr, emCol, emBoost, uvSc, false, false, -1, 0, flags);
        if (transparent) a.transparentParts.push_back({bone, p});
        else a.opaqueParts.push_back({bone, p});
    }

    static void emitSkinned(NpcAsset& a, const RawMeshBuilder& b, const std::vector<SkinWeights>& w, MaterialId mat,
                            const Vec3& tint, float rough, float metal, float normStr, float uvSc, int flags) {
        if (b.indices.empty() || w.size() != b.verts.size()) return;
        MeshPart p = b.upload(mat, tint, rough, metal, normStr, {0, 0, 0}, 1.0f, uvSc, false, false, -1, 0, flags);
        std::vector<float> data(b.verts.size() * 8);
        for (size_t i = 0; i < w.size(); ++i)
            for (int k = 0; k < 4; ++k) {
                data[i * 8 + k] = w[i].idx[k];
                data[i * 8 + 4 + k] = w[i].w[k];
            }
        GLuint vbo = 0;
        gl::fn.GenBuffers(1, &vbo);
        gl::fn.BindVertexArray(p.vao);
        gl::fn.BindBuffer(GL_ARRAY_BUFFER, vbo);
        gl::fn.BufferData(GL_ARRAY_BUFFER, data.size() * sizeof(float), data.data(), GL_STATIC_DRAW);
        gl::fn.EnableVertexAttribArray(5);
        gl::fn.VertexAttribPointer(5, 4, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
        gl::fn.EnableVertexAttribArray(6);
        gl::fn.VertexAttribPointer(6, 4, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(4 * sizeof(float)));
        gl::fn.BindVertexArray(0);
        a.skinnedParts.push_back({p, vbo});
    }

    // Scale-normalised SDF cavity occlusion (robust to non-Euclidean smooth-union fields)
    template <class F>
    static float sdfAO(const F& f, const Vec3& p, const Vec3& n, float h0, float strength) {
        float slope = std::max(f(p + n * (h0 * 0.5f)) / (h0 * 0.5f), 0.25f);
        float occ = 0.0f;
        for (int i = 1; i <= 3; ++i) {
            float h = h0 * static_cast<float>(i);
            occ += (h * slope - f(p + n * h)) / static_cast<float>(i);
        }
        return clamp(1.0f - occ * strength, 0.35f, 1.0f);
    }
    static float vc(float linear) { return std::pow(std::max(linear, 0.0f), 1.0f / 1.8f); }

    // Mesh an SDF in bind space and bind it rigidly to one bone
    template <class F>
    static void buildRigidSdf(NpcAsset& asset, NpcBone bone, const HumanBindPose& bp, const F& f, const Vec3& bmin,
                              const Vec3& bmax, float cell, MaterialId mat, const Vec3& tint, float rough, float metal,
                              float normStr, float uvSc, int flags) {
        sdf::SdfMesh m = sdf::polygonize(f, bmin, bmax, cell);
        if (m.empty()) return;
        RawMeshBuilder b;
        appendSdfMesh(b, m, [&](Vertex& v) {
            float ao = sdfAO(f, v.pos, v.normal, 0.004f, 28.0f);
            v.color = {ao, ao, ao, 0.0f};
        });
        transformBuilder(b, 0, bp.inv[static_cast<size_t>(bone)]);
        emitRigid(asset, bone, b, mat, tint, rough, metal, normStr, {0, 0, 0}, 1.0f, uvSc, flags | 128);
    }

    // Mesh a garment SDF in bind space and GPU-skin it to the body capsules
    template <class F>
    static void buildGarment(NpcAsset& asset, const F& g, const Vec3& bmin, const Vec3& bmax, float cell,
                             const std::vector<BoneCapsule>& caps, MaterialId mat, const Vec3& tint, float rough,
                             float normStr, float uvSc, int flags) {
        sdf::SdfMesh m = sdf::polygonize(g, bmin, bmax, cell);
        if (m.empty()) return;
        RawMeshBuilder b;
        appendSdfMesh(b, m, [&](Vertex& v) {
            float ao = sdfAO(g, v.pos, v.normal, std::max(cell * 1.3f, 0.006f), 22.0f);
            float c = vc(ao);
            v.color = {c, c, c, 0.0f};
        });
        std::vector<SkinWeights> w(b.verts.size());
        sdf::parallelFor(static_cast<int>(b.verts.size()), [&](int i) { w[static_cast<size_t>(i)] = capsuleWeights(b.verts[static_cast<size_t>(i)].pos, caps); });
        emitSkinned(asset, b, w, mat, tint, rough, 0.15f, normStr, uvSc, flags | 128);
    }

    // ---------------------------------------------------------------- eyes, brows & lashes
    static void addEyeball(RawMeshBuilder& b, const HeadSculpt& head, float side) {
        const int S = 30, R = 40;
        const Vec3 c{head.eyeC.x * side, head.eyeC.y, head.eyeC.z};
        const float r0 = head.eyeR - 0.00012f;
        auto posAt = [&](float th, float ph) {
            Vec3 d{std::sin(th) * std::cos(ph), std::sin(th) * std::sin(ph), -std::cos(th)};
            float k = 1.0f - smoothstep(0.0f, 0.62f, th);
            return c + d * (r0 + 0.00105f * k * k); // corneal bulge over the iris
        };
        uint32_t base = static_cast<uint32_t>(b.verts.size());
        for (int i = 0; i <= S; ++i) {
            float th = 0.80f * PIf * std::pow(static_cast<float>(i) / S, 1.2f);
            for (int j = 0; j <= R; ++j) {
                float ph = 2.0f * PIf * static_cast<float>(j) / R;
                Vec3 p = posAt(th, ph);
                Vec3 d = (p - c).normalized();
                Vec3 n = d;
                if (i > 0) {
                    Vec3 dth = posAt(th + 0.002f, ph) - posAt(th - 0.002f, ph);
                    Vec3 dph = posAt(th, ph + 0.002f) - posAt(th, ph - 0.002f);
                    Vec3 nn = dph.cross(dth);
                    if (nn.lengthSq() > 1e-14f) n = nn.normalized();
                    if (n.dot(d) < 0.0f) n = n * -1.0f;
                }
                float rUV = std::min(th * 0.435f, 0.5f);
                Vec2 uv{0.5f + rUV * std::cos(ph), 0.5f + rUV * std::sin(ph)};
                // Lid-margin occlusion, upper-lid shadow & pink canthi
                Vec3 probe = p + d * 0.0018f;
                float ao = smoothstep(-0.0004f, 0.0040f, head(probe));
                float el = std::asin(clamp(d.y, -1.0f, 1.0f));
                ao *= 1.0f - 0.30f * smoothstep(-0.05f, 0.32f, el);
                ao = 0.30f + 0.70f * ao;
                float az = std::atan2(d.x * side, -d.z);
                float pink = smoothstep(0.42f, 0.95f, std::fabs(az));
                Vec4 col{ao, ao * lerp(1.0f, 0.84f, pink), ao * lerp(1.0f, 0.80f, pink), 0.0f};
                b.verts.push_back({p, n, uv, RawMeshBuilder::computeTangentForNormal(n), col});
            }
        }
        for (int i = 0; i < S; ++i)
            for (int j = 0; j < R; ++j) {
                uint32_t a0 = base + i * (R + 1) + j, a1 = a0 + 1, b0 = a0 + (R + 1), b1 = b0 + 1;
                auto tri = [&](uint32_t x, uint32_t y, uint32_t z) {
                    Vec3 nn = (b.verts[y].pos - b.verts[x].pos).cross(b.verts[z].pos - b.verts[x].pos);
                    if (nn.dot(b.verts[x].pos - c) < 0.0f) std::swap(y, z);
                    b.indices.push_back(x); b.indices.push_back(y); b.indices.push_back(z);
                };
                if (i > 0) tri(a0, a1, b1);
                tri(a0, b1, b0);
            }
    }

    static float rnd(uint32_t& s) {
        s = s * 1664525u + 1013904223u;
        return static_cast<float>((s >> 8) & 0xFFFFFFu) / 16777215.0f;
    }

    static void addBrows(RawMeshBuilder& b, const HeadSculpt& head, float masc, uint32_t seed, const Vec4& col) {
        uint32_t s = seed * 7919u + 17u;
        for (float side : {-1.0f, 1.0f}) {
            const int N = 170;
            for (int k = 0; k < N; ++k) {
                float bt = std::pow(rnd(s), 0.85f);
                float x = 0.0105f + bt * 0.046f;
                float byc = 0.0236f + std::sin(bt * PIf) * lerp(0.0048f, 0.0034f, masc) - bt * 0.0020f;
                float bh = lerp(0.0044f, 0.0017f, bt) * lerp(0.85f, 1.15f, masc);
                float y = byc + (rnd(s) - 0.5f) * bh * 1.5f;
                Vec3 root = sdf::marchToSurface(head, {side * x, y, -0.20f}, {0, 0, 1}, 0.3f);
                Vec3 n = sdf::gradient(head, root, 0.0005f);
                float up = lerp(0.95f, -0.18f, smoothstep(0.0f, 0.85f, bt)) + (rnd(s) - 0.5f) * 0.35f;
                Vec3 g{side * (0.30f + 0.70f * smoothstep(0.02f, 0.30f, bt)), up, 0.0f};
                g = (g - n * g.dot(n)).normalized();
                float len = lerp(0.0055f, 0.0085f, rnd(s)) * (1.0f - 0.3f * bt);
                Vec3 pts[4];
                for (int i = 0; i < 4; ++i) {
                    float f = static_cast<float>(i) / 3.0f;
                    Vec3 p = root + g * (len * f);
                    p -= sdf::gradient(head, p, 0.0005f) * head(p); // hug the brow ridge
                    pts[i] = p + n * (0.00025f + 0.00055f * std::sin(f * PIf));
                }
                float shade = 0.75f + 0.35f * rnd(s);
                addStrand(b, pts, 4, n, 0.00017f, false, {col.x * shade, col.y * shade, col.z * shade, 0.0f});
            }
        }
    }

    static void addLashes(RawMeshBuilder& b, const HeadSculpt& head, uint32_t seed, const Vec4& col) {
        uint32_t s = seed * 104729u + 3u;
        for (float side : {-1.0f, 1.0f}) {
            for (int lid = 0; lid < 2; ++lid) {
                bool upper = lid == 0;
                int N = upper ? 70 : 34;
                for (int k = 0; k < N; ++k) {
                    float t = (static_cast<float>(k) + rnd(s) * 0.8f) / N;
                    float az = lerp(-0.92f, 1.02f, t);
                    float el = upper ? HeadSculpt::upperEl(az) : HeadSculpt::lowerEl(az);
                    Vec3 dE{std::sin(az) * std::cos(el), std::sin(el), -std::cos(az) * std::cos(el)};
                    Vec3 root = head.eyeC + dE * (head.eyeR + 0.0026f);
                    float bell = std::sin(clamp(t, 0.0f, 1.0f) * PIf);
                    float len = upper ? lerp(0.0045f, 0.0098f, bell) : lerp(0.0025f, 0.0052f, bell);
                    len *= 0.85f + 0.3f * rnd(s);
                    Vec3 upv{0.0f, upper ? 1.0f : -1.0f, 0.0f};
                    Vec3 out = (dE * 0.55f + Vec3{0.0f, 0.0f, -0.45f} + Vec3{0.12f * (t - 0.4f), 0.0f, 0.0f}).normalized();
                    Vec3 pts[5];
                    for (int i = 0; i < 5; ++i) {
                        float f = static_cast<float>(i) / 4.0f;
                        Vec3 p = root + out * (len * f) + upv * (len * 0.62f * f * f);
                        pts[i] = {p.x * side, p.y, p.z};
                    }
                    Vec3 lidT{std::cos(az) * side, 0.0f, std::sin(az)};
                    Vec3 dir = (pts[1] - pts[0]).normalized();
                    Vec3 n = lidT.cross(dir).normalized();
                    if (n.z > 0.0f) n = n * -1.0f;
                    addStrand(b, pts, 5, n, 0.00012f, true, col);
                }
            }
        }
    }

    // ---------------------------------------------------------------- hair volumes
    template <class F>
    static void buildHairMesh(RawMeshBuilder& b, const F& f, const HeadSculpt& head, const Vec3& bmin, const Vec3& bmax,
                              float cell, const HairSculpt* flow, bool beard) {
        sdf::SdfMesh m = sdf::polygonize(f, bmin, bmax, cell);
        if (m.empty()) return;
        size_t i0 = b.indices.size();
        const float uRep = beard ? 1.0f : 30.0f;
        appendSdfMesh(b, m, [&](Vertex& v) {
            const Vec3& p = v.pos;
            Vec3 n = v.normal;
            Vec3 flowDir;
            if (!beard && flow) {
                float u, w;
                flow->flowUV(p, u, w);
                v.uv = {u * uRep, w * 7.0f};
                Vec3 d = (p - Vec3{0.0f, 0.03f, 0.01f}).normalized();
                flowDir = d * d.dot(flow->pole) - flow->pole;
            } else {
                v.uv = {std::atan2(p.x, -p.z) * 9.0f, p.y * 55.0f};
                flowDir = {0.0f, -1.0f, -0.25f};
            }
            flowDir = flowDir - n * flowDir.dot(n);
            if (flowDir.lengthSq() < 1e-10f) flowDir = [&]{ Vec4 t4 = RawMeshBuilder::computeTangentForNormal(n); return Vec3{t4.x, t4.y, t4.z}; }();
            flowDir = flowDir.normalized();
            Vec3 T = flowDir.cross(n).normalized(); // bitangent = cross(N, T) = flow direction
            v.tangent = {T.x, T.y, T.z, 1.0f};
            // Root darkening (depth above scalp), clump AO & per-strand value variation
            float depth = head(p);
            float root = lerp(0.50f, 1.0f, smoothstep(0.0f, beard ? 0.004f : 0.007f, depth));
            float ao = sdfAO(f, p, n, 0.0016f, 60.0f);
            float var = 0.86f + 0.28f * sdf::vnoise(p * 900.0f, 71u);
            float c = vc(root * ao * var);
            v.color = {c, c, c, 0.0f};
        });
        if (!beard) fixUvSeams(b, i0, uRep);
    }

    // ---------------------------------------------------------------- main build
    static NpcAsset buildNpcAsset(const NpcRecipe& rawRec, float detail = 1.0f) {
        NpcAsset asset;
        asset.recipe = rawRec;
        const NpcRecipe& rec = asset.recipe;
        const Res R = resolution(detail);
        const AnatomyParams ap = anatomyFor(rec);
        const HumanBindPose bp = makeBindPose(ap.slim);
        for (size_t i = 0; i < 19; ++i) asset.bindInv[i] = bp.inv[i];
        auto J = [&](int bi) { return bp.joint[static_cast<size_t>(bi)]; };
        auto toBone = [&](NpcBone bn, const Vec3& pBind) { return bp.inv[static_cast<size_t>(bn)].transformPoint(pBind); };

        const bool isEva = rec.outfit == NpcOutfitStyle::EvaPressureSuit;
        const bool isTac = rec.outfit == NpcOutfitStyle::TacticalArmor;
        const bool isJacket = rec.outfit == NpcOutfitStyle::OfficerJacket;
        const bool isCoverall = rec.outfit == NpcOutfitStyle::FlightCoverall;
        const bool showFace = rec.helmet == NpcHelmetMode::None || rec.helmet == NpcHelmetMode::ClearBubble;
        const bool bareHands = !isEva && !isTac;
        const Vec3 suitCol = rec.primaryColor, secCol = rec.secondaryColor, accCol = rec.accentColor;
        const Vec3 skinLin = srgbToLin(rec.skinTone), hairLin = srgbToLin(rec.hairColor);
        const Vec3 hc = bp.headCenter; // head-local origin in bind space
        const Mat4 headLocalToBone = bp.inv[4] * Mat4::translate(hc);

        HeadSculpt head;
        head.init(ap);
        BodySculpt body;
        body.init(&bp, ap);
        body.head = &head;
        const std::vector<BoneCapsule> caps = bodyBoneCapsules(bp);

        // ==================== 1. HEAD, FACE & NECK SKIN (GPU-skinned Head/Neck/Spine) ====================
        int hairStyle = ((rec.hairStyle % 6) + 6) % 6;
        HairSculpt hair;
        hair.init(&head, std::min(hairStyle, 4), ap.masc);
        if (showFace) {
            sdf::SdfMesh m = sdf::polygonize(head, {-0.125f, -0.25f, -0.13f}, {0.125f, 0.138f, 0.13f}, R.head);
            RawMeshBuilder skin;
            const float scalpAmt = (hairStyle == 4 || hairStyle == 5) ? 0.92f : (hairStyle == 0 ? 0.85f : 0.70f);
            appendSdfMesh(skin, m, [&](Vertex& v) {
                float browM[1] = {0.0f};
                float scalp = hair.inHair(v.pos) * scalpAmt;
                Vec3 mul = head.paint(v.pos, v.normal, skinLin, hairLin, rec.facialHair, browM, scalp);
                v.color = paintToVColor(mul);
                v.pos = v.pos + hc;
            });
            std::vector<SkinWeights> w(skin.verts.size());
            for (size_t i = 0; i < w.size(); ++i) w[i] = headNeckWeights(skin.verts[i].pos, bp);
            emitSkinned(asset, skin, w, MaterialId::HumanSkin, rec.skinTone, 1.0f, 0.0f, 0.85f, 16.0f, 8 | 128);

            // Eyes (wet cornea, iris parallax UVs, lid occlusion) + brows & lashes, rigid on the Head bone
            RawMeshBuilder eyes, brows;
            addEyeball(eyes, head, -1.0f);
            addEyeball(eyes, head, 1.0f);
            transformBuilder(eyes, 0, headLocalToBone);
            emitRigid(asset, NpcBone::Head, eyes, MaterialId::HumanEye, rec.eyeColor, 0.85f, 0.0f, 0.4f, {0, 0, 0}, 1.0f, 1.0f, 64);
            Vec4 browCol{vc(0.85f), vc(0.85f), vc(0.85f), 0.0f};
            addBrows(brows, head, ap.masc, ap.seed, browCol);
            addLashes(brows, head, ap.seed, {vc(0.35f), vc(0.35f), vc(0.35f), 0.0f});
            transformBuilder(brows, 0, headLocalToBone);
            emitRigid(asset, NpcBone::Head, brows, MaterialId::HumanHair, rec.hairColor * 0.82f, 0.95f, 0.1f, 0.6f, {0, 0, 0}, 1.0f, 1.0f, 16);

            // Scalp hair volume & facial hair
            RawMeshBuilder hairMesh;
            bool capOn = hairStyle == 5;
            if (hairStyle <= 3)
                buildHairMesh(hairMesh, hair, head, {-0.112f, -0.10f, -0.135f}, {0.112f, 0.150f, 0.162f}, R.hair, &hair, false);
            if (rec.facialHair >= 2) {
                BeardSculpt beard{&head, rec.facialHair};
                buildHairMesh(hairMesh, beard, head, {-0.09f, -0.165f, -0.14f}, {0.09f, 0.002f, 0.07f}, R.hair, nullptr, true);
            }
            transformBuilder(hairMesh, 0, headLocalToBone);
            emitRigid(asset, NpcBone::Head, hairMesh, MaterialId::HumanHair, rec.hairColor, 1.45f, 0.1f, 0.65f, {0, 0, 0}, 1.0f, 1.0f, 16);

            // Snoopy comms cap (fabric skull cap, padded ear cups, boom mic)
            if (capOn) {
                auto capF = [&](const Vec3& p) {
                    float h = head(p);
                    float d = std::max(h - 0.0060f, -(h - 0.0004f));
                    d = sdf::smax(d, -sdf::ellipsoid(p, {0.0f, -0.030f, -0.105f}, {0.060f, 0.078f, 0.085f}), 0.006f);
                    d = sdf::smax(d, -0.115f - p.y + 0.10f * smoothstep(0.02f, -0.06f, p.z), 0.004f);
                    return d;
                };
                RawMeshBuilder capB, cupB;
                sdf::SdfMesh cm = sdf::polygonize(capF, {-0.115f, -0.13f, -0.13f}, {0.115f, 0.145f, 0.14f}, R.hair * 1.4f);
                appendSdfMesh(capB, cm, [&](Vertex& v) {
                    float ao = sdfAO(capF, v.pos, v.normal, 0.003f, 40.0f);
                    float c = vc(ao);
                    v.color = {c, c, c, 0.0f};
                });
                for (float sx : {-1.0f, 1.0f}) {
                    Vec3 ec{sx * 0.084f, -0.012f, 0.012f};
                    cupB.addCylinder(ec - Vec3{sx * 0.004f, 0, 0}, ec + Vec3{sx * 0.020f, 0, 0}, 0.031f, 0.028f, 20);
                    cupB.addTorus(ec + Vec3{sx * 0.004f, 0, 0}, {1, 0, 0}, 0.029f, 0.006f, 20, 8);
                }
                cupB.addCylinder({0.098f, -0.020f, 0.0f}, {0.070f, -0.062f, -0.080f}, 0.0028f, 0.0024f, 8);
                cupB.addSphere({0.040f, -0.070f, -0.100f}, 0.0065f, 8, 10);
                transformBuilder(capB, 0, headLocalToBone);
                transformBuilder(cupB, 0, headLocalToBone);
                emitRigid(asset, NpcBone::Head, capB, MaterialId::BallisticFabric, Vec3{0.86f, 0.84f, 0.80f}, 0.95f, 0.1f, 0.8f, {0, 0, 0}, 1.0f, 9.0f, 4 | 128);
                emitRigid(asset, NpcBone::Head, cupB, MaterialId::DarkComposite, {0.20f, 0.21f, 0.23f}, 0.7f, 0.3f, 0.8f);
            }

            // Subtle titanium comms earpiece for bare-headed crew
            if (rec.helmet == NpcHelmetMode::None && rec.hasEarpiece && !capOn) {
                RawMeshBuilder earpiece, led;
                const Vec3 earPos{0.086f, -0.010f, 0.006f};
                earpiece.addChamferedBox(earPos, {0.0065f, 0.016f, 0.010f}, 0.003f);
                earpiece.addCylinder(earPos + Vec3{-0.002f, -0.012f, -0.006f}, Vec3{0.068f, -0.050f, -0.062f}, 0.0018f, 0.0015f, 6);
                led.addSphere(earPos + Vec3{0.0066f, 0.006f, -0.004f}, 0.0022f, 6, 6, {rec.visorGlowColor.x, rec.visorGlowColor.y, rec.visorGlowColor.z, 1.0f});
                transformBuilder(earpiece, 0, headLocalToBone);
                transformBuilder(led, 0, headLocalToBone);
                emitRigid(asset, NpcBone::Head, earpiece, MaterialId::TitaniumTruss, {0.65f, 0.68f, 0.72f}, 0.35f, 0.92f, 0.6f);
                emitRigid(asset, NpcBone::Head, led, MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {1, 1, 1}, 5.5f);
            }
        } else {
            // Under-helmet thermal comms hood around the neck
            RawMeshBuilder hood;
            hood.addCylinder({0.0f, -0.04f, 0.004f}, {0.0f, 0.12f, 0.002f}, 0.060f * body.nw, 0.056f * body.nw, 20);
            emitRigid(asset, NpcBone::Neck, hood, MaterialId::BallisticFabric, {0.16f, 0.17f, 0.19f}, 0.95f, 0.1f, 0.8f, {0, 0, 0}, 1.0f, 6.0f, 4);
        }

        // ==================== 2. HELMETS (rigid, Head bone; sized around the sculpted skull) ====================
        const Vec3 hcL{0.0f, 0.088f, 0.0f};
        if (rec.helmet == NpcHelmetMode::ClearBubble || rec.helmet == NpcHelmetMode::GoldEva) {
            RawMeshBuilder shell, darkRim, lampGlow, visor;
            size_t v0 = shell.verts.size(), i0 = shell.indices.size();
            const int stacks = 22, slices = 34;
            for (int i = 0; i <= stacks; ++i) {
                float v = static_cast<float>(i) / stacks;
                float phi = lerp(0.06f * PIf, 0.88f * PIf, v);
                float sp = std::sin(phi), cp = std::cos(phi);
                for (int j = 0; j <= slices; ++j) {
                    float u = static_cast<float>(j) / slices;
                    float th = lerp(0.37f * PIf, 1.63f * PIf, u);
                    Vec3 pos = hcL + Vec3{sp * std::sin(th) * 0.170f, cp * 0.176f, -sp * std::cos(th) * 0.183f};
                    shell.verts.push_back({pos, {0, 1, 0}, {u * 2.0f, v * 2.0f}, {1, 0, 0, 1}, {1, 1, 1, 0}});
                }
            }
            int cols = slices + 1;
            for (int i = 0; i < stacks; ++i)
                for (int j = 0; j < slices; ++j) {
                    uint32_t a = static_cast<uint32_t>(v0 + i * cols + j), c = a + 1;
                    uint32_t d = static_cast<uint32_t>(v0 + (i + 1) * cols + j + 1), e = d - 1;
                    shell.indices.insert(shell.indices.end(), {a, c, d, a, d, e});
                }
            // Smooth normals for the shell
            for (size_t k = v0; k < shell.verts.size(); ++k) shell.verts[k].normal = {0, 0, 0};
            for (size_t k = i0; k + 2 < shell.indices.size(); k += 3) {
                Vertex& A = shell.verts[shell.indices[k]]; Vertex& B = shell.verts[shell.indices[k + 1]]; Vertex& C = shell.verts[shell.indices[k + 2]];
                Vec3 fn = (B.pos - A.pos).cross(C.pos - A.pos);
                A.normal += fn; B.normal += fn; C.normal += fn;
            }
            for (size_t k = v0; k < shell.verts.size(); ++k) {
                Vec3 out = shell.verts[k].pos - hcL;
                Vec3 n = shell.verts[k].normal.lengthSq() > 1e-14f ? shell.verts[k].normal.normalized() : out.normalized();
                if (n.dot(out) < 0.0f) n = n * -1.0f;
                shell.verts[k].normal = n;
                shell.verts[k].tangent = RawMeshBuilder::computeTangentForNormal(n);
            }
            darkRim.addTorus(hcL + Vec3{0.0f, -0.118f, 0.0f}, {0, 1, 0}, 0.140f, 0.012f, 32, 10);
            for (float sx : {-1.0f, 1.0f}) {
                darkRim.addChamferedBox(hcL + Vec3{sx * 0.165f, 0.020f, -0.026f}, {0.016f, 0.022f, 0.040f}, 0.005f);
                lampGlow.addSphere(hcL + Vec3{sx * 0.167f, 0.020f, -0.066f}, 0.010f, 8, 8, {0.95f, 0.96f, 1.0f, 1.0f});
            }
            visor.addSphere(hcL + Vec3{0.0f, 0.0f, -0.018f}, 0.163f, 30, 40);
            if (rec.helmet == NpcHelmetMode::ClearBubble)
                emitRigid(asset, NpcBone::Head, visor, MaterialId::GlassCanopy, {0.95f, 0.98f, 1.0f}, 0.04f, 0.05f, 0.2f, {0, 0, 0}, 1.0f, 1.0f, 32, true);
            else
                emitRigid(asset, NpcBone::Head, visor, MaterialId::KaptonGold, {1.0f, 0.86f, 0.44f}, 0.10f, 1.0f, 0.16f);
            emitRigid(asset, NpcBone::Head, shell, MaterialId::PaintedAlloy, isEva ? Vec3{0.86f, 0.86f, 0.84f} : suitCol * 1.10f, 0.42f, 0.55f, 0.72f);
            emitRigid(asset, NpcBone::Head, darkRim, MaterialId::TitaniumTruss, {0.58f, 0.62f, 0.66f}, 0.38f, 0.88f, 0.7f);
            emitRigid(asset, NpcBone::Head, lampGlow, MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.1f, 0.1f, 0.1f, {1, 1, 1}, 5.5f);
        } else if (rec.helmet == NpcHelmetMode::TacticalSealed) {
            RawMeshBuilder shell, darkMask, visorStrip;
            const float k = 1.13f;
            Vec3 c = hcL + Vec3{0.0f, -0.010f, 0.0f};
            shell.addOctagonalHull(c + Vec3{0, 0.02f * k, 0.0f}, 0.145f * k, -0.138f * k, 0.125f * k, 0.118f * k, 0.095f * k, 0.092f * k, 0.32f, {1, 1, 1, 0}, 2.0f);
            darkMask.addChamferedBox(c + Vec3{0, -0.045f * k, -0.095f * k}, Vec3{0.078f, 0.058f, 0.056f} * k, 0.016f, Quat::fromEuler(0.16f, 0, 0));
            for (float sx : {-1.0f, 1.0f})
                darkMask.addCylinder(c + Vec3{sx * 0.056f, -0.056f, -0.125f} * k, c + Vec3{sx * 0.072f, -0.068f, -0.155f} * k, 0.022f * k, 0.020f * k, 12);
            darkMask.addCylinder(c + Vec3{0.118f, 0.02f, 0.02f} * k, c + Vec3{0.125f, 0.24f, 0.02f} * k, 0.005f, 0.003f, 6);
            visorStrip.addChamferedBox(c + Vec3{0, 0.022f, -0.128f} * k, Vec3{0.088f, 0.022f, 0.022f} * k, 0.008f, Quat::identity(), {rec.visorGlowColor.x, rec.visorGlowColor.y, rec.visorGlowColor.z, 1.0f});
            emitRigid(asset, NpcBone::Head, shell, MaterialId::PaintedAlloy, secCol * 1.15f, 0.48f, 0.72f, 0.85f);
            emitRigid(asset, NpcBone::Head, darkMask, MaterialId::DarkComposite, {0.26f, 0.28f, 0.32f}, 0.62f, 0.68f, 0.9f);
            emitRigid(asset, NpcBone::Head, visorStrip, MaterialId::DarkComposite, {0.05f, 0.05f, 0.05f}, 0.08f, 0.2f, 0.1f, {1, 1, 1}, 4.8f);
        }

        // ==================== 3. GARMENTS (draped SDF cloth, GPU-skinned) ====================
        const Vec3 cMin{-0.47f, 0.10f, -0.23f}, cMax{0.47f, 1.60f, 0.25f};
        const MaterialId fabric = MaterialId::BallisticFabric;
        GarmentSculpt outerG;
        if (isJacket) {
            GarmentSculpt jacket, pants, neck;
            jacket.init(&body, GarmentKind::Jacket, ap.seed + 3u);
            pants.init(&body, GarmentKind::Pants, ap.seed + 5u);
            neck.init(&body, GarmentKind::Turtleneck, ap.seed + 7u);
            buildGarment(asset, jacket, cMin, cMax, R.cloth, caps, fabric, suitCol, 0.95f, 0.85f, 5.0f, 4);
            buildGarment(asset, pants, {-0.30f, 0.10f, -0.17f}, {0.30f, 1.08f, 0.19f}, R.cloth, caps, fabric, secCol, 0.95f, 0.85f, 5.0f, 4);
            buildGarment(asset, neck, {-0.11f, 1.37f, -0.10f}, {0.11f, 1.56f, 0.12f}, R.cloth * 0.55f, caps, fabric, secCol * 0.45f, 0.98f, 0.9f, 7.0f, 4);
            outerG = jacket;
        } else if (isCoverall) {
            GarmentSculpt cov, neck;
            cov.init(&body, GarmentKind::Coverall, ap.seed + 3u);
            neck.init(&body, GarmentKind::Turtleneck, ap.seed + 7u);
            buildGarment(asset, cov, cMin, cMax, R.cloth, caps, fabric, suitCol, 0.95f, 0.85f, 5.0f, 4);
            buildGarment(asset, neck, {-0.11f, 1.37f, -0.10f}, {0.11f, 1.56f, 0.12f}, R.cloth * 0.55f, caps, fabric, secCol * 0.45f, 0.98f, 0.9f, 7.0f, 4);
            outerG = cov;
        } else if (isTac) {
            GarmentSculpt under;
            under.init(&body, GarmentKind::Undersuit, ap.seed + 3u);
            buildGarment(asset, under, cMin, cMax, R.cloth, caps, fabric, suitCol * 0.85f, 0.95f, 0.9f, 5.5f, 4);
            outerG = under;
        } else {
            GarmentSculpt eva;
            eva.init(&body, GarmentKind::EvaSuit, ap.seed + 3u);
            buildGarment(asset, eva, {-0.50f, 0.10f, -0.26f}, {0.50f, 1.58f, 0.28f}, R.cloth, caps, MaterialId::QuiltedNomex,
                         Vec3{0.90f, 0.90f, 0.88f} * 0.6f + suitCol * 0.4f, 0.95f, 0.8f, 3.0f, 4);
            outerG = eva;
        }
        auto outer = [&](const Vec3& p) { return outerG(p); };
        auto onSurface = [&](const Vec3& from, const Vec3& dir) { return sdf::marchToSurface(outer, from, dir, 1.0f); };

        // ==================== 4. CONFORMAL ARMOUR, HUT, BELTS & TRIMS (rigid SDF shells) ====================
        const float shX = std::fabs(J(5).x);
        const Vec3 metalGrey{0.34f, 0.36f, 0.40f};
        // Utility belt hugging the outer garment
        {
            float by = isEva ? 1.000f : 1.018f;
            auto belt = [&](const Vec3& p) {
                float g = outerG(p);
                float d = std::max(g - 0.0068f, -(g + 0.0025f));
                return sdf::smax(d, std::fabs(p.y - by) - 0.021f, 0.003f);
            };
            buildRigidSdf(asset, NpcBone::Pelvis, bp, belt, {-0.27f, by - 0.03f, -0.20f}, {0.27f, by + 0.03f, 0.22f}, R.plate,
                          MaterialId::DarkComposite, Vec3{0.30f, 0.30f, 0.32f}, 0.72f, 0.45f, 0.9f, 8.0f, 0);
            RawMeshBuilder buckle, pouches;
            Vec3 front = onSurface({0.0f, by, -0.5f}, {0, 0, 1});
            buckle.addChamferedBox(toBone(NpcBone::Pelvis, front + Vec3{0.0f, 0.0f, -0.010f}), {0.030f, 0.022f, 0.006f}, 0.004f);
            for (float sx : {-1.0f, 1.0f}) {
                Vec3 sideP = onSurface({sx * 0.5f, by - 0.008f, 0.01f}, {-sx, 0, 0});
                pouches.addChamferedBox(toBone(NpcBone::Pelvis, sideP + Vec3{sx * 0.020f, -0.012f, 0.0f}), {0.020f, 0.042f, 0.036f}, 0.008f);
                if (isTac || isEva) {
                    Vec3 backP = onSurface({sx * 0.11f, by - 0.01f, 0.5f}, {0, 0, -1});
                    pouches.addChamferedBox(toBone(NpcBone::Pelvis, backP + Vec3{0.0f, -0.010f, 0.022f}), {0.030f, 0.040f, 0.022f}, 0.008f);
                }
            }
            emitRigid(asset, NpcBone::Pelvis, buckle, MaterialId::TitaniumTruss, accCol, 0.38f, 0.92f, 0.7f);
            emitRigid(asset, NpcBone::Pelvis, pouches, MaterialId::DarkComposite, isTac ? secCol * 0.9f : Vec3{0.28f, 0.29f, 0.31f}, 0.80f, 0.3f, 0.9f);
        }

        if (isTac) {
            auto torsoShell = [&](float off, float th) { return [&body, off, th](const Vec3& p) { return std::fabs(body.torsoClothed(p) - off) - th; }; };
            auto chest = [&, ts = torsoShell(0.020f, 0.0055f)](const Vec3& p) {
                float region = sdf::smax(sdf::smax(p.z + 0.020f, std::fabs(p.x) - 0.140f, 0.012f), std::fabs(p.y - 1.330f) - 0.135f, 0.012f);
                return sdf::smax(ts(p), region, 0.004f);
            };
            auto back = [&, ts = torsoShell(0.020f, 0.0055f)](const Vec3& p) {
                float region = sdf::smax(sdf::smax(0.030f - p.z, std::fabs(p.x) - 0.135f, 0.012f), std::fabs(p.y - 1.320f) - 0.130f, 0.012f);
                return sdf::smax(ts(p), region, 0.004f);
            };
            auto abdo = [&, ts = torsoShell(0.016f, 0.0050f)](const Vec3& p) {
                float region = sdf::smax(sdf::smax(p.z + 0.030f, std::fabs(p.x) - 0.110f, 0.010f), std::fabs(p.y - 1.110f) - 0.055f, 0.010f);
                return sdf::smax(ts(p), region, 0.004f);
            };
            Vec3 plateCol = secCol * 1.10f;
            buildRigidSdf(asset, NpcBone::SpineUpper, bp, chest, {-0.17f, 1.17f, -0.17f}, {0.17f, 1.49f, 0.0f}, R.plate, MaterialId::PaintedAlloy, plateCol, 0.55f, 0.65f, 0.85f, 4.0f, 0);
            buildRigidSdf(asset, NpcBone::SpineUpper, bp, back, {-0.17f, 1.17f, 0.0f}, {0.17f, 1.48f, 0.17f}, R.plate, MaterialId::PaintedAlloy, plateCol, 0.55f, 0.65f, 0.85f, 4.0f, 0);
            buildRigidSdf(asset, NpcBone::SpineLower, bp, abdo, {-0.14f, 1.04f, -0.16f}, {0.14f, 1.18f, 0.0f}, R.plate, MaterialId::PaintedAlloy, plateCol, 0.55f, 0.65f, 0.85f, 4.0f, 0);
            for (int side = 0; side < 2; ++side) {
                float sx = side == 0 ? -1.0f : 1.0f;
                int bU = side == 0 ? 6 : 10;
                Vec3 S = J(bU), E = J(bU + 1), ad = bp.armDir[side];
                Vec3 outw = Vec3{sx, 0.55f, 0.0f}.normalized();
                auto paul = [&, S, outw, side](const Vec3& p) {
                    float sh = std::fabs(body.arm(p, side) - 0.024f) - 0.005f;
                    float region = sdf::smax(sdf::sphere(p, S + Vec3{sx * 0.012f, 0.010f, 0.0f}, 0.088f), -((p - S).dot(outw) + 0.004f), 0.01f);
                    return sdf::smax(sh, region, 0.004f);
                };
                buildRigidSdf(asset, side == 0 ? NpcBone::LUpperArm : NpcBone::RUpperArm, bp, paul, S - Vec3{0.11f, 0.11f, 0.11f}, S + Vec3{0.11f, 0.11f, 0.11f}, R.plate,
                              MaterialId::PaintedAlloy, accCol * 0.85f, 0.50f, 0.65f, 0.85f, 4.0f, 0);
                auto bracer = [&, E, ad, side](const Vec3& p) {
                    float sh = std::fabs(body.arm(p, side) - 0.016f) - 0.0045f;
                    float t = (p - E).dot(ad);
                    return sdf::smax(sh, std::fabs(t - 0.135f) - 0.065f, 0.006f);
                };
                Vec3 bc = E + ad * 0.135f;
                buildRigidSdf(asset, side == 0 ? NpcBone::LForearm : NpcBone::RForearm, bp, bracer, bc - Vec3{0.09f, 0.09f, 0.09f}, bc + Vec3{0.09f, 0.09f, 0.09f}, R.plate,
                              MaterialId::DarkComposite, metalGrey, 0.6f, 0.6f, 0.9f, 4.0f, 0);
                int bT = side == 0 ? 13 : 16;
                Vec3 K = J(bT + 1);
                auto thighP = [&, side, K](const Vec3& p) {
                    float sh = std::fabs(body.leg(p, side) - 0.020f) - 0.005f;
                    float region = sdf::smax(std::fabs(p.y - 0.700f) - 0.095f, p.z - K.z + 0.010f, 0.012f);
                    return sdf::smax(sh, region, 0.004f);
                };
                auto knee = [&, side, K](const Vec3& p) {
                    float sh = std::fabs(body.leg(p, side) - 0.018f) - 0.0065f;
                    float region = sdf::smax(sdf::sphere(p, K + Vec3{0.0f, 0.0f, -0.035f}, 0.056f), p.z - K.z + 0.005f, 0.01f);
                    return sdf::smax(sh, region, 0.004f);
                };
                auto greave = [&, side, K](const Vec3& p) {
                    float sh = std::fabs(body.leg(p, side) - 0.016f) - 0.0045f;
                    float region = sdf::smax(std::fabs(p.y - 0.300f) - 0.105f, p.z - K.z + 0.012f, 0.012f);
                    return sdf::smax(sh, region, 0.004f);
                };
                Vec3 Hh = J(bT);
                buildRigidSdf(asset, side == 0 ? NpcBone::LThigh : NpcBone::RThigh, bp, thighP, Vec3{Hh.x - 0.12f, 0.58f, -0.15f}, Vec3{Hh.x + 0.12f, 0.82f, 0.12f}, R.plate,
                              MaterialId::PaintedAlloy, plateCol, 0.55f, 0.65f, 0.85f, 4.0f, 0);
                buildRigidSdf(asset, side == 0 ? NpcBone::LShin : NpcBone::RShin, bp, knee, K - Vec3{0.10f, 0.09f, 0.13f}, K + Vec3{0.10f, 0.09f, 0.06f}, R.plate,
                              MaterialId::DarkComposite, Vec3{0.30f, 0.32f, 0.36f}, 0.65f, 0.5f, 0.9f, 4.0f, 0);
                buildRigidSdf(asset, side == 0 ? NpcBone::LShin : NpcBone::RShin, bp, greave, Vec3{K.x - 0.10f, 0.17f, -0.14f}, Vec3{K.x + 0.10f, 0.43f, 0.10f}, R.plate,
                              MaterialId::PaintedAlloy, plateCol, 0.55f, 0.65f, 0.85f, 4.0f, 0);
            }
            RawMeshBuilder glow;
            Vec3 cf = onSurface({0.0f, 1.42f, -0.5f}, {0, 0, 1});
            glow.addBox(toBone(NpcBone::SpineUpper, cf + Vec3{0.0f, 0.0f, -0.030f}), {0.040f, 0.007f, 0.004f}, Quat::identity(), {rec.visorGlowColor.x, rec.visorGlowColor.y, rec.visorGlowColor.z, 1.0f});
            emitRigid(asset, NpcBone::SpineUpper, glow, MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {1, 1, 1}, 1.85f);
        }

        if (isEva) {
            // Hard Upper Torso (HUT) fibreglass shell conformal to the suit
            GarmentSculpt evaRef;
            evaRef.init(&body, GarmentKind::EvaSuit, 1u);
            const float off = evaRef.tT + 0.006f;
            auto hut = [&, off, shX](const Vec3& p) {
                float sh = std::fabs(body.torsoClothed(p) - off) - 0.0075f;
                float region = sdf::smax(std::fabs(p.y - 1.315f) - 0.180f, std::fabs(p.x) - (shX - 0.030f), 0.02f);
                return sdf::smax(sh, region, 0.006f);
            };
            buildRigidSdf(asset, NpcBone::SpineUpper, bp, hut, {-0.24f, 1.11f, -0.20f}, {0.24f, 1.52f, 0.20f}, R.plate * 1.2f,
                          MaterialId::PaintedAlloy, Vec3{0.84f, 0.85f, 0.86f}, 0.50f, 0.55f, 0.8f, 3.0f, 0);
            RawMeshBuilder rings, dcm, dcmTrim, glow;
            rings.addTorus(toBone(NpcBone::SpineUpper, {0.0f, 1.505f, 0.015f}), {0, 1, 0}, 0.128f, 0.013f, 36, 10);
            emitRigid(asset, NpcBone::SpineUpper, rings, MaterialId::TitaniumTruss, {0.62f, 0.65f, 0.70f}, 0.35f, 0.92f, 0.7f);
            for (int side = 0; side < 2; ++side) {
                int bU = side == 0 ? 6 : 10;
                RawMeshBuilder bear, wrist;
                Vec3 ad = bp.armDir[side];
                Vec3 S = J(bU), W = J(bU + 2);
                NpcBone bnU = side == 0 ? NpcBone::LUpperArm : NpcBone::RUpperArm, bnF = side == 0 ? NpcBone::LForearm : NpcBone::RForearm;
                Vec3 axU = bp.inv[static_cast<size_t>(bnU)].transformDir(ad), axF = bp.inv[static_cast<size_t>(bnF)].transformDir(ad);
                bear.addTorus(toBone(bnU, S + ad * 0.075f), axU, 0.074f, 0.009f, 28, 8);
                wrist.addTorus(toBone(bnF, W - ad * 0.030f), axF, 0.050f, 0.0085f, 24, 8);
                emitRigid(asset, bnU, bear, MaterialId::TitaniumTruss, {0.62f, 0.65f, 0.70f}, 0.35f, 0.92f, 0.7f);
                emitRigid(asset, bnF, wrist, MaterialId::TitaniumTruss, {0.62f, 0.65f, 0.70f}, 0.35f, 0.92f, 0.7f);
            }
            // Chest Display & Control Module
            Vec3 cf = sdf::marchToSurface(hut, {0.0f, 1.30f, -0.5f}, {0, 0, 1}, 1.0f);
            Vec3 c = toBone(NpcBone::SpineUpper, cf + Vec3{0.0f, 0.0f, -0.034f});
            dcm.addChamferedBox(c, {0.098f, 0.075f, 0.034f}, 0.012f);
            dcmTrim.addChamferedBox(c + Vec3{0.0f, 0.020f, -0.036f}, {0.074f, 0.028f, 0.008f}, 0.003f);
            for (float sx : {-1.0f, 1.0f}) dcmTrim.addCylinder(c + Vec3{sx * 0.060f, -0.036f, -0.030f}, c + Vec3{sx * 0.060f, -0.036f, -0.056f}, 0.014f, 0.012f, 14);
            for (int sw = -1; sw <= 1; ++sw) dcmTrim.addChamferedBox(c + Vec3{sw * 0.021f, -0.030f, -0.040f}, {0.005f, 0.011f, 0.008f}, 0.001f);
            glow.addBox(c + Vec3{0.0f, 0.024f, -0.045f}, {0.056f, 0.013f, 0.003f}, Quat::identity(), {1.0f, 0.68f, 0.16f, 1.0f});
            glow.addBox(c + Vec3{-0.056f, -0.004f, -0.040f}, {0.007f, 0.007f, 0.003f}, Quat::identity(), {0.26f, 0.94f, 0.56f, 1.0f});
            emitRigid(asset, NpcBone::SpineUpper, dcm, MaterialId::PaintedAlloy, Vec3{0.82f, 0.83f, 0.85f}, 0.52f, 0.68f, 0.85f);
            emitRigid(asset, NpcBone::SpineUpper, dcmTrim, MaterialId::DarkComposite, metalGrey, 0.52f, 0.78f, 0.85f);
            emitRigid(asset, NpcBone::SpineUpper, glow, MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {1, 1, 1}, 1.85f);
        }

        if (isJacket || isCoverall) {
            RawMeshBuilder trim, rank;
            Vec3 zp = onSurface({0.018f, 1.43f, -0.5f}, {0, 0, 1});
            trim.addChamferedBox(toBone(NpcBone::SpineUpper, zp + Vec3{0.0f, 0.0f, -0.004f}), {0.0045f, 0.011f, 0.0025f}, 0.0012f);
            Vec3 rp = onSurface({0.085f, 1.37f, -0.5f}, {0, 0, 1});
            rank.addChamferedBox(toBone(NpcBone::SpineUpper, rp + Vec3{0.0f, 0.0f, -0.003f}), {0.026f, 0.0075f, 0.003f}, 0.0015f);
            for (float sx : {-1.0f, 1.0f}) {
                if (isCoverall) {
                    Vec3 pk = onSurface({sx * 0.075f, 1.33f, -0.5f}, {0, 0, 1});
                    trim.addChamferedBox(toBone(NpcBone::SpineUpper, pk + Vec3{0.0f, 0.0f, -0.004f}), {0.030f, 0.036f, 0.004f}, 0.003f);
                }
            }
            emitRigid(asset, NpcBone::SpineUpper, trim, MaterialId::DarkComposite, isCoverall ? suitCol * 0.8f : metalGrey, 0.6f, isCoverall ? 0.2f : 0.8f, 0.85f);
            emitRigid(asset, NpcBone::SpineUpper, rank, MaterialId::PaintedAlloy, accCol, 0.45f, 0.6f, 0.6f);
        }

        // ==================== 5. BACKPACKS (fitted to the sculpted back surface) ====================
        if (rec.backpack != NpcBackpackMode::None) {
            RawMeshBuilder armor, trim, glow, webbing;
            Vec3 backB = onSurface({0.0f, J(2).y + 0.135f, 0.6f}, {0, 0, -1});
            float dz = toBone(NpcBone::SpineUpper, backB).z - 0.130f + (isEva ? 0.012f : 0.0f);
            Vec3 o{0.0f, 0.0f, dz};
            if (rec.backpack == NpcBackpackMode::PlssEva) {
                armor.addChamferedBox(o + Vec3{0.0f, 0.135f, 0.225f}, {0.175f, 0.245f, 0.095f}, 0.028f);
                for (float sx : {-1.0f, 1.0f}) {
                    trim.addCylinder(o + Vec3{sx * 0.135f, -0.04f, 0.265f}, o + Vec3{sx * 0.135f, 0.28f, 0.265f}, 0.042f, 0.042f, 16);
                    trim.addCylinder(o + Vec3{sx * 0.115f, 0.34f, 0.21f}, o + Vec3{sx * 0.125f, 0.31f, 0.06f}, 0.015f, 0.015f, 10);
                }
                trim.addCylinder(o + Vec3{0.145f, 0.36f, 0.25f}, o + Vec3{0.150f, 0.68f, 0.25f}, 0.008f, 0.004f, 8);
                glow.addBox(o + Vec3{0.0f, 0.31f, 0.322f}, {0.065f, 0.012f, 0.005f}, Quat::identity(), {0.32f, 0.88f, 1.0f, 1.0f});
            } else if (rec.backpack == NpcBackpackMode::ToolRig) {
                armor.addChamferedBox(o + Vec3{0.0f, 0.125f, 0.195f}, {0.135f, 0.170f, 0.066f}, 0.018f);
                trim.addChamferedBox(o + Vec3{0.0f, 0.255f, 0.245f}, {0.112f, 0.030f, 0.024f}, 0.006f);
                glow.addBox(o + Vec3{-0.08f, 0.255f, 0.270f}, {0.016f, 0.009f, 0.004f}, Quat::identity(), {1.0f, 0.66f, 0.14f, 1.0f});
            } else {
                armor.addChamferedBox(o + Vec3{0.0f, 0.125f, 0.205f}, {0.140f, 0.190f, 0.076f}, 0.022f);
                for (float sx : {-1.0f, 1.0f}) trim.addCylinder(o + Vec3{sx * 0.130f, 0.29f, 0.22f}, o + Vec3{sx * 0.150f, 0.32f, 0.24f}, 0.022f, 0.014f, 10);
            }
            // Shoulder harness straps over the garment
            // (traced over the garment surface from the pack, across the trapezius, down the chest)
            for (float sx : {-1.0f, 1.0f}) {
                const Vec3 C{sx * 0.100f, 1.330f, 0.010f};
                const int N = 22;
                Vec3 pts[N + 1], nrm[N + 1];
                for (int k = 0; k <= N; ++k) {
                    float ang = lerp(-0.85f, 1.25f, static_cast<float>(k) / N); // back -> over the top -> front
                    Vec3 dir{0.0f, std::cos(ang), -std::sin(ang)};
                    Vec3 s = sdf::marchToSurface(outer, C + dir * 0.40f, dir * -1.0f, 0.6f);
                    nrm[k] = sdf::gradient(outer, s, 0.002f);
                    pts[k] = s + nrm[k] * 0.0030f;
                }
                // Flat 38 mm nylon webbing ribbon (both faces) hugging the garment
                uint32_t base = static_cast<uint32_t>(webbing.verts.size());
                for (int k = 0; k <= N; ++k) {
                    Vec3 tg = (pts[std::min(k + 1, N)] - pts[std::max(k - 1, 0)]).normalized();
                    Vec3 side = tg.cross(nrm[k]).normalized() * 0.019f;
                    float v = static_cast<float>(k) * 0.35f;
                    Vec3 nB = bp.inv[2].transformDir(nrm[k]);
                    Vec4 tB = RawMeshBuilder::computeTangentForNormal(nB);
                    webbing.verts.push_back({toBone(NpcBone::SpineUpper, pts[k] - side), nB, {0.0f, v}, tB, {1, 1, 1, 0}});
                    webbing.verts.push_back({toBone(NpcBone::SpineUpper, pts[k] + side), nB, {1.0f, v}, tB, {1, 1, 1, 0}});
                }
                for (int k = 0; k < N; ++k) {
                    uint32_t a0 = base + k * 2, a1 = a0 + 1, b0 = a0 + 2, b1 = a0 + 3;
                    webbing.indices.insert(webbing.indices.end(), {a0, b0, b1, a0, b1, a1, a0, b1, b0, a0, a1, b1});
                }
            }
            emitRigid(asset, NpcBone::SpineUpper, armor, MaterialId::PaintedAlloy, isEva ? Vec3{0.82f, 0.83f, 0.85f} : (isTac ? secCol * 1.10f : accCol), 0.52f, 0.68f, 0.85f);
            emitRigid(asset, NpcBone::SpineUpper, trim, MaterialId::DarkComposite, metalGrey, 0.52f, 0.78f, 0.85f);
            emitRigid(asset, NpcBone::SpineUpper, webbing, MaterialId::BallisticFabric, {0.16f, 0.17f, 0.18f}, 0.95f, 0.1f, 1.0f, {0, 0, 0}, 1.0f, 1.0f, 4);
            emitRigid(asset, NpcBone::SpineUpper, glow, MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {1, 1, 1}, 1.85f);
        }

        // ==================== 6. HANDS (articulated anatomical sculpt / gloves) + PROPS ====================
        for (int side = 0; side < 2; ++side) {
            NpcBone bHa = side == 0 ? NpcBone::LHand : NpcBone::RHand;
            NpcBone bFo = side == 0 ? NpcBone::LForearm : NpcBone::RForearm;
            HandSculpt hand;
            hand.sx = side == 0 ? -1.0f : 1.0f;
            hand.scale = lerp(1.03f, 0.91f, ap.slim) * (isEva ? 1.06f : 1.0f);
            hand.dilate = isEva ? 0.0055f : (isTac ? 0.0022f : 0.0f);
            float grip = 0.12f;
            bool point = false;
            if (side == 0 && rec.prop == NpcPropMode::Datapad) grip = 0.55f;
            if (side == 1 && rec.prop == NpcPropMode::Datapad && rec.pose == NpcPose::DatapadInspect) { grip = 0.62f; point = true; }
            if (side == 1 && (rec.prop == NpcPropMode::Carbine || rec.prop == NpcPropMode::Welder || rec.prop == NpcPropMode::Mug)) grip = 0.92f;
            if (side == 0 && rec.pose == NpcPose::GuardRifle) grip = 0.72f;
            if (rec.pose == NpcPose::ArmsCrossed) grip = 0.38f;
            hand.setPose(1.0f, grip, point);
            float sc = hand.scale;
            sdf::SdfMesh hm = sdf::polygonize(hand, Vec3{-0.055f, -0.205f, -0.085f} * sc, Vec3{0.055f, 0.060f, 0.065f} * sc, R.hand * (bareHands ? 1.0f : 1.25f));
            RawMeshBuilder hb;
            appendSdfMesh(hb, hm, [&](Vertex& v) {
                float ao = sdfAO(hand, v.pos, v.normal, 0.0016f, 70.0f);
                if (bareHands) {
                    float nail, palm, knuckle;
                    hand.paint(v.pos, nail, palm, knuckle);
                    Vec3 c{ao, ao, ao};
                    c = lerp(c, Vec3{1.10f, 0.92f, 0.88f} * ao, palm * 0.55f);
                    c = lerp(c, Vec3{0.92f, 0.76f, 0.74f} * ao, knuckle * 0.35f);
                    c = lerp(c, Vec3{1.18f, 0.98f, 0.96f}, nail * 0.75f);
                    v.color = paintToVColor(c);
                } else {
                    v.color = {ao, ao, ao, 0.0f};
                }
            });
            if (bareHands)
                emitRigid(asset, bHa, hb, MaterialId::HumanSkin, rec.skinTone, 1.0f, 0.0f, 0.5f, {0, 0, 0}, 1.0f, 16.0f, 8 | 128);
            else
                emitRigid(asset, bHa, hb, isEva ? MaterialId::QuiltedNomex : MaterialId::DarkComposite, isEva ? Vec3{0.80f, 0.80f, 0.78f} : Vec3{0.24f, 0.25f, 0.27f},
                          0.85f, 0.2f, 0.8f, {0, 0, 0}, 1.0f, 6.0f, (isEva ? 4 : 0) | 128);

            // Sleeve cuff / M-Slate wrist display
            RawMeshBuilder cuff, mslateGlow;
            float sxF = side == 0 ? -1.0f : 1.0f;
            float rCuff = lerp(0.0335f, 0.0290f, ap.slim) + (isEva ? 0.018f : 0.0f);
            if (!isEva) cuff.addTorus({0, -0.247f, 0}, {0, 1, 0}, rCuff, 0.0045f, 22, 6);
            if (side == 0) {
                cuff.addChamferedBox({sxF * (rCuff + 0.009f), -0.170f, -0.012f}, {0.009f, 0.040f, 0.024f}, 0.004f);
                mslateGlow.addBox({sxF * (rCuff + 0.0185f), -0.170f, -0.012f}, {0.0015f, 0.030f, 0.017f}, Quat::identity(), {1.0f, 0.68f, 0.18f, 1.0f});
            }
            emitRigid(asset, bFo, cuff, MaterialId::DarkComposite, metalGrey, 0.52f, 0.78f, 0.8f);
            emitRigid(asset, bFo, mslateGlow, MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.1f, 0.1f, 0.1f, {1, 1, 1}, 1.75f);

            // Handheld props (Datapad in left hand; Welder / Carbine / Mug in right)
            if (side == 0 && rec.prop == NpcPropMode::Datapad) {
                RawMeshBuilder frame, screen;
                Quat padRot = Quat::fromEuler(-0.32f, 0.18f, -0.10f);
                frame.addChamferedBox({0.030f, -0.092f, -0.034f}, {0.090f, 0.0065f, 0.064f}, 0.004f, padRot);
                screen.addBox({0.030f, -0.085f, -0.037f}, {0.077f, 0.0025f, 0.051f}, padRot, {1.0f, 0.65f, 0.18f, 1.0f});
                emitRigid(asset, bHa, frame, MaterialId::DarkComposite, {0.30f, 0.32f, 0.36f}, 0.45f, 0.78f, 0.7f);
                emitRigid(asset, bHa, screen, MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.1f, 0.1f, 0.1f, {1, 1, 1}, 1.85f);
            } else if (side == 1 && rec.prop == NpcPropMode::Welder) {
                RawMeshBuilder bodyB, tip, arc;
                bodyB.addChamferedBox({-0.012f, -0.075f, -0.08f}, {0.022f, 0.022f, 0.115f}, 0.008f);
                tip.addCylinder({-0.012f, -0.075f, -0.195f}, {-0.012f, -0.075f, -0.32f}, 0.013f, 0.008f, 12);
                arc.addSphere({-0.012f, -0.075f, -0.33f}, 0.016f, 8, 8, {0.38f, 0.88f, 1.0f, 1.0f});
                emitRigid(asset, bHa, bodyB, MaterialId::PaintedAlloy, {0.90f, 0.56f, 0.14f}, 0.52f, 0.55f, 0.8f);
                emitRigid(asset, bHa, tip, MaterialId::TitaniumTruss, {0.82f, 0.64f, 0.44f}, 0.32f, 0.95f, 0.7f);
                emitRigid(asset, bHa, arc, MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.1f, 0.1f, 0.1f, {1, 1, 1}, 6.5f);
            } else if (side == 1 && rec.prop == NpcPropMode::Carbine) {
                RawMeshBuilder rcv, bbl, optic;
                rcv.addChamferedBox({-0.010f, -0.04f, -0.14f}, {0.026f, 0.054f, 0.24f}, 0.008f);
                rcv.addChamferedBox({-0.010f, -0.10f, -0.18f}, {0.017f, 0.066f, 0.031f}, 0.005f, Quat::fromEuler(-0.18f, 0, 0));
                rcv.addChamferedBox({-0.010f, -0.045f, 0.16f}, {0.022f, 0.050f, 0.11f}, 0.008f);
                bbl.addCylinder({-0.010f, -0.025f, -0.38f}, {-0.010f, -0.025f, -0.58f}, 0.012f, 0.010f, 12);
                bbl.addChamferedBox({-0.010f, 0.030f, -0.10f}, {0.017f, 0.022f, 0.066f}, 0.005f);
                optic.addBox({-0.010f, 0.030f, -0.167f}, {0.010f, 0.010f, 0.003f}, Quat::identity(), {1.0f, 0.56f, 0.14f, 1.0f});
                emitRigid(asset, bHa, rcv, MaterialId::DarkComposite, {0.26f, 0.28f, 0.32f}, 0.58f, 0.62f, 0.85f);
                emitRigid(asset, bHa, bbl, MaterialId::TitaniumTruss, {0.58f, 0.62f, 0.68f}, 0.38f, 0.90f, 0.7f);
                emitRigid(asset, bHa, optic, MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.1f, 0.1f, 0.1f, {1, 1, 1}, 4.5f);
            } else if (side == 1 && rec.prop == NpcPropMode::Mug) {
                RawMeshBuilder mug;
                mug.addCylinder({-0.024f, -0.115f, -0.035f}, {-0.024f, -0.020f, -0.035f}, 0.036f, 0.040f, 20);
                mug.addTorus({-0.024f, -0.068f, 0.010f}, {1, 0, 0}, 0.018f, 0.005f, 14, 6);
                emitRigid(asset, bHa, mug, MaterialId::TitaniumTruss, {0.82f, 0.84f, 0.86f}, 0.32f, 0.92f, 0.5f);
            }
        }

        // ==================== 7. MOLDED MAGNETIC BOOTS ====================
        {
            BootSculpt boot;
            boot.bulk = isEva ? 1.20f : (isTac ? 1.06f : 1.0f);
            auto upperF = [&](const Vec3& p) { return boot.upper(p); };
            auto soleF = [&](const Vec3& p) { return boot.sole(p); };
            float bk = boot.bulk;
            Vec3 bmin{-0.062f * bk, -0.088f, -0.225f}, bmax{0.062f * bk, 0.17f, 0.095f};
            sdf::SdfMesh um = sdf::polygonize(upperF, bmin, bmax, R.boot);
            sdf::SdfMesh sm = sdf::polygonize(soleF, bmin, {bmax.x, -0.050f, bmax.z}, R.boot);
            RawMeshBuilder ub, sb;
            appendSdfMesh(ub, um, [&](Vertex& v) { float ao = sdfAO(upperF, v.pos, v.normal, 0.004f, 30.0f); v.color = {ao, ao, ao, 0}; });
            appendSdfMesh(sb, sm, [&](Vertex& v) { float ao = sdfAO(soleF, v.pos, v.normal, 0.003f, 30.0f); v.color = {ao, ao, ao, 0}; });
            Vec3 bootCol = isEva ? Vec3{0.80f, 0.80f, 0.78f} : Vec3{0.20f, 0.20f, 0.22f};
            for (NpcBone bf : {NpcBone::LFoot, NpcBone::RFoot}) {
                emitRigid(asset, bf, ub, isEva ? MaterialId::QuiltedNomex : MaterialId::DarkComposite, bootCol, 0.75f, 0.25f, 0.9f, {0, 0, 0}, 1.0f, 8.0f, (isEva ? 4 : 0) | 128);
                emitRigid(asset, bf, sb, MaterialId::RoverTire, {0.42f, 0.43f, 0.45f}, 0.90f, 0.10f, 1.0f, {0, 0, 0}, 1.0f, 10.0f, 128);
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
    std::unordered_map<std::string, std::string> aliases;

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
        registerNpc("docker_0", makePreset(4), 0.35f); // Clear-Visor EVA Deckhand inspecting Berth 01
        registerNpc("docker_1", makePreset(5), 0.35f); // Flight Coverall Welder
        registerNpc("docker_2", makePreset(6), 0.35f); // Gold-Visor EVA Specialist

        // Shackleton-4 Surface Outpost Engineers (Clear polycarbonate visor + Gold EVA visor!)
        registerAlias("surface_0", "docker_0");
        registerAlias("surface_1", "docker_2");

        // Zero-G EVA Driftborn Boarders & Tactical Raiders
        registerNpc("raider_0", makePreset(7), 0.35f);

        // Initialize interactive Studio Creator to Preset 0 (Hero Portrait!)
        loadStudioPreset(0);
    }

    void clear() {
        for (auto& kv : cache) kv.second.destroy();
        cache.clear();
        aliases.clear();
        studioAsset.destroy();
        studioDirty = true;
    }

    // detail: 1 = hero close-up resolution, lower = background extras (coarser SDF meshing)
    void registerNpc(const std::string& key, const NpcRecipe& recipe, float detail = 1.0f) {
        aliases.erase(key);
        auto it = cache.find(key);
        if (it != cache.end()) it->second.destroy();
        cache[key] = NpcMeshSculptor::buildNpcAsset(recipe, detail);
    }

    // Share one sculpted asset between several roster keys (identical recipes)
    void registerAlias(const std::string& key, const std::string& target) { aliases[key] = target; }

    const NpcAsset* getNpc(const std::string& key) const {
        auto al = aliases.find(key);
        const std::string& k = (al != aliases.end()) ? al->second : key;
        auto it = cache.find(k);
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
        float hipHalf = npcHipHalf(slim);      // must match the sculpt bind pose
        float shHalf = npcShoulderHalf(slim);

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
        setBone(NpcBone::Head,       getBone(NpcBone::Neck)       * Mat4::trs({0, 0.100f, 0.012f}, qHead, {1, 1, 1}));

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

    // Upload the 19 skinning matrices (pose * inverse bind) for GPU-skinned parts
    static void uploadSkin(GLuint prog, const NpcAsset& asset,
                           const std::array<Mat4, static_cast<size_t>(NpcBone::COUNT)>& boneMats) {
        float buf[19 * 16];
        for (size_t i = 0; i < 19; ++i) {
            Mat4 s = boneMats[i] * asset.bindInv[i];
            std::memcpy(buf + i * 16, s.data(), 16 * sizeof(float));
        }
        gl::fn.UniformMatrix4fv(gl::fn.GetUniformLocation(prog, "uBones"), 19, GL_FALSE, buf);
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
        if (!asset.skinnedParts.empty()) {
            GLint locSk = gl::fn.GetUniformLocation(progShadow, "uSkinned");
            gl::fn.UniformMatrix4fv(locModel, 1, GL_FALSE, worldModel.data());
            uploadSkin(progShadow, asset, boneMats);
            gl::fn.Uniform1i(locSk, 1);
            for (const auto& s : asset.skinnedParts) {
                gl::fn.BindVertexArray(s.part.vao);
                glDrawElements(GL_TRIANGLES, s.part.indexCount, GL_UNSIGNED_INT, nullptr);
            }
            gl::fn.Uniform1i(locSk, 0);
        }
    }

    // Render all opaque + transparent (clear polycarbonate visor) parts of an NPC with PBR/SSS/Hair/Eye shaders!
    static void drawNpc(const NpcAsset& asset, const Mat4& worldModel,
                        const std::array<Mat4, static_cast<size_t>(NpcBone::COUNT)>& boneMats,
                        GLuint progPbr, const MaterialLibrary& materials, bool isInterior) {
        auto drawMesh = [&](const MeshPart& part, const Mat4& m) {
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
        auto drawPart = [&](const BonePartBinding& b) { drawMesh(b.part, worldModel * boneMats[static_cast<size_t>(b.bone)]); };

        for (const auto& b : asset.opaqueParts) drawPart(b);
        if (!asset.skinnedParts.empty()) {
            GLint locSk = gl::fn.GetUniformLocation(progPbr, "uSkinned");
            uploadSkin(progPbr, asset, boneMats);
            gl::fn.Uniform1i(locSk, 1);
            for (const auto& s : asset.skinnedParts) drawMesh(s.part, worldModel);
            gl::fn.Uniform1i(locSk, 0);
        }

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
