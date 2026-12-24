# Project MERIDIAN — Complete Edition (System S-01 to S-36)

A **100% pure C++20 + OpenGL 3.3 Core** photorealistic NASA-punk space simulation, planetary multi-biome rover sandbox, walkable station concourse, fleet/empire command, and living-universe economy engine built directly from the complete **Project MERIDIAN — Game Design Bible (Docs 00–22)**.

## Complete Full-Game Features (Zero Slices)

- **Title Screen & 8 World-Shaping Sandbox Game Starts** (`Doc 12 §2`):
  1. *Independent Spacer* (`Fresh Charter` — Port Vesper, `MMC-100 Calypso`)
  2. *TOD Naval Ensign* (`Commissioned Patrol` — Cinder-Gate, `ALO-44 Kestrel-IV`, TOD +20 / Police License)
  3. *Valkyrie Indentured Miner* (`Company Debt` — Foundry-09 `S-08`, `KHW-18 Pebble`, -350,000 MC garnished debt)
  4. *Driftborn Salvage Scion* (`Void-Born` — Broken-Chain `S-26`, `MMC-58 Drifter`, CrimeStat-2, black market)
  5. *Helios Corporate Defector* (`Cold Run` — Helios Prime `S-22`, `SOL-48 Helios Dart`, hunted by SOL patrols)
  6. *Frontier Syndicate Smuggler* (`Off-Manifest` — Shackleton-4 surface start, 12 SCU hot contraband)
  7. *The Adrift Survivor* (`Zero-to-Hero Hardcore` — Zero-G EVA outside crippled `KHW-04 Mule-4`, 0 MC)
  8. *Custom Sandbox Architect* (`Open Charter` — Meridian Drift `S-18`, `ALO-62 Broadsword`, ready to claim sovereignty)
- **Complete 36-System Galactic Atlas & Interstellar Jump-Gate Network** (`Doc 21`):
  - All **36 canonical star systems (`S-01 Sol` through `S-36 Omega-Core`)** across all **6 Regional Clusters**: *Coreward Terran Ring* (TOD), *The Beltline Forge* (VHI), *Frontier Drift* (FMC & Claimable Sectors `S-18`/`S-20`), *Helios Corona* (Helios), *The Rust Expanse* (Driftborn & `S-27 Rigel-9` / `S-31 Ghost-Spire`), and *The Kestrel Deadzone* (`S-32`–`S-36`).
  - Dynamic star spectral lighting (`G2V`, `K2V`, `B8V`, `M4V`, `DA3`), live Jump-Gate transit, and permanent reopening of **Collapsed Stabilizer Rings #1 & #2** via *Operation Relink*!
- **All 38 Canonical Spacecraft (Class XS to XXL)** (`Doc 09, 17`):
  - Full playable & AI-piloted roster from `KHW-04 Mule-4` (XS) and `MMC-100 Calypso` (S) through `ALO-62 Broadsword` (M), `ALO-155 Aegis` & `KHW-195 Mammoth` (L), `ALO-380 Vanguard` & `SOL-360 Solstice-IX` (XL), up to `VHI-880 Titan`, `K-09 Monolith`, and `ALO-960 Sovereign` (XXL Fleet Carrier & Mobile Drydock).
- **Photorealistic 4× MSAA HDR PBR + CAD Pipeline** (`Doc 06`):
  - Cook-Torrance microfacet GGX BRDF with **Fdez-Agüera multi-scattering energy compensation** and **procedural multi-lobe HDR IBL**, **21 procedural PBR texture sets** (`1024px` hero / `512px` secondary, multithreaded CPU generation, mipmaps + up to **16× anisotropic filtering** including `HumanSkin`, `HumanHair`, `BallisticFabric`, and `HumanEye`), **`3072×3072` normal-offset PCF solar shadow mapping** (16-tap rotated Vogel disk + interleaved gradient noise), **normal-oriented GTAO + 5×5 bilateral blur**, **5-tier Karis progressive HDR bloom**, **20-tap radial volumetric god-rays**, ACES Filmic tonemapping, and **luma-based FXAA 3.11 + 35mm film grain**.
  - Hard-surface 3D CAD meshes with chamfered/octagonal hulls, geodesic domes, Voronoi-fractured angular boulders, smoked `GlassCanopy` & `PaintedAlloy` shaders, anti-swimming object-space triplanar detail, Apollo flat-floored craters & multi-octave Saturnian ring bands, camera-attached **3D `evaHelmetFrame`**, **Berth 01 drydock shadows & welding sparks**, physicalized hull battle-scorch & zinc-chromate EVA weld-patch shaders, and rover wheel dust puffs.
