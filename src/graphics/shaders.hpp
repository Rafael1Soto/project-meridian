#pragma once

namespace meridian::shaders {

// ============================================================================
// 1. SHADOW DEPTH PASS (2048x2048 Hard-Vacuum Solar Shadow Map)
// ============================================================================
inline const char* SHADOW_VS = R"GLSL(
#version 330 core
layout(location = 0) in vec3 aPos;
uniform mat4 uLightSpace;
uniform mat4 uModel;
void main() {
    gl_Position = uLightSpace * uModel * vec4(aPos, 1.0);
}
)GLSL";

inline const char* SHADOW_FS = R"GLSL(
#version 330 core
void main() {}
)GLSL";

// ============================================================================
// 2. MAIN PBR COOK-TORRANCE GGX SHADER (Hard-Space + Planetshine + Local Lights)
// ============================================================================
inline const char* PBR_VS = R"GLSL(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;
layout(location = 3) in vec4 aTangent; // xyz = tangent, w = handedness
layout(location = 4) in vec4 aColor;   // rgb = per-vertex tint/wear, a = emissive mask

uniform mat4 uModel;
uniform mat4 uViewProj;
uniform mat4 uLightSpace;

out vec3 vWorldPos;
out vec3 vNormal;
out vec3 vTangent;
out vec3 vBitangent;
out vec2 vUV;
out vec4 vColor;
out vec4 vLightSpacePos;

void main() {
    vec4 wp = uModel * vec4(aPos, 1.0);
    vWorldPos = wp.xyz;
    mat3 nMat = mat3(transpose(inverse(uModel)));
    vec3 N = normalize(nMat * aNormal);
    vec3 T = normalize(nMat * aTangent.xyz);
    T = normalize(T - dot(T, N) * N);
    vec3 B = cross(N, T) * aTangent.w;

    vNormal = N;
    vTangent = T;
    vBitangent = B;
    vUV = aUV;
    vColor = aColor;
    vLightSpacePos = uLightSpace * wp;
    gl_Position = uViewProj * wp;
}
)GLSL";

inline const char* PBR_FS = R"GLSL(
#version 330 core
out vec4 FragColor;

in vec3 vWorldPos;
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
uniform float uWearAmount;
uniform float uDamageAmount;    // 0..1 physicalized kinetic battle-scorch & hull pitting (Doc 06 §2)
uniform float uWeldAmount;      // 0..1 unprimed zinc-chromate EVA field-repair patches (Doc 06 §2)
uniform float uSurfaceHaze;     // 0..1 subtle backlit regolith dust scatter on Vespera-II surface

// Up to 8 local dynamic point lights (cockpit strips, corridor lamps, engines, alert strobes, floodlights)
uniform int uNumPointLights;
uniform vec3 uPointPos[8];
uniform vec3 uPointColor[8];
uniform float uPointRadius[8];

const float PI = 3.14159265359;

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

vec3 evalCookTorrance(vec3 N, vec3 V, vec3 L, vec3 radiance, vec3 albedo, float roughness, float metallic, vec3 F0) {
    float NdotL = max(dot(N, L), 0.0);
    if (NdotL <= 0.0001) return vec3(0.0);
    vec3 H = normalize(V + L);
    float NDF = DistributionGGX(N, H, roughness);
    float G = GeometrySmith(N, V, L, roughness);
    vec3 F = FresnelSchlick(max(dot(H, V), 0.0), F0);

    vec3 spec = (NDF * G * F) / max(4.0 * max(dot(N, V), 0.001) * NdotL, 0.0001);
    vec3 kD = (vec3(1.0) - F) * (1.0 - metallic);
    return (kD * albedo / PI + spec) * radiance * NdotL;
}

float computeShadow(vec4 lightSpacePos, vec3 N, vec3 L) {
    vec3 proj = lightSpacePos.xyz / lightSpacePos.w;
    proj = proj * 0.5 + 0.5;
    if (proj.z > 1.0 || proj.x < 0.0 || proj.x > 1.0 || proj.y < 0.0 || proj.y > 1.0)
        return 1.0;

    float bias = max(0.0016 * (1.0 - max(dot(N, L), 0.0)), 0.00045);
    vec2 texelSize = 1.0 / vec2(textureSize(uShadowMap, 0));
    float shadow = 0.0;
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            float pcfDepth = texture(uShadowMap, proj.xy + vec2(x, y) * texelSize).r;
            shadow += (proj.z - bias > pcfDepth) ? 0.0 : 1.0;
        }
    }
    return shadow / 9.0;
}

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

