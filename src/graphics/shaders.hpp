#pragma once

namespace meridian::shaders {

// ============================================================================
// 1. SHADOW DEPTH PASS (3072x3072 Hard-Vacuum Solar Shadow Map)
// ============================================================================
inline const char* SHADOW_VS = R"GLSL(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 5) in vec4 aBoneIdx;
layout(location = 6) in vec4 aBoneW;
uniform mat4 uLightSpace;
uniform mat4 uModel;
uniform int uSkinned;
uniform mat4 uBones[19];
void main() {
    mat4 M = uModel;
    if (uSkinned != 0) {
        M = uModel * (uBones[int(aBoneIdx.x + 0.5)] * aBoneW.x + uBones[int(aBoneIdx.y + 0.5)] * aBoneW.y +
                      uBones[int(aBoneIdx.z + 0.5)] * aBoneW.z + uBones[int(aBoneIdx.w + 0.5)] * aBoneW.w);
    }
    gl_Position = uLightSpace * M * vec4(aPos, 1.0);
}
)GLSL";

inline const char* SHADOW_FS = R"GLSL(
#version 330 core
void main() {}
)GLSL";

// ============================================================================
// 2. MAIN PBR COOK-TORRANCE GGX SHADER (IBL + Multi-Scatter + 16-Tap Vogel PCF)
// ============================================================================
inline const char* PBR_VS = R"GLSL(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;
layout(location = 3) in vec4 aTangent; // xyz = tangent, w = handedness
layout(location = 4) in vec4 aColor;   // rgb = per-vertex tint/wear, a = emissive mask
layout(location = 5) in vec4 aBoneIdx; // GPU linear-blend skinning (NPC skin & garments)
layout(location = 6) in vec4 aBoneW;

uniform mat4 uModel;
uniform mat4 uViewProj;
uniform mat4 uLightSpace;
uniform int uSkinned;
uniform mat4 uBones[19];

out vec3 vWorldPos;
out vec3 vObjPos;
out vec3 vNormal;
out vec3 vTangent;
out vec3 vBitangent;
out vec2 vUV;
out vec4 vColor;
out vec4 vLightSpacePos;

void main() {
    mat4 M = uModel;
    if (uSkinned != 0) {
        M = uModel * (uBones[int(aBoneIdx.x + 0.5)] * aBoneW.x + uBones[int(aBoneIdx.y + 0.5)] * aBoneW.y +
                      uBones[int(aBoneIdx.z + 0.5)] * aBoneW.z + uBones[int(aBoneIdx.w + 0.5)] * aBoneW.w);
    }
    vec4 wp = M * vec4(aPos, 1.0);
    vWorldPos = wp.xyz;
    vObjPos = aPos;
    mat3 nMat = mat3(transpose(inverse(M)));
    vec3 N = normalize(nMat * aNormal);
    vec3 T = normalize(nMat * aTangent.xyz);
    T = normalize(T - dot(T, N) * N);
    vec3 B = cross(N, T) * aTangent.w;

    vNormal = N;
    vTangent = T;
    vBitangent = B;
    vUV = aUV;
    vColor = aColor;
    // Normal-offset bias drastically eliminates shadow acne on grazing hulls & terrain
    vLightSpacePos = uLightSpace * vec4(wp.xyz + N * 0.055, 1.0);
    gl_Position = uViewProj * wp;
}
)GLSL";

inline const char* PBR_FS = R"GLSL(
#version 330 core
out vec4 FragColor;

in vec3 vWorldPos;
in vec3 vObjPos;
in vec3 vNormal;
in vec3 vTangent;
in vec3 vBitangent;
in vec2 vUV;
in vec4 vColor;
in vec4 vLightSpacePos;

uniform sampler2D uAlbedoMap;
uniform sampler2D uNormalMap;
uniform sampler2D uORMMap;      // R=AO, G=Roughness, B=Metallic
uniform sampler2D uEmissiveMap;
uniform sampler2D uShadowMap;

uniform vec3 uCamPos;
uniform vec3 uSunDir;
uniform vec3 uSunColor;
uniform vec3 uPlanetDir;
uniform vec3 uPlanetColor;

uniform vec3 uTint;
uniform float uRoughnessScale;
uniform float uMetallicScale;
uniform float uNormalStrength;
uniform vec3 uEmissiveColor;
uniform float uEmissiveBoost;
uniform float uUVScale;
uniform int uIsInterior;        // 1 = pressurized cockpit/corridor/concourse
uniform int uIsMfdScreen;       // 1 = diegetic MFD OLED or Split-Flap panel
uniform int uMaterialFlags;     // bit 0 = isTerrain, bit 1 = isGlass, bit 2 = isSpacesuit
uniform float uWearAmount;
uniform float uDamageAmount;    // 0..1 physicalized kinetic battle-scorch & hull pitting
uniform float uWeldAmount;      // 0..1 unprimed zinc-chromate EVA field-repair patches
uniform vec3 uHazeColor;
uniform float uHazeDensity;

uniform int uNumPointLights;
uniform vec3 uPointPos[8];
uniform vec3 uPointColor[8];
uniform float uPointRadius[8];

const float PI = 3.14159265359;

float microHash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453123);
}

