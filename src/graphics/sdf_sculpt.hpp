#pragma once

#include "../core/math_types.hpp"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <thread>
#include <vector>

namespace meridian::sdf {

// ============================================================================
//  PROJECT MERIDIAN — SIGNED DISTANCE FIELD (SDF) DIGITAL SCULPTING CORE
//  Pure C++20: anatomical primitives, smooth CSG blending, and a multithreaded
//  sparse-octree Surface-Nets polygonizer that turns smooth implicit sculpts
//  (faces, hands, garments, boots, armor) into dense, watertight GPU meshes
//  with gradient-projected vertices and analytic SDF normals.
// ============================================================================

inline float smin(float a, float b, float k) {
    if (k <= 1e-7f) return std::min(a, b);
    float h = std::max(k - std::fabs(a - b), 0.0f) / k;
    return std::min(a, b) - h * h * k * 0.25f;
}
inline float smax(float a, float b, float k) { return -smin(-a, -b, k); }

inline float sphere(const Vec3& p, const Vec3& c, float r) { return (p - c).length() - r; }

// Inigo Quilez's near-surface ellipsoid bound
inline float ellipsoid(const Vec3& p, const Vec3& c, const Vec3& r) {
    Vec3 q = p - c;
    float ax = q.x / r.x, ay = q.y / r.y, az = q.z / r.z;
    float bx = ax / r.x, by = ay / r.y, bz = az / r.z;
    float k0 = std::sqrt(ax * ax + ay * ay + az * az);
    float k1 = std::sqrt(bx * bx + by * by + bz * bz);
    if (k1 < 1e-12f) return -std::min(r.x, std::min(r.y, r.z));
    return k0 * (k0 - 1.0f) / k1;
}

inline float capsule(const Vec3& p, const Vec3& a, const Vec3& b, float r) {
    Vec3 pa = p - a, ba = b - a;
    float h = clamp(pa.dot(ba) / std::max(ba.dot(ba), 1e-12f), 0.0f, 1.0f);
    return (pa - ba * h).length() - r;
}

// Exact round cone (IQ) between spheres (a, r1) and (b, r2)
inline float roundCone(const Vec3& p, const Vec3& a, const Vec3& b, float r1, float r2) {
    Vec3 ba = b - a;
    float l2 = ba.dot(ba);
    if (l2 < 1e-12f) return (p - a).length() - std::max(r1, r2);
    float rr = r1 - r2;
    float a2 = l2 - rr * rr;
    float il2 = 1.0f / l2;
    Vec3 pa = p - a;
    float y = pa.dot(ba);
    float z = y - l2;
    Vec3 xv = pa * l2 - ba * y;
    float x2 = xv.dot(xv);
    float y2 = y * y * l2;
    float z2 = z * z * l2;
    float k = (rr >= 0.0f ? 1.0f : -1.0f) * rr * rr * x2;
    if ((z >= 0.0f ? 1.0f : -1.0f) * a2 * z2 > k) return std::sqrt(x2 + z2) * il2 - r2;
    if ((y >= 0.0f ? 1.0f : -1.0f) * a2 * y2 < k) return std::sqrt(x2 + y2) * il2 - r1;
    return (std::sqrt(x2 * a2 * il2) + y * rr) * il2 - r1;
}

// Axis-aligned rounded box
inline float roundBox(const Vec3& p, const Vec3& c, const Vec3& h, float r) {
    Vec3 q{std::fabs(p.x - c.x) - (h.x - r), std::fabs(p.y - c.y) - (h.y - r), std::fabs(p.z - c.z) - (h.z - r)};
    Vec3 mq{std::max(q.x, 0.0f), std::max(q.y, 0.0f), std::max(q.z, 0.0f)};
    return mq.length() + std::min(std::max(q.x, std::max(q.y, q.z)), 0.0f) - r;
}

// Oriented local frame (orthonormal axes) for rotated primitives
struct Frame {
    Vec3 o{0, 0, 0};
    Vec3 ax{1, 0, 0}, ay{0, 1, 0}, az{0, 0, 1};
    Vec3 toLocal(const Vec3& p) const { Vec3 d = p - o; return {d.dot(ax), d.dot(ay), d.dot(az)}; }
    static Frame fromUp(const Vec3& origin, const Vec3& up, const Vec3& fwdHint) {
        Frame f;
        f.o = origin;
        f.ay = up.normalized();
        Vec3 z = fwdHint - f.ay * f.ay.dot(fwdHint);
        if (z.lengthSq() < 1e-10f) z = Vec3{0, 0, 1};
        f.az = z.normalized();
        f.ax = f.ay.cross(f.az).normalized();
        return f;
    }
};

// Spindle ellipsoid aligned to an arbitrary axis (muscle bellies, phalanges)
inline float limbEllipsoid(const Vec3& p, const Vec3& c, const Vec3& axis, float rAxial, float rRadial) {
    Vec3 q = p - c;
    float a = q.dot(axis);
    float rad = std::sqrt(std::max(q.lengthSq() - a * a, 0.0f));
    float ax = rad / rRadial, ay = a / rAxial;
    float bx = ax / rRadial, by = ay / rAxial;
    float k0 = std::sqrt(ax * ax + ay * ay);
    float k1 = std::sqrt(bx * bx + by * by);
    if (k1 < 1e-12f) return -std::min(rAxial, rRadial);
    return k0 * (k0 - 1.0f) / k1;
}

// Thin shell of an SDF surface at a given offset (armor plates, belts, collars)
inline float shell(float d, float offset, float halfThickness) { return std::fabs(d - offset) - halfThickness; }

// Smooth 3D value noise (C1) for cloth rumple & skin micro-relief
inline float hash3f(int x, int y, int z, uint32_t seed) {
    uint32_t h = seed ^ (static_cast<uint32_t>(x) * 374761393u) ^ (static_cast<uint32_t>(y) * 668265263u) ^ (static_cast<uint32_t>(z) * 2246822519u);
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= (h >> 16);
    return static_cast<float>(h & 0x00FFFFFFu) / 16777216.0f;
}
inline float vnoise(const Vec3& p, uint32_t seed = 0) {
    float fx = std::floor(p.x), fy = std::floor(p.y), fz = std::floor(p.z);
    int ix = static_cast<int>(fx), iy = static_cast<int>(fy), iz = static_cast<int>(fz);
    float tx = p.x - fx, ty = p.y - fy, tz = p.z - fz;
    tx = tx * tx * (3.0f - 2.0f * tx);
    ty = ty * ty * (3.0f - 2.0f * ty);
    tz = tz * tz * (3.0f - 2.0f * tz);
    float c000 = hash3f(ix, iy, iz, seed), c100 = hash3f(ix + 1, iy, iz, seed);
    float c010 = hash3f(ix, iy + 1, iz, seed), c110 = hash3f(ix + 1, iy + 1, iz, seed);
    float c001 = hash3f(ix, iy, iz + 1, seed), c101 = hash3f(ix + 1, iy, iz + 1, seed);
    float c011 = hash3f(ix, iy + 1, iz + 1, seed), c111 = hash3f(ix + 1, iy + 1, iz + 1, seed);
    float x00 = c000 + (c100 - c000) * tx, x10 = c010 + (c110 - c010) * tx;
    float x01 = c001 + (c101 - c001) * tx, x11 = c011 + (c111 - c011) * tx;
    float y0 = x00 + (x10 - x00) * ty, y1 = x01 + (x11 - x01) * ty;
    return y0 + (y1 - y0) * tz;
}
inline float fbm(const Vec3& p, int oct, uint32_t seed = 0) {
    float sum = 0.0f, amp = 0.5f, norm = 0.0f;
    Vec3 q = p;
    for (int i = 0; i < oct; ++i) {
        sum += amp * vnoise(q, seed + static_cast<uint32_t>(i) * 7919u);
        norm += amp;
        q = Vec3{q.x * 2.03f + 1.7f, q.y * 2.03f - 3.1f, q.z * 2.03f + 5.3f};
        amp *= 0.5f;
    }
    return sum / norm;
}

// ============================================================================
//  SPARSE MULTITHREADED SURFACE-NETS POLYGONIZER
// ============================================================================
struct SdfMesh {
    std::vector<Vec3> pos;
    std::vector<Vec3> nrm;
    std::vector<uint32_t> tris;
    bool empty() const { return tris.empty(); }
};

template <class F>
inline Vec3 gradient(const F& f, const Vec3& p, float h) {
    // Tetrahedral 4-tap gradient
    const Vec3 k0{1, -1, -1}, k1{-1, -1, 1}, k2{-1, 1, -1}, k3{1, 1, 1};
    Vec3 g = k0 * f(p + k0 * h) + k1 * f(p + k1 * h) + k2 * f(p + k2 * h) + k3 * f(p + k3 * h);
    float l = g.length();
    return l > 1e-12f ? g / l : Vec3{0, 1, 0};
}

template <class Fn>
inline void parallelFor(int count, const Fn& fn) {
    unsigned hw = std::thread::hardware_concurrency();
    int nThreads = static_cast<int>(std::clamp(hw == 0 ? 4u : hw, 1u, 8u));
    if (count < 64 || nThreads == 1) {
        for (int i = 0; i < count; ++i) fn(i);
        return;
    }
    std::atomic<int> next{0};
    auto worker = [&]() {
        for (;;) {
            int i = next.fetch_add(16);
            if (i >= count) break;
            int e = std::min(i + 16, count);
            for (int j = i; j < e; ++j) fn(j);
        }
    };
    std::vector<std::thread> pool;
    for (int t = 1; t < nThreads; ++t) pool.emplace_back(worker);
    worker();
    for (auto& th : pool) th.join();
}

template <class F>
inline SdfMesh polygonize(const F& f, const Vec3& bmin, const Vec3& bmax, float cell, float lipschitz = 1.35f) {
    SdfMesh mesh;
    int nx = std::max(2, static_cast<int>(std::ceil((bmax.x - bmin.x) / cell)) + 1);
    int ny = std::max(2, static_cast<int>(std::ceil((bmax.y - bmin.y) / cell)) + 1);
    int nz = std::max(2, static_cast<int>(std::ceil((bmax.z - bmin.z) / cell)) + 1);
    const size_t NP = static_cast<size_t>(nx) * ny * nz;
    std::vector<float> val(NP, 1.0f);
    auto idxP = [&](int i, int j, int k) { return (static_cast<size_t>(k) * ny + j) * nx + i; };
    auto ptAt = [&](float i, float j, float k) { return Vec3{bmin.x + i * cell, bmin.y + j * cell, bmin.z + k * cell}; };

    // ---- Sparse two-level block evaluation (only near-surface blocks are densely sampled) ----
    const int CB = 16, FB = 4;
    int cbx = (nx + CB - 1) / CB, cby = (ny + CB - 1) / CB, cbz = (nz + CB - 1) / CB;
    auto fillRange = [&](int i0, int i1, int j0, int j1, int k0, int k1, float v) {
        for (int k = k0; k < k1; ++k)
            for (int j = j0; j < j1; ++j)
                for (int i = i0; i < i1; ++i) val[idxP(i, j, k)] = v;
    };
    auto testBlock = [&](int i0, int i1, int j0, int j1, int k0, int k1, float& dOut) {
        Vec3 c = ptAt(0.5f * (i0 + i1 - 1), 0.5f * (j0 + j1 - 1), 0.5f * (k0 + k1 - 1));
        float ex = (i1 - i0 - 1) * cell, ey = (j1 - j0 - 1) * cell, ez = (k1 - k0 - 1) * cell;
        float halfDiag = 0.5f * std::sqrt(ex * ex + ey * ey + ez * ez);
        dOut = f(c);
        return std::fabs(dOut) > halfDiag * lipschitz + cell * 1.5f;
    };
    parallelFor(cbx * cby * cbz, [&](int b) {
        int bi = b % cbx, bj = (b / cbx) % cby, bk = b / (cbx * cby);
        int i0 = bi * CB, j0 = bj * CB, k0 = bk * CB;
        int i1 = std::min(i0 + CB, nx), j1 = std::min(j0 + CB, ny), k1 = std::min(k0 + CB, nz);
        float d;
        if (testBlock(i0, i1, j0, j1, k0, k1, d)) { fillRange(i0, i1, j0, j1, k0, k1, d); return; }
        for (int sk = k0; sk < k1; sk += FB)
            for (int sj = j0; sj < j1; sj += FB)
                for (int si = i0; si < i1; si += FB) {
                    int ei = std::min(si + FB, i1), ej = std::min(sj + FB, j1), ek = std::min(sk + FB, k1);
                    float ds;
                    if (testBlock(si, ei, sj, ej, sk, ek, ds)) { fillRange(si, ei, sj, ej, sk, ek, ds); continue; }
                    for (int k = sk; k < ek; ++k)
                        for (int j = sj; j < ej; ++j)
                            for (int i = si; i < ei; ++i) val[idxP(i, j, k)] = f(ptAt(static_cast<float>(i), static_cast<float>(j), static_cast<float>(k)));
                }
    });

    // ---- Cell vertices (mass point of edge crossings) ----
    const int cx = nx - 1, cy = ny - 1, cz = nz - 1;
    std::vector<int32_t> cellVert(static_cast<size_t>(cx) * cy * cz, -1);
    auto idxC = [&](int i, int j, int k) { return (static_cast<size_t>(k) * cy + j) * cx + i; };
    static const int E[12][2] = {{0, 1}, {2, 3}, {4, 5}, {6, 7}, {0, 2}, {1, 3}, {4, 6}, {5, 7}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    for (int k = 0; k < cz; ++k) {
        for (int j = 0; j < cy; ++j) {
            for (int i = 0; i < cx; ++i) {
                float v[8];
                int mask = 0;
                for (int c = 0; c < 8; ++c) {
                    v[c] = val[idxP(i + (c & 1), j + ((c >> 1) & 1), k + ((c >> 2) & 1))];
                    if (v[c] < 0.0f) mask |= (1 << c);
                }
                if (mask == 0 || mask == 255) continue;
                Vec3 acc{0, 0, 0};
                int cnt = 0;
                for (const auto& e : E) {
                    float a = v[e[0]], b = v[e[1]];
                    if ((a < 0.0f) == (b < 0.0f)) continue;
                    float t = a / (a - b);
                    Vec3 pa{static_cast<float>(e[0] & 1), static_cast<float>((e[0] >> 1) & 1), static_cast<float>((e[0] >> 2) & 1)};
                    Vec3 pb{static_cast<float>(e[1] & 1), static_cast<float>((e[1] >> 1) & 1), static_cast<float>((e[1] >> 2) & 1)};
                    acc += pa + (pb - pa) * t;
                    ++cnt;
                }
                acc = acc / static_cast<float>(cnt);
                cellVert[idxC(i, j, k)] = static_cast<int32_t>(mesh.pos.size());
                mesh.pos.push_back(ptAt(i + acc.x, j + acc.y, k + acc.z));
            }
        }
    }
    if (mesh.pos.empty()) return mesh;

    // ---- Project vertices onto the true implicit surface & compute analytic normals ----
    mesh.nrm.resize(mesh.pos.size());
    parallelFor(static_cast<int>(mesh.pos.size()), [&](int vi) {
        Vec3 p = mesh.pos[vi];
        {
            Vec3 g = gradient(f, p, cell * 0.35f);
            float d = clamp(f(p), -cell * 0.6f, cell * 0.6f);
            p -= g * d;
        }
        mesh.pos[vi] = p;
        mesh.nrm[vi] = gradient(f, p, cell * 0.3f);
    });

    // ---- Quads across every sign-changing grid edge ----
    auto emitQuad = [&](int32_t a, int32_t b, int32_t c, int32_t d) {
        if (a < 0 || b < 0 || c < 0 || d < 0) return;
        const Vec3& pa = mesh.pos[a]; const Vec3& pb = mesh.pos[b];
        const Vec3& pc = mesh.pos[c]; const Vec3& pd = mesh.pos[d];
        Vec3 nsum = mesh.nrm[a] + mesh.nrm[b] + mesh.nrm[c] + mesh.nrm[d];
        auto tri = [&](int32_t x, int32_t y, int32_t z) {
            Vec3 n = (mesh.pos[y] - mesh.pos[x]).cross(mesh.pos[z] - mesh.pos[x]);
            if (n.dot(nsum) < 0.0f) std::swap(y, z);
            mesh.tris.push_back(static_cast<uint32_t>(x));
            mesh.tris.push_back(static_cast<uint32_t>(y));
            mesh.tris.push_back(static_cast<uint32_t>(z));
        };
        if ((pa - pc).lengthSq() <= (pb - pd).lengthSq()) { tri(a, b, c); tri(a, c, d); }
        else { tri(a, b, d); tri(b, c, d); }
    };
    for (int k = 0; k < nz; ++k) {
        for (int j = 0; j < ny; ++j) {
            for (int i = 0; i < nx; ++i) {
                bool s0 = val[idxP(i, j, k)] < 0.0f;
                if (i < cx && j >= 1 && k >= 1 && j < cy && k < cz) {
                    if (s0 != (val[idxP(i + 1, j, k)] < 0.0f))
                        emitQuad(cellVert[idxC(i, j - 1, k - 1)], cellVert[idxC(i, j, k - 1)], cellVert[idxC(i, j, k)], cellVert[idxC(i, j - 1, k)]);
                }
                if (j < cy && i >= 1 && k >= 1 && i < cx && k < cz) {
                    if (s0 != (val[idxP(i, j + 1, k)] < 0.0f))
                        emitQuad(cellVert[idxC(i - 1, j, k - 1)], cellVert[idxC(i, j, k - 1)], cellVert[idxC(i, j, k)], cellVert[idxC(i - 1, j, k)]);
                }
                if (k < cz && i >= 1 && j >= 1 && i < cx && j < cy) {
                    if (s0 != (val[idxP(i, j, k + 1)] < 0.0f))
                        emitQuad(cellVert[idxC(i - 1, j - 1, k)], cellVert[idxC(i, j - 1, k)], cellVert[idxC(i, j, k)], cellVert[idxC(i - 1, j, k)]);
                }
            }
        }
    }
    return mesh;
}

// Ray-march from outside toward an SDF to find its surface (used to place accessories on garments)
template <class F>
inline Vec3 marchToSurface(const F& f, const Vec3& from, const Vec3& dir, float maxDist = 1.0f) {
    float t = 0.0f;
    Vec3 d = dir.normalized();
    for (int i = 0; i < 128 && t < maxDist; ++i) {
        float s = f(from + d * t);
        if (s < 0.0002f) break;
        t += std::max(s * 0.8f, 0.0002f);
    }
    return from + d * t;
}

} // namespace meridian::sdf
