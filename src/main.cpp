#include "audio/audio_engine.hpp"
#include "core/math_types.hpp"
#include "graphics/font_2d.hpp"
#include "graphics/gl_loader.hpp"
#include "graphics/renderer.hpp"
#include "sim/player.hpp"
#include "sim/save_load.hpp"
#include "sim/world.hpp"
#include "ui/cockpit_mfd.hpp"
#include "ui/eva_hud.hpp"
#include "ui/main_menu.hpp"
#include "ui/mslate_ui.hpp"
#include "ui/npc_studio_ui.hpp"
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
                                 MainMenuUI& mainMenu, MSlateUI& mSlate,
                                 NpcStudioUI& npcStudio,
                                 World& world, PlayerState& player) {
    std::filesystem::create_directories(outDir);

    auto capture = [&](const std::string& filename, float tSec) {
        mfds.updateAll(ui2d, world, player.pgrid, player.shipPos, player.shipRot,
                       player.shipType, player.hull, player.shield, tSec);
        renderer.renderWorld(world, player, mfds, tSec);
        hud.render(ui2d, world, player, renderer.width, renderer.height, tSec);
        tacMap.render(ui2d, world, player, renderer.width, renderer.height, tSec);
        mSlate.render(ui2d, world, player, renderer.width, renderer.height);
        npcStudio.render(ui2d, renderer.npcCreator, player, renderer.width, renderer.height);
        mainMenu.render(ui2d, world, player, renderer.width, renderer.height, tSec);
        glFinish();
        std::string fullPath = outDir + "/" + filename;
        if (renderer.saveScreenshotPNG(fullPath)) {
            std::cout << "[Showcase] Saved " << fullPath << " (" << renderer.width << "x" << renderer.height << ")\n";
        } else {
            std::cerr << "[Showcase] Failed to save " << fullPath << "\n";
        }
    };

    // Shot 1: 5-Panel Cockpit approaching Port Vesper & Vespera-II
    player.mainMenuOpen = false;
    player.mapOpen = false;
    player.loadout.mSlateOpen = false;
    player.mode = PlayerMode::CockpitFlight;
    player.shipType = ShipArchetype::Calypso;
    world.hydrateSystem(14);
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

    // Shot 2: Hero 3/4 Bow View of ALO-62 Broadsword Corvette over Brimstone's Rings
    player.mode = PlayerMode::ExternalOrbit;
    player.shipType = ShipArchetype::Broadsword;
    world.playerActiveZone = 4;
    const Vec3d& z4 = world.zones[3].anchorPos;
    player.shipPos = z4 + Vec3d{-140.0, 26.0, -280.0};
    player.shipRot = Quat::fromEuler(0.06f, 0.85f, -0.10f);
    player.thrustFactor = 0.72f;
    player.pgrid.radiatorGlow = 0.42f;
    player.orbitYaw = -2.28f;
    player.orbitPitch = 0.28f;
    player.orbitDist = 50.0f;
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

    // Shot 3: Walkable 1:1 Quilted-Nomex P-Grid Engineering Corridor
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

    // Shot 4: Zero-G EVA Helmet Visor HUD over Vespera-II & UDC-4 Collar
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

    // Shot 5: 14km Cinder-Gate Stabilizer Ring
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

    // Shot 6: Local 2.5D Hex-Sector Tactical Command Map
    player.mode = PlayerMode::CockpitFlight;
    player.mapOpen = true;
    tacMap.galaxyMapMode = false;
    world.playerActiveZone = 2;
    world.selectedMapZoneId = 3;
    world.selectedFleetShipId = 1;
    tacMap.rightPanelTab = 0;
    capture("06_tactical_hex_map.png", 64.0f);

    // Shot 7: Vespera-II Shackleton-4 Surface Outpost, 3km Mass-Driver & ARV-6 Rover
    player.mapOpen = false;
    player.mode = PlayerMode::SurfaceRover;
    player.surface.init(PlanetaryBiome::AirlessRegolith, "VESPERA-II (SHACKLETON-4)");
    player.surface.roverPos = {-16.0f, SurfaceState::sampleHeight(-16.0f, 22.0f), 22.0f};
    player.surface.roverYaw = 1.65f;
    player.surface.camYawOffset = -2.18f;
    player.surface.camPitch = 0.12f;
    player.surface.chaseCamera = true;
    player.surface.massDriverCycle = 6.9f;
    bool dummyClick = false;
    player.surface.update(0.016f, 0.0f, 0.0f, false, false, 0.0f, 0.0f, world, dummyClick);
    player.contextPrompt = player.surface.contextPrompt;
    capture("07_shackleton4_arv6_rover.png", 72.5f);

    // Shot 8: Walkable Port Vesper Concourse, Drydock Gallery, Mag-Lev Tram & The Burnout
    player.mapOpen = false;
    player.mode = PlayerMode::StationConcourse;
    player.shipType = ShipArchetype::Calypso;
    player.concourse.init();
    player.concourse.walkPos = {-3.8f, 2.35f, 20.5f};
    player.concourse.walkYaw = 0.08f;
    player.concourse.walkPitch = -0.04f;
    player.concourse.tramZ = -1.5f;
    player.concourse.crew[0].hired = true;
    player.contextPrompt = "DRYDOCK VIEWING GALLERY — BERTH 01  |  WALK EAST TO THE BURNOUT TO HIRE CREW";
    capture("08_port_vesper_concourse.png", 84.0f);

    // Shot 9: Interactive Title Screen & All 8 World-Shaping Sandbox Game Starts over live 3D Cinder Reach!
    player.mode = PlayerMode::ExternalOrbit;
    player.shipType = ShipArchetype::Broadsword;
    world.hydrateSystem(14);
    player.shipPos = {18.0, 48.0, -245.0};
    player.shipRot = Quat::fromEuler(0.05f, -0.45f, -0.04f);
    player.orbitYaw = -2.2f;
    player.orbitPitch = 0.22f;
    player.orbitDist = 42.0f;
    player.mainMenuOpen = true;
    mainMenu.selectedStartIdx = 0;
    capture("09_main_menu_8_starts.png", 92.0f);

    // Shot 10: Complete 36-System Galactic Star-Chart & 15-Module Empire Station Builder!
    player.mainMenuOpen = false;
    player.mapOpen = true;
    tacMap.galaxyMapMode = true;
    tacMap.rightPanelTab = 3; // EMPIRE STATION BUILDER
    world.playerCredits = 950000;
    world.galaxy.selectedGalaxySysId = 18; // Meridian Drift (Prime Player-Claimable Sector)
    capture("10_galactic_atlas_36_systems.png", 98.0f);

    // Shot 11: M-Slate Wrist Terminal — MOD-18 Deterministic Ship Modding Bench & Kestrel Core Sanitization!
    player.mapOpen = false;
    player.loadout.mSlateOpen = true;
    player.loadout.mSlateTab = 1; // MOD-18 BENCH
    world.playerCargo[static_cast<int>(CommodityId::KestrelCoreUnscrubbed)] = 2;
    world.playerCargo[static_cast<int>(CommodityId::ModSupercondSpools)] = 3;
    world.playerCargo[static_cast<int>(CommodityId::ModHeliosFoil)] = 3;
    world.playerCargo[static_cast<int>(CommodityId::ModKestrelAlloy)] = 3;
    world.empire.installedRefits[2] = true;
    world.empire.installedRefits[6] = true;
    capture("11_mslate_mod18_bench.png", 104.0f);

    // Shot 12: Kestrel Deadzone (S-36 Omega-Core) — ALO-380 Vanguard XL Siege Destroyer vs K-09 Monolith & KH-1 Hive!
    player.loadout.mSlateOpen = false;
    player.mode = PlayerMode::ExternalOrbit;
    world.hydrateSystem(36); // S-36 Omega-Core!
    player.switchShip(ShipArchetype::Vanguard, &world.empire);
    player.shipPos = {-90.0, 28.0, -340.0};
    player.shipRot = Quat::fromEuler(0.04f, -0.22f, -0.06f);
    // orbitYaw=+0.62 places camera aft-starboard (+X,+Z) looking straight toward -X,-Z!
    player.orbitYaw = 0.62f;
    player.orbitPitch = 0.22f;
    player.orbitDist = 178.0f;
    player.pgrid.radiatorGlow = 0.62f;
    if (!world.stations.empty()) {
        world.stations[0].pos = player.shipPos + Vec3d{-360.0, 95.0, -820.0};
        world.stations[0].rot = Quat::fromEuler(0.30f, 0.52f, 0.18f);
    }
    for (auto& sh : world.ships) {
        if (sh.archetype == ShipArchetype::Monolith) {
            sh.pos = player.shipPos + Vec3d{-110.0, 38.0, -490.0};
            sh.rot = Quat::fromEuler(0.08f, -2.55f, 0.12f);
        }
    }
    capture("12_deadzone_capital_battle.png", 118.0f);

    // Shot 13: Interactive 3D NPC Renderer Creator Studio — Hero Portrait (K. Vance, SSS Skin, Aniso Hair, Jacket)
    player.mainMenuOpen = false;
    player.mapOpen = false;
    player.loadout.mSlateOpen = false;
    player.mode = PlayerMode::NpcStudio;
    renderer.npcCreator.loadStudioPreset(0); // K. Vance (Chief Engineer)
    player.studioYaw = 0.22f;
    player.studioPitch = 0.04f;
    player.studioDist = 1.48f;
    player.studioTargetY = 1.38f;
    capture("13_npc_studio_portrait.png", 124.0f);

    // Shot 14: Interactive 3D NPC Studio — Clear Polycarbonate Bubble Helmet (A. Reyes face visible through Fresnel visor!)
    renderer.npcCreator.loadStudioPreset(4); // A. Reyes (Apollo-9 EVA Specialist with Clear Bubble Visor)
    player.studioYaw = -0.20f;
    player.studioPitch = 0.03f;
    player.studioDist = 1.45f;
    player.studioTargetY = 1.40f;
    capture("14_npc_studio_clear_visor.png", 130.0f);

    // Shot 15: Port Vesper Concourse / The Burnout Close-Up — Multi-NPC Cast Facing Camera!
    player.mode = PlayerMode::StationConcourse;
    world.hydrateSystem(14);
    player.shipType = ShipArchetype::Calypso;
    player.concourse.init();
    player.concourse.tramZ = -14.0f;
    player.concourse.crew[0].hired = true;
    // Stand in front of K. Vance (5.2, 0, 11.5) & M. Orlov (5.1, 0, 8.6) both facing outward (-X) toward the player!
    player.concourse.walkPos = {2.45f, 1.56f, 10.6f};
    player.concourse.walkYaw = -1.38f;
    player.concourse.walkPitch = -0.04f;
    player.contextPrompt = "K. VANCE & M. ORLOV // THE BURNOUT CREW  |  [F] HIRE  |  [N] NPC CREATOR";
    capture("15_npc_concourse_closeup.png", 136.0f);

    // Shot 16: NPC Studio Macro Face — K. Vance (SDF-sculpted skull, eyelids, wet corneas, strand brows & lashes)
    player.contextPrompt.clear();
    player.mode = PlayerMode::NpcStudio;
    renderer.npcCreator.loadStudioPreset(0);
    player.studioYaw = 0.30f;
    player.studioPitch = 0.02f;
    player.studioDist = 0.70f;
    player.studioTargetY = 1.64f;
    capture("16_npc_macro_face_vance.png", 142.0f);

    // Shot 17: NPC Studio Macro Face — S. Chen (slender build, tied bun, clean-shaven)
    renderer.npcCreator.loadStudioPreset(2);
    player.studioYaw = -0.34f;
    player.studioPitch = 0.02f;
    player.studioDist = 0.72f;
    player.studioTargetY = 1.60f;
    capture("17_npc_macro_face_chen.png", 148.0f);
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
        "PROJECT MERIDIAN — Complete Edition (36 Systems | 38 Ships | Pure C++20)",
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

    std::cout << "====================================================================\n";
    std::cout << "  PROJECT MERIDIAN — Complete Pure C++20 NASA-Punk Space Simulation\n";
    std::cout << "  36 Star Systems | 38 Ships (XS-XXL) | 5 Biomes | 6 Plotlines\n";
    std::cout << "  GPU: " << reinterpret_cast<const char*>(glGetString(GL_RENDERER)) << "\n";
    std::cout << "  GL:  " << reinterpret_cast<const char*>(glGetString(GL_VERSION)) << "\n";
    std::cout << "====================================================================\n";

    World world;
    world.initNewCampaign(GameStartId::IndependentSpacer, 1.0f);

    PlayerState player;
    player.initSubsystems();
    player.mode = PlayerMode::ExternalOrbit;
    player.shipType = ShipArchetype::Broadsword;
    player.shipPos = {18.0, 48.0, -245.0};
    player.shipRot = Quat::lookRotation((world.stations[0].pos - player.shipPos).normalized().toFloat(), {0, 1, 0});
    player.mainMenuOpen = true;

    MeridianRenderer renderer;
    renderer.init(winW, winH);

    Canvas2D ui2d;
    ui2d.init();

    CockpitMfdRenderer mfds;
    mfds.init();

    HudRenderer hud;
    TacticalMapUI tacMap;
    MainMenuUI mainMenu;
    MSlateUI mSlate;
    NpcStudioUI npcStudio;

    // Headless 1080p full-game showcase verification mode (15 frames including NPC Studio & Close-Up!)
    if (!showcaseDir.empty()) {
        renderShowcaseFrames(showcaseDir, renderer, ui2d, mfds, hud, tacMap, mainMenu, mSlate, npcStudio, world, player);
        SDL_GL_DeleteContext(glCtx);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 0;
    }

    AudioEngine audio;
    audio.init();

    bool running = true;
    bool mouseCaptured = false;
    SDL_SetRelativeMouseMode(SDL_FALSE);
    Uint64 prevCounter = SDL_GetPerformanceCounter();
    double freq = static_cast<double>(SDL_GetPerformanceFrequency());
    int shotCounter = 1;

    auto syncMouseCapture = [&]() {
        bool needCursor = player.anyOverlayOpen() || (player.mode == PlayerMode::NpcStudio);
        mouseCaptured = !needCursor;
        SDL_SetRelativeMouseMode(mouseCaptured ? SDL_TRUE : SDL_FALSE);
    };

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
            } else if (ev.type == SDL_MOUSEMOTION) {
                if (player.mode == PlayerMode::NpcStudio && !player.anyOverlayOpen()) {
                    if (ev.motion.state & SDL_BUTTON_RMASK) {
                        player.studioYaw -= static_cast<float>(ev.motion.xrel) * 0.008f;
                        player.studioPitch = clamp(player.studioPitch + static_cast<float>(ev.motion.yrel) * 0.005f, -0.35f, 0.45f);
                    }
                } else if (mouseCaptured && !player.anyOverlayOpen()) {
                    input.mouseDX += static_cast<float>(ev.motion.xrel);
                    input.mouseDY += static_cast<float>(ev.motion.yrel);
                }
            } else if (ev.type == SDL_MOUSEWHEEL) {
                if (player.mode == PlayerMode::ExternalOrbit && !player.anyOverlayOpen()) {
                    player.orbitDist = clamp(player.orbitDist - ev.wheel.y * 5.0f, 16.0f, 380.0f);
                } else if (player.mode == PlayerMode::NpcStudio && !player.anyOverlayOpen()) {
                    player.studioDist = clamp(player.studioDist - ev.wheel.y * 0.16f, 0.62f, 3.30f);
                    player.studioTargetY = lerp(1.62f, 0.94f, clamp((player.studioDist - 0.65f) / 2.2f, 0.0f, 1.0f));
                }
            } else if (ev.type == SDL_MOUSEBUTTONDOWN && ev.button.button == SDL_BUTTON_LEFT) {
                float mx = static_cast<float>(ev.button.x);
                float my = static_cast<float>(ev.button.y);
                if (player.mainMenuOpen) {
                    if (mainMenu.handleClick(mx, my, world, player)) {
                        audio.triggerSwitchClick();
                        syncMouseCapture();
                    }
                } else if (player.loadout.mSlateOpen) {
                    if (mSlate.handleClick(mx, my, world, player)) audio.triggerSwitchClick();
                } else if (player.mapOpen) {
                    if (tacMap.handleClick(mx, my, world, player)) {
                        audio.triggerSwitchClick();
                        syncMouseCapture();
                    }
                } else if (player.mode == PlayerMode::NpcStudio) {
                    if (npcStudio.handleClick(mx, my, renderer.npcCreator, player, world)) {
                        audio.triggerSwitchClick();
                        syncMouseCapture();
                    }
                } else if (!mouseCaptured) {
                    mouseCaptured = true;
                    SDL_SetRelativeMouseMode(SDL_TRUE);
                }
            } else if (ev.type == SDL_KEYDOWN && !ev.key.repeat) {
                SDL_Keycode k = ev.key.keysym.sym;
                if (player.mainMenuOpen) {
                    if (k == SDLK_RETURN || k == SDLK_KP_ENTER) {
                        player.applyGameStart(world, static_cast<GameStartId>(mainMenu.selectedStartIdx), mainMenu.kestrelMultiplier());
                        audio.triggerSwitchClick();
                        syncMouseCapture();
                    } else if (k == SDLK_F9 && SaveLoadManager::hasSave(1)) {
                        if (SaveLoadManager::loadGame(world, player, 1)) {
                            player.mainMenuOpen = false;
                            audio.triggerSwitchClick();
                            syncMouseCapture();
                        }
                    } else if (k == SDLK_UP) {
                        mainMenu.selectedStartIdx = (mainMenu.selectedStartIdx + 7) % 8;
                    } else if (k == SDLK_DOWN) {
                        mainMenu.selectedStartIdx = (mainMenu.selectedStartIdx + 1) % 8;
                    } else if (k == SDLK_ESCAPE) {
                        running = false;
                    }
                    continue;
                }

                if (k == SDLK_ESCAPE) {
                    if (player.loadout.mSlateOpen) { player.loadout.mSlateOpen = false; syncMouseCapture(); }
                    else if (player.mapOpen) { player.mapOpen = false; syncMouseCapture(); }
                    else if (player.helpOpen) { player.helpOpen = false; syncMouseCapture(); }
                    else if (player.mode == PlayerMode::NpcStudio) { player.toggleNpcStudio(world); syncMouseCapture(); }
                    else { player.mainMenuOpen = true; syncMouseCapture(); }
                } else if (k == SDLK_m) {
                    player.loadout.mSlateOpen = false;
                    player.mapOpen = !player.mapOpen;
                    syncMouseCapture();
                    audio.triggerSwitchClick();
                } else if (k == SDLK_i) {
                    player.mapOpen = false;
                    player.loadout.mSlateOpen = !player.loadout.mSlateOpen;
                    syncMouseCapture();
                    audio.triggerSwitchClick();
                } else if (k == SDLK_n && !player.anyOverlayOpen()) {
                    player.toggleNpcStudio(world);
                    syncMouseCapture();
                    audio.triggerSwitchClick();
                } else if (k == SDLK_F5) {
                    if (SaveLoadManager::saveGame(world, player, 1)) {
                        world.pushComms("MERIDIAN OS", "Quick-Saved Charter to Slot 1!", {0.34f, 0.94f, 0.58f});
                        audio.triggerSwitchClick();
                    }
                } else if (k == SDLK_F9) {
                    if (SaveLoadManager::loadGame(world, player, 1)) {
                        audio.triggerSwitchClick();
                        syncMouseCapture();
                    }
                } else if (k == SDLK_v && !player.anyOverlayOpen()) {
                    if (player.mode == PlayerMode::SurfaceRover) player.surface.chaseCamera = !player.surface.chaseCamera;
                    else player.mode = (player.mode == PlayerMode::CockpitFlight) ? PlayerMode::ExternalOrbit : PlayerMode::CockpitFlight;
                    audio.triggerSwitchClick();
                } else if (k == SDLK_y && !player.anyOverlayOpen()) {
                    player.toggleStandUpOrSit();
                    syncMouseCapture();
                    audio.triggerSwitchClick();
                } else if (k == SDLK_l && !player.anyOverlayOpen()) {
                    player.toggleSurfaceLanding(world);
                    syncMouseCapture();
                    audio.triggerSwitchClick();
                } else if (k == SDLK_u && !player.anyOverlayOpen()) {
                    player.toggleStationConcourse(world);
                    syncMouseCapture();
                    audio.triggerSwitchClick();
                } else if (k == SDLK_p && !player.anyOverlayOpen()) {
                    player.triggerActivePing(world);
                    audio.triggerSwitchClick();
                } else if (k == SDLK_j && !player.anyOverlayOpen()) {
                    player.triggerSynapseSever(world);
                    audio.triggerSwitchClick();
                } else if (k == SDLK_x && !player.anyOverlayOpen()) {
                    player.deployDecoy(world);
                    audio.triggerSwitchClick();
                } else if (k == SDLK_g && !player.anyOverlayOpen()) {
                    if (player.mode == PlayerMode::WalkInterior) {
                        player.pgrid.gravPlatingActive = !player.pgrid.gravPlatingActive;
                        player.pgrid.breakers[4].closed = player.pgrid.gravPlatingActive;
                        world.pushComms("DECK GRAV", player.pgrid.gravPlatingActive ? "Localized Deck Grav-Plating 1.00G ONLINE." : "Deck Grav-Plating OFFLINE (0.00G).", {0.98f, 0.68f, 0.22f});
                    } else {
                        player.triggerGravimetricPing(world);
                    }
                    audio.triggerSwitchClick();
                } else if (k == SDLK_c && !player.anyOverlayOpen()) {
                    player.ifcsCoupled = !player.ifcsCoupled;
                    world.pushComms("IFCS FLIGHT", player.ifcsCoupled ? "Coupled IFCS velocity stabilization ENGAGED." : "Pure 6-DOF Newtonian DECOUPLED mode active.", {0.35f, 0.85f, 0.96f});
                    audio.triggerSwitchClick();
                } else if (k == SDLK_r && !player.anyOverlayOpen()) {
                    if (player.pgrid.emcon == EmconPreset::FullBurn) player.pgrid.applyPreset(EmconPreset::LowObservable);
                    else if (player.pgrid.emcon == EmconPreset::LowObservable) player.pgrid.applyPreset(EmconPreset::SilentRunning);
                    else player.pgrid.applyPreset(EmconPreset::FullBurn);
                    world.pushComms("P-GRID EMCON", player.pgrid.radiatorLouversOpen ? "Radiator louvers OPEN." : "SILENT RUNNING: Louvers sealed, dumping heat to internal sinks.", {0.98f, 0.70f, 0.20f});
                    audio.triggerSwitchClick();
                } else if (k == SDLK_t && !player.anyOverlayOpen()) {
                    int nextId = -1;
                    for (const auto& s : world.ships) {
                        if (!s.softDead && s.id > world.selectedTargetShipId) { nextId = s.id; break; }
                    }
                    if (nextId < 0 && !world.ships.empty()) nextId = world.ships[0].id;
                    world.selectedTargetShipId = nextId;
                    audio.triggerSwitchClick();
                } else if (k == SDLK_b && !player.anyOverlayOpen()) {
                    const Station* nearSt = world.findNearestStation(player.shipPos, 780.0);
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
                        player.ew.chaffFlares = 16;
                        world.pushComms(nearSt->name + " ATC", "Hard-docked on UDC-4 collar. Countermeasures & hull serviced! [M] Market/Shipyard/Empire | [U] Concourse.", {0.34f, 0.92f, 0.56f});
                        audio.triggerSwitchClick();
                    }
                } else if (k == SDLK_f && !player.anyOverlayOpen()) {
                    input.interact = true;
                } else if (k == SDLK_o && !player.anyOverlayOpen()) {
                    player.pgrid.reactorOutputPct = (player.pgrid.reactorOutputPct > 110.0f) ? 100.0f : 130.0f;
                    world.pushComms("P-GRID REACTOR", player.pgrid.reactorOutputPct > 110.0f
                                    ? "OVERDRIVE ENGAGED (130%): Thrust & weapon recharge boosted — heat rising!"
                                    : "Reactor output normalized to 100%.", {0.98f, 0.62f, 0.16f});
                    audio.triggerSwitchClick();
                } else if (k == SDLK_k && !player.anyOverlayOpen()) {
                    player.pgrid.coolantTempK = std::max(270.0f, player.pgrid.coolantTempK - 140.0f);
                    player.pgrid.heatSinkSaturation = std::max(0.0f, player.pgrid.heatSinkSaturation - 0.55f);
                    world.spawnSparks(player.shipPos + Vec3d(player.shipRot.rotate({0, 2.5f, 4.0f})), {0.72f, 0.90f, 1.0f}, 24, 32.0f);
                    world.pushComms("THERMAL CONTROL", "Forced emergency coolant vent complete (-140 K). Temporary IR plume spike.", {0.35f, 0.88f, 1.0f});
                    audio.triggerRcs();
                } else if (k == SDLK_h && !player.anyOverlayOpen()) {
                    if (player.mode == PlayerMode::SurfaceRover) {
                        player.surface.headlightsOn = !player.surface.headlightsOn;
                    } else {
                        player.pgrid.floodlightsOn = !player.pgrid.floodlightsOn;
                    }
                    audio.triggerSwitchClick();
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
                } else if (k >= SDLK_1 && k <= SDLK_6 && !player.anyOverlayOpen()) {
                    int idx = static_cast<int>(k - SDLK_1);
                    if (player.mode == PlayerMode::WalkInterior) {
                        player.pgrid.breakers[idx].closed = !player.pgrid.breakers[idx].closed;
                        if (idx == 4) player.pgrid.gravPlatingActive = player.pgrid.breakers[4].closed;
                        audio.triggerSwitchClick();
                    } else {
                        if (idx == 0) player.pgrid.setPowerBias(0.34f, 0.33f, 0.33f);
                        else if (idx == 1) player.pgrid.setPowerBias(0.66f, 0.17f, 0.17f);
                        else if (idx == 2) player.pgrid.setPowerBias(0.18f, 0.64f, 0.18f);
                        else if (idx == 3) player.pgrid.setPowerBias(0.18f, 0.18f, 0.64f);
                        audio.triggerSwitchClick();
                    }
                }
            }
        }

        const Uint8* keys = SDL_GetKeyboardState(nullptr);
        if (player.mode == PlayerMode::NpcStudio && !player.anyOverlayOpen()) {
            if (keys[SDL_SCANCODE_A]) player.studioYaw += 1.45f * dt;
            if (keys[SDL_SCANCODE_D]) player.studioYaw -= 1.45f * dt;
            if (keys[SDL_SCANCODE_W]) player.studioTargetY = clamp(player.studioTargetY + 0.75f * dt, 0.55f, 1.72f);
            if (keys[SDL_SCANCODE_S]) player.studioTargetY = clamp(player.studioTargetY - 0.75f * dt, 0.55f, 1.72f);
            if (keys[SDL_SCANCODE_Q]) player.studioDist = clamp(player.studioDist - 1.25f * dt, 0.62f, 3.30f);
            if (keys[SDL_SCANCODE_E]) player.studioDist = clamp(player.studioDist + 1.25f * dt, 0.62f, 3.30f);
        } else if (!player.anyOverlayOpen()) {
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
        if (player.mode != PlayerMode::NpcStudio) {
            player.update(dt, input, world, fired, rcs, clicked);
        }
        if (player.pendingUiAction != 0) {
            if (player.pendingUiAction == 1) {
                player.loadout.mSlateOpen = false;
                player.mapOpen = true;
                tacMap.galaxyMapMode = false;
                tacMap.rightPanelTab = 1; // MARKET
            } else if (player.pendingUiAction == 2) {
                player.mapOpen = false;
                player.loadout.mSlateOpen = true;
                player.loadout.mSlateTab = 3; // FACTIONS / LAW
            } else if (player.pendingUiAction == 3) {
                player.mapOpen = false;
                player.loadout.mSlateOpen = true;
                player.loadout.mSlateTab = 1; // MOD-18 BENCH
            }
            player.pendingUiAction = 0;
            syncMouseCapture();
        }

        float playerDmg = 0.0f, evaDmg = 0.0f;
        Vec3d activePlayerPos = (player.mode == PlayerMode::ZeroGEVA) ? player.evaPos : player.shipPos;
        world.update(dt, activePlayerPos, player.shipVel,
                     (player.pgrid.emcon == EmconPreset::SilentRunning),
                     getShipSpec(player.shipType).hasFaradayHold,
                     (player.ew.decoyActiveTimer > 0.0f),
                     playerDmg, evaDmg);
        player.applyDamage(playerDmg);
        player.applyEvaDamage(evaDmg);

        audio.thrustLevel.store(player.thrustFactor);
        audio.isEvaVacuum.store(player.mode == PlayerMode::ZeroGEVA ? 1 : 0);
        audio.redAlert.store(player.pgrid.emergencyRedAlert ? 1 : 0);
        audio.miningActive.store(player.miningLaserActive ? 1 : 0);
        audio.weldingActive.store(player.arcTorchActive ? 1 : 0);
        audio.slipActive.store(player.slipActive ? 1 : 0);
        audio.roverMode.store(player.mode == PlayerMode::SurfaceRover ? 1 : 0);
        audio.concourseMode.store((player.mode == PlayerMode::StationConcourse || player.mode == PlayerMode::NpcStudio) ? 1 : 0);
        if (playerDmg > 1.0f || evaDmg > 1.0f) audio.triggerImpact();
        if (fired) audio.triggerWeapon();
        if (rcs) audio.triggerRcs();
        if (clicked) audio.triggerSwitchClick();

        float tSec = static_cast<float>(world.simTime);
        mfds.updateAll(ui2d, world, player.pgrid, player.shipPos, player.shipRot,
                       player.shipType, player.hull, player.shield, tSec);
        renderer.renderWorld(world, player, mfds, tSec);
        hud.render(ui2d, world, player, renderer.width, renderer.height, tSec);
        tacMap.render(ui2d, world, player, renderer.width, renderer.height, tSec);
        mSlate.render(ui2d, world, player, renderer.width, renderer.height);
        npcStudio.render(ui2d, renderer.npcCreator, player, renderer.width, renderer.height);
        mainMenu.render(ui2d, world, player, renderer.width, renderer.height, tSec);

        SDL_GL_SwapWindow(window);
    }

    audio.shutdown();
    SDL_GL_DeleteContext(glCtx);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