float dmgNoise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = microHash(i);
    float b = microHash(i + vec2(1.0, 0.0));
    float c = microHash(i + vec2(0.0, 1.0));
    float d = microHash(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float fbm2(vec2 p) {
    float v = 0.0, a = 0.5;
    mat2 rot = mat2(0.80, -0.60, 0.60, 0.80);
    for (int i = 0; i < 4; ++i) {
        v += a * dmgNoise(p);
        p = rot * p * 2.03 + vec2(7.3, 11.1);
        a *= 0.5;
    }
    return v;
}

float interleavedGradientNoise(vec2 pos) {
    return fract(52.9829189 * fract(dot(pos, vec2(0.06711056, 0.00583715))));
}

float DistributionGGX(vec3 N, vec3 H, float roughness) {
    float a = roughness * roughness;
    float a2 = a * a;
    float NdotH = max(dot(N, H), 0.0);
    float NdotH2 = NdotH * NdotH;
    float denom = (NdotH2 * (a2 - 1.0) + 1.0);
    return a2 / max(PI * denom * denom, 0.00001);
}

float GeometrySchlickGGX(float NdotV, float roughness) {
    float r = roughness + 1.0;
    float k = (r * r) / 8.0;
    return NdotV / max(NdotV * (1.0 - k) + k, 0.00001);
}

float GeometrySmith(vec3 N, vec3 V, vec3 L, float roughness) {
    return GeometrySchlickGGX(max(dot(N, V), 0.0), roughness) *
           GeometrySchlickGGX(max(dot(N, L), 0.0), roughness);
}

vec3 FresnelSchlick(float cosTheta, vec3 F0) {
    return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

vec3 FresnelSchlickRoughness(float cosTheta, vec3 F0, float roughness) {
    return F0 + (max(vec3(1.0 - roughness), F0) - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

// Analytical Karis / Lazarov BRDF LUT approximation for Fdez-Aguera multi-scatter GGX
vec2 envBRDFApprox(float roughness, float NdotV) {
    const vec4 c0 = vec4(-1.0, -0.0275, -0.572, 0.022);
    const vec4 c1 = vec4( 1.0,  0.0425,  1.04, -0.04);
    vec4 r = roughness * c0 + c1;
    float a004 = min(r.x * r.x, exp2(-9.28 * NdotV)) * r.x + r.y;
    return vec2(-1.04, 1.04) * a004 + r.zw;
}

vec3 evalCookTorrance(vec3 N, vec3 V, vec3 L, vec3 radiance, vec3 albedo, float roughness, float metallic, vec3 F0) {
    float NdotL = max(dot(N, L), 0.0);
    if (NdotL <= 0.0001) return vec3(0.0);
    float NdotV = max(dot(N, V), 0.001);
    vec3 H = normalize(V + L);
    float NDF = DistributionGGX(N, H, roughness);
    float G = GeometrySmith(N, V, L, roughness);
    vec3 F = FresnelSchlick(max(dot(H, V), 0.0), F0);

    vec3 spec = (NDF * G * F) / max(4.0 * NdotV * NdotL, 0.0001);
    // Single-scatter energy compensation boost for rough conductors (Fdez-Aguera)
    vec2 brdf = envBRDFApprox(roughness, NdotV);
    float Ess = clamp(brdf.x + brdf.y, 0.05, 1.0);
    vec3 energyComp = 1.0 + F0 * (1.0 / Ess - 1.0);
    spec *= mix(vec3(1.0), energyComp, 0.65 * metallic);

    vec3 kD = (vec3(1.0) - F) * (1.0 - metallic);
    return (kD * albedo / PI + spec) * radiance * NdotL;
}

// Pre-integrated Subsurface Scattering (SSS) Human Skin BRDF (dual-lobe specular + warm hemoglobin wrap)
vec3 evalSkinSSS(vec3 N, vec3 V, vec3 L, vec3 radiance, vec3 albedo, float roughness) {
    float ndlRaw = dot(N, L);
    float ndl = max(ndlRaw, 0.0);
    float NdotV = max(dot(N, V), 0.001);

    // Wavelength-dependent wrapped diffuse (red scatters deepest through dermis, blue least)
    vec3 wrap = clamp((vec3(ndlRaw) + vec3(0.50, 0.24, 0.12)) / vec3(1.50, 1.24, 1.12), 0.0, 1.0);
    // Warm subdermal blood glow peaking along the shadow terminator
    float termBand = exp(-pow((ndlRaw - 0.06) * 2.8, 2.0));
    vec3 sssTint = vec3(0.95, 0.38, 0.24) * termBand * 0.16;

    // Dual-lobe specular: crisp epidermal oil glint + broader skin micro-surface lobe
    vec3 H = normalize(V + L);
    vec3 F0 = vec3(0.028);
    vec3 F = FresnelSchlick(max(dot(H, V), 0.0), F0);
    float rSharp = clamp(roughness * 0.70, 0.30, 0.50);
    float rBroad = clamp(roughness * 1.25, 0.50, 0.86);
    float specSharp = (DistributionGGX(N, H, rSharp) * GeometrySmith(N, V, L, rSharp)) / max(4.0 * NdotV * max(ndl, 0.001), 0.001);
    float specBroad = (DistributionGGX(N, H, rBroad) * GeometrySmith(N, V, L, rBroad)) / max(4.0 * NdotV * max(ndl, 0.001), 0.001);
    vec3 spec = F * (specSharp * 0.22 + specBroad * 0.78) * ndl;

    // Back-scatter translucent rim (ears, nose tip, cheekbones)
    float backRim = pow(clamp(1.0 - NdotV, 0.0, 1.0), 3.0) * pow(clamp(dot(-V, L) * 0.5 + 0.5, 0.0, 1.0), 2.0);
    vec3 trans = albedo * vec3(1.0, 0.38, 0.22) * backRim * 0.22;

    vec3 diff = (vec3(1.0) - F) * albedo * (wrap + sssTint) / PI;
    return (diff + spec + trans) * radiance;
}

// Kajiya-Kay / Marschner-inspired Anisotropic Hair Strand Specular BRDF
vec3 evalHairAniso(vec3 N, vec3 T, vec3 V, vec3 L, vec3 radiance, vec3 albedo, float roughness) {
    float ndl = clamp(dot(N, L) * 0.72 + 0.28, 0.0, 1.0);
    float facing = smoothstep(-0.05, 0.45, dot(N, L));
    vec3 H = normalize(V + L);
    // Primary white-tinted cuticle sheen + secondary pigment-tinted internal scatter sheen
    vec3 T1 = normalize(T + N * 0.10);
    vec3 T2 = normalize(T + N * 0.24);
    float tdH1 = dot(T1, H);
    float tdH2 = dot(T2, H);
    float sinTH1 = sqrt(max(1.0 - tdH1 * tdH1, 0.0));
    float sinTH2 = sqrt(max(1.0 - tdH2 * tdH2, 0.0));
    float spec1 = pow(sinTH1, mix(140.0, 38.0, roughness)) * 0.085;
    float spec2 = pow(sinTH2, mix(52.0, 18.0, roughness)) * 0.140;
    vec3 specTint1 = mix(albedo * 1.8 + vec3(0.12), vec3(0.85, 0.82, 0.78), 0.35);
    vec3 specTint2 = albedo * 1.9 + vec3(0.03);
    vec3 specCol = (specTint1 * spec1 + specTint2 * spec2) * facing;
    return (albedo * (ndl / PI) + specCol) * radiance;
}

// Procedural multi-lobe HDR environment map for crisp metallic, Kapton & canopy reflections
vec3 sampleProceduralEnv(vec3 R, float roughness, vec3 Lsun, vec3 Lplanet, int isInterior, float sunShadow) {
    if (isInterior == 1) {
        // Warm overhead solar light-pipes, cool Drydock window left (-X), amber cantina bounce right (+X), dark grated floor
        float up = clamp(R.y * 0.5 + 0.5, 0.0, 1.0);
        float leftWin = pow(max(dot(R, normalize(vec3(-0.92, 0.25, -0.25))), 0.0), mix(8.0, 1.8, roughness));
        float rightWarm = pow(max(dot(R, normalize(vec3(0.88, 0.15, 0.35))), 0.0), mix(6.0, 1.6, roughness));
        float pipeStrip = pow(max(R.y, 0.0), mix(18.0, 3.0, roughness));
        vec3 base = mix(vec3(0.032, 0.028, 0.024), vec3(0.11, 0.10, 0.088), up);
        base += vec3(0.42, 0.44, 0.48) * leftWin * (0.45 + 0.55 * (1.0 - roughness));
        base += vec3(0.48, 0.26, 0.10) * rightWarm * 0.55;
        base += vec3(0.55, 0.48, 0.36) * pipeStrip * 0.72;
        return base;
    }

    // Space / planetary exterior environment
    float sunDot = max(dot(R, Lsun), 0.0);
    float planetDot = max(dot(R, Lplanet), 0.0);
    float galPlane = exp(-pow(dot(R, normalize(vec3(0.32, 0.86, -0.39))) * 3.8, 2.0));

    float sharpExp = mix(220.0, 8.0, roughness * roughness);
    float haloExp = mix(28.0, 3.2, roughness);
    float sunPeak = pow(sunDot, sharpExp) * mix(1.8, 0.24, roughness);
    float sunHalo = pow(sunDot, haloExp) * 0.20;
    float visSun = mix(0.28, 1.0, sunShadow);

    vec3 deepSpace = vec3(0.012, 0.016, 0.024) + vec3(0.036, 0.034, 0.048) * galPlane;
    vec3 planetRefl = uPlanetColor * pow(planetDot * 0.5 + 0.5, mix(3.2, 1.5, roughness)) * 0.92;
    vec3 rimRefl = vec3(0.09, 0.10, 0.12) * clamp(1.0 - abs(R.y), 0.0, 1.0) * 0.35;
    return deepSpace + planetRefl + rimRefl + uSunColor * (sunPeak + sunHalo) * visSun * 0.24;
}

// 16-tap rotated Vogel-disk PCF shadow mapping with interleaved gradient noise
float computeShadow(vec4 lightSpacePos, vec3 N, vec3 L) {
    vec3 proj = lightSpacePos.xyz / lightSpacePos.w;
    proj = proj * 0.5 + 0.5;
    if (proj.z > 1.0 || proj.x < 0.0 || proj.x > 1.0 || proj.y < 0.0 || proj.y > 1.0)
        return 1.0;

    float ndl = max(dot(N, L), 0.0);
    float bias = clamp(0.00075 * tan(acos(clamp(ndl, 0.05, 1.0))), 0.00022, 0.0022);
    vec2 texelSize = 1.0 / vec2(textureSize(uShadowMap, 0));

    float angle = interleavedGradientNoise(gl_FragCoord.xy) * 6.2831853;
    float ca = cos(angle), sa = sin(angle);
    mat2 rot = mat2(ca, -sa, sa, ca);

    float shadow = 0.0;
    const float GOLDEN_ANGLE = 2.39996323;
    const float RADIUS = 2.35;
    for (int i = 0; i < 16; ++i) {
        float r = sqrt((float(i) + 0.5) / 16.0) * RADIUS;
        float theta = float(i) * GOLDEN_ANGLE;
        vec2 off = rot * (vec2(cos(theta), sin(theta)) * r) * texelSize;
        float pcfDepth = texture(uShadowMap, proj.xy + off).r;
        shadow += (proj.z - bias > pcfDepth) ? 0.0 : 1.0;
    }
    return shadow / 16.0;
}

void main() {
    vec2 uv = vUV * uUVScale;
    bool isTerrain    = (uMaterialFlags & 1) != 0;
    bool isGlass      = (uMaterialFlags & 2) != 0;
    bool isSpacesuit  = (uMaterialFlags & 4) != 0;
    bool isSkin       = (uMaterialFlags & 8) != 0;
    bool isHair       = (uMaterialFlags & 16) != 0;
    bool isClearVisor = (uMaterialFlags & 32) != 0;
    bool isEye        = (uMaterialFlags & 64) != 0;

    if (uIsMfdScreen == 1) {
        vec3 screenTex = texture(uAlbedoMap, vUV).rgb;
        float scan = 0.955 + 0.045 * sin(vUV.y * 540.0);
        vec3 V = normalize(uCamPos - vWorldPos);
        vec3 N = normalize(vNormal);
        float fres = pow(1.0 - max(dot(N, V), 0.0), 4.0);
        vec3 glassRefl = uSunColor * 0.055 * fres + vec3(0.035, 0.028, 0.020) * fres;
        FragColor = vec4(screenTex * scan * uEmissiveBoost + glassRefl, 1.0);
        return;
    }

    vec3 albedoSample;
    vec3 orm;
    vec3 nMap;

    if (isTerrain) {
        // Two-rotated-scale UV blending eliminates visible tiling on lunar plains & craters
        mat2 rotUV = mat2(0.84, -0.54, 0.54, 0.84);
        vec2 uvMacro = (rotUV * uv) * 0.21;
        float blendMask = smoothstep(0.28, 0.72, fbm2(vObjPos.xz * 0.028));

        vec3 alb1 = pow(texture(uAlbedoMap, uv).rgb, vec3(2.2));
        vec3 alb2 = pow(texture(uAlbedoMap, uvMacro).rgb, vec3(2.2));
        albedoSample = mix(alb1, alb2, 0.42 + 0.18 * blendMask);

        orm = mix(texture(uORMMap, uv).rgb, texture(uORMMap, uvMacro).rgb, 0.35);
        vec3 n1 = texture(uNormalMap, uv).rgb * 2.0 - 1.0;
        vec3 n2 = texture(uNormalMap, uvMacro).rgb * 2.0 - 1.0;
        nMap = normalize(vec3((n1.xy + n2.xy * 0.55), n1.z));

        // Subtle macro albedo variation & steep-slope exposed basalt bedrock strata
        float macroVar = 0.84 + 0.30 * fbm2(vObjPos.xz * 0.011 + vec2(3.1, 8.7));
        albedoSample *= macroVar;

        float slope = 1.0 - clamp(vNormal.y, 0.0, 1.0);
        float strataNoise = fbm2(vObjPos.xz * 0.06 + vec2(vObjPos.y * 0.14));
        float strataBand = 0.5 + 0.5 * sin(vObjPos.y * 1.6 + strataNoise * 3.8);
        vec3 basaltStrata = pow(vec3(0.20, 0.195, 0.19), vec3(2.2)) * (0.72 + 0.52 * strataBand);
        float rockMask = smoothstep(0.14, 0.44, slope);
        albedoSample = mix(albedoSample, basaltStrata, rockMask * 0.82);
        orm.g = mix(orm.g, 0.84, rockMask * 0.5);
        nMap.xy += vec2(0.0, (strataBand - 0.5) * 0.35 * rockMask);
    } else if ((uMaterialFlags & 128) != 0) {
        // Seamless object-space triplanar projection for UV-less sculpted (SDF) skin & garments
        vec3 tp = vObjPos * uUVScale;
        vec3 fn = normalize(cross(dFdx(vObjPos), dFdy(vObjPos)) + vec3(1e-9));
        vec3 w = pow(abs(fn), vec3(4.0));
        w /= (w.x + w.y + w.z);
        vec2 uvX = tp.zy, uvY = tp.xz, uvZ = tp.xy;
        albedoSample = pow(texture(uAlbedoMap, uvX).rgb * w.x + texture(uAlbedoMap, uvY).rgb * w.y + texture(uAlbedoMap, uvZ).rgb * w.z, vec3(2.2));
        orm = texture(uORMMap, uvX).rgb * w.x + texture(uORMMap, uvY).rgb * w.y + texture(uORMMap, uvZ).rgb * w.z;
        nMap = (texture(uNormalMap, uvX).rgb * w.x + texture(uNormalMap, uvY).rgb * w.y + texture(uNormalMap, uvZ).rgb * w.z) * 2.0 - 1.0;
    } else {
        albedoSample = pow(texture(uAlbedoMap, uv).rgb, vec3(2.2));
        orm = texture(uORMMap, uv).rgb;
        nMap = texture(uNormalMap, uv).rgb * 2.0 - 1.0;

        // Subtle world/object-space macro anti-tiling weathering on large exteriors (skip human faces/eyes/hair)
        if (uIsInterior == 0 && !isGlass && !isClearVisor && !isSkin && !isEye && !isHair) {
            float macro = fbm2(vObjPos.xz * 0.23 + vObjPos.yz * 0.17);
            albedoSample *= (0.91 + 0.16 * macro);
        }
    }

    vec3 albedo;
    if (isEye) {
        // Keep sclera crisp natural white while coloring ONLY the iris ring by uTint!
        float eyeR = length(vUV - vec2(0.5));
        float irisMask = 1.0 - smoothstep(0.215, 0.242, eyeR);
        float pupilMask = 1.0 - smoothstep(0.068, 0.084, eyeR);
        vec3 linearIrisTint = pow(max(uTint, vec3(0.01)), vec3(2.2));
        vec3 tinted = mix(albedoSample, albedoSample * linearIrisTint * 1.35, irisMask);
        albedo = mix(tinted, vec3(0.008, 0.008, 0.010), pupilMask) * vColor.rgb;
    } else if (isSkin || isHair || isSpacesuit) {
        // Linearize sRGB skin, hair & fabric garment dyes for physically accurate photographic depth
        albedo = albedoSample * pow(max(uTint, vec3(0.005)), vec3(2.2)) * pow(max(vColor.rgb, vec3(0.005)), vec3(1.8));
    } else {
        albedo = albedoSample * uTint * vColor.rgb;
    }

    float ao = orm.r;
    float roughness = clamp(orm.g * uRoughnessScale, 0.04, 0.98);
    float metallic = clamp(orm.b * uMetallicScale, 0.0, 1.0);

    // Subtle micro-machining grain (skip skin/eye/glass/hair)
    float grain = microHash(floor(uv * 768.0));
    if (!isGlass && !isClearVisor && !isSkin && !isEye && !isHair) {
        roughness = clamp(roughness + (grain - 0.5) * 0.036 * (1.0 + uWearAmount), 0.055, 0.98);
    }

    // Physicalized hull battle-damage & EVA zinc-chromate weld patches
    vec3 damageEmissive = vec3(0.0);
    if (uDamageAmount > 0.05 && uIsInterior == 0 && !isTerrain && !isGlass && !isClearVisor && !isSkin && !isEye && !isHair) {
        float n1 = dmgNoise(uv * 5.5);
        float n2 = dmgNoise(uv * 16.0);
        float scar = smoothstep(0.82 - uDamageAmount * 0.40, 0.92 - uDamageAmount * 0.25, n1 * 0.65 + n2 * 0.35);
        albedo = mix(albedo, vec3(0.035, 0.034, 0.032), scar * 0.84);
        roughness = mix(roughness, 0.90, scar * 0.75);
        metallic = mix(metallic, 0.72, scar * 0.40);
        ao *= (1.0 - scar * 0.48);
        float heavy = smoothstep(0.45, 0.85, uDamageAmount);
        damageEmissive = vec3(1.8, 0.34, 0.04) * scar * heavy * 0.82;
    }
    if (uWeldAmount > 0.01 && uIsInterior == 0 && !isTerrain && !isGlass && !isClearVisor && !isSkin && !isEye && !isHair) {
        vec2 wp = floor(uv * 3.0);
        float patchCell = microHash(wp + vec2(9.1, 4.7));
        vec2 wf = fract(uv * 3.0);
        float edgeBead = 1.0 - smoothstep(0.04, 0.11, min(min(wf.x, 1.0 - wf.x), min(wf.y, 1.0 - wf.y)));
        float patchMask = step(1.0 - uWeldAmount * 0.65, patchCell);
        vec3 zincGrey = pow(vec3(0.43, 0.46, 0.49), vec3(2.2));
        albedo = mix(albedo, mix(zincGrey, vec3(0.72, 0.69, 0.64), edgeBead * 0.65), patchMask * 0.85);
        roughness = mix(roughness, mix(0.42, 0.22, edgeBead), patchMask * 0.85);
        metallic = mix(metallic, mix(0.72, 0.94, edgeBead), patchMask * 0.85);
    }

    // Tangent-space normal mapping
    nMap.xy *= uNormalStrength;
    nMap = normalize(nMap);
    vec3 wT = normalize(vTangent);
    vec3 wB = normalize(vBitangent);
    vec3 wN = normalize(vNormal);
    mat3 TBN = mat3(wT, wB, wN);
    vec3 N = normalize(TBN * nMap);
    vec3 V = normalize(uCamPos - vWorldPos);
    float NdotV = max(dot(N, V), 0.001);

    // Crystal-clear curved polycarbonate EVA helmet dome (alpha-blended Fresnel glass over sculpted human face)
    if (isClearVisor) {
        vec3 Lsun = normalize(uSunDir);
        vec3 Lplanet = normalize(uPlanetDir);
        vec3 R = reflect(-V, N);
        float gfres = pow(1.0 - NdotV, 3.0);
        vec3 envRefl = sampleProceduralEnv(R, 0.035, Lsun, Lplanet, uIsInterior, 1.0);
        vec3 Hsun = normalize(V + Lsun);
        float sunGlint = pow(max(dot(N, Hsun), 0.0), 260.0) * 2.2;
        vec3 ptGlint = vec3(0.0);
        for (int i = 0; i < uNumPointLights; ++i) {
            vec3 toL = uPointPos[i] - vWorldPos;
            float dist = length(toL);
            if (dist < uPointRadius[i]) {
                vec3 L = toL / max(dist, 0.001);
                float atten = clamp(1.0 - dist / uPointRadius[i], 0.0, 1.0);
                atten = (atten * atten) / (1.0 + 0.025 * dist * dist);
                vec3 Hp = normalize(V + L);
                ptGlint += uPointColor[i] * atten * pow(max(dot(N, Hp), 0.0), 190.0) * 0.55;
            }
        }
        vec3 arCoat = vec3(0.10, 0.24, 0.34) * gfres * 0.55;
        vec3 col = envRefl * (0.28 + 0.95 * gfres) + uSunColor * sunGlint * 0.45 + ptGlint + arCoat;
        float alpha = clamp(0.11 + 0.64 * gfres + min(sunGlint * 0.25, 0.25), 0.10, 0.84);
        FragColor = vec4(col, alpha);
        return;
    }

    if (isGlass) {
        albedo = pow(vec3(0.02, 0.032, 0.046), vec3(2.2)) * uTint;
        roughness = 0.045;
        metallic = 0.05;
    }

    vec3 F0 = isGlass ? vec3(0.055) : (isSkin ? vec3(0.028) : (isEye ? vec3(0.038) : mix(vec3(0.04), albedo, metallic)));
    vec3 Lo = vec3(0.0);

    // 1. Primary directional sun light with 16-tap Vogel PCF shadow
    vec3 Lsun = normalize(uSunDir);
    float shadow = computeShadow(vLightSpacePos, N, Lsun);
    float sunScale = (uIsInterior == 1) ? 0.58 : 1.0;
    if (isSkin) {
        Lo += evalSkinSSS(N, V, Lsun, uSunColor * sunScale, albedo, roughness) * mix(0.28, 1.0, shadow);
    } else if (isHair) {
        Lo += evalHairAniso(N, wB, V, Lsun, uSunColor * sunScale, albedo, roughness) * mix(0.25, 1.0, shadow);
    } else {
        Lo += evalCookTorrance(N, V, Lsun, uSunColor * sunScale, albedo, roughness, metallic, F0) * shadow;
    }

    // 2. Procedural Multi-Lobe HDR IBL + Fdez-Aguera Multi-Scatter Energy Compensation
    vec3 Lplanet = normalize(uPlanetDir);
    vec3 R = reflect(-V, N);
    vec2 brdf = envBRDFApprox(roughness, NdotV);
    vec3 Frough = FresnelSchlickRoughness(NdotV, F0, roughness);
    vec3 prefiltered = sampleProceduralEnv(R, roughness, Lsun, Lplanet, uIsInterior, shadow);

    // Multi-scattering diffuse/specular energy preservation
    vec3 FssEss = Frough * brdf.x + brdf.y;
    float Ems = clamp(1.0 - (brdf.x + brdf.y), 0.0, 1.0);
    vec3 Favg = F0 + (1.0 - F0) / 21.0;
    vec3 FmsEms = Ems * FssEss * Favg / max(vec3(1.0) - Favg * Ems, vec3(0.001));
    vec3 kD_ibl = (vec3(1.0) - FssEss - FmsEms) * (1.0 - metallic);

    if (isGlass) {
        // Smoked aerospace glass canopy: dark cavity + single crisp Fresnel reflection
        float gfres = pow(1.0 - NdotV, 4.0);
        vec3 skyMirror = sampleProceduralEnv(R, 0.04, Lsun, Lplanet, uIsInterior, shadow);
        Lo += albedo * vec3(0.08, 0.10, 0.14);
        Lo += skyMirror * (0.10 + 0.72 * gfres) * 0.75;
        Lo += vec3(0.04, 0.09, 0.14) * gfres * 0.35;
    } else if (uIsInterior == 0) {
        float wrap = clamp(dot(N, Lplanet) * 0.5 + 0.5, 0.0, 1.0);
        vec3 planetIrr = uPlanetColor * (0.42 + 0.58 * wrap);
        if (isSkin) {
            Lo += evalSkinSSS(N, V, Lplanet, planetIrr * 1.4, albedo, clamp(roughness + 0.10, 0.15, 0.85));
        } else {
            Lo += evalCookTorrance(N, V, Lplanet, planetIrr * 1.9, albedo, clamp(roughness + 0.12, 0.10, 0.98), metallic, F0);
        }

        vec3 irradiance = mix(vec3(0.018, 0.022, 0.030), uPlanetColor * 0.42, wrap);
        vec3 iblDiff = kD_ibl * albedo * irradiance;
        vec3 iblSpec = (FssEss + FmsEms) * prefiltered * mix(0.72, 1.25, metallic);
        Lo += (iblDiff + iblSpec) * ao;
    } else {
        vec3 upIrr = mix(vec3(0.052, 0.045, 0.036), vec3(0.125, 0.112, 0.095), N.y * 0.5 + 0.5);
        vec3 iblDiff = kD_ibl * albedo * upIrr;
        vec3 iblSpec = (FssEss + FmsEms) * prefiltered * mix(0.65, 1.18, metallic);
        Lo += (iblDiff + iblSpec) * ao;
    }

    // Soft velvet Nomex / ballistic cloth micro-fiber rim scatter on suits & jackets
    if (isSpacesuit) {
        float sheen = pow(1.0 - NdotV, 3.2) * (0.35 + 0.65 * max(dot(N, Lsun), 0.0));
        Lo += albedo * vec3(1.0, 0.95, 0.88) * sheen * 0.28;
    }

    // 3. Local dynamic point lights
    for (int i = 0; i < uNumPointLights; ++i) {
        vec3 toL = uPointPos[i] - vWorldPos;
        float dist = length(toL);
        if (dist < uPointRadius[i]) {
            vec3 L = toL / max(dist, 0.001);
            float atten = clamp(1.0 - dist / uPointRadius[i], 0.0, 1.0);
            atten = (atten * atten) / (1.0 + 0.025 * dist * dist);
            if (isSkin) {
                Lo += evalSkinSSS(N, V, L, uPointColor[i] * atten, albedo, roughness);
            } else if (isHair) {
                Lo += evalHairAniso(N, wB, V, L, uPointColor[i] * atten, albedo, roughness);
            } else {
                Lo += evalCookTorrance(N, V, L, uPointColor[i] * atten, albedo, roughness, metallic, F0);
            }
            // Crisp wet corneal catchlight on human eyes!
            if (isEye) {
                vec3 Hp = normalize(V + L);
                Lo += uPointColor[i] * atten * pow(max(dot(N, Hp), 0.0), 220.0) * 0.95;
            }
        }
    }

    // Primary sun corneal catchlight on eyes
    if (isEye) {
        vec3 Hsun = normalize(V + Lsun);
        Lo += uSunColor * sunScale * shadow * pow(max(dot(N, Hsun), 0.0), 240.0) * 0.85;
    }

    // 4. Emissive
    vec3 texEm = texture(uEmissiveMap, uv).rgb;
    vec3 emissive = texEm * uEmissiveBoost + uEmissiveColor * vColor.a + damageEmissive;

    vec3 finalCol = Lo + emissive;

    // 5. Biome-driven backlit surface dust/atmospheric perspective haze
    if (uHazeDensity > 0.001) {
        float dist = length(vWorldPos - uCamPos);
        float fogAmt = 1.0 - exp(-dist * 0.0016 * uHazeDensity);
        float sunForward = pow(max(dot(-V, Lsun), 0.0), 3.5);
        vec3 hazeCol = mix(uHazeColor * 0.42, uHazeColor * 1.15 + uSunColor * 0.06, sunForward);
        finalCol = mix(finalCol, hazeCol, clamp(fogAmt * 0.58, 0.0, 0.62));
    }

    FragColor = vec4(finalCol, 1.0);
}
)GLSL";

// ============================================================================
// 3. PHOTOREALISTIC PLANET & MOON SHADER (Apollo Flat-Floor Craters + Saturnian Belts)
// ============================================================================
inline const char* PLANET_VS = R"GLSL(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;

uniform mat4 uModel;
uniform mat4 uViewProj;

out vec3 vWorldPos;
out vec3 vLocalPos;
out vec3 vWorldNormal;

void main() {
    vLocalPos = normalize(aPos);
    vec4 wp = uModel * vec4(aPos, 1.0);
    vWorldPos = wp.xyz;
    vWorldNormal = normalize(mat3(uModel) * aNormal);
    gl_Position = uViewProj * wp;
}
)GLSL";

inline const char* PLANET_FS = R"GLSL(
#version 330 core
out vec4 FragColor;

in vec3 vWorldPos;
in vec3 vLocalPos;
in vec3 vWorldNormal;

uniform vec3 uCamPos;
uniform vec3 uSunDir;
uniform vec3 uSunColor;
uniform vec3 uPlanetCenter;
uniform float uPlanetRadius;
uniform int uBodyType;       // 1=Vespera Rust, 2=Vespera-II Moon, 3=Brimstone Gas Giant, 4=Kestrel Ice Moon
uniform int uHasRings;
uniform vec3 uRingNormal;
uniform float uRingInner;
uniform float uRingOuter;
uniform float uTime;

float hash31(vec3 p) {
    p = fract(p * vec3(443.8975, 397.2973, 491.1871));
    p += dot(p.zxy, p.yxz + 19.19);
    return fract(p.x * p.y * p.z);
}

float noise3(vec3 p) {
    vec3 i = floor(p);
    vec3 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float n000 = hash31(i + vec3(0,0,0));
    float n100 = hash31(i + vec3(1,0,0));
    float n010 = hash31(i + vec3(0,1,0));
    float n110 = hash31(i + vec3(1,1,0));
    float n001 = hash31(i + vec3(0,0,1));
    float n101 = hash31(i + vec3(1,0,1));
    float n011 = hash31(i + vec3(0,1,1));
    float n111 = hash31(i + vec3(1,1,1));
    return mix(
        mix(mix(n000, n100, f.x), mix(n010, n110, f.x), f.y),
        mix(mix(n001, n101, f.x), mix(n011, n111, f.x), f.y),
        f.z
    );
}

float fbm3(vec3 p) {
    float v = 0.0, a = 0.5;
    for (int i = 0; i < 6; ++i) {
        v += a * noise3(p);
        p = p * 2.07 + vec3(13.1, 7.7, 5.3);
        a *= 0.5;
    }
    return v;
}

// Apollo flat-floored shallow terraced craters (no polka-dot deep dark bowls!)
float craterLayer(vec3 p, float scale, out float ejectaOut) {
    vec3 q = p * scale;
    vec3 i = floor(q);
    float h = 0.0;
    float ej = 0.0;
    for (int z = -1; z <= 1; ++z) {
        for (int y = -1; y <= 1; ++y) {
            for (int x = -1; x <= 1; ++x) {
                vec3 c = i + vec3(x, y, z);
                vec3 rnd = vec3(hash31(c), hash31(c + 17.3), hash31(c + 43.1));
                vec3 center = c + 0.18 + 0.64 * rnd;
                float rad = 0.22 + 0.34 * hash31(c + 91.7);
                float d = length(q - center) / rad;
                if (d < 1.95) {
                    float bowl = (d < 1.0) ? max((d * d - 1.0) * 0.42, -0.24) : 0.0;
                    // Subtle terrace shoulder near wall + delicate central peak
                    float terrace = (d > 0.62 && d < 0.96) ? sin((d - 0.62) * 26.0) * 0.015 : 0.0;
                    float peak = (d < 0.18) ? exp(-d * d * 95.0) * 0.065 : 0.0;
                    float rim = exp(-pow((d - 0.97) * 7.2, 2.0)) * 0.18;
                    h += (bowl + terrace + peak + rim);
                    // Faint bright ejecta blanket & rays around select fresh craters
                    if (hash31(c + 131.7) > 0.68 && d > 0.90) {
                        vec3 dv = normalize(q - center + vec3(0.0001));
                        float rayPat = pow(0.5 + 0.5 * sin(atan(dv.y, dv.x) * 11.0 + hash31(c) * 20.0), 4.0);
                        ej += exp(-(d - 0.92) * 2.4) * (0.28 + 0.72 * rayPat) * 0.35;
                    }
                }
            }
        }
    }
    ejectaOut = clamp(ej, 0.0, 0.65);
    return h;
}

float lunarHeight(vec3 p, out float ejectaTotal) {
    float ej1 = 0.0, ej2 = 0.0, ej3 = 0.0;
    float maria = fbm3(p * 2.4);
    float c1 = craterLayer(p, 4.8, ej1) * 0.38;
    float c2 = craterLayer(p, 13.5, ej2) * 0.19;
    float c3 = craterLayer(p, 34.0, ej3) * 0.08;
    float micro = fbm3(p * 38.0) * 0.07;
    ejectaTotal = clamp(ej1 * 0.7 + ej2 * 0.45 + ej3 * 0.25, 0.0, 0.8);
    return maria * 0.34 + c1 + c2 + c3 + micro;
}

float computeRingShadow(vec3 worldPos, vec3 sunDir) {
    if (uHasRings == 0) return 1.0;
    vec3 rel = worldPos - uPlanetCenter;
    float denom = dot(sunDir, uRingNormal);
    if (abs(denom) < 0.001) return 1.0;
    float t = -dot(rel, uRingNormal) / denom;
    if (t <= 0.0) return 1.0;
    vec3 hit = rel + sunDir * t;
    float r = length(hit) / uPlanetRadius;
    if (r < uRingInner || r > uRingOuter) return 1.0;
    float u = (r - uRingInner) / (uRingOuter - uRingInner);
    float bands = 0.5 + 0.5 * sin(u * 68.0) * sin(u * 27.0 + 1.1);
    float gap1 = smoothstep(0.015, 0.042, abs(u - 0.58));
    float gap2 = smoothstep(0.008, 0.022, abs(u - 0.27));
    float density = (0.30 + 0.55 * bands) * gap1 * gap2 * smoothstep(0.0, 0.05, u) * smoothstep(1.0, 0.92, u);
    return 1.0 - density * 0.70;
}

void main() {
    vec3 N = normalize(vWorldNormal);
    vec3 V = normalize(uCamPos - vWorldPos);
    vec3 L = normalize(uSunDir);
    vec3 p = normalize(vLocalPos);

    float ringSh = computeRingShadow(vWorldPos, L);
    vec3 albedo = vec3(0.5);
    vec3 perturbedN = N;
    vec3 atmoColor = vec3(0.0);
    float atmoDensity = 0.0;

    if (uBodyType == 2) {
        // VESPERA-II: Apollo-grade realistic grey-taupe basalt lunar moon
        float ej = 0.0, dummy = 0.0;
        float h = lunarHeight(p, ej);
        float eps = 0.0036;
        vec3 t1 = normalize(cross(abs(p.y) < 0.9 ? vec3(0,1,0) : vec3(1,0,0), p));
        vec3 t2 = cross(p, t1);
        float hx = lunarHeight(normalize(p + t1 * eps), dummy);
        float hy = lunarHeight(normalize(p + t2 * eps), dummy);
        vec3 wt1 = normalize(cross(abs(N.y) < 0.9 ? vec3(0,1,0) : vec3(1,0,0), N));
        vec3 wt2 = cross(N, wt1);
        // Gentle normal perturbation keeps crater rims sunlit & sculptural rather than black pits
        perturbedN = normalize(N - (wt1 * (hx - h) + wt2 * (hy - h)) * 2.15);

        float mariaMask = smoothstep(0.36, 0.62, fbm3(p * 2.15 + vec3(1.4, -0.8, 2.2)));
        float fineRegolith = fbm3(p * 34.0);
        vec3 darkBasalt = vec3(0.24, 0.242, 0.25);
        vec3 highlandRegolith = vec3(0.52, 0.51, 0.49);
        vec3 brightRim = vec3(0.71, 0.70, 0.67);
        albedo = mix(darkBasalt, highlandRegolith, mariaMask);
        albedo = mix(albedo, brightRim, clamp(max(h - 0.14, 0.0) * 0.65 + ej * 0.48 + (fineRegolith - 0.5) * 0.10, 0.0, 0.46));
        atmoColor = vec3(0.45, 0.49, 0.55);
        atmoDensity = 0.04;
    } else if (uBodyType == 1) {
        // VESPERA: Scorched rust-red terrestrial world with CO2 atmospheric haze
        float ej = 0.0;
        float elev = fbm3(p * 4.5) + craterLayer(p, 6.2, ej) * 0.18;
        float dust = fbm3(p * 15.0 + vec3(uTime * 0.002, 0, 0));
        vec3 canyon = vec3(0.24, 0.11, 0.07);
        vec3 rust = vec3(0.58, 0.25, 0.14);
        vec3 ochreDust = vec3(0.76, 0.46, 0.28);
        albedo = mix(canyon, rust, smoothstep(0.28, 0.65, elev));
        albedo = mix(albedo, ochreDust, smoothstep(0.55, 0.85, dust) * 0.58);
        atmoColor = vec3(0.95, 0.52, 0.28);
        atmoDensity = 0.68;
    } else if (uBodyType == 3) {
        // BRIMSTONE: Cinema-grade multi-octave Saturnian belts, shear turbulence & storms
        float lat = p.y;
        float shear1 = fbm3(vec3(p.x * 2.8, p.y * 10.5, p.z * 2.8)) * 0.16;
        float shear2 = fbm3(vec3(p.x * 7.5 + shear1 * 5.2, p.y * 22.0, p.z * 7.5)) * 0.08;
        float eddy = fbm3(vec3(p.x * 16.0 - shear2 * 6.0, p.y * 36.0 + shear1 * 3.0, p.z * 16.0));
        float bandCoord = lat * 11.5 + shear1 * 4.8 + shear2 * 3.2;

        float b1 = 0.5 + 0.5 * sin(bandCoord * 3.14159);
        float b2 = 0.5 + 0.5 * cos(bandCoord * 1.72 + 0.9);
        float b3 = 0.5 + 0.5 * sin(bandCoord * 5.10 + eddy * 1.9);

        vec3 ochre = vec3(0.74, 0.56, 0.36);
        vec3 cream = vec3(0.89, 0.82, 0.69);
        vec3 sienna = vec3(0.62, 0.38, 0.24);
        vec3 sulfur = vec3(0.72, 0.60, 0.31);
        vec3 stormUmber = vec3(0.32, 0.24, 0.28);

        albedo = mix(ochre, cream, smoothstep(0.18, 0.84, b1));
        albedo = mix(albedo, sulfur, b2 * 0.42);
        albedo = mix(albedo, sienna, smoothstep(0.55, 0.92, b3) * 0.38);
        albedo = mix(albedo, stormUmber, smoothstep(0.58, 0.86, eddy) * 0.36);
        // Great anticyclonic oval storm
        float stormD = length(vec2((p.x - 0.30) * 1.35, (p.y + 0.19) * 3.4));
        float storm = exp(-stormD * stormD * 14.0);
        albedo = mix(albedo, vec3(0.86, 0.45, 0.23) * (0.85 + 0.28 * eddy), storm * 0.80);
        atmoColor = vec3(0.88, 0.72, 0.52);
        atmoDensity = 0.64;
    } else {
        // KESTREL'S WATCH: Fractured cryogenic water-ice moon (-170C)
        float cracks = abs(fbm3(p * 12.0) - 0.5);
        float ridge = 1.0 - smoothstep(0.0, 0.065, cracks);
        float fine = fbm3(p * 28.0);
        albedo = mix(vec3(0.62, 0.71, 0.80), vec3(0.24, 0.34, 0.46), ridge * 0.78);
        albedo *= (0.90 + 0.18 * fine);
        atmoColor = vec3(0.45, 0.74, 0.98);
        atmoDensity = 0.38;
    }

    float NdotL = dot(perturbedN, L);
    float rawNdotL = dot(N, L);
    float terminator = smoothstep(-0.08, 0.14, rawNdotL);
    float diff = max(NdotL, 0.0);
    // Lommel-Seeliger-inspired airless regolith diffuse keeps lit side evenly bright up to crisp terminator
    float lunarDiff = pow(diff, uBodyType == 2 ? 0.68 : 0.90) * terminator;

    vec3 col = albedo * uSunColor * lunarDiff * ringSh * 1.18;

    float NdotV = max(dot(N, V), 0.0);
    float rim = pow(1.0 - NdotV, 3.4);
    float daySide = smoothstep(-0.18, 0.35, rawNdotL);
    float sunsetBand = exp(-pow((rawNdotL - 0.04) * 5.2, 2.0));
    vec3 limbScatter = atmoColor * rim * daySide * atmoDensity * 2.15;
    limbScatter += vec3(1.0, 0.44, 0.16) * rim * sunsetBand * atmoDensity * 0.82;
    col += limbScatter * uSunColor * ringSh;

    if (uBodyType == 4) {
        vec3 H = normalize(V + L);
        float sp = pow(max(dot(perturbedN, H), 0.0), 52.0) * terminator * ringSh;
        col += vec3(0.65, 0.84, 1.0) * sp * 0.48;
    }

    FragColor = vec4(col, 1.0);
}
)GLSL";

// ============================================================================
// 4. PLANETARY RING SHADER (Fine Ringlets + Cassini/Encke Gaps + Ice Sparkle)
// ============================================================================
inline const char* RING_VS = R"GLSL(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec2 aUV;

uniform mat4 uModel;
uniform mat4 uViewProj;

out vec3 vWorldPos;
out vec2 vLocalXZ;

void main() {
    vLocalXZ = aPos.xz;
    vec4 wp = uModel * vec4(aPos, 1.0);
    vWorldPos = wp.xyz;
    gl_Position = uViewProj * wp;
}
)GLSL";

