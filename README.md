# Project MERIDIAN — Cinder Reach (System S-14)

A **100% pure C++20 + OpenGL 3.3 Core** photorealistic NASA-punk first-person space simulation, planetary rover sandbox, walkable orbital hub, and living-universe economy engine built directly from the **Project MERIDIAN — Game Design Bible**.

## Features Implemented
- **64-Bit Heliocentric Coordinates & Camera-Relative 32-Bit Rendering** (`Doc 08 §1.1`): Seamless traversal across all **7 Zones of Cinder Reach (System S-14)** (`Doc 10`) with zero loading screens and zero floating-point vertex jitter.
- **Photorealistic PBR + HDR + SSAO Pipeline** (`Doc 06`):
  - Cook-Torrance microfacet GGX BRDF with **15 procedural 512px PBR texture sets** (Albedo, Sobel Tangent Normal, AO/Roughness/Metallic ORM, and Emissive): Silica Ceramic Panels, Crinkled Gold Kapton MLI, Brushed Titanium Trusses, UDC-4 Hazard Stripes, Quilted Nomex Bulkheads, Accordion Thermal Radiators, Cratered Asteroid Regolith, Lunar Surface Regolith, Vertical Hydroponics, and Chevron Rover Treads.
  - 2048×2048 PCF Hard-Vacuum Solar Shadow Mapping, **Real Depth-Buffer SSAO**, physically modeled Planetshine bounce, procedural planetary atmospheres/craters/clouds with analytic planetary umbra ring shadows, volumetric vacuum thruster plumes & dust motes, **physicalized hull battle-scorch & unprimed zinc-chromate EVA weld-patch shaders**, Dual-Pass HDR Bloom, and ACES Filmic Tone Mapping.
- **Seamless 6-Mode First-Person Presence** (`Doc 04, 07, 10, 15, 17`):
  1. **5-Panel Diegetic Cockpit Flight**: 6-DOF Newtonian / Coupled IFCS (`[C]`), Slip-Drive jumps, live FBO-rendered amber-phosphor MFDs (Target Lock, P-Grid Power Triangle, 3D Spatial Radar Sphere, Hull/Pressurization Schematic, Encrypted Comms Waveform).
  2. **Walkable 1:1 Ship Interior (`[Y]`)**: Stand up from the pilot crash-couch and walk aft down the quilted-Nomex P-Grid engineering corridor, flip physical circuit breakers (`[1]-[6]`), toggle radiator louvers (`[F]`), and cycle the pressurized UDC-4 Airlock.
  3. **Zero-G EVA**: Step outside in full curved Helmet Visor HUD (heading tape, 3D Nav-Ball, O2/Battery/Thermal/Mag-Boots), weld your hull with the Arc-Sealant Torch (`[LMB]`) leaving physical zinc-chromate weld patches, or extract the 2261 Black-Box from *TNS Indomitable* in Zone 5.
  4. **Vespera-II Surface Landing & `ARV-6 "Pathfinder"` 6-Wheel Rover (`[L]`)**: Touch down at **Shackleton-4 Crater Outpost**, watch the 3km **Planetary Mass-Driver** launch glowing 16-SCU titanium pods into orbit beneath a looming ringed gas giant, drive the terrain-conforming 6-wheel rover (`[V]` Chase/Cabin camera), and recover the downed VHI telemetry drone.
  5. **Walkable Port Vesper Concourse & *The Burnout* Crew Hiring (`[U]`)**: Walk through the vaulted SSI Concourse Spine, gaze out the panoramic Drydock Viewing Gallery at your docked ship in Berth 01, watch the animated Mag-Lev Spine Tram and live Mechanical Split-Flap Departure Board, walk past vertical Hydroponics, and hire 0–5 Star NPC crew specialists at *The Burnout* Cantina (with live ship repair & cooling bonuses!).
  6. **External Cinematic Orbit (`[V]`)**: Inspect `MMC-100 Calypso`, `KHW-18 Pebble`, `KHW-54 Boreas`, or `ALO-62 Broadsword` in orbit.
- **X4-Style 2.5D Hex-Sector Tactical Map, Resource-Honest Economy & Fleet Orders (`[M]`)** (`Doc 07, 10, 11`): Dynamic commodity prices (including Port Vesper's +180% Silicon Wafer bottleneck), autonomous NPC & player fleet wings (*Mine Anvil Belt*, *Auto-Trade Silicon*, *Escort Flagship*, *Intercept Hostiles*), Drydock hull switching, and `1×–10×` SETA time compression.
- **Procedural Sim-Tactile Audio Engine** (`Doc 06 §5`): Pure C++20 SDL2 audio synthesizer modeling structural hull conduction, cold-gas RCS puffs, toggle switch clicks, EVA breathing, and an adaptive Lydian analog synth + cello drone.

## Build & Run (Linux / macOS / MSYS2)
Dependencies: `CMake >= 3.20`, a C++20 compiler (`g++` / `clang++`), `SDL2`, `OpenGL`, `libpng`.

```bash
# Ubuntu / Debian dependencies:
sudo apt-get install build-essential cmake libsdl2-dev libgl1-mesa-dev libpng-dev

cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
./build/meridian
```

Headless 1920×1080 showcase capture:
```bash
xvfb-run -a -s "-screen 0 1920x1080x24" ./build/meridian --capture-showcase ./screenshots
```
