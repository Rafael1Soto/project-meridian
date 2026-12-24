#pragma once

#include "mesh_builder.hpp"
#include "sdf_sculpt.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace meridian {

// ============================================================================
//  PROJECT MERIDIAN — PHOTOREAL HUMAN ANATOMY SCULPTOR (SDF DIGITAL CLAY)
//  Anthropometrically-proportioned implicit sculpts for:
//   * Head & face: cranium, brow ridge, orbital sockets, real eyelid shells with
//     almond palpebral fissures, nasal dorsum/tip/alae/nostrils, philtrum,
//     cupid's-bow lips with stomion slit, mandible/chin, sculpted ears, neck,
//     sternocleidomastoids & Adam's apple
//   * Scalp-grown hair volumes (5 styles) with strand-clump ridges & flow UVs
//   * Fully articulated anatomical hands (phalanges, knuckles, thenar pads)
//   * Muscle-driven body (pecs, scapulae, deltoids, biceps, quads, calves)
//   * Garments draped over the body with procedural compression folds
//   * Molded magnetic boots with tread soles
// ============================================================================

struct AnatomyParams {
    float slim = 0.35f;      // 0 broad masculine .. 1 slender feminine
    float masc = 0.65f;
    float jaw = 0.55f;       // 0.25..0.85
    float cheek = 0.5f;      // 0.2..0.85
    int hairStyle = 1;
    int facialHair = 1;
    uint32_t seed = 1u;
};

// Bind-pose skeleton (character space, metres, feet on Y=0, facing -Z)
struct HumanBindPose {
    std::array<Mat4, 19> bone;
    std::array<Mat4, 19> inv;
    std::array<Vec3, 19> joint;
    Vec3 armDir[2];
    Vec3 headCenter{0, 1.68f, -0.005f};
};

inline Mat4 rigidInverse(const Mat4& m) {
    Mat4 r;
    for (int c = 0; c < 3; ++c)
        for (int rr = 0; rr < 3; ++rr) r.at(c, rr) = m.at(rr, c);
    Vec3 t{m.m[12], m.m[13], m.m[14]};
    for (int rr = 0; rr < 3; ++rr) r.at(3, rr) = -(r.at(0, rr) * t.x + r.at(1, rr) * t.y + r.at(2, rr) * t.z);
    r.m[3] = r.m[7] = r.m[11] = 0.0f;
    r.m[15] = 1.0f;
    return r;
}

// Skeleton constants shared with the runtime FK (NpcRendererCreator::evaluateSkeleton)
inline float npcShoulderHalf(float slim) { return lerp(0.182f, 0.160f, clamp(slim, 0.0f, 1.0f)); }
inline float npcHipHalf(float slim) { return lerp(0.102f, 0.108f, clamp(slim, 0.0f, 1.0f)); }
constexpr float kNpcArmBindRoll = 0.30f;

// Bind pose: identity joint rotations except a relaxed A-pose for the arms
inline HumanBindPose makeBindPose(float slim) {
    HumanBindPose bp;
    float hipHalf = npcHipHalf(slim), shHalf = npcShoulderHalf(slim);
    auto T = [](const Vec3& t, const Quat& q) { return Mat4::trs(t, q, {1, 1, 1}); };
    const Quat I = Quat::identity();
    std::array<Mat4, 19>& M = bp.bone;
    M[0] = T({0, 0.945f, 0}, I);
    M[1] = M[0] * T({0, 0.085f, 0}, I);
    M[2] = M[1] * T({0, 0.195f, 0}, I);
    M[3] = M[2] * T({0, 0.274f, 0.005f}, I);
    M[4] = M[3] * T({0, 0.100f, 0.012f}, I);
    M[5] = M[2] * T({-shHalf, 0.225f, 0.002f}, I);
    M[6] = M[5] * T({0, 0, 0}, Quat::fromEuler(0, 0, -kNpcArmBindRoll));
    M[7] = M[6] * T({0, -0.285f, 0}, I);
    M[8] = M[7] * T({0, -0.265f, 0}, I);
    M[9] = M[2] * T({shHalf, 0.225f, 0.002f}, I);
    M[10] = M[9] * T({0, 0, 0}, Quat::fromEuler(0, 0, kNpcArmBindRoll));
    M[11] = M[10] * T({0, -0.285f, 0}, I);
    M[12] = M[11] * T({0, -0.265f, 0}, I);
    M[13] = M[0] * T({-hipHalf, -0.020f, 0}, I);
    M[14] = M[13] * T({0, -0.430f, 0}, I);
    M[15] = M[14] * T({0, -0.415f, 0}, I);
    M[16] = M[0] * T({hipHalf, -0.020f, 0}, I);
    M[17] = M[16] * T({0, -0.430f, 0}, I);
    M[18] = M[17] * T({0, -0.415f, 0}, I);
    for (size_t i = 0; i < 19; ++i) {
        bp.inv[i] = rigidInverse(M[i]);
        bp.joint[i] = Vec3{M[i].m[12], M[i].m[13], M[i].m[14]};
    }
    bp.armDir[0] = M[6].transformDir({0, -1, 0}).normalized();
    bp.armDir[1] = M[10].transformDir({0, -1, 0}).normalized();
    bp.headCenter = bp.joint[4] + Vec3{0.0f, 0.081f, -0.022f};
    return bp;
}

// Linear multiplier -> shader vertex-colour space (shader applies pow(vColor, 1.8))
inline Vec4 paintToVColor(const Vec3& m, float a = 0.0f) {
    return {std::pow(std::max(m.x, 0.0f), 1.0f / 1.8f), std::pow(std::max(m.y, 0.0f), 1.0f / 1.8f), std::pow(std::max(m.z, 0.0f), 1.0f / 1.8f), a};
}
inline Vec3 srgbToLin(const Vec3& c) { return {std::pow(c.x, 2.2f), std::pow(c.y, 2.2f), std::pow(c.z, 2.2f)}; }

// ============================================================================
//  HEAD & FACE SCULPT (head-local: origin between the eyes at mid-depth)
// ============================================================================
struct HeadSculpt {
    float m = 0.65f, wS = 1.0f, jw = 1.0f, lf = 1.0f, nw = 1.0f, neckW = 1.0f, cheekY = 0.0f, browR = 0.010f;
    Vec3 eyeC{0.0322f, 0.0f, -0.0705f};
    float eyeR = 0.0122f;

    void init(const AnatomyParams& ap) {
        m = clamp(ap.masc, 0.0f, 1.0f);
        wS = lerp(0.965f, 1.02f, m);
        jw = lerp(0.86f, 1.10f, clamp((ap.jaw - 0.25f) / 0.6f, 0.0f, 1.0f)) * lerp(0.93f, 1.04f, m);
        lf = lerp(1.18f, 0.96f, m);
        nw = lerp(0.90f, 1.06f, m);
        neckW = lerp(0.84f, 1.0f, m);
        cheekY = (ap.cheek - 0.5f) * 0.012f;
        browR = lerp(0.0080f, 0.0112f, m);
    }

    static float upperEl(float az) { return 0.285f * std::pow(std::max(std::cos(az * 1.12f), 0.0f), 0.55f) + 0.05f * az - 0.01f; }
    static float lowerEl(float az) { return -0.265f * std::pow(std::max(std::cos(az * 1.12f), 0.0f), 0.85f) + 0.04f * az + 0.02f; }

    // Eyelid shell around the eyeball with an almond aperture (q: mirrored, x >= 0 lateral)
    float eyelid(const Vec3& q) const {
        Vec3 e = q - eyeC;
        float r = e.length();
        float sh = std::fabs(r - (eyeR + 0.0011f)) - 0.0010f;
        float horiz = std::sqrt(e.x * e.x + e.z * e.z);
        float az = std::atan2(e.x, -e.z);
        float el = std::atan2(e.y, std::max(horiz, 1e-6f));
        float open = std::min(std::min(upperEl(az) - el, el - lowerEl(az)), 1.30f - std::fabs(az - 0.03f));
        float lid = sdf::smax(sh, open * eyeR, 0.0007f);
        return std::max(lid, e.z - 0.003f);
    }

    float lips(const Vec3& p, const Vec3& q) const {
        // Lip volumes live in a coordinate frame bent around the dental arch (corners recede)
        Vec3 c{q.x, p.y, p.z + 15.0f * q.x * q.x};
        float bow = 0.0011f * std::exp(-((q.x - 0.0062f) * (q.x - 0.0062f)) / (2.0f * 0.0032f * 0.0032f)); // cupid's bow peaks
        float ul = sdf::ellipsoid(c, {0.0f, -0.0662f + bow * 0.5f, -0.0886f}, {0.0232f, 0.0042f * lf + bow * 0.5f, 0.0052f * lf});
        float ll = sdf::ellipsoid(c, {0.0f, -0.0770f, -0.0878f}, {0.0200f, 0.0056f * lf, 0.0060f * lf});
        return 0.85f * std::min(ul, ll);
    }

