#pragma once

#include "../core/math_types.hpp"
#include "../core/noise.hpp"
#include "../sim/surface.hpp"
#include "../sim/world.hpp"
#include "gl_loader.hpp"
#include "proc_textures.hpp"
#include <cmath>
#include <cstdint>
#include <vector>

namespace meridian {

struct Vertex {
    Vec3 pos;
    Vec3 normal;
    Vec2 uv;
    Vec4 tangent; // xyz + handedness
    Vec4 color;   // rgb tint, a emissive mask
};

struct MeshPart {
    GLuint vao = 0;
    GLuint vbo = 0;
    GLuint ebo = 0;
    GLsizei indexCount = 0;

    MaterialId material = MaterialId::CeramicHull;
    Vec3 tint = {1.0f, 1.0f, 1.0f};
    float roughnessScale = 1.0f;
    float metallicScale = 1.0f;
    float normalStrength = 1.0f;
    Vec3 emissiveColor = {0.0f, 0.0f, 0.0f};
    float emissiveBoost = 1.0f;
    float uvScale = 1.0f;
    bool isInterior = false;
    bool isRadiator = false;
    int mfdSlot = -1; // 0..4 for the 5 cockpit MFDs
    int animGroup = 0; // 0=static, 1=centrifuge ring A, 2=centrifuge ring B
};

struct MeshBundle {
    std::vector<MeshPart> parts;
};

struct RawMeshBuilder {
    std::vector<Vertex> verts;
    std::vector<uint32_t> indices;

    void clear() { verts.clear(); indices.clear(); }

    static Vec4 computeTangentForNormal(const Vec3& n) {
        Vec3 up = (std::fabs(n.y) < 0.92f) ? Vec3(0, 1, 0) : Vec3(1, 0, 0);
        Vec3 t = up.cross(n).normalized();
        return {t.x, t.y, t.z, 1.0f};
    }

    void addTri(const Vertex& a, const Vertex& b, const Vertex& c) {
        uint32_t base = static_cast<uint32_t>(verts.size());
        verts.push_back(a);
        verts.push_back(b);
        verts.push_back(c);
        indices.push_back(base);
        indices.push_back(base + 1);
        indices.push_back(base + 2);
    }

    void addQuad(const Vec3& p0, const Vec3& p1, const Vec3& p2, const Vec3& p3,
                 const Vec2& uv0, const Vec2& uv1, const Vec2& uv2, const Vec2& uv3,
                 const Vec4& col = {1, 1, 1, 0}) {
        Vec3 n = (p1 - p0).cross(p2 - p0).normalized();
        Vec3 t = (p1 - p0).normalized();
        Vec4 tang{t.x, t.y, t.z, 1.0f};
        uint32_t base = static_cast<uint32_t>(verts.size());
        verts.push_back({p0, n, uv0, tang, col});
        verts.push_back({p1, n, uv1, tang, col});
        verts.push_back({p2, n, uv2, tang, col});
        verts.push_back({p3, n, uv3, tang, col});
        indices.push_back(base + 0); indices.push_back(base + 1); indices.push_back(base + 2);
        indices.push_back(base + 0); indices.push_back(base + 2); indices.push_back(base + 3);
    }

    // Oriented box with world-proportional UVs so ceramic tiles & Nomex never stretch!
    void addBox(const Vec3& center, const Vec3& halfSize, const Quat& rot = Quat::identity(),
                const Vec4& col = {1, 1, 1, 0}, float uvDensity = 0.25f) {
        Vec3 hx = rot.rotate({halfSize.x, 0, 0});
        Vec3 hy = rot.rotate({0, halfSize.y, 0});
        Vec3 hz = rot.rotate({0, 0, halfSize.z});

        auto face = [&](const Vec3& dir, const Vec3& uAxis, const Vec3& vAxis, float uLen, float vLen) {
            Vec3 fc = center + dir;
            Vec3 p0 = fc - uAxis - vAxis;
            Vec3 p1 = fc + uAxis - vAxis;
            Vec3 p2 = fc + uAxis + vAxis;
            Vec3 p3 = fc - uAxis + vAxis;
            float su = uLen * uvDensity;
            float sv = vLen * uvDensity;
            addQuad(p0, p1, p2, p3, {0, 0}, {su, 0}, {su, sv}, {0, sv}, col);
        };
        float wx = halfSize.x * 2.0f, wy = halfSize.y * 2.0f, wz = halfSize.z * 2.0f;
        face( hz,  hx,  hy, wx, wy);
        face(-hz, -hx,  hy, wx, wy);
        face( hx, -hz,  hy, wz, wy);
        face(-hx,  hz,  hy, wz, wy);
        face( hy,  hx, -hz, wx, wz);
        face(-hy,  hx,  hz, wx, wz);
    }

    // Tapered hull frustum (chamfered aerospace nose/fuselage section along Z)
    void addTaperedHull(const Vec3& center, float zBack, float zFront,
                        float wBack, float hBack, float wFront, float hFront,
                        const Vec4& col = {1, 1, 1, 0}, float uvDensity = 0.2f) {
        auto pt = [&](float x, float y, float z) { return center + Vec3{x, y, z}; };
        Vec3 b0 = pt(-wBack, -hBack, zBack),  b1 = pt( wBack, -hBack, zBack);
        Vec3 b2 = pt( wBack,  hBack, zBack),  b3 = pt(-wBack,  hBack, zBack);
        Vec3 f0 = pt(-wFront, -hFront, zFront), f1 = pt( wFront, -hFront, zFront);
        Vec3 f2 = pt( wFront,  hFront, zFront), f3 = pt(-wFront,  hFront, zFront);
        float len = std::fabs(zFront - zBack);
        float sv = len * uvDensity;
        float su = (wBack + wFront) * uvDensity;
        float sh = (hBack + hFront) * uvDensity;
        addQuad(b3, b2, f2, f3, {0, 0}, {su, 0}, {su, sv}, {0, sv}, col); // Top
        addQuad(b0, f0, f1, b1, {0, 0}, {0, sv}, {su, sv}, {su, 0}, col); // Bottom
        addQuad(b1, f1, f2, b2, {0, 0}, {sv, 0}, {sv, sh}, {0, sh}, col); // Right
        addQuad(b0, b3, f3, f0, {0, 0}, {0, sh}, {sv, sh}, {sv, 0}, col); // Left
        addQuad(f0, f3, f2, f1, {0, 0}, {0, sh}, {su, sh}, {su, 0}, col); // Front
        addQuad(b0, b1, b2, b3, {0, 0}, {su, 0}, {su, sh}, {0, sh}, col); // Back
    }

    // Cylinder / Nozzle / Pipe / Docking Collar along arbitrary axis
    void addCylinder(const Vec3& pA, const Vec3& pB, float rA, float rB, int segs,
                     bool capped = true, const Vec4& col = {1, 1, 1, 0}, float uvScale = 1.0f) {
        Vec3 axis = pB - pA;
        float len = axis.length();
        if (len < 1e-5f) return;
        Vec3 dir = axis / len;
        Vec3 up = (std::fabs(dir.y) < 0.9f) ? Vec3(0, 1, 0) : Vec3(1, 0, 0);
        Vec3 t1 = up.cross(dir).normalized();
        Vec3 t2 = dir.cross(t1).normalized();

        uint32_t base = static_cast<uint32_t>(verts.size());
        float dr = rA - rB;
        for (int i = 0; i <= segs; ++i) {
            float u = static_cast<float>(i) / segs;
            float ang = u * TAUf;
            float c = std::cos(ang), s = std::sin(ang);
            Vec3 radial = t1 * c + t2 * s;
            Vec3 n = (radial * len + dir * dr).normalized();
            Vec3 tang = (-t1 * s + t2 * c).normalized();

            verts.push_back({pA + radial * rA, n, {u * 2.0f * uvScale, 0.0f}, {tang.x, tang.y, tang.z, 1.0f}, col});
            verts.push_back({pB + radial * rB, n, {u * 2.0f * uvScale, len * 0.25f * uvScale}, {tang.x, tang.y, tang.z, 1.0f}, col});
        }
        for (int i = 0; i < segs; ++i) {
            uint32_t i0 = base + i * 2;
            indices.push_back(i0 + 0); indices.push_back(i0 + 2); indices.push_back(i0 + 1);
            indices.push_back(i0 + 1); indices.push_back(i0 + 2); indices.push_back(i0 + 3);
        }
        if (capped) {
            auto addCap = [&](const Vec3& cPos, float r, const Vec3& nDir, bool flip) {
                if (r < 1e-4f) return;
                uint32_t cIdx = static_cast<uint32_t>(verts.size());
                Vec4 tg = computeTangentForNormal(nDir);
                verts.push_back({cPos, nDir, {0.5f, 0.5f}, tg, col});
                for (int i = 0; i <= segs; ++i) {
                    float ang = (static_cast<float>(i) / segs) * TAUf;
                    Vec3 radial = t1 * std::cos(ang) + t2 * std::sin(ang);
                    verts.push_back({cPos + radial * r, nDir, {0.5f + 0.5f * std::cos(ang), 0.5f + 0.5f * std::sin(ang)}, tg, col});
                }
                for (int i = 0; i < segs; ++i) {
                    if (flip) {
                        indices.push_back(cIdx); indices.push_back(cIdx + 1 + i); indices.push_back(cIdx + 2 + i);
                    } else {
                        indices.push_back(cIdx); indices.push_back(cIdx + 2 + i); indices.push_back(cIdx + 1 + i);
                    }
                }
            };
            addCap(pA, rA, -dir, true);
            addCap(pB, rB,  dir, false);
        }
    }

    // UV Sphere (used for Gold Kapton Cryogenic Propellant Spheres, planets, arc-furnaces)
    void addSphere(const Vec3& center, float radius, int stacks, int slices,
                   const Vec4& col = {1, 1, 1, 0}, float uvTile = 2.0f) {
        uint32_t base = static_cast<uint32_t>(verts.size());
        for (int iy = 0; iy <= stacks; ++iy) {
            float v = static_cast<float>(iy) / stacks;
            float phi = v * PIf;
            float sp = std::sin(phi), cp = std::cos(phi);
            for (int ix = 0; ix <= slices; ++ix) {
                float u = static_cast<float>(ix) / slices;
                float theta = u * TAUf;
                float ct = std::cos(theta), st = std::sin(theta);
                Vec3 n{sp * ct, cp, sp * st};
                Vec3 tang{-st, 0.0f, ct};
                verts.push_back({center + n * radius, n, {u * uvTile, v * uvTile}, {tang.x, tang.y, tang.z, 1.0f}, col});
            }
        }
        int stride = slices + 1;
        for (int iy = 0; iy < stacks; ++iy) {
            for (int ix = 0; ix < slices; ++ix) {
                uint32_t a = base + iy * stride + ix;
                uint32_t b = a + stride;
                indices.push_back(a); indices.push_back(a + 1); indices.push_back(b);
                indices.push_back(b); indices.push_back(a + 1); indices.push_back(b + 1);
            }
        }
    }

    // Segmented Torus (for Centrifuge Habitat Rings, UDC-4 Collars, and 14km Cinder-Gate Ring!)
    void addTorus(const Vec3& center, const Vec3& axisIn, float majorR, float minorR,
                  int majorSegs, int minorSegs, const Vec4& col = {1, 1, 1, 0}, float uvMajor = 8.0f, float uvMinor = 2.0f) {
        Vec3 axis = axisIn.normalized();
        Vec3 up = (std::fabs(axis.y) < 0.9f) ? Vec3(0, 1, 0) : Vec3(1, 0, 0);
        Vec3 t1 = up.cross(axis).normalized();
        Vec3 t2 = axis.cross(t1).normalized();

        uint32_t base = static_cast<uint32_t>(verts.size());
        for (int i = 0; i <= majorSegs; ++i) {
            float u = static_cast<float>(i) / majorSegs;
            float a = u * TAUf;
            Vec3 radial = t1 * std::cos(a) + t2 * std::sin(a);
            Vec3 ringPt = center + radial * majorR;
            Vec3 tang = (-t1 * std::sin(a) + t2 * std::cos(a)).normalized();
            for (int j = 0; j <= minorSegs; ++j) {
                float v = static_cast<float>(j) / minorSegs;
                float b = v * TAUf;
                Vec3 n = (radial * std::cos(b) + axis * std::sin(b)).normalized();
                verts.push_back({ringPt + n * minorR, n, {u * uvMajor, v * uvMinor}, {tang.x, tang.y, tang.z, 1.0f}, col});
            }
        }
        int stride = minorSegs + 1;
        for (int i = 0; i < majorSegs; ++i) {
            for (int j = 0; j < minorSegs; ++j) {
                uint32_t a = base + i * stride + j;
                uint32_t b = a + stride;
                indices.push_back(a); indices.push_back(b); indices.push_back(a + 1);
                indices.push_back(a + 1); indices.push_back(b); indices.push_back(b + 1);
            }
        }
    }

    // Open Spaceframe Truss Cage (authentic NASA-punk structural girders & diagonal cross-braces!)
    void addTrussSegment(const Vec3& pA, const Vec3& pB, float width, float height, float beamR,
                         int bays, const Vec4& col = {1, 1, 1, 0}) {
        Vec3 dir = (pB - pA).normalized();
        Vec3 up = (std::fabs(dir.y) < 0.9f) ? Vec3(0, 1, 0) : Vec3(1, 0, 0);
        Vec3 rx = up.cross(dir).normalized() * (width * 0.5f);
        Vec3 ry = dir.cross(rx.normalized()).normalized() * (height * 0.5f);

        Vec3 corners[4] = {-rx - ry, rx - ry, rx + ry, -rx + ry};
        // 4 longitudinal main chords
        for (int c = 0; c < 4; ++c) {
            addCylinder(pA + corners[c], pB + corners[c], beamR, beamR, 6, false, col);
        }
        // Transverse frames + diagonal cross-braces
        for (int b = 0; b <= bays; ++b) {
            float t = static_cast<float>(b) / bays;
            Vec3 o = lerp(pA, pB, t);
            for (int c = 0; c < 4; ++c) {
                addCylinder(o + corners[c], o + corners[(c + 1) % 4], beamR * 0.72f, beamR * 0.72f, 5, false, col);
            }
            if (b < bays) {
                Vec3 oNext = lerp(pA, pB, static_cast<float>(b + 1) / bays);
                for (int c = 0; c < 4; ++c) {
                    int n = (c + 1) % 4;
                    addCylinder(o + corners[c], oNext + corners[n], beamR * 0.55f, beamR * 0.55f, 5, false, col);
                }
            }
        }
    }

    MeshPart upload(MaterialId mat, Vec3 tint = {1, 1, 1}, float rough = 1.0f, float metal = 1.0f,
                    float normStr = 1.0f, Vec3 emissive = {0, 0, 0}, float emBoost = 1.0f,
                    float uvScale = 1.0f, bool isInterior = false, bool isRadiator = false,
                    int mfdSlot = -1, int animGroup = 0) const {
        MeshPart part;
        part.material = mat;
        part.tint = tint;
        part.roughnessScale = rough;
        part.metallicScale = metal;
        part.normalStrength = normStr;
        part.emissiveColor = emissive;
        part.emissiveBoost = emBoost;
        part.uvScale = uvScale;
        part.isInterior = isInterior;
        part.isRadiator = isRadiator;
        part.mfdSlot = mfdSlot;
        part.animGroup = animGroup;
        part.indexCount = static_cast<GLsizei>(indices.size());

        gl::fn.GenVertexArrays(1, &part.vao);
        gl::fn.GenBuffers(1, &part.vbo);
        gl::fn.GenBuffers(1, &part.ebo);

        gl::fn.BindVertexArray(part.vao);
        gl::fn.BindBuffer(GL_ARRAY_BUFFER, part.vbo);
        gl::fn.BufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(Vertex), verts.data(), GL_STATIC_DRAW);

        gl::fn.BindBuffer(GL_ELEMENT_ARRAY_BUFFER, part.ebo);
        gl::fn.BufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(uint32_t), indices.data(), GL_STATIC_DRAW);

        gl::fn.EnableVertexAttribArray(0);
        gl::fn.VertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, pos));
        gl::fn.EnableVertexAttribArray(1);
        gl::fn.VertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, normal));
        gl::fn.EnableVertexAttribArray(2);
        gl::fn.VertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, uv));
        gl::fn.EnableVertexAttribArray(3);
        gl::fn.VertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, tangent));
        gl::fn.EnableVertexAttribArray(4);
        gl::fn.VertexAttribPointer(4, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, color));

        gl::fn.BindVertexArray(0);
        return part;
    }
};

// Complete NASA-Punk 3D Asset Repository
class MeshLibrary {
public:
    MeshBundle shipCalypso;       // MMC-100 Starter / Hero Shuttle
    MeshBundle shipBroadsword;    // ALO-62 Patrol & Assault Corvette
    MeshBundle shipBoreas;        // KHW-54 Medium Bulk Freighter
    MeshBundle shipPebble;        // KHW-18 Prospector
    MeshBundle shipTrencher;      // VHI-140 Bulk Ore-Hauler / Class L Frigate
    MeshBundle shipJackal;        // DRF-11 / S-Class Fighter
    MeshBundle shipMantis;        // K-03 Kestrel Swarm Interceptor
    MeshBundle shipHeliosYacht;   // SOL-48 Helios Dart / Corona Stealth EW Craft
    MeshBundle shipCapitalXL;     // ALO-380 Vanguard / XL Siege Destroyer & Super-Freighter
    MeshBundle shipFlagshipXXL;   // ALO-960 Sovereign / VHI-880 Titan Mobile Drydock Carrier
    MeshBundle shipKestrelCapital;// K-06 Synapse / K-07 Bastion / K-08 Anvil / K-09 Monolith