void main() {
    vec2 uv = vUV * uUVScale;

    if (uIsMfdScreen == 1) {
        vec3 screenTex = texture(uAlbedoMap, vUV).rgb;
        float scan = 0.94 + 0.06 * sin(vUV.y * 420.0);
        vec3 V = normalize(uCamPos - vWorldPos);
        vec3 N = normalize(vNormal);
        float fres = pow(1.0 - max(dot(N, V), 0.0), 4.0);
        vec3 glassRefl = uSunColor * 0.08 * fres + vec3(0.04, 0.03, 0.02) * fres;
        FragColor = vec4(screenTex * scan * uEmissiveBoost + glassRefl, 1.0);
        return;
    }

    vec3 albedoSample = pow(texture(uAlbedoMap, uv).rgb, vec3(2.2));
    vec3 albedo = albedoSample * uTint * vColor.rgb;

    vec3 orm = texture(uORMMap, uv).rgb;
    float ao = orm.r;
    float roughness = clamp(orm.g * uRoughnessScale, 0.06, 0.98);
    float metallic = clamp(orm.b * uMetallicScale, 0.0, 1.0);

    // Subtle procedural micrometeoroid/machining wear modulation
    float grain = microHash(floor(uv * 512.0));
    roughness = clamp(roughness + (grain - 0.5) * 0.045 * (1.0 + uWearAmount), 0.06, 0.98);

    // Doc 06 §2: 4-Layer Physicalized Hull Battle-Damage & EVA Zinc-Chromate Weld Patches!
    vec3 damageEmissive = vec3(0.0);
    if (uDamageAmount > 0.05 && uIsInterior == 0) {
        float n1 = dmgNoise(uv * 5.5);
        float n2 = dmgNoise(uv * 16.0);
        float scar = smoothstep(0.82 - uDamageAmount * 0.40, 0.92 - uDamageAmount * 0.25, n1 * 0.65 + n2 * 0.35);
        albedo = mix(albedo, vec3(0.04, 0.038, 0.036), scar * 0.82);
        roughness = mix(roughness, 0.92, scar * 0.75);
        metallic = mix(metallic, 0.68, scar * 0.35);
        ao *= (1.0 - scar * 0.45);
        // Only glow molten amber-red on heavily battle-damaged hulls (> 45% structural damage)!
        float heavy = smoothstep(0.45, 0.85, uDamageAmount);
        damageEmissive = vec3(1.6, 0.32, 0.04) * scar * heavy * 0.75;
    }
    if (uWeldAmount > 0.01 && uIsInterior == 0) {
        vec2 wp = floor(uv * 3.0);
        float patchCell = microHash(wp + vec2(9.1, 4.7));
        vec2 wf = fract(uv * 3.0);
        float edgeBead = 1.0 - smoothstep(0.04, 0.11, min(min(wf.x, 1.0 - wf.x), min(wf.y, 1.0 - wf.y)));
        float patchMask = step(1.0 - uWeldAmount * 0.65, patchCell);
        // Unprimed grey zinc-chromate field patch (#6E757C) + bright metallic weld bead border
        vec3 zincGrey = pow(vec3(0.43, 0.46, 0.49), vec3(2.2));
        albedo = mix(albedo, mix(zincGrey, vec3(0.68, 0.66, 0.62), edgeBead * 0.65), patchMask * 0.85);
        roughness = mix(roughness, mix(0.42, 0.24, edgeBead), patchMask * 0.85);
        metallic = mix(metallic, mix(0.72, 0.92, edgeBead), patchMask * 0.85);
    }

    // Tangent-space normal mapping
    vec3 nMap = texture(uNormalMap, uv).rgb * 2.0 - 1.0;
    nMap.xy *= uNormalStrength;
    nMap = normalize(nMap);
    mat3 TBN = mat3(normalize(vTangent), normalize(vBitangent), normalize(vNormal));
    vec3 N = normalize(TBN * nMap);
    vec3 V = normalize(uCamPos - vWorldPos);

    vec3 F0 = mix(vec3(0.04), albedo, metallic);
    vec3 Lo = vec3(0.0);

    // 1. Primary Cinder K2V Sun Directional Light (intense harsh unfiltered sunlight in vacuum)
    vec3 Lsun = normalize(uSunDir);
    float shadow = (uIsInterior == 1) ? 0.35 : computeShadow(vLightSpacePos, N, Lsun);
    float sunScale = (uIsInterior == 1) ? 0.42 : 1.0;
    Lo += evalCookTorrance(N, V, Lsun, uSunColor * sunScale, albedo, roughness, metallic, F0) * shadow;

    // 2. Physically-Modeled Planetshine / Moonshine Bounce Light (Doc 06 §3)
    if (uIsInterior == 0) {
        vec3 Lplanet = normalize(uPlanetDir);
        float wrap = clamp(dot(N, Lplanet) * 0.5 + 0.5, 0.0, 1.0);
        vec3 planetIrr = uPlanetColor * (0.45 + 0.55 * wrap);
        Lo += evalCookTorrance(N, V, Lplanet, planetIrr * 2.1, albedo, clamp(roughness + 0.12, 0.1, 0.98), metallic, F0);

        vec3 skyBounce = mix(vec3(0.015, 0.018, 0.024), uPlanetColor * 0.34, wrap);
        Lo += albedo * skyBounce * ao * (1.0 - metallic * 0.55);

        vec3 R = reflect(-V, N);
        float rSunSharp = pow(max(dot(R, Lsun), 0.0), mix(90.0, 6.0, roughness));
        float rSunBroad = pow(max(dot(R, Lsun) * 0.5 + 0.5, 0.0), 3.0);
        float rPlan = pow(max(dot(R, Lplanet) * 0.5 + 0.5, 0.0), 2.5);
        vec3 Fv = FresnelSchlick(max(dot(N, V), 0.0), F0);
        vec3 envMetal = uSunColor * (0.28 * rSunSharp + 0.11 * rSunBroad * (0.35 + 0.65 * shadow))
                      + (uPlanetColor * 0.65 + vec3(0.14, 0.16, 0.20)) * rPlan;
        Lo += Fv * envMetal * ao * mix(0.28, 1.0, metallic) * (1.0 - roughness * 0.55);
    } else {
        vec3 upMix = mix(vec3(0.042, 0.038, 0.032), vec3(0.090, 0.082, 0.068), N.y * 0.5 + 0.5);
        Lo += albedo * upMix * ao * (1.0 - metallic * 0.45);
        vec3 Fv = FresnelSchlick(max(dot(N, V), 0.0), F0);
        Lo += Fv * vec3(0.12, 0.10, 0.075) * ao * (1.0 - roughness * 0.65);
    }

    // 3. Dynamic Local Point Lights (Cockpit strips, corridor lamps, concourse grow-lights, rover headlights, mass-driver flash!)
    for (int i = 0; i < uNumPointLights; ++i) {
        vec3 toL = uPointPos[i] - vWorldPos;
        float dist = length(toL);
        if (dist < uPointRadius[i]) {
            vec3 L = toL / max(dist, 0.001);
            float atten = clamp(1.0 - dist / uPointRadius[i], 0.0, 1.0);
            atten = (atten * atten) / (1.0 + 0.025 * dist * dist);
            Lo += evalCookTorrance(N, V, L, uPointColor[i] * atten, albedo, roughness, metallic, F0);
        }
    }

    // 4. Emissive (Texture emissive + dynamic radiator glow / viewport lights / hot battle-scorch)
    vec3 texEm = texture(uEmissiveMap, uv).rgb;
    vec3 emissive = texEm * uEmissiveBoost + uEmissiveColor * vColor.a + damageEmissive;

    vec3 finalCol = Lo + emissive;

    // 5. Optional backlit lunar regolith dust scatter on Vespera-II surface!
    if (uSurfaceHaze > 0.001) {
        float dist = length(vWorldPos - uCamPos);
        float fogAmt = 1.0 - exp(-dist * 0.0016 * uSurfaceHaze);
        float sunForward = pow(max(dot(-V, Lsun), 0.0), 3.0);
        vec3 dustCol = mix(vec3(0.12, 0.13, 0.15), vec3(0.45, 0.40, 0.34), sunForward);
        finalCol = mix(finalCol, dustCol, clamp(fogAmt * 0.55, 0.0, 0.55));
    }

    FragColor = vec4(finalCol, 1.0);
}
)GLSL";

