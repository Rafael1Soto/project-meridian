#pragma once

#include "../core/math_types.hpp"
#include "../core/noise.hpp"
#include "gl_loader.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <thread>
#include <vector>

namespace meridian {

enum class MaterialId : int {
    CeramicHull = 0,
    KaptonGold = 1,
    TitaniumTruss = 2,
    HazardCollar = 3,
    QuiltedNomex = 4,
    DarkComposite = 5,
    SolarPanel = 6,
    RadiatorFin = 7,
    AsteroidRock = 8,
    CargoContainer = 9,
    DeckGrating = 10,
    StationWindows = 11,
    LunarRegolith = 12,
    Hydroponics = 13,
    RoverTire = 14,
    GlassCanopy = 15,
    PaintedAlloy = 16,
    HumanSkin = 17,
    HumanHair = 18,
    BallisticFabric = 19,
    HumanEye = 20,
    COUNT = 21
};

struct PBRMaterialTextures {
    GLuint albedo = 0;
    GLuint normal = 0;
    GLuint orm = 0;      // R=AO, G=Roughness, B=Metallic
    GLuint emissive = 0;
    float defaultRoughness = 1.0f;
    float defaultMetallic = 1.0f;
    float defaultNormalStrength = 1.0f;
};

class MaterialLibrary {
public:
    std::array<PBRMaterialTextures, static_cast<size_t>(MaterialId::COUNT)> mats;

    void initAll() {
        constexpr int COUNT = static_cast<int>(MaterialId::COUNT);
        std::array<CpuTextureData, COUNT> cpuData;

        unsigned int hwThreads = std::thread::hardware_concurrency();
        unsigned int numThreads = std::max(1u, std::min(8u, hwThreads ? hwThreads : 4u));
        std::atomic<int> nextIdx{0};

        auto worker = [&]() {
            while (true) {
                int idx = nextIdx.fetch_add(1);
                if (idx >= COUNT) break;
                generateCpuMaterial(static_cast<MaterialId>(idx), cpuData[idx]);
            }
        };

        std::vector<std::thread> threads;
        threads.reserve(numThreads);
        for (unsigned int t = 0; t < numThreads; ++t) {
            threads.emplace_back(worker);
        }
        for (auto& th : threads) th.join();

        // Query max anisotropic filtering once on the main GL thread
        GLfloat maxAniso = 1.0f;
        glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &maxAniso);
        maxAniso = std::min(16.0f, std::max(1.0f, maxAniso));

        for (int i = 0; i < COUNT; ++i) {
            const auto& d = cpuData[i];
            mats[i].albedo = uploadRGB(d.size, d.size, d.alb, true, maxAniso);
            mats[i].normal = uploadRGB(d.size, d.size, d.norm, true, maxAniso);
            mats[i].orm = uploadRGB(d.size, d.size, d.orm, true, maxAniso);
            mats[i].emissive = uploadRGB(d.size, d.size, d.em, true, maxAniso);
        }
    }

private:
    struct CpuTextureData {
        int size = 512;
        std::vector<uint8_t> alb;
        std::vector<uint8_t> norm;
        std::vector<uint8_t> orm;
        std::vector<uint8_t> em;
    };

    static uint8_t toByte(float v) {
        return static_cast<uint8_t>(clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f);
    }