    MeshBundle stationPortVesper;
    MeshBundle stationCinderGate;
    MeshBundle stationFoundry09;
    MeshBundle stationKestrelHive;   // KH-1 / KH-2 Brutalist Kestrel Array Hive Fabricator!
    MeshBundle stationPlayerModular; // Player Sovereign Modular Station HQ (Dock + Habitat + CIC + MOD-18)!
    MeshBundle derelictIndomitable;

    MeshBundle walkableCockpitAndInterior;
    MeshBundle vesperaTerrain;
    MeshBundle shackleton4Outpost;
    MeshBundle arv6RoverBody;
    MeshBundle arv6RoverWheel;
    MeshBundle massDriverPod;
    MeshBundle portVesperConcourse;
    MeshBundle magLevTram;
    MeshBundle drydockGantry;
    MeshBundle npcCrewFigure;
    std::array<MeshBundle, 4> asteroids;

    MeshPart planetSphere;
    MeshPart ringDisk;
    MeshPart plumeCone;
    MeshPart unitCube;

    void initAll() {
        buildHeroCorvetteOrCalypso(shipCalypso, false);
        buildHeroCorvetteOrCalypso(shipBroadsword, true);
        buildFreighter(shipBoreas, 1.0f, {0.74f, 0.72f, 0.68f});
        buildFreighter(shipTrencher, 1.85f, {0.82f, 0.70f, 0.35f});
        buildPebble(shipPebble);
        buildFighter(shipJackal, false);
        buildFighter(shipMantis, true);
        buildHeliosStealthYacht(shipHeliosYacht);
        buildCapitalXL(shipCapitalXL);
        buildFlagshipXXL(shipFlagshipXXL);
        buildKestrelCapital(shipKestrelCapital);

        buildPortVesper(stationPortVesper);
        buildCinderGate(stationCinderGate);
        buildFoundry09(stationFoundry09);
        buildKestrelHive(stationKestrelHive);
        buildPlayerModularStation(stationPlayerModular);
        buildDerelict(derelictIndomitable);
        buildWalkableShipInterior(walkableCockpitAndInterior);

        buildVesperaSurfaceTerrain(vesperaTerrain);
        buildShackleton4Outpost(shackleton4Outpost);
        buildArv6Rover(arv6RoverBody, arv6RoverWheel);
        buildMassDriverPod(massDriverPod);
        buildPortVesperConcourse(portVesperConcourse);
        buildMagLevTram(magLevTram);
        buildDrydockGantry(drydockGantry);
        buildNpcCrewFigure(npcCrewFigure);

        for (int i = 0; i < 4; ++i) buildAsteroid(asteroids[i], i);

        {
            RawMeshBuilder b;
            b.addSphere({0, 0, 0}, 1.0f, 56, 84, {1, 1, 1, 0}, 1.0f);
            planetSphere = b.upload(MaterialId::AsteroidRock);
        }
        {
            RawMeshBuilder b;
            float r = 2.6f;
            b.addQuad({-r, 0, -r}, {r, 0, -r}, {r, 0, r}, {-r, 0, r}, {0, 0}, {1, 0}, {1, 1}, {0, 1});
            ringDisk = b.upload(MaterialId::AsteroidRock);
        }
        {
            RawMeshBuilder b;
            b.addCylinder({0, 0, 0}, {0, 0, 1.0f}, 0.24f, 0.92f, 18, false, {1, 1, 1, 1}, 4.0f);
            plumeCone = b.upload(MaterialId::RadiatorFin);
        }
        {
            RawMeshBuilder b;
            b.addBox({0, 0, 0}, {0.5f, 0.5f, 0.5f});
            unitCube = b.upload(MaterialId::DarkComposite);
        }
    }

    const MeshBundle& getShipMesh(ShipArchetype a) const {
        const auto& sp = getShipSpec(a);
        if (a == ShipArchetype::Calypso) return shipCalypso;
        if (a == ShipArchetype::Pebble || a == ShipArchetype::Mule4 || a == ShipArchetype::Remora) return shipPebble;
        if (a == ShipArchetype::HeliosDart || a == ShipArchetype::Corona || a == ShipArchetype::WaspII) return shipHeliosYacht;
        if (a == ShipArchetype::Mantis) return shipMantis;
        if (sp.primaryFaction == Faction::Kestrel) return shipKestrelCapital;
        switch (sp.visualClass) {
            case HullVisualClass::SnubTug:     return shipPebble;
            case HullVisualClass::Shuttle:     return shipCalypso;
            case HullVisualClass::Fighter:     return shipJackal;
            case HullVisualClass::FreighterM:  return shipBoreas;
            case HullVisualClass::CorvetteM:   return shipBroadsword;
            case HullVisualClass::FrigateL:    return shipTrencher;
            case HullVisualClass::CapitalXL:   return shipCapitalXL;
            case HullVisualClass::FlagshipXXL: return shipFlagshipXXL;
            case HullVisualClass::KestrelUnit: return shipKestrelCapital;
        }
        return shipCalypso;
    }