    float ear(const Vec3& q) const {
        Vec3 ec{0.0752f, -0.010f, 0.0145f};
        const Vec3 U{0.0f, 0.966f, 0.259f};
        const Vec3 N = Vec3{0.94f, 0.0f, -0.34f}.normalized();
        const Vec3 B = U.cross(N).normalized();
        Vec3 d = q - ec;
        Vec3 L{d.dot(B), d.dot(U), d.dot(N)};
        float outer = sdf::ellipsoid(L, {0.0f, 0.002f, 0.0045f}, {0.0175f, 0.0300f, 0.0075f});
        float lobe = sdf::ellipsoid(L, {0.0015f, -0.0235f, 0.0035f}, {0.0085f, 0.0095f, 0.0042f});
        float e = sdf::smin(outer, lobe, 0.004f);
        // Helix rim, scapha groove & concha bowl
        float concha = sdf::ellipsoid(L, {-0.0015f, -0.0060f, 0.0105f}, {0.0080f, 0.0110f, 0.0060f});
        float scapha = sdf::ellipsoid(L, {0.0025f, 0.0080f, 0.0118f}, {0.0115f, 0.0175f, 0.0040f});
        e = sdf::smax(e, -concha, 0.0025f);
        e = sdf::smax(e, -scapha, 0.0015f);
        // Canal shadow pit
        e = sdf::smax(e, -sdf::sphere(L, {-0.0045f, -0.0055f, 0.0060f}, 0.0030f), 0.0015f);
        return e;
    }

    // Neck column + sternocleidomastoids (no trapezius): what a collar wraps around
    float neckColumn(const Vec3& p, const Vec3& q) const {
        float n = sdf::roundCone(p, {0.0f, -0.240f, 0.026f}, {0.0f, -0.060f, 0.030f}, 0.063f * neckW, 0.051f * neckW);
        return sdf::smin(n, sdf::roundCone(q, {0.050f, -0.050f, 0.030f}, {0.013f, -0.205f, -0.030f}, 0.0115f, 0.0100f), 0.014f);
    }
    float neck(const Vec3& p, const Vec3& q) const {
        float n = neckColumn(p, q);
        n = sdf::smin(n, sdf::roundCone(q, {0.0f, -0.205f, 0.045f}, {0.090f, -0.250f, 0.030f}, 0.036f, 0.030f), 0.035f);
        if (m > 0.45f) n = sdf::smin(n, sdf::ellipsoid(p, {0.0f, -0.128f, -0.0395f * neckW}, {0.0085f, 0.0125f, 0.0070f * (m - 0.2f)}), 0.010f);
        return n;
    }

    float operator()(const Vec3& p) const {
        Vec3 q{std::fabs(p.x), p.y, p.z};
        // Cranium + forehead + occiput
        float d = sdf::ellipsoid(p, {0.0f, 0.028f, 0.010f}, {0.0735f * wS, 0.092f, 0.099f});
        d = sdf::smin(d, sdf::ellipsoid(p, {0.0f, 0.042f, -0.028f}, {0.0655f * wS, 0.066f, 0.0615f}), 0.020f);
        d = sdf::smin(d, sdf::ellipsoid(p, {0.0f, -0.022f, 0.058f}, {0.060f * wS, 0.050f, 0.046f}), 0.025f);
        // Midface (maxilla) & lower face fill
        d = sdf::smin(d, sdf::ellipsoid(p, {0.0f, -0.030f, -0.048f}, {0.056f, 0.050f, 0.040f}), 0.028f);
        d = sdf::smin(d, sdf::ellipsoid(p, {0.0f, -0.070f, -0.053f}, {0.050f, 0.040f, 0.039f}), 0.022f);
        // Dental-arch muzzle: the convex orbicularis mound the lips sit on (no "duck-bill" lips)
        d = sdf::smin(d, sdf::ellipsoid(p, {0.0f, -0.0700f, -0.0640f}, {0.0330f, 0.0270f, 0.0275f}), 0.016f);
        // Mandible: ramus + body + chin
        Vec3 gon{0.0505f * jw, -0.070f, -0.004f};
        float jaw = sdf::roundCone(q, gon, {0.0140f, -0.1040f, -0.0700f}, 0.0175f, 0.0150f);
        jaw = sdf::smin(jaw, sdf::roundCone(q, gon, {0.0600f, -0.030f, 0.010f}, 0.0170f, 0.0140f), 0.012f);
        jaw = sdf::smin(jaw, sdf::ellipsoid(p, {0.0f, -0.1030f, -0.0745f}, {0.0205f + 0.004f * m, 0.0170f, 0.0160f}), 0.012f);
        d = sdf::smin(d, jaw, 0.030f);
        // Cheekbones (zygomatic) & buccal fat
        d = sdf::smin(d, sdf::ellipsoid(q, {0.0480f, -0.0120f + cheekY, -0.0540f}, {0.0215f, 0.0150f, 0.0235f}), 0.026f);
        d = sdf::smin(d, sdf::ellipsoid(q, {0.0420f, -0.0500f, -0.0490f}, {0.0180f, 0.0210f, 0.0180f}), 0.020f);
        // Supraorbital brow ridge & temple hollow
        d = sdf::smin(d, sdf::roundCone(q, {0.0f, 0.0215f, -0.0865f}, {0.0500f, 0.0250f, -0.0700f}, browR, 0.0070f), 0.012f);
        d = sdf::smax(d, -sdf::ellipsoid(q, {0.0760f, 0.0250f, -0.0450f}, {0.0080f, 0.0200f, 0.0160f}), 0.020f);
        // Orbital socket, eyelid shells & exact eyeball pocket
        if ((q - Vec3{0.0335f, 0.0030f, -0.0780f}).length() < 0.034f + std::max(d, 0.0f)) {
            d = sdf::smax(d, -sdf::ellipsoid(q, {0.0335f, 0.0030f, -0.0790f}, {0.0200f, 0.0130f, 0.0115f}), 0.010f);
            d = sdf::smin(d, eyelid(q), 0.0035f);
            {
                Vec3 e = q - eyeC;
                float az = std::atan2(e.x, -e.z);
                if (std::fabs(az - 0.05f) < 1.15f) {
                    float el = std::atan2(e.y, std::sqrt(e.x * e.x + e.z * e.z));
                    float creaseEl = upperEl(az) + 0.36f;
                    float fade = 1.0f - smoothstep(0.75f, 1.15f, std::fabs(az - 0.05f));
                    float ga = (el - creaseEl) * eyeR * 1.4f, gb = e.length() - (eyeR + 0.0050f);
                    float g = std::sqrt(ga * ga + gb * gb) - 0.0006f * fade;
                    d = sdf::smax(d, -g, 0.0022f * fade + 1e-5f);
                }
            }
            d = sdf::smax(d, -((q - eyeC).length() - (eyeR + 0.0002f)), 0.0008f);
        }
        // Nose: dorsum, tip, alae, sidewalls (bounded feature group)
        const float dPos = std::max(d, 0.0f);
        if ((p - Vec3{0.0f, -0.024f, -0.094f}).length() < 0.040f + dPos + 0.008f) {
            float nose = sdf::roundCone(p, {0.0f, 0.0040f, -0.0860f}, {0.0f, -0.0340f, -0.1030f}, 0.0062f, 0.0085f * nw);
            nose = sdf::smin(nose, sdf::ellipsoid(p, {0.0f, -0.0380f, -0.1015f}, {0.0105f * nw, 0.0095f, 0.0095f}), 0.006f);
            nose = sdf::smin(nose, sdf::ellipsoid(q, {0.0125f * nw, -0.0440f, -0.0925f}, {0.0080f, 0.0072f, 0.0090f}), 0.005f);
            nose = sdf::smin(nose, sdf::roundCone(q, {0.0060f, -0.0050f, -0.0840f}, {0.0110f * nw, -0.0360f, -0.0900f}, 0.0060f, 0.0075f), 0.006f);
            d = sdf::smin(d, nose, 0.008f);
            d = sdf::smax(d, -sdf::ellipsoid(q, {0.0066f * nw, -0.0485f, -0.0965f}, {0.0036f, 0.0022f, 0.0055f}), 0.0015f);
            // Alar crease
            d = sdf::smax(d, -sdf::capsule(q, {0.0195f * nw, -0.0390f, -0.0905f}, {0.0200f * nw, -0.0470f, -0.0905f}, 0.0007f), 0.0030f);
        }
        // Lips, stomion slit, philtrum, labiomental fold (bounded feature group)
        if ((p - Vec3{0.0f, -0.074f, -0.088f}).length() < 0.046f + std::max(d, 0.0f) + 0.010f) {
            d = sdf::smin(d, lips(p, q), 0.0035f);
            float slitY = -0.0712f + 0.0010f * (q.x / 0.0235f) * (q.x / 0.0235f);
            float slit = std::max(std::fabs(p.y - slitY) - 0.00045f, q.x - 0.0238f);
            slit = std::max(slit, p.z + 15.0f * q.x * q.x + 0.0815f);
            d = sdf::smax(d, -slit, 0.0012f);
            d = sdf::smax(d, -sdf::roundCone(p, {0.0f, -0.0520f, -0.0960f}, {0.0f, -0.0600f, -0.0975f}, 0.0012f, 0.0016f), 0.0030f);
            // Mentalis chin pad (its upper edge forms the soft labiomental fold)
            d = sdf::smin(d, sdf::ellipsoid(p, {0.0f, -0.1035f, -0.0840f}, {0.0170f, 0.0120f, 0.0085f}), 0.012f);
            // (nasolabial fold is painted as cavity shading; a carved groove read as a scar)
        }
        // Ears & neck
        if ((q - Vec3{0.0752f, -0.010f, 0.0145f}).length() < 0.036f + std::max(d, 0.0f) + 0.006f) d = sdf::smin(d, ear(q), 0.006f);
        d = sdf::smin(d, neck(p, q), 0.018f);
        (void)dPos;
        return d;
    }

