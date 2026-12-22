#pragma once

#include "../core/math_types.hpp"
#include "../core/noise.hpp"
#include "gl_loader.hpp"
#include <cmath>
#include <cstdint>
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
    COUNT = 15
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
        constexpr int S = 512;
        buildCeramicHull(mats[(int)MaterialId::CeramicHull], S);
        buildKaptonGold(mats[(int)MaterialId::KaptonGold], S);
        buildTitaniumTruss(mats[(int)MaterialId::TitaniumTruss], S);
        buildHazardCollar(mats[(int)MaterialId::HazardCollar], S);
        buildQuiltedNomex(mats[(int)MaterialId::QuiltedNomex], S);
        buildDarkComposite(mats[(int)MaterialId::DarkComposite], S);
        buildSolarPanel(mats[(int)MaterialId::SolarPanel], S);
        buildRadiatorFin(mats[(int)MaterialId::RadiatorFin], S);
        buildAsteroidRock(mats[(int)MaterialId::AsteroidRock], S);
        buildCargoContainer(mats[(int)MaterialId::CargoContainer], S);
        buildDeckGrating(mats[(int)MaterialId::DeckGrating], S);
        buildStationWindows(mats[(int)MaterialId::StationWindows], S);
        buildLunarRegolith(mats[(int)MaterialId::LunarRegolith], S);
        buildHydroponics(mats[(int)MaterialId::Hydroponics], S);
        buildRoverTire(mats[(int)MaterialId::RoverTire], S);
    }

