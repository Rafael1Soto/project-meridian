#pragma once

#include "math_types.hpp"
#include <cmath>
#include <cstdint>

namespace meridian {

// Deterministic high-quality hash & noise utilities for photorealistic procedural
// aerospace PBR materials (Kapton MLI crinkles, silica ceramic tiles, craters, regolith, clouds).
namespace noise {

inline uint32_t hashU32(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

inline uint32_t hash2(int32_t x, int32_t y, uint32_t seed = 0) {
    uint32_t h = seed ^ (static_cast<uint32_t>(x) * 374761393u) ^ (static_cast<uint32_t>(y) * 668265263u);
    return hashU32(h);
}

inline uint32_t hash3(int32_t x, int32_t y, int32_t z, uint32_t seed = 0) {
    uint32_t h = seed ^ (static_cast<uint32_t>(x) * 374761393u)
                      ^ (static_cast<uint32_t>(y) * 668265263u)
                      ^ (static_cast<uint32_t>(z) * 2147483647u);
    return hashU32(h);
}

inline float hashFloat2(int32_t x, int32_t y, uint32_t seed = 0) {
    return static_cast<float>(hash2(x, y, seed) & 0x00FFFFFFu) / 16777216.0f;
}

inline float hashFloat3(int32_t x, int32_t y, int32_t z, uint32_t seed = 0) {
    return static_cast<float>(hash3(x, y, z, seed) & 0x00FFFFFFu) / 16777216.0f;
}

inline int wrapCoord(int v, int period) {
    if (period <= 0) return v;
    int r = v % period;
    return r < 0 ? r + period : r;
}

// Tileable 2D value noise (period > 0 makes seamless textures!)
inline float value2D(float x, float y, int period = 0, uint32_t seed = 0) {
    int ix = static_cast<int>(std::floor(x));
    int iy = static_cast<int>(std::floor(y));
    float fx = x - ix;
    float fy = y - iy;
    float ux = fx * fx * (3.0f - 2.0f * fx);
    float uy = fy * fy * (3.0f - 2.0f * fy);

    int x0 = wrapCoord(ix, period);
    int x1 = wrapCoord(ix + 1, period);
    int y0 = wrapCoord(iy, period);
    int y1 = wrapCoord(iy + 1, period);

    float a = hashFloat2(x0, y0, seed);
    float b = hashFloat2(x1, y0, seed);
    float c = hashFloat2(x0, y1, seed);
    float d = hashFloat2(x1, y1, seed);
    return lerp(lerp(a, b, ux), lerp(c, d, ux), uy);
}

inline float fbm2D(float x, float y, int octaves, int basePeriod = 0, uint32_t seed = 0) {
    float sum = 0.0f;
    float amp = 0.5f;
    float freq = 1.0f;
    float norm = 0.0f;
    for (int i = 0; i < octaves; ++i) {
        int p = basePeriod > 0 ? basePeriod * static_cast<int>(freq) : 0;
        sum += amp * value2D(x * freq, y * freq, p, seed + static_cast<uint32_t>(i * 97));
        norm += amp;
        amp *= 0.5f;
        freq *= 2.0f;
    }
    return sum / norm;
}

// Tileable 2D Voronoi/Worley returning F1, F2, and cell ID (ideal for Kapton foil crinkles & craters!)
struct VoronoiResult {
    float f1 = 10.0f;
    float f2 = 10.0f;
    float cellId = 0.0f;
    float dx = 0.0f, dy = 0.0f;
};

inline VoronoiResult voronoi2D(float x, float y, int period, uint32_t seed = 0) {
    int ix = static_cast<int>(std::floor(x));
    int iy = static_cast<int>(std::floor(y));
    VoronoiResult res;
    for (int oy = -1; oy <= 1; ++oy) {
        for (int ox = -1; ox <= 1; ++ox) {
            int cx = wrapCoord(ix + ox, period);
            int cy = wrapCoord(iy + oy, period);
            float px = static_cast<float>(ix + ox) + 0.15f + 0.70f * hashFloat2(cx, cy, seed + 11u);
            float py = static_cast<float>(iy + oy) + 0.15f + 0.70f * hashFloat2(cx, cy, seed + 29u);
            float ddx = px - x;
            float ddy = py - y;
            float dist = std::sqrt(ddx * ddx + ddy * ddy);
            if (dist < res.f1) {
                res.f2 = res.f1;
                res.f1 = dist;
                res.dx = ddx;
                res.dy = ddy;
                res.cellId = hashFloat2(cx, cy, seed + 53u);
            } else if (dist < res.f2) {
                res.f2 = dist;
            }
        }
    }
    return res;
}

// 3D value noise for seamless 3D asteroid displacement, craters, and planetary surfaces
inline float value3D(const Vec3& p, uint32_t seed = 0) {
    int ix = static_cast<int>(std::floor(p.x));
    int iy = static_cast<int>(std::floor(p.y));
    int iz = static_cast<int>(std::floor(p.z));
    float fx = p.x - ix;
    float fy = p.y - iy;
    float fz = p.z - iz;
    float ux = fx * fx * (3.0f - 2.0f * fx);
    float uy = fy * fy * (3.0f - 2.0f * fy);
    float uz = fz * fz * (3.0f - 2.0f * fz);

    auto h = [&](int dx, int dy, int dz) { return hashFloat3(ix + dx, iy + dy, iz + dz, seed); };
    float n000 = h(0, 0, 0), n100 = h(1, 0, 0), n010 = h(0, 1, 0), n110 = h(1, 1, 0);
    float n001 = h(0, 0, 1), n101 = h(1, 0, 1), n011 = h(0, 1, 1), n111 = h(1, 1, 1);

    float nx00 = lerp(n000, n100, ux);
    float nx10 = lerp(n010, n110, ux);
    float nx01 = lerp(n001, n101, ux);
    float nx11 = lerp(n011, n111, ux);
    float nxy0 = lerp(nx00, nx10, uy);
    float nxy1 = lerp(nx01, nx11, uy);
    return lerp(nxy0, nxy1, uz);
}

inline float fbm3D(const Vec3& p, int octaves, uint32_t seed = 0) {
    float sum = 0.0f;
    float amp = 0.5f;
    float freq = 1.0f;
    float norm = 0.0f;
    for (int i = 0; i < octaves; ++i) {
        sum += amp * value3D(p * freq, seed + static_cast<uint32_t>(i * 131));
        norm += amp;
        amp *= 0.5f;
        freq *= 2.03f;
    }
    return sum / norm;
}

inline float ridged3D(const Vec3& p, int octaves, uint32_t seed = 0) {
    float sum = 0.0f;
    float amp = 0.5f;
    float freq = 1.0f;
    float norm = 0.0f;
    for (int i = 0; i < octaves; ++i) {
        float n = value3D(p * freq, seed + static_cast<uint32_t>(i * 173));
        float r = 1.0f - std::fabs(n * 2.0f - 1.0f);
        sum += amp * (r * r);
        norm += amp;
        amp *= 0.5f;
        freq *= 2.1f;
    }
    return sum / norm;
}

inline float craters3D(const Vec3& p, float scale, uint32_t seed = 0) {
    Vec3 q = p * scale;
    int ix = static_cast<int>(std::floor(q.x));
    int iy = static_cast<int>(std::floor(q.y));
    int iz = static_cast<int>(std::floor(q.z));
    float minDist = 10.0f;
    float rimHeight = 0.0f;
    for (int dz = -1; dz <= 1; ++dz) {
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                int cx = ix + dx, cy = iy + dy, cz = iz + dz;
                float px = cx + 0.15f + 0.7f * hashFloat3(cx, cy, cz, seed + 3);
                float py = cy + 0.15f + 0.7f * hashFloat3(cx, cy, cz, seed + 17);
                float pz = cz + 0.15f + 0.7f * hashFloat3(cx, cy, cz, seed + 41);
                float radius = 0.25f + 0.40f * hashFloat3(cx, cy, cz, seed + 79);
                float d = (Vec3(px, py, pz) - q).length() / radius;
                if (d < minDist) {
                    minDist = d;
                    if (d < 1.0f) {
                        // Bowl depression + subtle raised rim
                        float bowl = (d * d - 1.0f) * 0.85f;
                        float rim = std::exp(-std::pow((d - 0.92f) * 5.0f, 2.0f)) * 0.28f;
                        rimHeight = bowl + rim;
                    } else if (d < 1.35f) {
                        rimHeight = std::exp(-std::pow((d - 0.92f) * 4.5f, 2.0f)) * 0.28f;
                    } else {
                        rimHeight = 0.0f;
                    }
                }
            }
        }
    }
    return rimHeight;
}

} // namespace noise
} // namespace meridian