    // ---------------- Skin pigment painting (returns linear multiplier) ----------------
    Vec3 paint(const Vec3& p, const Vec3& n, const Vec3& skinLin, const Vec3& hairLin, int facialHair,
               float browMaskOut[1], float hairScalp) const {
        Vec3 q{std::fabs(p.x), p.y, p.z};
        Vec3 c{1.0f, 1.0f, 1.0f};
        auto mixc = [&](const Vec3& tgt, float t) { c = lerp(c, tgt, clamp(t, 0.0f, 1.0f)); };
        float front = smoothstep(0.0f, -0.05f, p.z);

        // Macro mottling & capillary warmth
        float macro = sdf::fbm(p * 38.0f, 3, 77u);
        c = c * (0.97f + 0.06f * macro);
        float micro = sdf::vnoise(p * 420.0f, 79u);
        c = Vec3{c.x * (0.985f + 0.03f * micro), c.y * (0.975f + 0.04f * micro), c.z * (0.97f + 0.05f * micro)};
        // Lips (vermilion)
        float ld = lips(p, q);
        float lipM = (1.0f - smoothstep(-0.0003f, 0.0011f, ld)) * front;
        mixc(Vec3{0.74f, 0.42f, 0.42f}, lipM * 0.85f);
        // Cheek / nose / ear flush
        float blush = std::exp(-((q.x - 0.044f) * (q.x - 0.044f) + (p.y + 0.030f) * (p.y + 0.030f)) / (2.0f * 0.016f * 0.016f)) * front;
        float noseFlush = std::exp(-(q.x * q.x + (p.y + 0.040f) * (p.y + 0.040f)) / (2.0f * 0.010f * 0.010f)) * front;
        mixc(Vec3{1.0f, 0.80f, 0.78f}, blush * 0.45f + noseFlush * 0.35f);
        float earM = 1.0f - smoothstep(0.0f, 0.004f, ear(q));
        mixc(Vec3{1.0f, 0.74f, 0.70f}, earM * 0.45f);
        // Periorbital: darker under-eye, pinker lids, caruncle at the inner canthus
        Vec3 e = q - eyeC;
        float er = e.length();
        float lidM = (1.0f - smoothstep(eyeR + 0.0010f, eyeR + 0.0065f, er)) * front;
        mixc(Vec3{0.86f, 0.70f, 0.70f}, lidM * 0.55f);
        float underEye = std::exp(-((q.x - 0.031f) * (q.x - 0.031f) / (2.0f * 0.010f * 0.010f) + (p.y + 0.014f) * (p.y + 0.014f) / (2.0f * 0.005f * 0.005f))) * front;
        mixc(Vec3{0.80f, 0.72f, 0.80f}, underEye * 0.35f);
        float car = std::exp(-((q.x - 0.0185f) * (q.x - 0.0185f) + (p.y + 0.001f) * (p.y + 0.001f)) / (2.0f * 0.0022f * 0.0022f)) * front;
        mixc(Vec3{1.0f, 0.52f, 0.52f}, car * 0.8f);
        // Nostrils (deep cavity)
        float nos = 1.0f - smoothstep(0.0f, 0.0025f, sdf::ellipsoid(q, {0.0066f * nw, -0.0485f, -0.0965f}, {0.0036f, 0.0022f, 0.0055f}));
        c = c * (1.0f - 0.75f * nos);
        // Eyebrows (painted base under strand geometry)
        float bt = clamp((q.x - 0.010f) / 0.044f, 0.0f, 1.0f);
        float byc = 0.0236f + std::sin(bt * 3.14159f) * lerp(0.0048f, 0.0034f, m) - bt * 0.0020f;
        float bh = lerp(0.0044f, 0.0017f, bt) * lerp(0.85f, 1.15f, m);
        float browM = (1.0f - smoothstep(bh * 0.55f, bh * 1.25f, std::fabs(p.y - byc))) *
                      smoothstep(0.006f, 0.012f, q.x) * (1.0f - smoothstep(0.050f, 0.058f, q.x)) * smoothstep(-0.055f, -0.075f, p.z);
        float browStrand = 0.65f + 0.35f * sdf::vnoise(Vec3{q.x * 2400.0f, p.y * 700.0f, 0.0f}, 31u);
        browMaskOut[0] = browM;
        Vec3 hairRel{hairLin.x / std::max(skinLin.x, 1e-4f), hairLin.y / std::max(skinLin.y, 1e-4f), hairLin.z / std::max(skinLin.z, 1e-4f)};
        mixc(hairRel, browM * browStrand * 0.80f);
        // Beard shadow / stubble
        if (facialHair >= 1) {
            float beard = beardMask(p, q, ld);
            float speck = smoothstep(0.35f, 0.75f, sdf::vnoise(p * 2600.0f, 91u));
            float amt = beard * (facialHair == 1 ? 0.32f : 0.70f) * (0.45f + 0.55f * speck);
            mixc(lerp(Vec3{0.62f, 0.62f, 0.66f}, hairRel, 0.5f), amt);
        }
        // Scalp hair density (hair grows from the skin rather than sitting on it)
        if (hairScalp > 0.001f) {
            float strand = 0.55f + 0.45f * sdf::vnoise(p * 1900.0f, 57u);
            mixc(hairRel, hairScalp * strand);
        }
        // Cavity ambient occlusion from the SDF
        float occ = 0.0f;
        float slope = std::max((*this)(p + n * 0.0009f) / 0.0009f, 0.25f); // normalise non-Euclidean SDF scale
        for (int i = 1; i <= 4; ++i) {
            float h = 0.0018f * static_cast<float>(i);
            occ += (h * slope - (*this)(p + n * h)) / static_cast<float>(i);
        }
        float ao = clamp(1.0f - occ * 95.0f, 0.45f, 1.0f);
        c = c * ao;
        (void)skinLin;
        return c;
    }

    float beardMask(const Vec3& p, const Vec3& q, float lipD) const {
        float cheekLine = lerp(-0.052f, -0.002f, smoothstep(0.028f, 0.074f, q.x)) - 0.006f * std::sin(clamp((q.x - 0.028f) / 0.046f, 0.0f, 1.0f) * PIf);
        float upper = 1.0f - smoothstep(cheekLine - 0.006f, cheekLine + 0.004f, p.y);
        float neckLine = -0.132f + 0.060f * smoothstep(-0.03f, 0.03f, p.z);
        float lower = smoothstep(neckLine - 0.004f, neckLine + 0.008f, p.y);
        float frontish = 1.0f - smoothstep(0.004f, 0.030f, p.z + (p.y + 0.02f) * 0.35f);
        float lipCut = smoothstep(0.0012f, 0.0035f, lipD);
        // Mustache band above the upper lip
        float stache = (1.0f - smoothstep(0.024f, 0.030f, q.x)) * smoothstep(-0.064f, -0.060f, p.y) * (1.0f - smoothstep(-0.053f, -0.049f, p.y));
        float noseCut = 1.0f - (1.0f - smoothstep(0.0f, 0.004f, sdf::ellipsoid(q, {0.0125f * nw, -0.0440f, -0.0925f}, {0.0100f, 0.0090f, 0.0110f})));
        return clamp(std::max(upper * lower * frontish, stache) * lipCut * noseCut, 0.0f, 1.0f);
    }
};