// ============================================================================
// 3. PHOTOREALISTIC PLANET & MOON SHADER (Procedural Craters, Bands, Scattering, Ring Shadow)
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

// Fast GPU 3D gradient/value noise & procedural crater field for crisp close-up lunar horizons!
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

// Multi-scale lunar crater height field (sharp rims + sunken dark basalt bowls!)
float craterLayer(vec3 p, float scale) {
    vec3 q = p * scale;
    vec3 i = floor(q);
    float h = 0.0;
    for (int z = -1; z <= 1; ++z) {
        for (int y = -1; y <= 1; ++y) {
            for (int x = -1; x <= 1; ++x) {
                vec3 c = i + vec3(x, y, z);
                vec3 rnd = vec3(hash31(c), hash31(c + 17.3), hash31(c + 43.1));
                vec3 center = c + 0.15 + 0.7 * rnd;
                float rad = 0.24 + 0.42 * hash31(c + 91.7);
                float d = length(q - center) / rad;
                if (d < 1.35) {
                    float bowl = (d < 1.0) ? (d * d - 1.0) * 0.9 : 0.0;
                    float rim = exp(-pow((d - 0.94) * 5.2, 2.0)) * 0.34;
                    h += (bowl + rim);
                }
            }
        }
    }
    return h;
}