inline const char* RING_FS = R"GLSL(
#version 330 core
out vec4 FragColor;

in vec3 vWorldPos;
in vec2 vLocalXZ;

uniform vec3 uPlanetCenter;
uniform float uPlanetRadius;
uniform vec3 uSunDir;
uniform vec3 uSunColor;
uniform vec3 uCamPos;
uniform float uInnerR;
uniform float uOuterR;
uniform vec3 uRingTint;

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

void main() {
    float r = length(vLocalXZ);
    if (r < uInnerR || r > uOuterR) discard;
    float u = (r - uInnerR) / (uOuterR - uInnerR);

    float d1 = 0.5 + 0.5 * sin(u * 82.0);
    float d2 = 0.5 + 0.5 * sin(u * 215.0 + 1.3);
    float d3 = 0.5 + 0.5 * sin(u * 480.0 + 2.7);
    float d4 = 0.5 + 0.5 * sin(u * 920.0 + 0.4);
    float cassini = smoothstep(0.012, 0.036, abs(u - 0.58));
    float encke = smoothstep(0.004, 0.014, abs(u - 0.84));
    float innerGap = smoothstep(0.006, 0.022, abs(u - 0.25));
    float edgeFade = smoothstep(0.0, 0.05, u) * smoothstep(1.0, 0.92, u);
    float alpha = clamp((0.14 + 0.34 * d1 + 0.20 * d2 + 0.12 * d3 + 0.06 * d4) * cassini * encke * innerGap * edgeFade, 0.0, 0.74);
    if (alpha < 0.018) discard;

    vec3 rel = vWorldPos - uPlanetCenter;
    vec3 L = normalize(uSunDir);
    float b = dot(rel, L);
    float shadow = 1.0;
    if (b < 0.0) {
        vec3 perp = rel - L * b;
        float distFromAxis = length(perp);
        shadow = smoothstep(uPlanetRadius * 0.985, uPlanetRadius * 1.015, distFromAxis);
    }

    vec3 V = normalize(uCamPos - vWorldPos);
    float phase = 0.70 + 0.42 * pow(max(dot(-V, L), 0.0), 3.0);
    float sparkle = pow(hash21(vLocalXZ * 260.0), 22.0) * 0.45 * shadow;

    vec3 ringCol = mix(uRingTint * 0.72, uRingTint * 1.22, d2 * 0.65 + d3 * 0.35) * uSunColor * phase * (0.04 + 0.96 * shadow) + vec3(1.0, 0.95, 0.88) * sparkle;
    FragColor = vec4(ringCol, alpha);
}
)GLSL";