    float getShipVisualScale(ShipArchetype a) const {
        const auto& sp = getShipSpec(a);
        if (a == ShipArchetype::Mule4 || a == ShipArchetype::Remora || a == ShipArchetype::Stiletto) return 0.62f;
        if (a == ShipArchetype::Monolith) return 2.4f;
        if (a == ShipArchetype::Anvil) return 1.55f;
        if (a == ShipArchetype::Bastion) return 1.15f;
        if (a == ShipArchetype::Synapse || a == ShipArchetype::Leech) return 0.85f;
        if (sp.visualClass == HullVisualClass::FlagshipXXL) return 1.35f;
        if (sp.visualClass == HullVisualClass::CapitalXL) return 1.15f;
        return 1.0f;
    }

private:
    // Matches 01_Concept_Hero_Corvette_and_Freighter.jpg!
    // Forward beveled matte-white ceramic command hull + mid-ship skeletal titanium truss cradling
    // 6 golden Kapton MLI cryogenic spheres + lateral UDC-4 hazard docking collars + quad MPD engines + turret!
    void buildHeroCorvetteOrCalypso(MeshBundle& dst, bool isCorvette) {
        float sc = isCorvette ? 1.55f : 1.0f;
        Vec3 hullTint = isCorvette ? Vec3{0.82f, 0.85f, 0.89f} : Vec3{0.96f, 0.95f, 0.93f};

        RawMeshBuilder ceramic, kapton, truss, hazard, dark, radiator, lights;

        // Forward ceramic hull nose & beveled upper deck (ship faces -Z!)
        ceramic.addTaperedHull({0, 0.0f, 0}, -1.5f * sc, -11.5f * sc, 3.6f * sc, 2.4f * sc, 1.85f * sc, 1.25f * sc, {1, 1, 1, 0}, 0.22f);
        // Upper raised armored flight deck fairing
        ceramic.addTaperedHull({0, 1.55f * sc, 0}, -1.8f * sc, -8.8f * sc, 2.6f * sc, 1.15f * sc, 1.35f * sc, 0.65f * sc, {1, 1, 1, 0}, 0.25f);
        // Side cheek sponsons & docking collar housings
        ceramic.addBox({ 3.7f * sc, -0.2f * sc, -2.5f * sc}, {1.2f * sc, 1.65f * sc, 2.3f * sc}, Quat::identity(), {1, 1, 1, 0}, 0.22f);
        ceramic.addBox({-3.7f * sc, -0.2f * sc, -2.5f * sc}, {1.2f * sc, 1.65f * sc, 2.3f * sc}, Quat::identity(), {1, 1, 1, 0}, 0.22f);
        // Aft reactor & propulsion cowlings (4-corner nacelles!)
        ceramic.addBox({ 0.0f, 0.0f, 8.6f * sc}, {3.1f * sc, 2.3f * sc, 3.4f * sc}, Quat::identity(), {1, 1, 1, 0}, 0.22f);
        ceramic.addBox({ 3.8f * sc,  1.65f * sc, 9.2f * sc}, {1.45f * sc, 1.25f * sc, 3.1f * sc}, Quat::identity(), {1, 1, 1, 0}, 0.25f);
        ceramic.addBox({-3.8f * sc,  1.65f * sc, 9.2f * sc}, {1.45f * sc, 1.25f * sc, 3.1f * sc}, Quat::identity(), {1, 1, 1, 0}, 0.25f);
        ceramic.addBox({ 3.8f * sc, -1.65f * sc, 9.2f * sc}, {1.45f * sc, 1.25f * sc, 3.1f * sc}, Quat::identity(), {1, 1, 1, 0}, 0.25f);
        ceramic.addBox({-3.8f * sc, -1.65f * sc, 9.2f * sc}, {1.45f * sc, 1.25f * sc, 3.1f * sc}, Quat::identity(), {1, 1, 1, 0}, 0.25f);

        // Dark composite armored nose bumper, cockpit window frame, engine nozzles & ventral turret
        dark.addTaperedHull({0, -0.05f * sc, 0}, -11.3f * sc, -13.1f * sc, 1.85f * sc, 1.22f * sc, 1.25f * sc, 0.85f * sc, {1, 1, 1, 0}, 0.35f);
        // Cockpit recessed armored windshield strip
        dark.addBox({0, 1.85f * sc, -8.85f * sc}, {1.25f * sc, 0.42f * sc, 0.55f * sc}, Quat::fromEuler(0.32f, 0, 0));
        // Warm illuminated flight deck interior seen through the cockpit glass!
        lights.addBox({0, 1.82f * sc, -8.92f * sc}, {1.05f * sc, 0.24f * sc, 0.15f * sc}, Quat::fromEuler(0.32f, 0, 0), {1.0f, 0.72f, 0.32f, 1.0f});

        // Mid-ship exposed skeletal Titanium spaceframe cage (between z=-1.5 and z=+5.4)
        truss.addTrussSegment({0, 0, -1.5f * sc}, {0, 0, 5.4f * sc}, 6.8f * sc, 4.4f * sc, 0.22f * sc, 4);
        // Dorsal antenna mast & sensor boom
        truss.addCylinder({0.9f * sc, 2.4f * sc, 6.5f * sc}, {0.9f * sc, 5.6f * sc, 6.5f * sc}, 0.08f * sc, 0.04f * sc, 6);
        truss.addCylinder({-1.1f * sc, 2.4f * sc, 6.8f * sc}, {-1.1f * sc, 4.8f * sc, 6.8f * sc}, 0.07f * sc, 0.03f * sc, 6);
        // Umbilical pipes connecting lateral UDC-4 collar to forward hull
        truss.addCylinder({ 4.3f * sc, -0.5f * sc, -4.5f * sc}, { 3.3f * sc, -0.5f * sc, -6.5f * sc}, 0.22f * sc, 0.22f * sc, 8);
        truss.addCylinder({-4.3f * sc, -0.5f * sc, -4.5f * sc}, {-3.3f * sc, -0.5f * sc, -6.5f * sc}, 0.22f * sc, 0.22f * sc, 8);

        // 6 Crinkled Gold Kapton MLI Cryogenic Propellant Spheres inside the mid-ship cage! (Signature Concept 01!)
        float sphereR = 1.48f * sc;
        for (int row = 0; row < 2; ++row) {
            for (int col = 0; col < 2; ++col) {
                for (int layer = 0; layer < 2; ++layer) {
                    float sx = (col == 0 ? -1.55f : 1.55f) * sc;
                    float sy = (layer == 0 ? -1.02f : 1.02f) * sc;
                    float sz = (row == 0 ? 0.45f : 3.55f) * sc;
                    kapton.addSphere({sx, sy, sz}, sphereR, 18, 26, {1, 1, 1, 0}, 2.4f);
                }
            }
        }

        // Lateral UDC-4 Universal Docking Collars with diagonal Yellow/Black Hazard Stripes!
        for (int side : {-1, 1}) {
            float sx = side * 4.85f * sc;
            Vec3 cCenter{sx, -0.15f * sc, -2.5f * sc};
            hazard.addTorus(cCenter, {static_cast<float>(side), 0, 0}, 1.85f * sc, 0.34f * sc, 24, 10, {1, 1, 1, 0}, 4.0f, 1.0f);
            dark.addCylinder(cCenter - Vec3{side * 0.25f * sc, 0, 0}, cCenter + Vec3{side * 0.28f * sc, 0, 0}, 1.55f * sc, 1.45f * sc, 20);
            truss.addTorus(cCenter + Vec3{side * 0.15f * sc, 0, 0}, {static_cast<float>(side), 0, 0}, 1.05f * sc, 0.16f * sc, 16, 8);
        }

        // Dorsal Twin Autocannon Turret (+ Spinal Railgun Barrel on Broadsword Corvette!)
        dark.addCylinder({0, 2.7f * sc, -4.4f * sc}, {0, 3.4f * sc, -4.4f * sc}, 1.05f * sc, 0.85f * sc, 12);
        dark.addBox({0, 3.55f * sc, -4.4f * sc}, {0.95f * sc, 0.48f * sc, 1.15f * sc});
        truss.addCylinder({ 0.35f * sc, 3.62f * sc, -5.2f * sc}, { 0.35f * sc, 3.62f * sc, -8.4f * sc}, 0.11f * sc, 0.08f * sc, 8);
        truss.addCylinder({-0.35f * sc, 3.62f * sc, -5.2f * sc}, {-0.35f * sc, 3.62f * sc, -8.4f * sc}, 0.11f * sc, 0.08f * sc, 8);
        // Ventral chin turret / mining emitter
        dark.addBox({0, -2.2f * sc, -8.2f * sc}, {0.65f * sc, 0.45f * sc, 1.1f * sc});
        truss.addCylinder({ 0.24f * sc, -2.3f * sc, -9.0f * sc}, { 0.24f * sc, -2.3f * sc, -12.4f * sc}, 0.10f * sc, 0.07f * sc, 8);
        truss.addCylinder({-0.24f * sc, -2.3f * sc, -9.0f * sc}, {-0.24f * sc, -2.3f * sc, -12.4f * sc}, 0.10f * sc, 0.07f * sc, 8);
        if (isCorvette) {
            // 120mm Spinal Coil-Railgun extending past the bow!
            truss.addBox({0, -0.55f * sc, -14.8f * sc}, {0.42f * sc, 0.42f * sc, 3.2f * sc});
            dark.addCylinder({0, -0.55f * sc, -13.0f * sc}, {0, -0.55f * sc, -18.5f * sc}, 0.24f * sc, 0.20f * sc, 10);
        }

        // Main MPD Engine Bells (4 outboard heavy vacuum expansion bells + 2 central vernier bells)
        Vec3 bellOffsets[4] = {
            { 3.8f * sc,  1.65f * sc, 12.2f * sc},
            {-3.8f * sc,  1.65f * sc, 12.2f * sc},
            { 3.8f * sc, -1.65f * sc, 12.2f * sc},
            {-3.8f * sc, -1.65f * sc, 12.2f * sc}
        };
        for (const auto& bo : bellOffsets) {
            dark.addCylinder(bo, bo + Vec3{0, 0, 2.2f * sc}, 0.72f * sc, 1.18f * sc, 16, false);
            truss.addTorus(bo + Vec3{0, 0, 1.8f * sc}, {0, 0, 1}, 1.08f * sc, 0.10f * sc, 16, 6);
            // Inner glowing nozzle throat
            lights.addCylinder(bo + Vec3{0, 0, 0.1f * sc}, bo + Vec3{0, 0, 0.8f * sc}, 0.62f * sc, 0.48f * sc, 12, true, {0.48f, 0.78f, 1.0f, 1.0f});
        }
        // RCS maneuvering thruster quads on extreme bow & aft corners
        for (int sx : {-1, 1}) {
            for (int sy : {-1, 1}) {
                dark.addBox({sx * 4.95f * sc, sy * 2.15f * sc, 8.8f * sc}, {0.35f * sc, 0.35f * sc, 0.65f * sc});
                dark.addBox({sx * 2.05f * sc, sy * 0.95f * sc, -10.8f * sc}, {0.26f * sc, 0.26f * sc, 0.45f * sc});
            }
        }

        // Accordion Thermal Radiator Panels (glow cherry-red dynamically with P-Grid coolant heat!)
        radiator.addBox({ 3.8f * sc, 3.15f * sc, 5.2f * sc}, {0.10f * sc, 1.45f * sc, 3.4f * sc}, Quat::fromEuler(0, 0, -0.35f));
        radiator.addBox({-3.8f * sc, 3.15f * sc, 5.2f * sc}, {0.10f * sc, 1.45f * sc, 3.4f * sc}, Quat::fromEuler(0, 0,  0.35f));

        // Port/Starboard Navigation Beacons (Red Port, Green Starboard)
        lights.addSphere({-5.3f * sc, 1.8f * sc, 8.6f * sc}, 0.22f * sc, 8, 8, {1.0f, 0.15f, 0.10f, 1.0f});
        lights.addSphere({ 5.3f * sc, 1.8f * sc, 8.6f * sc}, 0.22f * sc, 8, 8, {0.15f, 1.0f, 0.32f, 1.0f});

        dst.parts.push_back(ceramic.upload(MaterialId::CeramicHull, hullTint, 1.0f, 1.0f, 1.15f));
        dst.parts.push_back(kapton.upload(MaterialId::KaptonGold, {1.0f, 0.95f, 0.85f}, 0.92f, 1.0f, 1.35f));
        dst.parts.push_back(truss.upload(MaterialId::TitaniumTruss, {0.88f, 0.90f, 0.93f}, 1.0f, 1.0f, 1.0f));
        dst.parts.push_back(hazard.upload(MaterialId::HazardCollar, {1.0f, 1.0f, 1.0f}, 1.0f, 1.0f, 1.0f));
        dst.parts.push_back(dark.upload(MaterialId::DarkComposite, {0.95f, 0.96f, 0.98f}, 1.0f, 1.0f, 1.0f));
        dst.parts.push_back(radiator.upload(MaterialId::RadiatorFin, {1.0f, 1.0f, 1.0f}, 1.0f, 1.0f, 1.1f, {0, 0, 0}, 0.35f, 1.0f, false, true));
        dst.parts.push_back(lights.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.2f, {1.0f, 0.85f, 0.55f}, 4.5f));
    }

    // Matches the background Industrial Freighter in 01_Concept_Hero_Corvette_and_Freighter.jpg!
    void buildFreighter(MeshBundle& dst, float sc, Vec3 paintTint) {
        RawMeshBuilder ceramic, kapton, truss, cargo, dark, radiator, windows;

        // Long exposed skeletal cargo spine truss (from z=-24 to z=+14)
        truss.addTrussSegment({0, 0, -22.0f * sc}, {0, 0, 12.0f * sc}, 9.5f * sc, 6.2f * sc, 0.35f * sc, 9);

        // 4 massive forward spherical gold Kapton propellant tanks!
        for (int ix : {-1, 1}) {
            for (int iz = 0; iz < 2; ++iz) {
                kapton.addSphere({ix * 2.4f * sc, 0.0f, (-19.2f + iz * 5.2f) * sc}, 2.45f * sc, 16, 22, {1, 1, 1, 0}, 2.4f);
            }
        }

        // Stacked ISO Intermodal Cargo Containers clamped inside the spine (color varied!)
        Vec3 containerPalette[4] = {
            {0.76f, 0.42f, 0.18f}, // Industrial Ochre
            {0.24f, 0.44f, 0.64f}, // Cobalt Cargo Blue
            {0.58f, 0.60f, 0.62f}, // Galvanized Slate
            {0.78f, 0.62f, 0.16f}  // VHI Safety Yellow
        };
        int cIdx = 0;
        for (int iz = 0; iz < 5; ++iz) {
            for (int ix = -1; ix <= 1; ++ix) {
                for (int iy = -1; iy <= 1; iy += 2) {
                    Vec3 cc = containerPalette[(cIdx++) % 4];
                    cargo.addBox({ix * 2.65f * sc, iy * 1.45f * sc, (-10.5f + iz * 4.6f) * sc},
                                 {1.15f * sc, 1.2f * sc, 2.05f * sc}, Quat::identity(), {cc.x, cc.y, cc.z, 0.0f}, 0.25f);
                }
            }
        }

        // Articulated dorsal loading crane arm!
        truss.addBox({0, 4.1f * sc, -7.0f * sc}, {1.8f * sc, 0.9f * sc, 1.8f * sc});
        truss.addCylinder({0, 4.8f * sc, -7.0f * sc}, {0, 9.2f * sc, -12.0f * sc}, 0.42f * sc, 0.35f * sc, 8);
        truss.addCylinder({0, 9.2f * sc, -12.0f * sc}, {0, 5.2f * sc, -15.5f * sc}, 0.34f * sc, 0.28f * sc, 8);

        // Aft Command Bridge Tower & Engineering Hull
        ceramic.addBox({0, 0.5f * sc, 16.5f * sc}, {5.4f * sc, 4.2f * sc, 5.2f * sc}, Quat::identity(), {1, 1, 1, 0}, 0.16f);
        windows.addBox({0, 6.4f * sc, 15.2f * sc}, {4.4f * sc, 2.4f * sc, 3.6f * sc}, Quat::identity(), {1, 1, 1, 0}, 0.15f);
        // Side cylindrical gold-foil fuel drums
        kapton.addCylinder({ 6.6f * sc, -1.5f * sc, 13.0f * sc}, { 6.6f * sc, -1.5f * sc, 19.5f * sc}, 1.55f * sc, 1.55f * sc, 14);
        kapton.addCylinder({-6.6f * sc, -1.5f * sc, 13.0f * sc}, {-6.6f * sc, -1.5f * sc, 19.5f * sc}, 1.55f * sc, 1.55f * sc, 14);

        // 4 massive industrial thruster bells
        for (int sx : {-1, 1}) {
            for (int sy : {-1, 1}) {
                dark.addCylinder({sx * 3.1f * sc, sy * 2.0f * sc, 21.5f * sc},
                                 {sx * 3.1f * sc, sy * 2.0f * sc, 25.0f * sc}, 1.15f * sc, 1.85f * sc, 14, false);
            }
        }
        // Ventral radiator wings
        radiator.addBox({ 7.8f * sc, 0.5f * sc, 16.0f * sc}, {4.2f * sc, 0.14f * sc, 3.4f * sc});
        radiator.addBox({-7.8f * sc, 0.5f * sc, 16.0f * sc}, {4.2f * sc, 0.14f * sc, 3.4f * sc});

        dst.parts.push_back(ceramic.upload(MaterialId::CeramicHull, paintTint));
        dst.parts.push_back(kapton.upload(MaterialId::KaptonGold, {1.0f, 0.94f, 0.84f}, 0.9f, 1.0f, 1.35f));
        dst.parts.push_back(truss.upload(MaterialId::TitaniumTruss, {0.82f, 0.85f, 0.88f}));
        dst.parts.push_back(cargo.upload(MaterialId::CargoContainer, {1, 1, 1}));
        dst.parts.push_back(dark.upload(MaterialId::DarkComposite));
        dst.parts.push_back(windows.upload(MaterialId::StationWindows, {0.95f, 0.95f, 0.95f}, 1.0f, 1.0f, 1.0f, {0, 0, 0}, 2.4f));
        dst.parts.push_back(radiator.upload(MaterialId::RadiatorFin, {1, 1, 1}, 1.0f, 1.0f, 1.0f, {0, 0, 0}, 0.45f, 1.0f, false, true));
    }

    void buildPebble(MeshBundle& dst) {
        RawMeshBuilder ceramic, kapton, truss, hazard, dark;
        ceramic.addBox({0, 0, 0}, {3.2f, 2.2f, 5.5f});
        hazard.addBox({0, -1.6f, -6.5f}, {2.6f, 1.1f, 2.4f});
        truss.addCylinder({0, -1.8f, -8.5f}, {0, -1.8f, -13.5f}, 0.55f, 0.25f, 10); // Percussion mining drill!
        // 4 detachable 6-SCU ore saddlebags wrapped in Kapton
        for (int sx : {-1, 1}) {
            for (int sz : {-1, 1}) {
                kapton.addCylinder({sx * 4.4f, 0.0f, sz * 2.5f - 1.5f}, {sx * 4.4f, 0.0f, sz * 2.5f + 1.5f}, 1.3f, 1.3f, 12);
            }
        }
        dark.addCylinder({ 2.2f, 0.0f, 5.5f}, { 2.2f, 0.0f, 8.2f}, 0.7f, 1.15f, 12, false);
        dark.addCylinder({-2.2f, 0.0f, 5.5f}, {-2.2f, 0.0f, 8.2f}, 0.7f, 1.15f, 12, false);
        dst.parts.push_back(ceramic.upload(MaterialId::CeramicHull, {0.88f, 0.72f, 0.22f}));
        dst.parts.push_back(kapton.upload(MaterialId::KaptonGold));
        dst.parts.push_back(truss.upload(MaterialId::TitaniumTruss));
        dst.parts.push_back(hazard.upload(MaterialId::HazardCollar));
        dst.parts.push_back(dark.upload(MaterialId::DarkComposite));
    }

    void buildFighter(MeshBundle& dst, bool isKestrel) {
        RawMeshBuilder hull, truss, dark, glow;
        if (isKestrel) {
            // K-03 Mantis: Angular dark obsidian Kestrel Array autonomous swarm drone with crimson-amber sensor eye!
            dark.addTaperedHull({0, 0, 0}, 3.5f, -7.5f, 2.2f, 1.2f, 0.45f, 0.35f);
            // Swept insectoid forward mandibles
            dark.addBox({ 3.8f, -0.3f, -2.5f}, {0.45f, 0.85f, 5.2f}, Quat::fromEuler(0, 0.25f, -0.35f));
            dark.addBox({-3.8f, -0.3f, -2.5f}, {0.45f, 0.85f, 5.2f}, Quat::fromEuler(0, -0.25f, 0.35f));
            truss.addTrussSegment({-3.2f, 0, 0}, {3.2f, 0, 0}, 1.1f, 0.9f, 0.14f, 3);
            glow.addSphere({0, 0.2f, -6.2f}, 0.52f, 10, 12, {1.0f, 0.22f, 0.06f, 1.0f});
            glow.addCylinder({0, 0, 3.4f}, {0, 0, 4.6f}, 0.85f, 0.55f, 12, true, {1.0f, 0.34f, 0.08f, 1.0f});
            dst.parts.push_back(dark.upload(MaterialId::DarkComposite, {0.38f, 0.40f, 0.44f}, 0.7f, 1.2f));
            dst.parts.push_back(truss.upload(MaterialId::TitaniumTruss, {0.55f, 0.50f, 0.46f}));
            dst.parts.push_back(glow.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {1.0f, 0.28f, 0.06f}, 5.5f));
        } else {
            // DRF-11 Jackal: Asymmetric kitbashed twin-engine Driftborn scrap fighter!
            hull.addTaperedHull({0, 0, 0}, 4.0f, -6.8f, 2.1f, 1.35f, 0.95f, 0.75f);
            truss.addBox({ 3.2f, 0.0f, 1.0f}, {0.9f, 0.9f, 4.2f});
            truss.addBox({-3.6f, -0.2f, 0.6f}, {1.0f, 0.95f, 4.6f});
            dark.addCylinder({ 3.2f, 0.0f, 5.2f}, { 3.2f, 0.0f, 7.2f}, 0.65f, 0.95f, 10, false);
            dark.addCylinder({-3.6f, -0.2f, 5.2f}, {-3.6f, -0.2f, 7.4f}, 0.70f, 1.05f, 10, false);
            glow.addBox({0, 0.85f, -4.4f}, {0.75f, 0.25f, 0.45f}, Quat::identity(), {1.0f, 0.55f, 0.14f, 1.0f});
            dst.parts.push_back(hull.upload(MaterialId::CeramicHull, {0.72f, 0.54f, 0.42f}));
            dst.parts.push_back(truss.upload(MaterialId::TitaniumTruss, {0.78f, 0.66f, 0.54f}));
            dst.parts.push_back(dark.upload(MaterialId::DarkComposite));
            dst.parts.push_back(glow.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {1.0f, 0.55f, 0.15f}, 3.5f));
        }
    }

    // PORT VESPER ORBITAL HUB (Matches UI_Concept_02 & Concept 03!)
    void buildPortVesper(MeshBundle& dst) {
        RawMeshBuilder ceramic, windows, truss, solar, kapton, cargo, hazard, lights;
        RawMeshBuilder centRingA, centRingB;

        // Monumental 460m central octagonal SSI spine truss along X axis!
        truss.addTrussSegment({-230, 0, 0}, {230, 0, 0}, 18.0f, 18.0f, 1.15f, 14);
        // Perpendicular vertical docking & antenna spine
        truss.addTrussSegment({0, -130, 0}, {0, 145, 0}, 14.0f, 14.0f, 0.95f, 9);

        // Pressurized Core Hub Modules & Docking Ring Alpha along the spine
        ceramic.addCylinder({-65, 0, 0}, {65, 0, 0}, 19.0f, 19.0f, 20, true, {1, 1, 1, 0}, 0.2f);
        windows.addCylinder({-155, 0, 0}, {-95, 0, 0}, 24.0f, 24.0f, 24, true, {1, 1, 1, 0}, 0.18f);
        windows.addCylinder({ 105, 0, 0}, { 165, 0, 0}, 22.0f, 22.0f, 24, true, {1, 1, 1, 0}, 0.18f);

        // Docking Collar Bay with high-visibility hazard rings
        for (int i = -1; i <= 1; i += 2) {
            ceramic.addCylinder({0, 0, i * 18.0f}, {0, 0, i * 48.0f}, 9.5f, 8.0f, 16);
            hazard.addTorus({0, 0, i * 48.0f}, {0, 0, 1}, 8.4f, 1.3f, 20, 8, {1, 1, 1, 0}, 4.0f, 1.0f);
            // Green/Amber docking alignment laser beacons
            lights.addSphere({ 10.2f, 0, i * 48.0f}, 1.4f, 8, 8, {0.22f, 1.0f, 0.45f, 1.0f});
            lights.addSphere({-10.2f, 0, i * 48.0f}, 1.4f, 8, 8, {1.0f, 0.65f, 0.18f, 1.0f});
        }

        // Dual Counter-Rotating Centrifuge Habitat Rings (Animated in renderer via animGroup 1 & 2!)
        auto buildCentrifuge = [&](RawMeshBuilder& ring, float xPos, float radius) {
            ring.addTorus({xPos, 0, 0}, {1, 0, 0}, radius, 9.2f, 44, 14, {1, 1, 1, 0}, 12.0f, 2.0f);
            // 4 pressurized spoke elevator tubes connecting centrifuge rim to central axle
            for (int k = 0; k < 4; ++k) {
                float a = k * (PIf * 0.5f);
                Vec3 dir{0, std::cos(a), std::sin(a)};
                ring.addCylinder({xPos, 0, 0}, Vec3{xPos, 0, 0} + dir * radius, 3.6f, 3.6f, 10, false);
            }
        };
        buildCentrifuge(centRingA, 82.0f, 74.0f);
        buildCentrifuge(centRingB, 118.0f, 74.0f);

        // Open Skeletal Drydock Gantry Cages (Concept 03!)
        truss.addTrussSegment({-145, 58, -32}, {-35, 58, -32}, 44.0f, 36.0f, 1.0f, 5);
        truss.addTrussSegment({-145, -58, 32}, {-45, -58, 32}, 38.0f, 32.0f, 0.95f, 4);
        // Welding arc flash beacons inside drydock!
        lights.addSphere({-92, 54, -26}, 1.8f, 8, 8, {1.0f, 0.72f, 0.30f, 1.0f});

        // Cryogenic Propellant Tank Clusters wrapped in Gold Kapton & Ceramic
        for (int i = 0; i < 6; ++i) {
            float x = -188.0f + (i % 3) * 19.0f;
            float y = (i < 3 ? 26.0f : -26.0f);
            if (i % 2 == 0) kapton.addSphere({x, y, 22.0f}, 9.5f, 16, 22, {1, 1, 1, 0}, 2.4f);
            else ceramic.addSphere({x, y, 22.0f}, 9.5f, 16, 22, {1, 1, 1, 0}, 2.0f);
        }

        // Stacked ISO Cargo Warehouse Depot Platform
        Vec3 pal[3] = {{0.74f, 0.42f, 0.20f}, {0.26f, 0.45f, 0.62f}, {0.60f, 0.62f, 0.64f}};
        for (int ix = 0; ix < 4; ++ix) {
            for (int iz = 0; iz < 3; ++iz) {
                Vec3 cc = pal[(ix + iz) % 3];
                cargo.addBox({165.0f + ix * 12.0f, -26.0f, -14.0f + iz * 14.0f}, {5.2f, 5.5f, 6.0f}, Quat::identity(), {cc.x, cc.y, cc.z, 0.0f}, 0.08f);
            }
        }

        // Massive Photovoltaic Solar Array Wings extending above & below the spine!
        for (float sx : {-195.0f, -45.0f, 195.0f}) {
            solar.addBox({sx,  76.0f, 0}, {16.0f, 52.0f, 0.6f}, Quat::fromEuler(0, 0.22f, 0), {1, 1, 1, 0}, 0.06f);
            solar.addBox({sx, -76.0f, 0}, {16.0f, 52.0f, 0.6f}, Quat::fromEuler(0, 0.22f, 0), {1, 1, 1, 0}, 0.06f);
        }

        // Red aviation anti-collision strobes at tips
        lights.addSphere({-232, 0, 0}, 2.2f, 8, 8, {1.0f, 0.16f, 0.10f, 1.0f});
        lights.addSphere({ 232, 0, 0}, 2.2f, 8, 8, {1.0f, 0.16f, 0.10f, 1.0f});
        lights.addSphere({0, 148, 0}, 2.2f, 8, 8, {1.0f, 0.85f, 0.45f, 1.0f});

        dst.parts.push_back(ceramic.upload(MaterialId::CeramicHull, {0.92f, 0.93f, 0.95f}));
        dst.parts.push_back(windows.upload(MaterialId::StationWindows, {0.94f, 0.95f, 0.97f}, 1.0f, 1.0f, 1.0f, {0, 0, 0}, 3.2f));
        dst.parts.push_back(truss.upload(MaterialId::TitaniumTruss, {0.82f, 0.85f, 0.89f}));
        dst.parts.push_back(solar.upload(MaterialId::SolarPanel, {1.0f, 1.0f, 1.0f}, 0.9f, 1.0f));
        dst.parts.push_back(kapton.upload(MaterialId::KaptonGold, {1.0f, 0.95f, 0.85f}, 0.9f, 1.0f, 1.35f));
        dst.parts.push_back(cargo.upload(MaterialId::CargoContainer));
        dst.parts.push_back(hazard.upload(MaterialId::HazardCollar));
        dst.parts.push_back(lights.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {1.0f, 0.82f, 0.45f}, 6.0f));
        dst.parts.push_back(centRingA.upload(MaterialId::StationWindows, {0.92f, 0.93f, 0.95f}, 1.0f, 1.0f, 1.0f, {0, 0, 0}, 3.0f, 1.0f, false, false, -1, 1));
        dst.parts.push_back(centRingB.upload(MaterialId::StationWindows, {0.92f, 0.93f, 0.95f}, 1.0f, 1.0f, 1.0f, {0, 0, 0}, 3.0f, 1.0f, false, false, -1, 2));
    }

    // CINDER-GATE STABILIZER RING (Matches 03_Concept_Cinder_Gate_Stabilizer_Ring_Shipyard.jpg!)
    void buildCinderGate(MeshBundle& dst) {
        RawMeshBuilder ceramic, kapton, truss, windows, cherenkov, solar, lights;
        float R = 440.0f;

        // Inner Gold Kapton Superconducting Torus Core!
        kapton.addTorus({0, 0, 0}, {0, 0, 1}, R, 34.0f, 64, 16, {1, 1, 1, 0}, 28.0f, 3.0f);
        // Outer concentric structural titanium frame rings
        truss.addTorus({0, 0,  36.0f}, {0, 0, 1}, R + 42.0f, 10.5f, 64, 10, {1, 1, 1, 0}, 24.0f, 1.5f);
        truss.addTorus({0, 0, -36.0f}, {0, 0, 1}, R + 42.0f, 10.5f, 64, 10, {1, 1, 1, 0}, 24.0f, 1.5f);
        truss.addTorus({0, 0, 0.0f},   {0, 0, 1}, R - 46.0f,  8.5f, 64, 10, {1, 1, 1, 0}, 24.0f, 1.5f);

        // 16 Heavy Ceramic Clamping Yokes + External Antenna Spires around the 360-degree torus!
        for (int i = 0; i < 16; ++i) {
            float a = (static_cast<float>(i) / 16.0f) * TAUf;
            Vec3 radial{std::cos(a), std::sin(a), 0.0f};
            Quat q = Quat::fromAxisAngle({0, 0, 1}, a);
            Vec3 yokePos = radial * R;
            ceramic.addBox(yokePos, {56.0f, 22.0f, 52.0f}, q, {1, 1, 1, 0}, 0.04f);
            windows.addBox(radial * (R + 48.0f), {16.0f, 26.0f, 32.0f}, q, {1, 1, 1, 0}, 0.05f);
            // Radial external sensor & stabilizer spires
            truss.addCylinder(radial * (R + 54.0f), radial * (R + 135.0f), 3.2f, 0.9f, 6);
            lights.addSphere(radial * (R + 138.0f), 3.6f, 6, 6, (i % 4 == 0) ? Vec4{0.2f, 1.0f, 0.45f, 1.0f} : Vec4{1.0f, 0.2f, 0.12f, 1.0f});
        }

        // Pulsing Cherenkov Blue Stabilization Aperture Coils lining the inner throat!
        cherenkov.addTorus({0, 0, 0}, {0, 0, 1}, R - 54.0f, 4.8f, 64, 10, {0.22f, 0.68f, 1.0f, 1.0f}, 24.0f, 1.0f);

        // Attached Orbital Shipyard Truss, Drydock Cages & Centrifuge Complex extending right (+X)!
        truss.addTrussSegment({R + 30.0f, -40.0f, 0}, {R + 580.0f, -140.0f, 90.0f}, 36.0f, 36.0f, 2.2f, 12);
        truss.addTrussSegment({R + 120.0f, 12.0f, 20.0f}, {R + 320.0f, 12.0f, 20.0f}, 85.0f, 75.0f, 2.0f, 5);
        windows.addTorus({R + 390.0f, -100.0f, 65.0f}, {1, -0.18f, 0.16f}, 88.0f, 12.0f, 36, 12, {1, 1, 1, 0}, 10.0f, 2.0f);
        solar.addBox({R + 520.0f, -40.0f, 80.0f}, {42.0f, 90.0f, 1.2f}, Quat::identity(), {1, 1, 1, 0}, 0.04f);
        solar.addBox({R + 520.0f, -210.0f, 80.0f}, {42.0f, 90.0f, 1.2f}, Quat::identity(), {1, 1, 1, 0}, 0.04f);

        dst.parts.push_back(ceramic.upload(MaterialId::CeramicHull, {0.90f, 0.92f, 0.95f}));
        dst.parts.push_back(kapton.upload(MaterialId::KaptonGold, {1.0f, 0.94f, 0.80f}, 0.88f, 1.0f, 1.45f));
        dst.parts.push_back(truss.upload(MaterialId::TitaniumTruss, {0.78f, 0.82f, 0.86f}));
        dst.parts.push_back(windows.upload(MaterialId::StationWindows, {0.92f, 0.94f, 0.96f}, 1.0f, 1.0f, 1.0f, {0, 0, 0}, 3.2f));
        dst.parts.push_back(cherenkov.upload(MaterialId::DarkComposite, {0.05f, 0.1f, 0.2f}, 0.2f, 0.1f, 0.1f, {0.22f, 0.72f, 1.0f}, 5.5f));
        dst.parts.push_back(solar.upload(MaterialId::SolarPanel));
        dst.parts.push_back(lights.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {1.0f, 0.85f, 0.55f}, 6.0f));
    }

    // FOUNDRY-09 SMELTER COMPLEX (Zone 3 — Twin glowing cherry-red zero-G arc-furnaces!)
    void buildFoundry09(MeshBundle& dst) {
        RawMeshBuilder truss, hazard, radiator, furnace, windows;
        truss.addTrussSegment({-180, 0, 0}, {180, 0, 0}, 26.0f, 26.0f, 1.6f, 10);
        // Twin cherry-red arc-furnace smelter spheres!
        furnace.addSphere({-75, 0, 0}, 44.0f, 22, 32, {1.0f, 0.28f, 0.06f, 1.0f}, 3.0f);
        furnace.addSphere({ 75, 0, 0}, 44.0f, 22, 32, {1.0f, 0.28f, 0.06f, 1.0f}, 3.0f);
        truss.addTorus({-75, 0, 0}, {0, 1, 0}, 52.0f, 4.5f, 24, 8);
        truss.addTorus({ 75, 0, 0}, {0, 1, 0}, 52.0f, 4.5f, 24, 8);
        hazard.addBox({0, 32, 0}, {26, 12, 26});
        windows.addBox({0, 56, 0}, {22, 14, 22});
        radiator.addBox({0, -78, 0}, {130, 38, 1.5f});
        dst.parts.push_back(truss.upload(MaterialId::TitaniumTruss, {0.72f, 0.74f, 0.76f}));
        dst.parts.push_back(hazard.upload(MaterialId::HazardCollar));
        dst.parts.push_back(windows.upload(MaterialId::StationWindows, {0.88f, 0.84f, 0.72f}, 1.0f, 1.0f, 1.0f, {0, 0, 0}, 2.8f));
        dst.parts.push_back(radiator.upload(MaterialId::RadiatorFin, {1, 1, 1}, 1.0f, 1.0f, 1.0f, {0, 0, 0}, 2.4f, 1.0f, false, true));
        dst.parts.push_back(furnace.upload(MaterialId::RadiatorFin, {0.35f, 0.14f, 0.08f}, 0.6f, 0.5f, 1.2f, {1.0f, 0.30f, 0.06f}, 4.8f));
    }

    // TNS INDOMITABLE BISECTED DERELICT WRECK (Zone 5 — Desync Graveyard)
    void buildDerelict(MeshBundle& dst) {
        RawMeshBuilder ceramic, truss, kapton, beacon;
        ceramic.addTaperedHull({0, 0, 0}, 18.0f, -34.0f, 12.0f, 7.5f, 5.2f, 4.2f);
        // Exposed ripped aft structural ribs & snapped keel
        truss.addTrussSegment({0, 0, 14.0f}, {4.0f, -3.0f, 46.0f}, 15.0f, 10.0f, 0.75f, 5);
        truss.addCylinder({-5.0f, 4.0f, 18.0f}, {-9.0f, 9.0f, 38.0f}, 0.6f, 0.4f, 6);
        truss.addCylinder({ 6.0f, -4.0f, 18.0f}, {12.0f, -7.0f, 36.0f}, 0.6f, 0.3f, 6);
        kapton.addSphere({3.5f, 1.0f, 26.0f}, 4.8f, 14, 18);
        // Pulsing amber Black-Box distress beacon on the dorsal spine!
        beacon.addSphere({0.0f, 8.6f, -8.0f}, 1.4f, 10, 12, {1.0f, 0.62f, 0.10f, 1.0f});
        dst.parts.push_back(ceramic.upload(MaterialId::CeramicHull, {0.42f, 0.43f, 0.45f}, 1.15f, 1.0f, 1.25f));
        dst.parts.push_back(truss.upload(MaterialId::TitaniumTruss, {0.55f, 0.48f, 0.44f}));
        dst.parts.push_back(kapton.upload(MaterialId::KaptonGold, {0.72f, 0.58f, 0.38f}));
        dst.parts.push_back(beacon.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {1.0f, 0.60f, 0.10f}, 6.5f));
    }

    // 1:1 WALKABLE SHIP INTERIOR: 5-PANEL COCKPIT (UI_Concept_02) + AFT P-GRID CORRIDOR (02_Concept_PGrid)
    // Local coordinate frame:
    //   Pilot eyes sit at (0, 0.0, 0.0) looking toward -Z (out the armored forward canopy!)
    //   Walking back (+Z from +0.8m to +7.8m) takes you straight into the Quilted-Nomex P-Grid Engineering Corridor!
    void buildWalkableShipInterior(MeshBundle& dst) {
        RawMeshBuilder cowl, nomex, grating, pipesYellow, pipesBlue, pipesRed, hazard, lights, toggles, frameSteel;
        std::array<RawMeshBuilder, 5> mfds;

        // ==================== FORWARD FLIGHT DECK & 5-PANEL COCKPIT ====================
        // Angled armored canopy struts framing the forward viewport (exact silhouette of UI_Concept_02!)
        cowl.addBox({-0.96f,  0.34f, -1.02f}, {0.062f, 0.62f, 0.062f}, Quat::fromEuler(0.38f,  0.16f, -0.32f), {1, 1, 1, 0}, 2.2f);
        cowl.addBox({ 0.96f,  0.34f, -1.02f}, {0.062f, 0.62f, 0.062f}, Quat::fromEuler(0.38f, -0.16f,  0.32f), {1, 1, 1, 0}, 2.2f);
        cowl.addBox({-1.52f,  0.18f, -0.58f}, {0.07f,  0.66f, 0.08f},  Quat::fromEuler(0.16f,  0.42f, -0.18f), {1, 1, 1, 0}, 2.2f);
        cowl.addBox({ 1.52f,  0.18f, -0.58f}, {0.07f,  0.66f, 0.08f},  Quat::fromEuler(0.16f, -0.42f,  0.18f), {1, 1, 1, 0}, 2.2f);

        // Upper canopy header arch & overhead switch console housing clearly visible at top-center!
        cowl.addBox({ 0.0f,  0.57f, -0.94f}, {0.92f, 0.065f, 0.16f}, Quat::fromEuler(0.24f, 0, 0), {1, 1, 1, 0}, 2.4f);
        cowl.addBox({ 0.0f,  0.51f, -0.88f}, {0.38f, 0.055f, 0.10f}, Quat::fromEuler(0.36f, 0, 0), {1, 1, 1, 0}, 2.8f);
        // Overhead guarded physical toggle switches with hazard yellow/black surrounds!
        for (int i = -1; i <= 1; ++i) {
            float sx = i * 0.13f;
            hazard.addBox({sx, 0.495f, -0.825f}, {0.032f, 0.022f, 0.010f}, Quat::fromEuler(0.36f, 0, 0), {1, 1, 1, 0}, 10.0f);
            toggles.addCylinder({sx, 0.495f, -0.82f}, {sx, 0.460f, -0.785f}, 0.007f, 0.005f, 8);
        }

        // Recessed lower dashboard base & glare-shield well behind the 5 mounted MFD monitors (ZERO clipping!)
        cowl.addBox({0.0f, -0.96f, -1.26f}, {1.58f, 0.38f, 0.32f}, Quat::identity(), {1, 1, 1, 0}, 1.8f);
        cowl.addBox({0.0f, -0.60f, -1.24f}, {1.44f, 0.34f, 0.12f}, Quat::fromEuler(-0.22f, 0, 0), {1, 1, 1, 0}, 2.0f);
        // Side console wings
        cowl.addBox({-1.26f, -0.66f, -0.35f}, {0.26f, 0.38f, 0.85f}, Quat::identity(), {1, 1, 1, 0}, 1.6f);
        cowl.addBox({ 1.26f, -0.66f, -0.35f}, {0.26f, 0.38f, 0.85f}, Quat::identity(), {1, 1, 1, 0}, 1.6f);

        // Helper to mount a ruggedized physical bezel + crisp 3D MFD OLED screen!
        // Note: OpenGL FBO textures have Y=0 at bottom while Canvas2D renders top-down, so
        // top vertices map to v=1 and bottom vertices map to v=0 for right-side-up text!
        auto addMfdPanel = [&](int slot, const Vec3& pos, const Vec2& halfSize, const Quat& rot) {
            cowl.addBox(pos + rot.rotate({0, 0, -0.026f}), {halfSize.x + 0.030f, halfSize.y + 0.030f, 0.022f}, rot, {1, 1, 1, 0}, 4.5f);
            for (int b = -3; b <= 3; ++b) {
                toggles.addBox(pos + rot.rotate({b * (halfSize.x * 0.25f), -(halfSize.y + 0.018f), 0.004f}),
                               {0.010f, 0.007f, 0.008f}, rot);
            }
            Vec3 rx = rot.rotate({halfSize.x, 0, 0});
            Vec3 ry = rot.rotate({0, halfSize.y, 0});
            Vec3 fwd = rot.rotate({0, 0, 0.005f});
            Vec3 c = pos + fwd;
            mfds[slot].addQuad(c - rx - ry, c + rx - ry, c + rx + ry, c - rx + ry,
                               {0, 0}, {1, 0}, {1, 1}, {0, 1}, {1, 1, 1, 1});
        };

        // Exact 5-Panel MFD Ergonomic Layout matching UI_Concept_02_Cockpit_5Panel_MFDs_and_Switches.jpg!
        // Slot 0: Left Upper — Target Lock & Shield Quadrant Telemetry
        addMfdPanel(0, {-0.62f, -0.20f, -0.96f}, {0.195f, 0.115f}, Quat::fromEuler(-0.14f,  0.20f, 0.0f));
        // Slot 1: Left Lower — P-Grid Power Triangle & Thermal Saturation
        addMfdPanel(1, {-0.60f, -0.45f, -0.89f}, {0.195f, 0.105f}, Quat::fromEuler(-0.20f,  0.20f, 0.0f));
        // Slot 2: Center Primary — Large 3D Spatial Radar Sphere
        addMfdPanel(2, { 0.00f, -0.35f, -0.96f}, {0.245f, 0.190f}, Quat::fromEuler(-0.17f,  0.00f, 0.0f));
        // Slot 3: Right Upper — Ship Hull & Compartment Pressurization Schematic
        addMfdPanel(3, { 0.62f, -0.20f, -0.96f}, {0.195f, 0.115f}, Quat::fromEuler(-0.14f, -0.20f, 0.0f));
        // Slot 4: Right Lower — Encrypted Comms Link & Wingman Quick-Status
        addMfdPanel(4, { 0.60f, -0.45f, -0.89f}, {0.195f, 0.105f}, Quat::fromEuler(-0.20f, -0.20f, 0.0f));

        // Flanking analog dials & glowing emergency SCRAM / O2 VENT physical pushbuttons!
        toggles.addCylinder({-0.33f, -0.27f, -0.96f}, {-0.33f, -0.27f, -0.92f}, 0.028f, 0.024f, 12);
        toggles.addCylinder({-0.33f, -0.41f, -0.94f}, {-0.33f, -0.41f, -0.90f}, 0.028f, 0.024f, 12);
        toggles.addCylinder({ 0.33f, -0.27f, -0.96f}, { 0.33f, -0.27f, -0.92f}, 0.028f, 0.024f, 12);
        toggles.addCylinder({ 0.33f, -0.41f, -0.94f}, { 0.33f, -0.41f, -0.90f}, 0.028f, 0.024f, 12);
        lights.addBox({ 0.90f, -0.39f, -0.84f}, {0.032f, 0.022f, 0.014f}, Quat::fromEuler(-0.18f, -0.26f, 0), {1.0f, 0.22f, 0.10f, 1.0f});
        lights.addBox({ 0.90f, -0.47f, -0.82f}, {0.032f, 0.022f, 0.014f}, Quat::fromEuler(-0.18f, -0.26f, 0), {1.0f, 0.72f, 0.18f, 1.0f});
        lights.addBox({-0.90f, -0.39f, -0.84f}, {0.032f, 0.022f, 0.014f}, Quat::fromEuler(-0.18f,  0.26f, 0), {1.0f, 0.72f, 0.18f, 1.0f});
        lights.addBox({-0.90f, -0.47f, -0.82f}, {0.032f, 0.022f, 0.014f}, Quat::fromEuler(-0.18f,  0.26f, 0), {0.32f, 0.85f, 0.96f, 1.0f});

        // Pilot & Co-pilot Acceleration Crash Couches (visible when you stand up and look forward from the corridor!)
        cowl.addBox({-0.55f, -0.85f,  0.18f}, {0.28f, 0.52f, 0.12f}, Quat::fromEuler(-0.12f, 0, 0));
        cowl.addBox({ 0.55f, -0.85f,  0.18f}, {0.28f, 0.52f, 0.12f}, Quat::fromEuler(-0.12f, 0, 0));

        // ==================== WALKABLE AFT P-GRID ENGINEERING CORRIDOR (02_Concept_PGrid) ====================
        // Extends from z = +0.9m to z = +8.2m! Octagonal NASA-punk bulkhead arches, quilted Nomex walls,
        // overhead color-coded coolant & P-Grid pipes, grated steel floor, physical Breaker Cabinet, & UDC-4 Airlock!
        float zStart = 0.85f;
        float zEnd = 8.15f;
        float floorY = -1.28f;
        float ceilY = 1.24f;
        float halfW = 1.52f;

        // Perforated Steel Catwalk Deck Grating (cockpit + entire corridor)
        grating.addBox({0.0f, floorY - 0.06f, 3.8f}, {1.58f, 0.06f, 5.1f}, Quat::identity(), {1, 1, 1, 0}, 0.65f);
        // Hazard yellow/black floor runner strips flanking the catwalk
        hazard.addBox({-1.15f, floorY + 0.005f, 4.5f}, {0.14f, 0.01f, 3.6f}, Quat::identity(), {1, 1, 1, 0}, 0.9f);
        hazard.addBox({ 1.15f, floorY + 0.005f, 4.5f}, {0.14f, 0.01f, 3.6f}, Quat::identity(), {1, 1, 1, 0}, 0.9f);

        // Quilted Nomex Padded Interior Bulkhead Walls (Left & Right) + Ceiling Liner
        nomex.addBox({-halfW - 0.05f, -0.05f, 4.5f}, {0.06f, 0.96f, 3.65f}, Quat::identity(), {1, 1, 1, 0}, 0.55f);
        nomex.addBox({ halfW + 0.05f, -0.05f, 4.5f}, {0.06f, 0.96f, 3.65f}, Quat::identity(), {1, 1, 1, 0}, 0.55f);
        // Angled upper chamfer walls & ceiling deck
        cowl.addBox({-1.18f,  0.98f, 4.5f}, {0.46f, 0.06f, 3.7f}, Quat::fromEuler(0, 0,  0.72f), {1, 1, 1, 0}, 0.8f);
        cowl.addBox({ 1.18f,  0.98f, 4.5f}, {0.46f, 0.06f, 3.7f}, Quat::fromEuler(0, 0, -0.72f), {1, 1, 1, 0}, 0.8f);
        cowl.addBox({ 0.0f,  ceilY + 0.06f, 4.5f}, {1.05f, 0.06f, 3.7f}, Quat::identity(), {1, 1, 1, 0}, 0.8f);

        // 5 Heavy Octagonal Structural Bulkhead Rib Frames along the corridor (Concept Art 02!)
        for (int r = 0; r < 5; ++r) {
            float rz = lerp(zStart, zEnd, static_cast<float>(r) / 4.0f);
            frameSteel.addBox({-halfW + 0.09f, -0.08f, rz}, {0.11f, 1.05f, 0.12f});
            frameSteel.addBox({ halfW - 0.09f, -0.08f, rz}, {0.11f, 1.05f, 0.12f});
            frameSteel.addBox({ 0.0f, ceilY - 0.08f, rz}, {0.95f, 0.10f, 0.12f});
            frameSteel.addBox({-1.12f,  0.92f, rz}, {0.48f, 0.10f, 0.12f}, Quat::fromEuler(0, 0,  0.72f));
            frameSteel.addBox({ 1.12f,  0.92f, rz}, {0.48f, 0.10f, 0.12f}, Quat::fromEuler(0, 0, -0.72f));
            frameSteel.addBox({-1.18f, -1.02f, rz}, {0.38f, 0.10f, 0.12f}, Quat::fromEuler(0, 0, -0.72f));
            frameSteel.addBox({ 1.18f, -1.02f, rz}, {0.38f, 0.10f, 0.12f}, Quat::fromEuler(0, 0,  0.72f));
        }

        // Exposed Color-Coded Overhead & Floor Coolant / P-Grid Pipes (Yellow Main Bus, Blue Cryo, Red Hydrazine!)
        pipesYellow.addCylinder({-1.22f, 0.94f, zStart}, {-1.22f, 0.94f, zEnd}, 0.055f, 0.055f, 8);
        pipesBlue.addCylinder  ({-1.08f, 1.04f, zStart}, {-1.08f, 1.04f, zEnd}, 0.048f, 0.048f, 8);
        pipesRed.addCylinder   ({-0.94f, 1.10f, zStart}, {-0.94f, 1.10f, zEnd}, 0.042f, 0.042f, 8);

        pipesYellow.addCylinder({ 1.22f, 0.94f, zStart}, { 1.22f, 0.94f, zEnd}, 0.055f, 0.055f, 8);
        pipesBlue.addCylinder  ({ 1.08f, 1.04f, zStart}, { 1.08f, 1.04f, zEnd}, 0.048f, 0.048f, 8);
        pipesRed.addCylinder   ({ 0.94f, 1.10f, zStart}, { 0.94f, 1.10f, zEnd}, 0.042f, 0.042f, 8);

        // Lower wall cryo tanks & EVA handrails (1.1m height yellow/steel grab bars!)
        pipesBlue.addCylinder({-1.26f, -0.92f, zStart + 0.2f}, {-1.26f, -0.92f, zEnd - 0.2f}, 0.11f, 0.11f, 10);
        pipesBlue.addCylinder({ 1.26f, -0.92f, zStart + 0.2f}, { 1.26f, -0.92f, zEnd - 0.2f}, 0.11f, 0.11f, 10);
        toggles.addCylinder({ 1.38f, -0.15f, zStart + 0.4f}, { 1.38f, -0.15f, zEnd - 0.4f}, 0.022f, 0.022f, 8);

        // Frosted Polycarbonate Warm-White Overhead Ceiling Light Strips (3500K-4000K)
        for (int l = 0; l < 4; ++l) {
            float lz = lerp(zStart + 0.9f, zEnd - 0.9f, static_cast<float>(l) / 3.0f);
            lights.addBox({-0.58f, 1.14f, lz}, {0.14f, 0.025f, 0.42f}, Quat::fromEuler(0, 0,  0.35f), {1.0f, 0.90f, 0.72f, 1.0f});
            lights.addBox({ 0.58f, 1.14f, lz}, {0.14f, 0.025f, 0.42f}, Quat::fromEuler(0, 0, -0.35f), {1.0f, 0.90f, 0.72f, 1.0f});
        }

        // Port-side Physical P-Grid Circuit Breaker Cabinet (at z = 4.4m — interactive!)
        cowl.addBox({-1.36f, -0.02f, 4.4f}, {0.14f, 0.62f, 0.58f}, Quat::identity(), {1, 1, 1, 0}, 2.0f);
        // Open hinged cabinet door swung back
        cowl.addBox({-1.14f, -0.02f, 5.10f}, {0.32f, 0.60f, 0.03f}, Quat::fromEuler(0, 0.35f, 0));
        for (int k = 0; k < 6; ++k) {
            float by = 0.34f - k * 0.13f;
            toggles.addBox({-1.20f, by, 4.25f}, {0.035f, 0.025f, 0.08f});
            lights.addBox({-1.21f, by, 4.55f}, {0.015f, 0.022f, 0.055f}, Quat::identity(), {0.25f, 0.95f, 0.48f, 1.0f});
        }

        // Aft Pressurized UDC-4 Airlock Bulkhead Hatch at z = 8.18m!
        frameSteel.addBox({0.0f, -0.04f, zEnd + 0.08f}, {1.55f, 1.32f, 0.10f});
        hazard.addTorus({0.0f, -0.06f, zEnd - 0.02f}, {0, 0, 1}, 0.86f, 0.11f, 24, 8, {1, 1, 1, 0}, 4.0f, 1.0f);
        cowl.addCylinder({0.0f, -0.06f, zEnd - 0.06f}, {0.0f, -0.06f, zEnd + 0.06f}, 0.76f, 0.76f, 20);
        toggles.addTorus({0.0f, -0.06f, zEnd - 0.10f}, {0, 0, 1}, 0.32f, 0.028f, 16, 6); // Mechanical dogging wheel!
        lights.addBox({0.98f, 0.16f, zEnd - 0.04f}, {0.08f, 0.14f, 0.03f}, Quat::identity(), {0.98f, 0.68f, 0.18f, 1.0f});

        dst.parts.push_back(cowl.upload(MaterialId::DarkComposite, {0.92f, 0.94f, 0.96f}, 0.95f, 1.0f, 1.15f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(nomex.upload(MaterialId::QuiltedNomex, {1.0f, 0.98f, 0.95f}, 1.0f, 1.0f, 1.35f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(grating.upload(MaterialId::DeckGrating, {0.95f, 0.95f, 0.95f}, 1.0f, 1.0f, 1.25f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(frameSteel.upload(MaterialId::TitaniumTruss, {0.72f, 0.75f, 0.78f}, 0.95f, 1.0f, 1.1f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(toggles.upload(MaterialId::TitaniumTruss, {0.92f, 0.92f, 0.94f}, 0.55f, 1.15f, 0.8f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(hazard.upload(MaterialId::HazardCollar, {1, 1, 1}, 1.0f, 1.0f, 1.0f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(pipesYellow.upload(MaterialId::TitaniumTruss, {0.88f, 0.68f, 0.14f}, 0.72f, 0.65f, 0.8f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(pipesBlue.upload(MaterialId::TitaniumTruss, {0.20f, 0.48f, 0.78f}, 0.72f, 0.65f, 0.8f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(pipesRed.upload(MaterialId::TitaniumTruss, {0.76f, 0.22f, 0.16f}, 0.72f, 0.65f, 0.8f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(lights.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {1.0f, 0.90f, 0.72f}, 4.8f, 1.0f, true));
        for (int s = 0; s < 5; ++s) {
            dst.parts.push_back(mfds[s].upload(MaterialId::DarkComposite, {1, 1, 1}, 0.1f, 0.0f, 0.0f, {0, 0, 0}, 1.55f, 1.0f, true, false, s));
        }
    }

    // High-detail procedural cratered 3D Asteroid mesh (4 unique irregular shapes)
    void buildAsteroid(MeshBundle& dst, int variant) {
        RawMeshBuilder b;
        uint32_t seed = 4099u + variant * 733u;
        int stacks = 26, slices = 36;
        Vec3 stretch{
            0.85f + 0.45f * noise::hashFloat2(variant, 1, seed),
            0.68f + 0.38f * noise::hashFloat2(variant, 2, seed),
            0.82f + 0.42f * noise::hashFloat2(variant, 3, seed)
        };

        auto evalSurface = [&](const Vec3& dir) -> Vec3 {
            float broad = noise::fbm3D(dir * 1.9f, 4, seed);
            float ridge = noise::ridged3D(dir * 3.8f, 3, seed + 51u);
            float cr1 = noise::craters3D(dir, 2.6f, seed + 113u);
            float cr2 = noise::craters3D(dir, 5.8f, seed + 227u);
            float r = 0.72f + broad * 0.34f + ridge * 0.16f + cr1 * 0.18f + cr2 * 0.07f;
            return Vec3{dir.x * stretch.x, dir.y * stretch.y, dir.z * stretch.z} * r;
        };

        for (int iy = 0; iy <= stacks; ++iy) {
            float v = static_cast<float>(iy) / stacks;
            float phi = v * PIf;
            float sp = std::sin(phi), cp = std::cos(phi);
            for (int ix = 0; ix <= slices; ++ix) {
                float u = static_cast<float>(ix) / slices;
                float th = u * TAUf;
                Vec3 dir{sp * std::cos(th), cp, sp * std::sin(th)};
                Vec3 p = evalSurface(dir);
                // Finite-difference displaced normal for crisp crater rim shadows!
                Vec3 t1 = (std::fabs(dir.y) < 0.92f ? Vec3(0, 1, 0) : Vec3(1, 0, 0)).cross(dir).normalized();
                Vec3 t2 = dir.cross(t1).normalized();
                float eps = 0.025f;
                Vec3 px = evalSurface((dir + t1 * eps).normalized());
                Vec3 py = evalSurface((dir + t2 * eps).normalized());
                Vec3 n = (py - p).cross(px - p).normalized();
                if (n.dot(dir) < 0.0f) n = -n;
                Vec3 tang = (px - p).normalized();
                float shade = clamp(0.75f + (p.length() - 0.85f) * 0.7f, 0.45f, 1.15f);
                b.verts.push_back({p, n, {u * 3.0f, v * 2.0f}, {tang.x, tang.y, tang.z, 1.0f}, {shade, shade, shade, 0.0f}});
            }
        }
        int stride = slices + 1;
        for (int iy = 0; iy < stacks; ++iy) {
            for (int ix = 0; ix < slices; ++ix) {
                uint32_t a = iy * stride + ix;
                uint32_t c = a + stride;
                b.indices.push_back(a); b.indices.push_back(a + 1); b.indices.push_back(c);
                b.indices.push_back(c); b.indices.push_back(a + 1); b.indices.push_back(c + 1);
            }
        }
        Vec3 tint = (variant % 2 == 0) ? Vec3{0.82f, 0.80f, 0.77f} : Vec3{0.72f, 0.74f, 0.76f};
        dst.parts.push_back(b.upload(MaterialId::AsteroidRock, tint, 1.0f, 1.0f, 1.45f));
    }

    // ==================== VESPERA-II SHACKLETON-4 CRATER TERRAIN & BOULDERS (Concept Art 05!) ====================
    void buildVesperaSurfaceTerrain(MeshBundle& dst) {
        RawMeshBuilder terrain, boulders;
        constexpr int N = 136;
        constexpr float EXT = 220.0f;

        for (int iz = 0; iz <= N; ++iz) {
            float vz = static_cast<float>(iz) / N;
            float z = lerp(-EXT, EXT, vz);
            for (int ix = 0; ix <= N; ++ix) {
                float ux = static_cast<float>(ix) / N;
                float x = lerp(-EXT, EXT, ux);
                float y = SurfaceState::sampleHeight(x, z);
                Vec3 n = SurfaceState::sampleNormal(x, z);
                Vec3 t = Vec3{1, 0, 0};
                t = (t - n * t.dot(n)).normalized();
                // Slight natural tonal variation across highland crater rim vs dusty basin
                float rimShade = clamp(0.82f + y * 0.008f, 0.68f, 1.12f);
                terrain.verts.push_back({{x, y, z}, n, {ux * 28.0f, vz * 28.0f}, {t.x, t.y, t.z, 1.0f}, {rimShade, rimShade, rimShade, 0.0f}});
            }
        }
        int stride = N + 1;
        for (int iz = 0; iz < N; ++iz) {
            for (int ix = 0; ix < N; ++ix) {
                uint32_t a = iz * stride + ix;
                uint32_t b = a + stride;
                terrain.indices.push_back(a); terrain.indices.push_back(b); terrain.indices.push_back(a + 1);
                terrain.indices.push_back(a + 1); terrain.indices.push_back(b); terrain.indices.push_back(b + 1);
            }
        }

        // Scatter jagged lunar basalt boulders along the rover trail & crater basin
        for (int i = 0; i < 65; ++i) {
            float bx = (noise::hashFloat2(i, 1, 7701u) * 2.0f - 1.0f) * 150.0f;
            float bz = (noise::hashFloat2(i, 2, 7701u) * 2.0f - 1.0f) * 145.0f;
            // Keep outpost pad & rover start path clear
            if (std::fabs(bx - 36.0f) < 28.0f && std::fabs(bz + 24.0f) < 24.0f) continue;
            if (std::fabs(bx + 16.0f) < 8.0f && std::fabs(bz - 22.0f) < 8.0f) continue;
            float br = 0.65f + 2.8f * std::pow(noise::hashFloat2(i, 3, 7701u), 2.1f);
            float by = SurfaceState::sampleHeight(bx, bz) + br * 0.32f;
            boulders.addSphere({bx, by, bz}, br, 7, 10, {0.72f, 0.70f, 0.68f, 0.0f}, 1.5f);
        }

        dst.parts.push_back(terrain.upload(MaterialId::LunarRegolith, {0.92f, 0.90f, 0.88f}, 1.0f, 1.0f, 1.35f));
        dst.parts.push_back(boulders.upload(MaterialId::AsteroidRock, {0.74f, 0.72f, 0.70f}, 1.0f, 1.0f, 1.4f));
    }

    // ==================== SHACKLETON-4 OUTPOST & 3KM MASS-DRIVER LAUNCHER (Concept Art 05!) ====================
    void buildShackleton4Outpost(MeshBundle& dst) {
        RawMeshBuilder ceramic, truss, kapton, solar, hazard, dark, lights, cherenkov;

        auto dome = [&](float x, float z, float r) {
            float y = SurfaceState::sampleHeight(x, z);
            ceramic.addSphere({x, y - r * 0.12f, z}, r, 14, 22, {1, 1, 1, 0}, 2.2f);
            // Geodesic structural framing rings & dark base foundation
            truss.addTorus({x, y + 0.3f, z}, {0, 1, 0}, r * 1.01f, 0.35f, 22, 6);
            truss.addTorus({x, y + r * 0.42f, z}, {0, 1, 0}, r * 0.86f, 0.24f, 20, 6);
            dark.addCylinder({x, y - 1.5f, z}, {x, y + 0.8f, z}, r * 1.04f, r * 1.02f, 22);
            // Warm glowing habitat viewport windows around base
            for (int k = 0; k < 6; ++k) {
                float a = k * (TAUf / 6.0f);
                lights.addBox({x + std::cos(a) * r * 0.96f, y + 1.4f, z + std::sin(a) * r * 0.96f},
                              {0.65f, 0.38f, 0.22f}, Quat::fromEuler(0, -a + PIf * 0.5f, 0), {1.0f, 0.78f, 0.42f, 1.0f});
            }
        };

        // Main Shackleton-4 Pressurized Geodesic Habitat Domes!
        dome(34.0f, -24.0f, 8.8f);
        dome(54.0f, -14.0f, 7.2f);
        dome(16.0f, -38.0f, 6.2f);

        // Pressurized Cylindrical Connector Habitat Tubes
        auto habTube = [&](Vec3 a, Vec3 b, float r) {
            a.y = SurfaceState::sampleHeight(a.x, a.z) + r * 0.95f;
            b.y = SurfaceState::sampleHeight(b.x, b.z) + r * 0.95f;
            ceramic.addCylinder(a, b, r, r, 14, true, {1, 1, 1, 0}, 0.5f);
            truss.addTorus(lerp(a, b, 0.5f), (b - a).normalized(), r * 1.08f, 0.22f, 14, 6);
        };
        habTube({24.0f, 0, -24.0f}, {48.0f, 0, -16.0f}, 2.1f);
        habTube({34.0f, 0, -32.0f}, {20.0f, 0, -38.0f}, 1.9f);
        habTube({44.0f, 0, -12.0f}, {44.0f, 0,  -2.0f}, 1.8f);

        // Twin White Spherical Cryo-Oxygen Storage Tanks on braced legs
        for (float tx : {64.0f, 74.0f}) {
            float ty = SurfaceState::sampleHeight(tx, -28.0f);
            ceramic.addSphere({tx, ty + 6.2f, -28.0f}, 4.4f, 14, 20, {1, 1, 1, 0}, 2.0f);
            truss.addCylinder({tx - 2.6f, ty - 1.0f, -28.0f}, {tx - 2.6f, ty + 4.5f, -28.0f}, 0.28f, 0.28f, 6);
            truss.addCylinder({tx + 2.6f, ty - 1.0f, -28.0f}, {tx + 2.6f, ty + 4.5f, -28.0f}, 0.28f, 0.28f, 6);
        }

        // Yellow Industrial Tower Crane & Floodlight Masts
        float cy = SurfaceState::sampleHeight(46.0f, -32.0f);
        hazard.addBox({46.0f, cy + 7.5f, -32.0f}, {0.65f, 8.0f, 0.65f});
        hazard.addBox({52.0f, cy + 14.8f, -32.0f}, {8.5f, 0.55f, 0.55f});
        lights.addSphere({46.0f, cy + 16.0f, -32.0f}, 0.65f, 8, 8, {1.0f, 0.92f, 0.78f, 1.0f});

        // Freestanding Photovoltaic Solar Panel Arrays (Foreground & Outpost — Concept Art 05!)
        auto solarRack = [&](float sx, float sz, float yaw) {
            float sy = SurfaceState::sampleHeight(sx, sz);
            truss.addBox({sx, sy + 1.1f, sz}, {0.14f, 1.3f, 0.14f});
            solar.addBox({sx, sy + 2.3f, sz}, {2.4f, 1.55f, 0.08f}, Quat::fromEuler(-0.42f, yaw, 0), {1, 1, 1, 0}, 0.35f);
        };
        solarRack(-2.0f, 12.0f, 0.35f);
        solarRack(-7.5f, 4.5f, 0.35f);
        solarRack(24.0f, -6.0f, 0.2f);
        solarRack(31.0f, -4.0f, 0.2f);

        // MONUMENTAL PLANETARY MASS-DRIVER ELECTROMAGNETIC LAUNCH RAIL (Concept Art 05 centerpiece!)
        Vec3 railA = SurfaceState::massDriverStart();
        Vec3 railB = SurfaceState::massDriverEnd();
        Vec3 railDir = (railB - railA).normalized();
        truss.addTrussSegment(railA, railB, 5.2f, 4.2f, 0.38f, 18);

        // 5 Massive Copper/Gold Electromagnetic Acceleration Coil Rings + Support Pylon Towers!
        for (int k = 0; k < 5; ++k) {
            float t = 0.08f + k * 0.21f;
            Vec3 p = lerp(railA, railB, t);
            float groundY = SurfaceState::sampleHeight(p.x, p.z);
            // Heavy steel lattice support pylon down into the lunar bedrock
            truss.addTrussSegment({p.x, groundY - 2.0f, p.z}, {p.x, p.y - 2.0f, p.z}, 5.5f, 5.5f, 0.34f, 4);
            // Outer white ceramic & crinkled gold Kapton electromagnetic accelerator ring!
            ceramic.addTorus(p, railDir, 6.4f, 1.15f, 28, 10, {1, 1, 1, 0}, 6.0f, 1.5f);
            kapton.addTorus(p, railDir, 5.5f, 0.65f, 24, 8, {1, 1, 1, 0}, 8.0f, 1.0f);
            // Pulsing Cherenkov-blue electromagnetic induction coil inside each ring!
            cherenkov.addTorus(p, railDir, 4.45f, 0.24f, 24, 8, {0.28f, 0.78f, 1.0f, 1.0f}, 8.0f, 1.0f);
        }

        // Landing Pad Apron with glowing amber perimeter beacons near (18, -12)
        float py = SurfaceState::sampleHeight(18.0f, -12.0f);
        dark.addCylinder({18.0f, py - 0.3f, -12.0f}, {18.0f, py + 0.35f, -12.0f}, 11.5f, 11.2f, 24);
        hazard.addTorus({18.0f, py + 0.4f, -12.0f}, {0, 1, 0}, 10.8f, 0.32f, 24, 6);

        dst.parts.push_back(ceramic.upload(MaterialId::CeramicHull, {0.92f, 0.93f, 0.95f}));
        dst.parts.push_back(truss.upload(MaterialId::TitaniumTruss, {0.72f, 0.75f, 0.78f}));
        dst.parts.push_back(kapton.upload(MaterialId::KaptonGold, {1.0f, 0.92f, 0.76f}, 0.88f, 1.0f, 1.35f));
        dst.parts.push_back(solar.upload(MaterialId::SolarPanel));
        dst.parts.push_back(hazard.upload(MaterialId::HazardCollar));
        dst.parts.push_back(dark.upload(MaterialId::DarkComposite));
        dst.parts.push_back(lights.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {1.0f, 0.82f, 0.48f}, 5.0f));
        dst.parts.push_back(cherenkov.upload(MaterialId::DarkComposite, {0.08f, 0.16f, 0.24f}, 0.2f, 0.1f, 0.1f, {0.28f, 0.80f, 1.0f}, 5.5f));
    }

    // ==================== ARV-6 "PATHFINDER" 6-WHEEL PRESSURIZED LUNAR ROVER (Concept Art 05!) ====================
    void buildArv6Rover(MeshBundle& bodyDst, MeshBundle& wheelDst) {
        RawMeshBuilder ceramic, orange, dark, truss, kapton, cargo, lights;

        // Faceted forward pressurized cockpit nose & main habitat cabin (faces -Z!)
        ceramic.addTaperedHull({0, 1.95f, 0}, 0.4f, -2.95f, 1.48f, 0.85f, 1.08f, 0.58f, {1, 1, 1, 0}, 0.55f);
        ceramic.addBox({0, 2.02f, 1.65f}, {1.48f, 0.88f, 1.45f}, Quat::identity(), {1, 1, 1, 0}, 0.55f);
        // International Aerospace Orange NASA-punk flank stripes!
        orange.addBox({ 1.50f, 1.72f, 0.25f}, {0.04f, 0.14f, 2.45f});
        orange.addBox({-1.50f, 1.72f, 0.25f}, {0.04f, 0.14f, 2.45f});

        // Armored forward faceted cockpit windshield & side ports
        dark.addBox({0, 2.15f, -2.55f}, {0.96f, 0.36f, 0.45f}, Quat::fromEuler(0.36f, 0, 0));
        dark.addBox({ 1.38f, 2.12f, -1.25f}, {0.14f, 0.34f, 0.85f});
        dark.addBox({-1.38f, 2.12f, -1.25f}, {0.14f, 0.34f, 0.85f});
        // Heavy suspension chassis frame, bumper roll-bar & side boarding ladder
        truss.addBox({0, 1.05f, 0.25f}, {1.15f, 0.22f, 2.85f});
        truss.addBox({0, 1.25f, -3.10f}, {1.18f, 0.18f, 0.22f}); // Front brush guard
        // 6 independent suspension swing-arms
        for (float wz : {-2.15f, 0.35f, 2.35f}) {
            truss.addCylinder({-1.05f, 1.05f, wz}, {-1.65f, 0.78f, wz}, 0.10f, 0.10f, 8);
            truss.addCylinder({ 1.05f, 1.05f, wz}, { 1.65f, 0.78f, wz}, 0.10f, 0.10f, 8);
        }
        // Crinkled Gold Kapton MLI Underbelly Battery & Thermal Drum! (Signature Concept Art 05 detail!)
        kapton.addCylinder({0.0f, 0.96f, -1.65f}, {0.0f, 0.96f, -0.15f}, 0.42f, 0.42f, 14);
        kapton.addCylinder({1.22f, 1.02f, -0.95f}, {1.22f, 1.02f, -0.05f}, 0.34f, 0.34f, 12);
        kapton.addCylinder({-1.22f, 1.02f, -0.95f}, {-1.22f, 1.02f, -0.05f}, 0.34f, 0.34f, 12);

        // Rear 4-SCU Sample Rack & Roof Parabolic Comms Dish
        cargo.addBox({ 1.56f, 2.05f, 1.75f}, {0.26f, 0.38f, 0.95f});
        cargo.addBox({-1.56f, 2.05f, 1.75f}, {0.26f, 0.38f, 0.95f});
        truss.addCylinder({0.55f, 2.90f, -0.25f}, {0.55f, 3.65f, -0.25f}, 0.06f, 0.04f, 6);
        ceramic.addCylinder({0.55f, 3.68f, -0.25f}, {0.82f, 3.92f, -0.52f}, 0.45f, 0.05f, 12);

        // Bright Dual LED Lunar Headlights & Amber Roof Marker Strobe!
        lights.addBox({ 0.78f, 1.52f, -3.02f}, {0.22f, 0.11f, 0.08f}, Quat::identity(), {1.0f, 0.96f, 0.86f, 1.0f});
        lights.addBox({-0.78f, 1.52f, -3.02f}, {0.22f, 0.11f, 0.08f}, Quat::identity(), {1.0f, 0.96f, 0.86f, 1.0f});
        lights.addSphere({-0.45f, 3.02f, 1.85f}, 0.12f, 8, 8, {1.0f, 0.58f, 0.12f, 1.0f});

        bodyDst.parts.push_back(ceramic.upload(MaterialId::CeramicHull, {0.94f, 0.93f, 0.91f}));
        bodyDst.parts.push_back(orange.upload(MaterialId::CeramicHull, {0.86f, 0.32f, 0.10f}));
        bodyDst.parts.push_back(dark.upload(MaterialId::DarkComposite, {0.85f, 0.88f, 0.92f}, 0.45f, 0.8f));
        bodyDst.parts.push_back(truss.upload(MaterialId::TitaniumTruss, {0.74f, 0.76f, 0.78f}));
        bodyDst.parts.push_back(kapton.upload(MaterialId::KaptonGold, {1.0f, 0.92f, 0.75f}, 0.85f, 1.0f, 1.4f));
        bodyDst.parts.push_back(cargo.upload(MaterialId::CargoContainer, {0.42f, 0.48f, 0.40f}));
        bodyDst.parts.push_back(lights.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {1.0f, 0.94f, 0.82f}, 6.5f));

        // Rugged Chevron-Treaded Lunar Rover Wheel (radius 0.82m, width 0.62m)
        RawMeshBuilder tire, hub;
        tire.addCylinder({-0.31f, 0, 0}, {0.31f, 0, 0}, 0.82f, 0.82f, 20, true, {1, 1, 1, 0}, 1.0f);
        hub.addCylinder({-0.34f, 0, 0}, {0.34f, 0, 0}, 0.44f, 0.44f, 12, true);
        wheelDst.parts.push_back(tire.upload(MaterialId::RoverTire, {1, 1, 1}, 1.0f, 1.0f, 1.3f));
        wheelDst.parts.push_back(hub.upload(MaterialId::TitaniumTruss, {0.72f, 0.74f, 0.76f}));
    }

    void buildMassDriverPod(MeshBundle& dst) {
        RawMeshBuilder hull, glow;
        hull.addCylinder({0, 0, -4.2f}, {0, 0, 4.2f}, 1.35f, 1.05f, 14);
        glow.addTorus({0, 0, 3.6f}, {0, 0, 1}, 1.85f, 0.35f, 20, 8, {0.32f, 0.82f, 1.0f, 1.0f});
        dst.parts.push_back(hull.upload(MaterialId::CeramicHull, {0.82f, 0.84f, 0.86f}));
        dst.parts.push_back(glow.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {0.35f, 0.85f, 1.0f}, 8.0f));
    }

    // ==================== WALKABLE PORT VESPER CONCOURSE & DRYDOCK GALLERY (Concept Art 12!) ====================
    void buildPortVesperConcourse(MeshBundle& dst) {
        RawMeshBuilder steel, grating, hydro, hazard, rails, dark, warmLights, burnoutWood, splitFlap;

        float zMin = -32.0f, zMax = 32.0f;
        float len = zMax - zMin;

        // Perforated Industrial Steel Walkways flanking the central Mag-Lev Spine Trench!
        grating.addBox({-6.2f, -0.15f, 0.0f}, {3.6f, 0.15f, len * 0.5f}, Quat::identity(), {1, 1, 1, 0}, 0.45f); // Left Drydock Gallery Promenade
        grating.addBox({ 5.8f, -0.15f, 0.0f}, {3.6f, 0.15f, len * 0.5f}, Quat::identity(), {1, 1, 1, 0}, 0.45f); // Right Hydroponics & Burnout Deck
        // Cross-over pedestrian bridges over the Mag-Lev trench at Z = +18 and Z = -18!
        grating.addBox({ 0.0f, -0.15f, 20.5f}, {3.2f, 0.15f, 2.2f}, Quat::identity(), {1, 1, 1, 0}, 0.45f);
        grating.addBox({ 0.0f, -0.15f, -20.5f}, {3.2f, 0.15f, 2.2f}, Quat::identity(), {1, 1, 1, 0}, 0.45f);
        // Sunken Central Mag-Lev Spine Rail Bed (y = -1.35m) + Twin Steel Guide Rails!
        dark.addBox({0.0f, -1.45f, 0.0f}, {2.8f, 0.15f, len * 0.5f}, Quat::identity(), {1, 1, 1, 0}, 0.35f);
        steel.addBox({-1.15f, -1.15f, 0.0f}, {0.14f, 0.22f, len * 0.5f});
        steel.addBox({ 1.15f, -1.15f, 0.0f}, {0.14f, 0.22f, len * 0.5f});

        // Safety-Yellow 1.1m Handrails lining both sides of the Mag-Lev trench & Drydock Window!
        for (float hx : {-2.75f, 2.35f, -9.2f}) {
            rails.addCylinder({hx, 1.05f, zMin}, {hx, 1.05f, zMax}, 0.045f, 0.045f, 6);
            rails.addCylinder({hx, 0.55f, zMin}, {hx, 0.55f, zMax}, 0.032f, 0.032f, 6);
            for (float pz = zMin; pz <= zMax; pz += 4.0f) {
                rails.addCylinder({hx, 0.0f, pz}, {hx, 1.08f, pz}, 0.04f, 0.04f, 6);
            }
        }
        // Hazard trim along promenade edges
        hazard.addBox({-2.75f, 0.01f, 0.0f}, {0.18f, 0.02f, len * 0.5f}, Quat::identity(), {1, 1, 1, 0}, 0.6f);
        hazard.addBox({ 2.35f, 0.01f, 0.0f}, {0.18f, 0.02f, len * 0.5f}, Quat::identity(), {1, 1, 1, 0}, 0.6f);

        // MONUMENTAL VAULTED CYLINDRICAL ARCH RIBS (Leaving LEFT wall x=-9.8 OPEN panoramic observation glass to Drydock Berth 01!)
        for (int r = 0; r < 9; ++r) {
            float rz = lerp(zMin, zMax, static_cast<float>(r) / 8.0f);
            // Curved vaulted arch from left panoramic mullion (-9.8, 0) up over ceiling (0, 9.6) down to right wall (+9.4, 0)
            int segs = 12;
            for (int s = 0; s < segs; ++s) {
                float a0 = PIf * (static_cast<float>(s) / segs);
                float a1 = PIf * (static_cast<float>(s + 1) / segs);
                Vec3 p0{-std::cos(a0) * 9.6f, std::sin(a0) * 9.2f, rz};
                Vec3 p1{-std::cos(a1) * 9.6f, std::sin(a1) * 9.2f, rz};
                steel.addCylinder(p0, p1, 0.38f, 0.38f, 8);
            }
        }
        // Solid vaulted ceiling & right-side upper hull skin (normals point INWARD; LEFT wall remains open panoramic Drydock Window!)
        for (int s = 4; s < 12; ++s) {
            float a0 = PIf * (static_cast<float>(s) / 12.0f);
            float a1 = PIf * (static_cast<float>(s + 1) / 12.0f);
            Vec3 p0{-std::cos(a0) * 9.9f, std::sin(a0) * 9.5f, zMin};
            Vec3 p1{-std::cos(a1) * 9.9f, std::sin(a1) * 9.5f, zMin};
            Vec3 p2{-std::cos(a1) * 9.9f, std::sin(a1) * 9.5f, zMax};
            Vec3 p3{-std::cos(a0) * 9.9f, std::sin(a0) * 9.5f, zMax};
            dark.addQuad(p0, p1, p2, p3, {0, 0}, {1, 0}, {1, 8}, {0, 8});
        }
        // Horizontal steel window sills across the panoramic left Drydock Window
        steel.addBox({-9.5f, 0.15f, 0.0f}, {0.35f, 0.25f, len * 0.5f});
        steel.addBox({-8.2f, 5.2f, 0.0f}, {0.24f, 0.22f, len * 0.5f});

        // RIGHT WALL: VERTICAL TERRACED HYDROPONIC COMMONS GARDEN WALLS (Concept Art 12!)
        hydro.addBox({9.1f, 3.6f, -6.0f}, {0.28f, 3.4f, 18.0f}, Quat::identity(), {1, 1, 1, 0}, 0.28f);
        // Warm overhead grow-light bars illuminating the hydroponic terraces
        for (float lz = -20.0f; lz <= 10.0f; lz += 6.0f) {
            warmLights.addBox({8.2f, 6.8f, lz}, {0.35f, 0.10f, 2.2f}, Quat::identity(), {0.96f, 0.94f, 0.76f, 1.0f});
        }

        // "THE BURNOUT" CREW HIRING CANTINA ALCOVE (Right-Front Z = +4m to +18m!)
        burnoutWood.addBox({7.6f, 0.65f, 10.5f}, {0.75f, 0.65f, 5.8f}); // Heavy repurposed bulkhead bar counter
        warmLights.addBox({7.6f, 3.1f, 10.5f}, {0.22f, 0.14f, 4.6f}, Quat::identity(), {1.0f, 0.62f, 0.18f, 1.0f});
        // Warm amber overhead solar light-pipes down the central concourse spine!
        for (float lz = -24.0f; lz <= 24.0f; lz += 8.0f) {
            warmLights.addBox({-0.5f, 8.95f, lz}, {1.6f, 0.14f, 1.8f}, Quat::identity(), {1.0f, 0.90f, 0.72f, 1.0f});
        }

        // OVERHEAD MECHANICAL SPLIT-FLAP DEPARTURE BOARDS (Mapped to Live FBO Slot 5 — Concept Art 12!)
        dark.addBox({0.2f, 6.2f, 2.0f}, {3.6f, 1.75f, 0.24f});
        steel.addCylinder({-2.4f, 6.2f, 2.0f}, {-2.4f, 9.2f, 2.0f}, 0.08f, 0.08f, 6);
        steel.addCylinder({ 2.8f, 6.2f, 2.0f}, { 2.8f, 9.2f, 2.0f}, 0.08f, 0.08f, 6);
        splitFlap.addQuad({-3.2f, 4.65f, 2.28f}, {3.6f, 4.65f, 2.28f}, {3.6f, 7.75f, 2.28f}, {-3.2f, 7.75f, 2.28f},
                          {0, 0}, {1, 0}, {1, 1}, {0, 1}, {1, 1, 1, 1});

        // Aft & Fore Bulkhead Airlock Gates closing both ends of the Concourse Spine
        dark.addBox({0.0f, 4.5f, zMin - 0.3f}, {10.5f, 5.5f, 0.35f});
        dark.addBox({0.0f, 4.5f, zMax + 0.3f}, {10.5f, 5.5f, 0.35f});
        hazard.addTorus({-5.8f, 1.4f, zMax - 0.1f}, {0, 0, 1}, 1.45f, 0.18f, 20, 8); // Return UDC-4 Airlock to Ship!

        dst.parts.push_back(steel.upload(MaterialId::TitaniumTruss, {0.72f, 0.75f, 0.78f}, 0.95f, 1.0f, 1.1f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(grating.upload(MaterialId::DeckGrating, {0.92f, 0.92f, 0.94f}, 1.0f, 1.0f, 1.25f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(hydro.upload(MaterialId::Hydroponics, {1.0f, 1.0f, 1.0f}, 0.9f, 1.0f, 1.2f, {0, 0, 0}, 2.4f, 1.0f, true));
        dst.parts.push_back(hazard.upload(MaterialId::HazardCollar, {1, 1, 1}, 1.0f, 1.0f, 1.0f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(rails.upload(MaterialId::CeramicHull, {0.88f, 0.68f, 0.12f}, 0.55f, 0.35f, 0.8f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(dark.upload(MaterialId::DarkComposite, {0.82f, 0.84f, 0.86f}, 0.95f, 1.0f, 1.1f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(burnoutWood.upload(MaterialId::CargoContainer, {0.58f, 0.34f, 0.18f}, 0.85f, 0.25f, 1.0f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(warmLights.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {1.0f, 0.86f, 0.58f}, 4.5f, 1.0f, true));
        dst.parts.push_back(splitFlap.upload(MaterialId::DarkComposite, {1, 1, 1}, 0.1f, 0.0f, 0.0f, {0, 0, 0}, 1.65f, 1.0f, true, false, 5));
    }

    // Animated NASA-Punk Mag-Lev Spine Tram Car (Concept Art 12 centerpiece!)
    void buildMagLevTram(MeshBundle& dst) {
        RawMeshBuilder ceramic, dark, windows, lights;
        // 2 articulated passenger tram cars!
        for (float oz : {-5.2f, 5.2f}) {
            ceramic.addBox({0, 1.25f, oz}, {1.65f, 1.35f, 4.6f}, Quat::identity(), {1, 1, 1, 0}, 0.35f);
            dark.addBox({0, -0.05f, oz}, {1.52f, 0.25f, 4.2f});
            windows.addBox({ 1.67f, 1.48f, oz}, {0.03f, 0.45f, 3.8f}, Quat::identity(), {1.0f, 0.82f, 0.52f, 1.0f});
            windows.addBox({-1.67f, 1.48f, oz}, {0.03f, 0.45f, 3.8f}, Quat::identity(), {1.0f, 0.82f, 0.52f, 1.0f});
        }
        // Front & Rear Warm Twin Headlights
        lights.addBox({ 0.95f, 0.55f,  9.85f}, {0.24f, 0.14f, 0.05f}, Quat::identity(), {1.0f, 0.92f, 0.72f, 1.0f});
        lights.addBox({-0.95f, 0.55f,  9.85f}, {0.24f, 0.14f, 0.05f}, Quat::identity(), {1.0f, 0.92f, 0.72f, 1.0f});
        lights.addBox({ 0.95f, 0.55f, -9.85f}, {0.24f, 0.14f, 0.05f}, Quat::identity(), {1.0f, 0.24f, 0.12f, 1.0f});
        lights.addBox({-0.95f, 0.55f, -9.85f}, {0.24f, 0.14f, 0.05f}, Quat::identity(), {1.0f, 0.24f, 0.12f, 1.0f});

        dst.parts.push_back(ceramic.upload(MaterialId::CeramicHull, {0.86f, 0.84f, 0.80f}, 0.9f, 1.0f, 1.0f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(dark.upload(MaterialId::DarkComposite, {0.6f, 0.62f, 0.64f}, 1.0f, 1.0f, 1.0f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(windows.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.1f, 0.1f, 0.1f, {1.0f, 0.82f, 0.52f}, 2.4f, 1.0f, true));
        dst.parts.push_back(lights.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.1f, 0.1f, 0.1f, {1.0f, 0.90f, 0.65f}, 6.0f, 1.0f, true));
    }

    // External Berth 01 Drydock Gantry Framing your Docked Ship outside Concourse Panoramic Window!
    void buildDrydockGantry(MeshBundle& dst) {
        RawMeshBuilder truss, hazard, lights;
        truss.addTrussSegment({0, -14, -36}, {0, -14, 36}, 34.0f, 4.0f, 0.72f, 8);
        truss.addTrussSegment({0,  18, -36}, {0,  18, 36}, 34.0f, 4.0f, 0.72f, 8);
        truss.addTrussSegment({-16, -14, -22}, {-16, 18, -22}, 4.0f, 4.0f, 0.65f, 4);
        truss.addTrussSegment({-16, -14,  22}, {-16, 18,  22}, 4.0f, 4.0f, 0.65f, 4);
        truss.addTrussSegment({ 16, -14, -22}, { 16, 18, -22}, 4.0f, 4.0f, 0.65f, 4);
        truss.addTrussSegment({ 16, -14,  22}, { 16, 18,  22}, 4.0f, 4.0f, 0.65f, 4);
        hazard.addBox({0, 15.5f, 0}, {16.0f, 1.2f, 2.2f}); // Overhead yellow gantry crane beam!
        lights.addSphere({ 0.0f, 14.2f, -4.0f}, 1.1f, 8, 8, {0.55f, 0.88f, 1.0f, 1.0f}); // Welding arc flash
        lights.addSphere({-16.0f, 18.0f, 0.0f}, 1.0f, 8, 8, {1.0f, 0.65f, 0.16f, 1.0f});
        dst.parts.push_back(truss.upload(MaterialId::TitaniumTruss, {0.82f, 0.85f, 0.88f}));
        dst.parts.push_back(hazard.upload(MaterialId::HazardCollar));
        dst.parts.push_back(lights.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.1f, 0.1f, 0.1f, {0.72f, 0.90f, 1.0f}, 7.0f));
    }

    // Articulated NASA-Punk Spacesuit / Deckhand Specialist NPC Figure (1.8m tall!)
    void buildNpcCrewFigure(MeshBundle& dst) {
        RawMeshBuilder suit, visor, pack;
        // Boots & legs
        suit.addCylinder({-0.14f, 0.0f, 0.0f}, {-0.14f, 0.84f, 0.0f}, 0.11f, 0.12f, 10);
        suit.addCylinder({ 0.14f, 0.0f, 0.0f}, { 0.14f, 0.84f, 0.0f}, 0.11f, 0.12f, 10);
        // Quilted pressurized torso & arms
        suit.addBox({0.0f, 1.18f, 0.0f}, {0.26f, 0.34f, 0.16f});
        suit.addCylinder({-0.34f, 1.42f, 0.0f}, {-0.38f, 0.88f, 0.08f}, 0.085f, 0.075f, 8);
        suit.addCylinder({ 0.34f, 1.42f, 0.0f}, { 0.38f, 0.88f, 0.08f}, 0.085f, 0.075f, 8);
        // Hard-shell helmet + gold-tinted visor + PLSS backpack
        suit.addSphere({0.0f, 1.66f, 0.0f}, 0.19f, 12, 16);
        visor.addSphere({0.0f, 1.67f, -0.07f}, 0.16f, 10, 14);
        pack.addBox({0.0f, 1.24f, 0.24f}, {0.20f, 0.28f, 0.12f});

        dst.parts.push_back(suit.upload(MaterialId::QuiltedNomex, {0.92f, 0.90f, 0.86f}, 1.0f, 1.0f, 1.0f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(visor.upload(MaterialId::KaptonGold, {1.0f, 0.88f, 0.52f}, 0.15f, 1.0f, 0.2f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(pack.upload(MaterialId::CeramicHull, {0.82f, 0.84f, 0.86f}, 0.8f, 1.0f, 1.0f, {0, 0, 0}, 1.0f, 1.0f, true));
    }

    // SOL-48 "Helios Dart" & SOL-19 "Corona" Chined Graphite & Gold-Kapton Stealth EW Craft (Doc 09 & 3D Sheet 25)
    void buildHeliosStealthYacht(MeshBundle& dst) {
        RawMeshBuilder dark, kapton, solar, radiator, lights;
        dark.addTaperedHull({0, 0, 0}, 14.0f, -20.0f, 5.2f, 1.9f, 0.6f, 0.45f, {1, 1, 1, 0}, 0.14f);
        kapton.addTaperedHull({0, 1.05f, 2.0f}, 10.0f, -11.0f, 3.8f, 0.9f, 0.5f, 0.25f, {1, 1, 1, 0}, 0.35f);
        // Swept chined stealth solar wings
        solar.addBox({ 9.5f, -0.2f, 5.0f}, {6.8f, 0.12f, 4.4f}, Quat::fromEuler(0, 0.35f, -0.10f));
        solar.addBox({-9.5f, -0.2f, 5.0f}, {6.8f, 0.12f, 4.4f}, Quat::fromEuler(0, -0.35f, 0.10f));
        // Recessed stealth cryo-baffle radiators
        radiator.addBox({ 3.8f, 1.1f, 10.5f}, {0.10f, 1.0f, 3.2f}, Quat::fromEuler(0, 0, -0.4f));
        radiator.addBox({-3.8f, 1.1f, 10.5f}, {0.10f, 1.0f, 3.2f}, Quat::fromEuler(0, 0,  0.4f));
        // Twin hooded stealth exhaust troughs
        dark.addBox({ 2.4f, 0.0f, 15.0f}, {1.6f, 0.7f, 2.2f});
        dark.addBox({-2.4f, 0.0f, 15.0f}, {1.6f, 0.7f, 2.2f});
        lights.addBox({ 2.4f, 0.0f, 16.4f}, {1.2f, 0.32f, 0.2f}, Quat::identity(), {0.35f, 0.82f, 1.0f, 1.0f});
        lights.addBox({-2.4f, 0.0f, 16.4f}, {1.2f, 0.32f, 0.2f}, Quat::identity(), {0.35f, 0.82f, 1.0f, 1.0f});

        dst.parts.push_back(dark.upload(MaterialId::DarkComposite, {0.42f, 0.44f, 0.48f}, 0.65f, 1.0f, 1.0f));
        dst.parts.push_back(kapton.upload(MaterialId::KaptonGold, {1.0f, 0.92f, 0.72f}, 0.85f, 1.0f, 1.45f));
        dst.parts.push_back(solar.upload(MaterialId::SolarPanel));
        dst.parts.push_back(radiator.upload(MaterialId::RadiatorFin, {1, 1, 1}, 1.0f, 1.0f, 1.0f, {0, 0, 0}, 0.30f, 1.0f, false, true));
        dst.parts.push_back(lights.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {0.38f, 0.85f, 1.0f}, 5.0f));
    }

    // Class XL Capital Siege Destroyer & Super-Freighter (ALO-380 Vanguard / SOL-360 Solstice-IX / KHW-440 Goliath)
    void buildCapitalXL(MeshBundle& dst) {
        RawMeshBuilder ceramic, kapton, truss, dark, windows, radiator, hazard, lights;
        // Twin armored forward spinal railgun prongs framing a central accelerator trench!
        ceramic.addTaperedHull({ 11.5f, 0.0f, -20.0f}, 36.0f, -58.0f, 8.0f, 7.2f, 4.5f, 3.8f, {1, 1, 1, 0}, 0.08f);
        ceramic.addTaperedHull({-11.5f, 0.0f, -20.0f}, 36.0f, -58.0f, 8.0f, 7.2f, 4.5f, 3.8f, {1, 1, 1, 0}, 0.08f);
        // Central spinal accelerator rail & glowing blue superconducting coils
        truss.addTrussSegment({0, 0, -76.0f}, {0, 0, 48.0f}, 11.0f, 9.0f, 0.95f, 12);
        for (float cz = -68.0f; cz <= -18.0f; cz += 12.0f) {
            lights.addTorus({0, 0, cz}, {0, 0, 1}, 4.8f, 0.65f, 18, 6, {0.28f, 0.78f, 1.0f, 1.0f});
        }
        // Midship propellant drum bay holding 8 huge Gold Kapton cryogenic spheres!
        for (int ix : {-1, 1}) {
            for (int iz = 0; iz < 4; ++iz) {
                kapton.addSphere({ix * 13.5f, 0.0f, 8.0f + iz * 11.0f}, 5.0f, 14, 18, {1, 1, 1, 0}, 2.4f);
            }
        }
        // Armored Aft Citadel & Elevated Command Bridge Tower
        ceramic.addBox({0, 2.0f, 44.0f}, {22.0f, 13.0f, 24.0f}, Quat::identity(), {1, 1, 1, 0}, 0.06f);
        windows.addBox({0, 19.5f, 34.0f}, {12.5f, 5.2f, 9.0f}, Quat::identity(), {1, 1, 1, 0}, 0.08f);
        hazard.addTorus({ 22.5f, 0.0f, 34.0f}, { 1, 0, 0}, 5.5f, 0.9f, 20, 8);
        hazard.addTorus({-22.5f, 0.0f, 34.0f}, {-1, 0, 0}, 5.5f, 0.9f, 20, 8);
        // 4 Broadside Heavy Turrets
        for (int sx : {-1, 1}) {
            for (float tz : {-24.0f, 12.0f}) {
                dark.addBox({sx * 14.0f, 8.8f, tz}, {3.2f, 1.8f, 3.8f});
                truss.addCylinder({sx * 14.0f, 9.0f, tz - 2.5f}, {sx * 14.0f, 9.0f, tz - 13.0f}, 0.45f, 0.35f, 8);
            }
        }
        // Massive Dual-Deck Radiator Wings
        radiator.addBox({ 31.0f,  9.5f, 44.0f}, {14.0f, 0.45f, 18.0f}, Quat::fromEuler(0, 0,  0.22f));
        radiator.addBox({-31.0f,  9.5f, 44.0f}, {14.0f, 0.45f, 18.0f}, Quat::fromEuler(0, 0, -0.22f));
        radiator.addBox({ 31.0f, -9.5f, 44.0f}, {14.0f, 0.45f, 18.0f}, Quat::fromEuler(0, 0, -0.22f));
        radiator.addBox({-31.0f, -9.5f, 44.0f}, {14.0f, 0.45f, 18.0f}, Quat::fromEuler(0, 0,  0.22f));
        // 6 Giant Capital MPD Engine Bells
        for (int ix = -1; ix <= 1; ++ix) {
            for (int iy : {-1, 1}) {
                Vec3 bo{ix * 11.5f, iy * 6.5f, 68.0f};
                dark.addCylinder(bo, bo + Vec3{0, 0, 12.0f}, 3.2f, 5.4f, 16, false);
                lights.addCylinder(bo + Vec3{0, 0, 1.0f}, bo + Vec3{0, 0, 4.0f}, 2.8f, 2.2f, 12, true, {0.42f, 0.80f, 1.0f, 1.0f});
            }
        }

        dst.parts.push_back(ceramic.upload(MaterialId::CeramicHull, {0.90f, 0.92f, 0.95f}));
        dst.parts.push_back(kapton.upload(MaterialId::KaptonGold, {1.0f, 0.95f, 0.84f}, 0.9f, 1.0f, 1.4f));
        dst.parts.push_back(truss.upload(MaterialId::TitaniumTruss, {0.82f, 0.85f, 0.89f}));
        dst.parts.push_back(dark.upload(MaterialId::DarkComposite));
        dst.parts.push_back(windows.upload(MaterialId::StationWindows, {0.94f, 0.95f, 0.97f}, 1.0f, 1.0f, 1.0f, {0, 0, 0}, 3.0f));
        dst.parts.push_back(hazard.upload(MaterialId::HazardCollar));
        dst.parts.push_back(radiator.upload(MaterialId::RadiatorFin, {1, 1, 1}, 1.0f, 1.0f, 1.0f, {0, 0, 0}, 0.48f, 1.0f, false, true));
        dst.parts.push_back(lights.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {0.40f, 0.82f, 1.0f}, 5.5f));
    }

    // Class XXL Fleet Carrier & Mobile Drydock (ALO-960 Sovereign / VHI-880 Titan — Doc 09 & 3D Sheet 20!)
    void buildFlagshipXXL(MeshBundle& dst) {
        RawMeshBuilder ceramic, kapton, truss, dark, windows, radiator, solar, lights;
        // Colossal Split-Hull Twin Carrier Catamaran Booms cradling an Open Internal Drydock Flight Deck!
        ceramic.addBox({ 34.0f, 0.0f, -12.0f}, {16.0f, 18.0f, 118.0f}, Quat::identity(), {1, 1, 1, 0}, 0.04f);
        ceramic.addBox({-34.0f, 0.0f, -12.0f}, {16.0f, 18.0f, 118.0f}, Quat::identity(), {1, 1, 1, 0}, 0.04f);
        // Open Drydock Gantry Arches spanning the central 36m-wide carrier runway!
        for (float az = -110.0f; az <= 80.0f; az += 38.0f) {
            truss.addTrussSegment({-26.0f, 22.0f, az}, {26.0f, 22.0f, az}, 6.0f, 6.0f, 1.1f, 4);
            truss.addTrussSegment({-26.0f, -20.0f, az}, {26.0f, -20.0f, az}, 6.0f, 6.0f, 1.1f, 4);
            lights.addSphere({ 18.0f, 16.0f, az}, 1.4f, 6, 6, {1.0f, 0.72f, 0.22f, 1.0f});
            lights.addSphere({-18.0f, 16.0f, az}, 1.4f, 6, 6, {1.0f, 0.72f, 0.22f, 1.0f});
        }
        // Central Habitat Centrifuge Ring mounted mid-spine!
        windows.addTorus({0, 0, 42.0f}, {0, 0, 1}, 44.0f, 6.5f, 36, 12, {1, 1, 1, 0}, 12.0f, 2.0f);
        // Dual Admiral Bridge Superstructures (Starboard & Aft)
        windows.addBox({34.0f, 26.0f, 48.0f}, {11.0f, 9.5f, 18.0f}, Quat::identity(), {1, 1, 1, 0}, 0.06f);
        windows.addBox({-34.0f, 26.0f, 48.0f}, {11.0f, 9.5f, 18.0f}, Quat::identity(), {1, 1, 1, 0}, 0.06f);
        // 12 Mammoth Gold Kapton Propellant Spheres slung outboard
        for (int ix : {-1, 1}) {
            for (int iz = 0; iz < 6; ++iz) {
                kapton.addSphere({ix * 54.0f, -4.0f, -65.0f + iz * 26.0f}, 9.5f, 14, 18, {1, 1, 1, 0}, 2.4f);
            }
        }
        // Massive Aft Engineering Block & 8 Mammoth Thruster Bells
        ceramic.addBox({0, 0, 118.0f}, {46.0f, 22.0f, 24.0f}, Quat::identity(), {1, 1, 1, 0}, 0.05f);
        for (int ix = -3; ix <= 3; ix += 2) {
            for (int iy : {-1, 1}) {
                Vec3 bo{ix * 11.0f, iy * 10.0f, 142.0f};
                dark.addCylinder(bo, bo + Vec3{0, 0, 18.0f}, 4.8f, 7.6f, 16, false);
                lights.addCylinder(bo + Vec3{0, 0, 1.5f}, bo + Vec3{0, 0, 6.0f}, 4.2f, 3.2f, 12, true, {0.42f, 0.80f, 1.0f, 1.0f});
            }
        }
        radiator.addBox({ 68.0f, 16.0f, 98.0f}, {26.0f, 0.8f, 32.0f});
        radiator.addBox({-68.0f, 16.0f, 98.0f}, {26.0f, 0.8f, 32.0f});
        solar.addBox({0, 44.0f, -35.0f}, {54.0f, 0.6f, 24.0f});

        dst.parts.push_back(ceramic.upload(MaterialId::CeramicHull, {0.90f, 0.92f, 0.95f}));
        dst.parts.push_back(kapton.upload(MaterialId::KaptonGold, {1.0f, 0.94f, 0.82f}, 0.9f, 1.0f, 1.45f));
        dst.parts.push_back(truss.upload(MaterialId::TitaniumTruss, {0.80f, 0.83f, 0.87f}));
        dst.parts.push_back(dark.upload(MaterialId::DarkComposite));
        dst.parts.push_back(windows.upload(MaterialId::StationWindows, {0.94f, 0.95f, 0.97f}, 1.0f, 1.0f, 1.0f, {0, 0, 0}, 3.2f));
        dst.parts.push_back(solar.upload(MaterialId::SolarPanel));
        dst.parts.push_back(radiator.upload(MaterialId::RadiatorFin, {1, 1, 1}, 1.0f, 1.0f, 1.0f, {0, 0, 0}, 0.50f, 1.0f, false, true));
        dst.parts.push_back(lights.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {0.48f, 0.84f, 1.0f}, 6.0f));
    }

    // Kestrel Array Brutalist Autonomous Capital (K-06 Synapse / K-07 Bastion / K-08 Anvil / K-09 Monolith — Doc 13!)
    void buildKestrelCapital(MeshBundle& dst) {
        RawMeshBuilder obsidian, truss, copper, coreEye;
        // Asymmetric brutalist unpolished raw titanium/obsidian armor slabs bolted to exposed lattice girders!
        truss.addTrussSegment({0, 0, -48.0f}, {0, 0, 48.0f}, 16.0f, 14.0f, 1.15f, 9);
        obsidian.addBox({-9.5f,  4.0f, -18.0f}, {5.2f, 8.8f, 24.0f}, Quat::fromEuler(0.04f, 0.06f, 0.12f));
        obsidian.addBox({ 10.5f, -3.5f,   8.0f}, {6.0f, 9.5f, 28.0f}, Quat::fromEuler(-0.05f, -0.04f, -0.10f));
        obsidian.addBox({ 0.0f,  11.5f,  14.0f}, {12.0f, 3.8f, 18.0f}, Quat::identity());
        // Exposed forward kinetic grapple claws / rail arms
        truss.addCylinder({-8.5f, 0, -44.0f}, {-13.5f, 3.0f, -68.0f}, 1.6f, 0.7f, 6);
        truss.addCylinder({ 8.5f, 0, -44.0f}, { 13.5f,-3.0f, -68.0f}, 1.6f, 0.7f, 6);
        // Superconducting copper-niobium external busbars!
        copper.addCylinder({-6.0f, 8.5f, -38.0f}, {-6.0f, 8.5f, 42.0f}, 0.85f, 0.85f, 8);
        copper.addCylinder({ 6.0f,-8.5f, -38.0f}, { 6.0f,-8.5f, 42.0f}, 0.85f, 0.85f, 8);
        // Dull amber-red Directive 04-OMEGA heuristic optical core!
        coreEye.addSphere({0, 0, -36.0f}, 4.6f, 14, 18, {1.0f, 0.24f, 0.06f, 1.0f});
        coreEye.addTorus({0, 0, -24.0f}, {0, 0, 1}, 12.5f, 0.85f, 20, 8, {1.0f, 0.26f, 0.06f, 1.0f});

        dst.parts.push_back(obsidian.upload(MaterialId::DarkComposite, {0.36f, 0.36f, 0.38f}, 0.85f, 1.0f, 1.2f));
        dst.parts.push_back(truss.upload(MaterialId::TitaniumTruss, {0.54f, 0.56f, 0.58f}));
        dst.parts.push_back(copper.upload(MaterialId::KaptonGold, {0.92f, 0.52f, 0.26f}, 0.45f, 1.0f, 0.9f));
        dst.parts.push_back(coreEye.upload(MaterialId::DarkComposite, {0.1f, 0.05f, 0.05f}, 0.2f, 0.1f, 0.1f, {1.0f, 0.24f, 0.06f}, 7.0f));
    }

    // KH-1 / KH-2 Kestrel Hive Fabricator Megastructure (Doc 13 §4 & Concept Art 09!)
    void buildKestrelHive(MeshBundle& dst) {
        RawMeshBuilder obsidian, truss, copper, coreEye;
        float R = 280.0f;
        truss.addTorus({0, 0, 0}, {0, 1, 0}, R, 22.0f, 36, 8);
        truss.addTorus({0, 0, 0}, {1, 0, 0}, R * 0.78f, 18.0f, 32, 8);
        for (int i = 0; i < 12; ++i) {
            float a = (static_cast<float>(i) / 12.0f) * TAUf;
            Vec3 p{std::cos(a) * R, 0.0f, std::sin(a) * R};
            obsidian.addBox(p, {24.0f, 52.0f, 24.0f}, Quat::fromAxisAngle({0, 1, 0}, a));
            copper.addCylinder(p, {0, 0, 0}, 3.2f, 2.5f, 8);
        }
        coreEye.addSphere({0, 0, 0}, 58.0f, 20, 28, {1.0f, 0.22f, 0.05f, 1.0f});
        coreEye.addTorus({0, 0, 0}, {0, 1, 0}, R - 34.0f, 4.5f, 36, 8, {1.0f, 0.28f, 0.08f, 1.0f});

        dst.parts.push_back(obsidian.upload(MaterialId::DarkComposite, {0.34f, 0.34f, 0.36f}));
        dst.parts.push_back(truss.upload(MaterialId::TitaniumTruss, {0.58f, 0.58f, 0.60f}));
        dst.parts.push_back(copper.upload(MaterialId::KaptonGold, {0.95f, 0.54f, 0.24f}, 0.5f, 1.0f, 1.0f));
        dst.parts.push_back(coreEye.upload(MaterialId::DarkComposite, {0.1f, 0.05f, 0.05f}, 0.2f, 0.1f, 0.1f, {1.0f, 0.24f, 0.05f}, 7.5f));
    }

    // Player Sovereign Modular Station HQ (Doc 15 & Doc 20 §4: Docking Ring + Habitat + CIC Admin Spire + MOD-18!)
    void buildPlayerModularStation(MeshBundle& dst) {
        RawMeshBuilder ceramic, truss, windows, kapton, solar, hazard, emeraldLights;
        // Central SSI Octagonal Spine
        truss.addTrussSegment({-160, 0, 0}, {160, 0, 0}, 20.0f, 20.0f, 1.2f, 10);
        // MOD-01 UDC-4 Docking Ring & MOD-03 Centrifuge Habitat
        windows.addTorus({-70, 0, 0}, {1, 0, 0}, 68.0f, 10.0f, 36, 12, {1, 1, 1, 0}, 10.0f, 2.0f);
        hazard.addTorus({-164, 0, 0}, {1, 0, 0}, 18.0f, 2.5f, 24, 8);
        // MOD-06 Armored CIC / Administration Sovereignty Spire!
        ceramic.addBox({0, 48, 0}, {24, 34, 24});
        windows.addBox({0, 74, 0}, {18, 12, 18});
        // MOD-18 Research & Ship Modding Lab Teardown Bay
        ceramic.addBox({85, 0, 0}, {34, 22, 26});
        kapton.addSphere({85, -34, 0}, 14.0f, 14, 18);
        // MOD-11 Solar & Radiator Wings
        solar.addBox({0, -76, 0}, {85, 32, 1.2f});
        // Sovereign Emerald Empire Navigation Beacons!
        emeraldLights.addSphere({0, 92, 0}, 3.6f, 10, 10, {0.22f, 0.96f, 0.56f, 1.0f});
        emeraldLights.addSphere({164, 0, 0}, 3.2f, 10, 10, {0.22f, 0.96f, 0.56f, 1.0f});
        emeraldLights.addSphere({-164, 0, 0}, 3.2f, 10, 10, {0.22f, 0.96f, 0.56f, 1.0f});

        dst.parts.push_back(ceramic.upload(MaterialId::CeramicHull, {0.92f, 0.94f, 0.96f}));
        dst.parts.push_back(truss.upload(MaterialId::TitaniumTruss, {0.82f, 0.86f, 0.88f}));
        dst.parts.push_back(windows.upload(MaterialId::StationWindows, {0.92f, 0.96f, 0.94f}, 1.0f, 1.0f, 1.0f, {0, 0, 0}, 3.2f));
        dst.parts.push_back(kapton.upload(MaterialId::KaptonGold, {1.0f, 0.94f, 0.82f}, 0.9f, 1.0f, 1.4f));
        dst.parts.push_back(solar.upload(MaterialId::SolarPanel));
        dst.parts.push_back(hazard.upload(MaterialId::HazardCollar));
        dst.parts.push_back(emeraldLights.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {0.22f, 0.96f, 0.56f}, 6.5f));
    }
};

} // namespace meridian