float lunarHeight(vec3 p) {
    float maria = fbm3(p * 3.2);
    float c1 = craterLayer(p, 5.5) * 0.42;
    float c2 = craterLayer(p, 14.5) * 0.22;
    float c3 = craterLayer(p, 38.0) * 0.09;
    float micro = fbm3(p * 42.0) * 0.08;
    return maria * 0.35 + c1 + c2 + c3 + micro;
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
    float bands = 0.5 + 0.5 * sin(u * 48.0) * sin(u * 19.0 + 1.1);
    float gap = smoothstep(0.02, 0.05, abs(u - 0.58));
    float density = (0.35 + 0.55 * bands) * gap * smoothstep(0.0, 0.06, u) * smoothstep(1.0, 0.92, u);
    return 1.0 - density * 0.72;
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
    float roughness = 0.88;

    if (uBodyType == 2) {
        // VESPERA-II: Apollo-grade cratered low-G grey-basalt lunar moon (matching UI_Concept_01 & Concept 03!)
        float h = lunarHeight(p);
        float eps = 0.0038;
        vec3 t1 = normalize(cross(abs(p.y) < 0.9 ? vec3(0,1,0) : vec3(1,0,0), p));
        vec3 t2 = cross(p, t1);
        float hx = lunarHeight(normalize(p + t1 * eps));
        float hy = lunarHeight(normalize(p + t2 * eps));
        vec3 wt1 = normalize(cross(abs(N.y) < 0.9 ? vec3(0,1,0) : vec3(1,0,0), N));
        vec3 wt2 = cross(N, wt1);
        perturbedN = normalize(N - (wt1 * (hx - h) + wt2 * (hy - h)) * 3.4);

        float mariaMask = smoothstep(0.32, 0.66, fbm3(p * 2.6));
        float fineRegolith = fbm3(p * 32.0);
        vec3 darkBasalt = vec3(0.20, 0.205, 0.215);
        vec3 highlandRegolith = vec3(0.49, 0.485, 0.47);
        vec3 ejecta = vec3(0.70, 0.69, 0.67);
        albedo = mix(darkBasalt, highlandRegolith, mariaMask);
        albedo = mix(albedo, ejecta, clamp(h * 0.36 + fineRegolith * 0.14, 0.0, 0.48));
        float rays = smoothstep(0.64, 0.88, fbm3(p * 9.5));
        albedo += vec3(0.08) * rays;
        atmoColor = vec3(0.45, 0.50, 0.58);
        atmoDensity = 0.06;
        roughness = 0.96;
    } else if (uBodyType == 1) {
        // VESPERA: Scorched rust-red terrestrial world with CO2 atmospheric haze
        float elev = fbm3(p * 4.5) + craterLayer(p, 7.0) * 0.25;
        float dust = fbm3(p * 14.0 + vec3(uTime * 0.002, 0, 0));
        vec3 canyon = vec3(0.24, 0.11, 0.07);
        vec3 rust = vec3(0.58, 0.25, 0.14);
        vec3 ochreDust = vec3(0.76, 0.46, 0.28);
        albedo = mix(canyon, rust, smoothstep(0.28, 0.65, elev));
        albedo = mix(albedo, ochreDust, smoothstep(0.55, 0.85, dust) * 0.6);
        atmoColor = vec3(0.95, 0.52, 0.28);
        atmoDensity = 0.68;
        roughness = 0.85;
    } else if (uBodyType == 3) {
        // BRIMSTONE: Banded ochre, sulfur-yellow & bruised violet gas giant (Concept 01!)
        float lat = p.y;
        float turb = fbm3(vec3(p.x * 3.5, p.y * 12.0, p.z * 3.5)) * 0.18;
        float turb2 = fbm3(vec3(p.x * 9.0 + turb * 4.0, p.y * 24.0, p.z * 9.0));
        float bandCoord = lat * 9.5 + turb * 5.2;
        float b1 = 0.5 + 0.5 * sin(bandCoord * 3.14159);
        float b2 = 0.5 + 0.5 * cos(bandCoord * 1.65 + 0.8);

        vec3 ochre = vec3(0.72, 0.54, 0.34);
        vec3 cream = vec3(0.86, 0.78, 0.64);
        vec3 sulfur = vec3(0.68, 0.56, 0.26);
        vec3 violet = vec3(0.30, 0.23, 0.31);
        albedo = mix(ochre, cream, b1);
        albedo = mix(albedo, sulfur, b2 * 0.45);
        albedo = mix(albedo, violet, smoothstep(0.55, 0.88, turb2) * 0.48);
        // Great storm oval
        float stormD = length(vec2((p.x - 0.35) * 1.4, (p.y + 0.22) * 3.2));
        float storm = exp(-stormD * stormD * 14.0);
        albedo = mix(albedo, vec3(0.85, 0.44, 0.22), storm * 0.75);
        atmoColor = vec3(0.86, 0.68, 0.48);
        atmoDensity = 0.58;
        roughness = 0.78;
    } else {
        // KESTREL'S WATCH: Fractured cryogenic water-ice moon (-170C)
        float cracks = abs(fbm3(p * 11.0) - 0.5);
        float ridge = 1.0 - smoothstep(0.0, 0.08, cracks);
        albedo = mix(vec3(0.58, 0.68, 0.78), vec3(0.22, 0.32, 0.42), ridge * 0.75);
        atmoColor = vec3(0.45, 0.74, 0.98);
        atmoDensity = 0.35;
        roughness = 0.42;
    }

    // Oren-Nayar / Lommel-Seeliger inspired lunar diffuse + crisp terminator
    float NdotL = dot(perturbedN, L);
    float rawNdotL = dot(N, L);
    float terminator = smoothstep(-0.08, 0.14, rawNdotL);
    float diff = max(NdotL, 0.0);
    // Airless regolith backscattering boost near full phase, razor-sharp dark side!
    float lunarDiff = pow(diff, uBodyType == 2 ? 0.78 : 0.92) * terminator;

    vec3 col = albedo * uSunColor * lunarDiff * ringSh * 1.15;

    // Fresnel Rayleigh/Mie Atmospheric Limb Scattering
    float NdotV = max(dot(N, V), 0.0);
    float rim = pow(1.0 - NdotV, 3.4);
    float daySide = smoothstep(-0.18, 0.35, rawNdotL);
    float sunsetBand = exp(-pow((rawNdotL - 0.04) * 5.5, 2.0));
    vec3 limbScatter = atmoColor * rim * daySide * atmoDensity * 2.1;
    limbScatter += vec3(1.0, 0.42, 0.15) * rim * sunsetBand * atmoDensity * 0.85;
    col += limbScatter * uSunColor * ringSh;

    // Tiny subtle specular glint on icy moon
    if (uBodyType == 4) {
        vec3 H = normalize(V + L);
        float sp = pow(max(dot(perturbedN, H), 0.0), 48.0) * terminator * ringSh;
        col += vec3(0.6, 0.8, 1.0) * sp * 0.45;
    }

    FragColor = vec4(col, 1.0);
}
)GLSL";

