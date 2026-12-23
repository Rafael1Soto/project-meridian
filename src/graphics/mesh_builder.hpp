#pragma once

#include "../core/math_types.hpp"
#include "../core/noise.hpp"
#include "../sim/surface.hpp"
#include "../sim/world.hpp"
#include "gl_loader.hpp"
#include "proc_textures.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <utility>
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
    int mfdSlot = -1;     // 0..5 for cockpit MFDs & concourse Split-Flap board
    int animGroup = 0;    // 0=static, 1=centrifuge ring A, 2=centrifuge ring B
    int materialFlags = 0;// bit 0=isTerrain, bit 1=isGlass, bit 2=isSpacesuit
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

    void addTriFlat(const Vec3& p0, const Vec3& p1, const Vec3& p2,
                    const Vec2& uv0, const Vec2& uv1, const Vec2& uv2,
                    const Vec4& col = {1, 1, 1, 0}) {
        Vec3 n = (p1 - p0).cross(p2 - p0).normalized();
        if (n.lengthSq() < 1e-6f) return;
        Vec3 t = (p1 - p0).normalized();
        Vec4 tang = (t.lengthSq() > 1e-6f) ? Vec4{t.x, t.y, t.z, 1.0f} : computeTangentForNormal(n);
        uint32_t base = static_cast<uint32_t>(verts.size());
        verts.push_back({p0, n, uv0, tang, col});
        verts.push_back({p1, n, uv1, tang, col});
        verts.push_back({p2, n, uv2, tang, col});
        indices.push_back(base);
        indices.push_back(base + 1);
        indices.push_back(base + 2);
    }

    void addQuad(const Vec3& p0, const Vec3& p1, const Vec3& p2, const Vec3& p3,
                 const Vec2& uv0, const Vec2& uv1, const Vec2& uv2, const Vec2& uv3,
                 const Vec4& col = {1, 1, 1, 0}) {
        Vec3 n = (p1 - p0).cross(p2 - p0).normalized();
        if (n.lengthSq() < 1e-6f) return;
        Vec3 t = (p1 - p0).normalized();
        Vec4 tang = (t.lengthSq() > 1e-6f) ? Vec4{t.x, t.y, t.z, 1.0f} : computeTangentForNormal(n);
        uint32_t base = static_cast<uint32_t>(verts.size());
        verts.push_back({p0, n, uv0, tang, col});
        verts.push_back({p1, n, uv1, tang, col});
        verts.push_back({p2, n, uv2, tang, col});
        verts.push_back({p3, n, uv3, tang, col});
        indices.push_back(base + 0); indices.push_back(base + 1); indices.push_back(base + 2);
        indices.push_back(base + 0); indices.push_back(base + 2); indices.push_back(base + 3);
    }

    // Standard oriented box with world-proportional UVs
    void addBox(const Vec3& center, const Vec3& halfSize, const Quat& rot = Quat::identity(),
                const Vec4& col = {1, 1, 1, 0}, float uvDensity = 0.25f) {
        Vec3 hx = rot.rotate({halfSize.x, 0, 0});
        Vec3 hy = rot.rotate({0, halfSize.y, 0});
        Vec3 hz = rot.rotate({0, 0, halfSize.z});

        auto face = [&](const Vec3& dir, const Vec3& uAxis, const Vec3& vAxis, float uLen, float vLen) {
            Vec3 fc = center + dir;
            float su = uLen * uvDensity;
            float sv = vLen * uvDensity;
            addQuad(fc - uAxis - vAxis, fc + uAxis - vAxis, fc + uAxis + vAxis, fc - uAxis + vAxis,
                    {0, 0}, {su, 0}, {su, sv}, {0, sv}, col);
        };
        float wx = halfSize.x * 2.0f, wy = halfSize.y * 2.0f, wz = halfSize.z * 2.0f;
        face( hz,  hx,  hy, wx, wy);
        face(-hz, -hx,  hy, wx, wy);
        face( hx, -hz,  hy, wz, wy);
        face(-hx,  hz,  hy, wz, wy);
        face( hy,  hx, -hz, wx, wz);
        face(-hy,  hx,  hz, wx, wz);
    }

    // True 26-face Chamfered Hard-Surface CAD Box (6 flat faces + 12 edge chamfers + 8 corner facets!)
    void addChamferedBox(const Vec3& center, const Vec3& h, float bevel, const Quat& rot = Quat::identity(),
                         const Vec4& col = {1, 1, 1, 0}, float uvDensity = 0.25f) {
        float b = std::min({bevel, h.x * 0.42f, h.y * 0.42f, h.z * 0.42f});
        if (b < 0.002f) {
            addBox(center, h, rot, col, uvDensity);
            return;
        }
        float ix = h.x - b, iy = h.y - b, iz = h.z - b;
        auto xform = [&](float x, float y, float z) { return center + rot.rotate({x, y, z}); };

        // Outward-facing quad helper (enforces correct winding against desired outward normal)
        auto outQuad = [&](const Vec3& p0, const Vec3& p1, const Vec3& p2, const Vec3& p3, const Vec3& outDir) {
            Vec3 n = (p1 - p0).cross(p2 - p0);
            float lu = (p1 - p0).length() * uvDensity;
            float lv = (p3 - p0).length() * uvDensity;
            if (n.dot(outDir) >= 0.0f) {
                addQuad(p0, p1, p2, p3, {0, 0}, {lu, 0}, {lu, lv}, {0, lv}, col);
            } else {
                addQuad(p0, p3, p2, p1, {0, 0}, {0, lv}, {lu, lv}, {lu, 0}, col);
            }
        };
        auto outTri = [&](const Vec3& p0, const Vec3& p1, const Vec3& p2, const Vec3& outDir) {
            Vec3 n = (p1 - p0).cross(p2 - p0);
            if (n.dot(outDir) >= 0.0f) addTriFlat(p0, p1, p2, {0, 0}, {0.15f, 0}, {0.07f, 0.15f}, col);
            else addTriFlat(p0, p2, p1, {0, 0}, {0.07f, 0.15f}, {0.15f, 0}, col);
        };

        // 6 Inner Flat Faces
        outQuad(xform(-ix, -iy,  h.z), xform( ix, -iy,  h.z), xform( ix,  iy,  h.z), xform(-ix,  iy,  h.z), rot.rotate({ 0,  0,  1}));
        outQuad(xform( ix, -iy, -h.z), xform(-ix, -iy, -h.z), xform(-ix,  iy, -h.z), xform( ix,  iy, -h.z), rot.rotate({ 0,  0, -1}));
        outQuad(xform( h.x, -iy,  iz), xform( h.x, -iy, -iz), xform( h.x,  iy, -iz), xform( h.x,  iy,  iz), rot.rotate({ 1,  0,  0}));
        outQuad(xform(-h.x, -iy, -iz), xform(-h.x, -iy,  iz), xform(-h.x,  iy,  iz), xform(-h.x,  iy, -iz), rot.rotate({-1,  0,  0}));
        outQuad(xform(-ix,  h.y,  iz), xform( ix,  h.y,  iz), xform( ix,  h.y, -iz), xform(-ix,  h.y, -iz), rot.rotate({ 0,  1,  0}));
        outQuad(xform(-ix, -h.y, -iz), xform( ix, -h.y, -iz), xform( ix, -h.y,  iz), xform(-ix, -h.y,  iz), rot.rotate({ 0, -1,  0}));

        // 12 Edge Chamfers
        for (float sx : {-1.0f, 1.0f}) {
            for (float sy : {-1.0f, 1.0f}) {
                // Edges along Z
                outQuad(xform(sx * h.x, sy * iy, -iz), xform(sx * h.x, sy * iy,  iz),
                        xform(sx * ix,  sy * h.y,  iz), xform(sx * ix,  sy * h.y, -iz), rot.rotate({sx, sy, 0}));
                // Edges along Y
                outQuad(xform(sx * h.x, -iy, sy * iz), xform(sx * h.x,  iy, sy * iz),
                        xform(sx * ix,   iy, sy * h.z), xform(sx * ix,  -iy, sy * h.z), rot.rotate({sx, 0, sy}));
                // Edges along X
                outQuad(xform(-ix, sx * h.y, sy * iz), xform( ix, sx * h.y, sy * iz),
                        xform( ix, sx * iy,  sy * h.z), xform(-ix, sx * iy,  sy * h.z), rot.rotate({0, sx, sy}));
            }
        }
        // 8 Corner Triangles
        for (float sx : {-1.0f, 1.0f}) {
            for (float sy : {-1.0f, 1.0f}) {
                for (float sz : {-1.0f, 1.0f}) {
                    outTri(xform(sx * h.x, sy * iy,  sz * iz),
                           xform(sx * ix,  sy * h.y, sz * iz),
                           xform(sx * ix,  sy * iy,  sz * h.z), rot.rotate({sx, sy, sz}));
                }
            }
        }
    }

    // 8-Sided Chamfered Octagonal Aerospace Hull Loft (along Z from zBack to zFront)
    void addOctagonalHull(const Vec3& center, float zBack, float zFront,
                          float wBack, float hBack, float wFront, float hFront,
                          float bevelFrac = 0.28f, const Vec4& col = {1, 1, 1, 0}, float uvDensity = 0.22f) {
        auto makeRing = [&](float w, float h, float z) {
            float bw = w * bevelFrac;
            float bh = h * bevelFrac;
            std::array<Vec3, 8> r = {{
                center + Vec3{-w + bw, -h,      z},
                center + Vec3{ w - bw, -h,      z},
                center + Vec3{ w,      -h + bh, z},
                center + Vec3{ w,       h - bh, z},
                center + Vec3{ w - bw,  h,      z},
                center + Vec3{-w + bw,  h,      z},
                center + Vec3{-w,       h - bh, z},
                center + Vec3{-w,      -h + bh, z}
            }};
            return r;
        };
        auto rb = makeRing(wBack, hBack, zBack);
        auto rf = makeRing(wFront, hFront, zFront);
        Vec3 cBack = center + Vec3{0, 0, zBack};
        Vec3 cFront = center + Vec3{0, 0, zFront};
        bool zFwd = (zFront > zBack);
        float len = std::fabs(zFront - zBack);

        for (int i = 0; i < 8; ++i) {
            int n = (i + 1) % 8;
            Vec3 mid = (rb[i] + rb[n] + rf[i] + rf[n]) * 0.25f;
            Vec3 axisMid = (cBack + cFront) * 0.5f;
            Vec3 outDir = (mid - axisMid);
            float su = ((rb[n] - rb[i]).length() + (rf[n] - rf[i]).length()) * 0.5f * uvDensity;
            float sv = len * uvDensity;
            Vec3 wn = (rb[n] - rb[i]).cross(rf[i] - rb[i]);
            if (wn.dot(outDir) >= 0.0f) addQuad(rb[i], rb[n], rf[n], rf[i], {0, 0}, {su, 0}, {su, sv}, {0, sv}, col);
            else addQuad(rb[i], rf[i], rf[n], rb[n], {0, 0}, {0, sv}, {su, sv}, {su, 0}, col);
        }
        // Caps
        Vec3 nB = zFwd ? Vec3{0, 0, -1} : Vec3{0, 0, 1};
        Vec3 nF = -nB;
        for (int i = 0; i < 8; ++i) {
            int n = (i + 1) % 8;
            Vec3 eb = (rb[i] - cBack).cross(rb[n] - cBack);
            if (eb.dot(nB) >= 0.0f) addTriFlat(cBack, rb[i], rb[n], {0.5f, 0.5f}, {0, 0}, {1, 0}, col);
            else addTriFlat(cBack, rb[n], rb[i], {0.5f, 0.5f}, {1, 0}, {0, 0}, col);

            Vec3 ef = (rf[i] - cFront).cross(rf[n] - cFront);
            if (ef.dot(nF) >= 0.0f) addTriFlat(cFront, rf[i], rf[n], {0.5f, 0.5f}, {0, 0}, {1, 0}, col);
            else addTriFlat(cFront, rf[n], rf[i], {0.5f, 0.5f}, {1, 0}, {0, 0}, col);
        }
    }

    // Legacy tapered hull helper routed smoothly into octagonal loft for cleaner silhouettes
    void addTaperedHull(const Vec3& center, float zBack, float zFront,
                        float wBack, float hBack, float wFront, float hFront,
                        const Vec4& col = {1, 1, 1, 0}, float uvDensity = 0.2f) {
        addOctagonalHull(center, zBack, zFront, wBack, hBack, wFront, hFront, 0.24f, col, uvDensity);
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
            addCap(pA, rA, -dir, false);
            addCap(pB, rB,  dir, true);
        }
    }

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

    // Helper: generate subdivided unit icosahedron
    static void makeIcosahedron(int subdiv, std::vector<Vec3>& outPts, std::vector<std::array<int, 3>>& outTris) {
        const float t = (1.0f + std::sqrt(5.0f)) * 0.5f;
        outPts = {
            Vec3{-1, t, 0}.normalized(), Vec3{ 1, t, 0}.normalized(), Vec3{-1,-t, 0}.normalized(), Vec3{ 1,-t, 0}.normalized(),
            Vec3{ 0,-1, t}.normalized(), Vec3{ 0, 1, t}.normalized(), Vec3{ 0,-1,-t}.normalized(), Vec3{ 0, 1,-t}.normalized(),
            Vec3{ t, 0,-1}.normalized(), Vec3{ t, 0, 1}.normalized(), Vec3{-t, 0,-1}.normalized(), Vec3{-t, 0, 1}.normalized()
        };
        outTris = {
            {0,11,5},{0,5,1},{0,1,7},{0,7,10},{0,10,11},
            {1,5,9},{5,11,4},{11,10,2},{10,7,6},{7,1,8},
            {3,9,4},{3,4,2},{3,2,6},{3,6,8},{3,8,9},
            {4,9,5},{2,4,11},{6,2,10},{8,6,7},{9,8,1}
        };
        for (int s = 0; s < subdiv; ++s) {
            std::map<std::pair<int, int>, int> cache;
            auto getMid = [&](int a, int b) -> int {
                auto key = std::make_pair(std::min(a, b), std::max(a, b));
                auto it = cache.find(key);
                if (it != cache.end()) return it->second;
                Vec3 m = (outPts[a] + outPts[b]).normalized();
                int idx = static_cast<int>(outPts.size());
                outPts.push_back(m);
                cache[key] = idx;
                return idx;
            };
            std::vector<std::array<int, 3>> next;
            next.reserve(outTris.size() * 4);
            for (auto tri : outTris) {
                int ab = getMid(tri[0], tri[1]);
                int bc = getMid(tri[1], tri[2]);
                int ca = getMid(tri[2], tri[0]);
                next.push_back({tri[0], ab, ca});
                next.push_back({tri[1], bc, ab});
                next.push_back({tri[2], ca, bc});
                next.push_back({ab, bc, ca});
            }
            outTris.swap(next);
        }
    }

    // True Geodesic Dome Hemisphere + Optional Titanium Strut Frame (Shackleton-4!)
    void addGeodesicDome(const Vec3& center, float radius, int subdiv = 2,
                         const Vec4& col = {1, 1, 1, 0}, float uvTile = 1.6f, RawMeshBuilder* trussOut = nullptr) {
        std::vector<Vec3> pts;
        std::vector<std::array<int, 3>> tris;
        makeIcosahedron(subdiv, pts, tris);

        std::map<std::pair<int, int>, bool> drawnEdges;
        for (auto tri : tris) {
            Vec3 a = pts[tri[0]], b = pts[tri[1]], c = pts[tri[2]];
            if (a.y < -0.18f && b.y < -0.18f && c.y < -0.18f) continue;
            // Clamp lower skirt cleanly onto ground plane
            auto lift = [&](const Vec3& v) { return center + Vec3{v.x, std::max(-0.08f, v.y), v.z} * radius; };
            Vec3 pa = lift(a), pb = lift(b), pc = lift(c);
            Vec3 n = (pb - pa).cross(pc - pa);
            if (n.dot((a + b + c)) < 0.0f) { std::swap(pb, pc); std::swap(b, c); }
            Vec2 uva{std::atan2(a.z, a.x) / TAUf * uvTile, a.y * uvTile};
            Vec2 uvb{std::atan2(b.z, b.x) / TAUf * uvTile, b.y * uvTile};
            Vec2 uvc{std::atan2(c.z, c.x) / TAUf * uvTile, c.y * uvTile};
            addTriFlat(pa, pb, pc, uva, uvb, uvc, col);

            if (trussOut) {
                int ids[3] = {tri[0], tri[1], tri[2]};
                Vec3 p3[3] = {pa, pb, pc};
                for (int e = 0; e < 3; ++e) {
                    int i0 = ids[e], i1 = ids[(e + 1) % 3];
                    auto key = std::make_pair(std::min(i0, i1), std::max(i0, i1));
                    if (!drawnEdges[key]) {
                        drawnEdges[key] = true;
                        trussOut->addCylinder(p3[e], p3[(e + 1) % 3], radius * 0.015f, radius * 0.015f, 5, false);
                    }
                }
            }
        }
    }

    // Jagged Voronoi-Fractured Angular Basalt Boulder / Asteroid Rock
    void addAngularRock(const Vec3& center, float radius, int subdiv, uint32_t seed,
                        const Vec4& col = {1, 1, 1, 0}, float uvTile = 1.5f) {
        std::vector<Vec3> pts;
        std::vector<std::array<int, 3>> tris;
        makeIcosahedron(subdiv, pts, tris);

        // Random fracture plane normals for sharp fractured rock facets
        std::array<Vec3, 6> planes;
        std::array<float, 6> planeD;
        for (int i = 0; i < 6; ++i) {
            float th = noise::hashFloat2(i, 1, seed) * TAUf;
            float ph = noise::hashFloat2(i, 2, seed) * 2.0f - 1.0f;
            float rr = std::sqrt(std::max(0.0f, 1.0f - ph * ph));
            planes[i] = Vec3{rr * std::cos(th), ph, rr * std::sin(th)}.normalized();
            planeD[i] = 0.62f + 0.34f * noise::hashFloat2(i, 3, seed);
        }

        Vec3 stretch{
            0.85f + 0.42f * noise::hashFloat2(1, 9, seed),
            0.55f + 0.42f * noise::hashFloat2(2, 9, seed),
            0.85f + 0.42f * noise::hashFloat2(3, 9, seed)
        };

        std::vector<Vec3> disp(pts.size());
        for (size_t i = 0; i < pts.size(); ++i) {
            Vec3 d = pts[i];
            float r = 0.78f + noise::ridged3D(d * 2.4f, 2, seed) * 0.28f + noise::fbm3D(d * 4.2f, 2, seed + 17u) * 0.14f;
            for (int p = 0; p < 6; ++p) {
                float dotP = d.dot(planes[p]);
                if (dotP > planeD[p]) {
                    r *= (planeD[p] / dotP) * 0.92f + 0.08f;
                }
            }
            disp[i] = center + Vec3{d.x * stretch.x, d.y * stretch.y, d.z * stretch.z} * (radius * r);
        }

        for (auto tri : tris) {
            Vec3 a = disp[tri[0]], b = disp[tri[1]], c = disp[tri[2]];
            Vec3 dir = (pts[tri[0]] + pts[tri[1]] + pts[tri[2]]);
            if ((b - a).cross(c - a).dot(dir) < 0.0f) std::swap(b, c);
            Vec3 da = pts[tri[0]], db = pts[tri[1]], dc = pts[tri[2]];
            addTriFlat(a, b, c,
                       {std::atan2(da.z, da.x) / TAUf * uvTile, (da.y * 0.5f + 0.5f) * uvTile},
                       {std::atan2(db.z, db.x) / TAUf * uvTile, (db.y * 0.5f + 0.5f) * uvTile},
                       {std::atan2(dc.z, dc.x) / TAUf * uvTile, (dc.y * 0.5f + 0.5f) * uvTile}, col);
        }
    }

    // Segmented Torus (Centrifuge Habitat Rings, UDC-4 Collars, Cinder-Gate Ring)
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

    // Open Spaceframe Truss Cage (longitudinal chords + cross frames + diagonals)
    void addTrussSegment(const Vec3& pA, const Vec3& pB, float width, float height, float beamR,
                         int bays, const Vec4& col = {1, 1, 1, 0}) {
        Vec3 dir = (pB - pA).normalized();
        Vec3 up = (std::fabs(dir.y) < 0.9f) ? Vec3(0, 1, 0) : Vec3(1, 0, 0);
        Vec3 rx = up.cross(dir).normalized() * (width * 0.5f);
        Vec3 ry = dir.cross(rx.normalized()).normalized() * (height * 0.5f);

        Vec3 corners[4] = {-rx - ry, rx - ry, rx + ry, -rx + ry};
        for (int c = 0; c < 4; ++c) {
            addCylinder(pA + corners[c], pB + corners[c], beamR, beamR, 6, false, col);
        }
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
                    addCylinder(o + corners[c], oNext + corners[n], beamR * 0.52f, beamR * 0.52f, 5, false, col);
                }
            }
        }
    }

    MeshPart upload(MaterialId mat, Vec3 tint = {1, 1, 1}, float rough = 1.0f, float metal = 1.0f,
                    float normStr = 1.0f, Vec3 emissive = {0, 0, 0}, float emBoost = 1.0f,
                    float uvScale = 1.0f, bool isInterior = false, bool isRadiator = false,
                    int mfdSlot = -1, int animGroup = 0, int materialFlags = 0) const {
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
        part.materialFlags = materialFlags;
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

// Complete Photorealistic NASA-Punk 3D Asset Repository
class MeshLibrary {
public:
    MeshBundle shipCalypso;
    MeshBundle shipBroadsword;
    MeshBundle shipBoreas;
    MeshBundle shipPebble;
    MeshBundle shipTrencher;
    MeshBundle shipJackal;
    MeshBundle shipMantis;
    MeshBundle shipHeliosYacht;
    MeshBundle shipCapitalXL;
    MeshBundle shipFlagshipXXL;
    MeshBundle shipKestrelCapital;

    MeshBundle stationPortVesper;
    MeshBundle stationCinderGate;
    MeshBundle stationFoundry09;
    MeshBundle stationKestrelHive;
    MeshBundle stationPlayerModular;
    MeshBundle derelictIndomitable;
    MeshBundle commsRelayBuoy;

    MeshBundle walkableCockpitAndInterior;
    MeshBundle evaHelmetFrame;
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
        buildFreighter(shipBoreas, 1.0f, {0.78f, 0.76f, 0.72f});
        buildFreighter(shipTrencher, 1.85f, {0.84f, 0.72f, 0.36f});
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
        buildCommsRelayBuoy(commsRelayBuoy);
        buildWalkableShipInterior(walkableCockpitAndInterior);
        buildEvaHelmetFrame(evaHelmetFrame);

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
            b.addCylinder({0, 0, 0}, {0, 0, 1.0f}, 0.24f, 0.92f, 20, false, {1, 1, 1, 1}, 4.0f);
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
    // MMC-100 Calypso & ALO-62 Broadsword Corvette (Octagonal CAD Hull, Kapton Bands, GlassCanopy!)
    void buildHeroCorvetteOrCalypso(MeshBundle& dst, bool isCorvette) {
        float sc = isCorvette ? 1.55f : 1.0f;
        Vec3 hullTint = isCorvette ? Vec3{0.84f, 0.87f, 0.90f} : Vec3{0.96f, 0.95f, 0.93f};

        RawMeshBuilder ceramic, kapton, truss, hazard, dark, glass, radiator, lights;

        ceramic.addOctagonalHull({0, 0.0f, 0}, -1.5f * sc, -11.5f * sc, 3.6f * sc, 2.4f * sc, 1.85f * sc, 1.25f * sc, 0.28f, {1, 1, 1, 0}, 0.22f);
        ceramic.addOctagonalHull({0, 1.55f * sc, 0}, -1.8f * sc, -8.8f * sc, 2.6f * sc, 1.15f * sc, 1.35f * sc, 0.65f * sc, 0.30f, {1, 1, 1, 0}, 0.25f);
        ceramic.addChamferedBox({ 3.7f * sc, -0.2f * sc, -2.5f * sc}, {1.2f * sc, 1.65f * sc, 2.3f * sc}, 0.32f * sc, Quat::identity(), {1, 1, 1, 0}, 0.22f);
        ceramic.addChamferedBox({-3.7f * sc, -0.2f * sc, -2.5f * sc}, {1.2f * sc, 1.65f * sc, 2.3f * sc}, 0.32f * sc, Quat::identity(), {1, 1, 1, 0}, 0.22f);

        // Aft propulsion bulkhead & chamfered quad engine nacelles
        ceramic.addChamferedBox({ 0.0f, 0.0f, 8.6f * sc}, {3.1f * sc, 2.3f * sc, 3.4f * sc}, 0.42f * sc, Quat::identity(), {1, 1, 1, 0}, 0.22f);
        for (float sx : {-1.0f, 1.0f}) {
            for (float sy : {-1.0f, 1.0f}) {
                ceramic.addChamferedBox({sx * 3.8f * sc, sy * 1.65f * sc, 9.2f * sc}, {1.45f * sc, 1.25f * sc, 3.1f * sc}, 0.34f * sc, Quat::identity(), {1, 1, 1, 0}, 0.25f);
                dark.addChamferedBox({sx * 4.95f * sc, sy * 2.15f * sc, 8.8f * sc}, {0.35f * sc, 0.35f * sc, 0.65f * sc}, 0.09f * sc);
                dark.addChamferedBox({sx * 2.05f * sc, sy * 0.95f * sc, -10.8f * sc}, {0.26f * sc, 0.26f * sc, 0.45f * sc}, 0.07f * sc);
            }
        }

        // Nose bumper + reflective multi-pane GlassCanopy + warm flight deck strip behind glass
        dark.addOctagonalHull({0, -0.05f * sc, 0}, -11.3f * sc, -13.1f * sc, 1.85f * sc, 1.22f * sc, 1.25f * sc, 0.85f * sc, 0.28f, {1, 1, 1, 0}, 0.35f);
        glass.addChamferedBox({0, 1.85f * sc, -8.85f * sc}, {1.26f * sc, 0.42f * sc, 0.56f * sc}, 0.08f * sc, Quat::fromEuler(0.32f, 0, 0));
        truss.addBox({ 0.42f * sc, 1.88f * sc, -8.98f * sc}, {0.035f * sc, 0.42f * sc, 0.06f * sc}, Quat::fromEuler(0.32f, 0, 0));
        truss.addBox({-0.42f * sc, 1.88f * sc, -8.98f * sc}, {0.035f * sc, 0.42f * sc, 0.06f * sc}, Quat::fromEuler(0.32f, 0, 0));
        lights.addBox({0, 1.80f * sc, -8.68f * sc}, {1.05f * sc, 0.20f * sc, 0.10f * sc}, Quat::fromEuler(0.32f, 0, 0), {1.0f, 0.72f, 0.32f, 1.0f});

        // Exposed Titanium spaceframe + umbilical pipes + antenna masts
        truss.addTrussSegment({0, 0, -1.5f * sc}, {0, 0, 5.4f * sc}, 6.8f * sc, 4.4f * sc, 0.22f * sc, 4);
        truss.addCylinder({0.9f * sc, 2.4f * sc, 6.5f * sc}, {0.9f * sc, 5.6f * sc, 6.5f * sc}, 0.08f * sc, 0.04f * sc, 6);
        truss.addCylinder({-1.1f * sc, 2.4f * sc, 6.8f * sc}, {-1.1f * sc, 4.8f * sc, 6.8f * sc}, 0.07f * sc, 0.03f * sc, 6);
        truss.addCylinder({ 4.3f * sc, -0.5f * sc, -4.5f * sc}, { 3.3f * sc, -0.5f * sc, -6.5f * sc}, 0.22f * sc, 0.22f * sc, 10);
        truss.addCylinder({-4.3f * sc, -0.5f * sc, -4.5f * sc}, {-3.3f * sc, -0.5f * sc, -6.5f * sc}, 0.22f * sc, 0.22f * sc, 10);

        // 8 Faceted Gold Kapton MLI Cryogenic Propellant Spheres with Titanium equatorial retention bands!
        float sphereR = 1.48f * sc;
        for (int row = 0; row < 2; ++row) {
            for (int col = 0; col < 2; ++col) {
                for (int layer = 0; layer < 2; ++layer) {
                    Vec3 p{(col == 0 ? -1.55f : 1.55f) * sc, (layer == 0 ? -1.02f : 1.02f) * sc, (row == 0 ? 0.45f : 3.55f) * sc};
                    kapton.addSphere(p, sphereR, 18, 28, {1, 1, 1, 0}, 2.4f);
                    truss.addTorus(p, {0, 0, 1}, sphereR * 1.02f, 0.06f * sc, 22, 6);
                }
            }
        }

        // Lateral UDC-4 Universal Docking Collars
        for (int side : {-1, 1}) {
            Vec3 cCenter{side * 4.85f * sc, -0.15f * sc, -2.5f * sc};
            hazard.addTorus(cCenter, {static_cast<float>(side), 0, 0}, 1.85f * sc, 0.34f * sc, 26, 10, {1, 1, 1, 0}, 4.0f, 1.0f);
            dark.addCylinder(cCenter - Vec3{side * 0.25f * sc, 0, 0}, cCenter + Vec3{side * 0.28f * sc, 0, 0}, 1.55f * sc, 1.45f * sc, 20);
            truss.addTorus(cCenter + Vec3{side * 0.15f * sc, 0, 0}, {static_cast<float>(side), 0, 0}, 1.05f * sc, 0.16f * sc, 18, 8);
        }

        // Dorsal Twin Autocannon Turret + Ventral Chin Turret + Broadsword Spinal Railgun
        dark.addCylinder({0, 2.7f * sc, -4.4f * sc}, {0, 3.4f * sc, -4.4f * sc}, 1.05f * sc, 0.85f * sc, 14);
        dark.addChamferedBox({0, 3.55f * sc, -4.4f * sc}, {0.95f * sc, 0.48f * sc, 1.15f * sc}, 0.14f * sc);
        truss.addCylinder({ 0.35f * sc, 3.62f * sc, -5.2f * sc}, { 0.35f * sc, 3.62f * sc, -8.4f * sc}, 0.11f * sc, 0.08f * sc, 8);
        truss.addCylinder({-0.35f * sc, 3.62f * sc, -5.2f * sc}, {-0.35f * sc, 3.62f * sc, -8.4f * sc}, 0.11f * sc, 0.08f * sc, 8);
        dark.addChamferedBox({0, -2.2f * sc, -8.2f * sc}, {0.65f * sc, 0.45f * sc, 1.1f * sc}, 0.12f * sc);
        truss.addCylinder({ 0.24f * sc, -2.3f * sc, -9.0f * sc}, { 0.24f * sc, -2.3f * sc, -12.4f * sc}, 0.10f * sc, 0.07f * sc, 8);
        truss.addCylinder({-0.24f * sc, -2.3f * sc, -9.0f * sc}, {-0.24f * sc, -2.3f * sc, -12.4f * sc}, 0.10f * sc, 0.07f * sc, 8);
        if (isCorvette) {
            truss.addChamferedBox({0, -0.55f * sc, -14.8f * sc}, {0.42f * sc, 0.42f * sc, 3.2f * sc}, 0.10f * sc);
            dark.addCylinder({0, -0.55f * sc, -13.0f * sc}, {0, -0.55f * sc, -18.5f * sc}, 0.24f * sc, 0.20f * sc, 10);
        }

        // Clustered MPD Engine Bells + Verniers
        Vec3 bellOffsets[4] = {
            { 3.8f * sc,  1.65f * sc, 12.2f * sc}, {-3.8f * sc,  1.65f * sc, 12.2f * sc},
            { 3.8f * sc, -1.65f * sc, 12.2f * sc}, {-3.8f * sc, -1.65f * sc, 12.2f * sc}
        };
        for (const auto& bo : bellOffsets) {
            dark.addCylinder(bo, bo + Vec3{0, 0, 2.2f * sc}, 0.72f * sc, 1.18f * sc, 20, false);
            truss.addTorus(bo + Vec3{0, 0, 1.8f * sc}, {0, 0, 1}, 1.08f * sc, 0.10f * sc, 20, 6);
            lights.addCylinder(bo + Vec3{0, 0, 0.1f * sc}, bo + Vec3{0, 0, 0.8f * sc}, 0.62f * sc, 0.48f * sc, 14, true, {0.48f, 0.78f, 1.0f, 1.0f});
        }
        for (float vy : {-0.75f, 0.75f}) {
            Vec3 vbo{0, vy * sc, 11.9f * sc};
            dark.addCylinder(vbo, vbo + Vec3{0, 0, 1.4f * sc}, 0.42f * sc, 0.64f * sc, 12, false);
        }

        // Dark charcoal accordion thermal radiator panels
        radiator.addChamferedBox({ 3.8f * sc, 3.15f * sc, 5.2f * sc}, {0.10f * sc, 1.45f * sc, 3.4f * sc}, 0.04f * sc, Quat::fromEuler(0, 0, -0.35f));
        radiator.addChamferedBox({-3.8f * sc, 3.15f * sc, 5.2f * sc}, {0.10f * sc, 1.45f * sc, 3.4f * sc}, 0.04f * sc, Quat::fromEuler(0, 0,  0.35f));
        lights.addSphere({-5.3f * sc, 1.8f * sc, 8.6f * sc}, 0.22f * sc, 8, 8, {1.0f, 0.15f, 0.10f, 1.0f});
        lights.addSphere({ 5.3f * sc, 1.8f * sc, 8.6f * sc}, 0.22f * sc, 8, 8, {0.15f, 1.0f, 0.32f, 1.0f});

        dst.parts.push_back(ceramic.upload(MaterialId::CeramicHull, hullTint, 1.0f, 1.0f, 1.15f));
        dst.parts.push_back(kapton.upload(MaterialId::KaptonGold, {1.0f, 0.95f, 0.85f}, 0.92f, 1.0f, 1.35f));
        dst.parts.push_back(truss.upload(MaterialId::TitaniumTruss, {0.88f, 0.90f, 0.93f}, 1.0f, 1.0f, 1.0f));
        dst.parts.push_back(hazard.upload(MaterialId::HazardCollar));
        dst.parts.push_back(dark.upload(MaterialId::DarkComposite, {0.95f, 0.96f, 0.98f}));
        dst.parts.push_back(glass.upload(MaterialId::GlassCanopy, {0.85f, 0.95f, 1.0f}, 0.06f, 0.12f, 0.15f, {0, 0, 0}, 1.0f, 1.0f, false, false, -1, 0, 2));
        dst.parts.push_back(radiator.upload(MaterialId::RadiatorFin, {1.0f, 1.0f, 1.0f}, 1.0f, 1.0f, 1.1f, {0, 0, 0}, 0.35f, 1.0f, false, true));
        dst.parts.push_back(lights.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.2f, {1.0f, 0.85f, 0.55f}, 4.5f));
    }

    void buildFreighter(MeshBundle& dst, float sc, Vec3 paintTint) {
        RawMeshBuilder ceramic, kapton, truss, cargo, dark, radiator, windows, glass;
        truss.addTrussSegment({0, 0, -22.0f * sc}, {0, 0, 12.0f * sc}, 9.5f * sc, 6.2f * sc, 0.35f * sc, 9);

        for (int ix : {-1, 1}) {
            for (int iz = 0; iz < 2; ++iz) {
                Vec3 p{ix * 2.4f * sc, 0.0f, (-19.2f + iz * 5.2f) * sc};
                kapton.addSphere(p, 2.45f * sc, 16, 24, {1, 1, 1, 0}, 2.4f);
                truss.addTorus(p, {0, 0, 1}, 2.50f * sc, 0.10f * sc, 20, 6);
            }
        }
        Vec3 containerPalette[4] = {{0.76f, 0.42f, 0.18f}, {0.24f, 0.44f, 0.64f}, {0.58f, 0.60f, 0.62f}, {0.78f, 0.62f, 0.16f}};
        int cIdx = 0;
        for (int iz = 0; iz < 5; ++iz) {
            for (int ix = -1; ix <= 1; ++ix) {
                for (int iy = -1; iy <= 1; iy += 2) {
                    Vec3 cc = containerPalette[(cIdx++) % 4];
                    cargo.addChamferedBox({ix * 2.65f * sc, iy * 1.45f * sc, (-10.5f + iz * 4.6f) * sc},
                                          {1.15f * sc, 1.2f * sc, 2.05f * sc}, 0.14f * sc, Quat::identity(), {cc.x, cc.y, cc.z, 0.0f}, 0.25f);
                }
            }
        }
        truss.addChamferedBox({0, 4.1f * sc, -7.0f * sc}, {1.8f * sc, 0.9f * sc, 1.8f * sc}, 0.22f * sc);
        truss.addCylinder({0, 4.8f * sc, -7.0f * sc}, {0, 9.2f * sc, -12.0f * sc}, 0.42f * sc, 0.35f * sc, 8);
        truss.addCylinder({0, 9.2f * sc, -12.0f * sc}, {0, 5.2f * sc, -15.5f * sc}, 0.34f * sc, 0.28f * sc, 8);

        ceramic.addChamferedBox({0, 0.5f * sc, 16.5f * sc}, {5.4f * sc, 4.2f * sc, 5.2f * sc}, 0.68f * sc, Quat::identity(), {1, 1, 1, 0}, 0.16f);
        windows.addChamferedBox({0, 6.4f * sc, 15.2f * sc}, {4.4f * sc, 2.4f * sc, 3.6f * sc}, 0.36f * sc, Quat::identity(), {1, 1, 1, 0}, 0.15f);
        glass.addBox({0, 6.8f * sc, 11.55f * sc}, {3.4f * sc, 0.65f * sc, 0.12f * sc});
        kapton.addCylinder({ 6.6f * sc, -1.5f * sc, 13.0f * sc}, { 6.6f * sc, -1.5f * sc, 19.5f * sc}, 1.55f * sc, 1.55f * sc, 16);
        kapton.addCylinder({-6.6f * sc, -1.5f * sc, 13.0f * sc}, {-6.6f * sc, -1.5f * sc, 19.5f * sc}, 1.55f * sc, 1.55f * sc, 16);

        for (int sx : {-1, 1}) {
            for (int sy : {-1, 1}) {
                dark.addCylinder({sx * 3.1f * sc, sy * 2.0f * sc, 21.5f * sc}, {sx * 3.1f * sc, sy * 2.0f * sc, 25.0f * sc}, 1.15f * sc, 1.85f * sc, 16, false);
                truss.addTorus({sx * 3.1f * sc, sy * 2.0f * sc, 24.4f * sc}, {0, 0, 1}, 1.72f * sc, 0.14f * sc, 18, 6);
            }
        }
        radiator.addChamferedBox({ 7.8f * sc, 0.5f * sc, 16.0f * sc}, {4.2f * sc, 0.14f * sc, 3.4f * sc}, 0.05f * sc);
        radiator.addChamferedBox({-7.8f * sc, 0.5f * sc, 16.0f * sc}, {4.2f * sc, 0.14f * sc, 3.4f * sc}, 0.05f * sc);

        dst.parts.push_back(ceramic.upload(MaterialId::CeramicHull, paintTint));
        dst.parts.push_back(kapton.upload(MaterialId::KaptonGold, {1.0f, 0.94f, 0.84f}, 0.9f, 1.0f, 1.35f));
        dst.parts.push_back(truss.upload(MaterialId::TitaniumTruss, {0.82f, 0.85f, 0.88f}));
        dst.parts.push_back(cargo.upload(MaterialId::CargoContainer));
        dst.parts.push_back(dark.upload(MaterialId::DarkComposite));
        dst.parts.push_back(glass.upload(MaterialId::GlassCanopy, {0.85f, 0.95f, 1.0f}, 0.06f, 0.1f, 0.15f, {0, 0, 0}, 1.0f, 1.0f, false, false, -1, 0, 2));
        dst.parts.push_back(windows.upload(MaterialId::StationWindows, {0.95f, 0.95f, 0.95f}, 1.0f, 1.0f, 1.0f, {0, 0, 0}, 2.4f));
        dst.parts.push_back(radiator.upload(MaterialId::RadiatorFin, {1, 1, 1}, 1.0f, 1.0f, 1.0f, {0, 0, 0}, 0.45f, 1.0f, false, true));
    }

    void buildPebble(MeshBundle& dst) {
        RawMeshBuilder ceramic, kapton, truss, hazard, dark, glass;
        ceramic.addChamferedBox({0, 0, 0}, {3.2f, 2.2f, 5.5f}, 0.55f);
        glass.addChamferedBox({0, 0.8f, -5.4f}, {1.65f, 0.72f, 0.35f}, 0.08f, Quat::fromEuler(0.28f, 0, 0));
        hazard.addChamferedBox({0, -1.6f, -6.5f}, {2.6f, 1.1f, 2.4f}, 0.25f);
        truss.addCylinder({0, -1.8f, -8.5f}, {0, -1.8f, -13.5f}, 0.55f, 0.25f, 12);
        for (int sx : {-1, 1}) {
            for (int sz : {-1, 1}) {
                kapton.addCylinder({sx * 4.4f, 0.0f, sz * 2.5f - 1.5f}, {sx * 4.4f, 0.0f, sz * 2.5f + 1.5f}, 1.3f, 1.3f, 14);
            }
        }
        dark.addCylinder({ 2.2f, 0.0f, 5.5f}, { 2.2f, 0.0f, 8.2f}, 0.7f, 1.15f, 14, false);
        dark.addCylinder({-2.2f, 0.0f, 5.5f}, {-2.2f, 0.0f, 8.2f}, 0.7f, 1.15f, 14, false);
        dst.parts.push_back(ceramic.upload(MaterialId::PaintedAlloy, {0.90f, 0.72f, 0.20f}));
        dst.parts.push_back(kapton.upload(MaterialId::KaptonGold));
        dst.parts.push_back(truss.upload(MaterialId::TitaniumTruss));
        dst.parts.push_back(hazard.upload(MaterialId::HazardCollar));
        dst.parts.push_back(dark.upload(MaterialId::DarkComposite));
        dst.parts.push_back(glass.upload(MaterialId::GlassCanopy, {0.85f, 0.95f, 1.0f}, 0.06f, 0.1f, 0.15f, {0, 0, 0}, 1.0f, 1.0f, false, false, -1, 0, 2));
    }

    void buildFighter(MeshBundle& dst, bool isKestrel) {
        RawMeshBuilder hull, truss, dark, glass, glow;
        if (isKestrel) {
            dark.addOctagonalHull({0, 0, 0}, 3.5f, -7.5f, 2.2f, 1.2f, 0.45f, 0.35f, 0.22f);
            dark.addChamferedBox({ 3.8f, -0.3f, -2.5f}, {0.45f, 0.85f, 5.2f}, 0.14f, Quat::fromEuler(0, 0.25f, -0.35f));
            dark.addChamferedBox({-3.8f, -0.3f, -2.5f}, {0.45f, 0.85f, 5.2f}, 0.14f, Quat::fromEuler(0, -0.25f, 0.35f));
            truss.addTrussSegment({-3.2f, 0, 0}, {3.2f, 0, 0}, 1.1f, 0.9f, 0.14f, 3);
            glow.addSphere({0, 0.2f, -6.2f}, 0.52f, 12, 14, {1.0f, 0.22f, 0.06f, 1.0f});
            glow.addCylinder({0, 0, 3.4f}, {0, 0, 4.6f}, 0.85f, 0.55f, 14, true, {1.0f, 0.34f, 0.08f, 1.0f});
            dst.parts.push_back(dark.upload(MaterialId::DarkComposite, {0.38f, 0.40f, 0.44f}, 0.7f, 1.2f));
            dst.parts.push_back(truss.upload(MaterialId::TitaniumTruss, {0.55f, 0.50f, 0.46f}));
            dst.parts.push_back(glow.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {1.0f, 0.28f, 0.06f}, 5.5f));
        } else {
            hull.addOctagonalHull({0, 0, 0}, 4.0f, -6.8f, 2.1f, 1.35f, 0.95f, 0.75f, 0.26f);
            truss.addChamferedBox({ 3.2f, 0.0f, 1.0f}, {0.9f, 0.9f, 4.2f}, 0.22f);
            truss.addChamferedBox({-3.6f, -0.2f, 0.6f}, {1.0f, 0.95f, 4.6f}, 0.22f);
            glass.addChamferedBox({0, 0.85f, -4.4f}, {0.75f, 0.32f, 0.65f}, 0.08f, Quat::fromEuler(0.32f, 0, 0));
            dark.addCylinder({ 3.2f, 0.0f, 5.2f}, { 3.2f, 0.0f, 7.2f}, 0.65f, 0.95f, 14, false);
            dark.addCylinder({-3.6f, -0.2f, 5.2f}, {-3.6f, -0.2f, 7.4f}, 0.70f, 1.05f, 14, false);
            glow.addBox({0, 0.76f, -4.25f}, {0.55f, 0.16f, 0.25f}, Quat::identity(), {1.0f, 0.55f, 0.14f, 1.0f});
            dst.parts.push_back(hull.upload(MaterialId::PaintedAlloy, {0.76f, 0.52f, 0.36f}));
            dst.parts.push_back(truss.upload(MaterialId::TitaniumTruss, {0.78f, 0.66f, 0.54f}));
            dst.parts.push_back(dark.upload(MaterialId::DarkComposite));
            dst.parts.push_back(glass.upload(MaterialId::GlassCanopy, {0.95f, 0.90f, 0.80f}, 0.06f, 0.1f, 0.15f, {0, 0, 0}, 1.0f, 1.0f, false, false, -1, 0, 2));
            dst.parts.push_back(glow.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {1.0f, 0.55f, 0.15f}, 3.5f));
        }
    }

    void buildPortVesper(MeshBundle& dst) {
        RawMeshBuilder ceramic, windows, truss, solar, kapton, cargo, hazard, lights;
        RawMeshBuilder centRingA, centRingB;

        truss.addTrussSegment({-230, 0, 0}, {230, 0, 0}, 18.0f, 18.0f, 1.15f, 14);
        truss.addTrussSegment({0, -130, 0}, {0, 145, 0}, 14.0f, 14.0f, 0.95f, 9);

        ceramic.addCylinder({-65, 0, 0}, {65, 0, 0}, 19.0f, 19.0f, 24, true, {1, 1, 1, 0}, 0.2f);
        windows.addCylinder({-155, 0, 0}, {-95, 0, 0}, 24.0f, 24.0f, 28, true, {1, 1, 1, 0}, 0.18f);
        windows.addCylinder({ 105, 0, 0}, { 165, 0, 0}, 22.0f, 22.0f, 28, true, {1, 1, 1, 0}, 0.18f);

        for (int i = -1; i <= 1; i += 2) {
            ceramic.addCylinder({0, 0, i * 18.0f}, {0, 0, i * 48.0f}, 9.5f, 8.0f, 18);
            hazard.addTorus({0, 0, i * 48.0f}, {0, 0, 1}, 8.4f, 1.3f, 24, 8, {1, 1, 1, 0}, 4.0f, 1.0f);
            lights.addSphere({ 10.2f, 0, i * 48.0f}, 1.4f, 8, 8, {0.22f, 1.0f, 0.45f, 1.0f});
            lights.addSphere({-10.2f, 0, i * 48.0f}, 1.4f, 8, 8, {1.0f, 0.65f, 0.18f, 1.0f});
        }

        auto buildCentrifuge = [&](RawMeshBuilder& ring, float xPos, float radius) {
            ring.addTorus({xPos, 0, 0}, {1, 0, 0}, radius, 9.2f, 48, 16, {1, 1, 1, 0}, 12.0f, 2.0f);
            for (int k = 0; k < 4; ++k) {
                float a = k * (PIf * 0.5f);
                Vec3 dir{0, std::cos(a), std::sin(a)};
                ring.addCylinder({xPos, 0, 0}, Vec3{xPos, 0, 0} + dir * radius, 3.6f, 3.6f, 12, false);
                ring.addChamferedBox(Vec3{xPos, 0, 0} + dir * (radius * 0.55f), {5.2f, 5.2f, 5.2f}, 1.0f);
            }
        };
        buildCentrifuge(centRingA, 82.0f, 74.0f);
        buildCentrifuge(centRingB, 118.0f, 74.0f);

        truss.addTrussSegment({-145, 58, -32}, {-35, 58, -32}, 44.0f, 36.0f, 1.0f, 5);
        truss.addTrussSegment({-145, -58, 32}, {-45, -58, 32}, 38.0f, 32.0f, 0.95f, 4);
        lights.addSphere({-92, 54, -26}, 1.8f, 8, 8, {1.0f, 0.72f, 0.30f, 1.0f});

        for (int i = 0; i < 6; ++i) {
            float x = -188.0f + (i % 3) * 19.0f;
            float y = (i < 3 ? 26.0f : -26.0f);
            if (i % 2 == 0) kapton.addSphere({x, y, 22.0f}, 9.5f, 16, 22, {1, 1, 1, 0}, 2.4f);
            else ceramic.addSphere({x, y, 22.0f}, 9.5f, 16, 22, {1, 1, 1, 0}, 2.0f);
            truss.addTorus({x, y, 22.0f}, {0, 1, 0}, 9.7f, 0.45f, 20, 6);
        }

        Vec3 pal[3] = {{0.74f, 0.42f, 0.20f}, {0.26f, 0.45f, 0.62f}, {0.60f, 0.62f, 0.64f}};
        for (int ix = 0; ix < 4; ++ix) {
            for (int iz = 0; iz < 3; ++iz) {
                Vec3 cc = pal[(ix + iz) % 3];
                cargo.addChamferedBox({165.0f + ix * 12.0f, -26.0f, -14.0f + iz * 14.0f}, {5.2f, 5.5f, 6.0f}, 0.6f, Quat::identity(), {cc.x, cc.y, cc.z, 0.0f}, 0.08f);
            }
        }
        for (float sx : {-195.0f, -45.0f, 195.0f}) {
            solar.addBox({sx,  76.0f, 0}, {16.0f, 52.0f, 0.6f}, Quat::fromEuler(0, 0.22f, 0), {1, 1, 1, 0}, 0.06f);
            solar.addBox({sx, -76.0f, 0}, {16.0f, 52.0f, 0.6f}, Quat::fromEuler(0, 0.22f, 0), {1, 1, 1, 0}, 0.06f);
        }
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

    void buildCinderGate(MeshBundle& dst) {
        RawMeshBuilder ceramic, kapton, truss, windows, cherenkov, solar, lights;
        float R = 440.0f;

        kapton.addTorus({0, 0, 0}, {0, 0, 1}, R, 34.0f, 72, 18, {1, 1, 1, 0}, 28.0f, 3.0f);
        truss.addTorus({0, 0,  36.0f}, {0, 0, 1}, R + 42.0f, 10.5f, 72, 10, {1, 1, 1, 0}, 24.0f, 1.5f);
        truss.addTorus({0, 0, -36.0f}, {0, 0, 1}, R + 42.0f, 10.5f, 72, 10, {1, 1, 1, 0}, 24.0f, 1.5f);
        truss.addTorus({0, 0, 0.0f},   {0, 0, 1}, R - 46.0f,  8.5f, 72, 10, {1, 1, 1, 0}, 24.0f, 1.5f);

        for (int i = 0; i < 16; ++i) {
            float a = (static_cast<float>(i) / 16.0f) * TAUf;
            Vec3 radial{std::cos(a), std::sin(a), 0.0f};
            Quat q = Quat::fromAxisAngle({0, 0, 1}, a);
            ceramic.addChamferedBox(radial * R, {56.0f, 22.0f, 52.0f}, 7.0f, q, {1, 1, 1, 0}, 0.04f);
            windows.addChamferedBox(radial * (R + 48.0f), {16.0f, 26.0f, 32.0f}, 3.0f, q, {1, 1, 1, 0}, 0.05f);
            truss.addCylinder(radial * (R + 54.0f), radial * (R + 135.0f), 3.2f, 0.9f, 8);
            lights.addSphere(radial * (R + 138.0f), 3.6f, 6, 6, (i % 4 == 0) ? Vec4{0.2f, 1.0f, 0.45f, 1.0f} : Vec4{1.0f, 0.2f, 0.12f, 1.0f});
        }

        cherenkov.addTorus({0, 0, 0}, {0, 0, 1}, R - 54.0f, 4.8f, 72, 10, {0.22f, 0.68f, 1.0f, 1.0f}, 24.0f, 1.0f);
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

    void buildFoundry09(MeshBundle& dst) {
        RawMeshBuilder truss, hazard, radiator, furnace, windows;
        truss.addTrussSegment({-180, 0, 0}, {180, 0, 0}, 26.0f, 26.0f, 1.6f, 10);
        furnace.addSphere({-75, 0, 0}, 44.0f, 22, 32, {1.0f, 0.28f, 0.06f, 1.0f}, 3.0f);
        furnace.addSphere({ 75, 0, 0}, 44.0f, 22, 32, {1.0f, 0.28f, 0.06f, 1.0f}, 3.0f);
        truss.addTorus({-75, 0, 0}, {0, 1, 0}, 52.0f, 4.5f, 28, 8);
        truss.addTorus({ 75, 0, 0}, {0, 1, 0}, 52.0f, 4.5f, 28, 8);
        hazard.addChamferedBox({0, 32, 0}, {26, 12, 26}, 3.5f);
        windows.addChamferedBox({0, 56, 0}, {22, 14, 22}, 2.8f);
        radiator.addChamferedBox({0, -78, 0}, {130, 38, 1.5f}, 0.4f);
        dst.parts.push_back(truss.upload(MaterialId::TitaniumTruss, {0.72f, 0.74f, 0.76f}));
        dst.parts.push_back(hazard.upload(MaterialId::HazardCollar));
        dst.parts.push_back(windows.upload(MaterialId::StationWindows, {0.88f, 0.84f, 0.72f}, 1.0f, 1.0f, 1.0f, {0, 0, 0}, 2.8f));
        dst.parts.push_back(radiator.upload(MaterialId::RadiatorFin, {1, 1, 1}, 1.0f, 1.0f, 1.0f, {0, 0, 0}, 2.4f, 1.0f, false, true));
        dst.parts.push_back(furnace.upload(MaterialId::RadiatorFin, {0.35f, 0.14f, 0.08f}, 0.6f, 0.5f, 1.2f, {1.0f, 0.30f, 0.06f}, 4.8f));
    }

    void buildDerelict(MeshBundle& dst) {
        RawMeshBuilder ceramic, truss, kapton, beacon;
        ceramic.addOctagonalHull({0, 0, 0}, 18.0f, -34.0f, 12.0f, 7.5f, 5.2f, 4.2f, 0.25f);
        truss.addTrussSegment({0, 0, 14.0f}, {4.0f, -3.0f, 46.0f}, 15.0f, 10.0f, 0.75f, 5);
        truss.addCylinder({-5.0f, 4.0f, 18.0f}, {-9.0f, 9.0f, 38.0f}, 0.6f, 0.4f, 6);
        truss.addCylinder({ 6.0f, -4.0f, 18.0f}, {12.0f, -7.0f, 36.0f}, 0.6f, 0.3f, 6);
        kapton.addSphere({3.5f, 1.0f, 26.0f}, 4.8f, 14, 18);
        beacon.addSphere({0.0f, 8.6f, -8.0f}, 1.4f, 10, 12, {1.0f, 0.62f, 0.10f, 1.0f});
        dst.parts.push_back(ceramic.upload(MaterialId::CeramicHull, {0.42f, 0.43f, 0.45f}, 1.15f, 1.0f, 1.25f));
        dst.parts.push_back(truss.upload(MaterialId::TitaniumTruss, {0.55f, 0.48f, 0.44f}));
        dst.parts.push_back(kapton.upload(MaterialId::KaptonGold, {0.72f, 0.58f, 0.38f}));
        dst.parts.push_back(beacon.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {1.0f, 0.60f, 0.10f}, 6.5f));
    }

    // Physicalized Orbital Comms Relay Buoy (Hackable via EVA [F] or Destructible!)
    void buildCommsRelayBuoy(MeshBundle& dst) {
        RawMeshBuilder ceramic, truss, solar, hazard, beacon;
        ceramic.addOctagonalHull({0, 0, 0}, -8.0f, 8.0f, 4.8f, 4.8f, 4.8f, 4.8f, 0.35f, {1, 1, 1, 0}, 0.25f);
        hazard.addTorus({0, 0, -8.5f}, {0, 0, 1}, 4.2f, 0.72f, 20, 8);
        truss.addTrussSegment({0, 6.0f, 0}, {0, 26.0f, 0}, 3.6f, 3.6f, 0.28f, 4);
        ceramic.addCylinder({0, 12.0f, -6.5f}, {0, 16.5f, -13.5f}, 8.5f, 0.8f, 20); // Parabolic Dish
        solar.addBox({ 18.0f, 0, 0}, {12.5f, 5.2f, 0.25f}, Quat::identity(), {1, 1, 1, 0}, 0.15f);
        solar.addBox({-18.0f, 0, 0}, {12.5f, 5.2f, 0.25f}, Quat::identity(), {1, 1, 1, 0}, 0.15f);
        beacon.addSphere({0, 27.5f, 0}, 2.2f, 10, 12, {0.25f, 0.88f, 1.0f, 1.0f});

        dst.parts.push_back(ceramic.upload(MaterialId::PaintedAlloy, {0.88f, 0.90f, 0.92f}));
        dst.parts.push_back(truss.upload(MaterialId::TitaniumTruss, {0.78f, 0.82f, 0.85f}));
        dst.parts.push_back(solar.upload(MaterialId::SolarPanel));
        dst.parts.push_back(hazard.upload(MaterialId::HazardCollar));
        dst.parts.push_back(beacon.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {0.25f, 0.88f, 1.0f}, 6.5f));
    }

    // 1:1 WALKABLE COCKPIT & P-GRID CORRIDOR (Chamfered bezels, keycaps, valves, clamps, gear pouches!)
    void buildWalkableShipInterior(MeshBundle& dst) {
        RawMeshBuilder cowl, nomex, grating, pipesYellow, pipesBlue, pipesRed, hazard, lights, toggles, frameSteel, pouches;
        std::array<RawMeshBuilder, 5> mfds;

        // Angled chamfered armored canopy struts framing viewport
        cowl.addChamferedBox({-0.96f,  0.34f, -1.02f}, {0.064f, 0.62f, 0.064f}, 0.015f, Quat::fromEuler(0.38f,  0.16f, -0.32f), {1, 1, 1, 0}, 2.2f);
        cowl.addChamferedBox({ 0.96f,  0.34f, -1.02f}, {0.064f, 0.62f, 0.064f}, 0.015f, Quat::fromEuler(0.38f, -0.16f,  0.32f), {1, 1, 1, 0}, 2.2f);
        cowl.addChamferedBox({-1.52f,  0.18f, -0.58f}, {0.072f, 0.66f, 0.082f}, 0.016f, Quat::fromEuler(0.16f,  0.42f, -0.18f), {1, 1, 1, 0}, 2.2f);
        cowl.addChamferedBox({ 1.52f,  0.18f, -0.58f}, {0.072f, 0.66f, 0.082f}, 0.016f, Quat::fromEuler(0.16f, -0.42f,  0.18f), {1, 1, 1, 0}, 2.2f);

        cowl.addChamferedBox({ 0.0f,  0.57f, -0.94f}, {0.92f, 0.065f, 0.16f}, 0.018f, Quat::fromEuler(0.24f, 0, 0), {1, 1, 1, 0}, 2.4f);
        cowl.addChamferedBox({ 0.0f,  0.51f, -0.88f}, {0.38f, 0.055f, 0.10f}, 0.014f, Quat::fromEuler(0.36f, 0, 0), {1, 1, 1, 0}, 2.8f);
        for (int i = -1; i <= 1; ++i) {
            float sx = i * 0.13f;
            hazard.addChamferedBox({sx, 0.495f, -0.825f}, {0.032f, 0.022f, 0.010f}, 0.004f, Quat::fromEuler(0.36f, 0, 0), {1, 1, 1, 0}, 10.0f);
            toggles.addCylinder({sx, 0.495f, -0.82f}, {sx, 0.460f, -0.785f}, 0.007f, 0.005f, 8);
        }

        // Recessed chamfered dashboard & side console wings
        cowl.addChamferedBox({0.0f, -0.96f, -1.26f}, {1.58f, 0.38f, 0.32f}, 0.045f, Quat::identity(), {1, 1, 1, 0}, 1.8f);
        cowl.addChamferedBox({0.0f, -0.60f, -1.24f}, {1.44f, 0.34f, 0.12f}, 0.032f, Quat::fromEuler(-0.22f, 0, 0), {1, 1, 1, 0}, 2.0f);
        cowl.addChamferedBox({-1.26f, -0.66f, -0.35f}, {0.26f, 0.38f, 0.85f}, 0.04f, Quat::identity(), {1, 1, 1, 0}, 1.6f);
        cowl.addChamferedBox({ 1.26f, -0.66f, -0.35f}, {0.26f, 0.38f, 0.85f}, 0.04f, Quat::identity(), {1, 1, 1, 0}, 1.6f);

        auto addMfdPanel = [&](int slot, const Vec3& pos, const Vec2& halfSize, const Quat& rot) {
            cowl.addChamferedBox(pos + rot.rotate({0, 0, -0.026f}), {halfSize.x + 0.032f, halfSize.y + 0.032f, 0.024f}, 0.008f, rot, {1, 1, 1, 0}, 4.5f);
            for (int b = -3; b <= 3; ++b) {
                toggles.addChamferedBox(pos + rot.rotate({b * (halfSize.x * 0.25f), -(halfSize.y + 0.018f), 0.004f}),
                                        {0.010f, 0.007f, 0.008f}, 0.002f, rot);
                toggles.addChamferedBox(pos + rot.rotate({b * (halfSize.x * 0.25f),  (halfSize.y + 0.018f), 0.004f}),
                                        {0.009f, 0.005f, 0.007f}, 0.002f, rot);
            }
            for (int s = -1; s <= 1; ++s) {
                toggles.addBox(pos + rot.rotate({-(halfSize.x + 0.018f), s * halfSize.y * 0.45f, 0.004f}), {0.006f, 0.009f, 0.007f}, rot);
                toggles.addBox(pos + rot.rotate({ (halfSize.x + 0.018f), s * halfSize.y * 0.45f, 0.004f}), {0.006f, 0.009f, 0.007f}, rot);
            }
            Vec3 rx = rot.rotate({halfSize.x, 0, 0});
            Vec3 ry = rot.rotate({0, halfSize.y, 0});
            Vec3 c = pos + rot.rotate({0, 0, 0.005f});
            mfds[slot].addQuad(c - rx - ry, c + rx - ry, c + rx + ry, c - rx + ry,
                               {0, 0}, {1, 0}, {1, 1}, {0, 1}, {1, 1, 1, 1});
        };

        addMfdPanel(0, {-0.62f, -0.20f, -0.96f}, {0.195f, 0.115f}, Quat::fromEuler(-0.14f,  0.20f, 0.0f));
        addMfdPanel(1, {-0.60f, -0.45f, -0.89f}, {0.195f, 0.105f}, Quat::fromEuler(-0.20f,  0.20f, 0.0f));
        addMfdPanel(2, { 0.00f, -0.35f, -0.96f}, {0.245f, 0.190f}, Quat::fromEuler(-0.17f,  0.00f, 0.0f));
        addMfdPanel(3, { 0.62f, -0.20f, -0.96f}, {0.195f, 0.115f}, Quat::fromEuler(-0.14f, -0.20f, 0.0f));
        addMfdPanel(4, { 0.60f, -0.45f, -0.89f}, {0.195f, 0.105f}, Quat::fromEuler(-0.20f, -0.20f, 0.0f));

        // Flanking analog rotary dials & emergency SCRAM / O2 buttons
        for (float sx : {-0.33f, 0.33f}) {
            toggles.addCylinder({sx, -0.27f, -0.96f}, {sx, -0.27f, -0.92f}, 0.028f, 0.022f, 14);
            toggles.addCylinder({sx, -0.41f, -0.94f}, {sx, -0.41f, -0.90f}, 0.028f, 0.022f, 14);
        }
        lights.addChamferedBox({ 0.90f, -0.39f, -0.84f}, {0.032f, 0.022f, 0.014f}, 0.004f, Quat::fromEuler(-0.18f, -0.26f, 0), {1.0f, 0.22f, 0.10f, 1.0f});
        lights.addChamferedBox({ 0.90f, -0.47f, -0.82f}, {0.032f, 0.022f, 0.014f}, 0.004f, Quat::fromEuler(-0.18f, -0.26f, 0), {1.0f, 0.72f, 0.18f, 1.0f});
        lights.addChamferedBox({-0.90f, -0.39f, -0.84f}, {0.032f, 0.022f, 0.014f}, 0.004f, Quat::fromEuler(-0.18f,  0.26f, 0), {1.0f, 0.72f, 0.18f, 1.0f});
        lights.addChamferedBox({-0.90f, -0.47f, -0.82f}, {0.032f, 0.022f, 0.014f}, 0.004f, Quat::fromEuler(-0.18f,  0.26f, 0), {0.32f, 0.85f, 0.96f, 1.0f});

        // Contoured Pilot & Co-pilot Acceleration Crash Couches
        for (float sx : {-0.55f, 0.55f}) {
            cowl.addChamferedBox({sx, -0.85f, 0.18f}, {0.28f, 0.50f, 0.11f}, 0.035f, Quat::fromEuler(-0.12f, 0, 0));
            cowl.addChamferedBox({sx, -0.26f, 0.26f}, {0.16f, 0.14f, 0.09f}, 0.03f, Quat::fromEuler(-0.12f, 0, 0));
            cowl.addChamferedBox({sx - 0.28f, -0.82f, -0.05f}, {0.04f, 0.04f, 0.28f}, 0.01f);
            cowl.addChamferedBox({sx + 0.28f, -0.82f, -0.05f}, {0.04f, 0.04f, 0.28f}, 0.01f);
        }

        // ==================== WALKABLE AFT P-GRID ENGINEERING CORRIDOR ====================
        float zStart = 0.85f, zEnd = 8.15f, floorY = -1.28f, ceilY = 1.24f, halfW = 1.52f;

        grating.addBox({0.0f, floorY - 0.06f, 3.8f}, {1.58f, 0.06f, 5.1f}, Quat::identity(), {1, 1, 1, 0}, 0.65f);
        hazard.addBox({-1.15f, floorY + 0.005f, 4.5f}, {0.14f, 0.01f, 3.6f}, Quat::identity(), {1, 1, 1, 0}, 0.9f);
        hazard.addBox({ 1.15f, floorY + 0.005f, 4.5f}, {0.14f, 0.01f, 3.6f}, Quat::identity(), {1, 1, 1, 0}, 0.9f);

        nomex.addBox({-halfW - 0.05f, -0.05f, 4.5f}, {0.06f, 0.96f, 3.65f}, Quat::identity(), {1, 1, 1, 0}, 0.55f);
        nomex.addBox({ halfW + 0.05f, -0.05f, 4.5f}, {0.06f, 0.96f, 3.65f}, Quat::identity(), {1, 1, 1, 0}, 0.55f);
        cowl.addBox({-1.18f,  0.98f, 4.5f}, {0.46f, 0.06f, 3.7f}, Quat::fromEuler(0, 0,  0.72f), {1, 1, 1, 0}, 0.8f);
        cowl.addBox({ 1.18f,  0.98f, 4.5f}, {0.46f, 0.06f, 3.7f}, Quat::fromEuler(0, 0, -0.72f), {1, 1, 1, 0}, 0.8f);
        cowl.addBox({ 0.0f,  ceilY + 0.06f, 4.5f}, {1.05f, 0.06f, 3.7f}, Quat::identity(), {1, 1, 1, 0}, 0.8f);

        // 5 Gusseted Octagonal Structural Bulkhead Rib Frames
        for (int r = 0; r < 5; ++r) {
            float rz = lerp(zStart, zEnd, static_cast<float>(r) / 4.0f);
            frameSteel.addChamferedBox({-halfW + 0.09f, -0.08f, rz}, {0.11f, 1.05f, 0.12f}, 0.024f);
            frameSteel.addChamferedBox({ halfW - 0.09f, -0.08f, rz}, {0.11f, 1.05f, 0.12f}, 0.024f);
            frameSteel.addChamferedBox({ 0.0f, ceilY - 0.08f, rz}, {0.95f, 0.10f, 0.12f}, 0.024f);
            frameSteel.addChamferedBox({-1.12f,  0.92f, rz}, {0.48f, 0.10f, 0.12f}, 0.024f, Quat::fromEuler(0, 0,  0.72f));
            frameSteel.addChamferedBox({ 1.12f,  0.92f, rz}, {0.48f, 0.10f, 0.12f}, 0.024f, Quat::fromEuler(0, 0, -0.72f));
            frameSteel.addChamferedBox({-1.18f, -1.02f, rz}, {0.38f, 0.10f, 0.12f}, 0.024f, Quat::fromEuler(0, 0, -0.72f));
            frameSteel.addChamferedBox({ 1.18f, -1.02f, rz}, {0.38f, 0.10f, 0.12f}, 0.024f, Quat::fromEuler(0, 0,  0.72f));
            // Pipe mounting bracket clamps on ribs
            toggles.addChamferedBox({-1.08f, 1.02f, rz}, {0.22f, 0.09f, 0.06f}, 0.015f);
            toggles.addChamferedBox({ 1.08f, 1.02f, rz}, {0.22f, 0.09f, 0.06f}, 0.015f);
        }

        // Exposed Color-Coded Coolant / P-Grid Pipes + Rotary Gate Valves
        pipesYellow.addCylinder({-1.22f, 0.94f, zStart}, {-1.22f, 0.94f, zEnd}, 0.055f, 0.055f, 10);
        pipesBlue.addCylinder  ({-1.08f, 1.04f, zStart}, {-1.08f, 1.04f, zEnd}, 0.048f, 0.048f, 10);
        pipesRed.addCylinder   ({-0.94f, 1.10f, zStart}, {-0.94f, 1.10f, zEnd}, 0.042f, 0.042f, 10);
        pipesYellow.addCylinder({ 1.22f, 0.94f, zStart}, { 1.22f, 0.94f, zEnd}, 0.055f, 0.055f, 10);
        pipesBlue.addCylinder  ({ 1.08f, 1.04f, zStart}, { 1.08f, 1.04f, zEnd}, 0.048f, 0.048f, 10);
        pipesRed.addCylinder   ({ 0.94f, 1.10f, zStart}, { 0.94f, 1.10f, zEnd}, 0.042f, 0.042f, 10);

        pipesRed.addTorus({1.35f, 0.35f, 3.6f}, {1, 0, 0}, 0.09f, 0.016f, 14, 6);
        pipesBlue.addTorus({1.35f, 0.15f, 5.8f}, {1, 0, 0}, 0.09f, 0.016f, 14, 6);

        pipesBlue.addCylinder({-1.26f, -0.92f, zStart + 0.2f}, {-1.26f, -0.92f, zEnd - 0.2f}, 0.11f, 0.11f, 12);
        pipesBlue.addCylinder({ 1.26f, -0.92f, zStart + 0.2f}, { 1.26f, -0.92f, zEnd - 0.2f}, 0.11f, 0.11f, 12);
        toggles.addCylinder({ 1.38f, -0.15f, zStart + 0.4f}, { 1.38f, -0.15f, zEnd - 0.4f}, 0.022f, 0.022f, 8);

        // Soft Canvas Stowage Gear Pouches strapped to starboard Nomex wall
        pouches.addChamferedBox({ 1.38f, -0.45f, 2.2f}, {0.10f, 0.22f, 0.34f}, 0.03f);
        pouches.addChamferedBox({ 1.38f, -0.45f, 6.2f}, {0.10f, 0.22f, 0.34f}, 0.03f);
        pouches.addChamferedBox({-1.38f, -0.45f, 6.5f}, {0.10f, 0.20f, 0.28f}, 0.03f);

        for (int l = 0; l < 4; ++l) {
            float lz = lerp(zStart + 0.9f, zEnd - 0.9f, static_cast<float>(l) / 3.0f);
            lights.addChamferedBox({-0.58f, 1.14f, lz}, {0.14f, 0.025f, 0.42f}, 0.008f, Quat::fromEuler(0, 0,  0.35f), {1.0f, 0.90f, 0.72f, 1.0f});
            lights.addChamferedBox({ 0.58f, 1.14f, lz}, {0.14f, 0.025f, 0.42f}, 0.008f, Quat::fromEuler(0, 0, -0.35f), {1.0f, 0.90f, 0.72f, 1.0f});
        }

        // Physical P-Grid Circuit Breaker Cabinet (interactive at z = 4.4m)
        cowl.addChamferedBox({-1.36f, -0.02f, 4.4f}, {0.14f, 0.62f, 0.58f}, 0.025f, Quat::identity(), {1, 1, 1, 0}, 2.0f);
        cowl.addChamferedBox({-1.14f, -0.02f, 5.10f}, {0.32f, 0.60f, 0.03f}, 0.008f, Quat::fromEuler(0, 0.35f, 0));
        for (int k = 0; k < 6; ++k) {
            float by = 0.34f - k * 0.13f;
            toggles.addChamferedBox({-1.20f, by, 4.25f}, {0.035f, 0.025f, 0.08f}, 0.006f);
            lights.addBox({-1.21f, by, 4.55f}, {0.015f, 0.022f, 0.055f}, Quat::identity(), {0.25f, 0.95f, 0.48f, 1.0f});
        }

        // Dogged UDC-4 Airlock Bulkhead Hatch at z = 8.18m
        frameSteel.addChamferedBox({0.0f, -0.04f, zEnd + 0.08f}, {1.55f, 1.32f, 0.10f}, 0.03f);
        hazard.addTorus({0.0f, -0.06f, zEnd - 0.02f}, {0, 0, 1}, 0.86f, 0.11f, 28, 10, {1, 1, 1, 0}, 4.0f, 1.0f);
        cowl.addCylinder({0.0f, -0.06f, zEnd - 0.06f}, {0.0f, -0.06f, zEnd + 0.06f}, 0.76f, 0.76f, 24);
        toggles.addTorus({0.0f, -0.06f, zEnd - 0.10f}, {0, 0, 1}, 0.32f, 0.028f, 20, 8);
        for (int k = 0; k < 6; ++k) {
            float a = k * (TAUf / 6.0f);
            toggles.addCylinder({0, -0.06f, zEnd - 0.10f}, {std::cos(a) * 0.31f, -0.06f + std::sin(a) * 0.31f, zEnd - 0.10f}, 0.016f, 0.016f, 6);
            toggles.addChamferedBox({std::cos(a) * 0.78f, -0.06f + std::sin(a) * 0.78f, zEnd - 0.05f}, {0.05f, 0.03f, 0.04f}, 0.008f, Quat::fromAxisAngle({0, 0, 1}, a));
        }
        lights.addChamferedBox({0.98f, 0.16f, zEnd - 0.04f}, {0.08f, 0.14f, 0.03f}, 0.008f, Quat::identity(), {0.98f, 0.68f, 0.18f, 1.0f});

        dst.parts.push_back(cowl.upload(MaterialId::DarkComposite, {0.92f, 0.94f, 0.96f}, 0.95f, 1.0f, 1.15f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(nomex.upload(MaterialId::QuiltedNomex, {1.0f, 0.98f, 0.95f}, 1.0f, 1.0f, 1.35f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(pouches.upload(MaterialId::CargoContainer, {0.58f, 0.56f, 0.48f}, 0.95f, 0.1f, 0.9f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(grating.upload(MaterialId::DeckGrating, {0.95f, 0.95f, 0.95f}, 1.0f, 1.0f, 1.25f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(frameSteel.upload(MaterialId::TitaniumTruss, {0.72f, 0.75f, 0.78f}, 0.95f, 1.0f, 1.1f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(toggles.upload(MaterialId::TitaniumTruss, {0.92f, 0.92f, 0.94f}, 0.55f, 1.15f, 0.8f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(hazard.upload(MaterialId::HazardCollar, {1, 1, 1}, 1.0f, 1.0f, 1.0f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(pipesYellow.upload(MaterialId::PaintedAlloy, {0.90f, 0.70f, 0.14f}, 0.60f, 0.45f, 0.8f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(pipesBlue.upload(MaterialId::PaintedAlloy, {0.20f, 0.48f, 0.80f}, 0.60f, 0.45f, 0.8f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(pipesRed.upload(MaterialId::PaintedAlloy, {0.78f, 0.22f, 0.16f}, 0.60f, 0.45f, 0.8f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(lights.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {1.0f, 0.90f, 0.72f}, 4.8f, 1.0f, true));
        for (int s = 0; s < 5; ++s) {
            dst.parts.push_back(mfds[s].upload(MaterialId::DarkComposite, {1, 1, 1}, 0.1f, 0.0f, 0.0f, {0, 0, 0}, 1.55f, 1.0f, true, false, s));
        }
    }

    // 3D Camera-Attached EVA Helmet Inner Gasket, Quilted Collar, Brow Lamps & Curved Boom Mic!
    void buildEvaHelmetFrame(MeshBundle& dst) {
        RawMeshBuilder gasket, collar, pods, leds;
        // Oval inner visor gasket + wide outer matte-black helmet shroud seal (prevents corner leaks)
        int segs = 40;
        for (int i = 0; i < segs; ++i) {
            float a0 = (static_cast<float>(i) / segs) * TAUf;
            float a1 = (static_cast<float>(i + 1) / segs) * TAUf;
            Vec3 p0{std::cos(a0) * 0.448f, std::sin(a0) * 0.278f, -0.34f};
            Vec3 p1{std::cos(a1) * 0.448f, std::sin(a1) * 0.278f, -0.34f};
            gasket.addCylinder(p0, p1, 0.026f, 0.026f, 8, false);
            Vec3 s0{std::cos(a0) * 0.515f, std::sin(a0) * 0.342f, -0.32f};
            Vec3 s1{std::cos(a1) * 0.515f, std::sin(a1) * 0.342f, -0.32f};
            gasket.addCylinder(s0, s1, 0.072f, 0.072f, 8, false);
        }
        // Quilted Nomex lower neck seal collar arc
        for (int i = 0; i < 16; ++i) {
            float a0 = PIf + (static_cast<float>(i) / 16.0f) * PIf;
            float a1 = PIf + (static_cast<float>(i + 1) / 16.0f) * PIf;
            Vec3 p0{std::cos(a0) * 0.39f, std::sin(a0) * 0.258f - 0.02f, -0.30f};
            Vec3 p1{std::cos(a1) * 0.39f, std::sin(a1) * 0.258f - 0.02f, -0.30f};
            collar.addCylinder(p0, p1, 0.044f, 0.044f, 8, false);
        }
        // Twin upper brow camera / helmet floodlight pods
        for (float sx : {-1.0f, 1.0f}) {
            pods.addChamferedBox({sx * 0.275f, 0.228f, -0.32f}, {0.036f, 0.022f, 0.045f}, 0.006f, Quat::fromEuler(0.18f, sx * -0.18f, sx * -0.22f));
            leds.addSphere({sx * 0.275f, 0.223f, -0.28f}, 0.0055f, 6, 6, sx < 0 ? Vec4{0.25f, 0.96f, 0.55f, 1.0f} : Vec4{1.0f, 0.72f, 0.22f, 1.0f});
        }
        // Curved segmented flexible lower-left boom microphone
        Vec3 micPts[5] = {
            {-0.33f, -0.16f, -0.28f}, {-0.26f, -0.185f, -0.29f}, {-0.185f, -0.195f, -0.30f},
            {-0.115f, -0.190f, -0.305f}, {-0.072f, -0.175f, -0.308f}
        };
        for (int i = 0; i < 4; ++i) {
            pods.addCylinder(micPts[i], micPts[i + 1], 0.0065f, 0.0055f, 8);
        }
        collar.addSphere(micPts[4], 0.015f, 8, 10); // Foam windscreen capsule

        dst.parts.push_back(gasket.upload(MaterialId::DarkComposite, {0.28f, 0.30f, 0.32f}, 0.75f, 0.4f, 0.6f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(collar.upload(MaterialId::QuiltedNomex, {0.52f, 0.50f, 0.46f}, 0.95f, 0.05f, 1.1f, {0, 0, 0}, 1.0f, 1.0f, true, false, -1, 0, 4));
        dst.parts.push_back(pods.upload(MaterialId::TitaniumTruss, {0.54f, 0.56f, 0.58f}, 0.5f, 1.0f, 0.8f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(leds.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {0.4f, 0.95f, 0.6f}, 5.5f, 1.0f, true));
    }

    void buildAsteroid(MeshBundle& dst, int variant) {
        RawMeshBuilder b;
        uint32_t seed = 4099u + variant * 733u;
        b.addAngularRock({0, 0, 0}, 1.0f, 3, seed, {0.88f, 0.86f, 0.84f, 0.0f}, 2.0f);
        Vec3 tint = (variant % 2 == 0) ? Vec3{0.82f, 0.80f, 0.77f} : Vec3{0.72f, 0.74f, 0.76f};
        dst.parts.push_back(b.upload(MaterialId::AsteroidRock, tint, 1.0f, 1.0f, 1.45f));
    }

    // 192x192 Lunar Heightfield + 75 Angular Voronoi-Fractured Basalt Boulders
    void buildVesperaSurfaceTerrain(MeshBundle& dst) {
        RawMeshBuilder terrain, boulders;
        constexpr int N = 192;
        constexpr float EXT = 220.0f;

        for (int iz = 0; iz <= N; ++iz) {
            float vz = static_cast<float>(iz) / N;
            float z = lerp(-EXT, EXT, vz);
            for (int ix = 0; ix <= N; ++ix) {
                float ux = static_cast<float>(ix) / N;
                float x = lerp(-EXT, EXT, ux);
                float y = SurfaceState::sampleHeight(x, z);
                Vec3 n = SurfaceState::sampleNormal(x, z);
                Vec3 t{1, 0, 0};
                t = (t - n * t.dot(n)).normalized();
                float rimShade = clamp(0.86f + y * 0.006f, 0.72f, 1.10f);
                terrain.verts.push_back({{x, y, z}, n, {ux * 26.0f, vz * 26.0f}, {t.x, t.y, t.z, 1.0f}, {rimShade, rimShade, rimShade, 0.0f}});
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

        for (int i = 0; i < 75; ++i) {
            float bx = (noise::hashFloat2(i, 1, 7701u) * 2.0f - 1.0f) * 155.0f;
            float bz = (noise::hashFloat2(i, 2, 7701u) * 2.0f - 1.0f) * 145.0f;
            if (std::fabs(bx - 36.0f) < 28.0f && std::fabs(bz + 24.0f) < 24.0f) continue;
            if (std::fabs(bx + 16.0f) < 8.5f && std::fabs(bz - 22.0f) < 8.5f) continue;
            float br = 0.65f + 2.9f * std::pow(noise::hashFloat2(i, 3, 7701u), 2.1f);
            float by = SurfaceState::sampleHeight(bx, bz) + br * 0.22f;
            boulders.addAngularRock({bx, by, bz}, br, 2, 8100u + i * 97u, {0.74f, 0.72f, 0.70f, 0.0f}, 1.4f);
        }

        dst.parts.push_back(terrain.upload(MaterialId::LunarRegolith, {0.94f, 0.92f, 0.90f}, 1.0f, 1.0f, 1.35f, {0, 0, 0}, 1.0f, 1.0f, false, false, -1, 0, 1));
        dst.parts.push_back(boulders.upload(MaterialId::AsteroidRock, {0.76f, 0.74f, 0.72f}, 1.0f, 1.0f, 1.45f));
    }

    // SHACKLETON-4 OUTPOST: True Geodesic Domes + Struts + Mass-Driver Coils
    void buildShackleton4Outpost(MeshBundle& dst) {
        RawMeshBuilder ceramic, truss, kapton, solar, hazard, dark, lights, cherenkov;

        auto dome = [&](float x, float z, float r) {
            float y = SurfaceState::sampleHeight(x, z);
            ceramic.addGeodesicDome({x, y + 0.15f, z}, r, 2, {1, 1, 1, 0}, 2.0f, &truss);
            truss.addTorus({x, y + 0.3f, z}, {0, 1, 0}, r * 1.01f, 0.32f, 24, 6);
            dark.addCylinder({x, y - 1.5f, z}, {x, y + 0.75f, z}, r * 1.04f, r * 1.02f, 24);
            for (int k = 0; k < 6; ++k) {
                float a = k * (TAUf / 6.0f);
                lights.addChamferedBox({x + std::cos(a) * r * 0.96f, y + 1.4f, z + std::sin(a) * r * 0.96f},
                                       {0.65f, 0.38f, 0.22f}, 0.06f, Quat::fromEuler(0, -a + PIf * 0.5f, 0), {1.0f, 0.78f, 0.42f, 1.0f});
            }
        };

        dome(34.0f, -24.0f, 8.8f);
        dome(54.0f, -14.0f, 7.2f);
        dome(16.0f, -38.0f, 6.2f);

        auto habTube = [&](Vec3 a, Vec3 b, float r) {
            a.y = SurfaceState::sampleHeight(a.x, a.z) + r * 0.95f;
            b.y = SurfaceState::sampleHeight(b.x, b.z) + r * 0.95f;
            ceramic.addCylinder(a, b, r, r, 16, true, {1, 1, 1, 0}, 0.5f);
            Vec3 d = (b - a).normalized();
            for (float t : {0.25f, 0.5f, 0.75f}) {
                truss.addTorus(lerp(a, b, t), d, r * 1.08f, 0.20f, 16, 6);
            }
        };
        habTube({24.0f, 0, -24.0f}, {48.0f, 0, -16.0f}, 2.1f);
        habTube({34.0f, 0, -32.0f}, {20.0f, 0, -38.0f}, 1.9f);
        habTube({44.0f, 0, -12.0f}, {44.0f, 0,  -2.0f}, 1.8f);

        for (float tx : {64.0f, 74.0f}) {
            float ty = SurfaceState::sampleHeight(tx, -28.0f);
            ceramic.addSphere({tx, ty + 6.2f, -28.0f}, 4.4f, 16, 22, {1, 1, 1, 0}, 2.0f);
            truss.addTorus({tx, ty + 6.2f, -28.0f}, {0, 1, 0}, 4.5f, 0.18f, 20, 6);
            truss.addCylinder({tx - 2.6f, ty - 1.0f, -28.0f}, {tx - 2.6f, ty + 4.5f, -28.0f}, 0.28f, 0.28f, 6);
            truss.addCylinder({tx + 2.6f, ty - 1.0f, -28.0f}, {tx + 2.6f, ty + 4.5f, -28.0f}, 0.28f, 0.28f, 6);
        }

        float cy = SurfaceState::sampleHeight(46.0f, -32.0f);
        truss.addTrussSegment({46.0f, cy, -32.0f}, {46.0f, cy + 15.0f, -32.0f}, 1.4f, 1.4f, 0.14f, 7);
        hazard.addChamferedBox({52.0f, cy + 14.8f, -32.0f}, {8.5f, 0.55f, 0.55f}, 0.12f);
        lights.addSphere({46.0f, cy + 16.0f, -32.0f}, 0.65f, 8, 8, {1.0f, 0.92f, 0.78f, 1.0f});

        auto solarRack = [&](float sx, float sz, float yaw) {
            float sy = SurfaceState::sampleHeight(sx, sz);
            truss.addChamferedBox({sx, sy + 1.1f, sz}, {0.14f, 1.3f, 0.14f}, 0.03f);
            solar.addBox({sx, sy + 2.3f, sz}, {2.4f, 1.55f, 0.08f}, Quat::fromEuler(-0.42f, yaw, 0), {1, 1, 1, 0}, 0.35f);
        };
        solarRack(-2.0f, 12.0f, 0.35f);
        solarRack(-7.5f, 4.5f, 0.35f);
        solarRack(24.0f, -6.0f, 0.2f);
        solarRack(31.0f, -4.0f, 0.2f);

        Vec3 railA = SurfaceState::massDriverStart();
        Vec3 railB = SurfaceState::massDriverEnd();
        Vec3 railDir = (railB - railA).normalized();
        truss.addTrussSegment(railA, railB, 5.2f, 4.2f, 0.38f, 18);

        for (int k = 0; k < 5; ++k) {
            float t = 0.08f + k * 0.21f;
            Vec3 p = lerp(railA, railB, t);
            float groundY = SurfaceState::sampleHeight(p.x, p.z);
            truss.addTrussSegment({p.x, groundY - 2.0f, p.z}, {p.x, p.y - 2.0f, p.z}, 5.5f, 5.5f, 0.34f, 4);
            ceramic.addTorus(p, railDir, 6.4f, 1.15f, 32, 12, {1, 1, 1, 0}, 6.0f, 1.5f);
            kapton.addTorus(p, railDir, 5.5f, 0.65f, 28, 10, {1, 1, 1, 0}, 8.0f, 1.0f);
            cherenkov.addTorus(p, railDir, 4.45f, 0.24f, 28, 8, {0.28f, 0.78f, 1.0f, 1.0f}, 8.0f, 1.0f);
        }

        float py = SurfaceState::sampleHeight(18.0f, -12.0f);
        dark.addCylinder({18.0f, py - 0.3f, -12.0f}, {18.0f, py + 0.35f, -12.0f}, 11.5f, 11.2f, 28);
        hazard.addTorus({18.0f, py + 0.4f, -12.0f}, {0, 1, 0}, 10.8f, 0.32f, 28, 6);

        dst.parts.push_back(ceramic.upload(MaterialId::CeramicHull, {0.92f, 0.93f, 0.95f}));
        dst.parts.push_back(truss.upload(MaterialId::TitaniumTruss, {0.72f, 0.75f, 0.78f}));
        dst.parts.push_back(kapton.upload(MaterialId::KaptonGold, {1.0f, 0.92f, 0.76f}, 0.88f, 1.0f, 1.35f));
        dst.parts.push_back(solar.upload(MaterialId::SolarPanel));
        dst.parts.push_back(hazard.upload(MaterialId::HazardCollar));
        dst.parts.push_back(dark.upload(MaterialId::DarkComposite));
        dst.parts.push_back(lights.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {1.0f, 0.82f, 0.48f}, 5.0f));
        dst.parts.push_back(cherenkov.upload(MaterialId::DarkComposite, {0.08f, 0.16f, 0.24f}, 0.2f, 0.1f, 0.1f, {0.28f, 0.80f, 1.0f}, 5.5f));
    }

    // ARV-6 "PATHFINDER" ROVER (PaintedAlloy white + orange stripe, 5-pane GlassCanopy, 32-seg wheels w/ lug rims!)
    void buildArv6Rover(MeshBundle& bodyDst, MeshBundle& wheelDst) {
        RawMeshBuilder white, orange, dark, glass, truss, kapton, cargo, lights;

        white.addOctagonalHull({0, 1.95f, 0}, 0.4f, -2.95f, 1.48f, 0.85f, 1.08f, 0.58f, 0.28f, {1, 1, 1, 0}, 0.55f);
        white.addChamferedBox({0, 2.02f, 1.65f}, {1.48f, 0.88f, 1.45f}, 0.28f, Quat::identity(), {1, 1, 1, 0}, 0.55f);
        orange.addChamferedBox({ 1.50f, 1.72f, 0.25f}, {0.045f, 0.14f, 2.45f}, 0.015f);
        orange.addChamferedBox({-1.50f, 1.72f, 0.25f}, {0.045f, 0.14f, 2.45f}, 0.015f);

        // 5-Pane Faceted GlassCanopy Windshield + Titanium Mullions
        glass.addChamferedBox({0, 2.15f, -2.55f}, {0.98f, 0.36f, 0.45f}, 0.06f, Quat::fromEuler(0.36f, 0, 0));
        glass.addChamferedBox({ 1.38f, 2.12f, -1.25f}, {0.14f, 0.34f, 0.85f}, 0.04f);
        glass.addChamferedBox({-1.38f, 2.12f, -1.25f}, {0.14f, 0.34f, 0.85f}, 0.04f);
        dark.addBox({-0.42f, 2.16f, -2.68f}, {0.03f, 0.38f, 0.06f}, Quat::fromEuler(0.36f, 0, 0));
        dark.addBox({ 0.42f, 2.16f, -2.68f}, {0.03f, 0.38f, 0.06f}, Quat::fromEuler(0.36f, 0, 0));

        truss.addChamferedBox({0, 1.05f, 0.25f}, {1.15f, 0.22f, 2.85f}, 0.08f);
        truss.addChamferedBox({0, 1.25f, -3.10f}, {1.18f, 0.18f, 0.22f}, 0.05f);
        // Side boarding ladder rungs
        for (float ly : {1.15f, 1.48f, 1.81f}) {
            truss.addCylinder({1.58f, ly, -0.2f}, {1.58f, ly, 0.45f}, 0.03f, 0.03f, 6);
        }
        // Rocker-bogie suspension arms
        for (float wz : {-2.15f, 0.35f, 2.35f}) {
            truss.addCylinder({-1.05f, 1.05f, wz}, {-1.65f, 0.78f, wz}, 0.10f, 0.10f, 8);
            truss.addCylinder({ 1.05f, 1.05f, wz}, { 1.65f, 0.78f, wz}, 0.10f, 0.10f, 8);
        }
        truss.addCylinder({-1.45f, 1.05f, -2.15f}, {-1.45f, 1.05f, 0.35f}, 0.07f, 0.07f, 8);
        truss.addCylinder({ 1.45f, 1.05f, -2.15f}, { 1.45f, 1.05f, 0.35f}, 0.07f, 0.07f, 8);

        // Kapton MLI belly battery drum
        kapton.addCylinder({0.0f, 0.96f, -1.65f}, {0.0f, 0.96f, -0.15f}, 0.42f, 0.42f, 16);
        kapton.addCylinder({1.22f, 1.02f, -0.95f}, {1.22f, 1.02f, -0.05f}, 0.34f, 0.34f, 14);
        kapton.addCylinder({-1.22f, 1.02f, -0.95f}, {-1.22f, 1.02f, -0.05f}, 0.34f, 0.34f, 14);

        // Roof stowage rack, sample crates & comms dish
        cargo.addChamferedBox({ 1.56f, 2.05f, 1.75f}, {0.26f, 0.38f, 0.95f}, 0.06f);
        cargo.addChamferedBox({-1.56f, 2.05f, 1.75f}, {0.26f, 0.38f, 0.95f}, 0.06f);
        cargo.addChamferedBox({0.0f, 3.06f, 1.65f}, {0.95f, 0.16f, 1.05f}, 0.04f);
        truss.addCylinder({0.55f, 2.90f, -0.25f}, {0.55f, 3.65f, -0.25f}, 0.06f, 0.04f, 8);
        white.addCylinder({0.55f, 3.68f, -0.25f}, {0.82f, 3.92f, -0.52f}, 0.46f, 0.05f, 16);

        lights.addChamferedBox({ 0.78f, 1.52f, -3.02f}, {0.22f, 0.11f, 0.08f}, 0.02f, Quat::identity(), {1.0f, 0.96f, 0.86f, 1.0f});
        lights.addChamferedBox({-0.78f, 1.52f, -3.02f}, {0.22f, 0.11f, 0.08f}, 0.02f, Quat::identity(), {1.0f, 0.96f, 0.86f, 1.0f});
        lights.addSphere({-0.45f, 3.02f, 1.85f}, 0.12f, 8, 8, {1.0f, 0.58f, 0.12f, 1.0f});

        bodyDst.parts.push_back(white.upload(MaterialId::PaintedAlloy, {0.94f, 0.93f, 0.90f}));
        bodyDst.parts.push_back(orange.upload(MaterialId::PaintedAlloy, {0.88f, 0.34f, 0.10f}));
        bodyDst.parts.push_back(dark.upload(MaterialId::DarkComposite, {0.82f, 0.84f, 0.88f}));
        bodyDst.parts.push_back(glass.upload(MaterialId::GlassCanopy, {0.85f, 0.95f, 1.0f}, 0.06f, 0.12f, 0.15f, {0, 0, 0}, 1.0f, 1.0f, false, false, -1, 0, 2));
        bodyDst.parts.push_back(truss.upload(MaterialId::TitaniumTruss, {0.74f, 0.76f, 0.78f}));
        bodyDst.parts.push_back(kapton.upload(MaterialId::KaptonGold, {1.0f, 0.92f, 0.75f}, 0.85f, 1.0f, 1.4f));
        bodyDst.parts.push_back(cargo.upload(MaterialId::CargoContainer, {0.42f, 0.48f, 0.40f}));
        bodyDst.parts.push_back(lights.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {1.0f, 0.94f, 0.82f}, 6.5f));

        // 32-segment chamfered chevron wheel + recessed rim + hubcap + 6 lug bolts
        RawMeshBuilder tire, hub;
        tire.addCylinder({-0.31f, 0, 0}, {0.31f, 0, 0}, 0.82f, 0.82f, 32, true, {1, 1, 1, 0}, 1.0f);
        tire.addTorus({-0.29f, 0, 0}, {1, 0, 0}, 0.77f, 0.065f, 32, 6);
        tire.addTorus({ 0.29f, 0, 0}, {1, 0, 0}, 0.77f, 0.065f, 32, 6);
        hub.addCylinder({-0.34f, 0, 0}, {0.34f, 0, 0}, 0.44f, 0.44f, 18, true);
        hub.addCylinder({-0.38f, 0, 0}, {0.38f, 0, 0}, 0.18f, 0.18f, 14, true);
        for (int k = 0; k < 6; ++k) {
            float a = k * (TAUf / 6.0f);
            hub.addCylinder({-0.36f, std::cos(a) * 0.30f, std::sin(a) * 0.30f},
                            { 0.36f, std::cos(a) * 0.30f, std::sin(a) * 0.30f}, 0.032f, 0.032f, 6);
        }
        wheelDst.parts.push_back(tire.upload(MaterialId::RoverTire, {1, 1, 1}, 1.0f, 1.0f, 1.35f));
        wheelDst.parts.push_back(hub.upload(MaterialId::TitaniumTruss, {0.72f, 0.74f, 0.76f}));
    }

    void buildMassDriverPod(MeshBundle& dst) {
        RawMeshBuilder hull, glow;
        hull.addCylinder({0, 0, -4.2f}, {0, 0, 4.2f}, 1.35f, 1.05f, 16);
        glow.addTorus({0, 0, 3.6f}, {0, 0, 1}, 1.85f, 0.35f, 24, 8, {0.32f, 0.82f, 1.0f, 1.0f});
        dst.parts.push_back(hull.upload(MaterialId::PaintedAlloy, {0.86f, 0.88f, 0.90f}));
        dst.parts.push_back(glow.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {0.35f, 0.85f, 1.0f}, 8.0f));
    }

    // PORT VESPER CONCOURSE: Deep Chamfered Arch Ribs, Open Left Window Bays, Stepped Hydroponics,
    // The Burnout Bar + Stools + Shelves, & 3 Interactive Kiosks (Market / Faction / MOD-18)!
    void buildPortVesperConcourse(MeshBundle& dst) {
        RawMeshBuilder steel, grating, hydro, hazard, rails, dark, warmLights, burnoutWood, kioskGlow, splitFlap, bottles;

        float zMin = -32.0f, zMax = 32.0f;
        float len = zMax - zMin;

        grating.addBox({-6.2f, -0.15f, 0.0f}, {3.6f, 0.15f, len * 0.5f}, Quat::identity(), {1, 1, 1, 0}, 0.45f);
        grating.addBox({ 5.8f, -0.15f, 0.0f}, {3.6f, 0.15f, len * 0.5f}, Quat::identity(), {1, 1, 1, 0}, 0.45f);
        grating.addBox({ 0.0f, -0.15f, 20.5f}, {3.2f, 0.15f, 2.2f}, Quat::identity(), {1, 1, 1, 0}, 0.45f);
        grating.addBox({ 0.0f, -0.15f, -20.5f}, {3.2f, 0.15f, 2.2f}, Quat::identity(), {1, 1, 1, 0}, 0.45f);
        dark.addBox({0.0f, -1.45f, 0.0f}, {2.8f, 0.15f, len * 0.5f}, Quat::identity(), {1, 1, 1, 0}, 0.35f);
        steel.addChamferedBox({-1.15f, -1.15f, 0.0f}, {0.14f, 0.22f, len * 0.5f}, 0.03f);
        steel.addChamferedBox({ 1.15f, -1.15f, 0.0f}, {0.14f, 0.22f, len * 0.5f}, 0.03f);

        for (float hx : {-2.75f, 2.35f, -9.2f}) {
            rails.addCylinder({hx, 1.05f, zMin}, {hx, 1.05f, zMax}, 0.045f, 0.045f, 8);
            rails.addCylinder({hx, 0.55f, zMin}, {hx, 0.55f, zMax}, 0.032f, 0.032f, 6);
            for (float pz = zMin; pz <= zMax; pz += 4.0f) {
                rails.addCylinder({hx, 0.0f, pz}, {hx, 1.08f, pz}, 0.04f, 0.04f, 8);
            }
        }
        hazard.addBox({-2.75f, 0.01f, 0.0f}, {0.18f, 0.02f, len * 0.5f}, Quat::identity(), {1, 1, 1, 0}, 0.6f);
        hazard.addBox({ 2.35f, 0.01f, 0.0f}, {0.18f, 0.02f, len * 0.5f}, Quat::identity(), {1, 1, 1, 0}, 0.6f);

        // Deep chamfered structural arch ribs (OPEN panoramic left bays from s=0..3 for sunlight & god-rays!)
        for (int r = 0; r < 9; ++r) {
            float rz = lerp(zMin, zMax, static_cast<float>(r) / 8.0f);
            int segs = 12;
            for (int s = 0; s < segs; ++s) {
                float a0 = PIf * (static_cast<float>(s) / segs);
                float a1 = PIf * (static_cast<float>(s + 1) / segs);
                Vec3 p0{-std::cos(a0) * 9.6f, std::sin(a0) * 9.2f, rz};
                Vec3 p1{-std::cos(a1) * 9.6f, std::sin(a1) * 9.2f, rz};
                Vec3 mid = (p0 + p1) * 0.5f;
                Vec3 d = (p1 - p0);
                float segLen = d.length();
                float pitchZ = std::atan2(d.y, d.x);
                steel.addChamferedBox(mid, {segLen * 0.52f, 0.34f, 0.42f}, 0.08f, Quat::fromEuler(0, 0, pitchZ));
            }
        }
        // Longitudinal steel roof purlins & right-side overhead pipe bundles
        for (int s = 5; s <= 11; s += 2) {
            float a = PIf * (static_cast<float>(s) / 12.0f);
            steel.addChamferedBox({-std::cos(a) * 9.2f, std::sin(a) * 8.85f, 0.0f}, {0.16f, 0.16f, len * 0.5f}, 0.04f);
        }
        for (int s = 4; s < 12; ++s) {
            float a0 = PIf * (static_cast<float>(s) / 12.0f);
            float a1 = PIf * (static_cast<float>(s + 1) / 12.0f);
            Vec3 p0{-std::cos(a0) * 9.9f, std::sin(a0) * 9.5f, zMin};
            Vec3 p1{-std::cos(a1) * 9.9f, std::sin(a1) * 9.5f, zMin};
            Vec3 p2{-std::cos(a1) * 9.9f, std::sin(a1) * 9.5f, zMax};
            Vec3 p3{-std::cos(a0) * 9.9f, std::sin(a0) * 9.5f, zMax};
            dark.addQuad(p0, p1, p2, p3, {0, 0}, {1, 0}, {1, 8}, {0, 8});
        }
        steel.addChamferedBox({-9.5f, 0.15f, 0.0f}, {0.35f, 0.25f, len * 0.5f}, 0.05f);
        steel.addChamferedBox({-8.2f, 5.2f, 0.0f}, {0.26f, 0.22f, len * 0.5f}, 0.05f);

        // Stepped 3D Terraced Hydroponics Planter Beds on Right Wall
        for (int tier = 0; tier < 3; ++tier) {
            float tx = 9.05f - tier * 0.42f;
            float ty = 1.6f + tier * 2.1f;
            steel.addChamferedBox({tx, ty - 0.55f, -6.0f}, {0.42f, 0.18f, 17.8f}, 0.04f);
            hydro.addChamferedBox({tx - 0.04f, ty + 0.18f, -6.0f}, {0.34f, 0.56f, 17.2f}, 0.06f, Quat::identity(), {1, 1, 1, 0}, 0.30f);
        }
        for (float lz = -20.0f; lz <= 10.0f; lz += 6.0f) {
            warmLights.addChamferedBox({8.1f, 7.0f, lz}, {0.35f, 0.10f, 2.2f}, 0.03f, Quat::identity(), {0.96f, 0.94f, 0.76f, 1.0f});
        }

        // "THE BURNOUT" Bar Counter + 5 Stools + Backlit Shelf Bottles + Awning
        burnoutWood.addChamferedBox({7.6f, 0.65f, 10.5f}, {0.75f, 0.65f, 5.8f}, 0.06f);
        dark.addChamferedBox({9.1f, 2.1f, 10.5f}, {0.28f, 1.4f, 5.2f}, 0.04f);
        for (int s = 0; s < 5; ++s) {
            float sz = 6.2f + s * 2.15f;
            steel.addCylinder({6.3f, 0.0f, sz}, {6.3f, 0.72f, sz}, 0.05f, 0.05f, 8);
            burnoutWood.addCylinder({6.3f, 0.72f, sz}, {6.3f, 0.80f, sz}, 0.24f, 0.24f, 12);
            bottles.addCylinder({8.85f, 1.55f, sz - 0.4f}, {8.85f, 1.88f, sz - 0.4f}, 0.055f, 0.03f, 8);
            bottles.addCylinder({8.85f, 1.55f, sz + 0.3f}, {8.85f, 1.92f, sz + 0.3f}, 0.06f, 0.028f, 8);
        }
        steel.addChamferedBox({7.8f, 3.35f, 10.5f}, {1.25f, 0.12f, 5.8f}, 0.04f, Quat::fromEuler(0, 0, 0.12f));
        warmLights.addChamferedBox({7.5f, 3.10f, 10.5f}, {0.22f, 0.14f, 4.6f}, 0.04f, Quat::identity(), {1.0f, 0.62f, 0.18f, 1.0f});
        for (float lz = -24.0f; lz <= 24.0f; lz += 8.0f) {
            warmLights.addChamferedBox({-0.5f, 8.95f, lz}, {1.6f, 0.14f, 1.8f}, 0.04f, Quat::identity(), {1.0f, 0.90f, 0.72f, 1.0f});
        }

        // 3 Physical Interactive Concourse Kiosks: Market (-4.8, -6.5), Faction Rep (4.8, -14.5), MOD-18 Bench (5.0, 2.5)
        auto addKiosk = [&](Vec3 p, float yaw, Vec3 screenCol) {
            Quat q = Quat::fromEuler(0, yaw, 0);
            steel.addChamferedBox(p + Vec3{0, 0.68f, 0}, {0.58f, 0.68f, 0.42f}, 0.06f, q);
            dark.addChamferedBox(p + q.rotate({0, 1.52f, -0.05f}), {0.62f, 0.38f, 0.12f}, 0.04f, q);
            kioskGlow.addBox(p + q.rotate({0, 1.52f, 0.08f}), {0.50f, 0.28f, 0.02f}, q, {screenCol.x, screenCol.y, screenCol.z, 1.0f});
        };
        addKiosk({-4.8f, 0.0f,  -6.5f},  0.35f, {0.25f, 0.92f, 0.58f}); // Market Terminal
        addKiosk({ 4.8f, 0.0f, -14.5f}, -0.45f, {0.35f, 0.78f, 1.00f}); // Faction Rep Desk
        addKiosk({ 5.0f, 0.0f,   2.5f}, -0.60f, {1.00f, 0.68f, 0.22f}); // MOD-18 Bench

        // Overhead Split-Flap Departure Board (Live FBO Slot 5!)
        dark.addChamferedBox({0.2f, 6.2f, 2.0f}, {3.6f, 1.75f, 0.24f}, 0.06f);
        steel.addCylinder({-2.4f, 6.2f, 2.0f}, {-2.4f, 9.2f, 2.0f}, 0.08f, 0.08f, 8);
        steel.addCylinder({ 2.8f, 6.2f, 2.0f}, { 2.8f, 9.2f, 2.0f}, 0.08f, 0.08f, 8);
        splitFlap.addQuad({-3.2f, 4.65f, 2.28f}, {3.6f, 4.65f, 2.28f}, {3.6f, 7.75f, 2.28f}, {-3.2f, 7.75f, 2.28f},
                          {0, 0}, {1, 0}, {1, 1}, {0, 1}, {1, 1, 1, 1});

        dark.addBox({0.0f, 4.5f, zMin - 0.3f}, {10.5f, 5.5f, 0.35f});
        dark.addBox({0.0f, 4.5f, zMax + 0.3f}, {10.5f, 5.5f, 0.35f});
        hazard.addTorus({-5.8f, 1.4f, zMax - 0.1f}, {0, 0, 1}, 1.45f, 0.18f, 24, 8);

        dst.parts.push_back(steel.upload(MaterialId::TitaniumTruss, {0.72f, 0.75f, 0.78f}, 0.95f, 1.0f, 1.1f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(grating.upload(MaterialId::DeckGrating, {0.92f, 0.92f, 0.94f}, 1.0f, 1.0f, 1.25f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(hydro.upload(MaterialId::Hydroponics, {1.0f, 1.0f, 1.0f}, 0.9f, 1.0f, 1.2f, {0, 0, 0}, 2.4f, 1.0f, true));
        dst.parts.push_back(hazard.upload(MaterialId::HazardCollar, {1, 1, 1}, 1.0f, 1.0f, 1.0f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(rails.upload(MaterialId::PaintedAlloy, {0.90f, 0.68f, 0.12f}, 0.48f, 0.35f, 0.7f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(dark.upload(MaterialId::DarkComposite, {0.82f, 0.84f, 0.86f}, 0.95f, 1.0f, 1.1f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(burnoutWood.upload(MaterialId::CargoContainer, {0.58f, 0.34f, 0.18f}, 0.85f, 0.25f, 1.0f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(bottles.upload(MaterialId::GlassCanopy, {0.95f, 0.68f, 0.32f}, 0.08f, 0.2f, 0.2f, {0, 0, 0}, 1.0f, 1.0f, true, false, -1, 0, 2));
        dst.parts.push_back(warmLights.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {1.0f, 0.86f, 0.58f}, 4.5f, 1.0f, true));
        dst.parts.push_back(kioskGlow.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.1f, 0.1f, 0.1f, {0.4f, 0.85f, 0.95f}, 3.6f, 1.0f, true));
        dst.parts.push_back(splitFlap.upload(MaterialId::DarkComposite, {1, 1, 1}, 0.1f, 0.0f, 0.0f, {0, 0, 0}, 1.12f, 1.0f, true, false, 5));
    }

    // Sleek Chamfered 2-Car NASA-Punk Mag-Lev Spine Tram (PaintedAlloy, GlassCanopy cabs, bogies, HVAC!)
    void buildMagLevTram(MeshBundle& dst) {
        RawMeshBuilder white, orange, dark, glass, windows, lights;
        for (float oz : {-5.3f, 5.3f}) {
            white.addChamferedBox({0, 1.25f, oz}, {1.62f, 1.32f, 4.45f}, 0.32f, Quat::identity(), {1, 1, 1, 0}, 0.35f);
            orange.addChamferedBox({ 1.63f, 0.72f, oz}, {0.03f, 0.16f, 4.15f}, 0.01f);
            orange.addChamferedBox({-1.63f, 0.72f, oz}, {0.03f, 0.16f, 4.15f}, 0.01f);
            // Recessed bogie skirt & roof HVAC pods
            dark.addChamferedBox({0, -0.04f, oz}, {1.44f, 0.28f, 4.05f}, 0.08f);
            dark.addChamferedBox({0, 2.66f, oz - 1.4f}, {0.95f, 0.14f, 1.15f}, 0.06f);
            dark.addChamferedBox({0, 2.66f, oz + 1.4f}, {0.95f, 0.14f, 1.15f}, 0.06f);
            // Individual recessed glowing amber passenger windows
            for (int w = -2; w <= 2; ++w) {
                float wz = oz + w * 1.55f;
                dark.addChamferedBox({ 1.63f, 1.54f, wz}, {0.04f, 0.50f, 0.62f}, 0.02f);
                dark.addChamferedBox({-1.63f, 1.54f, wz}, {0.04f, 0.50f, 0.62f}, 0.02f);
                windows.addBox({ 1.66f, 1.54f, wz}, {0.015f, 0.40f, 0.52f}, Quat::identity(), {1.0f, 0.84f, 0.54f, 1.0f});
                windows.addBox({-1.66f, 1.54f, wz}, {0.015f, 0.40f, 0.52f}, Quat::identity(), {1.0f, 0.84f, 0.54f, 1.0f});
            }
        }
        // Flexible articulated accordion bellows connecting car 1 & car 2
        dark.addChamferedBox({0, 1.22f, 0.0f}, {1.48f, 1.18f, 0.92f}, 0.12f);
        // Beveled nose cabs & faceted GlassCanopy windshields
        white.addOctagonalHull({0, 1.18f, 0},  9.70f,  10.95f, 1.52f, 1.24f, 1.20f, 0.88f, 0.28f);
        white.addOctagonalHull({0, 1.18f, 0}, -9.70f, -10.95f, 1.52f, 1.24f, 1.20f, 0.88f, 0.28f);
        glass.addChamferedBox({0, 1.56f,  10.68f}, {1.08f, 0.40f, 0.26f}, 0.05f, Quat::fromEuler(-0.28f, 0, 0));
        glass.addChamferedBox({0, 1.56f, -10.68f}, {1.08f, 0.40f, 0.26f}, 0.05f, Quat::fromEuler( 0.28f, 0, 0));
        dark.addChamferedBox({0, 0.05f,  10.85f}, {1.26f, 0.28f, 0.28f}, 0.08f);
        dark.addChamferedBox({0, 0.05f, -10.85f}, {1.26f, 0.28f, 0.28f}, 0.08f);

        lights.addChamferedBox({ 0.85f, 0.58f,  10.92f}, {0.22f, 0.12f, 0.06f}, 0.02f, Quat::identity(), {1.0f, 0.92f, 0.72f, 1.0f});
        lights.addChamferedBox({-0.85f, 0.58f,  10.92f}, {0.22f, 0.12f, 0.06f}, 0.02f, Quat::identity(), {1.0f, 0.92f, 0.72f, 1.0f});
        lights.addChamferedBox({ 0.85f, 0.58f, -10.92f}, {0.22f, 0.12f, 0.06f}, 0.02f, Quat::identity(), {1.0f, 0.24f, 0.12f, 1.0f});
        lights.addChamferedBox({-0.85f, 0.58f, -10.92f}, {0.22f, 0.12f, 0.06f}, 0.02f, Quat::identity(), {1.0f, 0.24f, 0.12f, 1.0f});

        dst.parts.push_back(white.upload(MaterialId::PaintedAlloy, {0.88f, 0.86f, 0.82f}, 0.9f, 1.0f, 1.0f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(orange.upload(MaterialId::PaintedAlloy, {0.88f, 0.36f, 0.12f}, 0.65f, 0.3f, 0.8f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(dark.upload(MaterialId::DarkComposite, {0.58f, 0.60f, 0.62f}, 1.0f, 1.0f, 1.0f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(glass.upload(MaterialId::GlassCanopy, {0.85f, 0.95f, 1.0f}, 0.06f, 0.1f, 0.15f, {0, 0, 0}, 1.0f, 1.0f, true, false, -1, 0, 2));
        dst.parts.push_back(windows.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.1f, 0.1f, 0.1f, {1.0f, 0.82f, 0.52f}, 2.4f, 1.0f, true));
        dst.parts.push_back(lights.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.1f, 0.1f, 0.1f, {1.0f, 0.90f, 0.65f}, 6.0f, 1.0f, true));
    }

    void buildDrydockGantry(MeshBundle& dst) {
        RawMeshBuilder truss, hazard, lights;
        truss.addTrussSegment({0, -14, -36}, {0, -14, 36}, 34.0f, 4.0f, 0.72f, 8);
        truss.addTrussSegment({0,  18, -36}, {0,  18, 36}, 34.0f, 4.0f, 0.72f, 8);
        truss.addTrussSegment({-16, -14, -22}, {-16, 18, -22}, 4.0f, 4.0f, 0.65f, 4);
        truss.addTrussSegment({-16, -14,  22}, {-16, 18,  22}, 4.0f, 4.0f, 0.65f, 4);
        truss.addTrussSegment({ 16, -14, -22}, { 16, 18, -22}, 4.0f, 4.0f, 0.65f, 4);
        truss.addTrussSegment({ 16, -14,  22}, { 16, 18,  22}, 4.0f, 4.0f, 0.65f, 4);
        hazard.addChamferedBox({0, 15.5f, 0}, {16.0f, 1.2f, 2.2f}, 0.25f);
        lights.addSphere({ 0.0f, 14.2f, -4.0f}, 1.1f, 8, 8, {0.55f, 0.88f, 1.0f, 1.0f});
        lights.addSphere({-16.0f, 18.0f, 0.0f}, 1.0f, 8, 8, {1.0f, 0.65f, 0.16f, 1.0f});
        dst.parts.push_back(truss.upload(MaterialId::TitaniumTruss, {0.82f, 0.85f, 0.88f}));
        dst.parts.push_back(hazard.upload(MaterialId::HazardCollar));
        dst.parts.push_back(lights.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.1f, 0.1f, 0.1f, {0.72f, 0.90f, 1.0f}, 7.0f));
    }

    // Proportioned 1.8m Articulated Human Astronaut / Deckhand (Boots, Knees, Belt, Pauldrons, Bent Arms, PLSS!)
    void buildNpcCrewFigure(MeshBundle& dst) {
        RawMeshBuilder suit, trim, visor, pack;
        for (float sx : {-1.0f, 1.0f}) {
            // Heavy magnetic boots
            trim.addChamferedBox({sx * 0.135f, 0.06f, -0.04f}, {0.082f, 0.062f, 0.135f}, 0.02f);
            // Calves, knee pads & thighs
            suit.addCylinder({sx * 0.13f, 0.12f, 0.0f}, {sx * 0.125f, 0.48f, -0.01f}, 0.085f, 0.095f, 12);
            trim.addChamferedBox({sx * 0.125f, 0.49f, -0.08f}, {0.065f, 0.072f, 0.035f}, 0.015f);
            suit.addCylinder({sx * 0.125f, 0.49f, 0.0f}, {sx * 0.115f, 0.86f, 0.0f}, 0.102f, 0.118f, 12);
            // Shoulder pauldrons, upper arm, bent elbow & gloved forearm
            suit.addSphere({sx * 0.28f, 1.38f, 0.0f}, 0.095f, 10, 12);
            suit.addCylinder({sx * 0.29f, 1.36f, 0.0f}, {sx * 0.34f, 1.12f, -0.02f}, 0.078f, 0.070f, 10);
            suit.addCylinder({sx * 0.34f, 1.12f, -0.02f}, {sx * 0.29f, 0.90f, -0.14f}, 0.068f, 0.060f, 10);
            trim.addSphere({sx * 0.285f, 0.87f, -0.16f}, 0.058f, 8, 10); // Glove
        }
        // Pelvis, utility belt & sculpted tapered Nomex torso
        suit.addChamferedBox({0.0f, 0.89f, 0.0f}, {0.21f, 0.095f, 0.135f}, 0.04f);
        trim.addChamferedBox({0.0f, 0.97f, 0.0f}, {0.225f, 0.035f, 0.148f}, 0.01f);
        suit.addChamferedBox({0.0f, 1.21f, 0.0f}, {0.235f, 0.24f, 0.155f}, 0.065f);
        // Chest DCM life-support telemetry box & neck sealing ring
        pack.addChamferedBox({0.0f, 1.25f, -0.17f}, {0.115f, 0.09f, 0.045f}, 0.015f);
        trim.addTorus({0.0f, 1.465f, 0.0f}, {0, 1, 0}, 0.13f, 0.024f, 16, 6);
        // Sculpted oval hard-shell helmet + reflective gold Kapton visor
        pack.addSphere({0.0f, 1.635f, 0.01f}, 0.155f, 14, 18);
        visor.addSphere({0.0f, 1.64f, -0.048f}, 0.132f, 12, 16);
        // Detailed PLSS backpack + radio whip antenna
        pack.addChamferedBox({0.0f, 1.24f, 0.21f}, {0.19f, 0.265f, 0.115f}, 0.04f);
        trim.addCylinder({0.14f, 1.48f, 0.22f}, {0.14f, 1.82f, 0.22f}, 0.010f, 0.006f, 6);

        dst.parts.push_back(suit.upload(MaterialId::QuiltedNomex, {0.92f, 0.90f, 0.86f}, 1.0f, 1.0f, 1.0f, {0, 0, 0}, 1.0f, 1.0f, true, false, -1, 0, 4));
        dst.parts.push_back(trim.upload(MaterialId::DarkComposite, {0.42f, 0.44f, 0.48f}, 0.65f, 0.6f, 0.8f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(visor.upload(MaterialId::KaptonGold, {1.0f, 0.88f, 0.50f}, 0.12f, 1.0f, 0.18f, {0, 0, 0}, 1.0f, 1.0f, true));
        dst.parts.push_back(pack.upload(MaterialId::PaintedAlloy, {0.86f, 0.88f, 0.90f}, 0.72f, 0.6f, 0.8f, {0, 0, 0}, 1.0f, 1.0f, true));
    }

    void buildHeliosStealthYacht(MeshBundle& dst) {
        RawMeshBuilder dark, kapton, solar, radiator, glass, lights;
        dark.addOctagonalHull({0, 0, 0}, 14.0f, -20.0f, 5.2f, 1.9f, 0.6f, 0.45f, 0.28f, {1, 1, 1, 0}, 0.14f);
        kapton.addOctagonalHull({0, 1.05f, 2.0f}, 10.0f, -11.0f, 3.8f, 0.9f, 0.5f, 0.25f, 0.30f, {1, 1, 1, 0}, 0.35f);
        glass.addChamferedBox({0, 1.32f, -6.5f}, {1.65f, 0.42f, 1.8f}, 0.12f, Quat::fromEuler(0.24f, 0, 0));
        solar.addBox({ 9.5f, -0.2f, 5.0f}, {6.8f, 0.12f, 4.4f}, Quat::fromEuler(0, 0.35f, -0.10f));
        solar.addBox({-9.5f, -0.2f, 5.0f}, {6.8f, 0.12f, 4.4f}, Quat::fromEuler(0, -0.35f, 0.10f));
        radiator.addChamferedBox({ 3.8f, 1.1f, 10.5f}, {0.10f, 1.0f, 3.2f}, 0.04f, Quat::fromEuler(0, 0, -0.4f));
        radiator.addChamferedBox({-3.8f, 1.1f, 10.5f}, {0.10f, 1.0f, 3.2f}, 0.04f, Quat::fromEuler(0, 0,  0.4f));
        dark.addChamferedBox({ 2.4f, 0.0f, 15.0f}, {1.6f, 0.7f, 2.2f}, 0.22f);
        dark.addChamferedBox({-2.4f, 0.0f, 15.0f}, {1.6f, 0.7f, 2.2f}, 0.22f);
        lights.addBox({ 2.4f, 0.0f, 16.4f}, {1.2f, 0.32f, 0.2f}, Quat::identity(), {0.35f, 0.82f, 1.0f, 1.0f});
        lights.addBox({-2.4f, 0.0f, 16.4f}, {1.2f, 0.32f, 0.2f}, Quat::identity(), {0.35f, 0.82f, 1.0f, 1.0f});

        dst.parts.push_back(dark.upload(MaterialId::DarkComposite, {0.42f, 0.44f, 0.48f}, 0.65f, 1.0f, 1.0f));
        dst.parts.push_back(kapton.upload(MaterialId::KaptonGold, {1.0f, 0.92f, 0.72f}, 0.85f, 1.0f, 1.45f));
        dst.parts.push_back(glass.upload(MaterialId::GlassCanopy, {0.85f, 0.95f, 1.0f}, 0.06f, 0.1f, 0.15f, {0, 0, 0}, 1.0f, 1.0f, false, false, -1, 0, 2));
        dst.parts.push_back(solar.upload(MaterialId::SolarPanel));
        dst.parts.push_back(radiator.upload(MaterialId::RadiatorFin, {1, 1, 1}, 1.0f, 1.0f, 1.0f, {0, 0, 0}, 0.30f, 1.0f, false, true));
        dst.parts.push_back(lights.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {0.38f, 0.85f, 1.0f}, 5.0f));
    }

    // Class XL Capital Siege Destroyer (ALO-380 Vanguard — Chamfered Twin Prongs, Glacis Armor, Clustered Bells!)
    void buildCapitalXL(MeshBundle& dst) {
        RawMeshBuilder ceramic, kapton, truss, dark, windows, glass, radiator, hazard, lights;
        ceramic.addOctagonalHull({ 11.5f, 0.0f, -20.0f}, 36.0f, -58.0f, 8.0f, 7.2f, 4.5f, 3.8f, 0.26f, {1, 1, 1, 0}, 0.08f);
        ceramic.addOctagonalHull({-11.5f, 0.0f, -20.0f}, 36.0f, -58.0f, 8.0f, 7.2f, 4.5f, 3.8f, 0.26f, {1, 1, 1, 0}, 0.08f);
        // Layered glacis shoulder armor slabs
        ceramic.addChamferedBox({ 12.2f,  4.8f, -12.0f}, {6.4f, 2.2f, 20.0f}, 1.0f);
        ceramic.addChamferedBox({-12.2f,  4.8f, -12.0f}, {6.4f, 2.2f, 20.0f}, 1.0f);
        truss.addTrussSegment({0, 0, -76.0f}, {0, 0, 48.0f}, 11.0f, 9.0f, 0.95f, 12);
        for (float cz = -68.0f; cz <= -18.0f; cz += 12.0f) {
            lights.addTorus({0, 0, cz}, {0, 0, 1}, 4.8f, 0.65f, 20, 6, {0.28f, 0.78f, 1.0f, 1.0f});
        }
        for (int ix : {-1, 1}) {
            for (int iz = 0; iz < 4; ++iz) {
                Vec3 p{ix * 13.5f, 0.0f, 8.0f + iz * 11.0f};
                kapton.addSphere(p, 5.0f, 14, 20, {1, 1, 1, 0}, 2.4f);
                truss.addTorus(p, {0, 0, 1}, 5.15f, 0.22f, 20, 6);
            }
        }
        ceramic.addChamferedBox({0, 2.0f, 44.0f}, {22.0f, 13.0f, 24.0f}, 3.2f, Quat::identity(), {1, 1, 1, 0}, 0.06f);
        windows.addChamferedBox({0, 19.5f, 34.0f}, {12.5f, 5.2f, 9.0f}, 1.6f, Quat::identity(), {1, 1, 1, 0}, 0.08f);
        glass.addBox({0, 20.5f, 24.8f}, {9.8f, 1.6f, 0.25f});
        hazard.addTorus({ 22.5f, 0.0f, 34.0f}, { 1, 0, 0}, 5.5f, 0.9f, 24, 8);
        hazard.addTorus({-22.5f, 0.0f, 34.0f}, {-1, 0, 0}, 5.5f, 0.9f, 24, 8);
        for (int sx : {-1, 1}) {
            for (float tz : {-24.0f, 12.0f}) {
                dark.addChamferedBox({sx * 14.0f, 8.8f, tz}, {3.2f, 1.8f, 3.8f}, 0.55f);
                truss.addCylinder({sx * 14.0f, 9.0f, tz - 2.5f}, {sx * 14.0f, 9.0f, tz - 13.0f}, 0.45f, 0.35f, 10);
            }
        }
        radiator.addChamferedBox({ 31.0f,  9.5f, 44.0f}, {14.0f, 0.45f, 18.0f}, 0.16f, Quat::fromEuler(0, 0,  0.22f));
        radiator.addChamferedBox({-31.0f,  9.5f, 44.0f}, {14.0f, 0.45f, 18.0f}, 0.16f, Quat::fromEuler(0, 0, -0.22f));
        radiator.addChamferedBox({ 31.0f, -9.5f, 44.0f}, {14.0f, 0.45f, 18.0f}, 0.16f, Quat::fromEuler(0, 0, -0.22f));
        radiator.addChamferedBox({-31.0f, -9.5f, 44.0f}, {14.0f, 0.45f, 18.0f}, 0.16f, Quat::fromEuler(0, 0,  0.22f));
        for (int ix = -1; ix <= 1; ++ix) {
            for (int iy : {-1, 1}) {
                Vec3 bo{ix * 11.5f, iy * 6.5f, 68.0f};
                dark.addCylinder(bo, bo + Vec3{0, 0, 12.0f}, 3.2f, 5.4f, 18, false);
                truss.addTorus(bo + Vec3{0, 0, 10.5f}, {0, 0, 1}, 5.1f, 0.42f, 20, 6);
                lights.addCylinder(bo + Vec3{0, 0, 1.0f}, bo + Vec3{0, 0, 4.0f}, 2.8f, 2.2f, 14, true, {0.42f, 0.80f, 1.0f, 1.0f});
            }
        }

        dst.parts.push_back(ceramic.upload(MaterialId::CeramicHull, {0.90f, 0.92f, 0.95f}));
        dst.parts.push_back(kapton.upload(MaterialId::KaptonGold, {1.0f, 0.95f, 0.84f}, 0.9f, 1.0f, 1.4f));
        dst.parts.push_back(truss.upload(MaterialId::TitaniumTruss, {0.82f, 0.85f, 0.89f}));
        dst.parts.push_back(dark.upload(MaterialId::DarkComposite));
        dst.parts.push_back(glass.upload(MaterialId::GlassCanopy, {0.85f, 0.95f, 1.0f}, 0.06f, 0.1f, 0.15f, {0, 0, 0}, 1.0f, 1.0f, false, false, -1, 0, 2));
        dst.parts.push_back(windows.upload(MaterialId::StationWindows, {0.94f, 0.95f, 0.97f}, 1.0f, 1.0f, 1.0f, {0, 0, 0}, 3.0f));
        dst.parts.push_back(hazard.upload(MaterialId::HazardCollar));
        dst.parts.push_back(radiator.upload(MaterialId::RadiatorFin, {1, 1, 1}, 1.0f, 1.0f, 1.0f, {0, 0, 0}, 0.48f, 1.0f, false, true));
        dst.parts.push_back(lights.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.2f, 0.1f, 0.1f, {0.40f, 0.82f, 1.0f}, 5.5f));
    }

    void buildFlagshipXXL(MeshBundle& dst) {
        RawMeshBuilder ceramic, kapton, truss, dark, windows, radiator, solar, lights;
        ceramic.addChamferedBox({ 34.0f, 0.0f, -12.0f}, {16.0f, 18.0f, 118.0f}, 4.8f, Quat::identity(), {1, 1, 1, 0}, 0.04f);
        ceramic.addChamferedBox({-34.0f, 0.0f, -12.0f}, {16.0f, 18.0f, 118.0f}, 4.8f, Quat::identity(), {1, 1, 1, 0}, 0.04f);
        for (float az = -110.0f; az <= 80.0f; az += 38.0f) {
            truss.addTrussSegment({-26.0f, 22.0f, az}, {26.0f, 22.0f, az}, 6.0f, 6.0f, 1.1f, 4);
            truss.addTrussSegment({-26.0f, -20.0f, az}, {26.0f, -20.0f, az}, 6.0f, 6.0f, 1.1f, 4);
            lights.addSphere({ 18.0f, 16.0f, az}, 1.4f, 6, 6, {1.0f, 0.72f, 0.22f, 1.0f});
            lights.addSphere({-18.0f, 16.0f, az}, 1.4f, 6, 6, {1.0f, 0.72f, 0.22f, 1.0f});
        }
        windows.addTorus({0, 0, 42.0f}, {0, 0, 1}, 44.0f, 6.5f, 40, 12, {1, 1, 1, 0}, 12.0f, 2.0f);
        windows.addChamferedBox({ 34.0f, 26.0f, 48.0f}, {11.0f, 9.5f, 18.0f}, 2.4f, Quat::identity(), {1, 1, 1, 0}, 0.06f);
        windows.addChamferedBox({-34.0f, 26.0f, 48.0f}, {11.0f, 9.5f, 18.0f}, 2.4f, Quat::identity(), {1, 1, 1, 0}, 0.06f);
        for (int ix : {-1, 1}) {
            for (int iz = 0; iz < 6; ++iz) {
                kapton.addSphere({ix * 54.0f, -4.0f, -65.0f + iz * 26.0f}, 9.5f, 14, 20, {1, 1, 1, 0}, 2.4f);
            }
        }
        ceramic.addChamferedBox({0, 0, 118.0f}, {46.0f, 22.0f, 24.0f}, 5.5f, Quat::identity(), {1, 1, 1, 0}, 0.05f);
        for (int ix = -3; ix <= 3; ix += 2) {
            for (int iy : {-1, 1}) {
                Vec3 bo{ix * 11.0f, iy * 10.0f, 142.0f};
                dark.addCylinder(bo, bo + Vec3{0, 0, 18.0f}, 4.8f, 7.6f, 18, false);
                lights.addCylinder(bo + Vec3{0, 0, 1.5f}, bo + Vec3{0, 0, 6.0f}, 4.2f, 3.2f, 12, true, {0.42f, 0.80f, 1.0f, 1.0f});
            }
        }
        radiator.addChamferedBox({ 68.0f, 16.0f, 98.0f}, {26.0f, 0.8f, 32.0f}, 0.25f);
        radiator.addChamferedBox({-68.0f, 16.0f, 98.0f}, {26.0f, 0.8f, 32.0f}, 0.25f);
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

    void buildKestrelCapital(MeshBundle& dst) {
        RawMeshBuilder obsidian, truss, copper, coreEye;
        truss.addTrussSegment({0, 0, -48.0f}, {0, 0, 48.0f}, 16.0f, 14.0f, 1.15f, 9);
        obsidian.addChamferedBox({-9.5f,  4.0f, -18.0f}, {5.2f, 8.8f, 24.0f}, 1.4f, Quat::fromEuler(0.04f, 0.06f, 0.12f));
        obsidian.addChamferedBox({ 10.5f, -3.5f,  8.0f}, {6.0f, 9.5f, 28.0f}, 1.6f, Quat::fromEuler(-0.05f, -0.04f, -0.10f));
        obsidian.addChamferedBox({ 0.0f,  11.5f, 14.0f}, {12.0f, 3.8f, 18.0f}, 1.1f);
        truss.addCylinder({-8.5f, 0, -44.0f}, {-13.5f, 3.0f, -68.0f}, 1.6f, 0.7f, 8);
        truss.addCylinder({ 8.5f, 0, -44.0f}, { 13.5f,-3.0f, -68.0f}, 1.6f, 0.7f, 8);
        copper.addCylinder({-6.0f, 8.5f, -38.0f}, {-6.0f, 8.5f, 42.0f}, 0.85f, 0.85f, 10);
        copper.addCylinder({ 6.0f,-8.5f, -38.0f}, { 6.0f,-8.5f, 42.0f}, 0.85f, 0.85f, 10);
        coreEye.addSphere({0, 0, -36.0f}, 4.8f, 16, 20, {1.0f, 0.24f, 0.06f, 1.0f});
        coreEye.addTorus({0, 0, -24.0f}, {0, 0, 1}, 12.5f, 0.90f, 24, 8, {1.0f, 0.26f, 0.06f, 1.0f});

        dst.parts.push_back(obsidian.upload(MaterialId::DarkComposite, {0.36f, 0.36f, 0.38f}, 0.85f, 1.0f, 1.2f));
        dst.parts.push_back(truss.upload(MaterialId::TitaniumTruss, {0.54f, 0.56f, 0.58f}));
        dst.parts.push_back(copper.upload(MaterialId::KaptonGold, {0.92f, 0.52f, 0.26f}, 0.45f, 1.0f, 0.9f));
        dst.parts.push_back(coreEye.upload(MaterialId::DarkComposite, {0.1f, 0.05f, 0.05f}, 0.2f, 0.1f, 0.1f, {1.0f, 0.24f, 0.06f}, 7.2f));
    }

    void buildKestrelHive(MeshBundle& dst) {
        RawMeshBuilder obsidian, truss, copper, coreEye;
        float R = 280.0f;
        truss.addTorus({0, 0, 0}, {0, 1, 0}, R, 22.0f, 40, 8);
        truss.addTorus({0, 0, 0}, {1, 0, 0}, R * 0.78f, 18.0f, 36, 8);
        for (int i = 0; i < 12; ++i) {
            float a = (static_cast<float>(i) / 12.0f) * TAUf;
            Vec3 p{std::cos(a) * R, 0.0f, std::sin(a) * R};
            obsidian.addChamferedBox(p, {24.0f, 52.0f, 24.0f}, 6.0f, Quat::fromAxisAngle({0, 1, 0}, a));
            copper.addCylinder(p, {0, 0, 0}, 3.2f, 2.5f, 10);
        }
        coreEye.addSphere({0, 0, 0}, 60.0f, 22, 30, {1.0f, 0.22f, 0.05f, 1.0f});
        coreEye.addTorus({0, 0, 0}, {0, 1, 0}, R - 34.0f, 4.8f, 40, 8, {1.0f, 0.28f, 0.08f, 1.0f});

        dst.parts.push_back(obsidian.upload(MaterialId::DarkComposite, {0.34f, 0.34f, 0.36f}));
        dst.parts.push_back(truss.upload(MaterialId::TitaniumTruss, {0.58f, 0.58f, 0.60f}));
        dst.parts.push_back(copper.upload(MaterialId::KaptonGold, {0.95f, 0.54f, 0.24f}, 0.5f, 1.0f, 1.0f));
        dst.parts.push_back(coreEye.upload(MaterialId::DarkComposite, {0.1f, 0.05f, 0.05f}, 0.2f, 0.1f, 0.1f, {1.0f, 0.24f, 0.05f}, 7.8f));
    }

    void buildPlayerModularStation(MeshBundle& dst) {
        RawMeshBuilder ceramic, truss, windows, kapton, solar, hazard, emeraldLights;
        truss.addTrussSegment({-160, 0, 0}, {160, 0, 0}, 20.0f, 20.0f, 1.2f, 10);
        windows.addTorus({-70, 0, 0}, {1, 0, 0}, 68.0f, 10.0f, 40, 12, {1, 1, 1, 0}, 10.0f, 2.0f);
        hazard.addTorus({-164, 0, 0}, {1, 0, 0}, 18.0f, 2.5f, 24, 8);
        ceramic.addChamferedBox({0, 48, 0}, {24, 34, 24}, 4.5f);
        windows.addChamferedBox({0, 74, 0}, {18, 12, 18}, 2.5f);
        ceramic.addChamferedBox({85, 0, 0}, {34, 22, 26}, 4.0f);
        kapton.addSphere({85, -34, 0}, 14.0f, 14, 18);
        solar.addBox({0, -76, 0}, {85, 32, 1.2f});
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