// ============================================================================
// 5. DEEP-SPACE PROCEDURAL SKYBOX + MILKY WAY + K2V CORONA
// ============================================================================
inline const char* SKYBOX_VS = R"GLSL(
#version 330 core
layout(location = 0) in vec2 aPos;
out vec2 vNDC;
void main() {
    vNDC = aPos;
    gl_Position = vec4(aPos, 0.9999, 1.0);
}
)GLSL";

inline const char* SKYBOX_FS = R"GLSL(
#version 330 core
out vec4 FragColor;

in vec2 vNDC;

uniform mat4 uInvViewProj;
uniform vec3 uSunDir;
uniform vec3 uSunColor;
uniform float uTime;

float hash3(vec3 p) {
    p = fract(p * vec3(443.897, 441.423, 437.195));
    p += dot(p, p.yzx + 19.19);
    return fract((p.x + p.y) * p.z);
}

float noise3(vec3 p) {
    vec3 i = floor(p);
    vec3 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(
        mix(mix(hash3(i), hash3(i + vec3(1,0,0)), f.x),
            mix(hash3(i + vec3(0,1,0)), hash3(i + vec3(1,1,0)), f.x), f.y),
        mix(mix(hash3(i + vec3(0,0,1)), hash3(i + vec3(1,0,1)), f.x),
            mix(hash3(i + vec3(0,1,1)), hash3(i + vec3(1,1,1)), f.x), f.y),
        f.z
    );
}

