#pragma once

#include "../core/math_types.hpp"
#include "gl_loader.hpp"
#include "mesh_builder.hpp"
#include "proc_textures.hpp"
#include "shaders.hpp"
#include "../sim/player.hpp"
#include "../sim/world.hpp"
#include "../ui/cockpit_mfd.hpp"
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
// - 2048x2048 Hard-Vacuum Solar Shadow Map (space, Vespera-II lunar crater, & rover shadows!)
// - Camera-Relative 32-bit Transforms from 64-bit Heliocentric Coordinates (Doc 08 §1.1)
// - Cook-Torrance GGX PBR + Tangent Normal Maps + ORM + Emissive + Battle-Damage/Weld Layers
// - Procedural Planetary Atmospheres, Craters, & Analytic Ring Shadows
// - Real Depth-Buffer Screen-Space Ambient Occlusion (SSAO)
// - Volumetric Vacuum Thruster Plumes, Mass-Driver Launches, Beams & Dust
// - Dual-Pass HDR Bloom + ACES Filmic Tonemapping + Optical Post-Processing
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
    GLuint progBloomExtract = 0;
    GLuint progBloomBlur = 0;
    GLuint progSsao = 0;
    GLuint progPost = 0;

    static constexpr int SHADOW_RES = 2048;
    GLuint shadowFbo = 0;
    GLuint shadowTex = 0;

    // Main HDR Scene FBO (RGBA16F color + sampleable Depth24 texture for SSAO!)
    GLuint hdrFbo = 0;
    GLuint hdrColorTex = 0;
    GLuint hdrDepthTex = 0;

    // Half-Res SSAO & Bloom Ping-Pong FBOs
    GLuint ssaoFbo = 0;
    GLuint ssaoTex = 0;
    GLuint bloomFbo[2]{};
    GLuint bloomTex[2]{};

    GLuint quadVao = 0;
    GLuint quadVbo = 0;

    MaterialLibrary materials;
    MeshLibrary meshes;

    void init(int w, int h) {
        width = w;
        height = h;

        progShadow = gl::compileProgram("Shadow", shaders::SHADOW_VS, shaders::SHADOW_FS);
        progPbr = gl::compileProgram("PBR", shaders::PBR_VS, shaders::PBR_FS);
        progPlanet = gl::compileProgram("Planet", shaders::PLANET_VS, shaders::PLANET_FS);
        progRing = gl::compileProgram("Ring", shaders::RING_VS, shaders::RING_FS);
        progSkybox = gl::compileProgram("Skybox", shaders::SKYBOX_VS, shaders::SKYBOX_FS);
        progFx = gl::compileProgram("FX", shaders::FX_VS, shaders::FX_FS);
        progBloomExtract = gl::compileProgram("BloomExtract", shaders::QUAD_VS, shaders::BLOOM_EXTRACT_FS);
        progBloomBlur = gl::compileProgram("BloomBlur", shaders::QUAD_VS, shaders::BLOOM_BLUR_FS);
        progSsao = gl::compileProgram("SSAO", shaders::QUAD_VS, shaders::SSAO_FS);
        progPost = gl::compileProgram("Post", shaders::QUAD_VS, shaders::POST_FS);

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

        Vec3d camWorld;
        Quat camRot;
        player.getCameraPose(camWorld, camRot);

        Mat4 view = Mat4::lookAt({0, 0, 0}, camRot.forward(), camRot.up());
        float fovDeg = (player.mode == PlayerMode::CockpitFlight) ? 62.0f
                       : ((player.mode == PlayerMode::WalkInterior) ? 72.0f
                       : ((player.mode == PlayerMode::ZeroGEVA) ? 68.0f : 56.0f));
        float aspect = static_cast<float>(width) / std::max(1, height);
        float zNear = 0.08f, zFar = 350000.0f;
        Mat4 proj = Mat4::perspective(fovDeg * DEG2RADf, aspect, zNear, zFar);
        Mat4 viewProj = proj * view;
        Mat4 invViewProj = invertViewProjNoTranslation(camRot, fovDeg * DEG2RADf, aspect);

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
        float shadowExtent = (player.mode == PlayerMode::ExternalOrbit || player.mode == PlayerMode::ZeroGEVA) ? (95.0f * pScale) : 320.0f;
        Vec3 lightEye = shipRel + sunDir * (shadowExtent * 1.8f);
        Vec3 lightUp = (std::fabs(sunDir.y) < 0.9f) ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
        Mat4 lightSpace = Mat4::ortho(-shadowExtent, shadowExtent, -shadowExtent, shadowExtent, 1.0f, shadowExtent * 4.5f) *
                          Mat4::lookAt(lightEye, shipRel, lightUp);

        std::vector<PointLightData> lights;
        gatherPointLights(world, player, camWorld, timeSec, lights);

        // PASS 1: 2048x2048 SOLAR SHADOW MAP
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

        // PASS 2: MAIN HDR PBR SCENE PASS
        gl::fn.BindFramebuffer(GL_FRAMEBUFFER, hdrFbo);
        glViewport(0, 0, width, height);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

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
        bindPbrGlobalUniforms(viewProj, lightSpace, sunDir, sunColor, planetDir, planetCol, lights, 0.0f);

        for (const auto& st : world.stations) {
            Vec3d rel = st.pos - camWorld;
            if (rel.length() > 14000.0) continue;
            drawPbrBundle(pickStationMesh(st.stationKind), Mat4::trs(rel.toFloat(), st.rot, {1, 1, 1}), mfds, 0.35f, st.centrifugeAngle, 0.2f);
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
        // EVA Hostile Units (K-04 Tick Drones & Driftborn Boarders!)
        for (const auto& eh : world.evaHostiles) {
            if (eh.destroyed) continue;
            Vec3d rel = eh.pos - camWorld;
            if (rel.length() > 800.0) continue;
            const MeshBundle& mb = eh.isKestrelTick ? meshes.shipMantis : meshes.npcCrewFigure;
            float sc = eh.isKestrelTick ? 0.16f : 1.0f;
            drawPbrBundle(mb, Mat4::trs(rel.toFloat(), Quat::fromEuler(0, timeSec * 1.1f, 0), {sc, sc, sc}),
                          mfds, 0.8f, 0.0f, 0.4f, eh.isKestrelTick ? Vec3{1.0f, 0.25f, 0.08f} : Vec3{0, 0, 0});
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
            bindPbrGlobalUniforms(viewProj, lightSpace, sunDir, sunColor, planetDir, planetCol, lights, 0.0f);
            drawPbrBundle(meshes.walkableCockpitAndInterior, Mat4::trs(shipRel, player.shipRot, {1, 1, 1}),
                          mfds, player.pgrid.radiatorGlow, 0.0f, 0.25f);
        }

        float exposure = (player.mode == PlayerMode::WalkInterior) ? 1.48f : 1.18f;
        float ssaoStr = (player.mode == PlayerMode::WalkInterior || player.mode == PlayerMode::CockpitFlight) ? 0.62f : 0.38f;
        int visorMode = (player.mode == PlayerMode::ZeroGEVA) ? 2 : ((player.mode == PlayerMode::CockpitFlight) ? 1 : 0);
        float dmgFlash = std::max(player.damageFlash, player.pgrid.emergencyRedAlert ? (0.28f + 0.18f * std::sin(timeSec * 5.0f)) : 0.0f);
        float warpFx = player.slipActive ? std::sin(player.slipProgress * PIf) : 0.0f;
        finishPostProcess(zNear, zFar, exposure, 0.34f, ssaoStr, visorMode, dmgFlash, warpFx, timeSec);
    }

    // ==================== DEDICATED VESPERA-II SHACKLETON-4 SURFACE + ARV-6 ROVER RENDERER (Concept Art 05!) ====================
    void renderSurfaceScene(const World& world, const PlayerState& player, const CockpitMfdRenderer& mfds, float timeSec) {
        Vec3d camWorld;
        Quat camRot;
        player.getCameraPose(camWorld, camRot);
        Vec3 camF = camWorld.toFloat();

        Mat4 view = Mat4::lookAt({0, 0, 0}, camRot.forward(), camRot.up());
        float aspect = static_cast<float>(width) / std::max(1, height);
        float zNear = 0.15f, zFar = 180000.0f;
        Mat4 proj = Mat4::perspective(56.0f * DEG2RADf, aspect, zNear, zFar);
        Mat4 viewProj = proj * view;
        Mat4 invViewProj = invertViewProjNoTranslation(camRot, 56.0f * DEG2RADf, aspect);

        // Biome-Driven Surface Lighting & Atmospheric Scattering (All 5 Biomes — Doc 21 §6!)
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
        Mat4 lightSpace = Mat4::ortho(-120.0f, 120.0f, -120.0f, 120.0f, 1.0f, 520.0f) *
                          Mat4::lookAt(focusRel + sunDir * 220.0f, focusRel, {0, 1, 0});

        // Rover Pose & 6 Spinning Wheel Transforms
        Quat rRot = player.surface.getRoverOrientation();
        Vec3 roverRel = player.surface.roverPos - camF;
        Mat4 mRover = Mat4::trs(roverRel, rRot, {1, 1, 1});
        Vec3 wheelLocal[6] = {
            {-1.72f, 0.82f, -2.15f}, { 1.72f, 0.82f, -2.15f},
            {-1.72f, 0.82f,  0.35f}, { 1.72f, 0.82f,  0.35f},
            {-1.72f, 0.82f,  2.35f}, { 1.72f, 0.82f,  2.35f}
        };

        // PASS 1: SOLAR SHADOW MAP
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
        glCullFace(GL_BACK);

        // PASS 2: MAIN HDR PBR SCENE
        gl::fn.BindFramebuffer(GL_FRAMEBUFFER, hdrFbo);
        glViewport(0, 0, width, height);
        glClearColor(bEnv.skyZenithColor.x, bEnv.skyZenithColor.y, bEnv.skyZenithColor.z, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        if (player.surface.activeBiome == PlanetaryBiome::AirlessRegolith ||
            player.surface.activeBiome == PlanetaryBiome::IrradiatedHulk) {
            drawSkybox(invViewProj, sunDir, sunColor, timeSec);
        }

        // Colossal Banded Ringed Gas Giant looming dramatically over the horizon!
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_CULL_FACE);
        Vec3 giantCenter = Vec3{4200.0f, 16800.0f, -44000.0f};
        Vec3 giantTilt = Vec3{-0.22f, 0.94f, 0.25f}.normalized();
        int skyBodyType = (player.surface.activeBiome == PlanetaryBiome::CryoIceGeyser) ? 4 : 3;
        drawPlanetBody(skyBodyType, giantCenter, 12800.0f, 0.65f + timeSec * 0.002f, true, giantTilt, 1.32f, 2.22f, viewProj, sunDir, sunColor, timeSec);
        drawPlanetRing(giantCenter, 12800.0f, giantTilt, 1.32f, 2.22f, {0.86f, 0.76f, 0.58f}, viewProj, sunDir, sunColor);

        std::vector<PointLightData> lights;
        if (player.surface.headlightsOn) {
            lights.push_back({roverRel + rRot.rotate({0, 1.6f, -4.6f}), {9.0f, 8.2f, 6.6f}, 42.0f});
        }
        lights.push_back({Vec3{46.0f, SurfaceState::sampleHeight(46.0f, -32.0f) + 15.0f, -32.0f} - camF, {18.0f, 15.0f, 11.0f}, 95.0f});
        if (player.surface.podLaunching) {
            lights.push_back({player.surface.podPos - camF, {12.0f, 26.0f, 42.0f}, 140.0f});
        }

        float hazeAmount = (player.surface.activeBiome == PlanetaryBiome::VolcanicSulfur) ? 0.85f
                         : ((player.surface.activeBiome == PlanetaryBiome::CryoIceGeyser) ? 0.65f
                         : ((player.surface.activeBiome == PlanetaryBiome::HighlandBio) ? 0.55f : 0.42f));
        bindPbrGlobalUniforms(viewProj, lightSpace, sunDir, sunColor, planetDir, planetCol, lights, hazeAmount);

        // Multi-Biome Terrain & Outpost
        drawPbrBundle(meshes.vesperaTerrain, mSurfOrigin, mfds, 0.0f, 0.0f, 0.3f);
        drawPbrBundle(meshes.shackleton4Outpost, mSurfOrigin, mfds, 0.0f, 0.0f, 0.25f);

        // Landed Player Ship sitting on Pad Apron (18, -12)
        Vec3 padPos{18.0f, SurfaceState::sampleHeight(18.0f, -12.0f) + 3.2f, -12.0f};
        float pSc = std::min(1.0f, meshes.getShipVisualScale(player.shipType) * 0.72f);
        drawPbrBundle(meshes.getShipMesh(player.shipType), Mat4::trs(padPos - camF, Quat::fromEuler(0, 0.9f, 0), {pSc, pSc, pSc}),
                      mfds, 0.18f, 0.0f, 0.35f, {0, 0, 0}, player.hullDamageVisual, player.hullWeldVisual);

        // 2 Foreground EVA Engineers servicing the solar arrays (matching Concept Art 05!)
        Vec3 eng1{-4.2f, SurfaceState::sampleHeight(-4.2f, 10.5f), 10.5f};
        Vec3 eng2{-0.2f, SurfaceState::sampleHeight(-0.2f, 10.0f), 10.0f};
        drawPbrBundle(meshes.npcCrewFigure, Mat4::trs(eng1 - camF, Quat::fromEuler(0, 2.8f, 0), {1.0f, 1.0f, 1.0f}), mfds, 0, 0, 0.2f);
        drawPbrBundle(meshes.npcCrewFigure, Mat4::trs(eng2 - camF, Quat::fromEuler(0, -2.5f, 0), {1.0f, 1.0f, 1.0f}), mfds, 0, 0, 0.2f);

        // Downed VHI Telemetry Drone Beacon
        if (!player.surface.droneRecovered) {
            drawPbrBundle(meshes.shipMantis, Mat4::trs(player.surface.dronePos - camF, Quat::fromEuler(0.35f, 0.7f, 0.5f), {0.28f, 0.28f, 0.28f}), mfds, 0.5f, 0, 0.8f);
        }

        // Playable ARV-6 "Pathfinder" 6-Wheel Rover + 6 Spinning Chevron Wheels!
        drawPbrBundle(meshes.arv6RoverBody, mRover, mfds, 0.0f, 0.0f, 0.3f);
        for (int w = 0; w < 6; ++w) {
            Quat qSteer = (w < 2) ? Quat::fromAxisAngle({0, 1, 0}, -player.surface.steerAngle) : Quat::identity();
            Quat qSpin = Quat::fromAxisAngle({1, 0, 0}, -player.surface.wheelSpin);
            Mat4 mW = Mat4::trs(roverRel + rRot.rotate(wheelLocal[w]), (rRot * qSteer * qSpin).normalized(), {1, 1, 1});
            drawPbrBundle(meshes.arv6RoverWheel, mW, mfds, 0.0f, 0.0f, 0.35f);
        }

        // Launching 16-SCU Mass-Driver Ore Pod + Glowing Exhaust Trail!
        Vec3 railDir = (SurfaceState::massDriverEnd() - SurfaceState::massDriverStart()).normalized();
        Quat podRot = Quat::lookRotation(railDir, {0, 1, 0});
        drawPbrBundle(meshes.massDriverPod, Mat4::trs(player.surface.podPos - camF, podRot, {1, 1, 1}), mfds, 1.0f, 0.0f, 0.1f);

        // Additive Plume behind launching Mass-Driver Pod!
        if (player.surface.podLaunching) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE);
            glDepthMask(GL_FALSE);
            glDisable(GL_CULL_FACE);
            gl::fn.UseProgram(progFx);
            gl::fn.UniformMatrix4fv(gl::fn.GetUniformLocation(progFx, "uViewProj"), 1, GL_FALSE, viewProj.data());
            gl::fn.Uniform3f(gl::fn.GetUniformLocation(progFx, "uCamPos"), 0, 0, 0);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progFx, "uTime"), timeSec);
            Mat4 mPlume = Mat4::trs((player.surface.podPos - railDir * 4.5f) - camF, podRot, {3.8f, 3.8f, 44.0f});
            gl::fn.UniformMatrix4fv(gl::fn.GetUniformLocation(progFx, "uModel"), 1, GL_FALSE, mPlume.data());
            gl::fn.Uniform3f(gl::fn.GetUniformLocation(progFx, "uColor"), 0.55f, 0.84f, 1.0f);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progFx, "uIntensity"), 4.2f);
            gl::fn.Uniform1i(gl::fn.GetUniformLocation(progFx, "uMode"), 0);
            gl::fn.BindVertexArray(meshes.plumeCone.vao);
            glDrawElements(GL_TRIANGLES, meshes.plumeCone.indexCount, GL_UNSIGNED_INT, nullptr);
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
            glEnable(GL_CULL_FACE);
        }

        finishPostProcess(zNear, zFar, 1.15f, 0.36f, 0.58f, 0, 0.0f, 0.0f, timeSec);
    }

    // ==================== WALKABLE PORT VESPER CONCOURSE, DRYDOCK & THE BURNOUT (Concept Art 12!) ====================
    void renderConcourseScene(const World& world, const PlayerState& player, const CockpitMfdRenderer& mfds, float timeSec) {
        Vec3d camWorld;
        Quat camRot;
        player.getCameraPose(camWorld, camRot);
        Vec3 camF = camWorld.toFloat();

        Mat4 view = Mat4::lookAt({0, 0, 0}, camRot.forward(), camRot.up());
        float aspect = static_cast<float>(width) / std::max(1, height);
        float zNear = 0.08f, zFar = 160000.0f;
        Mat4 proj = Mat4::perspective(68.0f * DEG2RADf, aspect, zNear, zFar);
        Mat4 viewProj = proj * view;
        Mat4 invViewProj = invertViewProjNoTranslation(camRot, 68.0f * DEG2RADf, aspect);

        // Warm Sunlight streaming through the colossal left panoramic Drydock Window!
        Vec3 sunDir = Vec3{-0.78f, 0.42f, -0.46f}.normalized();
        Vec3 sunColor = {4.4f, 3.95f, 3.25f};
        Vec3 planetDir = Vec3{-0.65f, -0.72f, -0.22f}.normalized();
        Vec3 planetCol = {0.42f, 0.46f, 0.54f};

        Mat4 lightSpace = Mat4::ortho(-50.0f, 50.0f, -50.0f, 50.0f, 1.0f, 200.0f) *
                          Mat4::lookAt(sunDir * 85.0f, {0, 0, 0}, {0, 1, 0});

        // Shadow pass for exterior drydock ship & concourse arches
        beginShadowPass(lightSpace);
        Vec3 berthPos{-34.0f, 4.5f, -4.0f};
        drawBundleShadow(meshes.getShipMesh(player.shipType), Mat4::trs(berthPos - camF, Quat::fromEuler(0.05f, 1.55f, 0.0f), {1.15f, 1.15f, 1.15f}));
        glCullFace(GL_BACK);

        // MAIN HDR PASS
        gl::fn.BindFramebuffer(GL_FRAMEBUFFER, hdrFbo);
        glViewport(0, 0, width, height);
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        drawSkybox(invViewProj, sunDir, sunColor, timeSec);

        // Vespera-II's Cratered Lunar Horizon visible right beneath the Drydock Gantry outside the panoramic window!
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_CULL_FACE);
        drawPlanetBody(2, Vec3{-2400.0f, -19800.0f, -8000.0f}, 18200.0f, 0.4f, false, {0, 1, 0}, 1.3f, 1.8f, viewProj, sunDir, sunColor, timeSec);

        // Dynamic Concourse Interior Lighting: Warm Solar Light-Pipes, Emerald Hydroponic Grow-Lights, Amber Burnout Cantina, Drydock Welding Arc!
        std::vector<PointLightData> lights = {
            {Vec3{-0.5f, 8.2f, 12.0f} - camF, {9.5f, 8.4f, 6.4f}, 28.0f},
            {Vec3{-0.5f, 8.2f, -4.0f} - camF, {9.5f, 8.4f, 6.4f}, 28.0f},
            {Vec3{-0.5f, 8.2f, -18.0f} - camF, {8.5f, 7.6f, 5.8f}, 28.0f},
            {Vec3{ 7.2f, 5.0f, -6.0f} - camF, {5.5f, 9.2f, 5.0f}, 22.0f},  // Hydroponic grow-light bounce!
            {Vec3{ 6.8f, 2.8f, 10.5f} - camF, {10.5f, 6.2f, 2.2f}, 18.0f}, // The Burnout warm amber tavern glow!
            {Vec3{-28.0f, 6.0f, -4.0f} - camF, {7.0f, 11.0f, 16.0f}, 45.0f} // Berth 01 blue-white welding arc!
        };

        bindPbrGlobalUniforms(viewProj, lightSpace, sunDir, sunColor, planetDir, planetCol, lights, 0.0f);

        // 1. Exterior Berth 01 Drydock Gantry + Your Gleaming Docked Gold-Kapton Ship outside the panoramic left window!
        drawPbrBundle(meshes.drydockGantry, Mat4::trs(berthPos - camF, Quat::identity(), {1, 1, 1}), mfds, 0.0f, 0.0f, 0.35f);
        drawPbrBundle(meshes.getShipMesh(player.shipType),
                      Mat4::trs(berthPos - camF, Quat::fromEuler(0.06f, 1.52f, 0.04f), {1.15f, 1.15f, 1.15f}),
                      mfds, 0.25f, 0.0f, 0.35f, {0, 0, 0}, player.hullDamageVisual, player.hullWeldVisual);

        // 2. Monumental Vaulted Port Vesper Concourse, Hydroponics, Split-Flap Departure Board & The Burnout Cantina!
        Mat4 mOrigin = Mat4::translate(-camF);
        drawPbrBundle(meshes.portVesperConcourse, mOrigin, mfds, 0.0f, 0.0f, 0.25f);

        // 3. Animated Mag-Lev Spine Tram Car gliding down the central rails!
        drawPbrBundle(meshes.magLevTram, Mat4::trs(Vec3{0.0f, -1.15f, player.concourse.tramZ} - camF, Quat::identity(), {1, 1, 1}), mfds, 0.0f, 0.0f, 0.2f);

        // 4. Hireable NPC Crew Specialists in The Burnout Cantina & Concourse + Dockworkers overlooking Berth 01!
        for (const auto& c : player.concourse.crew) {
            drawPbrBundle(meshes.npcCrewFigure,
                          Mat4::trs(c.stationPos - camF, Quat::fromEuler(0, c.facingYaw, 0), {1, 1, 1}),
                          mfds, 0, 0, 0.2f);
        }
        // Ambient dockworkers gazing out the Drydock Viewing Gallery
        const Vec3 dockers[3] = {{-7.8f, 0.0f, 8.0f}, {-8.0f, 0.0f, -2.5f}, {-7.6f, 0.0f, -11.0f}};
        for (const auto& dp : dockers) {
            drawPbrBundle(meshes.npcCrewFigure, Mat4::trs(dp - camF, Quat::fromEuler(0, 1.55f, 0), {1, 1, 1}), mfds, 0, 0, 0.2f);
        }

        finishPostProcess(zNear, zFar, 1.32f, 0.36f, 0.65f, 0, 0.0f, 0.0f, timeSec);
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

        // Sampleable Depth24 Texture (enables real Depth-Buffer SSAO!)
        glGenTextures(1, &hdrDepthTex);
        glBindTexture(GL_TEXTURE_2D, hdrDepthTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, w, h, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        gl::fn.FramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, hdrDepthTex, 0);

        int bw = std::max(1, w / 2), bh = std::max(1, h / 2);
        // SSAO FBO
        if (ssaoFbo) gl::fn.DeleteFramebuffers(1, &ssaoFbo);
        if (ssaoTex) glDeleteTextures(1, &ssaoTex);
        gl::fn.GenFramebuffers(1, &ssaoFbo);
        gl::fn.BindFramebuffer(GL_FRAMEBUFFER, ssaoFbo);
        glGenTextures(1, &ssaoTex);
        glBindTexture(GL_TEXTURE_2D, ssaoTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, bw, bh, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        gl::fn.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, ssaoTex, 0);

        // Bloom Ping-Pong FBOs
        for (int i = 0; i < 2; ++i) {
            if (bloomFbo[i]) gl::fn.DeleteFramebuffers(1, &bloomFbo[i]);
            if (bloomTex[i]) glDeleteTextures(1, &bloomTex[i]);
            gl::fn.GenFramebuffers(1, &bloomFbo[i]);
            gl::fn.BindFramebuffer(GL_FRAMEBUFFER, bloomFbo[i]);
            glGenTextures(1, &bloomTex[i]);
            glBindTexture(GL_TEXTURE_2D, bloomTex[i]);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, bw, bh, 0, GL_RGBA, GL_FLOAT, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            gl::fn.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, bloomTex[i], 0);
        }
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

    void drawBundleShadow(const MeshBundle& b, const Mat4& model, float centAng = 0.0f) const {
        for (const auto& p : b.parts) {
            if (p.mfdSlot >= 0) continue;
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

    void finishPostProcess(float zNear, float zFar, float exposure, float bloomStr, float ssaoStr,
                           int visorMode, float dmgFlash, float warpFx, float timeSec) const {
        int bw = std::max(1, width / 2);
        int bh = std::max(1, height / 2);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glDisable(GL_BLEND);
        gl::fn.BindVertexArray(quadVao);

        // PASS 3A: REAL DEPTH-BUFFER SSAO
        gl::fn.BindFramebuffer(GL_FRAMEBUFFER, ssaoFbo);
        glViewport(0, 0, bw, bh);
        gl::fn.UseProgram(progSsao);
        gl::fn.ActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, hdrDepthTex);
        gl::fn.Uniform1i(gl::fn.GetUniformLocation(progSsao, "uDepthTex"), 0);
        gl::fn.Uniform2f(gl::fn.GetUniformLocation(progSsao, "uTexelSize"), 1.0f / width, 1.0f / height);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progSsao, "uNear"), zNear);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progSsao, "uFar"), zFar);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progSsao, "uRadius"), 14.0f);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progSsao, "uStrength"), 0.85f);
        glDrawArrays(GL_TRIANGLES, 0, 6);

        // PASS 3B: HDR BLOOM EXTRACT + 4-PASS GAUSSIAN BLUR
        gl::fn.BindFramebuffer(GL_FRAMEBUFFER, bloomFbo[0]);
        glViewport(0, 0, bw, bh);
        gl::fn.UseProgram(progBloomExtract);
        gl::fn.ActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, hdrColorTex);
        gl::fn.Uniform1i(gl::fn.GetUniformLocation(progBloomExtract, "uSceneTex"), 0);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progBloomExtract, "uThreshold"), 1.05f);
        glDrawArrays(GL_TRIANGLES, 0, 6);

        gl::fn.UseProgram(progBloomBlur);
        gl::fn.Uniform1i(gl::fn.GetUniformLocation(progBloomBlur, "uImage"), 0);
        for (int pass = 0; pass < 4; ++pass) {
            int src = pass % 2;
            int dst = 1 - src;
            gl::fn.BindFramebuffer(GL_FRAMEBUFFER, bloomFbo[dst]);
            glBindTexture(GL_TEXTURE_2D, bloomTex[src]);
            if (pass % 2 == 0) gl::fn.Uniform2f(gl::fn.GetUniformLocation(progBloomBlur, "uDirection"), 1.0f / bw, 0.0f);
            else gl::fn.Uniform2f(gl::fn.GetUniformLocation(progBloomBlur, "uDirection"), 0.0f, 1.0f / bh);
            glDrawArrays(GL_TRIANGLES, 0, 6);
        }

        // PASS 4: ACES FILMIC TONEMAPPING + SSAO + BLOOM + OPTICAL POST
        gl::fn.BindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, width, height);
        gl::fn.UseProgram(progPost);
        gl::fn.ActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, hdrColorTex);
        gl::fn.Uniform1i(gl::fn.GetUniformLocation(progPost, "uSceneTex"), 0);
        gl::fn.ActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, bloomTex[0]);
        gl::fn.Uniform1i(gl::fn.GetUniformLocation(progPost, "uBloomTex"), 1);
        gl::fn.ActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, ssaoTex);
        gl::fn.Uniform1i(gl::fn.GetUniformLocation(progPost, "uSsaoTex"), 2);

        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPost, "uExposure"), exposure);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPost, "uBloomStrength"), bloomStr);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPost, "uSsaoStrength"), ssaoStr);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPost, "uTime"), timeSec);
        gl::fn.Uniform1i(gl::fn.GetUniformLocation(progPost, "uVisorMode"), visorMode);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPost, "uDamageFlash"), dmgFlash);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPost, "uSlipWarp"), warpFx);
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
            Vec3 taskCol = redAlert ? Vec3{5.0f * strobe, 0.35f, 0.25f} : Vec3{4.6f, 3.8f, 2.8f};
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
                lights.push_back({(flPos - camWorld).toFloat(), {5.5f, 5.2f, 4.8f}, 55.0f});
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
                               const std::vector<PointLightData>& lights, float surfaceHaze) const {
        gl::fn.UseProgram(progPbr);
        gl::fn.UniformMatrix4fv(gl::fn.GetUniformLocation(progPbr, "uViewProj"), 1, GL_FALSE, viewProj.data());
        gl::fn.UniformMatrix4fv(gl::fn.GetUniformLocation(progPbr, "uLightSpace"), 1, GL_FALSE, lightSpace.data());
        gl::fn.Uniform3f(gl::fn.GetUniformLocation(progPbr, "uCamPos"), 0, 0, 0);
        gl::fn.Uniform3f(gl::fn.GetUniformLocation(progPbr, "uSunDir"), sunDir.x, sunDir.y, sunDir.z);
        gl::fn.Uniform3f(gl::fn.GetUniformLocation(progPbr, "uSunColor"), sunColor.x, sunColor.y, sunColor.z);
        gl::fn.Uniform3f(gl::fn.GetUniformLocation(progPbr, "uPlanetDir"), planetDir.x, planetDir.y, planetDir.z);
        gl::fn.Uniform3f(gl::fn.GetUniformLocation(progPbr, "uPlanetColor"), planetColor.x, planetColor.y, planetColor.z);
        gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPbr, "uSurfaceHaze"), surfaceHaze);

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
                       Vec3 extraEmissive = {0, 0, 0}, float damageAmt = 0.0f, float weldAmt = 0.0f) const {
        for (const auto& part : bundle.parts) {
            Mat4 m = model;
            if (part.animGroup == 1) m = model * Mat4::fromQuat(Quat::fromAxisAngle({1, 0, 0}, centrifugeAng));
            else if (part.animGroup == 2) m = model * Mat4::fromQuat(Quat::fromAxisAngle({1, 0, 0}, -centrifugeAng * 0.85f));

            gl::fn.UniformMatrix4fv(gl::fn.GetUniformLocation(progPbr, "uModel"), 1, GL_FALSE, m.data());
            gl::fn.Uniform3f(gl::fn.GetUniformLocation(progPbr, "uTint"), part.tint.x, part.tint.y, part.tint.z);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPbr, "uRoughnessScale"), part.roughnessScale);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPbr, "uMetallicScale"), part.metallicScale);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPbr, "uNormalStrength"), part.normalStrength);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPbr, "uUVScale"), part.uvScale);
            gl::fn.Uniform1i(gl::fn.GetUniformLocation(progPbr, "uIsInterior"), part.isInterior ? 1 : 0);
            gl::fn.Uniform1i(gl::fn.GetUniformLocation(progPbr, "uIsMfdScreen"), (part.mfdSlot >= 0) ? 1 : 0);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPbr, "uWearAmount"), wear);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPbr, "uDamageAmount"),
                             (part.material == MaterialId::CeramicHull || part.material == MaterialId::DarkComposite) ? damageAmt : 0.0f);
            gl::fn.Uniform1f(gl::fn.GetUniformLocation(progPbr, "uWeldAmount"),
                             (part.material == MaterialId::CeramicHull) ? weldAmt : 0.0f);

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

        // Subtle sunlit drifting volumetric dust motes near asteroid belts & stations!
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
