#include "audio/audio_engine.hpp"
#include "core/math_types.hpp"
#include "graphics/font_2d.hpp"
#include "graphics/gl_loader.hpp"
#include "graphics/renderer.hpp"
#include "sim/player.hpp"
#include "sim/world.hpp"
#include "ui/cockpit_mfd.hpp"
#include "ui/eva_hud.hpp"
#include "ui/tactical_map.hpp"

#include <SDL2/SDL.h>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <string>

using namespace meridian;

static void renderShowcaseFrames(const std::string& outDir, MeridianRenderer& renderer,
                                 Canvas2D& ui2d, CockpitMfdRenderer& mfds,
                                 HudRenderer& hud, TacticalMapUI& tacMap,
                                 World& world, PlayerState& player) {
    std::filesystem::create_directories(outDir);

    auto capture = [&](const std::string& filename, float tSec) {
        mfds.updateAll(ui2d, world, player.pgrid, player.shipPos, player.shipRot,
                       player.shipType, player.hull, player.shield, tSec);
        renderer.renderWorld(world, player, mfds, tSec);
        hud.render(ui2d, world, player, renderer.width, renderer.height, tSec);
        tacMap.render(ui2d, world, player, renderer.width, renderer.height, tSec);
        glFinish();
        std::string fullPath = outDir + "/" + filename;
        if (renderer.saveScreenshotPNG(fullPath)) {
            std::cout << "[Showcase] Saved " << fullPath << " (" << renderer.width << "x" << renderer.height << ")\n";
        } else {
            std::cerr << "[Showcase] Failed to save " << fullPath << "\n";
        }
    };

    // Shot 1: 5-Panel Cockpit approaching Port Vesper & Vespera-II (Matching UI_Concept_02!)
    player.mapOpen = false;
    player.mode = PlayerMode::CockpitFlight;
    player.shipType = ShipArchetype::Calypso;
    world.playerActiveZone = 2;
    player.shipPos = {18.0, 48.0, -245.0};
    player.shipRot = Quat::lookRotation((world.stations[0].pos + Vec3d{0, -65.0, 0} - player.shipPos).normalized().toFloat(), {0, 1, 0});
    player.lookYaw = 0.0f;
    player.lookPitch = -0.06f;
    player.pgrid.coolantTempK = 356.0f;
    player.pgrid.radiatorGlow = 0.35f;
    player.pgrid.airlockBar = 0.0f;
    world.selectedTargetShipId = 2;
    capture("01_cockpit_port_vesper.png", 12.4f);

    // Shot 2: Hero 3/4 Bow View of Corvette + Industrial Freighter + Asteroids + Brimstone Ringed Gas Giant (Concept 01!)
    player.mode = PlayerMode::ExternalOrbit;
    player.shipType = ShipArchetype::Broadsword;
    world.playerActiveZone = 4;
    const Vec3d& z4 = world.zones[3].anchorPos;
    player.shipPos = z4 + Vec3d{-140.0, 26.0, -280.0};
    player.shipRot = Quat::fromEuler(0.06f, 0.85f, -0.10f);
    player.thrustFactor = 0.72f;
    player.pgrid.radiatorGlow = 0.42f;
    // 3/4 forward-starboard hero angle showing sleek tapered nose, turret, UDC-4 collar, and gleaming gold Kapton spheres!
    player.orbitYaw = -2.28f;
    player.orbitPitch = 0.28f;
    player.orbitDist = 39.0f;
    // Frame KHW-54 Boreas freighter & asteroids behind toward Brimstone's banded gas giant disk
    if (!world.ships.empty()) {
        world.ships[0].pos = player.shipPos + Vec3d{62.0, 28.0, -102.0};
        world.ships[0].rot = Quat::fromEuler(0.04f, 0.55f, 0.04f);
        world.ships[0].zoneId = 4;
    }
    int placedAst = 0;
    for (auto& a : world.asteroids) {
        if (a.zoneId == 4) {
            if (placedAst == 0) { a.pos = player.shipPos + Vec3d{-44.0, 22.0, -52.0}; a.radius = 13.0f; placedAst++; }
            else if (placedAst == 1) { a.pos = player.shipPos + Vec3d{48.0, -14.0, -34.0}; a.radius = 9.5f; placedAst++; break; }
        }
    }
    capture("02_exterior_hero_corvette.png", 24.8f);

    // Shot 3: Walkable 1:1 Quilted-Nomex P-Grid Engineering Corridor looking toward Flight Deck! (Matching 02_Concept_PGrid!)
    player.mode = PlayerMode::WalkInterior;
    world.playerActiveZone = 2;
    player.shipPos = {18.0, 48.0, -245.0};
    player.shipRot = Quat::lookRotation((world.stations[0].pos - player.shipPos).normalized().toFloat(), {0, 1, 0});
    player.localPos = {0.0f, -0.06f, 5.55f};
    player.localYaw = 0.0f;
    player.localPitch = -0.04f;
    player.pgrid.airlockBar = 1.01f;
    player.contextPrompt = "[F] TOGGLE SILENT-RUNNING LOUVERS  |  [1-6] FLIP P-GRID BREAKERS";
    capture("03_walkable_pgrid_corridor.png", 31.2f);

    // Shot 4: Zero-G EVA Helmet Visor HUD over Vespera-II's cratered horizon & ship UDC-4 Collar! (Matching UI_Concept_01!)
    player.mode = PlayerMode::ZeroGEVA;
    world.playerActiveZone = 2;
    player.shipType = ShipArchetype::Calypso;
    player.shipPos = {0.0, 42.0, 260.0};
    player.shipRot = Quat::fromEuler(0.06f, 0.55f, -0.08f);
    player.evaPos = player.shipPos + Vec3d{-14.5, 4.5, 16.5};
    player.evaRot = Quat::lookRotation((player.shipPos + Vec3d{-3.0, -4.5, -18.0} - player.evaPos).normalized().toFloat(), {0, 1, 0});
    player.magBootsLocked = true;
    player.contextPrompt = "[F] RE-ENTER UDC-4 AIRLOCK  |  [LMB] ARC-SEALANT HULL WELDER";
    capture("04_eva_helmet_visor.png", 44.0f);

    // Shot 5: Approaching the colossal 14km Cinder-Gate Stabilizer Ring & Ringed Shepherd Moon! (Matching 03_Concept_Cinder_Gate!)
    player.mode = PlayerMode::ExternalOrbit;
    world.playerActiveZone = 6;
    player.shipType = ShipArchetype::Calypso;
    const Vec3d& z6 = world.zones[5].anchorPos;
    player.shipPos = z6 + Vec3d{-140.0, 95.0, -180.0};
    player.shipRot = Quat::lookRotation((world.stations[4].pos - player.shipPos).normalized().toFloat(), {0, 1, 0});
    player.orbitYaw = 0.42f;
    player.orbitPitch = 0.14f;
    player.orbitDist = 38.0f;
    player.thrustFactor = 0.55f;
    capture("05_cinder_gate_stabilizer.png", 58.6f);

    // Shot 6: X4-Style 2.5D Hex-Sector Tactical Command Map & Fleet Order Queue! (Matching UI_Concept_06_v2!)
    player.mode = PlayerMode::CockpitFlight;
    player.mapOpen = true;
    world.playerActiveZone = 2;
    world.selectedMapZoneId = 3;
    world.selectedFleetShipId = 1;
    tacMap.rightPanelTab = 0;
    capture("06_tactical_hex_map.png", 64.0f);

    // Shot 7: Vespera-II Shackleton-4 Surface Outpost, 3km Mass-Driver Launch & Playable ARV-6 Rover! (Concept Art 05!)
    player.mapOpen = false;
    player.mode = PlayerMode::SurfaceRover;
    player.surface.init();
    player.surface.roverPos = {-16.0f, SurfaceState::sampleHeight(-16.0f, 22.0f), 22.0f};
    player.surface.roverYaw = 1.65f;     // Heroic 3/4 front-quarter stance displaying faceted cabin & headlights!
    player.surface.camYawOffset = -2.18f; // Looking past rover toward Shackleton-4 domes, Mass-Driver & ringed gas giant!
    player.surface.camPitch = 0.12f;
    player.surface.chaseCamera = true;
    player.surface.massDriverCycle = 6.9f;
    bool dummyClick = false;
    player.surface.update(0.016f, 0.0f, 0.0f, false, false, 0.0f, 0.0f, world, dummyClick);
    player.contextPrompt = player.surface.contextPrompt;
    capture("07_shackleton4_arv6_rover.png", 72.5f);

    // Shot 8: Walkable Port Vesper Concourse, Drydock Berth 01 Gallery, Mag-Lev Tram, Hydroponics & The Burnout! (Concept Art 12!)
    player.mapOpen = false;
    player.mode = PlayerMode::StationConcourse;
    player.shipType = ShipArchetype::Calypso;
    player.concourse.init();
    player.concourse.walkPos = {-3.8f, 2.35f, 20.5f};
    player.concourse.walkYaw = 0.08f;
    player.concourse.walkPitch = -0.04f;
    player.concourse.tramZ = -1.5f;
    player.concourse.crew[0].hired = true; // Showcase K. Vance hired on active roster!
    player.contextPrompt = "DRYDOCK VIEWING GALLERY — BERTH 01  |  WALK EAST TO THE BURNOUT TO HIRE CREW";
    capture("08_port_vesper_concourse.png", 84.0f);
}