// ============================================================================
// 4. PLANETARY RING SHADER (Cassini gaps + Analytic Planet Umbra Shadow!)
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

void main() {
    float r = length(vLocalXZ);
    if (r < uInnerR || r > uOuterR) discard;
    float u = (r - uInnerR) / (uOuterR - uInnerR);

    // Multi-frequency concentric ice/silicate ring structure + sharp gaps
    float d1 = 0.5 + 0.5 * sin(u * 55.0);
    float d2 = 0.5 + 0.5 * sin(u * 145.0 + 1.3);
    float d3 = 0.5 + 0.5 * sin(u * 310.0 + 2.7);
    float gap1 = smoothstep(0.015, 0.045, abs(u - 0.58));
    float gap2 = smoothstep(0.008, 0.025, abs(u - 0.27));
    float edgeFade = smoothstep(0.0, 0.06, u) * smoothstep(1.0, 0.90, u);
    float alpha = clamp((0.18 + 0.45 * d1 + 0.22 * d2 + 0.10 * d3) * gap1 * gap2 * edgeFade, 0.0, 0.86);
    if (alpha < 0.02) discard;

    // Analytic ray-sphere intersection for planetary umbra cast across the rings!
    vec3 rel = vWorldPos - uPlanetCenter;
    vec3 L = normalize(uSunDir);
    float b = dot(rel, L);
    float shadow = 1.0;
    if (b < 0.0) {
        vec3 perp = rel - L * b;
        float distFromAxis = length(perp);
        shadow = smoothstep(uPlanetRadius * 0.985, uPlanetRadius * 1.015, distFromAxis);
    }

    // Forward/backscattering phase boost
    vec3 V = normalize(uCamPos - vWorldPos);
    float phase = 0.65 + 0.45 * pow(max(dot(-V, L), 0.0), 3.0);

    vec3 ringCol = mix(uRingTint * 0.72, uRingTint * 1.18, d2) * uSunColor * phase * (0.02 + 0.98 * shadow);
    FragColor = vec4(ringCol, alpha);
}
)GLSL";