private:
    static uint8_t toByte(float v) {
        return static_cast<uint8_t>(clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f);
    }

    static GLuint uploadRGB(int w, int h, const std::vector<uint8_t>& rgb, bool repeat = true) {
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
        return tex;
    }

    static std::vector<uint8_t> heightToNormal(int S, const std::vector<float>& h, float strength) {
        std::vector<uint8_t> out(S * S * 3);
        auto sample = [&](int x, int y) {
            x = (x % S + S) % S;
            y = (y % S + S) % S;
            return h[y * S + x];
        };
        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                float tl = sample(x - 1, y - 1), t = sample(x, y - 1), tr = sample(x + 1, y - 1);
                float l  = sample(x - 1, y),                           r  = sample(x + 1, y);
                float bl = sample(x - 1, y + 1), b = sample(x, y + 1), br = sample(x + 1, y + 1);
                float dx = (tr + 2.0f * r + br) - (tl + 2.0f * l + bl);
                float dy = (bl + 2.0f * b + br) - (tl + 2.0f * t + tr);
                Vec3 n = Vec3(-dx * strength, -dy * strength, 1.0f).normalized();
                int idx = (y * S + x) * 3;
                out[idx + 0] = toByte(n.x * 0.5f + 0.5f);
                out[idx + 1] = toByte(n.y * 0.5f + 0.5f);
                out[idx + 2] = toByte(n.z * 0.5f + 0.5f);
            }
        }
        return out;
    }

    static void finalizeMat(PBRMaterialTextures& dst, int S,
                            const std::vector<uint8_t>& alb,
                            const std::vector<float>& height,
                            const std::vector<uint8_t>& orm,
                            const std::vector<uint8_t>& em,
                            float normalStr) {
        dst.albedo = uploadRGB(S, S, alb);
        dst.normal = uploadRGB(S, S, heightToNormal(S, height, normalStr));
        dst.orm = uploadRGB(S, S, orm);
        dst.emissive = uploadRGB(S, S, em);
    }

    // 1. Matte White Silica Ceramic Thermal Panels (Doc 06 §2 — sleek hairline aerospace paneling!)
    void buildCeramicHull(PBRMaterialTextures& dst, int S) {
        std::vector<uint8_t> alb(S * S * 3), orm(S * S * 3), em(S * S * 3, 0);
        std::vector<float> h(S * S);

        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float v = static_cast<float>(y) / S;

                // Large crisp aerospace hull plates with fine hairline seams (NOT dark bricks!)
                int row = static_cast<int>(v * 4.0f);
                float shift = (row % 2) ? 0.5f : 0.0f;
                float px = std::fmod(u * 3.0f + shift, 1.0f);
                float py = std::fmod(v * 4.0f, 1.0f);
                int col = static_cast<int>(std::floor(u * 3.0f + shift)) % 3;

                float edgeX = std::min(px, 1.0f - px);
                float edgeY = std::min(py, 1.0f - py);
                float seam = smoothstep(0.005f, 0.015f, std::min(edgeX, edgeY));

                float sx = std::fmod(px * 2.0f, 1.0f);
                float sy = std::fmod(py * 2.0f, 1.0f);
                float subSeam = smoothstep(0.004f, 0.012f, std::min(std::min(sx, 1.0f - sx), std::min(sy, 1.0f - sy)));

                // Subtle flush corner fasteners
                float rx = std::min(std::fabs(px - 0.05f), std::fabs(px - 0.95f));
                float ry = std::min(std::fabs(py - 0.06f), std::fabs(py - 0.94f));
                float rivet = 1.0f - smoothstep(0.007f, 0.014f, std::sqrt(rx * rx + ry * ry));

                float panelTone = noise::hashFloat2(col, row, 101u);
                float micro = noise::fbm2D(u * 22.0f, v * 22.0f, 4, 22, 202u);
                float grime = noise::fbm2D(u * 5.0f, v * 5.0f, 4, 5, 303u);

                bool slatePanel = (panelTone > 0.78f);
                bool orangeAccent = (row == 2 && col == 1 && py > 0.42f && py < 0.58f);

                Vec3 base = slatePanel ? Vec3(0.64f, 0.67f, 0.70f) : Vec3(0.86f, 0.87f, 0.88f);
                base *= (0.93f + 0.10f * panelTone);
                if (orangeAccent) base = Vec3(0.82f, 0.36f, 0.14f);

                float edgeDirt = (1.0f - seam) * 0.32f + (1.0f - subSeam) * 0.10f;
                base *= (1.0f - edgeDirt) * (0.90f + 0.14f * grime);
                base += Vec3(micro - 0.5f) * 0.035f;
                if (rivet > 0.35f) base *= 0.78f;

                float heightVal = (0.50f + 0.07f * panelTone + 0.04f * micro) * (0.55f + 0.45f * seam) * (0.88f + 0.12f * subSeam) - rivet * 0.10f;
                h[y * S + x] = heightVal;

                int i = (y * S + x) * 3;
                alb[i + 0] = toByte(base.x);
                alb[i + 1] = toByte(base.y);
                alb[i + 2] = toByte(base.z);
                float ao = clamp(0.66f + 0.34f * seam * (0.88f + 0.12f * subSeam) - rivet * 0.12f, 0.35f, 1.0f);
                float rough = clamp(0.64f + 0.16f * micro + (1.0f - seam) * 0.12f - (slatePanel ? 0.12f : 0.0f), 0.25f, 0.92f);
                float metal = slatePanel ? 0.38f : (rivet > 0.35f ? 0.65f : 0.12f);
                orm[i + 0] = toByte(ao);
                orm[i + 1] = toByte(rough);
                orm[i + 2] = toByte(metal);
            }
        }
        finalizeMat(dst, S, alb, h, orm, em, 2.4f);
    }

    // 2. Crinkly Gold Kapton MLI Thermal Foil (Gleaming faceted Apollo/MERIDIAN gold!)
    void buildKaptonGold(PBRMaterialTextures& dst, int S) {
        std::vector<uint8_t> alb(S * S * 3), orm(S * S * 3), em(S * S * 3, 0);
        std::vector<float> h(S * S);

        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float v = static_cast<float>(y) / S;

                auto v1 = noise::voronoi2D(u * 10.0f, v * 10.0f, 10, 411u);
                auto v2 = noise::voronoi2D(u * 22.0f, v * 22.0f, 22, 523u);
                float crease1 = v1.f2 - v1.f1;
                float crease2 = v2.f2 - v2.f1;
                float fine = noise::fbm2D(u * 18.0f, v * 18.0f, 3, 18, 607u);

                float tapeMask = (std::fabs(std::fmod(u * 2.0f, 1.0f) - 0.5f) < 0.018f ||
                                  std::fabs(std::fmod(v * 2.0f, 1.0f) - 0.5f) < 0.018f) ? 1.0f : 0.0f;

                float facet = clamp(crease1 * 0.90f + crease2 * 0.35f + (v1.cellId - 0.5f) * 0.25f + fine * 0.10f, 0.0f, 1.4f);
                h[y * S + x] = lerp(facet, 0.55f, tapeMask * 0.75f);

                Vec3 gold = lerp(Vec3(0.84f, 0.60f, 0.14f), Vec3(1.00f, 0.84f, 0.32f), clamp(0.30f + v1.cellId * 0.50f + crease1 * 0.45f, 0.0f, 1.0f));
                Vec3 tape = Vec3(0.76f, 0.44f, 0.10f);
                Vec3 col = lerp(gold, tape, tapeMask);

                int i = (y * S + x) * 3;
                alb[i + 0] = toByte(col.x);
                alb[i + 1] = toByte(col.y);
                alb[i + 2] = toByte(col.z);
                float ao = clamp(0.74f + 0.26f * smoothstep(0.0f, 0.22f, crease1), 0.50f, 1.0f);
                float rough = lerp(clamp(0.22f + 0.18f * (1.0f - smoothstep(0.0f, 0.18f, crease1)) + fine * 0.06f, 0.18f, 0.44f), 0.34f, tapeMask);
                float metal = lerp(0.88f, 0.55f, tapeMask);
                orm[i + 0] = toByte(ao);
                orm[i + 1] = toByte(rough);
                orm[i + 2] = toByte(metal);
            }
        }
        finalizeMat(dst, S, alb, h, orm, em, 5.2f);
    }

    // 3. Brushed Raw Grade-5 Titanium & Structural Truss
    void buildTitaniumTruss(PBRMaterialTextures& dst, int S) {
        std::vector<uint8_t> alb(S * S * 3), orm(S * S * 3), em(S * S * 3, 0);
        std::vector<float> h(S * S);

        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float v = static_cast<float>(y) / S;

                // Anisotropic brushed metal grain along X
                float brush = noise::fbm2D(u * 8.0f, v * 64.0f, 3, 8, 701u);
                float wear = noise::fbm2D(u * 10.0f, v * 10.0f, 4, 10, 719u);
                float seamX = smoothstep(0.015f, 0.035f, std::min(std::fmod(u * 4.0f, 1.0f), 1.0f - std::fmod(u * 4.0f, 1.0f)));
                float seamY = smoothstep(0.015f, 0.035f, std::min(std::fmod(v * 4.0f, 1.0f), 1.0f - std::fmod(v * 4.0f, 1.0f)));
                float seam = seamX * seamY;

                Vec3 col = Vec3(0.40f, 0.43f, 0.47f) * (0.78f + 0.32f * brush) * (0.80f + 0.25f * wear) * (0.55f + 0.45f * seam);
                h[y * S + x] = (0.5f + 0.14f * brush) * (0.4f + 0.6f * seam);

                int i = (y * S + x) * 3;
                alb[i + 0] = toByte(col.x);
                alb[i + 1] = toByte(col.y);
                alb[i + 2] = toByte(col.z);
                orm[i + 0] = toByte(0.45f + 0.55f * seam);
                orm[i + 1] = toByte(clamp(0.32f + 0.26f * (1.0f - brush) + (1.0f - seam) * 0.2f, 0.20f, 0.85f));
                orm[i + 2] = toByte(0.84f);
            }
        }
        finalizeMat(dst, S, alb, h, orm, em, 3.2f);
    }

    // 4. UDC-4 Docking Collar Hazard Yellow & Carbon Black Stripes
    void buildHazardCollar(PBRMaterialTextures& dst, int S) {
        std::vector<uint8_t> alb(S * S * 3), orm(S * S * 3), em(S * S * 3, 0);
        std::vector<float> h(S * S);

        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float v = static_cast<float>(y) / S;
                float diag = std::fmod((u + v) * 8.0f, 1.0f);
                float stripe = smoothstep(0.47f, 0.50f, diag) - smoothstep(0.97f, 1.0f, diag);
                float chip = noise::fbm2D(u * 18.0f, v * 18.0f, 4, 18, 811u);
                float scratch = smoothstep(0.70f, 0.84f, chip);

                Vec3 yellow(0.88f, 0.66f, 0.05f);
                Vec3 black(0.11f, 0.12f, 0.14f);
                Vec3 bareMetal(0.54f, 0.57f, 0.60f);
                Vec3 col = lerp(black, yellow, stripe);
                col = lerp(col, bareMetal, scratch * 0.72f);

                h[y * S + x] = 0.5f + 0.12f * stripe - 0.15f * scratch;
                int i = (y * S + x) * 3;
                alb[i + 0] = toByte(col.x);
                alb[i + 1] = toByte(col.y);
                alb[i + 2] = toByte(col.z);
                orm[i + 0] = toByte(0.85f - 0.15f * scratch);
                orm[i + 1] = toByte(lerp(0.55f, 0.28f, scratch));
                orm[i + 2] = toByte(lerp(0.15f, 0.85f, scratch));
            }
        }
        finalizeMat(dst, S, alb, h, orm, em, 2.8f);
    }

    // 5. Quilted Nomex Interior Sound-Dampening Bulkheads (Concept Art 02!)
    void buildQuiltedNomex(PBRMaterialTextures& dst, int S) {
        std::vector<uint8_t> alb(S * S * 3), orm(S * S * 3), em(S * S * 3, 0);
        std::vector<float> h(S * S);

        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float v = static_cast<float>(y) / S;

                // Rotated 45-degree diamond quilt pattern!
                float d1 = std::fmod((u + v) * 8.0f + 8.0f, 1.0f);
                float d2 = std::fmod((u - v) * 8.0f + 8.0f, 1.0f);
                float p1 = std::sin(d1 * PIf);
                float p2 = std::sin(d2 * PIf);
                float puff = std::pow(clamp(p1 * p2, 0.0f, 1.0f), 0.55f);

                // Heavy panel border with Dzus straps
                float border = smoothstep(0.03f, 0.06f, std::min(std::min(u, 1.0f - u), std::min(v, 1.0f - v)));
                float weave = noise::fbm2D(u * 48.0f, v * 48.0f, 3, 48, 911u);
                float grime = noise::fbm2D(u * 6.0f, v * 6.0f, 3, 6, 929u);

                float heightVal = (0.15f + 0.78f * puff + 0.06f * weave) * (0.35f + 0.65f * border);
                h[y * S + x] = heightVal;

                Vec3 fabric(0.76f, 0.73f, 0.66f);
                fabric *= (0.76f + 0.24f * puff) * (0.88f + 0.14f * grime) * (0.65f + 0.35f * border);

                int i = (y * S + x) * 3;
                alb[i + 0] = toByte(fabric.x);
                alb[i + 1] = toByte(fabric.y);
                alb[i + 2] = toByte(fabric.z);
                orm[i + 0] = toByte(clamp(0.42f + 0.58f * puff * border, 0.2f, 1.0f));
                orm[i + 1] = toByte(0.86f + 0.08f * weave);
                orm[i + 2] = toByte(0.02f);
            }
        }
        finalizeMat(dst, S, alb, h, orm, em, 5.2f);
    }

    // 6. Dark Composite / Matte Cockpit Cowl & Armor Plating
    void buildDarkComposite(PBRMaterialTextures& dst, int S) {
        std::vector<uint8_t> alb(S * S * 3), orm(S * S * 3), em(S * S * 3, 0);
        std::vector<float> h(S * S);

        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float v = static_cast<float>(y) / S;
                float px = std::fmod(u * 4.0f, 1.0f);
                float py = std::fmod(v * 4.0f, 1.0f);
                float seam = smoothstep(0.015f, 0.032f, std::min(std::min(px, 1.0f - px), std::min(py, 1.0f - py)));
                float micro = noise::fbm2D(u * 32.0f, v * 32.0f, 4, 32, 1031u);
                float edgeWear = (1.0f - smoothstep(0.03f, 0.08f, std::min(std::min(px, 1.0f - px), std::min(py, 1.0f - py)))) * seam;

                Vec3 col = Vec3(0.16f, 0.18f, 0.20f) * (0.85f + 0.25f * micro) * (0.6f + 0.4f * seam);
                col += Vec3(0.14f, 0.15f, 0.16f) * edgeWear * micro;

                h[y * S + x] = (0.5f + 0.08f * micro) * (0.35f + 0.65f * seam);
                int i = (y * S + x) * 3;
                alb[i + 0] = toByte(col.x);
                alb[i + 1] = toByte(col.y);
                alb[i + 2] = toByte(col.z);
                orm[i + 0] = toByte(0.55f + 0.45f * seam);
                orm[i + 1] = toByte(clamp(0.58f + 0.18f * micro - 0.24f * edgeWear, 0.22f, 0.90f));
                orm[i + 2] = toByte(0.45f + 0.35f * edgeWear);
            }
        }
        finalizeMat(dst, S, alb, h, orm, em, 3.0f);
    }

    // 7. Photovoltaic Solar Array Wing (Reflective sapphire silicon + fine gold busbars!)
    void buildSolarPanel(PBRMaterialTextures& dst, int S) {
        std::vector<uint8_t> alb(S * S * 3), orm(S * S * 3), em(S * S * 3, 0);
        std::vector<float> h(S * S);

        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float v = static_cast<float>(y) / S;
                float cx = std::fmod(u * 12.0f, 1.0f);
                float cy = std::fmod(v * 6.0f, 1.0f);
                float cellGrid = smoothstep(0.03f, 0.06f, std::min(std::min(cx, 1.0f - cx), std::min(cy, 1.0f - cy)));
                float busLine = (std::fabs(cx - 0.5f) < 0.025f) ? 1.0f : 0.0f;

                Vec3 silicon(0.12f, 0.22f, 0.40f);
                Vec3 frame(0.54f, 0.56f, 0.60f);
                Vec3 goldBus(0.84f, 0.66f, 0.26f);
                Vec3 col = lerp(frame, silicon, cellGrid);
                col = lerp(col, goldBus, busLine * cellGrid * 0.85f);

                h[y * S + x] = 0.6f - 0.25f * cellGrid;
                int i = (y * S + x) * 3;
                alb[i + 0] = toByte(col.x);
                alb[i + 1] = toByte(col.y);
                alb[i + 2] = toByte(col.z);
                orm[i + 0] = toByte(0.75f + 0.25f * cellGrid);
                orm[i + 1] = toByte(lerp(0.40f, 0.16f, cellGrid));
                orm[i + 2] = toByte(lerp(0.80f, 0.65f, cellGrid));
            }
        }
        finalizeMat(dst, S, alb, h, orm, em, 2.2f);
    }

    // 8. Accordion Thermal Radiator Fin (Dark charcoal louvers with subtle cherry-red coolant veins!)
    void buildRadiatorFin(PBRMaterialTextures& dst, int S) {
        std::vector<uint8_t> alb(S * S * 3), orm(S * S * 3), em(S * S * 3);
        std::vector<float> h(S * S);

        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float v = static_cast<float>(y) / S;
                float rib = 0.5f + 0.5f * std::sin(u * 28.0f * TAUf);
                float frame = smoothstep(0.05f, 0.10f, std::min(std::min(u, 1.0f - u), std::min(v, 1.0f - v)));
                float pipe = smoothstep(0.07f, 0.14f, std::min(std::fmod(v * 4.0f, 1.0f), 1.0f - std::fmod(v * 4.0f, 1.0f)));

                Vec3 col = Vec3(0.14f, 0.15f, 0.17f) * (0.72f + 0.28f * rib);
                h[y * S + x] = 0.35f + 0.45f * rib * pipe;

                int i = (y * S + x) * 3;
                alb[i + 0] = toByte(col.x);
                alb[i + 1] = toByte(col.y);
                alb[i + 2] = toByte(col.z);
                orm[i + 0] = toByte(0.55f + 0.45f * rib);
                orm[i + 1] = toByte(0.48f);
                orm[i + 2] = toByte(0.75f);

                // Subtle deep cherry-red thermal veins (never overblown neon!)
                float vein = frame * pipe * std::pow(rib, 3.0f) * 0.52f;
                em[i + 0] = toByte(0.95f * vein);
                em[i + 1] = toByte(0.12f * vein);
                em[i + 2] = toByte(0.02f * vein);
            }
        }
        finalizeMat(dst, S, alb, h, orm, em, 4.5f);
    }

    // 9. Cratered Metallic / Silicate Asteroid Rock
    void buildAsteroidRock(PBRMaterialTextures& dst, int S) {
        std::vector<uint8_t> alb(S * S * 3), orm(S * S * 3), em(S * S * 3, 0);
        std::vector<float> h(S * S);

        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float v = static_cast<float>(y) / S;

                float baseN = noise::fbm2D(u * 8.0f, v * 8.0f, 5, 8, 1201u);
                float fineN = noise::fbm2D(u * 28.0f, v * 28.0f, 4, 28, 1237u);
                auto c1 = noise::voronoi2D(u * 6.0f, v * 6.0f, 6, 1301u);
                auto c2 = noise::voronoi2D(u * 16.0f, v * 16.0f, 16, 1367u);

                auto craterProfile = [](float d) {
                    if (d < 0.45f) return (d * d / 0.2025f - 1.0f) * 0.45f;
                    return std::exp(-std::pow((d - 0.46f) * 7.5f, 2.0f)) * 0.18f;
                };
                float cr = craterProfile(c1.f1) + craterProfile(c2.f1) * 0.45f;
                float heightVal = clamp(0.55f * baseN + 0.25f * fineN + cr + 0.22f, 0.0f, 1.0f);
                h[y * S + x] = heightVal;

                // Exposed metallic nickel-iron veins glinting in sunlight
                float oreVein = smoothstep(0.68f, 0.82f, noise::fbm2D(u * 12.0f, v * 12.0f, 3, 12, 1451u));
                Vec3 rock = lerp(Vec3(0.20f, 0.19f, 0.18f), Vec3(0.46f, 0.44f, 0.41f), heightVal);
                Vec3 iron(0.58f, 0.56f, 0.52f);
                Vec3 col = lerp(rock, iron, oreVein * 0.55f);

                int i = (y * S + x) * 3;
                alb[i + 0] = toByte(col.x);
                alb[i + 1] = toByte(col.y);
                alb[i + 2] = toByte(col.z);
                orm[i + 0] = toByte(clamp(0.35f + 0.65f * heightVal, 0.18f, 1.0f));
                orm[i + 1] = toByte(lerp(0.92f, 0.42f, oreVein));
                orm[i + 2] = toByte(lerp(0.06f, 0.68f, oreVein));
            }
        }
        finalizeMat(dst, S, alb, h, orm, em, 6.5f);
    }

    // 10. Corrugated ISO Intermodal Cargo Container
    void buildCargoContainer(PBRMaterialTextures& dst, int S) {
        std::vector<uint8_t> alb(S * S * 3), orm(S * S * 3), em(S * S * 3, 0);
        std::vector<float> h(S * S);

        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float v = static_cast<float>(y) / S;
                float border = smoothstep(0.05f, 0.08f, std::min(std::min(u, 1.0f - u), std::min(v, 1.0f - v)));
                float rib = 0.5f + 0.5f * std::sin(u * 18.0f * TAUf);
                float wear = noise::fbm2D(u * 12.0f, v * 12.0f, 4, 12, 1601u);

                Vec3 col = Vec3(0.68f, 0.66f, 0.63f) * (0.76f + 0.24f * rib) * (0.85f + 0.2f * wear);
                h[y * S + x] = lerp(0.85f, 0.3f + 0.5f * rib, border);
                int i = (y * S + x) * 3;
                alb[i + 0] = toByte(col.x);
                alb[i + 1] = toByte(col.y);
                alb[i + 2] = toByte(col.z);
                orm[i + 0] = toByte(0.60f + 0.40f * rib);
                orm[i + 1] = toByte(0.55f + 0.25f * wear);
                orm[i + 2] = toByte(0.45f);
            }
        }
        finalizeMat(dst, S, alb, h, orm, em, 4.5f);
    }

    // 11. Perforated Industrial Steel Catwalk Deck Grating (Concept Art 02!)
    void buildDeckGrating(PBRMaterialTextures& dst, int S) {
        std::vector<uint8_t> alb(S * S * 3), orm(S * S * 3), em(S * S * 3, 0);
        std::vector<float> h(S * S);

        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float v = static_cast<float>(y) / S;
                float gx = std::fmod(u * 24.0f, 1.0f);
                float gy = std::fmod(v * 24.0f, 1.0f);
                float hole = (gx > 0.22f && gx < 0.78f && gy > 0.22f && gy < 0.78f) ? 1.0f : 0.0f;
                float frame = (u < 0.06f || u > 0.94f || v < 0.06f || v > 0.94f) ? 1.0f : 0.0f;
                float metalMask = std::max(1.0f - hole, frame);
                float scuff = noise::fbm2D(u * 14.0f, v * 14.0f, 3, 14, 1709u);

                Vec3 col = lerp(Vec3(0.06f, 0.07f, 0.08f), Vec3(0.32f, 0.34f, 0.36f) * (0.8f + 0.3f * scuff), metalMask);
                h[y * S + x] = lerp(0.10f, 0.85f, metalMask);
                int i = (y * S + x) * 3;
                alb[i + 0] = toByte(col.x);
                alb[i + 1] = toByte(col.y);
                alb[i + 2] = toByte(col.z);
                orm[i + 0] = toByte(lerp(0.18f, 0.92f, metalMask));
                orm[i + 1] = toByte(lerp(0.90f, 0.38f + 0.15f * scuff, metalMask));
                orm[i + 2] = toByte(lerp(0.10f, 0.82f, metalMask));
            }
        }
        finalizeMat(dst, S, alb, h, orm, em, 5.0f);
    }

    // 12. Monumental Station Habitat Hull with Delicate Human-Scale Pinpoint Viewport Windows (Doc 06 §3!)
    void buildStationWindows(PBRMaterialTextures& dst, int S) {
        std::vector<uint8_t> alb(S * S * 3), orm(S * S * 3), em(S * S * 3, 0);
        std::vector<float> h(S * S);

        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float v = static_cast<float>(y) / S;

                float px = std::fmod(u * 8.0f, 1.0f);
                float py = std::fmod(v * 6.0f, 1.0f);
                int rowIdx = static_cast<int>(v * 6.0f);
                float seam = smoothstep(0.008f, 0.020f, std::min(std::min(px, 1.0f - px), std::min(py, 1.0f - py)));
                float micro = noise::fbm2D(u * 20.0f, v * 20.0f, 3, 20, 1811u);

                // Delicate, human-scale 0.6m x 0.4m recessed viewport windows (subtle warm glow, NOT white bars!)
                bool inWinBand = (py > 0.45f && py < 0.55f);
                float wx = std::fmod(u * 48.0f, 1.0f);
                int wIdx = static_cast<int>(u * 48.0f);
                bool isWindow = inWinBand && (wx > 0.34f && wx < 0.66f);
                float winRnd = noise::hashFloat2(wIdx, rowIdx, 1901u);
                bool lit = isWindow && (winRnd > 0.52f);

                Vec3 hull = Vec3(0.76f, 0.78f, 0.80f) * (0.90f + 0.14f * micro) * (0.78f + 0.22f * seam);
                if (isWindow) hull = Vec3(0.06f, 0.07f, 0.09f);

                h[y * S + x] = isWindow ? 0.20f : (0.65f * (0.65f + 0.35f * seam));

                int i = (y * S + x) * 3;
                alb[i + 0] = toByte(hull.x);
                alb[i + 1] = toByte(hull.y);
                alb[i + 2] = toByte(hull.z);
                orm[i + 0] = toByte(isWindow ? 0.45f : (0.68f + 0.32f * seam));
                orm[i + 1] = toByte(isWindow ? 0.14f : 0.64f);
                orm[i + 2] = toByte(isWindow ? 0.10f : 0.24f);
                if (lit) {
                    bool coolLab = (winRnd > 0.88f);
                    Vec3 wc = coolLab ? Vec3(0.70f, 0.85f, 1.0f) : Vec3(1.0f, 0.72f, 0.36f);
                    float bright = 0.42f + 0.35f * noise::hashFloat2(wIdx, rowIdx, 1933u);
                    em[i + 0] = toByte(wc.x * bright);
                    em[i + 1] = toByte(wc.y * bright);
                    em[i + 2] = toByte(wc.z * bright);
                }
            }
        }
        finalizeMat(dst, S, alb, h, orm, em, 2.8f);
    }

    // 13. Lunar Basalt Regolith Dust & Micro-Craters (Vespera-II Shackleton-4 Surface — Concept Art 05!)
    void buildLunarRegolith(PBRMaterialTextures& dst, int S) {
        std::vector<uint8_t> alb(S * S * 3), orm(S * S * 3), em(S * S * 3, 0);
        std::vector<float> h(S * S);

        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float v = static_cast<float>(y) / S;
                float broad = noise::fbm2D(u * 6.0f, v * 6.0f, 5, 6, 2101u);
                float grit = noise::fbm2D(u * 36.0f, v * 36.0f, 4, 36, 2137u);
                auto c1 = noise::voronoi2D(u * 7.0f, v * 7.0f, 7, 2203u);
                auto pebbles = noise::voronoi2D(u * 26.0f, v * 26.0f, 26, 2251u);

                float bowl = (c1.f1 < 0.42f) ? (c1.f1 * c1.f1 / 0.1764f - 1.0f) * 0.25f : 0.0f;
                float rim = std::exp(-std::pow((c1.f1 - 0.44f) * 8.0f, 2.0f)) * 0.10f;
                float pebble = (1.0f - smoothstep(0.08f, 0.22f, pebbles.f1)) * 0.18f;

                float hv = clamp(0.48f * broad + 0.28f * grit + bowl + rim + pebble + 0.18f, 0.0f, 1.0f);
                h[y * S + x] = hv;

                Vec3 dust = lerp(Vec3(0.24f, 0.235f, 0.225f), Vec3(0.56f, 0.545f, 0.52f), hv);
                int i = (y * S + x) * 3;
                alb[i + 0] = toByte(dust.x);
                alb[i + 1] = toByte(dust.y);
                alb[i + 2] = toByte(dust.z);
                orm[i + 0] = toByte(clamp(0.45f + 0.55f * hv, 0.25f, 1.0f));
                orm[i + 1] = toByte(0.94f);
                orm[i + 2] = toByte(0.03f);
            }
        }
        finalizeMat(dst, S, alb, h, orm, em, 5.5f);
    }

    // 14. Vertical Terraced Hydroponic Garden Wall (Port Vesper Concourse — Concept Art 12!)
    void buildHydroponics(PBRMaterialTextures& dst, int S) {
        std::vector<uint8_t> alb(S * S * 3), orm(S * S * 3), em(S * S * 3, 0);
        std::vector<float> h(S * S);

        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float v = static_cast<float>(y) / S;
                float shelf = std::fmod(v * 5.0f, 1.0f);
                bool isRack = (shelf < 0.16f || shelf > 0.90f);
                bool isGrowLight = (shelf > 0.84f && shelf <= 0.90f);

                float leaf1 = noise::fbm2D(u * 26.0f, v * 26.0f, 4, 26, 2401u);
                auto leafVor = noise::voronoi2D(u * 22.0f, v * 18.0f, 22, 2447u);

                Vec3 col;
                float hv = 0.5f;
                int i = (y * S + x) * 3;
                if (isGrowLight) {
                    col = Vec3(0.95f, 0.96f, 0.86f);
                    hv = 0.72f;
                    em[i + 0] = toByte(1.0f);
                    em[i + 1] = toByte(0.94f);
                    em[i + 2] = toByte(0.74f);
                } else if (isRack) {
                    col = Vec3(0.32f, 0.34f, 0.36f);
                    hv = 0.85f;
                } else {
                    float canopy = clamp(leaf1 * 0.65f + (1.0f - leafVor.f1) * 0.45f, 0.0f, 1.0f);
                    col = lerp(Vec3(0.08f, 0.24f, 0.07f), Vec3(0.36f, 0.64f, 0.18f), canopy);
                    hv = 0.20f + 0.68f * canopy;
                }
                h[y * S + x] = hv;
                alb[i + 0] = toByte(col.x);
                alb[i + 1] = toByte(col.y);
                alb[i + 2] = toByte(col.z);
                orm[i + 0] = toByte(isRack ? 0.85f : clamp(0.35f + 0.65f * hv, 0.2f, 1.0f));
                orm[i + 1] = toByte(isRack ? 0.42f : 0.72f);
                orm[i + 2] = toByte(isRack ? 0.72f : 0.02f);
            }
        }
        finalizeMat(dst, S, alb, h, orm, em, 5.2f);
    }

    // 15. Chevron-Treaded Lunar Rover Tire (ARV-6 Pathfinder — Concept Art 05!)
    void buildRoverTire(PBRMaterialTextures& dst, int S) {
        std::vector<uint8_t> alb(S * S * 3), orm(S * S * 3), em(S * S * 3, 0);
        std::vector<float> h(S * S);

        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                float u = static_cast<float>(x) / S;
                float v = static_cast<float>(y) / S;
                float chev = std::fmod(u * 14.0f + std::fabs(v - 0.5f) * 6.0f, 1.0f);
                float lug = smoothstep(0.35f, 0.48f, chev) - smoothstep(0.85f, 0.96f, chev);
                float dust = noise::fbm2D(u * 16.0f, v * 16.0f, 3, 16, 2609u);

                Vec3 rubber = Vec3(0.10f, 0.105f, 0.11f);
                Vec3 regolithDust = Vec3(0.38f, 0.37f, 0.35f);
                Vec3 col = lerp(rubber, regolithDust, (1.0f - lug) * 0.45f + dust * 0.22f);

                h[y * S + x] = 0.22f + 0.72f * lug;
                int i = (y * S + x) * 3;
                alb[i + 0] = toByte(col.x);
                alb[i + 1] = toByte(col.y);
                alb[i + 2] = toByte(col.z);
                orm[i + 0] = toByte(0.35f + 0.65f * lug);
                orm[i + 1] = toByte(0.86f);
                orm[i + 2] = toByte(0.08f);
            }
        }
        finalizeMat(dst, S, alb, h, orm, em, 6.2f);
    }
};

} // namespace meridian