int main(int argc, char** argv) {
    int winW = 1600;
    int winH = 900;
    std::string showcaseDir;

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--width") == 0 && i + 1 < argc) {
            winW = std::atoi(argv[++i]);
        } else if (std::strcmp(argv[i], "--height") == 0 && i + 1 < argc) {
            winH = std::atoi(argv[++i]);
        } else if (std::strcmp(argv[i], "--capture-showcase") == 0 && i + 1 < argc) {
            showcaseDir = argv[++i];
            if (winW == 1600 && winH == 900) { winW = 1920; winH = 1080; }
        }
    }

    if (SDL_Init(SDL_INIT_VIDEO | (showcaseDir.empty() ? SDL_INIT_AUDIO : 0)) != 0) {
        std::cerr << "[SDL] Init failed: " << SDL_GetError() << "\n";
        return 1;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);

    Uint32 flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | (showcaseDir.empty() ? SDL_WINDOW_SHOWN : SDL_WINDOW_HIDDEN);
    SDL_Window* window = SDL_CreateWindow(
        "PROJECT MERIDIAN — Cinder Reach (S-14) [Pure C++20 PBR Engine]",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, winW, winH, flags
    );
    if (!window) {
        std::cerr << "[SDL] Window creation failed: " << SDL_GetError() << "\n";
        SDL_Quit();
        return 1;
    }

    SDL_GLContext glCtx = SDL_GL_CreateContext(window);
    if (!glCtx) {
        std::cerr << "[GL] Context creation failed: " << SDL_GetError() << "\n";
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    SDL_GL_SetSwapInterval(1);

    if (!gl::loadAll()) {
        std::cerr << "[GL] Failed loading OpenGL 3.3+ functions.\n";
        SDL_GL_DeleteContext(glCtx);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    std::cout << "==============================================================\n";
    std::cout << "  PROJECT MERIDIAN — Pure C++20 NASA-Punk Space Simulation\n";
    std::cout << "  GPU: " << reinterpret_cast<const char*>(glGetString(GL_RENDERER)) << "\n";
    std::cout << "  GL:  " << reinterpret_cast<const char*>(glGetString(GL_VERSION)) << "\n";
    std::cout << "==============================================================\n";

    World world;
    world.initCinderReach();

    PlayerState player;
    player.initSubsystems();
    player.shipPos = {18.0, 48.0, -245.0};
    player.shipRot = Quat::lookRotation((world.stations[0].pos - player.shipPos).normalized().toFloat(), {0, 1, 0});

    MeridianRenderer renderer;
    renderer.init(winW, winH);

    Canvas2D ui2d;
    ui2d.init();

    CockpitMfdRenderer mfds;
    mfds.init();

    HudRenderer hud;
    TacticalMapUI tacMap;

    // Headless 1080p showcase verification mode (all 8 canonical scenes!)
    if (!showcaseDir.empty()) {
        renderShowcaseFrames(showcaseDir, renderer, ui2d, mfds, hud, tacMap, world, player);
        SDL_GL_DeleteContext(glCtx);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 0;
    }

    AudioEngine audio;
    audio.init();

    bool running = true;
    bool mouseCaptured = true;
    SDL_SetRelativeMouseMode(SDL_TRUE);
    Uint64 prevCounter = SDL_GetPerformanceCounter();
    double freq = static_cast<double>(SDL_GetPerformanceFrequency());
    int shotCounter = 1;

    while (running) {
        Uint64 now = SDL_GetPerformanceCounter();
        float dt = clamp(static_cast<float>((now - prevCounter) / freq), 0.001f, 0.05f);
        prevCounter = now;

        PlayerState::ControlInput input{};
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) {
                running = false;
            } else if (ev.type == SDL_WINDOWEVENT && ev.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                renderer.resize(ev.window.data1, ev.window.data2);
            } else if (ev.type == SDL_MOUSEMOTION && mouseCaptured && !player.mapOpen) {
                input.mouseDX += static_cast<float>(ev.motion.xrel);
                input.mouseDY += static_cast<float>(ev.motion.yrel);
            } else if (ev.type == SDL_MOUSEWHEEL) {
                if (player.mode == PlayerMode::ExternalOrbit) {
                    player.orbitDist = clamp(player.orbitDist - ev.wheel.y * 3.5f, 16.0f, 160.0f);
                }
            } else if (ev.type == SDL_MOUSEBUTTONDOWN && ev.button.button == SDL_BUTTON_LEFT) {
                if (player.mapOpen) {
                    if (tacMap.handleClick(static_cast<float>(ev.button.x), static_cast<float>(ev.button.y), world, player)) {
                        audio.triggerSwitchClick();
                    }
                    if (!player.mapOpen) {
                        mouseCaptured = true;
                        SDL_SetRelativeMouseMode(SDL_TRUE);
                    }
                } else if (!mouseCaptured) {
                    mouseCaptured = true;
                    SDL_SetRelativeMouseMode(SDL_TRUE);
                }
            } else if (ev.type == SDL_KEYDOWN && !ev.key.repeat) {
                SDL_Keycode k = ev.key.keysym.sym;
                if (k == SDLK_ESCAPE) {
                    if (player.mapOpen) {
                        player.mapOpen = false;
                        mouseCaptured = true;
                        SDL_SetRelativeMouseMode(SDL_TRUE);
                    } else if (mouseCaptured) {
                        mouseCaptured = false;
                        SDL_SetRelativeMouseMode(SDL_FALSE);
                    } else {
                        running = false;
                    }
                } else if (k == SDLK_m) {
                    player.mapOpen = !player.mapOpen;
                    mouseCaptured = !player.mapOpen;
                    SDL_SetRelativeMouseMode(mouseCaptured ? SDL_TRUE : SDL_FALSE);
                    audio.triggerSwitchClick();
                } else if (k == SDLK_v && !player.mapOpen) {
                    if (player.mode == PlayerMode::SurfaceRover) {
                        player.surface.chaseCamera = !player.surface.chaseCamera;
                    } else {
                        player.mode = (player.mode == PlayerMode::CockpitFlight) ? PlayerMode::ExternalOrbit : PlayerMode::CockpitFlight;
                    }
                    audio.triggerSwitchClick();
                } else if (k == SDLK_y && !player.mapOpen) {
                    player.toggleStandUpOrSit();
                    audio.triggerSwitchClick();
                } else if (k == SDLK_l && !player.mapOpen) {
                    player.toggleSurfaceLanding(world);
                    audio.triggerSwitchClick();
                } else if (k == SDLK_u && !player.mapOpen) {
                    player.toggleStationConcourse(world);
                    audio.triggerSwitchClick();
                } else if (k == SDLK_c && !player.mapOpen) {
                    player.ifcsCoupled = !player.ifcsCoupled;
                    world.pushComms("IFCS FLIGHT", player.ifcsCoupled ? "Coupled IFCS velocity stabilization ENGAGED." : "Pure 6-DOF Newtonian DECOUPLED mode active.", {0.35f, 0.85f, 0.96f});
                    audio.triggerSwitchClick();
                } else if (k == SDLK_r && !player.mapOpen) {
                    if (player.pgrid.emcon == EmconPreset::FullBurn) player.pgrid.applyPreset(EmconPreset::LowObservable);
                    else if (player.pgrid.emcon == EmconPreset::LowObservable) player.pgrid.applyPreset(EmconPreset::SilentRunning);
                    else player.pgrid.applyPreset(EmconPreset::FullBurn);
                    world.pushComms("P-GRID EMCON", player.pgrid.radiatorLouversOpen ? "Radiator louvers OPEN." : "SILENT RUNNING: Louvers sealed, dumping heat to internal sinks.", {0.98f, 0.70f, 0.20f});
                    audio.triggerSwitchClick();
                } else if (k == SDLK_g && !player.mapOpen) {
                    player.pgrid.gravPlatingActive = !player.pgrid.gravPlatingActive;
                    player.pgrid.breakers[4].closed = player.pgrid.gravPlatingActive;
                    world.pushComms("DECK GRAV", player.pgrid.gravPlatingActive ? "Localized P-Grid Grav-Plating 1.00G ONLINE." : "Deck Grav-Plating OFFLINE (0.00G).", {0.98f, 0.68f, 0.22f});
                    audio.triggerSwitchClick();
                } else if (k == SDLK_t && !player.mapOpen) {
                    // Cycle target lock
                    int nextId = -1;
                    for (const auto& s : world.ships) {
                        if (!s.softDead && s.id > world.selectedTargetShipId) { nextId = s.id; break; }
                    }
                    if (nextId < 0 && !world.ships.empty()) nextId = world.ships[0].id;
                    world.selectedTargetShipId = nextId;
                    audio.triggerSwitchClick();
                } else if (k == SDLK_b && !player.mapOpen) {
                    const Station* nearSt = world.findNearestStation(player.shipPos, 720.0);
                    if (player.dockedAtStation) {
                        player.dockedAtStation = false;
                        player.dockedStationId = -1;
                        world.pushComms("DOCKING ATC", "UDC-4 clamps released. Clear of docking ring.", {0.96f, 0.72f, 0.24f});
                        audio.triggerSwitchClick();
                    } else if (nearSt) {
                        player.dockedAtStation = true;
                        player.dockedStationId = nearSt->id;
                        player.shipVel = {0, 0, 0};
                        player.hull = getShipSpec(player.shipType).maxHull;
                        world.pushComms(nearSt->name + " ATC", "Hard-docked on UDC-4 collar. Press [M] -> MARKET to trade or SHIPYARD to switch hulls.", {0.34f, 0.92f, 0.56f});
                        audio.triggerSwitchClick();
                    }
                } else if (k == SDLK_f && !player.mapOpen) {
                    input.interact = true;
                } else if (k == SDLK_LEFTBRACKET) {
                    world.setaMultiplier = std::max(1.0f, world.setaMultiplier - 1.0f);
                } else if (k == SDLK_RIGHTBRACKET) {
                    world.setaMultiplier = std::min(10.0f, world.setaMultiplier + 1.0f);
                } else if (k == SDLK_F1) {
                    player.helpOpen = !player.helpOpen;
                } else if (k == SDLK_F12) {
                    char path[128];
                    std::snprintf(path, sizeof(path), "meridian_shot_%03d.png", shotCounter++);
                    if (renderer.saveScreenshotPNG(path)) {
                        world.pushComms("OPTICAL CAM", std::string("Captured frame: ") + path, {0.38f, 0.88f, 0.96f});
                    }
                } else if (k >= SDLK_1 && k <= SDLK_6 && !player.mapOpen) {
                    int idx = static_cast<int>(k - SDLK_1);
                    if (player.mode == PlayerMode::WalkInterior) {
                        player.pgrid.breakers[idx].closed = !player.pgrid.breakers[idx].closed;
                        if (idx == 4) player.pgrid.gravPlatingActive = player.pgrid.breakers[4].closed;
                        audio.triggerSwitchClick();
                    } else {
                        // Power triangle quick presets in cockpit (1=Balanced, 2=Drive, 3=Weapons, 4=Shields)
                        if (idx == 0) player.pgrid.setPowerBias(0.34f, 0.33f, 0.33f);
                        else if (idx == 1) player.pgrid.setPowerBias(0.66f, 0.17f, 0.17f);
                        else if (idx == 2) player.pgrid.setPowerBias(0.18f, 0.64f, 0.18f);
                        else if (idx == 3) player.pgrid.setPowerBias(0.18f, 0.18f, 0.64f);
                        audio.triggerSwitchClick();
                    }
                }
            }
        }

        // Continuous keyboard & mouse button polling
        const Uint8* keys = SDL_GetKeyboardState(nullptr);
        if (!player.mapOpen) {
            if (keys[SDL_SCANCODE_W]) input.moveForward += 1.0f;
            if (keys[SDL_SCANCODE_S]) input.moveForward -= 1.0f;
            if (keys[SDL_SCANCODE_D]) input.moveRight += 1.0f;
            if (keys[SDL_SCANCODE_A]) input.moveRight -= 1.0f;
            if (keys[SDL_SCANCODE_SPACE]) input.moveUp += 1.0f;
            if (keys[SDL_SCANCODE_LCTRL]) input.moveUp -= 1.0f;
            if (keys[SDL_SCANCODE_Q]) input.roll += 1.0f;
            if (keys[SDL_SCANCODE_E]) input.roll -= 1.0f;
            input.boost = keys[SDL_SCANCODE_LSHIFT] != 0;

            Uint32 mState = SDL_GetMouseState(nullptr, nullptr);
            input.firePrimary = (mState & SDL_BUTTON(SDL_BUTTON_LEFT)) != 0;
            input.fireMining = (mState & SDL_BUTTON(SDL_BUTTON_RIGHT)) != 0;
        }

        bool fired = false, rcs = false, clicked = false;
        player.update(dt, input, world, fired, rcs, clicked);

        float playerDmg = 0.0f;
        world.update(dt, player.shipPos, player.shipVel, playerDmg);
        player.applyDamage(playerDmg);

        // Update procedural Sim-Tactile audio parameters
        audio.thrustLevel.store(player.thrustFactor);
        audio.isEvaVacuum.store(player.mode == PlayerMode::ZeroGEVA ? 1 : 0);
        audio.redAlert.store(player.pgrid.emergencyRedAlert ? 1 : 0);
        if (fired) audio.triggerWeapon();
        if (rcs) audio.triggerRcs();
        if (clicked) audio.triggerSwitchClick();

        float tSec = static_cast<float>(world.simTime);
        mfds.updateAll(ui2d, world, player.pgrid, player.shipPos, player.shipRot,
                       player.shipType, player.hull, player.shield, tSec);
        renderer.renderWorld(world, player, mfds, tSec);
        hud.render(ui2d, world, player, renderer.width, renderer.height, tSec);
        tacMap.render(ui2d, world, player, renderer.width, renderer.height, tSec);

        SDL_GL_SwapWindow(window);
    }

    audio.shutdown();
    SDL_GL_DeleteContext(glCtx);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
