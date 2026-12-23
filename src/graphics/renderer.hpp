#pragma once

#include "../core/math_types.hpp"
#include "gl_loader.hpp"
#include "mesh_builder.hpp"
#include "npc_creator.hpp"
#include "proc_textures.hpp"
#include "shaders.hpp"
#include "../sim/player.hpp"
#include "../sim/world.hpp"
#include "../ui/cockpit_mfd.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <png.h>
#include <string>
#include <vector>

namespace meridian {

struct PointLightData {
    Vec3 pos;
    Vec3 color;
    float radius = 10.0f;
};

// Complete Photorealistic HDR PBR OpenGL 3.3 Core Rendering Pipeline:
// - 4x MSAA HDR Renderbuffer FBO (with automatic non-MSAA fallback)
// - 3072x3072 Hard-Vacuum Solar Shadow Map + 16-tap rotated Vogel PCF
// - Camera-Relative 32-bit Transforms from 64-bit Heliocentric Coordinates
// - Cook-Torrance GGX PBR + Procedural HDR IBL + Fdez-Aguera Multi-Scatter
// - Human Skin Subsurface Scattering (SSS), Anisotropic Hair & Clear Poly Visors
// - Normal-Oriented Horizon SSAO (GTAO) + 5x5 Bilateral Depth-Aware Blur
// - 5-Tier Progressive HDR Bloom (Karis 13-tap downsample + 9-tap tent upsample)
// - Radial Volumetric Crepuscular God-Rays + ACES Filmic + FXAA 3.11 + 35mm Grain
class MeridianRenderer {
public:
    int width = 1280;
    int height = 720;

    GLuint progShadow = 0;
    GLuint progPbr = 0;
    GLuint progPlanet = 0;
    GLuint progRing = 0;
    GLuint progSkybox = 0;
    GLuint progFx = 0;
    GLuint progBloomDown = 0;
    GLuint progBloomUp = 0;
    GLuint progSsao = 0;
    GLuint progSsaoBlur = 0;
    GLuint progPost = 0;
    GLuint progFxaa = 0;

    static constexpr int SHADOW_RES = 3072;
    static constexpr int BLOOM_MIPS = 5;
    GLuint shadowFbo = 0;
    GLuint shadowTex = 0;

    // 4x MSAA HDR Scene Renderbuffer FBO
    bool msaaEnabled = false;
    GLuint hdrMsaaFbo = 0;
    GLuint hdrMsaaColorRbo = 0;
    GLuint hdrMsaaDepthRbo = 0;

    // Resolved HDR Scene FBO (RGBA16F color + sampleable Depth24 texture)
    GLuint hdrFbo = 0;
    GLuint hdrColorTex = 0;
    GLuint hdrDepthTex = 0;

    // Half-Res SSAO + Bilateral Blur FBOs
    GLuint ssaoFbo = 0;
    GLuint ssaoTex = 0;
    GLuint ssaoBlurFbo = 0;
    GLuint ssaoBlurTex = 0;

    // 5-Tier Progressive Bloom Mip Chain
    GLuint bloomMipFbo[BLOOM_MIPS]{};
    GLuint bloomMipTex[BLOOM_MIPS]{};
    int bloomMipW[BLOOM_MIPS]{};
    int bloomMipH[BLOOM_MIPS]{};

    // LDR FBO feeding FXAA 3.11
    GLuint ldrFbo = 0;
    GLuint ldrTex = 0;

    GLuint quadVao = 0;
    GLuint quadVbo = 0;

    MaterialLibrary materials;
    MeshLibrary meshes;
    NpcRendererCreator npcCreator;
    MeshBundle studioStage;

    void init(int w, int h) {
        width = w;
        height = h;

        progShadow = gl::compileProgram("Shadow", shaders::SHADOW_VS, shaders::SHADOW_FS);
        progPbr = gl::compileProgram("PBR", shaders::PBR_VS, shaders::PBR_FS);
        progPlanet = gl::compileProgram("Planet", shaders::PLANET_VS, shaders::PLANET_FS);
        progRing = gl::compileProgram("Ring", shaders::RING_VS, shaders::RING_FS);
        progSkybox = gl::compileProgram("Skybox", shaders::SKYBOX_VS, shaders::SKYBOX_FS);
        progFx = gl::compileProgram("FX", shaders::FX_VS, shaders::FX_FS);
        progBloomDown = gl::compileProgram("BloomDown", shaders::QUAD_VS, shaders::BLOOM_DOWNSAMPLE_FS);
        progBloomUp = gl::compileProgram("BloomUp", shaders::QUAD_VS, shaders::BLOOM_UPSAMPLE_FS);
        progSsao = gl::compileProgram("SSAO", shaders::QUAD_VS, shaders::SSAO_FS);
        progSsaoBlur = gl::compileProgram("SSAOBlur", shaders::QUAD_VS, shaders::SSAO_BLUR_FS);
        progPost = gl::compileProgram("Post", shaders::QUAD_VS, shaders::POST_FS);
        progFxaa = gl::compileProgram("FXAA", shaders::QUAD_VS, shaders::FXAA_FS);

        const float quadVerts[12] = {-1, -1, 1, -1, 1, 1, -1, -1, 1, 1, -1, 1};
        gl::fn.GenVertexArrays(1, &quadVao);
        gl::fn.GenBuffers(1, &quadVbo);
        gl::fn.BindVertexArray(quadVao);
        gl::fn.BindBuffer(GL_ARRAY_BUFFER, quadVbo);
        gl::fn.BufferData(GL_ARRAY_BUFFER, sizeof(quadVerts), quadVerts, GL_STATIC_DRAW);
        gl::fn.EnableVertexAttribArray(0);
        gl::fn.VertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
        gl::fn.BindVertexArray(0);

        initShadowFbo();
        initHdrAndBloomFbos(w, h);

        materials.initAll();
        meshes.initAll();
        npcCreator.initDefaultRoster();
        buildStudioStage();
    }

    void resize(int w, int h) {
        if (w <= 0 || h <= 0 || (w == width && h == height)) return;
        width = w;
        height = h;
        initHdrAndBloomFbos(w, h);
    }

    void renderWorld(const World& world, const PlayerState& player, const CockpitMfdRenderer& mfds, float timeSec) {
        if (player.mode == PlayerMode::SurfaceRover) {
            renderSurfaceScene(world, player, mfds, timeSec);
            return;
        }
        if (player.mode == PlayerMode::StationConcourse) {
            renderConcourseScene(world, player, mfds, timeSec);
            return;
        }
        if (player.mode == PlayerMode::NpcStudio) {
            renderNpcStudioScene(player, mfds, timeSec);
            return;
        }

        Vec3d camWorld;
        Quat camRot;
        player.getCameraPose(camWorld, camRot);

        Mat4 view = Mat4::lookAt({0, 0, 0}, camRot.forward(), camRot.up());
        float fovDeg = (player.mode == PlayerMode::CockpitFlight) ? 62.0f
                       : ((player.mode == PlayerMode::WalkInterior) ? 72.0f
                       : ((player.mode == PlayerMode::ZeroGEVA) ? 68.0f : 56.0f));
        float aspect = static_cast<float>(width) / std::max(1, height);
        float zNear = 0.08f, zFar = 350000.0f;
        float fovRad = fovDeg * DEG2RADf;
        Mat4 proj = Mat4::perspective(fovRad, aspect, zNear, zFar);
        Mat4 invProj = invertPerspective(fovRad, aspect, zNear, zFar);
        Mat4 viewProj = proj * view;
        Mat4 invViewProj = invertViewProjNoTranslation(camRot, fovRad, aspect);

        Vec3 sunDir = world.getSunDirectionFrom(camWorld);
        Vec3 sunColor = world.activeStarColor * 4.35f;
        Vec3 planetDir, planetCol;
        world.getPlanetShine(camWorld, planetDir, planetCol);

        auto pickStationMesh = [&](int kind) -> const MeshBundle& {
            if (kind == 1) return meshes.stationCinderGate;
            if (kind == 2) return meshes.stationFoundry09;
            if (kind == 6) return meshes.stationKestrelHive;
            if (kind == 7) return meshes.stationPlayerModular;
            return meshes.stationPortVesper;
        };

        Vec3 shipRel = (player.shipPos - camWorld).toFloat();
        float pScale = meshes.getShipVisualScale(player.shipType);
        float shadowExtent = (player.mode == PlayerMode::ExternalOrbit || player.mode == PlayerMode::ZeroGEVA) ? (95.0f * pScale) : 340.0f;
        Vec3 lightEye = shipRel + sunDir * (shadowExtent * 1.9f);
        Vec3 lightUp = (std::fabs(sunDir.y) < 0.9f) ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
        Mat4 lightSpace = Mat4::ortho(-shadowExtent, shadowExtent, -shadowExtent, shadowExtent, 1.0f, shadowExtent * 4.8f) *
                          Mat4::lookAt(lightEye, shipRel, lightUp);

        std::vector<PointLightData> lights;
        gatherPointLights(world, player, camWorld, timeSec, lights);

        // PASS 1: 3072x3072 SOLAR SHADOW MAP
        beginShadowPass(lightSpace);
        if (player.mode == PlayerMode::ExternalOrbit || player.mode == PlayerMode::ZeroGEVA) {
            drawBundleShadow(meshes.getShipMesh(player.shipType), Mat4::trs(shipRel, player.shipRot, {pScale, pScale, pScale}));
        }
        for (const auto& st : world.stations) {
            Vec3d rel = st.pos - camWorld;
            if (rel.length() < 3400.0) {
                drawBundleShadow(pickStationMesh(st.stationKind), Mat4::trs(rel.toFloat(), st.rot, {1, 1, 1}), st.centrifugeAngle);
            }
        }
        for (const auto& sh : world.ships) {
            Vec3d rel = sh.pos - camWorld;
            if (rel.length() < 1600.0) {
                float sc = meshes.getShipVisualScale(sh.archetype);
                drawBundleShadow(meshes.getShipMesh(sh.archetype), Mat4::trs(rel.toFloat(), sh.rot, {sc, sc, sc}));
            }
        }
        glCullFace(GL_BACK);

        // PASS 2: MAIN MSAA HDR PBR SCENE PASS
        beginScenePass(0.0f, 0.0f, 0.0f);

        drawSkybox(invViewProj, sunDir, sunColor, timeSec);

        // Planets & Shadowed Rings
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);
        for (const auto& b : world.bodies) {
            Vec3d rel = b.pos - camWorld;
            if (rel.length() > 280000.0) continue;
            int shaderBody = (b.bodyType == 5) ? 4 : b.bodyType;
            drawPlanetBody(shaderBody, rel.toFloat(), b.radius, b.rotationAngle, b.hasRings,
                           b.ringTilt, b.ringInner, b.ringOuter, viewProj, sunDir, sunColor, timeSec);
        }
        for (const auto& b : world.bodies) {
            if (!b.hasRings) continue;
            Vec3d rel = b.pos - camWorld;
            if (rel.length() > 280000.0) continue;
            Vec3 rTint = (b.bodyType == 3) ? Vec3{0.82f, 0.72f, 0.56f} : Vec3{0.78f, 0.80f, 0.84f};
            drawPlanetRing(rel.toFloat(), b.radius, b.ringTilt, b.ringInner, b.ringOuter, rTint, viewProj, sunDir, sunColor);
        }

        // PBR Opaque Space Geometry
        bindPbrGlobalUniforms(viewProj, lightSpace, sunDir, sunColor, planetDir, planetCol, lights, {0, 0, 0}, 0.0f);