    static GLuint uploadRGB(int w, int h, const std::vector<uint8_t>& rgb, bool repeat, float maxAniso) {
        GLuint tex = 0;
        glGenTextures(1, &tex);
        glBindTexture(GL_TEXTURE_2D, tex);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, w, h, 0, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());
        gl::fn.GenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        if (maxAniso > 1.0f) {
            glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, maxAniso);
        }
        return tex;
    }

    static std::vector<uint8_t> heightToNormal(int S, const std::vector<float>& h, float strength) {
        std::vector<uint8_t> out(static_cast<size_t>(S) * S * 3);
        auto sample = [&](int x, int y) {
            x = (x % S + S) % S;
            y = (y % S + S) % S;
            return h[static_cast<size_t>(y) * S + x];
        };
        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                float tl = sample(x - 1, y - 1), t = sample(x, y - 1), tr = sample(x + 1, y - 1);
                float l  = sample(x - 1, y),                           r  = sample(x + 1, y);
                float bl = sample(x - 1, y + 1), b = sample(x, y + 1), br = sample(x + 1, y + 1);
                float dx = (tr + 2.0f * r + br) - (tl + 2.0f * l + bl);
                float dy = (bl + 2.0f * b + br) - (tl + 2.0f * t + tr);
                Vec3 n = Vec3(-dx * strength, -dy * strength, 1.0f).normalized();
                size_t idx = (static_cast<size_t>(y) * S + x) * 3;
                out[idx + 0] = toByte(n.x * 0.5f + 0.5f);
                out[idx + 1] = toByte(n.y * 0.5f + 0.5f);
                out[idx + 2] = toByte(n.z * 0.5f + 0.5f);
            }
        }
        return out;
    }

    static void generateCpuMaterial(MaterialId id, CpuTextureData& out) {
        switch (id) {
            case MaterialId::CeramicHull:    buildCeramicHull(out, 1024); break;
            case MaterialId::KaptonGold:     buildKaptonGold(out, 1024); break;
            case MaterialId::TitaniumTruss:  buildTitaniumTruss(out, 1024); break;
            case MaterialId::HazardCollar:   buildHazardCollar(out, 512); break;
            case MaterialId::QuiltedNomex:   buildQuiltedNomex(out, 1024); break;
            case MaterialId::DarkComposite:  buildDarkComposite(out, 1024); break;
            case MaterialId::SolarPanel:     buildSolarPanel(out, 512); break;
            case MaterialId::RadiatorFin:    buildRadiatorFin(out, 512); break;
            case MaterialId::AsteroidRock:   buildAsteroidRock(out, 1024); break;
            case MaterialId::CargoContainer: buildCargoContainer(out, 512); break;
            case MaterialId::DeckGrating:    buildDeckGrating(out, 1024); break;
            case MaterialId::StationWindows: buildStationWindows(out, 1024); break;
            case MaterialId::LunarRegolith:  buildLunarRegolith(out, 1024); break;
            case MaterialId::Hydroponics:    buildHydroponics(out, 1024); break;
            case MaterialId::RoverTire:      buildRoverTire(out, 512); break;
            case MaterialId::GlassCanopy:     buildGlassCanopy(out, 512); break;
            case MaterialId::PaintedAlloy:    buildPaintedAlloy(out, 1024); break;
            case MaterialId::HumanSkin:       buildHumanSkin(out, 1024); break;
            case MaterialId::HumanHair:       buildHumanHair(out, 512); break;
            case MaterialId::BallisticFabric: buildBallisticFabric(out, 1024); break;
            case MaterialId::HumanEye:        buildHumanEye(out, 512); break;
            default: break;
        }
    }

    // 1. NASA/Concept-Art-01 Asymmetric Thermal Composite Silica Hull (ZERO brick tiling!)
    static void buildCeramicHull(CpuTextureData& dst, int S) {
        dst.size = S;
        dst.alb.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.orm.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.em.assign(static_cast<size_t>(S) * S * 3, 0);
        std::vector<float> h(static_cast<size_t>(S) * S);

        // Authentic asymmetric aerospace panel splits (no running-bond brick offsets!)
        static const float uSplits[5] = {0.0f, 0.27f, 0.61f, 0.84f, 1.0f};
        static const float vSplits[4] = {0.0f, 0.33f, 0.69f, 1.0f};

        for (int y = 0; y < S; ++y) {
            float v = static_cast<float>(y) / S;
            int pv = 0;
            while (pv < 2 && v >= vSplits[pv + 1]) pv++;
            float v0 = vSplits[pv], v1 = vSplits[pv + 1];
            float py = (v - v0) / (v1 - v0);
            float distV = std::min(v - v0, v1 - v);

            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                int pu = 0;
                while (pu < 3 && u >= uSplits[pu + 1]) pu++;
                float u0 = uSplits[pu], u1 = uSplits[pu + 1];
                float px = (u - u0) / (u1 - u0);
                float distU = std::min(u - u0, u1 - u);

                float edgeDist = std::min(distU, distV);
                float seam = smoothstep(0.0012f, 0.0038f, edgeDist);
                float bevel = smoothstep(0.0012f, 0.011f, edgeDist);

                // Subtle internal sub-panel inspection hatch line inside larger panels
                float subDist = 1.0f;
                if (pu == 1 && pv == 1) {
                    float sx = std::max(0.0f, std::fabs(px - 0.5f) - 0.26f);
                    float sy = std::max(0.0f, std::fabs(py - 0.5f) - 0.24f);
                    float dBox = std::max(std::fabs(std::fabs(px - 0.5f) - 0.26f),
                                          std::fabs(std::fabs(py - 0.5f) - 0.24f));
                    if (sx < 0.01f && sy < 0.01f) subDist = std::min(subDist, dBox * 0.3f);
                    if (std::fabs(px - 0.5f) < 0.26f && std::fabs(std::fabs(py - 0.5f) - 0.24f) < 0.009f) subDist = 0.0015f;
                    if (std::fabs(py - 0.5f) < 0.24f && std::fabs(std::fabs(px - 0.5f) - 0.26f) < 0.009f) subDist = 0.0015f;
                }
                float subSeam = smoothstep(0.0010f, 0.0035f, subDist);

                // Micro-fastener flush rivet rows hugging panel perimeters
                float rivet = 0.0f;
                bool nearEdgeBand = (distU > 0.008f && distU < 0.018f && distV > 0.012f) ||
                                    (distV > 0.008f && distV < 0.018f && distU > 0.012f);
                if (nearEdgeBand) {
                    float ru = std::fabs(std::fmod(u * 44.0f, 1.0f) - 0.5f);
                    float rv = std::fabs(std::fmod(v * 44.0f, 1.0f) - 0.5f);
                    float rDist = std::sqrt(ru * ru + rv * rv);
                    rivet = 1.0f - smoothstep(0.11f, 0.22f, rDist);
                }

                // Tight realistic off-white / titanium-grey panel-to-panel tonal shift (0.81..0.90!)
                float panelRnd = noise::hashFloat2(pu, pv, 1013u);
                float tone = lerp(0.81f, 0.90f, panelRnd);
                float micro = noise::fbm2D(u * 26.0f, v * 26.0f, 3, 26, 2029u);
                float grime = noise::fbm2D(u * 6.0f, v * 6.0f, 4, 6, 3037u);
                // Delicate directional RCS / thruster soot streaking
                float streak = noise::fbm2D(u * 4.0f, v * 14.0f, 4, 4, 4049u);
                float soot = smoothstep(0.56f, 0.88f, streak) * (1.0f - smoothstep(0.0f, 0.22f, edgeDist)) * 0.26f;

                Vec3 base = Vec3(tone * 0.99f, tone * 0.995f, tone * 1.005f);
                base *= (0.93f + 0.11f * grime);
                base += Vec3(micro - 0.5f) * 0.022f;
                // Subtle seam oil & corner metallic primer wear
                float edgeWear = (1.0f - bevel) * smoothstep(0.52f, 0.82f, micro);
                base = lerp(base, Vec3(0.56f, 0.58f, 0.60f), edgeWear * 0.42f);
                base *= (1.0f - soot);
                base *= (0.48f + 0.52f * seam) * (0.72f + 0.28f * subSeam);
                base *= (1.0f - rivet * 0.18f);

                // Subtle hairline stenciled access marks on one edge
                float cornerMark = (pu == 2 && pv == 0 && px > 0.72f && px < 0.88f && py > 0.14f && py < 0.20f) ? 1.0f : 0.0f;
                if (cornerMark > 0.5f) base *= 0.68f;

                float heightVal = (0.50f + 0.025f * panelRnd + 0.03f * micro)
                                * (0.52f + 0.48f * seam) * (0.86f + 0.14f * subSeam) - rivet * 0.08f;
                h[static_cast<size_t>(y) * S + x] = heightVal;

                size_t i = (static_cast<size_t>(y) * S + x) * 3;
                dst.alb[i + 0] = toByte(base.x);
                dst.alb[i + 1] = toByte(base.y);
                dst.alb[i + 2] = toByte(base.z);
                float ao = clamp((0.62f + 0.38f * seam) * (0.82f + 0.18f * bevel) * (0.85f + 0.15f * subSeam) - rivet * 0.10f, 0.30f, 1.0f);
                float rough = clamp(0.56f + 0.18f * micro + soot * 0.45f + (1.0f - seam) * 0.16f - edgeWear * 0.22f, 0.22f, 0.94f);
                float metal = clamp(0.10f + edgeWear * 0.55f + rivet * 0.50f, 0.08f, 0.78f);
                dst.orm[i + 0] = toByte(ao);
                dst.orm[i + 1] = toByte(rough);
                dst.orm[i + 2] = toByte(metal);
            }
        }
        dst.norm = heightToNormal(S, h, 3.2f);
    }

    // 2. Gleaming Faceted Crinkled Gold Kapton MLI Thermal Foil (Apollo / Concept Art 01 & 03!)
    static void buildKaptonGold(CpuTextureData& dst, int S) {
        dst.size = S;
        dst.alb.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.orm.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.em.assign(static_cast<size_t>(S) * S * 3, 0);
        std::vector<float> h(static_cast<size_t>(S) * S);

        for (int y = 0; y < S; ++y) {
            float v = static_cast<float>(y) / S;
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                auto v1 = noise::voronoi2D(u * 12.0f, v * 12.0f, 12, 411u);
                auto v2 = noise::voronoi2D(u * 28.0f, v * 28.0f, 28, 523u);
                auto v3 = noise::voronoi2D(u * 54.0f, v * 54.0f, 54, 613u);
                float crease1 = v1.f2 - v1.f1;
                float crease2 = v2.f2 - v2.f1;
                float crease3 = v3.f2 - v3.f1;
                float fine = noise::fbm2D(u * 22.0f, v * 22.0f, 3, 22, 607u);

                float tapeMask = (std::fabs(std::fmod(u * 2.0f, 1.0f) - 0.5f) < 0.014f ||
                                  std::fabs(std::fmod(v * 2.0f, 1.0f) - 0.5f) < 0.014f) ? 1.0f : 0.0f;

                // Crisp angular diamond-crinkle foil facets
                float facet = clamp(crease1 * 0.78f + crease2 * 0.42f + crease3 * 0.18f +
                                    (v1.cellId - 0.5f) * 0.30f + (v2.cellId - 0.5f) * 0.16f + fine * 0.06f,
                                    0.0f, 1.5f);
                h[static_cast<size_t>(y) * S + x] = lerp(facet, 0.52f, tapeMask * 0.78f);

                Vec3 deepAmber(0.76f, 0.48f, 0.08f);
                Vec3 brightGold(1.00f, 0.80f, 0.24f);
                Vec3 col = lerp(deepAmber, brightGold, clamp(0.28f + v1.cellId * 0.45f + crease1 * 0.55f, 0.0f, 1.0f));
                Vec3 tape(0.70f, 0.38f, 0.07f);
                col = lerp(col, tape, tapeMask);

                size_t i = (static_cast<size_t>(y) * S + x) * 3;
                dst.alb[i + 0] = toByte(col.x);
                dst.alb[i + 1] = toByte(col.y);
                dst.alb[i + 2] = toByte(col.z);
                float ao = clamp(0.68f + 0.32f * smoothstep(0.0f, 0.18f, crease1) * (0.85f + 0.15f * smoothstep(0.0f, 0.15f, crease2)), 0.42f, 1.0f);
                float rough = lerp(clamp(0.14f + 0.18f * (1.0f - smoothstep(0.0f, 0.16f, crease1)) + fine * 0.05f, 0.12f, 0.36f), 0.30f, tapeMask);
                float metal = lerp(0.95f, 0.62f, tapeMask);
                dst.orm[i + 0] = toByte(ao);
                dst.orm[i + 1] = toByte(rough);
                dst.orm[i + 2] = toByte(metal);
            }
        }
        dst.norm = heightToNormal(S, h, 7.2f);
    }

    // 3. Brushed Raw Grade-5 Titanium & Structural Spaceframe Metal
    static void buildTitaniumTruss(CpuTextureData& dst, int S) {
        dst.size = S;
        dst.alb.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.orm.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.em.assign(static_cast<size_t>(S) * S * 3, 0);
        std::vector<float> h(static_cast<size_t>(S) * S);

        for (int y = 0; y < S; ++y) {
            float v = static_cast<float>(y) / S;
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float brush = noise::fbm2D(u * 10.0f, v * 84.0f, 3, 10, 701u);
                float wear = noise::fbm2D(u * 8.0f, v * 8.0f, 4, 8, 719u);
                float scratch = smoothstep(0.76f, 0.88f, noise::fbm2D(u * 32.0f, v * 6.0f, 2, 32, 733u));
                float seamX = smoothstep(0.008f, 0.020f, std::min(std::fmod(u * 4.0f, 1.0f), 1.0f - std::fmod(u * 4.0f, 1.0f)));
                float seamY = smoothstep(0.008f, 0.020f, std::min(std::fmod(v * 4.0f, 1.0f), 1.0f - std::fmod(v * 4.0f, 1.0f)));
                float seam = seamX * seamY;

                Vec3 col = Vec3(0.46f, 0.49f, 0.52f) * (0.80f + 0.28f * brush) * (0.82f + 0.22f * wear) * (0.58f + 0.42f * seam);
                col += Vec3(0.14f, 0.14f, 0.15f) * scratch;
                h[static_cast<size_t>(y) * S + x] = (0.5f + 0.14f * brush - 0.04f * scratch) * (0.45f + 0.55f * seam);

                size_t i = (static_cast<size_t>(y) * S + x) * 3;
                dst.alb[i + 0] = toByte(col.x);
                dst.alb[i + 1] = toByte(col.y);
                dst.alb[i + 2] = toByte(col.z);
                dst.orm[i + 0] = toByte(0.48f + 0.52f * seam);
                dst.orm[i + 1] = toByte(clamp(0.30f + 0.24f * (1.0f - brush) - 0.12f * scratch + (1.0f - seam) * 0.2f, 0.18f, 0.85f));
                dst.orm[i + 2] = toByte(0.88f);
            }
        }
        dst.norm = heightToNormal(S, h, 3.6f);
    }

    // 4. UDC-4 Docking Collar Hazard Yellow & Carbon Black Stripes with Chipped Bare Metal
    static void buildHazardCollar(CpuTextureData& dst, int S) {
        dst.size = S;
        dst.alb.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.orm.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.em.assign(static_cast<size_t>(S) * S * 3, 0);
        std::vector<float> h(static_cast<size_t>(S) * S);

        for (int y = 0; y < S; ++y) {
            float v = static_cast<float>(y) / S;
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float diag = std::fmod((u + v) * 8.0f, 1.0f);
                float stripe = smoothstep(0.47f, 0.50f, diag) - smoothstep(0.97f, 1.0f, diag);
                float chip = noise::fbm2D(u * 18.0f, v * 18.0f, 4, 18, 811u);
                float scratch = smoothstep(0.70f, 0.84f, chip);

                Vec3 yellow(0.86f, 0.64f, 0.05f);
                Vec3 black(0.10f, 0.11f, 0.13f);
                Vec3 bareMetal(0.56f, 0.58f, 0.61f);
                Vec3 col = lerp(black, yellow, stripe);
                col = lerp(col, bareMetal, scratch * 0.72f);

                h[static_cast<size_t>(y) * S + x] = 0.5f + 0.10f * stripe - 0.16f * scratch;
                size_t i = (static_cast<size_t>(y) * S + x) * 3;
                dst.alb[i + 0] = toByte(col.x);
                dst.alb[i + 1] = toByte(col.y);
                dst.alb[i + 2] = toByte(col.z);
                dst.orm[i + 0] = toByte(0.85f - 0.15f * scratch);
                dst.orm[i + 1] = toByte(lerp(0.56f, 0.26f, scratch));
                dst.orm[i + 2] = toByte(lerp(0.14f, 0.86f, scratch));
            }
        }
        dst.norm = heightToNormal(S, h, 3.0f);
    }

    // 5. Quilted Nomex Interior Sound-Dampening Bulkheads with Stitch Grooves & Dzus Border
    static void buildQuiltedNomex(CpuTextureData& dst, int S) {
        dst.size = S;
        dst.alb.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.orm.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.em.assign(static_cast<size_t>(S) * S * 3, 0);
        std::vector<float> h(static_cast<size_t>(S) * S);

        for (int y = 0; y < S; ++y) {
            float v = static_cast<float>(y) / S;
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float d1 = std::fmod((u + v) * 8.0f + 8.0f, 1.0f);
                float d2 = std::fmod((u - v) * 8.0f + 8.0f, 1.0f);
                float p1 = std::sin(d1 * PIf);
                float p2 = std::sin(d2 * PIf);
                float puff = std::pow(clamp(p1 * p2, 0.0f, 1.0f), 0.52f);

                float border = smoothstep(0.025f, 0.055f, std::min(std::min(u, 1.0f - u), std::min(v, 1.0f - v)));
                float weave = noise::fbm2D(u * 72.0f, v * 72.0f, 3, 72, 911u);
                float grime = noise::fbm2D(u * 6.0f, v * 6.0f, 3, 6, 929u);
                float stitch = smoothstep(0.02f, 0.07f, std::min(std::min(d1, 1.0f - d1), std::min(d2, 1.0f - d2)));

                float heightVal = (0.14f + 0.80f * puff + 0.06f * weave) * (0.35f + 0.65f * border) * (0.78f + 0.22f * stitch);
                h[static_cast<size_t>(y) * S + x] = heightVal;

                Vec3 fabric(0.75f, 0.72f, 0.65f);
                fabric *= (0.74f + 0.26f * puff) * (0.86f + 0.16f * grime) * (0.64f + 0.36f * border) * (0.80f + 0.20f * stitch);

                size_t i = (static_cast<size_t>(y) * S + x) * 3;
                dst.alb[i + 0] = toByte(fabric.x);
                dst.alb[i + 1] = toByte(fabric.y);
                dst.alb[i + 2] = toByte(fabric.z);
                dst.orm[i + 0] = toByte(clamp(0.38f + 0.62f * puff * border * stitch, 0.18f, 1.0f));
                dst.orm[i + 1] = toByte(0.86f + 0.08f * weave);
                dst.orm[i + 2] = toByte(0.02f);
            }
        }
        dst.norm = heightToNormal(S, h, 5.8f);
    }

    // 6. Dark Composite / Matte Cockpit Cowl & Armor Plating
    static void buildDarkComposite(CpuTextureData& dst, int S) {
        dst.size = S;
        dst.alb.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.orm.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.em.assign(static_cast<size_t>(S) * S * 3, 0);
        std::vector<float> h(static_cast<size_t>(S) * S);

        for (int y = 0; y < S; ++y) {
            float v = static_cast<float>(y) / S;
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float px = std::fmod(u * 4.0f, 1.0f);
                float py = std::fmod(v * 4.0f, 1.0f);
                float ed = std::min(std::min(px, 1.0f - px), std::min(py, 1.0f - py));
                float seam = smoothstep(0.008f, 0.022f, ed);
                float micro = noise::fbm2D(u * 38.0f, v * 38.0f, 4, 38, 1031u);
                float edgeWear = (1.0f - smoothstep(0.02f, 0.07f, ed)) * seam;

                Vec3 col = Vec3(0.15f, 0.165f, 0.185f) * (0.86f + 0.24f * micro) * (0.62f + 0.38f * seam);
                col += Vec3(0.15f, 0.16f, 0.17f) * edgeWear * micro;

                h[static_cast<size_t>(y) * S + x] = (0.5f + 0.07f * micro) * (0.40f + 0.60f * seam);
                size_t i = (static_cast<size_t>(y) * S + x) * 3;
                dst.alb[i + 0] = toByte(col.x);
                dst.alb[i + 1] = toByte(col.y);
                dst.alb[i + 2] = toByte(col.z);
                dst.orm[i + 0] = toByte(0.55f + 0.45f * seam);
                dst.orm[i + 1] = toByte(clamp(0.54f + 0.18f * micro - 0.26f * edgeWear, 0.20f, 0.88f));
                dst.orm[i + 2] = toByte(0.48f + 0.38f * edgeWear);
            }
        }
        dst.norm = heightToNormal(S, h, 3.2f);
    }

    // 7. Photovoltaic Solar Array Wing
    static void buildSolarPanel(CpuTextureData& dst, int S) {
        dst.size = S;
        dst.alb.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.orm.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.em.assign(static_cast<size_t>(S) * S * 3, 0);
        std::vector<float> h(static_cast<size_t>(S) * S);

        for (int y = 0; y < S; ++y) {
            float v = static_cast<float>(y) / S;
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float cx = std::fmod(u * 12.0f, 1.0f);
                float cy = std::fmod(v * 6.0f, 1.0f);
                float cellGrid = smoothstep(0.03f, 0.06f, std::min(std::min(cx, 1.0f - cx), std::min(cy, 1.0f - cy)));
                float busLine = (std::fabs(cx - 0.5f) < 0.022f) ? 1.0f : 0.0f;

                Vec3 silicon(0.09f, 0.18f, 0.36f);
                Vec3 frame(0.54f, 0.56f, 0.60f);
                Vec3 goldBus(0.84f, 0.66f, 0.24f);
                Vec3 col = lerp(frame, silicon, cellGrid);
                col = lerp(col, goldBus, busLine * cellGrid * 0.85f);

                h[static_cast<size_t>(y) * S + x] = 0.6f - 0.25f * cellGrid;
                size_t i = (static_cast<size_t>(y) * S + x) * 3;
                dst.alb[i + 0] = toByte(col.x);
                dst.alb[i + 1] = toByte(col.y);
                dst.alb[i + 2] = toByte(col.z);
                dst.orm[i + 0] = toByte(0.75f + 0.25f * cellGrid);
                dst.orm[i + 1] = toByte(lerp(0.38f, 0.12f, cellGrid));
                dst.orm[i + 2] = toByte(lerp(0.82f, 0.68f, cellGrid));
            }
        }
        dst.norm = heightToNormal(S, h, 2.5f);
    }

    // 8. Dark Charcoal Accordion Thermal Radiator Fins with Subtle Recessed Cherry-Red Heat Pipes
    static void buildRadiatorFin(CpuTextureData& dst, int S) {
        dst.size = S;
        dst.alb.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.orm.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.em.assign(static_cast<size_t>(S) * S * 3, 0);
        std::vector<float> h(static_cast<size_t>(S) * S);

        for (int y = 0; y < S; ++y) {
            float v = static_cast<float>(y) / S;
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float rib = 0.5f + 0.5f * std::sin(u * 36.0f * TAUf);
                float frame = smoothstep(0.05f, 0.10f, std::min(std::min(u, 1.0f - u), std::min(v, 1.0f - v)));
                float py = std::fmod(v * 6.0f, 1.0f);
                float groove = 1.0f - smoothstep(0.03f, 0.08f, std::fabs(py - 0.5f));
                float metalFin = lerp(0.085f, 0.14f, rib);

                Vec3 col = Vec3(metalFin, metalFin * 1.01f, metalFin * 1.04f);
                h[static_cast<size_t>(y) * S + x] = 0.30f + 0.55f * rib * (1.0f - groove * 0.45f);

                size_t i = (static_cast<size_t>(y) * S + x) * 3;
                dst.alb[i + 0] = toByte(col.x);
                dst.alb[i + 1] = toByte(col.y);
                dst.alb[i + 2] = toByte(col.z);
                dst.orm[i + 0] = toByte(0.42f + 0.58f * rib);
                dst.orm[i + 1] = toByte(0.42f);
                dst.orm[i + 2] = toByte(0.82f);

                // Thin recessed deep cherry-red coolant heat-pipe veins (never flat neon slabs!)
                float vein = frame * groove * std::pow(1.0f - rib, 0.8f) * 0.65f;
                dst.em[i + 0] = toByte(0.92f * vein);
                dst.em[i + 1] = toByte(0.11f * vein);
                dst.em[i + 2] = toByte(0.015f * vein);
            }
        }
        dst.norm = heightToNormal(S, h, 5.4f);
    }

    // 9. Cool Dark-Grey Carbonaceous & Nickel-Iron Asteroid Basalt (sharper angular fractures!)
    static void buildAsteroidRock(CpuTextureData& dst, int S) {
        dst.size = S;
        dst.alb.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.orm.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.em.assign(static_cast<size_t>(S) * S * 3, 0);
        std::vector<float> h(static_cast<size_t>(S) * S);

        for (int y = 0; y < S; ++y) {
            float v = static_cast<float>(y) / S;
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float baseN = noise::fbm2D(u * 8.0f, v * 8.0f, 5, 8, 1201u);
                float fineN = noise::fbm2D(u * 36.0f, v * 36.0f, 4, 36, 1237u);
                auto f1 = noise::voronoi2D(u * 9.0f, v * 9.0f, 9, 1301u);
                auto f2 = noise::voronoi2D(u * 20.0f, v * 20.0f, 20, 1367u);

                // Angular rock cleavage planes + sharp shallow micro-craters
                float ridge = clamp((f1.f2 - f1.f1) * 1.4f, 0.0f, 1.0f);
                float fracture = clamp((f2.f2 - f2.f1) * 1.6f, 0.0f, 1.0f);
                float bowl = (f2.f1 < 0.34f) ? (f2.f1 * f2.f1 / 0.1156f - 1.0f) * 0.14f : 0.0f;
                float heightVal = clamp(0.40f * baseN + 0.24f * fineN + 0.26f * ridge + 0.14f * fracture + bowl, 0.0f, 1.0f);
                h[static_cast<size_t>(y) * S + x] = heightVal;

                float oreVein = smoothstep(0.70f, 0.86f, noise::fbm2D(u * 14.0f, v * 14.0f, 3, 14, 1451u));
                Vec3 rock = lerp(Vec3(0.17f, 0.175f, 0.185f), Vec3(0.44f, 0.44f, 0.43f), heightVal);
                Vec3 nickel(0.56f, 0.58f, 0.60f);
                Vec3 col = lerp(rock, nickel, oreVein * 0.50f);

                size_t i = (static_cast<size_t>(y) * S + x) * 3;
                dst.alb[i + 0] = toByte(col.x);
                dst.alb[i + 1] = toByte(col.y);
                dst.alb[i + 2] = toByte(col.z);
                dst.orm[i + 0] = toByte(clamp(0.32f + 0.68f * heightVal, 0.18f, 1.0f));
                dst.orm[i + 1] = toByte(lerp(0.92f, 0.36f, oreVein));
                dst.orm[i + 2] = toByte(lerp(0.06f, 0.72f, oreVein));
            }
        }
        dst.norm = heightToNormal(S, h, 7.2f);
    }

    // 10. Corrugated ISO Intermodal Cargo Container
    static void buildCargoContainer(CpuTextureData& dst, int S) {
        dst.size = S;
        dst.alb.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.orm.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.em.assign(static_cast<size_t>(S) * S * 3, 0);
        std::vector<float> h(static_cast<size_t>(S) * S);

        for (int y = 0; y < S; ++y) {
            float v = static_cast<float>(y) / S;
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float border = smoothstep(0.05f, 0.08f, std::min(std::min(u, 1.0f - u), std::min(v, 1.0f - v)));
                float rib = 0.5f + 0.5f * std::sin(u * 20.0f * TAUf);
                float wear = noise::fbm2D(u * 12.0f, v * 12.0f, 4, 12, 1601u);

                Vec3 col = Vec3(0.70f, 0.68f, 0.65f) * (0.76f + 0.24f * rib) * (0.86f + 0.18f * wear);
                h[static_cast<size_t>(y) * S + x] = lerp(0.85f, 0.30f + 0.50f * rib, border);
                size_t i = (static_cast<size_t>(y) * S + x) * 3;
                dst.alb[i + 0] = toByte(col.x);
                dst.alb[i + 1] = toByte(col.y);
                dst.alb[i + 2] = toByte(col.z);
                dst.orm[i + 0] = toByte(0.58f + 0.42f * rib);
                dst.orm[i + 1] = toByte(0.54f + 0.24f * wear);
                dst.orm[i + 2] = toByte(0.46f);
            }
        }
        dst.norm = heightToNormal(S, h, 4.8f);
    }

    // 11. Perforated Industrial Steel Catwalk Deck Grating
    static void buildDeckGrating(CpuTextureData& dst, int S) {
        dst.size = S;
        dst.alb.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.orm.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.em.assign(static_cast<size_t>(S) * S * 3, 0);
        std::vector<float> h(static_cast<size_t>(S) * S);

        for (int y = 0; y < S; ++y) {
            float v = static_cast<float>(y) / S;
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float gx = std::fmod(u * 28.0f, 1.0f);
                float gy = std::fmod(v * 28.0f, 1.0f);
                float hole = (gx > 0.23f && gx < 0.77f && gy > 0.23f && gy < 0.77f) ? 1.0f : 0.0f;
                float frame = (u < 0.05f || u > 0.95f || v < 0.05f || v > 0.95f) ? 1.0f : 0.0f;
                float metalMask = std::max(1.0f - hole, frame);
                float scuff = noise::fbm2D(u * 14.0f, v * 14.0f, 3, 14, 1709u);

                Vec3 col = lerp(Vec3(0.045f, 0.050f, 0.058f), Vec3(0.32f, 0.34f, 0.36f) * (0.78f + 0.34f * scuff), metalMask);
                h[static_cast<size_t>(y) * S + x] = lerp(0.08f, 0.88f, metalMask);
                size_t i = (static_cast<size_t>(y) * S + x) * 3;
                dst.alb[i + 0] = toByte(col.x);
                dst.alb[i + 1] = toByte(col.y);
                dst.alb[i + 2] = toByte(col.z);
                dst.orm[i + 0] = toByte(lerp(0.16f, 0.92f, metalMask));
                dst.orm[i + 1] = toByte(lerp(0.92f, 0.34f + 0.16f * scuff, metalMask));
                dst.orm[i + 2] = toByte(lerp(0.10f, 0.86f, metalMask));
            }
        }
        dst.norm = heightToNormal(S, h, 5.8f);
    }

    // 12. Monumental Station Habitat Hull with Pinpoint Human-Scale Viewport Windows
    static void buildStationWindows(CpuTextureData& dst, int S) {
        dst.size = S;
        dst.alb.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.orm.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.em.assign(static_cast<size_t>(S) * S * 3, 0);
        std::vector<float> h(static_cast<size_t>(S) * S);

        for (int y = 0; y < S; ++y) {
            float v = static_cast<float>(y) / S;
            int rowIdx = static_cast<int>(v * 6.0f);
            float py = std::fmod(v * 6.0f, 1.0f);
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float px = std::fmod(u * 8.0f, 1.0f);
                float seam = smoothstep(0.004f, 0.012f, std::min(std::min(px, 1.0f - px), std::min(py, 1.0f - py)));
                float micro = noise::fbm2D(u * 22.0f, v * 22.0f, 3, 22, 1811u);

                bool inWinBand = (py > 0.455f && py < 0.545f);
                float wx = std::fmod(u * 52.0f, 1.0f);
                int wIdx = static_cast<int>(u * 52.0f);
                bool isWindow = inWinBand && (wx > 0.34f && wx < 0.66f);
                float winRnd = noise::hashFloat2(wIdx, rowIdx, 1901u);
                bool lit = isWindow && (winRnd > 0.50f);

                Vec3 hull = Vec3(0.79f, 0.80f, 0.82f) * (0.90f + 0.12f * micro) * (0.76f + 0.24f * seam);
                if (isWindow) hull = Vec3(0.05f, 0.06f, 0.08f);

                h[static_cast<size_t>(y) * S + x] = isWindow ? 0.18f : (0.68f * (0.68f + 0.32f * seam));

                size_t i = (static_cast<size_t>(y) * S + x) * 3;
                dst.alb[i + 0] = toByte(hull.x);
                dst.alb[i + 1] = toByte(hull.y);
                dst.alb[i + 2] = toByte(hull.z);
                dst.orm[i + 0] = toByte(isWindow ? 0.42f : (0.66f + 0.34f * seam));
                dst.orm[i + 1] = toByte(isWindow ? 0.12f : 0.62f);
                dst.orm[i + 2] = toByte(isWindow ? 0.12f : 0.24f);
                if (lit) {
                    bool coolLab = (winRnd > 0.86f);
                    Vec3 wc = coolLab ? Vec3(0.72f, 0.86f, 1.0f) : Vec3(1.0f, 0.72f, 0.36f);
                    float bright = 0.44f + 0.36f * noise::hashFloat2(wIdx, rowIdx, 1933u);
                    dst.em[i + 0] = toByte(wc.x * bright);
                    dst.em[i + 1] = toByte(wc.y * bright);
                    dst.em[i + 2] = toByte(wc.z * bright);
                }
            }
        }
        dst.norm = heightToNormal(S, h, 3.0f);
    }

    // 13. Apollo-Grade Lunar Basalt Regolith (ZERO polka-dot dark Voronoi pits!)
    static void buildLunarRegolith(CpuTextureData& dst, int S) {
        dst.size = S;
        dst.alb.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.orm.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.em.assign(static_cast<size_t>(S) * S * 3, 0);
        std::vector<float> h(static_cast<size_t>(S) * S);

        for (int y = 0; y < S; ++y) {
            float v = static_cast<float>(y) / S;
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float broad = noise::fbm2D(u * 5.0f, v * 5.0f, 5, 5, 2101u);
                float mid = noise::fbm2D(u * 16.0f, v * 16.0f, 4, 16, 2111u);
                float grit = noise::fbm2D(u * 58.0f, v * 58.0f, 3, 58, 2137u);
                auto c1 = noise::voronoi2D(u * 6.0f, v * 6.0f, 6, 2203u);
                auto pebbles = noise::voronoi2D(u * 38.0f, v * 38.0f, 38, 2251u);

                // Ultra-shallow Apollo regolith ripples (no dark speckling at repeat distance!)
                float bowl = (c1.f1 < 0.38f) ? (c1.f1 * c1.f1 / 0.1444f - 1.0f) * 0.024f : 0.0f;
                float rim = std::exp(-std::pow((c1.f1 - 0.40f) * 8.5f, 2.0f)) * 0.018f;
                float pebbleMask = (1.0f - smoothstep(0.06f, 0.15f, pebbles.f1)) * (pebbles.cellId >= 0.62f ? 1.0f : 0.0f);

                float hv = clamp(0.45f * broad + 0.25f * mid + 0.20f * grit + bowl + rim + pebbleMask * 0.08f + 0.08f, 0.0f, 1.0f);
                h[static_cast<size_t>(y) * S + x] = hv;

                // Subtle realistic Apollo grey-taupe basaltic dust (0.37 .. 0.53)
                float lum = lerp(0.37f, 0.53f, clamp(hv * 0.90f + pebbleMask * 0.12f, 0.0f, 1.0f));
                Vec3 dust(lum * 1.01f, lum * 0.99f, lum * 0.955f);
                size_t i = (static_cast<size_t>(y) * S + x) * 3;
                dst.alb[i + 0] = toByte(dust.x);
                dst.alb[i + 1] = toByte(dust.y);
                dst.alb[i + 2] = toByte(dust.z);
                dst.orm[i + 0] = toByte(clamp(0.86f + 0.14f * hv, 0.84f, 1.0f));
                dst.orm[i + 1] = toByte(0.95f - pebbleMask * 0.10f);
                dst.orm[i + 2] = toByte(0.02f);
            }
        }
        dst.norm = heightToNormal(S, h, 2.4f);
    }

    // 14. Vertical Terraced Hydroponic Garden Wall (Lush layered foliage + dark trays + warm grow LEDs!)
    static void buildHydroponics(CpuTextureData& dst, int S) {
        dst.size = S;
        dst.alb.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.orm.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.em.assign(static_cast<size_t>(S) * S * 3, 0);
        std::vector<float> h(static_cast<size_t>(S) * S);

        for (int y = 0; y < S; ++y) {
            float v = static_cast<float>(y) / S;
            float shelf = std::fmod(v * 5.0f, 1.0f);
            bool isRack = (shelf < 0.16f || shelf > 0.91f);
            bool isGrowLight = (shelf > 0.85f && shelf <= 0.91f);
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float leaf1 = noise::fbm2D(u * 28.0f, v * 28.0f, 4, 28, 2401u);
                auto leafVor = noise::voronoi2D(u * 26.0f, v * 22.0f, 26, 2447u);

                Vec3 col;
                float hv = 0.5f;
                size_t i = (static_cast<size_t>(y) * S + x) * 3;
                if (isGrowLight) {
                    col = Vec3(0.95f, 0.96f, 0.86f);
                    hv = 0.72f;
                    dst.em[i + 0] = toByte(1.0f);
                    dst.em[i + 1] = toByte(0.92f);
                    dst.em[i + 2] = toByte(0.70f);
                } else if (isRack) {
                    col = Vec3(0.24f, 0.26f, 0.28f);
                    hv = 0.86f;
                } else {
                    float canopy = clamp(leaf1 * 0.62f + (1.0f - leafVor.f1) * 0.48f, 0.0f, 1.0f);
                    col = lerp(Vec3(0.06f, 0.22f, 0.05f), Vec3(0.32f, 0.62f, 0.14f), canopy);
                    hv = 0.18f + 0.72f * canopy;
                }
                h[static_cast<size_t>(y) * S + x] = hv;
                dst.alb[i + 0] = toByte(col.x);
                dst.alb[i + 1] = toByte(col.y);
                dst.alb[i + 2] = toByte(col.z);
                dst.orm[i + 0] = toByte(isRack ? 0.82f : clamp(0.32f + 0.68f * hv, 0.2f, 1.0f));
                dst.orm[i + 1] = toByte(isRack ? 0.44f : 0.70f);
                dst.orm[i + 2] = toByte(isRack ? 0.74f : 0.02f);
            }
        }
        dst.norm = heightToNormal(S, h, 5.8f);
    }

    // 15. Chevron-Treaded Lunar Rover Tire (Deep rubber lugs dusted with basalt regolith)
    static void buildRoverTire(CpuTextureData& dst, int S) {
        dst.size = S;
        dst.alb.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.orm.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.em.assign(static_cast<size_t>(S) * S * 3, 0);
        std::vector<float> h(static_cast<size_t>(S) * S);

        for (int y = 0; y < S; ++y) {
            float v = static_cast<float>(y) / S;
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float chev = std::fmod(u * 16.0f + std::fabs(v - 0.5f) * 6.5f, 1.0f);
                float lug = smoothstep(0.32f, 0.44f, chev) - smoothstep(0.84f, 0.94f, chev);
                float dust = noise::fbm2D(u * 18.0f, v * 18.0f, 3, 18, 2609u);

                Vec3 rubber(0.08f, 0.085f, 0.09f);
                Vec3 regolithDust(0.40f, 0.39f, 0.37f);
                Vec3 col = lerp(rubber, regolithDust, (1.0f - lug) * 0.48f + dust * 0.18f);

                h[static_cast<size_t>(y) * S + x] = 0.18f + 0.78f * lug;
                size_t i = (static_cast<size_t>(y) * S + x) * 3;
                dst.alb[i + 0] = toByte(col.x);
                dst.alb[i + 1] = toByte(col.y);
                dst.alb[i + 2] = toByte(col.z);
                dst.orm[i + 0] = toByte(0.30f + 0.70f * lug);
                dst.orm[i + 1] = toByte(0.88f);
                dst.orm[i + 2] = toByte(0.06f);
            }
        }
        dst.norm = heightToNormal(S, h, 7.0f);
    }

    // 16. Multi-Layer Aerospace Canopy / Windshield Gold-Film Reflective Glass
    static void buildGlassCanopy(CpuTextureData& dst, int S) {
        dst.size = S;
        dst.alb.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.orm.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.em.assign(static_cast<size_t>(S) * S * 3, 0);
        std::vector<float> h(static_cast<size_t>(S) * S, 0.5f);

        for (int y = 0; y < S; ++y) {
            float v = static_cast<float>(y) / S;
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float edge = std::min(std::min(u, 1.0f - u), std::min(v, 1.0f - v));
                float gasket = 1.0f - smoothstep(0.02f, 0.05f, edge);
                float smudge = noise::fbm2D(u * 10.0f, v * 10.0f, 3, 10, 2903u);

                Vec3 tint = lerp(Vec3(0.055f, 0.075f, 0.095f), Vec3(0.08f, 0.08f, 0.08f), gasket);
                h[static_cast<size_t>(y) * S + x] = 0.5f + gasket * 0.3f;

                size_t i = (static_cast<size_t>(y) * S + x) * 3;
                dst.alb[i + 0] = toByte(tint.x);
                dst.alb[i + 1] = toByte(tint.y);
                dst.alb[i + 2] = toByte(tint.z);
                dst.orm[i + 0] = toByte(1.0f - gasket * 0.3f);
                dst.orm[i + 1] = toByte(clamp(lerp(0.07f + smudge * 0.07f, 0.65f, gasket), 0.06f, 0.85f));
                dst.orm[i + 2] = toByte(lerp(0.15f, 0.08f, gasket));
            }
        }
        dst.norm = heightToNormal(S, h, 2.0f);
    }

    // 17. Satin-Matte Aerospace Painted Alloy (ARV-6 Rover, Mag-Lev Tram, Interior Hulls — NO bricks!)
    static void buildPaintedAlloy(CpuTextureData& dst, int S) {
        dst.size = S;
        dst.alb.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.orm.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.em.assign(static_cast<size_t>(S) * S * 3, 0);
        std::vector<float> h(static_cast<size_t>(S) * S);

        for (int y = 0; y < S; ++y) {
            float v = static_cast<float>(y) / S;
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float px = std::fmod(u * 2.0f, 1.0f);
                float py = std::fmod(v * 2.0f, 1.0f);
                float ed = std::min(std::min(px, 1.0f - px), std::min(py, 1.0f - py));
                float seam = smoothstep(0.002f, 0.006f, ed);
                float micro = noise::fbm2D(u * 20.0f, v * 20.0f, 3, 20, 3109u);
                float grime = noise::fbm2D(u * 6.0f, v * 6.0f, 4, 6, 3121u);
                float chip = (1.0f - smoothstep(0.006f, 0.022f, ed)) * smoothstep(0.62f, 0.80f, micro);

                float rivet = 0.0f;
                if (ed > 0.012f && ed < 0.026f) {
                    float ru = std::fabs(std::fmod(u * 32.0f, 1.0f) - 0.5f);
                    float rv = std::fabs(std::fmod(v * 32.0f, 1.0f) - 0.5f);
                    rivet = 1.0f - smoothstep(0.10f, 0.22f, std::sqrt(ru * ru + rv * rv));
                }

                Vec3 paint = Vec3(0.86f, 0.855f, 0.84f) * (0.94f + 0.08f * grime) + Vec3(micro - 0.5f) * 0.015f;
                paint = lerp(paint, Vec3(0.50f, 0.52f, 0.55f), chip * 0.72f);
                paint *= (0.62f + 0.38f * seam) * (1.0f - rivet * 0.14f);

                h[static_cast<size_t>(y) * S + x] = (0.5f + 0.02f * micro) * (0.62f + 0.38f * seam) - rivet * 0.06f - chip * 0.04f;
                size_t i = (static_cast<size_t>(y) * S + x) * 3;
                dst.alb[i + 0] = toByte(paint.x);
                dst.alb[i + 1] = toByte(paint.y);
                dst.alb[i + 2] = toByte(paint.z);
                dst.orm[i + 0] = toByte(clamp(0.74f + 0.26f * seam - rivet * 0.10f, 0.35f, 1.0f));
                dst.orm[i + 1] = toByte(clamp(lerp(0.38f + 0.12f * micro, 0.24f, chip), 0.18f, 0.78f));
                dst.orm[i + 2] = toByte(lerp(0.18f, 0.88f, std::max(chip, rivet * 0.6f)));
            }
        }
        dst.norm = heightToNormal(S, h, 2.4f);
    }

    // 18. Photorealistic Human Skin (Micro-Pores, Fine Epidermal Wrinkles, Subdermal Hemoglobin Variation)
    static void buildHumanSkin(CpuTextureData& dst, int S) {
        dst.size = S;
        dst.alb.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.orm.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.em.assign(static_cast<size_t>(S) * S * 3, 0);
        std::vector<float> h(static_cast<size_t>(S) * S);

        for (int y = 0; y < S; ++y) {
            float v = static_cast<float>(y) / S;
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                // Multi-frequency biological skin structure: macro blotchiness, capillary warmth, fine micro-pores
                float macro = noise::fbm2D(u * 6.0f, v * 6.0f, 4, 6, 4111u);
                float vascular = noise::fbm2D(u * 14.0f + 1.3f, v * 14.0f + 2.7f, 3, 14, 4127u);
                auto poreCell = noise::voronoi2D(u * 64.0f, v * 64.0f, 64, 4139u);
                auto fineCell = noise::voronoi2D(u * 128.0f, v * 128.0f, 128, 4153u);
                float porePit = 1.0f - smoothstep(0.06f, 0.24f, poreCell.f1);
                float crease = 1.0f - smoothstep(0.02f, 0.14f, fineCell.f2 - fineCell.f1);
                float freckle = smoothstep(0.79f, 0.90f, noise::fbm2D(u * 26.0f, v * 26.0f, 3, 26, 4177u));

                // Neutral bright base so per-NPC skinTone tint multiplies cleanly without muddiness
                Vec3 base(0.955f, 0.935f, 0.922f);
                base.x += (vascular - 0.5f) * 0.045f;
                base.y -= (vascular - 0.5f) * 0.028f + freckle * 0.06f;
                base.z -= (vascular - 0.5f) * 0.035f + freckle * 0.09f;
                base *= (0.97f + 0.05f * macro) * (1.0f - porePit * 0.05f - crease * 0.03f);

                h[static_cast<size_t>(y) * S + x] = 0.58f - porePit * 0.14f - crease * 0.065f + (macro - 0.5f) * 0.04f;
                size_t i = (static_cast<size_t>(y) * S + x) * 3;
                dst.alb[i + 0] = toByte(base.x);
                dst.alb[i + 1] = toByte(base.y);
                dst.alb[i + 2] = toByte(base.z);
                dst.orm[i + 0] = toByte(clamp(0.92f - porePit * 0.16f - crease * 0.08f, 0.65f, 1.0f));
                dst.orm[i + 1] = toByte(clamp(0.55f + (macro - 0.5f) * 0.10f + porePit * 0.10f, 0.42f, 0.74f));
                dst.orm[i + 2] = toByte(0.0f);
            }
        }
        dst.norm = heightToNormal(S, h, 2.2f);
    }

    // 19. Anisotropic Human Hair Strands (Directional Fibrous Normals + Root-to-Tip Variation)
    static void buildHumanHair(CpuTextureData& dst, int S) {
        dst.size = S;
        dst.alb.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.orm.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.em.assign(static_cast<size_t>(S) * S * 3, 0);
        std::vector<float> h(static_cast<size_t>(S) * S);

        for (int y = 0; y < S; ++y) {
            float v = static_cast<float>(y) / S;
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float wave = std::sin(v * 6.28318f * 2.0f + u * 12.566f) * 0.015f;
                float clump = noise::fbm2D((u + wave) * 28.0f, v * 4.0f, 3, 28, 4327u);
                float strand = noise::fbm2D((u + wave) * 140.0f, v * 8.0f, 3, 140, 4339u);
                float fine = 0.5f + 0.5f * std::sin(((u + wave) * 240.0f + clump * 2.5f) * 6.28318f);
                float lum = clamp(0.62f + 0.26f * clump + 0.16f * strand + 0.08f * fine, 0.35f, 1.0f);
                // Slight root-to-tip sheen darkening
                float rootAO = 0.78f + 0.22f * smoothstep(0.0f, 0.30f, v);

                h[static_cast<size_t>(y) * S + x] = 0.25f + 0.45f * clump + 0.25f * strand + 0.08f * fine;
                size_t i = (static_cast<size_t>(y) * S + x) * 3;
                dst.alb[i + 0] = toByte(lum * rootAO);
                dst.alb[i + 1] = toByte(lum * rootAO * 0.98f);
                dst.alb[i + 2] = toByte(lum * rootAO * 0.96f);
                dst.orm[i + 0] = toByte(clamp(0.55f + 0.45f * clump * rootAO, 0.35f, 1.0f));
                dst.orm[i + 1] = toByte(clamp(0.32f + 0.20f * (1.0f - strand), 0.24f, 0.58f));
                dst.orm[i + 2] = toByte(0.05f);
            }
        }
        dst.norm = heightToNormal(S, h, 4.5f);
    }

    // 20. High-Detail Ballistic Ripstop / Cordura Flightsuit & Tactical Cloth Weave
    static void buildBallisticFabric(CpuTextureData& dst, int S) {
        dst.size = S;
        dst.alb.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.orm.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.em.assign(static_cast<size_t>(S) * S * 3, 0);
        std::vector<float> h(static_cast<size_t>(S) * S);

        for (int y = 0; y < S; ++y) {
            float v = static_cast<float>(y) / S;
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                // Micro Cordura twill weave + ripstop reinforcement grid + soft cloth folds
                float twill = 0.5f + 0.5f * std::sin((u * 192.0f + v * 192.0f) * 6.28318f);
                float cross = 0.5f + 0.5f * std::sin((u * 192.0f - v * 192.0f) * 6.28318f);
                float weave = 0.5f * (twill + cross);

                float gx = std::fabs(std::fmod(u * 24.0f, 1.0f) - 0.5f);
                float gy = std::fabs(std::fmod(v * 24.0f, 1.0f) - 0.5f);
                float ripGrid = (1.0f - smoothstep(0.02f, 0.06f, gx)) + (1.0f - smoothstep(0.02f, 0.06f, gy));
                ripGrid = clamp(ripGrid, 0.0f, 1.0f);

                // Stitched panel seam lines
                float seam = 1.0f - smoothstep(0.004f, 0.014f, std::fabs(std::fmod(u * 2.0f, 1.0f) - 0.5f));
                float stitch = seam * (0.5f + 0.5f * std::sin(v * 90.0f * 6.28318f));
                float fold = noise::fbm2D(u * 5.0f, v * 5.0f, 4, 5, 4517u);
                float wear = noise::fbm2D(u * 12.0f + 4.1f, v * 12.0f + 1.9f, 3, 12, 4549u);

                // (seams/stitches are now sculpted into the garment geometry; keep the weave subtle so it reads at close range)
                (void)stitch;
                float lum = clamp(0.86f + 0.10f * fold + 0.035f * weave + 0.012f * ripGrid, 0.45f, 1.0f);
                lum *= (0.94f + 0.08f * wear);

                h[static_cast<size_t>(y) * S + x] = 0.45f + 0.12f * fold + 0.06f * weave + 0.025f * ripGrid;
                size_t i = (static_cast<size_t>(y) * S + x) * 3;
                dst.alb[i + 0] = toByte(lum);
                dst.alb[i + 1] = toByte(lum * 0.995f);
                dst.alb[i + 2] = toByte(lum * 0.99f);
                dst.orm[i + 0] = toByte(clamp(0.84f + 0.14f * fold, 0.35f, 1.0f));
                dst.orm[i + 1] = toByte(clamp(0.76f + 0.14f * (1.0f - wear) - ripGrid * 0.06f, 0.58f, 0.94f));
                dst.orm[i + 2] = toByte(0.03f);
            }
        }
        dst.norm = heightToNormal(S, h, 3.6f);
    }

    // 21. Photorealistic Human Eye (White Sclera, Limbal Ring, Radial Iris Fibers & Dark Pupil)
    // UV mapping: centered on front pole (u=0.5, v=0.5) so eye geometry maps cleanly!
    static void buildHumanEye(CpuTextureData& dst, int S) {
        dst.size = S;
        dst.alb.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.orm.assign(static_cast<size_t>(S) * S * 3, 0);
        dst.em.assign(static_cast<size_t>(S) * S * 3, 0);
        std::vector<float> h(static_cast<size_t>(S) * S, 0.5f);

        for (int y = 0; y < S; ++y) {
            float v = static_cast<float>(y) / S;
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float dx = u - 0.5f;
                float dy = v - 0.5f;
                float r = std::sqrt(dx * dx + dy * dy);
                float ang = std::atan2(dy, dx);

                // Sclera with ultra-subtle vascular warmth toward the edges
                float vein = smoothstep(0.62f, 0.85f, noise::fbm2D(u * 14.0f, v * 14.0f, 3, 14, 4703u));
                Vec3 sclera = lerp(Vec3(0.93f, 0.91f, 0.89f), Vec3(0.86f, 0.72f, 0.70f), smoothstep(0.24f, 0.46f, r) * (0.35f + 0.65f * vein));

                // Iris: radial crypt fibers + bright collarette + dark limbal ring
                float radialFibers = 0.5f + 0.5f * std::sin(ang * 42.0f + noise::fbm2D(std::cos(ang) * 4.0f + 5.0f, std::sin(ang) * 4.0f + 5.0f, 3, 12, 4721u) * 5.0f);
                float fineSpokes = 0.5f + 0.5f * std::sin(ang * 96.0f + r * 30.0f);
                float collarette = 1.0f - smoothstep(0.01f, 0.055f, std::fabs(r - 0.125f));
                float limbal = smoothstep(0.165f, 0.215f, r) * (1.0f - smoothstep(0.215f, 0.238f, r));

                // Neutral grayscale iris luminance so per-NPC vertex color / tint picks exact iris hue!
                float irisLum = clamp(0.48f + 0.34f * radialFibers + 0.14f * fineSpokes + 0.20f * collarette, 0.22f, 1.0f);
                Vec3 irisCol = Vec3(irisLum, irisLum, irisLum) * (1.0f - limbal * 0.72f);

                // Pupil (jet black center)
                float pupilMask = 1.0f - smoothstep(0.068f, 0.082f, r);
                float irisMask = 1.0f - smoothstep(0.218f, 0.236f, r);

                Vec3 col = lerp(sclera, irisCol, irisMask);
                col = lerp(col, Vec3(0.015f, 0.015f, 0.018f), pupilMask);

                // Corneal bulge height
                h[static_cast<size_t>(y) * S + x] = 0.5f + (1.0f - smoothstep(0.0f, 0.23f, r)) * 0.22f;
                size_t i = (static_cast<size_t>(y) * S + x) * 3;
                dst.alb[i + 0] = toByte(col.x);
                dst.alb[i + 1] = toByte(col.y);
                dst.alb[i + 2] = toByte(col.z);
                dst.orm[i + 0] = toByte(1.0f - limbal * 0.25f);
                dst.orm[i + 1] = toByte(0.045f); // Wet glass cornea
                dst.orm[i + 2] = toByte(0.0f);
            }
        }
        dst.norm = heightToNormal(S, h, 1.4f);
    }
};

} // namespace meridian
