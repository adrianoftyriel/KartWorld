# KartWorld

![Unreal Engine 5.4](https://img.shields.io/badge/Unreal%20Engine-5.4-313131?style=for-the-badge&logo=unrealengine&logoColor=white)
![Xbox Series X](https://img.shields.io/badge/Xbox%20Series%20X-ID%40Xbox%20GDKX-107C10?style=for-the-badge&logo=xbox&logoColor=white)
![4K 60FPS](https://img.shields.io/badge/Target-4K%20%40%2060%20FPS-0078D6?style=for-the-badge)
![Split-Screen](https://img.shields.io/badge/Local%20Multiplayer-1--4%20Player%20Split--Screen-E6504B?style=for-the-badge)

**KartWorld** is an arcade kart racer built in **Unreal Engine 5.4 (C++20)** targeting retail **Xbox Series X** via **ID@Xbox GDKX**, engineered from the ground up for locked **4K (3840×2160) @ 60 FPS** across **1–4 player local split-screen**. Race across **Canada**, **Scotland**, and **Brazil** in themed karts or rigged animal mounts with stylized 3-band cel shading, crisp ink outlines, and 9 chaotic country-inspired power-ups.

> **Upstream Provenance & Clean-Room Architecture:** This repository was forked from [`xpsa0421/Project-Mario-Kart`](https://github.com/xpsa0421/Project-Mario-Kart) as an initial UE5 project template. All gameplay C++ (`Source/KartWorld/`), procedural 3D assets (`Content/KartWorld/Meshes/`), HLSL shaders (`Shaders/KartWorld/`), Niagara VFX specs, DataTables, and Xbox Series X GDKX packaging are original clean-room KartWorld implementations. See [`Docs/IP_Quarantine_Report.md`](Docs/IP_Quarantine_Report.md) and `Scripts/strip-upstream-ip.sh` for full upstream IP quarantine and retail-submission stripping gates.

---

## Visual Asset Showcases

All 48 original 3D assets (6 Karts, 5 Animal Mounts, 9 Racers, 10 Power-Ups/Items, and 18 Modular Track Pieces) are procedurally generated with LOD0/LOD1/LOD2 meshes, UV maps, canonical UE5 sockets, and skeletal rigs exported to both FBX 7.4 (UE5 cm) and glTF 2.0 GLB (m).

### Karts (6 Vehicles)
![KartWorld Karts](Docs/Previews/karts_showcase.png)

### Ridable Animal Mounts (5 Rigged Mounts)
![KartWorld Mounts](Docs/Previews/mounts_showcase.png)

### Racers (9 Seated-Pose Characters)
![KartWorld Characters](Docs/Previews/characters_showcase.png)

### Power-Ups & Items (9 Items + Mystery Crate)
![KartWorld Power-Ups & Items](Docs/Previews/items_showcase.png)

### Modular Tracks & Props (18 Pieces Across 3 Circuits)
![KartWorld Tracks & Props](Docs/Previews/tracks_showcase.png)

---

## Architecture Highlights (UE5.4 + Xbox Series X GDKX)

* **4K @ 60 FPS Zero-Lumen Cel Pipeline:** Lumen GI/Reflections and Virtual Shadow Maps are disabled on XSX (`Platforms/XSX/Config/`). Custom HLSL shaders (`Shaders/KartWorld/`) deliver 3-band analytic toon shading, view-aligned Fresnel rim lighting, zero-texture procedural 2/2 Scottish twill tartan & argyle fabrics, animated track FX (maple syrup, icy river shimmer, scrolling boost chevrons, carnival glitter), and adaptive 3×3 Depth/Normal Sobel ink outlines (`2.0 px` in 1P scaling down to `1.15 px` in 4P).
* **1–4 Player Local Split-Screen Scalability:** `UKartViewportClient` automatically manages `Single` (1P 3840×2160), `TwoPlayerHorizontal` (2P 3840×1080), `ThreePlayerFavorTop` (3P), and `FourPlayerGrid` (4P 2×2 1920×1080) layouts, applying per-player-count CVars, CPU-sim Niagara particle caps (`400 -> 120` max particles/emitter), and crisp split-screen dividers.
* **Xbox XR & GDKX Compliance:**
  * Per-player HUD (`UKartHUDWidget`) attaches via `AddToPlayerScreen(10)` with outer-edge-only 5% TV title-safe `USafeZone` margins (preventing double-padding on interior split dividers).
  * `UKartGameInstance` handles `IPlatformInputDeviceMapper` controller disconnect/reconnect modals (`WBP_ControllerDisconnectModal`), Xbox PLM suspend/resume auto-pause (`ApplicationWillDeactivate`), and `UKartSaveSubsystem` local persistence.
  * `Build/XSX/MicrosoftGame.config` and store branding graphics (`Build/XSX/Graphics/`) are pre-configured for GDKX `.xvc`/`.msixvc` packaging.
* **Clean-Room Arcade Physics & AI:** Custom `UKartMovementComponent` (`AKartPawn`) implements deterministic 150cc-style arcade driving, hop-into-drift with 3-tier mini-turbo sparks (Blue / Orange / Purple), surface response (`Road`, `OffRoad`, `BoostPanel`, `Ice`, `Syrup`), and spline-tracked lap/checkpoint standings (`ASplineTrackManager`) with rubber-banding `AKartAIController` opponents across 4 difficulty tiers (`Easy`, `Normal`, `Hard`, `Insane`).

---

## World Roster & Content

### Circuits (3 Tracks)

| Country | Track Name | Track ID | Key Set-Pieces & Hazards |
| :--- | :--- | :--- | :--- |
| **Canada** | **Rocky Mountain Mine & Maple Run** | `Canada_RockyMountainMine` | Mine Trestle, Ice River Bridge, Maple Syrup Vat, Lumber Saw Hazard, Alpine Pines, Maple Boost Pads |
| **Scotland** | **Highland Loch & Castle Circuit** | `Scotland_HighlandLoch` | Castle Battlement, Highland Loch Bridge, Stone Archway, Rolling Boulder Hazard, Thistle Banners, Tartan Boost Pads |
| **Brazil** | **Carnival Coast & Jungle Canopy** | `Brazil_CarnivalCoast` | Favela Facade, Carnival Float Hazard, Jungle Vine Bridge, Coastal Boardwalk, Tropical Palms, Carnival Boost Pads |

### Racers (9 Characters — 16-Bone Seated Rigs)

* **Canada:** Mountie (`SK_Char_Mountie`), Lumberjack (`SK_Char_Lumberjack`), Beaver (`SK_Char_Beaver`)
* **Scotland:** Highland Shepherd (`SK_Char_HighlandShepherd`), Bagpiper (`SK_Char_Bagpiper`), Angry Thistle Knight (`SK_Char_ThistleKnight`)
* **Brazil:** Carnival Dancer (`SK_Char_CarnivalDancer`), Beach Footballer (`SK_Char_BeachFootballer`), Jungle Explorer (`SK_Char_JungleExplorer`)

### Karts (6 Vehicles) & Ridable Mounts (5 Rigged Animals)

| Country | Karts (8 Canonical Sockets) | Ridable Animal Mounts (10 Canonical Sockets) |
| :--- | :--- | :--- |
| **Canada** | Mining Cart (`SK_Kart_MiningCart`), Beaver Log-Flume (`SK_Kart_LogFlume`) | Moose (`SK_Mount_Moose`, 17 bones), Grizzly Bear (`SK_Mount_GrizzlyBear`, 15 bones) |
| **Scotland** | Giant Bagpipe-Rocket (`SK_Kart_BagpipeRocket`), Argyle Buggy (`SK_Kart_ArgyleBuggy`) | Scottish Blackface Sheep (`SK_Mount_ScottishSheep`, 15 bones) |
| **Brazil** | Soccer-Ball Turbo (`SK_Kart_SoccerTurbo`), V8 Coco-Buggy (`SK_Kart_CocoBuggy`) | Toucan (`SK_Mount_Toucan`, 11 bones), Capybara (`SK_Mount_Capybara`, 15 bones) |

### Power-Ups (9 Items + Mystery Crate)

Collected from track-side **Mystery Crates** (`SM_Item_MysteryCrate`) with placement-weighted roulette (`UKartItemComponent`):

| # | Power-Up | Category | Theme | Effect |
| :-: | :--- | :--- | :--- | :--- |
| 1 | **Haggis Bomb** | Offensive | Scotland | Lobbed explosive projectile (`AHaggisBomb`) that bursts into a dizzying cloud, scrambling steering. |
| 2 | **Bagpipe Sonic Blast** | Offensive | Scotland | Radial sonic shockwave (`ABagpipeSonicBlast`) that spins out nearby rivals within 12 m. |
| 3 | **Poutine & Maple Syrup Slick** | Offensive | Canada | Rear-dropped sticky puddle (`ASyrupSlick`) that heavily slows racers who drive through it. |
| 4 | **Carnival Samba Rocket** | Offensive | Brazil | High-speed homing confetti missile (`ASambaRocket`) targeting ahead racers. |
| 5 | **Ricochet Curling Stone** | Offensive | Canada | Fast granite projectile (`ACurlingStone`) that ricochets off track walls and leaves an ice trail. |
| 6 | **Tartan Argyle Shield** | Defensive | Scotland | Woven energy bubble (`ATartanShield`) that absorbs one incoming hit or hazard. |
| 7 | **Beaver Dam Barricade** | Defensive | Canada | Deployable timber log wall (`ABeaverDamBarricade`) blocking pursuing karts behind you. |
| 8 | **Espresso / Yerba Mate Triple Boost** | Utility | Brazil | 3-charge on-demand turbo burst (`EspressoTripleBoost`) for high-speed recovery. |
| 9 | **Moose Antler Ram** | Utility | Canada | Golden invulnerability aura (`AMooseAntlerAura`) that boosts speed and knocks back bumped rivals. |

---

## Repository Layout

```text
KartWorld/
├── KartWorld.uproject                  # UE 5.4 project descriptor (Windows + XSX targets)
├── Source/KartWorld/                   # Clean-room C++20 runtime module (KARTWORLD_API)
│   ├── Public/ & Private/              # AKartPawn, UKartMovementComponent, UKartItemComponent,
│   │                                   # AKartItemActors, ASplineTrackManager, AKartAIController,
│   │                                   # AKartGameMode/State, UKartGameInstance, UKartViewportClient,
│   │                                   # AKartPlayerController, UKartHUDWidget, UKartSaveSubsystem
├── Platforms/XSX/Config/               # XSXDeviceProfiles, XSXEngine, XSXGame, XSXInput, XSXScalability
├── Build/XSX/                          # MicrosoftGame.config & Xbox Store/Shell PNG graphics
├── Shaders/KartWorld/                  # HLSL includes: ToonRamp, InkOutline, TartanArgyle, TrackFX
├── Content/KartWorld/                  # Generated 3D meshes (FBX/GLB), asset_manifest.json, DataTables, VFX/HUD specs
├── Tools/BlenderGen/                   # Headless Blender (bpy) & standalone Python 3D asset generators
├── Tools/UnrealSetup/                  # UE5 Editor Python setup scripts (materials, FBX import, VFX, HUD, DataTables)
├── Scripts/                            # BuildAndDeploy-XSX.ps1, strip-upstream-ip.sh, Strip-UpstreamIP.ps1
├── .github/workflows/xbox-build.yml    # CI lint + self-hosted GDKX XSX BuildCookRun & deploy workflow
└── Docs/                               # Previews/, IP_Quarantine_Report.md, KartCoreContract.md, Phase4 guide
```

---

## Quick-Start Commands

### 1. Clone with Git LFS
Binary game assets (`.uasset`, `.umap`, `.fbx`, `.glb`, `.png`) are tracked via Git LFS:
```bash
git lfs install
git clone <repo-url>
cd KartWorld
git lfs pull
```

### 2. Regenerate All 48 3D Assets (Blender or Standalone Python)
```bash
# Uses native headless Blender if installed, otherwise falls back to pure-Python FBX 7.4 / GLB 2.0 export:
bash Tools/BlenderGen/build_all_assets.sh

# Force pure-Python standalone export (no Blender installation required):
bash Tools/BlenderGen/build_all_assets.sh --standalone
```

### 3. Run UE5 Art, Shader, VFX, DataTable & HUD Setup
```bash
# Inside Unreal Engine 5.4 Editor (Windows):
UnrealEditor-Cmd.exe KartWorld.uproject -ExecutePythonScript="Tools/UnrealSetup/setup_all_ue5.py"

# Headless validation & cross-reference audit (Linux / CI, no UE5 required):
python3 Tools/UnrealSetup/setup_all_ue5.py --dry-run
```

### 4. Audit / Strip Upstream Quarantined IP (Before Retail Submission)
```bash
# Dry-run audit (lists quarantined files + residual keyword scan):
bash Scripts/strip-upstream-ip.sh

# Execute removal inside git worktree (see Docs/IP_Quarantine_Report.md for history cleanup):
bash Scripts/strip-upstream-ip.sh --execute
```

### 5. Build, Cook, Package & Deploy to Xbox Series X (Windows + UE5 + GDKX)
Requires `UE_ROOT` (UE 5.4 with the XSX platform extension) and Microsoft GDKX (`GameDK` / `GameDKLatest`, `xbapp.exe`):
```powershell
# Dry-run preflight & command verification:
./Scripts/BuildAndDeploy-XSX.ps1 -Configuration Development -DryRun

# Package & deploy to an Xbox Series X DevKit via xbapp and auto-launch:
./Scripts/BuildAndDeploy-XSX.ps1 -Configuration Development -DeployMethod xbapp -ConsoleIP 10.0.0.42 -Launch

# Package & deploy to an Xbox Series X in Dev Mode via Device Portal REST (HTTPS :11443):
./Scripts/BuildAndDeploy-XSX.ps1 -Configuration Shipping -DeployMethod DevicePortal -ConsoleIP 10.0.0.42
```

GitHub Actions automation is provided in [`.github/workflows/xbox-build.yml`](.github/workflows/xbox-build.yml) (runs static lint checks on `ubuntu-latest` and supports `workflow_dispatch` XSX packaging/deployment on self-hosted `ue5-xsx` Windows runners).
