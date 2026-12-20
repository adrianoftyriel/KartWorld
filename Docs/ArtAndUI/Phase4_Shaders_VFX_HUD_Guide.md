# KartWorld Phase 4 Guide — Stylized Shaders, Niagara VFX, 4K Split-Screen HUD & Blueprint Wiring

This guide documents the complete Unreal Engine 5.4/5.5 art, shader, VFX, DataTable, and 4K split-screen UMG UI architecture built for **KartWorld** targeting retail **Xbox Series X (3840x2160 @ 60 FPS, 1–4 Player Local Split-Screen)**.

---

## 1. Stylized HLSL Shaders & Zero-Lumen Cel Pipeline (`Shaders/KartWorld/`)

To lock 60 FPS across 4 simultaneous 1920x1080 viewports inside a 4K frame buffer on Xbox Series X, KartWorld disables Lumen GI/Reflections and Virtual Shadow Maps in `Platforms/XSX/Config/` and relies on pure analytic cel-shading and procedural patterns:

| Shader File | Entry Functions | Material / Asset Target | Purpose |
| :--- | :--- | :--- | :--- |
| `KartWorld_ToonRamp.ush` | `KW_ComputeToonBand`, `KW_ComputeToonDiffuse`, `KW_ComputeStylizedRim`, `KW_ComputeToonSpecular`, `KW_EvaluateToonShading` | `M_KW_ToonMaster`, `MF_KW_ToonRamp` | 3-band cel-shaded diffuse with cool-shifted shadows, view-aligned Fresnel rim light, hard cartoon specular glints, and split-screen luminance lift. |
| `KartWorld_InkOutline.ush` | `KW_DepthSobelEdge`, `KW_NormalSobelEdge`, `KW_OutlineDistanceFade`, `KW_GetSplitScreenOutlineThickness`, `KW_CompositeInkOutline` | `PP_KW_ToonOutline` (Before Tonemapping) | 3x3 Depth + WorldNormal Sobel outline with distance fade (`45m–140m`), CustomStencil hero emphasis on karts/racers, and adaptive thickness (`2.0 px` 1P -> `1.15 px` 4P). |
| `KartWorld_TartanArgyle.ush` | `KW_ProceduralTartan`, `KW_ProceduralArgyle` | `MF_KW_TartanArgyle`, `MI_KW_Tartan_*`, `MI_KW_Argyle_*` | Zero-texture procedural woven 2/2 Scottish twill tartan & diamond argyle with stitched raker lines — crisp at native 4K with zero VRAM cost. |
| `KartWorld_TrackFX.ush` | `KW_MapleSyrupFlow`, `KW_IcyRiverShimmer`, `KW_BoostPadChevronScroll`, `KW_CarnivalConfettiGlitter` | `MF_KW_TrackFX`, `MI_KW_MapleSyrup`, `MI_KW_IceRiver`, `MI_KW_BoostPad_*`, `MI_KW_CarnivalGlitter` | Animated viscous maple syrup, sparkling Canadian ice shortcut, scrolling boost pad chevrons (Canada/Scotland/Brazil), and iridescent Brazil Carnival glitter. |

> **Shader Virtual Path Mapping:** Map `/Project/KartWorld` -> `<ProjectDir>/Shaders/KartWorld` in `FKartWorldModule::StartupModule()` via `AddShaderSourceDirectoryMapping(TEXT("/Project/KartWorld"), ...)` (or embed functions via `MF_KW_*` Custom Expression nodes).

---

## 2. Niagara VFX & XSX 4-Player Particle Budgets (`Content/KartWorld/Data/vfx_specs.json`)

All 11 Niagara systems are authored as `CPUSim` (zero GPU-sim overhead in 4-way split-screen) and bound to canonical mesh sockets from `Content/KartWorld/Meshes/asset_manifest.json`:

- **Core Kart Feedback (pushed by `AKartPawn`):**
  - `NS_KW_DriftSparks` (`SOCKET_Wheel_RL`, `SOCKET_Wheel_RR`) — reads `User.DriftTier` (`0=None`, `1=Blue #26C6FF`, `2=Orange #FF8014`, `3=Purple #C43BFF`) and `User.Speed01`.
  - `NS_KW_BoostExhaustFlames` (`SOCKET_Exhaust_L`, `SOCKET_Exhaust_R`) — reads `User.BoostSource` (`EKartBoostSource`) and `User.Speed01`.
- **9 Power-Up VFX Systems (`SOCKET_VFX_Core` / exhausts):**
  - `NS_KW_HaggisBombDizzy`, `NS_KW_BagpipeSonicWave`, `NS_KW_MapleSyrupSplat`, `NS_KW_SambaRocketConfetti`, `NS_KW_CurlingStoneIceTrail`, `NS_KW_TartanShieldBubble`, `NS_KW_BeaverDamSplinters`, `NS_KW_EspressoTripleBurst`, `NS_KW_MooseAntlerRamAura`.