// ============================================================================
// 5. DEEP-SPACE PROCEDURAL SKYBOX + MILKY WAY + CINDER K2V CORONA SHADER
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
    float core = exp(-d * d * 190.0);
    // Physically realistic blackbody star tint (blue-white O/B -> warm K/M)
    float temp = hash3(cell + 7.9);
    vec3 tint = mix(vec3(0.68, 0.80, 1.0), vec3(1.0, 0.84, 0.64), temp);
    float mag = pow(hash3(cell + 13.3), 2.8);
    return tint * core * brightness * (0.25 + 2.2 * mag);
}

void main() {
    vec4 farPt = uInvViewProj * vec4(vNDC, 1.0, 1.0);
    vec3 dir = normalize(farPt.xyz / farPt.w);

    // Hard-vacuum near-black space (no fake bright space fog! Doc 06 §3)
    vec3 col = vec3(0.0018, 0.0022, 0.0032);

    // Subtle realistic Orion Spur Milky Way galactic dust band
    vec3 galAxis = normalize(vec3(0.32, 0.86, -0.39));
    float plane = exp(-pow(dot(dir, galAxis) * 4.4, 2.0));
    float dust = noise3(dir * 5.5) * 0.6 + noise3(dir * 14.0) * 0.4;
    float darkLane = smoothstep(0.38, 0.68, noise3(dir * 8.0 + 3.1));
    vec3 mwCol = mix(vec3(0.018, 0.024, 0.038), vec3(0.042, 0.034, 0.026), dust);
    col += mwCol * plane * (0.35 + 0.65 * (1.0 - darkLane * 0.72));

    // Multi-tier pinpoint stars
    col += starLayer(dir, 145.0, 0.945, 1.65);
    col += starLayer(dir, 270.0, 0.962, 0.95);
    col += starLayer(dir, 430.0, 0.974, 0.45);

    // Cinder (HD-88412, K2V Orange-Dwarf Star): Intense HDR disk + volumetric corona + subtle anamorphic flare
    vec3 L = normalize(uSunDir);
    float cosSun = max(dot(dir, L), 0.0);
    float disk = smoothstep(0.99935, 0.99972, cosSun);
    float innerCorona = pow(cosSun, 650.0) * 6.5;
    float outerCorona = pow(cosSun, 42.0) * 0.42;
    float wideHaze = pow(cosSun, 8.0) * 0.055;

    // Subtle horizontal anamorphic optical streak (Doc 06 §3)
    vec3 right = normalize(cross(vec3(0,1,0), L));
    vec3 up = cross(L, right);
    float dx = dot(dir - L, right);
    float dy = dot(dir - L, up);
    float streak = exp(-abs(dy) * 140.0) * exp(-abs(dx) * 8.5) * smoothstep(0.75, 0.98, cosSun) * 0.85;

    col += uSunColor * (disk * 18.0 + innerCorona + outerCorona + wideHaze);
    col += vec3(1.0, 0.78, 0.52) * streak;

    FragColor = vec4(col, 1.0);
}
)GLSL";

// ============================================================================
// 6. VOLUMETRIC ADDITIVE PLUME / LASER / PARTICLE SHADER (HDR Emissive)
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
uniform int uMode; // 0=vacuum thruster plume, 1=solid glowing beam/bolt, 2=Cherenkov ring energy