        for (const auto& st : world.stations) {
            Vec3d rel = st.pos - camWorld;
            if (rel.length() > 14000.0) continue;
            drawPbrBundle(pickStationMesh(st.stationKind), Mat4::trs(rel.toFloat(), st.rot, {1, 1, 1}), mfds, 0.35f, st.centrifugeAngle, 0.2f);
        }
        // Physicalized Comms Relay Buoy (can be hacked or destroyed!)
        if (world.commsRelay.active) {
            Vec3d rel = world.commsRelay.pos - camWorld;
            if (rel.length() < 12000.0) {
                float pulse = 0.4f + 0.6f * std::max(0.0f, std::sin(timeSec * 3.8f));
                Vec3 beaconCol = world.galaxy.systems[world.galaxy.activeSystemId - 1].commsRelayIntact ? Vec3{0.25f, 0.88f, 1.0f} * pulse : Vec3{1.0f, 0.22f, 0.08f} * pulse;
                drawPbrBundle(meshes.commsRelayBuoy, Mat4::trs(rel.toFloat(), Quat::fromEuler(0, timeSec * 0.14f, 0.12f), {1, 1, 1}),
                              mfds, 0.4f, 0.0f, 0.3f, beaconCol);
            }
        }
        for (const auto& ast : world.asteroids) {
            Vec3d rel = ast.pos - camWorld;
            if (rel.length() > 4800.0) continue;
            Mat4 mAst = Mat4::trs(rel.toFloat(), ast.rot, {ast.radius, ast.radius, ast.radius});
            drawPbrBundle(meshes.asteroids[ast.meshVariant % 4], mAst, mfds, ast.fissureGlow, 0.0f, 0.6f,
                          ast.fissureGlow > 0.05f ? Vec3{1.0f, 0.35f, 0.06f} * (ast.fissureGlow * 4.5f) : Vec3{0, 0, 0});
        }
        for (const auto& der : world.derelicts) {
            Vec3d rel = der.pos - camWorld;
            if (rel.length() > 4500.0) continue;
            float pulse = 0.35f + 0.65f * std::max(0.0f, std::sin(der.beaconPhase));
            drawPbrBundle(meshes.derelictIndomitable, Mat4::trs(rel.toFloat(), der.rot, {1, 1, 1}), mfds, pulse, 0.0f, 0.9f, {0, 0, 0}, 0.78f, 0.25f);
        }
        for (const auto& eh : world.evaHostiles) {
            if (eh.destroyed) continue;
            Vec3d rel = eh.pos - camWorld;
            if (rel.length() > 800.0) continue;
            if (eh.isKestrelTick) {
                drawPbrBundle(meshes.shipMantis, Mat4::trs(rel.toFloat(), Quat::fromEuler(0, timeSec * 1.1f, 0), {0.16f, 0.16f, 0.16f}),
                              mfds, 0.8f, 0.0f, 0.4f, {1.0f, 0.25f, 0.08f});
            } else if (const NpcAsset* raider = npcCreator.getNpc("raider_0")) {
                std::array<Mat4, static_cast<size_t>(NpcBone::COUNT)> bones;
                NpcRendererCreator::evaluateSkeleton(raider->recipe, timeSec, 0.0f, 0.0f, bones);
                Quat faceCam = Quat::lookRotation((-rel.toFloat()).normalized(), {0, 1, 0});
                NpcRendererCreator::drawNpc(*raider, Mat4::trs(rel.toFloat(), faceCam, {1, 1, 1}), bones, progPbr, materials, false);
            }
        }
        for (const auto& sh : world.ships) {
            Vec3d rel = sh.pos - camWorld;
            if (rel.length() > 11000.0) continue;
            float sc = meshes.getShipVisualScale(sh.archetype);
            float dmgVis = clamp(1.0f - sh.hull / std::max(1.0f, sh.maxHull), 0.0f, 1.0f);
            Vec3 stunGlow = (sh.ewStunTimer > 0.0f) ? Vec3{0.25f, 0.82f, 1.0f} : Vec3{0, 0, 0};
            drawPbrBundle(meshes.getShipMesh(sh.archetype), Mat4::trs(rel.toFloat(), sh.rot, {sc, sc, sc}),
                          mfds, sh.radiatorGlow, 0.0f, sh.softDead ? 1.0f : 0.35f, stunGlow, dmgVis, 0.15f);
        }
        if (player.mode == PlayerMode::ExternalOrbit || player.mode == PlayerMode::ZeroGEVA) {
            drawPbrBundle(meshes.getShipMesh(player.shipType), Mat4::trs(shipRel, player.shipRot, {pScale, pScale, pScale}),
                          mfds, player.pgrid.radiatorGlow, 0.0f, 0.35f, {0, 0, 0}, player.hullDamageVisual, player.hullWeldVisual);
        }

        renderVolumetricFx(world, player, camWorld, viewProj, timeSec);

        // Walkable 1:1 Cockpit & P-Grid Corridor (cleared depth so cockpit never clips space)
        if (player.mode == PlayerMode::CockpitFlight || player.mode == PlayerMode::WalkInterior) {
            glClear(GL_DEPTH_BUFFER_BIT);
            bindPbrGlobalUniforms(viewProj, lightSpace, sunDir, sunColor, planetDir, planetCol, lights, {0, 0, 0}, 0.0f);
            drawPbrBundle(meshes.walkableCockpitAndInterior, Mat4::trs(shipRel, player.shipRot, {1, 1, 1}),
                          mfds, player.pgrid.radiatorGlow, 0.0f, 0.25f);
        }

        // Camera-attached 3D EVA Helmet Frame (gasket, brow lamps/LEDs, boom mic — depth-cleared near pass!)
        if (player.mode == PlayerMode::ZeroGEVA && !meshes.evaHelmetFrame.parts.empty()) {
            glClear(GL_DEPTH_BUFFER_BIT);
            Mat4 helmetProj = Mat4::perspective(68.0f * DEG2RADf, aspect, 0.04f, 4.0f);
            std::vector<PointLightData> helmetLights = {
                {camRot.rotate({ 0.18f,  0.22f, -0.35f}), {1.4f, 1.3f, 1.2f}, 2.4f},
                {camRot.rotate({-0.25f, -0.10f, -0.25f}), {0.9f, 0.72f, 0.45f}, 1.8f}
            };
            bindPbrGlobalUniforms(helmetProj * view, lightSpace, sunDir, sunColor * 0.5f, planetDir, planetCol, helmetLights, {0, 0, 0}, 0.0f);
            drawPbrBundle(meshes.evaHelmetFrame, Mat4::trs({0, 0, 0}, camRot, {1, 1, 1}), mfds, 0.0f, 0.0f, 0.15f);
        }

        resolveSceneMsaa();

        Vec2 sunUV{0.5f, 0.5f};
        float sunVis = projectSunToUV(sunDir, viewProj, sunUV);
        float godRayStr = (player.mode == PlayerMode::WalkInterior) ? 0.0f : (0.14f * sunVis);

        float exposure = (player.mode == PlayerMode::WalkInterior) ? 1.46f : 1.18f;
        float ssaoStr = (player.mode == PlayerMode::WalkInterior || player.mode == PlayerMode::CockpitFlight) ? 0.65f : 0.42f;
        int visorMode = (player.mode == PlayerMode::ZeroGEVA) ? 2 : ((player.mode == PlayerMode::CockpitFlight) ? 1 : 0);
        float dmgFlash = std::max(player.damageFlash, player.pgrid.emergencyRedAlert ? (0.28f + 0.18f * std::sin(timeSec * 5.0f)) : 0.0f);
        float warpFx = player.slipActive ? std::sin(player.slipProgress * PIf) : 0.0f;
        finishPostProcess(invProj, zNear, zFar, exposure, 0.30f, ssaoStr, visorMode, dmgFlash, warpFx, sunUV, godRayStr, timeSec);
    }

    // ==================== DEDICATED MULTI-BIOME SURFACE + ARV-6 ROVER RENDERER ====================
    void renderSurfaceScene(const World& world, const PlayerState& player, const CockpitMfdRenderer& mfds, float timeSec) {
        Vec3d camWorld;
        Quat camRot;
        player.getCameraPose(camWorld, camRot);
        Vec3 camF = camWorld.toFloat();

        Mat4 view = Mat4::lookAt({0, 0, 0}, camRot.forward(), camRot.up());
        float aspect = static_cast<float>(width) / std::max(1, height);
        float zNear = 0.15f, zFar = 180000.0f;
        float fovRad = 56.0f * DEG2RADf;
        Mat4 proj = Mat4::perspective(fovRad, aspect, zNear, zFar);
        Mat4 invProj = invertPerspective(fovRad, aspect, zNear, zFar);
        Mat4 viewProj = proj * view;
        Mat4 invViewProj = invertViewProjNoTranslation(camRot, fovRad, aspect);

        const BiomeEnv bEnv = getBiomeEnv(player.surface.activeBiome);
        Vec3 sunDir = Vec3{0.62f, 0.34f, -0.70f}.normalized();
        Vec3 sunColor = world.activeStarColor * 4.45f;
        if (player.surface.activeBiome == PlanetaryBiome::VolcanicSulfur) sunColor = {4.8f, 3.1f, 1.8f};
        else if (player.surface.activeBiome == PlanetaryBiome::CryoIceGeyser) sunColor = {3.6f, 4.3f, 4.9f};
        else if (player.surface.activeBiome == PlanetaryBiome::HighlandBio) sunColor = {4.5f, 4.4f, 4.1f};
        else if (player.surface.activeBiome == PlanetaryBiome::IrradiatedHulk) sunColor = {4.2f, 2.8f, 2.2f};
        Vec3 planetDir = Vec3{-0.35f, 0.45f, -0.82f}.normalized();
        Vec3 planetCol = bEnv.hazeColor * 1.45f;

        Vec3 focusRel = player.surface.roverPos - camF;
        Mat4 lightSpace = Mat4::ortho(-125.0f, 125.0f, -125.0f, 125.0f, 1.0f, 540.0f) *
                          Mat4::lookAt(focusRel + sunDir * 225.0f, focusRel, {0, 1, 0});

        Quat rRot = player.surface.getRoverOrientation();
        Vec3 roverRel = player.surface.roverPos - camF;
        Mat4 mRover = Mat4::trs(roverRel, rRot, {1, 1, 1});
        Vec3 wheelLocal[6] = {
            {-1.72f, 0.82f, -2.15f}, { 1.72f, 0.82f, -2.15f},
            {-1.72f, 0.82f,  0.35f}, { 1.72f, 0.82f,  0.35f},
            {-1.72f, 0.82f,  2.35f}, { 1.72f, 0.82f,  2.35f}
        };

        Vec3 eng1{-4.2f, SurfaceState::sampleHeight(-4.2f, 10.5f), 10.5f};
        Vec3 eng2{-0.2f, SurfaceState::sampleHeight(-0.2f, 10.0f), 10.0f};
        std::array<Mat4, static_cast<size_t>(NpcBone::COUNT)> surfBones0, surfBones1;
        const NpcAsset* surfNpc0 = npcCreator.getNpc("surface_0");
        const NpcAsset* surfNpc1 = npcCreator.getNpc("surface_1");
        if (surfNpc0) NpcRendererCreator::evaluateSkeleton(surfNpc0->recipe, timeSec, 0.0f, 0.0f, surfBones0);
        if (surfNpc1) NpcRendererCreator::evaluateSkeleton(surfNpc1->recipe, timeSec, 0.0f, 0.0f, surfBones1);

        // PASS 1: 3072x3072 SOLAR SHADOW MAP
        beginShadowPass(lightSpace);
        Mat4 mSurfOrigin = Mat4::translate(-camF);
        drawBundleShadow(meshes.vesperaTerrain, mSurfOrigin);
        drawBundleShadow(meshes.shackleton4Outpost, mSurfOrigin);
        drawBundleShadow(meshes.arv6RoverBody, mRover);
        for (int w = 0; w < 6; ++w) {
            Quat qSteer = (w < 2) ? Quat::fromAxisAngle({0, 1, 0}, -player.surface.steerAngle) : Quat::identity();
            Quat qSpin = Quat::fromAxisAngle({1, 0, 0}, -player.surface.wheelSpin);
            Mat4 mW = Mat4::trs(roverRel + rRot.rotate(wheelLocal[w]), (rRot * qSteer * qSpin).normalized(), {1, 1, 1});
            drawBundleShadow(meshes.arv6RoverWheel, mW);
        }
        if (surfNpc0) NpcRendererCreator::drawNpcShadow(*surfNpc0, Mat4::trs(eng1 - camF, Quat::fromEuler(0, 2.8f, 0), {1, 1, 1}), surfBones0, progShadow);
        if (surfNpc1) NpcRendererCreator::drawNpcShadow(*surfNpc1, Mat4::trs(eng2 - camF, Quat::fromEuler(0, -2.5f, 0), {1, 1, 1}), surfBones1, progShadow);
        glCullFace(GL_BACK);

        // PASS 2: MAIN MSAA HDR PBR SCENE
        beginScenePass(bEnv.skyZenithColor.x, bEnv.skyZenithColor.y, bEnv.skyZenithColor.z);

        if (player.surface.activeBiome == PlanetaryBiome::AirlessRegolith ||
            player.surface.activeBiome == PlanetaryBiome::IrradiatedHulk) {
            drawSkybox(invViewProj, sunDir, sunColor, timeSec);
        }

        // Colossal Banded Ringed Gas Giant with DEDICATED SUNLIT PHASE ANGLE so it gleams over Shackleton Rim!
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_CULL_FACE);
        Vec3 giantCenter = Vec3{4200.0f, 16800.0f, -44000.0f};
        Vec3 giantTilt = Vec3{-0.22f, 0.94f, 0.25f}.normalized();
        Vec3 planetSunDir = Vec3{0.75f, 0.35f, 0.55f}.normalized();
        int skyBodyType = (player.surface.activeBiome == PlanetaryBiome::CryoIceGeyser) ? 4 : 3;
        drawPlanetBody(skyBodyType, giantCenter, 12800.0f, 0.65f + timeSec * 0.002f, true, giantTilt, 1.32f, 2.22f, viewProj, planetSunDir, sunColor * 1.1f, timeSec);
        drawPlanetRing(giantCenter, 12800.0f, giantTilt, 1.32f, 2.22f, {0.88f, 0.78f, 0.60f}, viewProj, planetSunDir, sunColor * 1.1f);