vec3 starLayer(vec3 dir, float scale, float density, float brightness) {
    vec3 p = dir * scale;
    vec3 cell = floor(p);
    vec3 f = fract(p) - 0.5;
    float h = hash3(cell);
    if (h < density) return vec3(0.0);
    vec3 jitter = (vec3(hash3(cell + 1.1), hash3(cell + 2.3), hash3(cell + 3.7)) - 0.5) * 0.65;
    float d = length(f - jitter);
    float core = exp(-d * d * 210.0);
    float temp = hash3(cell + 7.9);
    vec3 tint = mix(vec3(0.68, 0.80, 1.0), vec3(1.0, 0.84, 0.64), temp);
    float mag = pow(hash3(cell + 13.3), 2.8);
    return tint * core * brightness * (0.25 + 2.2 * mag);
}

void main() {
    vec4 farPt = uInvViewProj * vec4(vNDC, 1.0, 1.0);
    vec3 dir = normalize(farPt.xyz / farPt.w);

    vec3 col = vec3(0.0018, 0.0022, 0.0032);

    // Realistic Orion Spur Milky Way dust band
    vec3 galAxis = normalize(vec3(0.32, 0.86, -0.39));
    float plane = exp(-pow(dot(dir, galAxis) * 4.4, 2.0));
    float dust = noise3(dir * 5.5) * 0.6 + noise3(dir * 14.0) * 0.4;
    float darkLane = smoothstep(0.38, 0.68, noise3(dir * 8.0 + 3.1));
    vec3 mwCol = mix(vec3(0.018, 0.024, 0.038), vec3(0.044, 0.035, 0.027), dust);
    col += mwCol * plane * (0.35 + 0.65 * (1.0 - darkLane * 0.72));

    col += starLayer(dir, 145.0, 0.945, 1.65);
    col += starLayer(dir, 270.0, 0.962, 0.95);
    col += starLayer(dir, 430.0, 0.974, 0.45);

    vec3 L = normalize(uSunDir);
    float cosSun = max(dot(dir, L), 0.0);
    float disk = smoothstep(0.99935, 0.99972, cosSun);
    float innerCorona = pow(cosSun, 520.0) * 7.2;
    float outerCorona = pow(cosSun, 36.0) * 0.48;
    float wideHaze = pow(cosSun, 7.5) * 0.065;

    vec3 right = normalize(cross(abs(L.y) < 0.9 ? vec3(0,1,0) : vec3(1,0,0), L));
    vec3 up = cross(L, right);
    float dx = dot(dir - L, right);
    float dy = dot(dir - L, up);
    float streak = exp(-abs(dy) * 140.0) * exp(-abs(dx) * 8.5) * smoothstep(0.75, 0.98, cosSun) * 0.92;

    col += uSunColor * (disk * 19.0 + innerCorona + outerCorona + wideHaze);
    col += vec3(1.0, 0.78, 0.52) * streak;

    FragColor = vec4(col, 1.0);
}
)GLSL";