void main() {
    vec3 V = normalize(uCamPos - vWorldPos);
    vec3 N = normalize(vNormal);
    float edge = pow(abs(dot(N, V)), 1.35);

    if (uMode == 0) {
        // Vacuum rocket expansion plume: intensely bright throat (vUV.y=0), rapidly expanding fade (vUV.y=1)
        float along = clamp(1.0 - vUV.y, 0.0, 1.0);
        float flicker = 0.92 + 0.08 * sin(uTime * 42.0 + vUV.y * 12.0);
        float core = pow(along, 2.4) * edge * flicker;
        vec3 col = mix(uColor, vec3(1.0, 0.96, 0.88), pow(along, 4.0) * 0.85);
        FragColor = vec4(col * core * uIntensity, clamp(core, 0.0, 1.0));
    } else if (uMode == 1) {
        FragColor = vec4(uColor * uIntensity * (0.45 + 0.55 * edge), 1.0);
    } else {
        float pulse = 0.72 + 0.28 * sin(uTime * 3.5 + vUV.x * 24.0);
        float fres = 0.35 + 0.65 * pow(1.0 - abs(dot(N, V)), 1.5);
        FragColor = vec4(uColor * uIntensity * pulse * fres, 0.85);
    }
}
)GLSL";

// ============================================================================
// 7. HDR BLOOM THRESHOLD & GAUSSIAN BLUR SHADERS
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

inline const char* BLOOM_EXTRACT_FS = R"GLSL(
#version 330 core
out vec4 FragColor;
in vec2 vUV;
uniform sampler2D uSceneTex;
uniform float uThreshold;

void main() {
    vec3 c = texture(uSceneTex, vUV).rgb;
    float lum = dot(c, vec3(0.2126, 0.7152, 0.0722));
    float soft = smoothstep(uThreshold * 0.7, uThreshold * 1.4, lum);
    vec3 bright = c * soft;
    // Clamp extreme HDR spikes to prevent firefly artifacts
    bright = min(bright, vec3(12.0));
    FragColor = vec4(bright, 1.0);
}
)GLSL";

inline const char* BLOOM_BLUR_FS = R"GLSL(
#version 330 core
out vec4 FragColor;
in vec2 vUV;
uniform sampler2D uImage;
uniform vec2 uDirection; // (1/w, 0) or (0, 1/h)

void main() {
    const float w[5] = float[](0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216);
    vec3 res = texture(uImage, vUV).rgb * w[0];
    for (int i = 1; i < 5; ++i) {
        vec2 off = uDirection * float(i) * 1.85;
        res += texture(uImage, vUV + off).rgb * w[i];
        res += texture(uImage, vUV - off).rgb * w[i];
    }
    FragColor = vec4(res, 1.0);
}
)GLSL";

// ============================================================================
// 8A. DEPTH-BUFFER SCREEN-SPACE AMBIENT OCCLUSION (SSAO) SHADER
// ============================================================================
inline const char* SSAO_FS = R"GLSL(
#version 330 core
out vec4 FragColor;
in vec2 vUV;

uniform sampler2D uDepthTex;
uniform vec2 uTexelSize;
uniform float uNear;
uniform float uFar;
uniform float uRadius;
uniform float uStrength;

float linearizeDepth(float d) {
    float z = d * 2.0 - 1.0;
    return (2.0 * uNear * uFar) / max(uFar + uNear - z * (uFar - uNear), 0.0001);
}

float hash12(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

void main() {
    float rawD = texture(uDepthTex, vUV).r;
    if (rawD >= 0.9998) {
        FragColor = vec4(1.0);
        return;
    }
    float centerZ = linearizeDepth(rawD);
    // Skip ultra-distant planets/skybox so SSAO focuses on crisp contact crevices (< 2500m)
    if (centerZ > 2400.0) {
        FragColor = vec4(1.0);
        return;
    }

    float angle = hash12(vUV * vec2(1920.0, 1080.0)) * 6.2831853;
    float ca = cos(angle), sa = sin(angle);
    mat2 rot = mat2(ca, -sa, sa, ca);

    const vec2 kernel[12] = vec2[](
        vec2( 0.25,  0.10), vec2(-0.22,  0.24), vec2( 0.12, -0.30), vec2(-0.32, -0.14),
        vec2( 0.55,  0.22), vec2(-0.48,  0.42), vec2( 0.34, -0.56), vec2(-0.60, -0.35),
        vec2( 0.85,  0.30), vec2(-0.78,  0.62), vec2( 0.48, -0.86), vec2(-0.92, -0.40)
    );

    float occ = 0.0;
    float pixelRad = clamp(uRadius / max(centerZ * 0.055, 0.35), 3.0, 26.0);
    for (int i = 0; i < 12; ++i) {
        vec2 off = (rot * kernel[i]) * pixelRad * uTexelSize;
        float sampleD = texture(uDepthTex, clamp(vUV + off, vec2(0.001), vec2(0.999))).r;
        float sampleZ = linearizeDepth(sampleD);
        float delta = centerZ - sampleZ;
        float rangeCheck = smoothstep(0.0, 1.0, (centerZ * 0.18 + 0.8) / max(abs(delta), 0.001));
        if (delta > 0.015 * centerZ + 0.012 && delta < centerZ * 0.22 + 1.5) {
            occ += rangeCheck;
        }
    }
    float ao = 1.0 - (occ / 12.0) * uStrength;
    FragColor = vec4(clamp(ao, 0.32, 1.0));
}
)GLSL";