// ============================================================================
//  SCALP-GROWN HAIR & FACIAL HAIR VOLUMES
// ============================================================================
struct HairSculpt {
    const HeadSculpt* head = nullptr;
    int style = 1;
    float masc = 0.65f;
    Vec3 pole{0.0f, 0.41f, -0.91f};
    Vec3 e1{1, 0, 0}, e2{0, 0, 1};

    void init(const HeadSculpt* h, int st, float m) {
        head = h; style = st; masc = m;
        pole = (style == 1 || style == 2) ? Vec3{0.0f, 0.42f, -0.91f}.normalized() : Vec3{0.12f, 1.0f, 0.42f}.normalized();
        e1 = pole.cross(Vec3{1, 0, 0}).normalized();
        e2 = pole.cross(e1).normalized();
    }

    float hairline(const Vec3& p) const {
        // Widened sideburns (a narrow V reads as a spike on the mesh)
        static const float T[12] = {0.00f, 0.35f, 0.62f, 0.95f, 1.18f, 1.30f, 1.44f, 1.58f, 1.80f, 2.10f, 2.50f, 3.1416f};
        static const float H[12] = {0.074f, 0.076f, 0.062f, 0.044f, 0.016f, -0.020f, -0.022f, 0.012f, 0.028f, 0.010f, -0.045f, -0.078f};
        float th = std::atan2(std::fabs(p.x), -p.z);
        int i = 0;
        while (i < 10 && th > T[i + 1]) ++i;
        float t = smoothstep(T[i], T[i + 1], th);
        float h = lerp(H[i], H[i + 1], t);
        if (i <= 2) h += 0.008f * masc * smoothstep(0.30f, 0.62f, th) * (1.0f - smoothstep(0.62f, 0.95f, th));
        if (style == 3) h -= 0.016f * (1.0f - smoothstep(0.2f, 0.9f, th));
        h += (sdf::vnoise(Vec3{th * 22.0f, 0.0f, 0.0f}, 13u) - 0.5f) * 0.004f;
        return h;
    }
    float inHair(const Vec3& p) const { return smoothstep(-0.003f, 0.005f, p.y - hairline(p)); }

    void flowUV(const Vec3& p, float& u, float& v) const {
        Vec3 d = (p - Vec3{0.0f, 0.03f, 0.01f}).normalized();
        u = std::atan2(d.dot(e2), d.dot(e1)) / (2.0f * PIf) + 0.5f;
        v = std::acos(clamp(d.dot(pole), -1.0f, 1.0f)) / PIf;
    }

    float thickness(const Vec3& p) const {
        Vec3 d = (p - Vec3{0.0f, 0.03f, 0.01f}).normalized();
        float top = smoothstep(0.15f, 0.90f, d.y);
        float front = smoothstep(0.20f, 0.85f, -d.z);
        float back = smoothstep(0.10f, 0.80f, d.z);
        float u, v;
        flowUV(p, u, v);
        float ridge = std::sin(u * 2.0f * PIf * 70.0f + sdf::fbm(p * 140.0f, 2, 5u) * 4.0f);
        float fine = std::sin(u * 2.0f * PIf * 34.0f + sdf::vnoise(p * 90.0f, 9u) * 3.0f); // broad clumps (finer strands live in the normal map)
        float t = 0.0f;
        switch (style) {
            case 0: t = lerp(0.0012f, 0.0072f, top) * (1.0f - 0.55f * back * (1.0f - top)) + ridge * 0.0006f; break;
            case 1: t = 0.0068f + 0.0070f * top + 0.0060f * front * top + ridge * 0.0005f + fine * 0.0008f; break;
            case 2: t = 0.0042f + 0.0030f * top + ridge * 0.0004f + fine * 0.0006f; break;
            case 3: t = 0.0080f + 0.0070f * top + (sdf::fbm(p * 70.0f, 2, 21u) - 0.5f) * 0.0040f + ridge * 0.0005f + fine * 0.0008f; break;
            default: t = 0.0010f; break;
        }
        return t;
    }

    float operator()(const Vec3& p) const {
        float clip = (hairline(p) - 0.010f) - p.y;
        if (clip > 0.004f) return clip;
        float base = (*head)(p);
        float ih = inHair(p);
        float taper = 0.22f + 0.78f * smoothstep(0.0f, 0.028f, p.y - hairline(p)); // hair thins toward the hairline
        float t = ih * thickness(p) * taper - (1.0f - ih) * 0.004f - 0.0012f;
        float d = base - t;
        if (style == 2) {
            float bun = sdf::ellipsoid(p, {0.0f, 0.040f, 0.113f}, {0.031f, 0.027f, 0.025f});
            bun += std::sin(std::atan2(p.y - 0.04f, p.x) * 9.0f + p.z * 300.0f) * 0.0012f;
            d = sdf::smin(d, bun, 0.012f);
        }
        return std::max(d, (hairline(p) - 0.010f) - p.y);
    }
};

struct BeardSculpt {
    const HeadSculpt* head = nullptr;
    int type = 3;
    float operator()(const Vec3& p) const {
        if (p.y > -0.001f) return p.y + 0.005f;
        Vec3 q{std::fabs(p.x), p.y, p.z};
        float base = (*head)(p);
        float lipD = head->lips(p, q);
        float mk = head->beardMask(p, q, lipD);
        if (type == 2) mk *= (1.0f - smoothstep(0.019f, 0.028f, q.x)) + smoothstep(-0.064f, -0.060f, p.y) * (1.0f - smoothstep(-0.053f, -0.049f, p.y)) * (1.0f - smoothstep(0.024f, 0.030f, q.x));
        mk = clamp(mk, 0.0f, 1.0f);
        float strands = std::sin(std::atan2(p.x, -p.z) * 140.0f + sdf::vnoise(p * 220.0f, 43u) * 5.0f + p.y * 60.0f);
        float th = (type == 3 ? 0.0055f : 0.0040f) + (sdf::fbm(p * 120.0f, 2, 41u) - 0.5f) * 0.0018f + strands * 0.0005f;
        float d = base - (mk * th - (1.0f - mk) * 0.003f - 0.0008f);
        return std::max(d, p.y + 0.005f);
    }
};

// ============================================================================
//  ARTICULATED ANATOMICAL HAND (hand-local: wrist origin, fingers -Y, palm -X*sx)
// ============================================================================
struct HandSculpt {
    float sx = 1.0f;
    float scale = 1.0f;
    float dilate = 0.0f;
    float curl[4][3] = {{0.25f, 0.35f, 0.20f}, {0.30f, 0.40f, 0.22f}, {0.35f, 0.45f, 0.25f}, {0.42f, 0.52f, 0.28f}};
    float thumbCurl = 0.25f;

    static constexpr float baseY[4] = {-0.094f, -0.097f, -0.094f, -0.087f};
    static constexpr float baseZ[4] = {-0.0265f, -0.0088f, 0.0088f, 0.0255f};
    static constexpr float len[4][3] = {{0.039f, 0.024f, 0.019f}, {0.043f, 0.027f, 0.020f}, {0.040f, 0.026f, 0.020f}, {0.031f, 0.019f, 0.017f}};
    static constexpr float rad[4] = {0.0084f, 0.0087f, 0.0081f, 0.0071f};
    static constexpr float spread[4] = {-0.07f, -0.02f, 0.035f, 0.09f};

    void setPose(float relaxed, float grip, bool pointIndex) {
        for (int f = 0; f < 4; ++f) {
            float extra = 0.06f * static_cast<float>(f);
            curl[f][0] = lerp(0.22f + extra, 1.15f, grip) * lerp(1.0f, 0.6f, 1.0f - relaxed);
            curl[f][1] = lerp(0.32f + extra, 1.30f, grip);
            curl[f][2] = lerp(0.18f + extra * 0.5f, 0.75f, grip);
        }
        if (pointIndex) { curl[0][0] = 0.10f; curl[0][1] = 0.12f; curl[0][2] = 0.06f; }
        thumbCurl = lerp(0.20f, 0.85f, grip);
    }