// ============================================================================
// 6. VOLUMETRIC ADDITIVE PLUME / LASER / PARTICLE / DUST PUFF SHADER
// ============================================================================
inline const char* FX_VS = R"GLSL(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;

uniform mat4 uModel;
uniform mat4 uViewProj;

out vec3 vWorldPos;
out vec3 vNormal;
out vec2 vUV;

void main() {
    vec4 wp = uModel * vec4(aPos, 1.0);
    vWorldPos = wp.xyz;
    vNormal = normalize(mat3(transpose(inverse(uModel))) * aNormal);
    vUV = aUV;
    gl_Position = uViewProj * wp;
}
)GLSL";

inline const char* FX_FS = R"GLSL(
#version 330 core
out vec4 FragColor;

in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;

uniform vec3 uCamPos;
uniform vec3 uColor;
uniform float uIntensity;
uniform float uTime;
uniform int uMode; // 0=vacuum plume, 1=beam/bolt, 2=Cherenkov ring, 3=soft dust puff

void main() {
    vec3 V = normalize(uCamPos - vWorldPos);
    vec3 N = normalize(vNormal);
    float edge = pow(abs(dot(N, V)), 1.35);

    if (uMode == 0) {
        float along = clamp(1.0 - vUV.y, 0.0, 1.0);
        float flicker = 0.92 + 0.08 * sin(uTime * 42.0 + vUV.y * 12.0);
        float core = pow(along, 2.35) * edge * flicker;
        vec3 col = mix(uColor, vec3(1.0, 0.96, 0.88), pow(along, 4.0) * 0.85);
        FragColor = vec4(col * core * uIntensity, clamp(core, 0.0, 1.0));
    } else if (uMode == 1) {
        FragColor = vec4(uColor * uIntensity * (0.45 + 0.55 * edge), 1.0);
    } else if (uMode == 2) {
        float pulse = 0.72 + 0.28 * sin(uTime * 3.5 + vUV.x * 24.0);
        float fres = 0.35 + 0.65 * pow(1.0 - abs(dot(N, V)), 1.5);
        FragColor = vec4(uColor * uIntensity * pulse * fres, 0.85);
    } else {
        float soft = pow(max(abs(dot(N, V)), 0.0), 2.2);
        FragColor = vec4(uColor * uIntensity * soft, soft * 0.45);
    }
}
)GLSL";