// ============================================================================
// 8B. CINEMATIC ACES FILMIC TONEMAPPING + SSAO + VISOR / CANOPY POST-PROCESS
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
uniform int uVisorMode;     // 0=normal/external, 1=cockpit subtle canopy glass, 2=EVA curved helmet visor
uniform float uDamageFlash; // 0..1 crimson hull-hit / G-LOC pulse
uniform float uSlipWarp;    // 0..1 radial optical compression during Slip-Drive jump

// Stephen Hill / Narkowicz ACES Filmic Tone Mapping Curve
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

    // Subtle Slip-Drive radial optical stretch + chromatic shift
    float chroma = 0.0010 + uSlipWarp * 0.0085 + (uVisorMode == 2 ? r2 * 0.0020 : 0.0);
    vec2 dir = centered * chroma;

    vec3 hdr;
    hdr.r = texture(uSceneTex, uv + dir).r;
    hdr.g = texture(uSceneTex, uv).g;
    hdr.b = texture(uSceneTex, uv - dir).b;

    // 5-tap softened SSAO contact occlusion (preserves glowing HDR highlights!)
    if (uSsaoStrength > 0.01) {
        vec2 ts = 1.0 / vec2(textureSize(uSsaoTex, 0));
        float ao = texture(uSsaoTex, uv).r * 0.40
                 + texture(uSsaoTex, uv + vec2( ts.x,  ts.y)).r * 0.15
                 + texture(uSsaoTex, uv + vec2(-ts.x,  ts.y)).r * 0.15
                 + texture(uSsaoTex, uv + vec2( ts.x, -ts.y)).r * 0.15
                 + texture(uSsaoTex, uv + vec2(-ts.x, -ts.y)).r * 0.15;
        float lum = dot(hdr, vec3(0.2126, 0.7152, 0.0722));
        float emissiveProtect = smoothstep(0.85, 2.2, lum);
        float aoFactor = mix(mix(1.0, ao, uSsaoStrength), 1.0, emissiveProtect);
        hdr *= aoFactor;
    }

    vec3 bloom = texture(uBloomTex, uv).rgb;
    hdr += bloom * uBloomStrength;

    // Slip-Drive starlight blue-white radial streak wash
    if (uSlipWarp > 0.01) {
        float ang = atan(centered.y, centered.x);
        float streaks = pow(0.5 + 0.5 * sin(ang * 38.0 + uTime * 18.0), 6.0) * smoothstep(0.12, 0.95, length(centered));
        hdr += vec3(0.45, 0.72, 1.0) * streaks * uSlipWarp * 1.4;
    }

    vec3 col = ACESFilm(hdr * uExposure);
    col = pow(col, vec3(1.0 / 2.2));

    // Optical vignette
    float vig = 1.0 - r2 * (uVisorMode == 2 ? 0.34 : 0.15);
    col *= clamp(vig, 0.18, 1.0);

    // Subtle cockpit canopy micro-dust/reflection sheen near top edges
    if (uVisorMode == 1) {
        float glassDust = smoothstep(0.65, 1.25, length(centered)) * 0.030;
        col += vec3(0.92, 0.76, 0.56) * glassDust;
    }

    // Damage / thermal alert crimson rim pulse
    if (uDamageFlash > 0.001) {
        float edgeMask = smoothstep(0.35, 1.15, length(centered));
        col = mix(col, vec3(0.85, 0.12, 0.08), edgeMask * uDamageFlash * 0.65);
    }

    // Subtle organic 35mm sensor film grain
    float grain = (hash12(uv * vec2(1920.0, 1080.0) + fract(uTime) * 100.0) - 0.5) * 0.014;
    col = clamp(col + grain, 0.0, 1.0);

    FragColor = vec4(col, 1.0);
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