    // Joint chain for finger f; returns joints j[0..3]
    void fingerJoints(int f, Vec3 j[4]) const {
        j[0] = Vec3{0.0020f, baseY[f], baseZ[f]};
        float a = 0.0f;
        for (int s = 0; s < 3; ++s) {
            a += curl[f][s];
            Vec3 dir = Vec3{-std::sin(a), -std::cos(a), spread[f] * (1.0f + 0.35f * s)}.normalized();
            j[s + 1] = j[s] + dir * len[f][s];
        }
    }
    void thumbJoints(Vec3 j[4]) const {
        j[0] = Vec3{-0.0040f, -0.0200f, -0.0240f};
        Vec3 rest = Vec3{-0.30f, -0.78f, -0.55f}.normalized();
        Vec3 grip = Vec3{-0.80f, -0.42f, 0.40f}.normalized();
        const float L[3] = {0.040f, 0.031f, 0.025f};
        for (int s = 0; s < 3; ++s) {
            float t = clamp(thumbCurl * (0.45f + 0.40f * s), 0.0f, 1.0f);
            Vec3 dir = lerp(rest, grip, t).normalized();
            j[s + 1] = j[s] + dir * L[s];
        }
    }

    float local(const Vec3& p) const {
        float d = sdf::ellipsoid(p, {0.0020f, 0.0120f, 0.0f}, {0.0215f, 0.0440f, 0.0285f});
        d = sdf::smin(d, sdf::roundBox(p, {0.0030f, -0.0520f, 0.0010f}, {0.0125f, 0.0420f, 0.0380f}, 0.0110f), 0.012f);
        d = sdf::smin(d, sdf::ellipsoid(p, {0.0075f, -0.0600f, 0.0f}, {0.0100f, 0.0400f, 0.0360f}), 0.010f);
        d = sdf::smin(d, sdf::ellipsoid(p, {-0.0080f, -0.0400f, -0.0240f}, {0.0130f, 0.0270f, 0.0160f}), 0.010f);
        d = sdf::smin(d, sdf::ellipsoid(p, {-0.0070f, -0.0580f, 0.0280f}, {0.0110f, 0.0320f, 0.0110f}), 0.010f);
        // Extensor tendons on the back of the hand
        for (int f = 0; f < 4; ++f) d = sdf::smin(d, sdf::capsule(p, {0.0110f, -0.0200f, baseZ[f] * 0.45f}, {0.0085f, baseY[f] + 0.004f, baseZ[f]}, 0.0022f), 0.004f);
        float fingers = 1e9f;
        for (int f = 0; f < 4; ++f) {
            Vec3 j[4];
            fingerJoints(f, j);
            const float tp[4] = {1.0f, 0.92f, 0.84f, 0.74f};
            float fd = 1e9f;
            for (int s = 0; s < 3; ++s) fd = std::min(fd, sdf::roundCone(p, j[s], j[s + 1], rad[f] * tp[s], rad[f] * tp[s + 1]));
            // Knuckle (MCP & PIP) prominences
            fd = sdf::smin(fd, sdf::sphere(p, j[0] + Vec3{0.0050f, 0.0010f, 0.0f}, rad[f] * 0.95f), 0.004f);
            fd = sdf::smin(fd, sdf::sphere(p, j[1], rad[f] * 0.96f), 0.003f);
            fingers = std::min(fingers, fd);
        }
        d = sdf::smin(d, fingers, 0.009f);
        Vec3 t[4];
        thumbJoints(t);
        float th = sdf::roundCone(p, t[0], t[1], 0.0130f, 0.0108f);
        th = std::min(th, sdf::roundCone(p, t[1], t[2], 0.0104f, 0.0096f));
        th = std::min(th, sdf::roundCone(p, t[2], t[3], 0.0093f, 0.0079f));
        d = sdf::smin(d, th, 0.011f);
        return d;
    }

    float operator()(const Vec3& pIn) const {
        Vec3 p{pIn.x * sx / scale, pIn.y / scale, pIn.z / scale};
        return (local(p) - dilate) * scale;
    }

    // Nail / palm / knuckle masks for painting (pIn in hand-local)
    void paint(const Vec3& pIn, float& nail, float& palm, float& knuckle) const {
        Vec3 p{pIn.x * sx / scale, pIn.y / scale, pIn.z / scale};
        nail = 0.0f; knuckle = 0.0f;
        for (int f = 0; f < 4; ++f) {
            Vec3 j[4];
            fingerJoints(f, j);
            Vec3 ax = (j[3] - j[2]).normalized();
            float a = curl[f][0] + curl[f][1] + curl[f][2];
            Vec3 dorsal = Vec3{std::cos(a), -std::sin(a), 0.0f};
            Vec3 rel = p - j[2];
            float t = rel.dot(ax) / len[f][2];
            Vec3 radial = rel - ax * rel.dot(ax);
            float dd = radial.dot(dorsal) / std::max(radial.length(), 1e-5f);
            nail = std::max(nail, smoothstep(0.30f, 0.45f, t) * smoothstep(0.55f, 0.80f, dd) * (1.0f - smoothstep(1.05f, 1.25f, t)));
            knuckle = std::max(knuckle, 1.0f - smoothstep(0.004f, 0.012f, (p - (j[1] + dorsal * rad[f])).length()));
        }
        Vec3 t[4];
        thumbJoints(t);
        Vec3 tax = (t[3] - t[2]).normalized();
        Vec3 tr = p - t[2];
        float tt = tr.dot(tax) / 0.025f;
        Vec3 tdors = Vec3{0.55f, 0.0f, -0.83f};
        Vec3 trad = tr - tax * tr.dot(tax);
        float tdd = trad.dot(tdors) / std::max(trad.length(), 1e-5f);
        nail = std::max(nail, smoothstep(0.30f, 0.45f, tt) * smoothstep(0.50f, 0.80f, tdd) * (1.0f - smoothstep(1.05f, 1.25f, tt)));
        palm = smoothstep(-0.002f, -0.010f, p.x);
    }
};

// ============================================================================
//  MOLDED MAGNETIC SPACE BOOT (foot-local: ankle origin, ground at y=-0.08, toes -Z)
// ============================================================================
struct BootSculpt {
    float bulk = 1.0f;
    float upper(const Vec3& pIn) const {
        Vec3 p{pIn.x / bulk, pIn.y, pIn.z};
        float d = sdf::roundCone(p, {0.0f, 0.150f, 0.008f}, {0.0f, -0.012f, 0.004f}, 0.0500f, 0.0490f);
        d = sdf::smin(d, sdf::ellipsoid(p, {0.0f, -0.040f, 0.030f}, {0.0440f, 0.0400f, 0.0500f}), 0.020f);
        d = sdf::smin(d, sdf::roundBox(p, {0.0f, -0.046f, -0.052f}, {0.0450f, 0.0300f, 0.0850f}, 0.0260f), 0.030f);
        d = sdf::smin(d, sdf::ellipsoid(p, {0.0f, -0.050f, -0.150f}, {0.0470f, 0.0290f, 0.0580f}), 0.030f);
        // Lace/tongue panel & padded top collar
        d = sdf::smin(d, sdf::roundBox(p, {0.0f, -0.004f, -0.044f}, {0.0200f, 0.0330f, 0.0120f}, 0.0080f), 0.010f);
        d = sdf::smin(d, sdf::roundCone(p, {0.0f, 0.150f, 0.008f}, {0.0f, 0.130f, 0.008f}, 0.0545f, 0.0540f), 0.006f);
        // Stitched welt seam groove & lacing grooves
        d = sdf::smax(d, -sdf::roundBox(p, {0.0f, -0.058f, -0.052f}, {0.0520f, 0.0012f, 0.1600f}, 0.0010f), 0.0015f);
        for (int i = 0; i < 4; ++i) {
            float y = 0.018f - i * 0.016f;
            d = sdf::smax(d, -sdf::capsule(p, {-0.016f, y, -0.058f + i * 0.004f}, {0.016f, y, -0.058f + i * 0.004f}, 0.0014f), 0.0015f);
        }
        return sdf::smax(d, -0.066f - p.y, 0.003f) * bulk;
    }
    float sole(const Vec3& pIn) const {
        Vec3 p{pIn.x / bulk, pIn.y, pIn.z};
        float d = sdf::roundBox(p, {0.0f, -0.0725f, -0.060f}, {0.0515f, 0.0075f, 0.1440f}, 0.0060f);
        float gz = std::fmod(std::fabs(p.z) + 10.0f, 0.020f) - 0.010f;
        float groove = std::max(std::fabs(gz) - 0.0026f, p.y + 0.0765f);
        d = sdf::smax(d, -groove, 0.0008f);
        return d * bulk;
    }
};