// ============================================================================
// 7. PROGRESSIVE 5-TIER HDR BLOOM (Karis 13-Tap Downsample + 9-Tap Tent Upsample)
// ============================================================================
inline const char* QUAD_VS = R"GLSL(
#version 330 core
layout(location = 0) in vec2 aPos;
out vec2 vUV;
void main() {
    vUV = aPos * 0.5 + 0.5;
    gl_Position = vec4(aPos, 0.0, 1.0);
}
)GLSL";

inline const char* BLOOM_DOWNSAMPLE_FS = R"GLSL(
#version 330 core
out vec4 FragColor;
in vec2 vUV;

uniform sampler2D uSrcTex;
uniform vec2 uTexelSize;
uniform int uFirstPass;
uniform float uThreshold;

vec3 karisAvg(vec3 c) {
    float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
    return c / (1.0 + l);
}

void main() {
    float x = uTexelSize.x;
    float y = uTexelSize.y;

    // 13-tap symmetric downsample filter (Jimenez / CoD:AW)
    vec3 a = texture(uSrcTex, vUV + vec2(-2*x,  2*y)).rgb;
    vec3 b = texture(uSrcTex, vUV + vec2( 0,    2*y)).rgb;
    vec3 c = texture(uSrcTex, vUV + vec2( 2*x,  2*y)).rgb;
    vec3 d = texture(uSrcTex, vUV + vec2(-2*x,  0  )).rgb;
    vec3 e = texture(uSrcTex, vUV).rgb;
    vec3 f = texture(uSrcTex, vUV + vec2( 2*x,  0  )).rgb;
    vec3 g = texture(uSrcTex, vUV + vec2(-2*x, -2*y)).rgb;
    vec3 h = texture(uSrcTex, vUV + vec2( 0,   -2*y)).rgb;
    vec3 i = texture(uSrcTex, vUV + vec2( 2*x, -2*y)).rgb;
    vec3 j = texture(uSrcTex, vUV + vec2(-x,  y)).rgb;
    vec3 k = texture(uSrcTex, vUV + vec2( x,  y)).rgb;
    vec3 l = texture(uSrcTex, vUV + vec2(-x, -y)).rgb;
    vec3 m = texture(uSrcTex, vUV + vec2( x, -y)).rgb;

    vec3 outCol;
    if (uFirstPass == 1) {
        // Karis-weighted soft threshold on first mip eliminates single-pixel specular fireflies
        vec3 g0 = (a + b + d + e) * 0.25;
        vec3 g1 = (b + c + e + f) * 0.25;
        vec3 g2 = (d + e + g + h) * 0.25;
        vec3 g3 = (e + f + h + i) * 0.25;
        vec3 g4 = (j + k + l + m) * 0.25;
        outCol = karisAvg(g0) * 0.125 + karisAvg(g1) * 0.125
               + karisAvg(g2) * 0.125 + karisAvg(g3) * 0.125
               + karisAvg(g4) * 0.5;
        float lum = dot(outCol, vec3(0.2126, 0.7152, 0.0722));
        float soft = smoothstep(uThreshold * 0.65, uThreshold * 1.45, lum);
        outCol = min(outCol * soft, vec3(10.0));
    } else {
        outCol = e * 0.125
               + (a + c + g + i) * 0.03125
               + (b + d + f + h) * 0.0625
               + (j + k + l + m) * 0.125;
    }
    FragColor = vec4(max(outCol, vec3(0.0)), 1.0);
}
)GLSL";

inline const char* BLOOM_UPSAMPLE_FS = R"GLSL(
#version 330 core
out vec4 FragColor;
in vec2 vUV;

uniform sampler2D uSrcTex;
uniform vec2 uFilterRadius; // texelSize * radius

void main() {
    float x = uFilterRadius.x;
    float y = uFilterRadius.y;

    // 9-tap tent filter
    vec3 a = texture(uSrcTex, vUV + vec2(-x,  y)).rgb;
    vec3 b = texture(uSrcTex, vUV + vec2( 0,  y)).rgb;
    vec3 c = texture(uSrcTex, vUV + vec2( x,  y)).rgb;
    vec3 d = texture(uSrcTex, vUV + vec2(-x,  0)).rgb;
    vec3 e = texture(uSrcTex, vUV).rgb;
    vec3 f = texture(uSrcTex, vUV + vec2( x,  0)).rgb;
    vec3 g = texture(uSrcTex, vUV + vec2(-x, -y)).rgb;
    vec3 h = texture(uSrcTex, vUV + vec2( 0, -y)).rgb;
    vec3 i = texture(uSrcTex, vUV + vec2( x, -y)).rgb;

    vec3 upsample = e * 4.0 + (b + d + f + h) * 2.0 + (a + c + g + i);
    FragColor = vec4(upsample * (1.0 / 16.0), 1.0);
}
)GLSL";

// ============================================================================
// 8A. NORMAL-ORIENTED HORIZON SSAO (GTAO-Style) + 5x5 BILATERAL BLUR
// ============================================================================
inline const char* SSAO_FS = R"GLSL(
#version 330 core
out vec4 FragColor;
in vec2 vUV;

uniform sampler2D uDepthTex;
uniform mat4 uInvProj;
uniform vec2 uTexelSize;
uniform float uNear;
uniform float uFar;
uniform float uRadius;
uniform float uStrength;

vec3 reconstructViewPos(vec2 uv, float rawDepth) {
    vec4 ndc = vec4(uv * 2.0 - 1.0, rawDepth * 2.0 - 1.0, 1.0);
    vec4 vp = uInvProj * ndc;
    return vp.xyz / max(vp.w, 0.00001);
}

float hash12(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

void main() {
    float rawD = texture(uDepthTex, vUV).r;
    if (rawD >= 0.9997) {
        FragColor = vec4(1.0);
        return;
    }

    vec3 P = reconstructViewPos(vUV, rawD);
    float centerZ = -P.z;
    if (centerZ <= uNear * 1.05 || centerZ > 2400.0) {
        FragColor = vec4(1.0);
        return;
    }

    // Reconstruct geometric normal via finite differences in view space
    vec3 Px = reconstructViewPos(vUV + vec2(uTexelSize.x, 0.0), texture(uDepthTex, vUV + vec2(uTexelSize.x, 0.0)).r);
    vec3 Py = reconstructViewPos(vUV + vec2(0.0, uTexelSize.y), texture(uDepthTex, vUV + vec2(0.0, uTexelSize.y)).r);
    vec3 N = normalize(cross(Px - P, Py - P));
    if (length(N) < 0.01) N = vec3(0.0, 0.0, 1.0);
    if (dot(N, -P) < 0.0) N = -N;

    float angle = hash12(gl_FragCoord.xy) * 6.2831853;
    float ca = cos(angle), sa = sin(angle);
    mat2 rot = mat2(ca, -sa, sa, ca);

    float worldRad = clamp(uRadius * (0.04 + 0.003 * centerZ), 0.35, 3.8);
    float pixelRad = clamp(uRadius * 1.45 / max(centerZ * 0.08, 0.45), 3.0, 32.0);
    float occ = 0.0;

    const float GOLDEN_ANGLE = 2.39996323;
    for (int i = 0; i < 16; ++i) {
        float frac = (float(i) + 0.5) / 16.0;
        float r = sqrt(frac) * pixelRad;
        float th = float(i) * GOLDEN_ANGLE;
        vec2 off = rot * (vec2(cos(th), sin(th)) * r) * uTexelSize;
        vec2 suv = clamp(vUV + off, vec2(0.001), vec2(0.999));
        float sd = texture(uDepthTex, suv).r;
        if (sd >= 0.9997) continue;

        vec3 S = reconstructViewPos(suv, sd);
        vec3 D = S - P;
        float dist = length(D);
        if (dist < 0.001 || dist > worldRad * 1.95) continue;

        float cosH = dot(D / dist, N);
        float falloff = clamp(1.0 - (dist / (worldRad * 1.95)), 0.0, 1.0);
        // Normal-oriented horizon occlusion completely removes flat-plane self-shadowing!
        occ += max(cosH - 0.14, 0.0) * falloff * falloff;
    }

    float ao = 1.0 - (occ / 6.5) * uStrength;
    FragColor = vec4(vec3(clamp(ao, 0.25, 1.0)), 1.0);
}
)GLSL";