- **Split-Screen XSX Scalability Caps:**
  - **1P (`Single`):** `fx.MaxCPUParticlesPerEmitter = 400`, spawn rate `1.0x`, cull `160m`.
  - **2P (`TwoPlayerHorizontal`):** `250`, spawn rate `0.72x`, `r.ParticleLightQuality = 0`, cull `120m`.
  - **3P (`ThreePlayerFavorTop`):** `160`, spawn rate `0.50x`, cull `90m`.
  - **4P (`FourPlayerGrid`):** `120`, spawn rate `0.40x`, cull `80m` (every individual system's `max_particles_4p <= 72`).

---

## 3. 4K Split-Screen UMG HUD Architecture (`Content/KartWorld/Data/hud_layout_4k.json`)

### Attachment & Xbox XR Safe-Zone Contract
- **Per-Player HUD (`WBP_KartHUD`):**
  - Parent Class: `/Script/KartWorld.KartHUDWidget` (`Source/KartWorld/Public/KartHUDWidget.h`).
  - Attached per LocalPlayer via `Widget->AddToPlayerScreen(10)` inside `AKartPlayerController` — **never** `AddToViewport()`.
  - Root widget is a `USafeZone` receiving outer-edge-only `FMargin SafeZonePadding` from `OnSplitScreenLayoutChanged(...)` (5% Xbox TV title-safe margin on outer screen edges, `0` on interior split dividers so 2P/4P quadrants never double-pad).
- **Global Overlays (`AddToViewport`):**
  - `WBP_PauseMenu` (`ZOrder = 100`) — triggered by Pause input or Xbox PLM `ApplicationWillDeactivateDelegate`.
  - `WBP_ControllerDisconnectModal` (`ZOrder = 120`) — triggered by `UKartGameInstance::OnControllerDisconnected` (mandatory GDKX XR compliance).
  - `WBP_PodiumResults` (`ZOrder = 90`) — triggered on `EKartRaceState::Podium`.

### Responsive 4K Split-Screen Layout Rules
| Mode (`EKartSplitScreenMode`) | Per-Player Resolution | HUD Scale | Item Box | Minimap | Compact Speedometer |
| :--- | :---: | :---: | :---: | :---: | :---: |
| `Single` (1P) | `3840x2160` | `1.00x` | `280x280` | `380x380` | No (full arc + digital KPH + 3-tier drift bar) |
| `TwoPlayerHorizontal` (2P) | `3840x1080` | `0.78x` | `210x210` | `260x260` | Yes (horizontal compact cluster) |
| `ThreePlayerFavorTop` (3P) | `1920x1080` | `0.68x` | `180x180` | `210x210` | Yes |
| `FourPlayerGrid` (4P) | `1920x1080` | `0.64x` | `168x168` | `196x196` | Yes |

---

## 4. Blueprint Gameplay, Item & HUD Wiring Checklist

1. **Run Master UE5 Setup Script:**
   ```bash
   UnrealEditor-Cmd.exe KartWorld.uproject -ExecutePythonScript="Tools/UnrealSetup/setup_all_ue5.py"
   ```
   On Linux/CI without Unreal installed, validate all cross-references and C++ bindings via:
   ```bash
   python3 Tools/UnrealSetup/setup_all_ue5.py --dry-run
   ```
2. **Wire `WBP_KartHUD` Blueprint Events (inherited from `UKartHUDWidget`):**
   - `OnSplitScreenLayoutChanged` -> set `SafeZoneRoot` padding to `SafeZonePadding` and apply scale/compact profile from `hud_layout_4k.json`.
   - `OnSpeedChanged` -> update `TXT_SpeedKph` and `PB_SpeedArc`.
   - `OnDriftTierChanged` -> recolor `PB_DriftChargeBar` (`Tier1=#26C6FF`, `Tier2=#FF8014`, `Tier3=#C43BFF`).
   - `OnBoostStateChanged` -> toggle `IMG_BoostFlameBadge` glow animation.
   - `OnItemRouletteStarted` / `OnItemRouletteTick` / `OnItemRouletteFinished` / `OnItemChanged` -> lookup `DT_Items` row by `EKartItemType` name to display `IconPath`, `HudTintHex`, and `Charges` counter (e.g., `x3` for `EspressoTripleBoost`).
   - `OnCountdown(Value)` -> animate `3`, `2`, `1`, `GO!` (`Value == 0`) with punch-scale animation.
   - `OnMinimapUpdated(Blips)` -> place each `FKartMinimapBlip.Position` (`0..1` normalized) inside `CANVAS_RacerBlips` with `bIsOwner` highlighted.
   - `OnWrongWay(bWrongWay)` / `OnControllerDisconnected(bDisconnected)` -> toggle `WrongWayAlert` and `LocalDisconnectBanner`.
3. **Wire `BP_KartPawn` Visuals & Niagara Components:**
   - Assign `DT_Racers` and `DT_Vehicles` rows by `EKartRacerId` / `EKartVehicleId` / `EKartMountId`.
   - Attach rider skeletal mesh to `SOCKET_RiderSeat` (with `SOCKET_Attach_Root` alignment); attach `NS_KW_DriftSparks` to `SOCKET_Wheel_RL`/`RR` and `NS_KW_BoostExhaustFlames` to `SOCKET_Exhaust_L`/`R`.
   - Enable `RenderCustomDepth = true` with `CustomDepthStencilValue = 1` on karts/mounts/characters so `PP_KW_ToonOutline` applies crisp hero outlines.
4. **Track Level Blueprint Assembly:**
   - Place `ASplineTrackManager`, snap modular road pieces (`SM_Track_*`) along its `RacingLine` spline using `SOCKET_SplineStart` -> `SOCKET_SplineEnd`, drop `AKartBoostPad` actors with `MI_KW_BoostPad_*`, place `AKartItemBox` actors (`SM_Item_MysteryCrate`), and add an unbound Post-Process Volume referencing `PP_KW_ToonOutline`.