// ============================================================================
//  MUSCLE-DRIVEN BODY (bind space) & DRAPED GARMENTS
// ============================================================================
struct BodySculpt {
    const HumanBindPose* bp = nullptr;
    const HeadSculpt* head = nullptr; // optional: collars & turtlenecks hug the sculpted neck
    float slim = 0.35f, masc = 0.65f, bw = 1.0f, ww = 1.0f, hw = 1.0f, ls = 1.0f, nw = 1.0f, fem = 0.0f;

    void init(const HumanBindPose* b, const AnatomyParams& ap) {
        bp = b;
        slim = clamp(ap.slim, 0.0f, 1.0f);
        masc = clamp(ap.masc, 0.0f, 1.0f);
        bw = lerp(1.04f, 0.88f, slim);
        ww = lerp(1.02f, 0.84f, slim);
        hw = lerp(0.97f, 1.04f, slim);
        ls = lerp(1.04f, 0.88f, slim);
        nw = lerp(1.0f, 0.86f, slim);
        fem = smoothstep(0.55f, 0.85f, slim);
    }
    const Vec3& J(int b) const { return bp->joint[static_cast<size_t>(b)]; }

    float torso(const Vec3& p) const {
        Vec3 q{std::fabs(p.x), p.y, p.z};
        float shX = std::fabs(J(5).x);
        float d = sdf::ellipsoid(p, {0.0f, 1.315f, 0.0f}, {0.150f * bw, 0.165f, 0.106f});
        d = sdf::smin(d, sdf::ellipsoid(p, {0.0f, 1.145f, -0.004f}, {0.138f * ww, 0.128f, 0.096f}), 0.06f);
        d = sdf::smin(d, sdf::ellipsoid(p, {0.0f, 0.985f, 0.008f}, {0.166f * hw, 0.108f, 0.108f}), 0.06f);
        d = sdf::smin(d, sdf::ellipsoid(q, {0.062f * hw, 0.925f, 0.052f}, {0.070f, 0.080f, 0.066f}), 0.04f);
        // Broad, flat pectoral slabs (masculine) fading to a softer bust (feminine)
        d = sdf::smin(d, sdf::ellipsoid(q, {0.066f * bw, 1.350f, -0.058f}, {0.074f, 0.054f, 0.040f * (1.0f - fem * 0.5f)}), 0.04f);
        if (fem > 0.01f) d = sdf::smin(d, sdf::ellipsoid(q, {0.064f, 1.312f, -0.074f}, {0.054f, 0.050f, 0.046f * fem + 0.001f}), 0.03f);
        d = sdf::smin(d, sdf::ellipsoid(q, {0.070f * bw, 1.365f, 0.058f}, {0.068f, 0.085f, 0.048f}), 0.04f);
        d = sdf::smin(d, sdf::roundCone(q, {0.0f, 1.472f, 0.020f}, {shX - 0.026f, 1.462f, 0.012f}, 0.050f * nw, 0.040f), 0.05f);
        d = sdf::smin(d, sdf::roundCone(q, {0.020f, 1.440f, -0.052f}, {shX - 0.030f, 1.466f, -0.022f}, 0.010f, 0.012f), 0.02f);
        return d;
    }
    // Torso as cloth or armour sees it: fabric bridges the sternum / cleavage instead of following it
    float torsoClothed(const Vec3& p) const {
        return sdf::smin(torso(p), sdf::ellipsoid(p, {0.0f, 1.330f, -0.026f}, {0.128f * bw, 0.096f, 0.086f}), 0.035f);
    }
    float neckBase(const Vec3& p) const {
        if (head) {
            Vec3 l = p - bp->headCenter;
            return head->neckColumn(l, Vec3{std::fabs(l.x), l.y, l.z});
        }
        return sdf::roundCone(p, {0.0f, 1.42f, 0.018f}, {0.0f, 1.56f, 0.020f}, 0.066f * nw, 0.058f * nw);
    }
    float arm(const Vec3& p, int side) const {
        int bU = side == 0 ? 6 : 10, bF = side == 0 ? 7 : 11, bH = side == 0 ? 8 : 12;
        Vec3 S = J(bU), E = J(bF), W = J(bH);
        Vec3 ad = bp->armDir[side];
        float sx = side == 0 ? -1.0f : 1.0f;
        float d = sdf::roundCone(p, S + Vec3{sx * 0.004f, 0.016f, 0.004f}, S + ad * 0.120f + Vec3{sx * 0.004f, 0.0f, 0.0f}, 0.046f * ls, 0.034f * ls);
        d = sdf::smin(d, sdf::roundCone(p, S + ad * 0.02f, E, 0.040f * ls, 0.033f * ls), 0.03f);
        d = sdf::smin(d, sdf::limbEllipsoid(p, S + ad * 0.150f + Vec3{0.0f, 0.0f, -0.012f}, ad, 0.085f, 0.031f * ls), 0.02f);
        d = sdf::smin(d, sdf::limbEllipsoid(p, S + ad * 0.130f + Vec3{0.0f, 0.0f, 0.014f}, ad, 0.090f, 0.032f * ls), 0.02f);
        d = sdf::smin(d, sdf::sphere(p, E + Vec3{0.0f, 0.0f, 0.006f}, 0.036f * ls), 0.02f);
        d = sdf::smin(d, sdf::roundCone(p, E, W, 0.039f * ls, 0.026f * ls), 0.02f);
        d = sdf::smin(d, sdf::limbEllipsoid(p, E + ad * 0.070f + Vec3{sx * 0.008f, 0.0f, -0.004f}, ad, 0.075f, 0.036f * ls), 0.025f);
        return d;
    }
    float leg(const Vec3& p, int side) const {
        int bT = side == 0 ? 13 : 16, bS = side == 0 ? 14 : 17, bFt = side == 0 ? 15 : 18;
        float sx = side == 0 ? -1.0f : 1.0f;
        Vec3 H = J(bT) + Vec3{sx * 0.004f, 0.030f, 0.0f}, K = J(bS), A = J(bFt);
        const Vec3 dn{0, -1, 0};
        float d = sdf::roundCone(p, H, K, 0.083f * ls, 0.052f * ls);
        d = sdf::smin(d, sdf::limbEllipsoid(p, H + dn * 0.17f + Vec3{sx * 0.004f, 0.0f, -0.020f}, dn, 0.17f, 0.071f * ls), 0.03f);
        d = sdf::smin(d, sdf::limbEllipsoid(p, H + dn * 0.18f + Vec3{0.0f, 0.0f, 0.020f}, dn, 0.16f, 0.065f * ls), 0.03f);
        d = sdf::smin(d, sdf::sphere(p, K + Vec3{0.0f, 0.0f, -0.012f}, 0.049f * ls), 0.03f);
        d = sdf::smin(d, sdf::roundCone(p, K, A, 0.049f * ls, 0.031f * ls), 0.03f);
        d = sdf::smin(d, sdf::limbEllipsoid(p, K + dn * 0.12f + Vec3{0.0f, 0.0f, 0.026f}, dn, 0.10f, 0.047f * ls), 0.03f);
        return d;
    }
};

enum class GarmentKind : int { Jacket = 0, Pants = 1, Coverall = 2, EvaSuit = 3, Undersuit = 4, Turtleneck = 5 };

struct GarmentSculpt {
    const BodySculpt* body = nullptr;
    GarmentKind kind = GarmentKind::Jacket;
    float tT = 0.010f, tA = 0.008f, tL = 0.008f;
    float foldAmp = 1.0f;
    bool bellows = false;
    float hemY = 0.895f;
    float zipX = 0.018f;
    uint32_t seed = 1u;

    void init(const BodySculpt* b, GarmentKind k, uint32_t sd) {
        body = b; kind = k; seed = sd;
        switch (k) {
            case GarmentKind::Jacket:     tT = 0.011f; tA = 0.0085f; tL = 0.0f; foldAmp = 1.0f; break;
            case GarmentKind::Pants:      tT = 0.0075f; tA = 0.0f; tL = 0.0085f; foldAmp = 1.0f; break;
            case GarmentKind::Coverall:   tT = 0.0095f; tA = 0.0085f; tL = 0.0090f; foldAmp = 1.1f; break;
            case GarmentKind::EvaSuit:    tT = 0.034f; tA = 0.026f; tL = 0.028f; foldAmp = 1.6f; bellows = true; break;
            case GarmentKind::Undersuit:  tT = 0.0065f; tA = 0.0065f; tL = 0.0070f; foldAmp = 0.8f; break;
            case GarmentKind::Turtleneck: tT = 0.004f; tA = 0.0f; tL = 0.0f; foldAmp = 0.6f; break;
        }
    }