        std::vector<PointLightData> lights;
        if (player.surface.headlightsOn) {
            lights.push_back({roverRel + rRot.rotate({0, 1.6f, -4.6f}), {9.5f, 8.6f, 6.8f}, 44.0f});
        }
        lights.push_back({Vec3{46.0f, SurfaceState::sampleHeight(46.0f, -32.0f) + 15.0f, -32.0f} - camF, {18.0f, 15.0f, 11.0f}, 95.0f});
        if (player.surface.podLaunching) {
            lights.push_back({player.surface.podPos - camF, {12.0f, 26.0f, 42.0f}, 140.0f});
        }

        float hazeAmount = (player.surface.activeBiome == PlanetaryBiome::VolcanicSulfur) ? 0.85f
                         : ((player.surface.activeBiome == PlanetaryBiome::CryoIceGeyser) ? 0.65f
                         : ((player.surface.activeBiome == PlanetaryBiome::HighlandBio) ? 0.55f : 0.42f));
        bindPbrGlobalUniforms(viewProj, lightSpace, sunDir, sunColor, planetDir, planetCol, lights, bEnv.hazeColor, hazeAmount);

        drawPbrBundle(meshes.vesperaTerrain, mSurfOrigin, mfds, 0.0f, 0.0f, 0.3f, {0, 0, 0}, 0.0f, 0.0f, &bEnv.terrainTint);
        drawPbrBundle(meshes.shackleton4Outpost, mSurfOrigin, mfds, 0.0f, 0.0f, 0.25f);

        Vec3 padPos{18.0f, SurfaceState::sampleHeight(18.0f, -12.0f) + 3.2f, -12.0f};
        float pSc = std::min(1.0f, meshes.getShipVisualScale(player.shipType) * 0.72f);
        drawPbrBundle(meshes.getShipMesh(player.shipType), Mat4::trs(padPos - camF, Quat::fromEuler(0, 0.9f, 0), {pSc, pSc, pSc}),
                      mfds, 0.18f, 0.0f, 0.35f, {0, 0, 0}, player.hullDamageVisual, player.hullWeldVisual);

        if (surfNpc0) NpcRendererCreator::drawNpc(*surfNpc0, Mat4::trs(eng1 - camF, Quat::fromEuler(0, 2.8f, 0), {1, 1, 1}), surfBones0, progPbr, materials, false);
        if (surfNpc1) NpcRendererCreator::drawNpc(*surfNpc1, Mat4::trs(eng2 - camF, Quat::fromEuler(0, -2.5f, 0), {1, 1, 1}), surfBones1, progPbr, materials, false);

        if (!player.surface.droneRecovered) {
            drawPbrBundle(meshes.shipMantis, Mat4::trs(player.surface.dronePos - camF, Quat::fromEuler(0.35f, 0.7f, 0.5f), {0.28f, 0.28f, 0.28f}), mfds, 0.5f, 0, 0.8f);
        }

        drawPbrBundle(meshes.arv6RoverBody, mRover, mfds, 0.0f, 0.0f, 0.3f);
        for (int w = 0; w < 6; ++w) {
            Quat qSteer = (w < 2) ? Quat::fromAxisAngle({0, 1, 0}, -player.surface.steerAngle) : Quat::identity();
            Quat qSpin = Quat::fromAxisAngle({1, 0, 0}, -player.surface.wheelSpin);
            Mat4 mW = Mat4::trs(roverRel + rRot.rotate(wheelLocal[w]), (rRot * qSteer * qSpin).normalized(), {1, 1, 1});
            drawPbrBundle(meshes.arv6RoverWheel, mW, mfds, 0.0f, 0.0f, 0.35f);
        }

        Vec3 railDir = (SurfaceState::massDriverEnd() - SurfaceState::massDriverStart()).normalized();
        Quat podRot = Quat::lookRotation(railDir, {0, 1, 0});
        drawPbrBundle(meshes.massDriverPod, Mat4::trs(player.surface.podPos - camF, podRot, {1, 1, 1}), mfds, 1.0f, 0.0f, 0.1f);