- **Streamlined Photorealistic NPC Renderer & Character Creator Studio (`[N]`)**:
  - Dedicated pure-C++20 **`NpcRendererCreator`** (`src/graphics/npc_creator.hpp`) + interactive 3-point photographic **NPC Studio UI** (`src/ui/npc_studio_ui.hpp`): **SDF-sculpted anatomy** (head, face, hair, hands, boots, body & garments), **Pre-Integrated Skin Subsurface Scattering (SSS)**, **Anisotropic Kajiya-Kay Hair** (6 styles + 4 facial hair options), **Clear Polycarbonate Fresnel Visor Domes** (showing real sculpted faces & Snoopy comms caps inside!), **19-bone hierarchical skeletal rig** with breathing, contrapposto, eye-line head tracking, articulated 5-finger hands, 4 layered NASA-punk outfits mapped to all **19 canonical armor sets**, 4 helmet modes, 4 backpack rigs, 5 handheld props, 7 poses, randomizer, and live Port Vesper Concourse roster assignment.
  - **Character Model Overhaul — Signed-Distance-Field Sculpting** (`src/graphics/sdf_sculpt.hpp`, `src/graphics/npc_anatomy.hpp`): every NPC is sculpted procedurally from hundreds of smooth-blended anatomical primitives (cranium, brow ridge, orbital sockets, real eyelid shells with upper-lid crease, dental-arch muzzle, cupid's-bow lips with stomion slit, mentalis chin pad, alae/nostrils, helix/concha ears, sternocleidomastoids; clavicles, pecs, deltoids, biceps/triceps, knuckled 5-finger hands with nails; volumetric clumped hair with hairline/sideburns; layered jacket/flight-suit/tactical-plate garments with collars and seams; lugged EVA boots) and meshed via multithreaded **sparse Surface Nets + Newton surface projection** with per-vertex painted pigment (lips, periorbital tone, stubble, freckle/micro mottling).
  - **GPU Linear-Blend Skinning**: continuous skin & garments are bound to the 19-bone rig (4 weights/vertex, `uBones[19]`) so shoulders, elbows, neck and hips deform smoothly instead of floating rigid segments; skin uses object-space triplanar micro-detail (pores) in bind space. Detail levels + mesh aliasing keep crowds (dockers, raiders) cheap, and backpacks use flat 38 mm ballistic webbing harnesses traced over the jacket.
- **Seamless 7-Mode First-Person Presence & 5 Planetary Biomes** (`Doc 04, 10, 15, 21`):
  - 5-Panel Diegetic Cockpit Flight (`FBO` amber-phosphor MFDs), 1:1 Walkable Quilted-Nomex P-Grid Engineering Corridor (`[Y]`), Zero-G EVA with physical **3D Helmet Visor Frame**, Arc-Sealant Welder, Comms Relay sabotage & Zero-G Personal Weapon combat (`K-04 Tick` drones & articulated Driftborn boarders), External Cinematic Orbit (`[V]`), Walkable Station Concourse with Drydock Gallery, Mag-Lev Tram, **dynamic Split-Flap Board**, interactive **Market / Faction Rep / MOD-18 kiosks**, & *The Burnout* 0–5 Star Photorealistic NPC Crew Hiring (`[U]`), **Interactive 3D NPC Studio (`[N]`)**, and **`ARV-6 "Pathfinder"` Surface Rover Landing (`[L]`) across all 5 Planetary Biomes** (*Airless Cratered Regolith*, *Scorched Volcanic Sulfur*, *Cryo-Ice Geyser*, *Highland Bio-Colony*, *Irradiated Cascade/Kestrel Lattice*).
- **M-Slate Wrist Computer (`[I]`): 19 Modular Armor Sets, 8 Personal Weapons, MOD-18 Bench & 6 Galactic Plotlines** (`Doc 12, 16, 22`):
  - All 19 canonical armor sets with real Ballistic %, Thermal Min/Max °C, and Radiation mSv protection; 8 Zero-G personal weapons with physical recoil; Med-Pens, Anti-Rad Injectors & Redline Stims; **MOD-18 Zero-RNG Deterministic Ship Modding Bench (12 refits)** + **Air-Gapped Kestrel Firmware Sanitization Rack**; and all **6 Multi-Stage Optional Faction & Galactic Plotlines** plus **radiant contracts** across all non-`S-14` systems.
- **Empire Station Construction (15 Modules), Ownership, Capture, Law & Kestrel Ecology** (`Doc 13, 14, 15, 19, 20`):
  - Construct all **14 walkable station modules + MOD-18** and install `MOD-06 Armored CIC / Admin Core` to claim **Sector Sovereignty**!
  - Full **38-ship ownership/purchase/boarding & `+FLEET` commissioning**, **non-Kestrel soft-death capture** into your fleet roster, **Escape Pod insurance rescue** (`-10%` credits), **Tartarus-IV (`S-06`) Penal Hulk** mining quota & auto-pardon, Electronic Warfare (`[P]` Active Radar Ping, `[J]` Kestrel Synapse Mesh Severing, `[X]` Chaff/Flare Decoys, `[G]` Gravimetric Slip-Eddy Probe), 8 illicit contraband items (`ILL-01`..`ILL-08`), Customs Scans vs Faraday Holds, 4-Tier CrimeStat & **physical Zone 2 Comms Relay buoys** (EVA `[F]` hack or weapon destruction), -30..+30 Faction Diplomacy & X4 Global Orders, mass-conserving 5-Stage Kestrel Swarm Ecology, expanded procedural audio, and backward-compatible **`MERIDIAN_SAVE_V3` disk Quick-Save (`[F5]`) / Quick-Load (`[F9]`)**.

## Build & Run (Linux / macOS / MSYS2)

Dependencies: `CMake >= 3.20`, a C++20 compiler (`g++` / `clang++`), `SDL2`, `OpenGL`, `libpng`.

```bash
# Ubuntu / Debian dependencies:
sudo apt-get install build-essential cmake libsdl2-dev libgl1-mesa-dev libpng-dev

cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
./build/meridian
```

Headless 1920×1080 17-frame full-game showcase capture (incl. NPC studio portrait, clear visor, concourse close-up and two macro face shots):
```bash
xvfb-run -a -s "-screen 0 1920x1080x24" ./build/meridian --capture-showcase ./screenshots
```