    float folds(const Vec3& p) const {
        const HumanBindPose& bp = *body->bp;
        float f = (sdf::fbm(p * 26.0f, 3, seed) - 0.5f) * 0.0040f;
        // Elbow & knee compression folds
        for (int side = 0; side < 2; ++side) {
            Vec3 E = bp.joint[side == 0 ? 7 : 11];
            Vec3 ad = bp.armDir[side];
            float t = (p - E).dot(ad);
            float r2 = (p - E - ad * t).lengthSq();
            float mk = std::exp(-(t * t) / (2.0f * 0.065f * 0.065f)) * (r2 < 0.0064f ? 1.0f : 0.0f);
            float w = bellows ? std::sin(t * 105.0f) * 0.0065f : std::sin(t * 95.0f + sdf::vnoise(p * 60.0f, seed + 3u) * 4.0f) * 0.0030f;
            f += w * mk;
            Vec3 K = bp.joint[side == 0 ? 14 : 17];
            float tk = p.y - K.y;
            float rk = (Vec3{p.x - K.x, 0.0f, p.z - K.z}).lengthSq();
            float mkk = std::exp(-(tk * tk) / (2.0f * 0.07f * 0.07f)) * (rk < 0.012f ? 1.0f : 0.0f);
            float wk = bellows ? std::sin(tk * 100.0f) * 0.0065f : std::sin(tk * 85.0f + sdf::vnoise(p * 55.0f, seed + 7u) * 4.0f) * 0.0030f;
            f += wk * mkk;
            // Shoulder bearing bellows / armpit drape
            Vec3 S = bp.joint[side == 0 ? 6 : 10];
            float ts = (p - S).dot(ad) - 0.06f;
            float ms = std::exp(-(ts * ts) / (2.0f * 0.03f * 0.03f)) * ((p - S).lengthSq() < 0.012f ? 1.0f : 0.0f);
            f += (bellows ? std::sin(ts * 110.0f) * 0.004f : 0.0f) * ms;
        }
        // Waist compression above the belt & vertical drape folds
        float wy = p.y - 1.005f;
        f += std::exp(-(wy * wy) / (2.0f * 0.03f * 0.03f)) * std::sin(std::atan2(p.x, p.z) * 16.0f + sdf::vnoise(p * 40.0f, seed + 11u) * 3.0f) * 0.0020f;
        f += smoothstep(1.28f, 1.05f, p.y) * smoothstep(0.88f, 0.95f, p.y) * std::sin(p.x * 60.0f + sdf::vnoise(p * 25.0f, seed + 13u) * 5.0f) * 0.0012f;
        return f * foldAmp;
    }

    float operator()(const Vec3& p) const {
        const BodySculpt& B = *body;
        const HumanBindPose& bp = *B.bp;
        float d = 1e9f;
        bool hasTorso = tT > 0.0f;
        if (kind == GarmentKind::Turtleneck) {
            float n = B.neckBase(p) - tT;
            n = sdf::smax(n, p.y - 1.522f, 0.003f);
            n = sdf::smax(n, 1.40f - p.y, 0.003f);
            n -= std::sin(std::atan2(p.x, p.z) * 40.0f) * 0.0006f;
            return n;
        }
        if (hasTorso) {
            float t = B.torsoClothed(p) - tT;
            if (kind == GarmentKind::Jacket) {
                // Straight-cut hip skirt so the hem reads as a level ring instead of following the glutes
                float skirt = sdf::ellipsoid(p, {0.0f, 0.950f, 0.008f}, {0.172f * B.hw + tT, 0.170f, 0.118f + tT});
                t = sdf::smin(t, skirt, 0.03f);
                t = sdf::smax(t, hemY - p.y, 0.004f);
            }
            if (kind == GarmentKind::Pants) t = sdf::smax(sdf::smax(t, p.y - 1.045f, 0.004f), 0.80f - p.y, 0.004f);
            d = t;
        }
        if (tA > 0.0f) {
            for (int side = 0; side < 2; ++side) {
                Vec3 W = bp.joint[side == 0 ? 8 : 12];
                Vec3 ad = bp.armDir[side];
                if (sdf::capsule(p, bp.joint[side == 0 ? 6 : 10], W, bellows ? 0.105f : 0.085f) > std::max(d, 0.0f) + 0.05f) continue;
                float a = B.arm(p, side) - tA;
                float cut = (p - (W - ad * (bellows ? 0.030f : 0.012f))).dot(ad);
                a = sdf::smax(a, cut, 0.003f);
                d = sdf::smin(d, a, bellows ? 0.04f : 0.025f);
            }
        }
        if (tL > 0.0f) {
            for (int side = 0; side < 2; ++side) {
                {
                    Vec3 Hb = bp.joint[side == 0 ? 13 : 16] + Vec3{0.0f, 0.04f, 0.0f}, Ab = bp.joint[side == 0 ? 15 : 18];
                    if (sdf::capsule(p, Hb, Ab, bellows ? 0.150f : 0.120f) > std::max(d, 0.0f) + 0.05f) continue;
                }
                float l = B.leg(p, side) - tL;
                if (kind == GarmentKind::Pants) l = sdf::smax(l, p.y - 0.94f, 0.02f); // thighs blend into the seat
                l = sdf::smax(l, (bellows ? 0.17f : 0.135f) - p.y, 0.003f);
                d = sdf::smin(d, l, 0.035f);
            }
        }
        // Collars
        if (kind == GarmentKind::Jacket || kind == GarmentKind::Coverall || kind == GarmentKind::Undersuit) {
            float nb = B.neckBase(p);
            float outer = sdf::smin(nb - 0.0175f, sdf::roundCone(p, {0.0f, 1.445f, 0.020f}, {0.0f, 1.548f, 0.028f}, 0.082f * B.nw, 0.070f * B.nw), 0.01f);
            float inner = nb - 0.0050f;
            float collar = sdf::smax(outer, -inner, 0.002f);
            // Rounded (bead) top edge: a sharp planar cut aliases into a jagged rim on the mesh
            float top = p.y - (kind == GarmentKind::Undersuit ? 1.52f : 1.548f);
            const float rr = 0.0055f;
            float ax = collar + rr, ay = top + rr;
            collar = std::sqrt(std::max(ax, 0.0f) * std::max(ax, 0.0f) + std::max(ay, 0.0f) * std::max(ay, 0.0f)) + std::min(std::max(ax, ay), 0.0f) - rr;
            d = sdf::smin(d, collar, 0.010f);
            d = sdf::smax(d, -inner, 0.002f);
        }
        if (kind == GarmentKind::EvaSuit) {
            float inner = sdf::roundCone(p, {0.0f, 1.40f, 0.020f}, {0.0f, 1.60f, 0.028f}, 0.070f, 0.066f);
            d = sdf::smax(d, -inner, 0.003f);
            d = sdf::smax(d, p.y - 1.50f, 0.006f);
        }
        // Hollow sleeve openings
        if (tA > 0.0f) {
            for (int side = 0; side < 2; ++side) {
                Vec3 W = bp.joint[side == 0 ? 8 : 12];
                Vec3 ad = bp.armDir[side];
                float r = (bellows ? 0.040f : 0.030f) * B.ls;
                d = sdf::smax(d, -sdf::capsule(p, W - ad * 0.06f, W + ad * 0.10f, r), 0.002f);
            }
        }
        if (std::fabs(d) < 0.03f) d -= folds(p);
        // Front zipper placket & seams
        if (kind != GarmentKind::Pants && kind != GarmentKind::EvaSuit) {
            float zx = p.x - zipX;
            float zip = std::exp(-(zx * zx) / (2.0f * 0.0022f * 0.0022f)) * smoothstep(0.0f, -0.04f, p.z) * smoothstep(0.92f, 0.96f, p.y);
            d += zip * 0.0016f;
            float yoke = p.y - (1.395f + 0.04f * std::fabs(p.x));
            d += std::exp(-(yoke * yoke) / (2.0f * 0.0018f * 0.0018f)) * 0.0010f;
        }
        if (kind == GarmentKind::Pants || kind == GarmentKind::Coverall || kind == GarmentKind::Undersuit) {
            for (int side = 0; side < 2; ++side) {
                Vec3 H = bp.joint[side == 0 ? 13 : 16];
                float sx = side == 0 ? -1.0f : 1.0f;
                float sd = (p.x - H.x) * sx - 0.075f * B.ls;
                d += std::exp(-(sd * sd) / (2.0f * 0.0020f * 0.0020f)) * (p.y < 0.92f ? 0.0009f : 0.0f);
            }
        }
        return d;
    }
};