        // Additive FX: Mass-Driver Plume + Rover Wheel Regolith Dust Puffs
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glDepthMask(GL_FALSE);
        glDisable(GL_CULL_FACE);
        gl::fn.UseProgram(progFx);
        gl::fn.UniformMatrix4fv(gl::fn.GetUniformLocation(progFx, "uViewProj"), 1, GL_FALSE, viewProj.data());
        gl::fn.Uniform3f(gl::fn.GetUniformLocation(progFx, "uCamPos"), 0, 0, 0);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progFx, "uTime"), timeSec);

        if (player.surface.podLaunching) {
            Mat4 mPlume = Mat4::trs((player.surface.podPos - railDir * 4.5f) - camF, podRot, {3.8f, 3.8f, 44.0f});
            gl::fn.UniformMatrix4fv(gl::fn.GetUniformLocation(progFx, "uModel"), 1, GL_FALSE, mPlume.data());
            gl::fn.Uniform3f(gl::fn.GetUniformLocation(progFx, "uColor"), 0.55f, 0.84f, 1.0f);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progFx, "uIntensity"), 4.2f);
            gl::fn.Uniform1i(gl::fn.GetUniformLocation(progFx, "uMode"), 0);
            gl::fn.BindVertexArray(meshes.plumeCone.vao);
            glDrawElements(GL_TRIANGLES, meshes.plumeCone.indexCount, GL_UNSIGNED_INT, nullptr);
        }

        // Subtle sunlit rooster-tail dust behind moving rover wheels
        float speedAbs = std::fabs(player.surface.roverSpeed);
        if (speedAbs > 1.2f) {
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            float dustScale = clamp(speedAbs / 14.0f, 0.25f, 1.0f);
            for (int w = 2; w < 6; ++w) {
                for (int p = 0; p < 3; ++p) {
                    float t = std::fmod(timeSec * 2.2f + p * 0.33f + w * 0.17f, 1.0f);
                    Vec3 wp = roverRel + rRot.rotate(wheelLocal[w] + Vec3{0, -0.35f + t * 1.15f, 0.6f + t * 3.8f});
                    float sz = (0.55f + t * 1.45f) * dustScale;
                    Mat4 mD = Mat4::trs(wp, Quat::identity(), {sz, sz, sz});
                    gl::fn.UniformMatrix4fv(gl::fn.GetUniformLocation(progFx, "uModel"), 1, GL_FALSE, mD.data());
                    gl::fn.Uniform3f(gl::fn.GetUniformLocation(progFx, "uColor"), bEnv.terrainTint.x * 0.72f, bEnv.terrainTint.y * 0.68f, bEnv.terrainTint.z * 0.64f);
                    gl::fn.Uniform1f(gl::fn.GetUniformLocation(progFx, "uIntensity"), (1.0f - t) * 0.45f * dustScale);
                    gl::fn.Uniform1i(gl::fn.GetUniformLocation(progFx, "uMode"), 3);
                    gl::fn.BindVertexArray(meshes.planetSphere.vao);
                    glDrawElements(GL_TRIANGLES, meshes.planetSphere.indexCount, GL_UNSIGNED_INT, nullptr);
                }
            }
        }
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        glEnable(GL_CULL_FACE);

        resolveSceneMsaa();

        Vec2 sunUV{0.5f, 0.5f};
        float sunVis = projectSunToUV(sunDir, viewProj, sunUV);
        finishPostProcess(invProj, zNear, zFar, 1.16f, 0.32f, 0.56f, 0, 0.0f, 0.0f, sunUV, 0.22f * sunVis, timeSec);
    }

    // ==================== WALKABLE PORT VESPER CONCOURSE, DRYDOCK & THE BURNOUT ====================
    void renderConcourseScene(const World& world, const PlayerState& player, const CockpitMfdRenderer& mfds, float timeSec) {
        (void)world;
        Vec3d camWorld;
        Quat camRot;
        player.getCameraPose(camWorld, camRot);
        Vec3 camF = camWorld.toFloat();

        Mat4 view = Mat4::lookAt({0, 0, 0}, camRot.forward(), camRot.up());
        float aspect = static_cast<float>(width) / std::max(1, height);
        float zNear = 0.08f, zFar = 160000.0f;
        float fovRad = 68.0f * DEG2RADf;
        Mat4 proj = Mat4::perspective(fovRad, aspect, zNear, zFar);
        Mat4 invProj = invertPerspective(fovRad, aspect, zNear, zFar);
        Mat4 viewProj = proj * view;
        Mat4 invViewProj = invertViewProjNoTranslation(camRot, fovRad, aspect);

        // Warm Sunlight streaming through the open left Drydock window ribs onto the floor & tram!
        Vec3 sunDir = Vec3{-0.78f, 0.42f, -0.46f}.normalized();
        Vec3 sunColor = {4.6f, 4.05f, 3.25f};
        Vec3 planetDir = Vec3{-0.65f, -0.72f, -0.22f}.normalized();
        Vec3 planetCol = {0.42f, 0.46f, 0.54f};

        Mat4 lightSpace = Mat4::ortho(-48.0f, 48.0f, -48.0f, 48.0f, 1.0f, 200.0f) *
                          Mat4::lookAt(sunDir * 85.0f - camF, Vec3{0, 2.0f, -2.0f} - camF, {0, 1, 0});

        Mat4 mOrigin = Mat4::translate(-camF);
        Vec3 berthPos{-34.0f, 4.5f, -4.0f};
        Mat4 mTram = Mat4::trs(Vec3{0.0f, -1.15f, player.concourse.tramZ} - camF, Quat::identity(), {1, 1, 1});

        // Pre-evaluate hierarchical skeletons & eye-line head tracking for all Concourse NPCs!
        struct ConcourseNpcInst {
            const NpcAsset* asset = nullptr;
            Mat4 worldModel;
            std::array<Mat4, static_cast<size_t>(NpcBone::COUNT)> bones;
        };
        std::vector<ConcourseNpcInst> concNpcs;
        auto pushConcourseNpc = [&](const std::string& key, const Vec3& pos, float yaw) {
            const NpcAsset* a = npcCreator.getNpc(key);
            if (!a) return;
            Vec3 toCamW = camF - (pos + Vec3{0.0f, 1.62f, 0.0f});
            float dist = toCamW.length();
            float trackYaw = 0.0f, trackPitch = 0.0f;
            if (dist < 10.0f && dist > 0.25f) {
                Vec3 localToCam = Quat::fromEuler(0.0f, -yaw, 0.0f).rotate(toCamW);
                float relY = std::atan2(-localToCam.x, -localToCam.z);
                if (std::fabs(relY) < 1.25f) {
                    float w = smoothstep(10.0f, 3.0f, dist);
                    trackYaw = clamp(relY, -0.58f, 0.58f) * w;
                    trackPitch = clamp(std::atan2(localToCam.y, std::hypot(localToCam.x, localToCam.z)), -0.28f, 0.24f) * w;
                }
            }
            ConcourseNpcInst inst;
            inst.asset = a;
            inst.worldModel = Mat4::trs(pos - camF, Quat::fromEuler(0, yaw, 0), {1, 1, 1});
            NpcRendererCreator::evaluateSkeleton(a->recipe, timeSec, trackYaw, trackPitch, inst.bones);
            concNpcs.push_back(inst);
        };
        for (const auto& c : player.concourse.crew) {
            pushConcourseNpc("crew_" + std::to_string(c.id), c.stationPos, c.facingYaw);
        }
        const Vec3 dockers[3] = {{-7.8f, 0.0f, 8.0f}, {-8.0f, 0.0f, -2.5f}, {-7.6f, 0.0f, -11.0f}};
        const float dockYaw[3] = {1.38f, 1.65f, 1.48f};
        for (int i = 0; i < 3; ++i) {
            pushConcourseNpc("docker_" + std::to_string(i), dockers[i], dockYaw[i]);
        }

        // Shadow pass: exterior drydock ship + concourse window ribs + tram + all NPCs!
        beginShadowPass(lightSpace);
        drawBundleShadow(meshes.portVesperConcourse, mOrigin, 0.0f, true);
        drawBundleShadow(meshes.magLevTram, mTram, 0.0f, true);
        drawBundleShadow(meshes.getShipMesh(player.shipType), Mat4::trs(berthPos - camF, Quat::fromEuler(0.05f, 1.55f, 0.0f), {1.15f, 1.15f, 1.15f}));
        for (const auto& ni : concNpcs) {
            NpcRendererCreator::drawNpcShadow(*ni.asset, ni.worldModel, ni.bones, progShadow);
        }
        glCullFace(GL_BACK);

        // MAIN MSAA HDR PASS
        beginScenePass(0, 0, 0);

        drawSkybox(invViewProj, sunDir, sunColor, timeSec);

        // Vespera-II's Cratered Lunar Horizon visible outside the panoramic Drydock window
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_CULL_FACE);
        drawPlanetBody(2, Vec3{-2400.0f, -19800.0f, -8000.0f}, 18200.0f, 0.4f, false, {0, 1, 0}, 1.3f, 1.8f, viewProj, sunDir, sunColor, timeSec);

        std::vector<PointLightData> lights = {
            {Vec3{-0.5f, 8.2f, 12.0f} - camF, {9.8f, 8.6f, 6.4f}, 28.0f},
            {Vec3{-0.5f, 8.2f, -4.0f} - camF, {9.8f, 8.6f, 6.4f}, 28.0f},
            {Vec3{-0.5f, 8.2f, -18.0f} - camF, {8.8f, 7.8f, 5.8f}, 28.0f},
            {Vec3{ 7.2f, 5.0f, -6.0f} - camF, {4.8f, 8.2f, 4.4f}, 22.0f},  // Hydroponic grow-light bounce
            {Vec3{ 3.8f, 2.7f, 11.8f} - camF, {3.4f, 2.5f, 1.7f}, 15.0f},  // The Burnout warm bar key light on crew
            {Vec3{ 3.8f, 2.6f,  7.5f} - camF, {2.8f, 2.4f, 2.1f}, 14.0f},  // Burnout mid-bar crew face fill
            {Vec3{-28.0f, 6.0f, -4.0f} - camF, {8.0f, 12.5f, 18.0f}, 48.0f} // Berth 01 blue-white welding arc
        };

        bindPbrGlobalUniforms(viewProj, lightSpace, sunDir, sunColor, planetDir, planetCol, lights, {0, 0, 0}, 0.0f);

        drawPbrBundle(meshes.drydockGantry, Mat4::trs(berthPos - camF, Quat::identity(), {1, 1, 1}), mfds, 0.0f, 0.0f, 0.35f);
        drawPbrBundle(meshes.getShipMesh(player.shipType),
                      Mat4::trs(berthPos - camF, Quat::fromEuler(0.06f, 1.52f, 0.04f), {1.15f, 1.15f, 1.15f}),
                      mfds, 0.25f, 0.0f, 0.35f, {0, 0, 0}, player.hullDamageVisual, player.hullWeldVisual);

        drawPbrBundle(meshes.portVesperConcourse, mOrigin, mfds, 0.0f, 0.0f, 0.25f);
        drawPbrBundle(meshes.magLevTram, mTram, mfds, 0.0f, 0.0f, 0.2f);

        for (const auto& ni : concNpcs) {
            NpcRendererCreator::drawNpc(*ni.asset, ni.worldModel, ni.bones, progPbr, materials, true);
        }

        // Berth 01 animated blue-white arc-welding sparks outside left Drydock window
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glDepthMask(GL_FALSE);
        glDisable(GL_CULL_FACE);
        gl::fn.UseProgram(progFx);
        gl::fn.UniformMatrix4fv(gl::fn.GetUniformLocation(progFx, "uViewProj"), 1, GL_FALSE, viewProj.data());
        gl::fn.Uniform3f(gl::fn.GetUniformLocation(progFx, "uCamPos"), 0, 0, 0);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progFx, "uTime"), timeSec);
        gl::fn.Uniform1i(gl::fn.GetUniformLocation(progFx, "uMode"), 1);
        float arcPulse = 0.5f + 0.5f * std::sin(timeSec * 31.0f);
        Vec3 weldOrig = Vec3{-28.0f, 6.2f, -4.0f} - camF;
        for (int i = 0; i < 14; ++i) {
            float t = std::fmod(timeSec * 1.9f + i * 0.13f, 1.0f);
            float ang = i * 2.3999f;
            Vec3 sp = weldOrig + Vec3{std::cos(ang) * t * 3.8f, (0.4f - t * 1.2f) * 3.2f, std::sin(ang) * t * 3.8f};
            float sz = (0.09f + 0.14f * (1.0f - t)) * (0.6f + 0.8f * arcPulse);
            Mat4 mSp = Mat4::trs(sp, Quat::identity(), {sz, sz * 2.4f, sz});
            gl::fn.UniformMatrix4fv(gl::fn.GetUniformLocation(progFx, "uModel"), 1, GL_FALSE, mSp.data());
            gl::fn.Uniform3f(gl::fn.GetUniformLocation(progFx, "uColor"), 0.55f, 0.86f, 1.0f);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progFx, "uIntensity"), 6.5f * (1.0f - t));
            gl::fn.BindVertexArray(meshes.unitCube.vao);
            glDrawElements(GL_TRIANGLES, meshes.unitCube.indexCount, GL_UNSIGNED_INT, nullptr);
        }
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        glEnable(GL_CULL_FACE);

        resolveSceneMsaa();

        // Diagonal volumetric sun shafts from left panoramic Drydock window
        Vec2 winSunUV{0.10f, 0.72f};
        float sunVis = projectSunToUV(sunDir, viewProj, winSunUV);
        if (sunVis < 0.2f) {
            winSunUV = {0.06f, 0.74f};
            sunVis = 0.85f;
        }
        finishPostProcess(invProj, zNear, zFar, 1.32f, 0.32f, 0.64f, 0, 0.0f, 0.0f, winSunUV, 0.32f * sunVis, timeSec);
    }

    // ==================== 3-POINT PHOTOGRAPHIC NPC RENDERER CREATOR STUDIO ====================
    void buildStudioStage() {
        studioStage.parts.clear();
        RawMeshBuilder deck, pedestal, rimGlow, ribs;
        // Clean studio floor & architectural dark ribbed inspection bay backdrop
        deck.addBox({0.0f, -0.14f, 0.0f}, {9.0f, 0.08f, 9.0f}, Quat::identity(), {1, 1, 1, 0}, 0.45f);
        // Machined circular turntable pedestal beneath character's boots (top sits cleanly at y = 0.0!)
        pedestal.addCylinder({0.0f, -0.06f, 0.0f}, {0.0f, 0.00f, 0.0f}, 0.92f, 0.86f, 48);
        pedestal.addCylinder({0.0f, -0.10f, 0.0f}, {0.0f, -0.06f, 0.0f}, 1.08f, 0.96f, 48);
        rimGlow.addTorus({0.0f, -0.055f, 0.0f}, {0, 1, 0}, 0.93f, 0.012f, 48, 8, {0.32f, 0.82f, 1.0f, 1.0f});

        // Curved NASA-punk drydock studio cove wall behind the subject (+Z)
        for (int i = -4; i <= 4; ++i) {
            float ang = i * 0.26f;
            float rx = std::sin(ang) * 4.6f;
            float rz = std::cos(ang) * 4.6f;
            ribs.addChamferedBox({rx, 2.2f, rz}, {0.16f, 2.6f, 0.22f}, 0.04f, Quat::fromEuler(0, ang, 0));
        }
        ribs.addBox({0.0f, 2.2f, 5.1f}, {6.8f, 2.8f, 0.15f}, Quat::identity(), {1, 1, 1, 0}, 0.22f);
        ribs.addBox({0.0f, 4.4f, 0.0f}, {6.5f, 0.15f, 6.5f}, Quat::identity(), {1, 1, 1, 0}, 0.22f);
        // Overhead softbox light strip bar
        rimGlow.addBox({0.0f, 3.65f, -0.8f}, {1.6f, 0.05f, 0.22f}, Quat::identity(), {1.0f, 0.94f, 0.86f, 1.0f});
        rimGlow.addBox({-2.2f, 2.1f, 2.6f}, {0.06f, 1.35f, 0.12f}, Quat::identity(), {0.35f, 0.80f, 1.0f, 1.0f});

        studioStage.parts.push_back(deck.upload(MaterialId::DeckGrating, {0.38f, 0.40f, 0.44f}, 0.78f, 0.72f, 0.75f, {0, 0, 0}, 1.0f, 1.0f, true));
        studioStage.parts.push_back(pedestal.upload(MaterialId::PaintedAlloy, {0.34f, 0.36f, 0.40f}, 0.48f, 0.78f, 0.65f, {0, 0, 0}, 1.0f, 1.0f, true));
        studioStage.parts.push_back(ribs.upload(MaterialId::DarkComposite, {0.22f, 0.24f, 0.28f}, 0.76f, 0.55f, 0.80f, {0, 0, 0}, 1.0f, 1.0f, true));
        studioStage.parts.push_back(rimGlow.upload(MaterialId::DarkComposite, {0.1f, 0.1f, 0.1f}, 0.1f, 0.1f, 0.1f, {1, 1, 1}, 3.2f, 1.0f, true));
    }

    void renderNpcStudioScene(const PlayerState& player, const CockpitMfdRenderer& mfds, float timeSec) {
        npcCreator.ensureStudioBuilt();

        Vec3d camWorld;
        Quat camRot;
        player.getCameraPose(camWorld, camRot);
        Vec3 camF = camWorld.toFloat();

        Mat4 view = Mat4::lookAt({0, 0, 0}, camRot.forward(), camRot.up());
        float aspect = static_cast<float>(width) / std::max(1, height);
        float zNear = 0.04f, zFar = 60.0f;
        float fovRad = 42.0f * DEG2RADf; // 50mm portrait prime lens FOV — zero perspective distortion on faces!
        Mat4 proj = Mat4::perspective(fovRad, aspect, zNear, zFar);
        Mat4 invProj = invertPerspective(fovRad, aspect, zNear, zFar);
        Mat4 viewProj = proj * view;

        // 3-Point Rembrandt Cinema Key Light (warm 45-deg side-top key casting crisp facial & collar shadows!)
        Vec3 sunDir = Vec3{0.62f, 0.46f, -0.63f}.normalized();
        Vec3 sunColor = {2.55f, 2.24f, 1.92f};
        Vec3 planetDir = Vec3{-0.55f, -0.45f, -0.70f}.normalized();
        Vec3 planetCol = {0.26f, 0.34f, 0.44f};

        Vec3 focusRel = Vec3{0.0f, 1.05f, 0.0f} - camF;
        Mat4 lightSpace = Mat4::ortho(-2.4f, 2.4f, -2.4f, 2.4f, 0.5f, 14.0f) *
                          Mat4::lookAt(focusRel + sunDir * 5.5f, focusRel, {0, 1, 0});

        std::array<Mat4, static_cast<size_t>(NpcBone::COUNT)> bones;
        // Subtle natural eye contact toward the studio portrait camera!
        float headY = clamp(player.studioYaw * 0.45f, -0.35f, 0.35f);
        float headP = clamp(player.studioPitch * 0.35f, -0.18f, 0.18f);
        NpcRendererCreator::evaluateSkeleton(npcCreator.studioAsset.recipe, timeSec, headY, headP, bones);

        Mat4 mNpc = Mat4::translate(-camF);
        Mat4 mStage = Mat4::translate(-camF);

        // PASS 1: ULTRA-CRISP 3072px CLOSE-UP PORTRAIT SHADOW MAP
        beginShadowPass(lightSpace);
        drawBundleShadow(studioStage, mStage, 0.0f, true);
        NpcRendererCreator::drawNpcShadow(npcCreator.studioAsset, mNpc, bones, progShadow);
        glCullFace(GL_BACK);

        // PASS 2: MAIN 4x MSAA HDR STUDIO PASS
        beginScenePass(0.018f, 0.022f, 0.030f);
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_CULL_FACE);

        // Balanced 4:1 Cinema 3-Point Portrait Lighting (Key + Cool Edge Rim + Soft Fill + Subtle Datapad Bounce)
        std::vector<PointLightData> lights = {
            {Vec3{ 1.65f, 2.10f, -1.85f} - camF, {2.35f, 2.08f, 1.80f}, 9.5f},  // Warm Rembrandt key fill + catchlight
            {Vec3{-1.55f, 2.25f,  1.45f} - camF, {3.40f, 5.40f, 7.60f}, 10.5f}, // Crisp cool cyan silhouette rim kicker
            {Vec3{-1.65f, 1.50f, -1.75f} - camF, {0.95f, 1.08f, 1.24f}, 9.5f},  // Subtle cool-neutral shadow fill
            {Vec3{ 0.05f, 1.05f, -0.75f} - camF, {0.85f, 0.56f, 0.28f}, 3.2f}   // Warm M-Slate bounce onto chest/jaw
        };

        bindPbrGlobalUniforms(viewProj, lightSpace, sunDir, sunColor, planetDir, planetCol, lights, {0, 0, 0}, 0.0f);
        drawPbrBundle(studioStage, mStage, mfds, 0.0f, 0.0f, 0.18f);
        NpcRendererCreator::drawNpc(npcCreator.studioAsset, mNpc, bones, progPbr, materials, true);

        resolveSceneMsaa();
        finishPostProcess(invProj, zNear, zFar, 1.06f, 0.22f, 0.45f, 0, 0.0f, 0.0f, {0.5f, 0.5f}, 0.0f, timeSec);
    }

    bool saveScreenshotPNG(const std::string& path) const {
        std::vector<uint8_t> pixels(width * height * 3);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

        FILE* fp = std::fopen(path.c_str(), "wb");
        if (!fp) return false;
        png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
        if (!png) { std::fclose(fp); return false; }
        png_infop info = png_create_info_struct(png);
        if (!info) { png_destroy_write_struct(&png, nullptr); std::fclose(fp); return false; }
        if (setjmp(png_jmpbuf(png))) {
            png_destroy_write_struct(&png, &info);
            std::fclose(fp);
            return false;
        }
        png_init_io(png, fp);
        png_set_IHDR(png, info, width, height, 8, PNG_COLOR_TYPE_RGB,
                     PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
        png_write_info(png, info);

        std::vector<png_bytep> rows(height);
        for (int y = 0; y < height; ++y) rows[y] = pixels.data() + (height - 1 - y) * width * 3;
        png_write_image(png, rows.data());
        png_write_end(png, nullptr);
        png_destroy_write_struct(&png, &info);
        std::fclose(fp);
        return true;
    }

private:
    static Mat4 invertPerspective(float fovY, float aspect, float zNear, float zFar) {
        float f = 1.0f / std::tan(fovY * 0.5f);
        Mat4 inv;
        for (int i = 0; i < 16; ++i) inv.m[i] = 0.0f;
        inv.m[0] = aspect / f;
        inv.m[5] = 1.0f / f;
        inv.m[11] = (zNear - zFar) / (2.0f * zFar * zNear);
        inv.m[14] = -1.0f;
        inv.m[15] = (zNear + zFar) / (2.0f * zFar * zNear);
        return inv;
    }

    static float projectSunToUV(const Vec3& sunDir, const Mat4& viewProj, Vec2& outUV) {
        Vec3 p = sunDir * 1000.0f;
        float cx = viewProj.m[0] * p.x + viewProj.m[4] * p.y + viewProj.m[8]  * p.z + viewProj.m[12];
        float cy = viewProj.m[1] * p.x + viewProj.m[5] * p.y + viewProj.m[9]  * p.z + viewProj.m[13];
        float cw = viewProj.m[3] * p.x + viewProj.m[7] * p.y + viewProj.m[11] * p.z + viewProj.m[15];
        if (cw <= 0.05f) return 0.0f;
        outUV = {(cx / cw) * 0.5f + 0.5f, (cy / cw) * 0.5f + 0.5f};
        float dx = std::max(0.0f, std::fabs(outUV.x - 0.5f) - 0.5f);
        float dy = std::max(0.0f, std::fabs(outUV.y - 0.5f) - 0.5f);
        float distOff = std::sqrt(dx * dx + dy * dy);
        return clamp(1.0f - distOff * 1.4f, 0.0f, 1.0f);
    }

    void beginScenePass(float r, float g, float b) const {
        gl::fn.BindFramebuffer(GL_FRAMEBUFFER, msaaEnabled ? hdrMsaaFbo : hdrFbo);
        glViewport(0, 0, width, height);
        glClearColor(r, g, b, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }

    void resolveSceneMsaa() const {
        if (!msaaEnabled || !gl::fn.BlitFramebuffer) return;
        gl::fn.BindFramebuffer(GL_READ_FRAMEBUFFER, hdrMsaaFbo);
        gl::fn.BindFramebuffer(GL_DRAW_FRAMEBUFFER, hdrFbo);
        gl::fn.BlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        gl::fn.BlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_DEPTH_BUFFER_BIT, GL_NEAREST);
        gl::fn.BindFramebuffer(GL_FRAMEBUFFER, hdrFbo);
    }

    void initShadowFbo() {
        gl::fn.GenFramebuffers(1, &shadowFbo);
        glGenTextures(1, &shadowTex);
        glBindTexture(GL_TEXTURE_2D, shadowTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, SHADOW_RES, SHADOW_RES, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
        float border[4] = {1, 1, 1, 1};
        glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, border);

        gl::fn.BindFramebuffer(GL_FRAMEBUFFER, shadowFbo);
        gl::fn.FramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowTex, 0);
        glDrawBuffer(GL_NONE);
        glReadBuffer(GL_NONE);
        gl::fn.BindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void initHdrAndBloomFbos(int w, int h) {
        if (hdrMsaaFbo) gl::fn.DeleteFramebuffers(1, &hdrMsaaFbo);
        if (hdrMsaaColorRbo) gl::fn.DeleteRenderbuffers(1, &hdrMsaaColorRbo);
        if (hdrMsaaDepthRbo) gl::fn.DeleteRenderbuffers(1, &hdrMsaaDepthRbo);
        hdrMsaaFbo = hdrMsaaColorRbo = hdrMsaaDepthRbo = 0;
        msaaEnabled = false;

        // 4x MSAA HDR Renderbuffer FBO (falls back automatically if unsupported)
        if (gl::fn.RenderbufferStorageMultisample && gl::fn.BlitFramebuffer) {
            gl::fn.GenFramebuffers(1, &hdrMsaaFbo);
            gl::fn.BindFramebuffer(GL_FRAMEBUFFER, hdrMsaaFbo);
            gl::fn.GenRenderbuffers(1, &hdrMsaaColorRbo);
            gl::fn.BindRenderbuffer(GL_RENDERBUFFER, hdrMsaaColorRbo);
            gl::fn.RenderbufferStorageMultisample(GL_RENDERBUFFER, 4, GL_RGBA16F, w, h);
            gl::fn.FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, hdrMsaaColorRbo);
            gl::fn.GenRenderbuffers(1, &hdrMsaaDepthRbo);
            gl::fn.BindRenderbuffer(GL_RENDERBUFFER, hdrMsaaDepthRbo);
            gl::fn.RenderbufferStorageMultisample(GL_RENDERBUFFER, 4, GL_DEPTH_COMPONENT24, w, h);
            gl::fn.FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, hdrMsaaDepthRbo);
            msaaEnabled = (gl::fn.CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
        }

        // Resolved HDR Scene FBO
        if (hdrFbo) gl::fn.DeleteFramebuffers(1, &hdrFbo);
        if (hdrColorTex) glDeleteTextures(1, &hdrColorTex);
        if (hdrDepthTex) glDeleteTextures(1, &hdrDepthTex);

        gl::fn.GenFramebuffers(1, &hdrFbo);
        gl::fn.BindFramebuffer(GL_FRAMEBUFFER, hdrFbo);

        glGenTextures(1, &hdrColorTex);
        glBindTexture(GL_TEXTURE_2D, hdrColorTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        gl::fn.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, hdrColorTex, 0);

        glGenTextures(1, &hdrDepthTex);
        glBindTexture(GL_TEXTURE_2D, hdrDepthTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, w, h, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        gl::fn.FramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, hdrDepthTex, 0);

        // Half-Res SSAO + Bilateral Blur FBOs
        int bw = std::max(1, w / 2), bh = std::max(1, h / 2);
        auto allocColorFbo = [](GLuint& fbo, GLuint& tex, GLenum internalFmt, GLenum fmt, GLenum type, int fw, int fh) {
            if (fbo) gl::fn.DeleteFramebuffers(1, &fbo);
            if (tex) glDeleteTextures(1, &tex);
            gl::fn.GenFramebuffers(1, &fbo);
            gl::fn.BindFramebuffer(GL_FRAMEBUFFER, fbo);
            glGenTextures(1, &tex);
            glBindTexture(GL_TEXTURE_2D, tex);
            glTexImage2D(GL_TEXTURE_2D, 0, internalFmt, fw, fh, 0, fmt, type, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            gl::fn.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
        };

        allocColorFbo(ssaoFbo, ssaoTex, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, bw, bh);
        allocColorFbo(ssaoBlurFbo, ssaoBlurTex, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, bw, bh);

        // 5-Tier Progressive HDR Bloom Mip Chain
        int mw = bw, mh = bh;
        for (int i = 0; i < BLOOM_MIPS; ++i) {
            bloomMipW[i] = std::max(1, mw);
            bloomMipH[i] = std::max(1, mh);
            allocColorFbo(bloomMipFbo[i], bloomMipTex[i], GL_RGBA16F, GL_RGBA, GL_FLOAT, bloomMipW[i], bloomMipH[i]);
            mw = std::max(1, mw / 2);
            mh = std::max(1, mh / 2);
        }

        // LDR FBO for FXAA 3.11
        allocColorFbo(ldrFbo, ldrTex, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, w, h);

        gl::fn.BindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void beginShadowPass(const Mat4& lightSpace) const {
        gl::fn.BindFramebuffer(GL_FRAMEBUFFER, shadowFbo);
        glViewport(0, 0, SHADOW_RES, SHADOW_RES);
        glClear(GL_DEPTH_BUFFER_BIT);
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_CULL_FACE);
        glCullFace(GL_FRONT);
        gl::fn.UseProgram(progShadow);
        gl::fn.UniformMatrix4fv(gl::fn.GetUniformLocation(progShadow, "uLightSpace"), 1, GL_FALSE, lightSpace.data());
    }

    void drawBundleShadow(const MeshBundle& b, const Mat4& model, float centAng = 0.0f, bool skipGlass = false) const {
        for (const auto& p : b.parts) {
            if (p.mfdSlot >= 0) continue;
            if (skipGlass && p.material == MaterialId::GlassCanopy) continue;
            Mat4 m = model;
            if (p.animGroup == 1) m = model * Mat4::fromQuat(Quat::fromAxisAngle({1, 0, 0}, centAng));
            else if (p.animGroup == 2) m = model * Mat4::fromQuat(Quat::fromAxisAngle({1, 0, 0}, -centAng * 0.85f));
            gl::fn.UniformMatrix4fv(gl::fn.GetUniformLocation(progShadow, "uModel"), 1, GL_FALSE, m.data());
            gl::fn.BindVertexArray(p.vao);
            glDrawElements(GL_TRIANGLES, p.indexCount, GL_UNSIGNED_INT, nullptr);
        }
    }

    void drawSkybox(const Mat4& invViewProj, const Vec3& sunDir, const Vec3& sunColor, float timeSec) const {
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        gl::fn.UseProgram(progSkybox);
        gl::fn.UniformMatrix4fv(gl::fn.GetUniformLocation(progSkybox, "uInvViewProj"), 1, GL_FALSE, invViewProj.data());
        gl::fn.Uniform3f(gl::fn.GetUniformLocation(progSkybox, "uSunDir"), sunDir.x, sunDir.y, sunDir.z);
        gl::fn.Uniform3f(gl::fn.GetUniformLocation(progSkybox, "uSunColor"), sunColor.x * 0.45f, sunColor.y * 0.42f, sunColor.z * 0.38f);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progSkybox, "uTime"), timeSec);
        gl::fn.BindVertexArray(quadVao);
        glDrawArrays(GL_TRIANGLES, 0, 6);
    }

    void drawPlanetBody(int bodyType, const Vec3& relPos, float radius, float rotAng, bool hasRings,
                        const Vec3& ringTilt, float ringIn, float ringOut,
                        const Mat4& viewProj, const Vec3& sunDir, const Vec3& sunColor, float timeSec) const {
        Quat qSpin = Quat::fromAxisAngle({0, 1, 0}, rotAng);
        Mat4 mPlanet = Mat4::trs(relPos, qSpin, {radius, radius, radius});
        gl::fn.UseProgram(progPlanet);
        gl::fn.UniformMatrix4fv(gl::fn.GetUniformLocation(progPlanet, "uModel"), 1, GL_FALSE, mPlanet.data());
        gl::fn.UniformMatrix4fv(gl::fn.GetUniformLocation(progPlanet, "uViewProj"), 1, GL_FALSE, viewProj.data());
        gl::fn.Uniform3f(gl::fn.GetUniformLocation(progPlanet, "uCamPos"), 0, 0, 0);
        gl::fn.Uniform3f(gl::fn.GetUniformLocation(progPlanet, "uSunDir"), sunDir.x, sunDir.y, sunDir.z);
        gl::fn.Uniform3f(gl::fn.GetUniformLocation(progPlanet, "uSunColor"), sunColor.x * 0.55f, sunColor.y * 0.52f, sunColor.z * 0.48f);
        gl::fn.Uniform3f(gl::fn.GetUniformLocation(progPlanet, "uPlanetCenter"), relPos.x, relPos.y, relPos.z);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPlanet, "uPlanetRadius"), radius);
        gl::fn.Uniform1i(gl::fn.GetUniformLocation(progPlanet, "uBodyType"), bodyType);
        gl::fn.Uniform1i(gl::fn.GetUniformLocation(progPlanet, "uHasRings"), hasRings ? 1 : 0);
        gl::fn.Uniform3f(gl::fn.GetUniformLocation(progPlanet, "uRingNormal"), ringTilt.x, ringTilt.y, ringTilt.z);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPlanet, "uRingInner"), ringIn);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPlanet, "uRingOuter"), ringOut);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPlanet, "uTime"), timeSec);
        gl::fn.BindVertexArray(meshes.planetSphere.vao);
        glDrawElements(GL_TRIANGLES, meshes.planetSphere.indexCount, GL_UNSIGNED_INT, nullptr);
    }

    void drawPlanetRing(const Vec3& relPos, float radius, const Vec3& ringTilt, float ringIn, float ringOut,
                        const Vec3& rTint, const Mat4& viewProj, const Vec3& sunDir, const Vec3& sunColor) const {
        glDisable(GL_CULL_FACE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);

        Vec3 axis = Vec3{0, 1, 0}.cross(ringTilt);
        float ang = std::acos(clamp(Vec3{0, 1, 0}.dot(ringTilt), -1.0f, 1.0f));
        Quat qRing = axis.lengthSq() > 1e-5f ? Quat::fromAxisAngle(axis, ang) : Quat::identity();
        Mat4 mRing = Mat4::trs(relPos, qRing, {radius, radius, radius});

        gl::fn.UseProgram(progRing);
        gl::fn.UniformMatrix4fv(gl::fn.GetUniformLocation(progRing, "uModel"), 1, GL_FALSE, mRing.data());
        gl::fn.UniformMatrix4fv(gl::fn.GetUniformLocation(progRing, "uViewProj"), 1, GL_FALSE, viewProj.data());
        gl::fn.Uniform3f(gl::fn.GetUniformLocation(progRing, "uPlanetCenter"), relPos.x, relPos.y, relPos.z);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progRing, "uPlanetRadius"), radius);
        gl::fn.Uniform3f(gl::fn.GetUniformLocation(progRing, "uSunDir"), sunDir.x, sunDir.y, sunDir.z);
        gl::fn.Uniform3f(gl::fn.GetUniformLocation(progRing, "uSunColor"), sunColor.x * 0.50f, sunColor.y * 0.48f, sunColor.z * 0.45f);
        gl::fn.Uniform3f(gl::fn.GetUniformLocation(progRing, "uCamPos"), 0, 0, 0);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progRing, "uInnerR"), ringIn);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progRing, "uOuterR"), ringOut);
        gl::fn.Uniform3f(gl::fn.GetUniformLocation(progRing, "uRingTint"), rTint.x, rTint.y, rTint.z);
        gl::fn.BindVertexArray(meshes.ringDisk.vao);
        glDrawElements(GL_TRIANGLES, meshes.ringDisk.indexCount, GL_UNSIGNED_INT, nullptr);

        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        glEnable(GL_CULL_FACE);
    }

    void finishPostProcess(const Mat4& invProj, float zNear, float zFar, float exposure, float bloomStr, float ssaoStr,
                           int visorMode, float dmgFlash, float warpFx, const Vec2& sunUV, float godRayStr, float timeSec) const {
        int bw = std::max(1, width / 2);
        int bh = std::max(1, height / 2);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glDisable(GL_BLEND);
        gl::fn.BindVertexArray(quadVao);

        // PASS 3A: Normal-Oriented Horizon SSAO (GTAO-style)
        gl::fn.BindFramebuffer(GL_FRAMEBUFFER, ssaoFbo);
        glViewport(0, 0, bw, bh);
        gl::fn.UseProgram(progSsao);
        gl::fn.ActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, hdrDepthTex);
        gl::fn.Uniform1i(gl::fn.GetUniformLocation(progSsao, "uDepthTex"), 0);
        gl::fn.UniformMatrix4fv(gl::fn.GetUniformLocation(progSsao, "uInvProj"), 1, GL_FALSE, invProj.data());
        gl::fn.Uniform2f(gl::fn.GetUniformLocation(progSsao, "uTexelSize"), 1.0f / width, 1.0f / height);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progSsao, "uNear"), zNear);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progSsao, "uFar"), zFar);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progSsao, "uRadius"), 12.0f);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progSsao, "uStrength"), 0.88f);
        glDrawArrays(GL_TRIANGLES, 0, 6);

        // PASS 3B: 5x5 Edge-Preserving Bilateral Depth-Aware SSAO Blur
        gl::fn.BindFramebuffer(GL_FRAMEBUFFER, ssaoBlurFbo);
        glViewport(0, 0, bw, bh);
        gl::fn.UseProgram(progSsaoBlur);
        gl::fn.ActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, ssaoTex);
        gl::fn.Uniform1i(gl::fn.GetUniformLocation(progSsaoBlur, "uSsaoTex"), 0);
        gl::fn.ActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, hdrDepthTex);
        gl::fn.Uniform1i(gl::fn.GetUniformLocation(progSsaoBlur, "uDepthTex"), 1);
        gl::fn.Uniform2f(gl::fn.GetUniformLocation(progSsaoBlur, "uTexelSize"), 1.0f / bw, 1.0f / bh);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progSsaoBlur, "uNear"), zNear);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progSsaoBlur, "uFar"), zFar);
        glDrawArrays(GL_TRIANGLES, 0, 6);

        // PASS 3C: 5-Tier Progressive HDR Bloom Downsample (Karis-weighted mip 0)
        gl::fn.UseProgram(progBloomDown);
        gl::fn.Uniform1i(gl::fn.GetUniformLocation(progBloomDown, "uSrcTex"), 0);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progBloomDown, "uThreshold"), 1.08f);
        GLuint srcTex = hdrColorTex;
        int srcW = width, srcH = height;
        for (int i = 0; i < BLOOM_MIPS; ++i) {
            gl::fn.BindFramebuffer(GL_FRAMEBUFFER, bloomMipFbo[i]);
            glViewport(0, 0, bloomMipW[i], bloomMipH[i]);
            gl::fn.ActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, srcTex);
            gl::fn.Uniform2f(gl::fn.GetUniformLocation(progBloomDown, "uTexelSize"), 1.0f / srcW, 1.0f / srcH);
            gl::fn.Uniform1i(gl::fn.GetUniformLocation(progBloomDown, "uFirstPass"), i == 0 ? 1 : 0);
            glDrawArrays(GL_TRIANGLES, 0, 6);
            srcTex = bloomMipTex[i];
            srcW = bloomMipW[i];
            srcH = bloomMipH[i];
        }

        // PASS 3D: Progressive 9-Tap Tent Filter Additive Upsample
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);
        gl::fn.UseProgram(progBloomUp);
        gl::fn.Uniform1i(gl::fn.GetUniformLocation(progBloomUp, "uSrcTex"), 0);
        for (int i = BLOOM_MIPS - 1; i > 0; --i) {
            gl::fn.BindFramebuffer(GL_FRAMEBUFFER, bloomMipFbo[i - 1]);
            glViewport(0, 0, bloomMipW[i - 1], bloomMipH[i - 1]);
            gl::fn.ActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, bloomMipTex[i]);
            gl::fn.Uniform2f(gl::fn.GetUniformLocation(progBloomUp, "uFilterRadius"), 1.35f / bloomMipW[i], 1.35f / bloomMipH[i]);
            glDrawArrays(GL_TRIANGLES, 0, 6);
        }
        glDisable(GL_BLEND);

        // PASS 4: ACES Filmic + SSAO + Bloom + Volumetric God-Rays -> LDR Buffer
        gl::fn.BindFramebuffer(GL_FRAMEBUFFER, ldrFbo);
        glViewport(0, 0, width, height);
        gl::fn.UseProgram(progPost);
        gl::fn.ActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, hdrColorTex);
        gl::fn.Uniform1i(gl::fn.GetUniformLocation(progPost, "uSceneTex"), 0);
        gl::fn.ActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, bloomMipTex[0]);
        gl::fn.Uniform1i(gl::fn.GetUniformLocation(progPost, "uBloomTex"), 1);
        gl::fn.ActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, ssaoBlurTex);
        gl::fn.Uniform1i(gl::fn.GetUniformLocation(progPost, "uSsaoTex"), 2);

        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPost, "uExposure"), exposure);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPost, "uBloomStrength"), bloomStr);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPost, "uSsaoStrength"), ssaoStr);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPost, "uTime"), timeSec);
        gl::fn.Uniform1i(gl::fn.GetUniformLocation(progPost, "uVisorMode"), visorMode);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPost, "uDamageFlash"), dmgFlash);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPost, "uSlipWarp"), warpFx);
        gl::fn.Uniform2f(gl::fn.GetUniformLocation(progPost, "uSunScreenPos"), sunUV.x, sunUV.y);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPost, "uGodRayStrength"), godRayStr);
        glDrawArrays(GL_TRIANGLES, 0, 6);

        // PASS 5: Luma-Based FXAA 3.11 + Subtle 35mm Sensor Grain -> Default Framebuffer
        gl::fn.BindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, width, height);
        gl::fn.UseProgram(progFxaa);
        gl::fn.ActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, ldrTex);
        gl::fn.Uniform1i(gl::fn.GetUniformLocation(progFxaa, "uLdrTex"), 0);
        gl::fn.Uniform2f(gl::fn.GetUniformLocation(progFxaa, "uTexelSize"), 1.0f / width, 1.0f / height);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progFxaa, "uTime"), timeSec);
        glDrawArrays(GL_TRIANGLES, 0, 6);
    }

    static Mat4 invertViewProjNoTranslation(const Quat& camRot, float fovY, float aspect) {
        float t = std::tan(fovY * 0.5f);
        Mat4 rot = Mat4::fromQuat(camRot);
        Mat4 scale;
        scale.m[0] = t * aspect;
        scale.m[5] = t;
        scale.m[10] = -1.0f;
        scale.m[15] = 1.0f;
        return rot * scale;
    }

    void gatherPointLights(const World& world, const PlayerState& player, const Vec3d& camWorld,
                           float timeSec, std::vector<PointLightData>& lights) const {
        lights.clear();
        Vec3 shipRel = (player.shipPos - camWorld).toFloat();

        if (player.mode == PlayerMode::CockpitFlight || player.mode == PlayerMode::WalkInterior) {
            bool redAlert = player.pgrid.emergencyRedAlert;
            float strobe = 0.5f + 0.5f * std::sin(timeSec * 6.5f);
            Vec3 taskCol = redAlert ? Vec3{5.0f * strobe, 0.35f, 0.25f} : Vec3{4.8f, 3.9f, 2.8f};
            lights.push_back({shipRel + player.shipRot.rotate({0.0f, -0.22f, -0.68f}), {3.2f, 1.95f, 0.55f}, 4.5f});
            lights.push_back({shipRel + player.shipRot.rotate({0.0f, 0.95f, 1.8f}), taskCol, 7.5f});
            lights.push_back({shipRel + player.shipRot.rotate({0.0f, 0.95f, 4.4f}), taskCol * 1.15f, 8.0f});
            lights.push_back({shipRel + player.shipRot.rotate({0.0f, 0.95f, 6.9f}), taskCol, 7.5f});
            lights.push_back({shipRel + player.shipRot.rotate({-0.85f, 0.52f, 4.4f}), {3.8f, 2.7f, 1.4f}, 4.5f});
        } else {
            lights.push_back({shipRel + player.shipRot.rotate({0.0f, 0.0f, 16.0f}),
                              Vec3{1.4f, 2.2f, 3.6f} * (1.2f + 3.5f * player.thrustFactor), 42.0f});
            if (player.pgrid.floodlightsOn) {
                Vec3d flPos = (player.mode == PlayerMode::ZeroGEVA) ? (player.evaPos + Vec3d(player.evaRot.forward() * 1.5f))
                                                                    : (player.shipPos + Vec3d(player.shipRot.rotate({0, 1.5f, -15.0f})));
                lights.push_back({(flPos - camWorld).toFloat(), {6.2f, 5.8f, 5.2f}, 65.0f});
            }
            if (player.miningLaserActive && player.miningBeamHit) {
                lights.push_back({(player.miningBeamHitPos - camWorld).toFloat(), {9.0f, 4.2f, 1.2f}, 85.0f});
            }
            if (player.arcTorchActive && player.arcTorchHit) {
                lights.push_back({(player.arcTorchHitPos - camWorld).toFloat(), {4.5f, 7.8f, 10.0f}, 24.0f});
            }
        }
        for (const auto& st : world.stations) {
            if (lights.size() >= 8) break;
            Vec3d rel = st.pos - camWorld;
            if (rel.length() < 1600.0) {
                Vec3 c = (st.stationKind == 1) ? Vec3{6.0f, 14.0f, 24.0f}
                         : ((st.stationKind == 2) ? Vec3{24.0f, 8.0f, 2.0f} : Vec3{12.0f, 9.5f, 6.0f});
                lights.push_back({rel.toFloat(), c, 900.0f});
            }
        }
    }

    void bindPbrGlobalUniforms(const Mat4& viewProj, const Mat4& lightSpace,
                               const Vec3& sunDir, const Vec3& sunColor,
                               const Vec3& planetDir, const Vec3& planetColor,
                               const std::vector<PointLightData>& lights,
                               const Vec3& hazeColor, float hazeDensity) const {
        gl::fn.UseProgram(progPbr);
        gl::fn.UniformMatrix4fv(gl::fn.GetUniformLocation(progPbr, "uViewProj"), 1, GL_FALSE, viewProj.data());
        gl::fn.UniformMatrix4fv(gl::fn.GetUniformLocation(progPbr, "uLightSpace"), 1, GL_FALSE, lightSpace.data());
        gl::fn.Uniform3f(gl::fn.GetUniformLocation(progPbr, "uCamPos"), 0, 0, 0);
        gl::fn.Uniform3f(gl::fn.GetUniformLocation(progPbr, "uSunDir"), sunDir.x, sunDir.y, sunDir.z);
        gl::fn.Uniform3f(gl::fn.GetUniformLocation(progPbr, "uSunColor"), sunColor.x, sunColor.y, sunColor.z);
        gl::fn.Uniform3f(gl::fn.GetUniformLocation(progPbr, "uPlanetDir"), planetDir.x, planetDir.y, planetDir.z);
        gl::fn.Uniform3f(gl::fn.GetUniformLocation(progPbr, "uPlanetColor"), planetColor.x, planetColor.y, planetColor.z);
        gl::fn.Uniform3f(gl::fn.GetUniformLocation(progPbr, "uHazeColor"), hazeColor.x, hazeColor.y, hazeColor.z);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPbr, "uHazeDensity"), hazeDensity);

        gl::fn.Uniform1i(gl::fn.GetUniformLocation(progPbr, "uAlbedoMap"), 0);
        gl::fn.Uniform1i(gl::fn.GetUniformLocation(progPbr, "uNormalMap"), 1);
        gl::fn.Uniform1i(gl::fn.GetUniformLocation(progPbr, "uORMMap"), 2);
        gl::fn.Uniform1i(gl::fn.GetUniformLocation(progPbr, "uEmissiveMap"), 3);
        gl::fn.Uniform1i(gl::fn.GetUniformLocation(progPbr, "uShadowMap"), 4);

        gl::fn.ActiveTexture(GL_TEXTURE4);
        glBindTexture(GL_TEXTURE_2D, shadowTex);

        int nL = std::min(8, static_cast<int>(lights.size()));
        gl::fn.Uniform1i(gl::fn.GetUniformLocation(progPbr, "uNumPointLights"), nL);
        for (int i = 0; i < nL; ++i) {
            char bPos[32], bCol[32], bRad[32];
            std::snprintf(bPos, sizeof(bPos), "uPointPos[%d]", i);
            std::snprintf(bCol, sizeof(bCol), "uPointColor[%d]", i);
            std::snprintf(bRad, sizeof(bRad), "uPointRadius[%d]", i);
            gl::fn.Uniform3f(gl::fn.GetUniformLocation(progPbr, bPos), lights[i].pos.x, lights[i].pos.y, lights[i].pos.z);
            gl::fn.Uniform3f(gl::fn.GetUniformLocation(progPbr, bCol), lights[i].color.x, lights[i].color.y, lights[i].color.z);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPbr, bRad), lights[i].radius);
        }
    }

    void drawPbrBundle(const MeshBundle& bundle, const Mat4& model, const CockpitMfdRenderer& mfds,
                       float radiatorHeat, float centrifugeAng, float wear,
                       Vec3 extraEmissive = {0, 0, 0}, float damageAmt = 0.0f, float weldAmt = 0.0f,
                       const Vec3* tintOverride = nullptr) const {
        for (const auto& part : bundle.parts) {
            Mat4 m = model;
            if (part.animGroup == 1) m = model * Mat4::fromQuat(Quat::fromAxisAngle({1, 0, 0}, centrifugeAng));
            else if (part.animGroup == 2) m = model * Mat4::fromQuat(Quat::fromAxisAngle({1, 0, 0}, -centrifugeAng * 0.85f));

            Vec3 t = tintOverride ? Vec3{part.tint.x * tintOverride->x, part.tint.y * tintOverride->y, part.tint.z * tintOverride->z} : part.tint;
            int flags = part.materialFlags;
            if (part.material == MaterialId::LunarRegolith) flags |= 1;
            if (part.material == MaterialId::GlassCanopy) flags |= 2;

            gl::fn.UniformMatrix4fv(gl::fn.GetUniformLocation(progPbr, "uModel"), 1, GL_FALSE, m.data());
            gl::fn.Uniform3f(gl::fn.GetUniformLocation(progPbr, "uTint"), t.x, t.y, t.z);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPbr, "uRoughnessScale"), part.roughnessScale);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPbr, "uMetallicScale"), part.metallicScale);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPbr, "uNormalStrength"), part.normalStrength);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPbr, "uUVScale"), part.uvScale);
            gl::fn.Uniform1i(gl::fn.GetUniformLocation(progPbr, "uIsInterior"), part.isInterior ? 1 : 0);
            gl::fn.Uniform1i(gl::fn.GetUniformLocation(progPbr, "uIsMfdScreen"), (part.mfdSlot >= 0) ? 1 : 0);
            gl::fn.Uniform1i(gl::fn.GetUniformLocation(progPbr, "uMaterialFlags"), flags);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPbr, "uWearAmount"), wear);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPbr, "uDamageAmount"),
                             (part.material == MaterialId::CeramicHull || part.material == MaterialId::DarkComposite || part.material == MaterialId::PaintedAlloy) ? damageAmt : 0.0f);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPbr, "uWeldAmount"),
                             (part.material == MaterialId::CeramicHull || part.material == MaterialId::PaintedAlloy) ? weldAmt : 0.0f);

            float emBoost = part.isRadiator ? (0.15f + radiatorHeat * 1.95f) : part.emissiveBoost;
            Vec3 emCol = part.emissiveColor + extraEmissive;
            gl::fn.Uniform3f(gl::fn.GetUniformLocation(progPbr, "uEmissiveColor"), emCol.x, emCol.y, emCol.z);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPbr, "uEmissiveBoost"), emBoost);

            const auto& mat = materials.mats[static_cast<size_t>(part.material)];
            gl::fn.ActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, (part.mfdSlot >= 0 && part.mfdSlot < CockpitMfdRenderer::NUM_SCREENS) ? mfds.tex[part.mfdSlot] : mat.albedo);
            gl::fn.ActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, mat.normal);
            gl::fn.ActiveTexture(GL_TEXTURE2);
            glBindTexture(GL_TEXTURE_2D, mat.orm);
            gl::fn.ActiveTexture(GL_TEXTURE3);
            glBindTexture(GL_TEXTURE_2D, mat.emissive);

            gl::fn.BindVertexArray(part.vao);
            glDrawElements(GL_TRIANGLES, part.indexCount, GL_UNSIGNED_INT, nullptr);
        }
    }

    void renderVolumetricFx(const World& world, const PlayerState& player,
                            const Vec3d& camWorld, const Mat4& viewProj, float timeSec) const {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glDepthMask(GL_FALSE);
        glDisable(GL_CULL_FACE);

        gl::fn.UseProgram(progFx);
        gl::fn.UniformMatrix4fv(gl::fn.GetUniformLocation(progFx, "uViewProj"), 1, GL_FALSE, viewProj.data());
        gl::fn.Uniform3f(gl::fn.GetUniformLocation(progFx, "uCamPos"), 0, 0, 0);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progFx, "uTime"), timeSec);

        // Glowing Slip-Eddy Distortion Pocket ring if scanned!
        if (world.eddyBeaconVisible) {
            Vec3 eddyRel = (world.eddyPos - camWorld).toFloat();
            if (eddyRel.length() < 12000.0f) {
                Mat4 mEddy = Mat4::trs(eddyRel, Quat::fromEuler(0.35f, timeSec * 0.45f, 0.2f), {48.0f, 48.0f, 18.0f});
                gl::fn.UniformMatrix4fv(gl::fn.GetUniformLocation(progFx, "uModel"), 1, GL_FALSE, mEddy.data());
                gl::fn.Uniform3f(gl::fn.GetUniformLocation(progFx, "uColor"), 0.28f, 0.85f, 1.0f);
                gl::fn.Uniform1f(gl::fn.GetUniformLocation(progFx, "uIntensity"), 2.8f);
                gl::fn.Uniform1i(gl::fn.GetUniformLocation(progFx, "uMode"), 2);
                gl::fn.BindVertexArray(meshes.planetSphere.vao);
                glDrawElements(GL_TRIANGLES, meshes.planetSphere.indexCount, GL_UNSIGNED_INT, nullptr);
            }
        }

        auto drawPlume = [&](const Vec3d& shipPos, const Quat& shipRot, const Vec3& localBell,
                             float radius, float length, Vec3 col, float intensity) {
            Vec3 wPos = (shipPos - camWorld).toFloat() + shipRot.rotate(localBell);
            Mat4 m = Mat4::trs(wPos, shipRot, {radius, radius, length});
            gl::fn.UniformMatrix4fv(gl::fn.GetUniformLocation(progFx, "uModel"), 1, GL_FALSE, m.data());
            gl::fn.Uniform3f(gl::fn.GetUniformLocation(progFx, "uColor"), col.x, col.y, col.z);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progFx, "uIntensity"), intensity);
            gl::fn.Uniform1i(gl::fn.GetUniformLocation(progFx, "uMode"), 0);
            gl::fn.BindVertexArray(meshes.plumeCone.vao);
            glDrawElements(GL_TRIANGLES, meshes.plumeCone.indexCount, GL_UNSIGNED_INT, nullptr);
        };

        if (player.mode == PlayerMode::ExternalOrbit || player.mode == PlayerMode::ZeroGEVA) {
            float sc = (player.shipType == ShipArchetype::Broadsword) ? 1.55f : 1.0f;
            float tf = 0.25f + 0.75f * player.thrustFactor;
            Vec3 offsets[4] = {
                { 3.8f * sc,  1.65f * sc, 13.8f * sc},
                {-3.8f * sc,  1.65f * sc, 13.8f * sc},
                { 3.8f * sc, -1.65f * sc, 13.8f * sc},
                {-3.8f * sc, -1.65f * sc, 13.8f * sc}
            };
            for (const auto& o : offsets) {
                drawPlume(player.shipPos, player.shipRot, o, 1.35f * sc, (5.5f + 12.0f * tf) * sc,
                          {0.35f, 0.70f, 1.0f}, 2.4f * tf);
            }
        }

        for (const auto& sh : world.ships) {
            if (sh.softDead || (sh.pos - camWorld).length() > 6000.0) continue;
            Vec3 col = (sh.faction == Faction::Kestrel) ? Vec3{1.0f, 0.32f, 0.08f}
                       : ((sh.faction == Faction::Driftborn) ? Vec3{1.0f, 0.56f, 0.16f} : Vec3{0.42f, 0.72f, 1.0f});
            float zOff = (sh.archetype == ShipArchetype::Boreas) ? 24.0f
                         : ((sh.archetype == ShipArchetype::Trencher) ? 44.0f : 12.0f);
            float rad = (sh.archetype == ShipArchetype::Trencher) ? 4.2f : 1.8f;
            drawPlume(sh.pos, sh.rot, {0, 0, zOff}, rad, 14.0f * (0.4f + sh.thrustVisual), col, 2.2f);
        }

        auto drawBeam = [&](const Vec3d& aWorld, const Vec3d& bWorld, float thickness, Vec3 col, float inten) {
            Vec3 a = (aWorld - camWorld).toFloat();
            Vec3 b = (bWorld - camWorld).toFloat();
            Vec3 d = b - a;
            float len = d.length();
            if (len < 0.05f) return;
            Vec3 mid = (a + b) * 0.5f;
            Quat q = Quat::lookRotation(d / len, {0, 1, 0});
            Mat4 m = Mat4::trs(mid, q, {thickness, thickness, len});
            gl::fn.UniformMatrix4fv(gl::fn.GetUniformLocation(progFx, "uModel"), 1, GL_FALSE, m.data());
            gl::fn.Uniform3f(gl::fn.GetUniformLocation(progFx, "uColor"), col.x, col.y, col.z);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progFx, "uIntensity"), inten);
            gl::fn.Uniform1i(gl::fn.GetUniformLocation(progFx, "uMode"), 1);
            gl::fn.BindVertexArray(meshes.unitCube.vao);
            glDrawElements(GL_TRIANGLES, meshes.unitCube.indexCount, GL_UNSIGNED_INT, nullptr);
        };

        if (player.miningLaserActive) {
            Vec3d origin = player.shipPos + Vec3d(player.shipRot.rotate({0, -2.2f, -10.0f}));
            drawBeam(origin, player.miningBeamHitPos, 0.34f, {1.0f, 0.52f, 0.14f}, 5.5f);
        }
        if (player.arcTorchActive) {
            Vec3d origin = player.evaPos + Vec3d(player.evaRot.rotate({0.25f, -0.22f, -0.6f}));
            drawBeam(origin, player.arcTorchHitPos, 0.07f, {0.42f, 0.88f, 1.0f}, 6.0f);
        }

        for (const auto& pr : world.projectiles) {
            if ((pr.pos - camWorld).length() > 5000.0) continue;
            Vec3d tail = pr.pos - pr.vel.normalized() * (pr.isRailgun ? 24.0 : 9.0);
            drawBeam(tail, pr.pos, pr.isRailgun ? 0.55f : 0.24f, pr.color, pr.isRailgun ? 7.5f : 4.5f);
        }

        for (int i = 0; i < 32; ++i) {
            Vec3 off{
                std::sin(i * 2.3f + timeSec * 0.08f) * 85.0f,
                std::cos(i * 1.7f + timeSec * 0.05f) * 32.0f,
                std::cos(i * 3.1f + timeSec * 0.07f) * 85.0f
            };
            Mat4 m = Mat4::trs(off, Quat::identity(), {0.22f, 0.22f, 0.22f});
            gl::fn.UniformMatrix4fv(gl::fn.GetUniformLocation(progFx, "uModel"), 1, GL_FALSE, m.data());
            gl::fn.Uniform3f(gl::fn.GetUniformLocation(progFx, "uColor"), 0.85f, 0.76f, 0.62f);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progFx, "uIntensity"), 0.42f);
            gl::fn.Uniform1i(gl::fn.GetUniformLocation(progFx, "uMode"), 1);
            gl::fn.BindVertexArray(meshes.unitCube.vao);
            glDrawElements(GL_TRIANGLES, meshes.unitCube.indexCount, GL_UNSIGNED_INT, nullptr);
        }

        for (const auto& pt : world.particles) {
            Vec3 rel = (pt.pos - camWorld).toFloat();
            if (rel.lengthSq() > 4000.0f * 4000.0f) continue;
            float fade = pt.life / std::max(0.001f, pt.maxLife);
            float sz = pt.size * fade;
            Mat4 m = Mat4::trs(rel, Quat::identity(), {sz, sz, sz});
            gl::fn.UniformMatrix4fv(gl::fn.GetUniformLocation(progFx, "uModel"), 1, GL_FALSE, m.data());
            gl::fn.Uniform3f(gl::fn.GetUniformLocation(progFx, "uColor"), pt.color.x, pt.color.y, pt.color.z);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progFx, "uIntensity"), 4.2f * fade);
            gl::fn.Uniform1i(gl::fn.GetUniformLocation(progFx, "uMode"), 1);
            gl::fn.BindVertexArray(meshes.unitCube.vao);
            glDrawElements(GL_TRIANGLES, meshes.unitCube.indexCount, GL_UNSIGNED_INT, nullptr);
        }

        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        glEnable(GL_CULL_FACE);
    }
};

} // namespace meridian