inline const char* SSAO_BLUR_FS = R"GLSL(
#version 330 core
out vec4 FragColor;
in vec2 vUV;

uniform sampler2D uSsaoTex;
uniform sampler2D uDepthTex;
uniform vec2 uTexelSize;
uniform float uNear;
uniform float uFar;

float linearizeDepth(float d) {
    float z = d * 2.0 - 1.0;
    return (2.0 * uNear * uFar) / max(uFar + uNear - z * (uFar - uNear), 0.0001);
}

void main() {
    float cDepth = linearizeDepth(texture(uDepthTex, vUV).r);
    float sum = 0.0;
    float wSum = 0.0;
    float thresh = max(0.08 * cDepth, 0.22);

    for (int y = -2; y <= 2; ++y) {
        for (int x = -2; x <= 2; ++x) {
            vec2 uv = clamp(vUV + vec2(x, y) * uTexelSize, vec2(0.001), vec2(0.999));
            float sDepth = linearizeDepth(texture(uDepthTex, uv).r);
            float dDiff = abs(sDepth - cDepth);
            float depthW = exp(-(dDiff * dDiff) / (2.0 * thresh * thresh));
            float spatialW = exp(-float(x * x + y * y) * 0.28);
            float w = depthW * spatialW;
            sum += texture(uSsaoTex, uv).r * w;
            wSum += w;
        }
    }
    FragColor = vec4(vec3(sum / max(wSum, 0.0001)), 1.0);
}
)GLSL";

// ============================================================================
// 8B. CINEMATIC ACES FILMIC + SSAO + BLOOM + GOD RAYS -> LDR FOR FXAA
// ============================================================================
inline const char* POST_FS = R"GLSL(
#version 330 core
out vec4 FragColor;
in vec2 vUV;

uniform sampler2D uSceneTex;
uniform sampler2D uBloomTex;
uniform sampler2D uSsaoTex;
uniform float uExposure;
uniform float uBloomStrength;
uniform float uSsaoStrength;
uniform float uTime;
uniform int uVisorMode;        // 0=normal/external, 1=cockpit canopy dust, 2=EVA curved visor
uniform float uDamageFlash;
uniform float uSlipWarp;
uniform vec2 uSunScreenPos;
uniform float uGodRayStrength;

vec3 ACESFilm(vec3 x) {
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

float hash12(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

void main() {
    vec2 uv = vUV;
    vec2 centered = uv * 2.0 - 1.0;
    float r2 = dot(centered, centered);

    float chroma = 0.00075 + uSlipWarp * 0.0080 + (uVisorMode == 2 ? r2 * 0.0018 : 0.0);
    vec2 dir = centered * chroma;

    vec3 hdr;
    hdr.r = texture(uSceneTex, uv + dir).r;
    hdr.g = texture(uSceneTex, uv).g;
    hdr.b = texture(uSceneTex, uv - dir).b;

    if (uSsaoStrength > 0.01) {
        float ao = texture(uSsaoTex, uv).r;
        float lum = dot(hdr, vec3(0.2126, 0.7152, 0.0722));
        float emissiveProtect = smoothstep(0.85, 2.2, lum);
        float aoFactor = mix(mix(1.0, ao, uSsaoStrength), 1.0, emissiveProtect);
        hdr *= aoFactor;
    }

    vec3 bloom = texture(uBloomTex, uv).rgb;
    hdr += bloom * uBloomStrength;

    // 20-tap jittered radial volumetric crepuscular god-rays (window shafts & crater rim glare)
    if (uGodRayStrength > 0.001) {
        vec2 delta = (uv - uSunScreenPos) * (0.90 / 20.0);
        float jitter = hash12(gl_FragCoord.xy + fract(uTime) * 17.0);
        vec2 rayUV = uv - delta * jitter;
        vec3 rays = vec3(0.0);
        float decay = 1.0;
        for (int i = 0; i < 20; ++i) {
            rayUV -= delta;
            if (rayUV.x < 0.0 || rayUV.x > 1.0 || rayUV.y < 0.0 || rayUV.y > 1.0) continue;
            vec3 s = texture(uSceneTex, rayUV).rgb;
            float sl = dot(s, vec3(0.2126, 0.7152, 0.0722));
            float gate = smoothstep(1.05, 3.6, sl);
            rays += min(s, vec3(6.0)) * gate * decay;
            decay *= 0.92;
        }
        hdr += rays * (uGodRayStrength / 20.0);
    }

    if (uSlipWarp > 0.01) {
        float ang = atan(centered.y, centered.x);
        float streaks = pow(0.5 + 0.5 * sin(ang * 38.0 + uTime * 18.0), 6.0) * smoothstep(0.12, 0.95, length(centered));
        hdr += vec3(0.45, 0.72, 1.0) * streaks * uSlipWarp * 1.4;
    }

    vec3 col = ACESFilm(hdr * uExposure);
    col = pow(col, vec3(1.0 / 2.2));

    float vig = 1.0 - r2 * (uVisorMode == 2 ? 0.30 : 0.14);
    col *= clamp(vig, 0.22, 1.0);

    if (uVisorMode == 1) {
        float glassDust = smoothstep(0.68, 1.25, length(centered)) * 0.025;
        col += vec3(0.92, 0.76, 0.56) * glassDust;
    }

    if (uDamageFlash > 0.001) {
        float edgeMask = smoothstep(0.35, 1.15, length(centered));
        col = mix(col, vec3(0.85, 0.12, 0.08), edgeMask * uDamageFlash * 0.62);
    }

    float luma = dot(col, vec3(0.299, 0.587, 0.114));
    FragColor = vec4(clamp(col, 0.0, 1.0), luma);
}
)GLSL";

// ============================================================================
// 8C. LUMA-BASED FXAA 3.11 + SUBTLE 35MM FILM GRAIN
// ============================================================================
inline const char* FXAA_FS = R"GLSL(
#version 330 core
out vec4 FragColor;
in vec2 vUV;

uniform sampler2D uLdrTex;
uniform vec2 uTexelSize;
uniform float uTime;

float hash12(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

void main() {
    float lM = texture(uLdrTex, vUV).a;
    float lN = texture(uLdrTex, vUV + vec2(0.0,  uTexelSize.y)).a;
    float lS = texture(uLdrTex, vUV + vec2(0.0, -uTexelSize.y)).a;
    float lE = texture(uLdrTex, vUV + vec2( uTexelSize.x, 0.0)).a;
    float lW = texture(uLdrTex, vUV + vec2(-uTexelSize.x, 0.0)).a;

    float lMin = min(lM, min(min(lN, lS), min(lE, lW)));
    float lMax = max(lM, max(max(lN, lS), max(lE, lW)));
    float range = lMax - lMin;

    vec3 col;
    if (range < max(0.0312, lMax * 0.125)) {
        col = texture(uLdrTex, vUV).rgb;
    } else {
        float lNW = texture(uLdrTex, vUV + vec2(-uTexelSize.x,  uTexelSize.y)).a;
        float lNE = texture(uLdrTex, vUV + vec2( uTexelSize.x,  uTexelSize.y)).a;
        float lSW = texture(uLdrTex, vUV + vec2(-uTexelSize.x, -uTexelSize.y)).a;
        float lSE = texture(uLdrTex, vUV + vec2( uTexelSize.x, -uTexelSize.y)).a;

        vec2 dir;
        dir.x = -((lNW + lNE) - (lSW + lSE));
        dir.y =  ((lNW + lSW) - (lNE + lSE));

        float dirReduce = max((lNW + lNE + lSW + lSE) * 0.03125, 0.0078125);
        float rcpDirMin = 1.0 / (min(abs(dir.x), abs(dir.y)) + dirReduce);
        dir = clamp(dir * rcpDirMin, vec2(-8.0), vec2(8.0)) * uTexelSize;

        vec3 rgbA = 0.5 * (
            texture(uLdrTex, vUV + dir * (1.0 / 3.0 - 0.5)).rgb +
            texture(uLdrTex, vUV + dir * (2.0 / 3.0 - 0.5)).rgb);
        vec3 rgbB = rgbA * 0.5 + 0.25 * (
            texture(uLdrTex, vUV + dir * -0.5).rgb +
            texture(uLdrTex, vUV + dir *  0.5).rgb);

        float lB = dot(rgbB, vec3(0.299, 0.587, 0.114));
        col = (lB < lMin || lB > lMax) ? rgbA : rgbB;
    }

    // Subtle organic 35mm sensor film grain applied after AA
    float grain = (hash12(gl_FragCoord.xy + fract(uTime) * 100.0) - 0.5) * 0.011;
    FragColor = vec4(clamp(col + grain, 0.0, 1.0), 1.0);
}
)GLSL";

// ============================================================================
// 9. 2D CRISP DIEGETIC HUD / MFD / TACTICAL MAP SHADER
// ============================================================================
inline const char* UI2D_VS = R"GLSL(
#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aColor;
uniform vec2 uScreenSize;
out vec4 vColor;
void main() {
    vec2 ndc = (aPos / uScreenSize) * 2.0 - 1.0;
    ndc.y = -ndc.y; // Top-left origin
    vColor = aColor;
    gl_Position = vec4(ndc, 0.0, 1.0);
}
)GLSL";

inline const char* UI2D_FS = R"GLSL(
#version 330 core
in vec4 vColor;
out vec4 FragColor;
void main() {
    FragColor = vColor;
}
)GLSL";

} // namespace meridian::shaders