// ============================================================================
//  SKINNING WEIGHTS
// ============================================================================
struct SkinWeights {
    float idx[4] = {0, 0, 0, 0};
    float w[4] = {1, 0, 0, 0};
};
struct BoneCapsule {
    int bone;
    Vec3 a, b;
    float radius;
    float side; // -1 left, +1 right, 0 centre
};

inline SkinWeights capsuleWeights(const Vec3& p, const std::vector<BoneCapsule>& caps, float power = 4.0f) {
    float best[4] = {0, 0, 0, 0};
    int bi[4] = {0, 0, 0, 0};
    for (const auto& c : caps) {
        if (c.side != 0.0f && p.x * c.side < -0.02f) continue;
        float dist = sdf::capsule(p, c.a, c.b, c.radius);
        float d = std::max(dist, 0.004f);
        float w = 1.0f / std::pow(d, power);
        for (int k = 0; k < 4; ++k) {
            if (w > best[k]) {
                for (int s = 3; s > k; --s) { best[s] = best[s - 1]; bi[s] = bi[s - 1]; }
                best[k] = w; bi[k] = c.bone;
                break;
            }
        }
    }
    SkinWeights sw;
    float sum = best[0] + best[1] + best[2] + best[3];
    for (int k = 0; k < 4; ++k) {
        sw.idx[k] = static_cast<float>(bi[k]);
        sw.w[k] = sum > 0.0f ? best[k] / sum : (k == 0 ? 1.0f : 0.0f);
    }
    return sw;
}

inline std::vector<BoneCapsule> bodyBoneCapsules(const HumanBindPose& bp) {
    std::vector<BoneCapsule> c;
    auto J = [&](int b) { return bp.joint[static_cast<size_t>(b)]; };
    c.push_back({0, {0, 0.90f, 0.0f}, J(1), 0.12f, 0.0f});
    c.push_back({1, J(1), J(2), 0.115f, 0.0f});
    c.push_back({2, J(2) + Vec3{0, 0.02f, 0}, J(3), 0.120f, 0.0f});
    c.push_back({3, J(3), J(4), 0.055f, 0.0f});
    for (int side = 0; side < 2; ++side) {
        float s = side == 0 ? -1.0f : 1.0f;
        int bU = side == 0 ? 6 : 10;
        Vec3 ad = bp.armDir[side];
        c.push_back({bU, J(bU) + ad * 0.045f, J(bU + 1), 0.042f, s});
        c.push_back({bU + 1, J(bU + 1), J(bU + 2), 0.034f, s});
        c.push_back({bU + 2, J(bU + 2), J(bU + 2) + ad * 0.09f, 0.025f, s});
        int bT = side == 0 ? 13 : 16;
        c.push_back({bT, J(bT) + Vec3{0, -0.03f, 0}, J(bT + 1), 0.070f, s});
        c.push_back({bT + 1, J(bT + 1), J(bT + 2), 0.045f, s});
        c.push_back({bT + 2, J(bT + 2), J(bT + 2) + Vec3{0, -0.05f, -0.12f}, 0.040f, s});
    }
    return c;
}

// Head + neck skin: tilted-plane blending Head -> Neck -> SpineUpper
inline SkinWeights headNeckWeights(const Vec3& pBind, const HumanBindPose& bp) {
    Vec3 q = pBind - bp.headCenter;
    float t = (q.y + 0.125f) - 0.60f * q.z;
    float wHead = smoothstep(-0.015f, 0.020f, t);
    float wSpine = smoothstep(-0.170f, -0.232f, q.y) * (1.0f - wHead);
    float wNeck = std::max(0.0f, 1.0f - wHead - wSpine);
    SkinWeights sw;
    sw.idx[0] = 4.0f; sw.w[0] = wHead;
    sw.idx[1] = 3.0f; sw.w[1] = wNeck;
    sw.idx[2] = 2.0f; sw.w[2] = wSpine;
    sw.idx[3] = 0.0f; sw.w[3] = 0.0f;
    return sw;
}

// ============================================================================
//  SDF MESH -> RawMeshBuilder helpers
// ============================================================================
template <class VFn>
inline void appendSdfMesh(RawMeshBuilder& b, const sdf::SdfMesh& m, const VFn& vfn) {
    uint32_t base = static_cast<uint32_t>(b.verts.size());
    b.verts.resize(b.verts.size() + m.pos.size());
    // Per-vertex attribute painting (SDF AO, pigment, flow UVs) is the hot path: run it multi-threaded
    sdf::parallelFor(static_cast<int>(m.pos.size()), [&](int i) {
        Vertex v;
        v.pos = m.pos[static_cast<size_t>(i)];
        v.normal = m.nrm[static_cast<size_t>(i)];
        v.uv = {v.pos.x + v.pos.z, v.pos.y};
        v.tangent = RawMeshBuilder::computeTangentForNormal(v.normal);
        v.color = {1, 1, 1, 0};
        vfn(v);
        b.verts[base + static_cast<size_t>(i)] = v;
    });
    b.indices.reserve(b.indices.size() + m.tris.size());
    for (uint32_t t : m.tris) b.indices.push_back(base + t);
}

// Duplicate vertices of triangles that straddle a U wrap seam (period in UV units)
inline void fixUvSeams(RawMeshBuilder& b, size_t idxStart, float period) {
    for (size_t i = idxStart; i + 2 < b.indices.size(); i += 3) {
        float u0 = b.verts[b.indices[i]].uv.x, u1 = b.verts[b.indices[i + 1]].uv.x, u2 = b.verts[b.indices[i + 2]].uv.x;
        float mn = std::min(u0, std::min(u1, u2)), mx = std::max(u0, std::max(u1, u2));
        if (mx - mn <= period * 0.5f) continue;
        for (int k = 0; k < 3; ++k) {
            uint32_t vi = b.indices[i + k];
            if (b.verts[vi].uv.x < period * 0.5f) {
                Vertex v = b.verts[vi];
                v.uv.x += period;
                b.indices[i + k] = static_cast<uint32_t>(b.verts.size());
                b.verts.push_back(v);
            }
        }
    }
}

inline void transformBuilder(RawMeshBuilder& b, size_t vStart, const Mat4& m) {
    for (size_t i = vStart; i < b.verts.size(); ++i) {
        auto& v = b.verts[i];
        v.pos = m.transformPoint(v.pos);
        v.normal = m.transformDir(v.normal).normalized();
        Vec3 t = m.transformDir(Vec3{v.tangent.x, v.tangent.y, v.tangent.z});
        v.tangent = {t.x, t.y, t.z, v.tangent.w};
    }
}

// Thin tapered hair strand ribbon lying along a path (eyebrows, eyelashes)
inline void addStrand(RawMeshBuilder& b, const Vec3* pts, int n, const Vec3& normal, float width, bool doubleSided, const Vec4& col) {
    if (n < 2) return;
    uint32_t base = static_cast<uint32_t>(b.verts.size());
    for (int i = 0; i < n; ++i) {
        Vec3 dir = (i + 1 < n ? pts[i + 1] - pts[i] : pts[i] - pts[i - 1]).normalized();
        Vec3 side = dir.cross(normal).normalized();
        float w = width * (1.0f - 0.85f * static_cast<float>(i) / (n - 1));
        Vec4 tg{side.x, side.y, side.z, 1.0f}; // bitangent = cross(N, T) runs along the strand (anisotropic hair lobe)
        float v = static_cast<float>(i) / (n - 1);
        b.verts.push_back({pts[i] - side * w, normal, {0.0f, v}, tg, col});
        b.verts.push_back({pts[i] + side * w, normal, {0.05f, v}, tg, col});
    }
    for (int i = 0; i + 1 < n; ++i) {
        uint32_t a = base + i * 2, c = a + 1, d = a + 3, e = a + 2;
        b.indices.push_back(a); b.indices.push_back(c); b.indices.push_back(d);
        b.indices.push_back(a); b.indices.push_back(d); b.indices.push_back(e);
        if (doubleSided) {
            b.indices.push_back(a); b.indices.push_back(d); b.indices.push_back(c);
            b.indices.push_back(a); b.indices.push_back(e); b.indices.push_back(d);
        }
    }
}

} // namespace meridian
