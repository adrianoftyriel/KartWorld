# KartWorld - Upstream IP Quarantine Report

Branch `kartworld-ue5-xsx` | Source audited: `upstream` = <https://github.com/xpsa0421/Project-Mario-Kart> @ `6e0076b`
Verified by filesystem scan (`find`/`git ls-files`) and by `Scripts/strip-upstream-ip.sh` (dry-run) - 2026-12-20.

## 1. Licence position (read first)

* The upstream repository ships **no `LICENSE` file**. Under default copyright law that means **all rights reserved** by its author(s): *no* permission to copy, modify, or redistribute any upstream code, Blueprints, or assets.
* Independently of that, most upstream content is **third-party Nintendo intellectual property** (Mario Kart 8 / Super Mario characters, tracks, audio, fonts, UI art), plus ripped / commercial assets (Fontworks "NewRodin" font, etc.). Nintendo's rights are not the uploader's to license.
* Consequences for KartWorld:
  1. Treat every upstream file as **design reference only**. Nothing from upstream may ship in a retail Xbox build.
  2. **KartWorld C++ (`Source/KartWorld/`) is a clean-room implementation.** It is written from the written specification (Master Plan #5 and engineering spec #10) and standard UE5 APIs, not by transcribing upstream Blueprint graphs. Do not copy node-for-node logic from upstream Blueprints into C++.
  3. Upstream Blueprints that implement mechanics (hover/kart movement, camera, boost pads, glideboard) are *also* unlicensed code, even where they contain no Nintendo IP. They are quarantined with the rest (see section 3).
  4. **Deleting files does not remove them from git history.** Before any public release or cert submission, publish from a history that never contained the assets: e.g. `git checkout --orphan release` + fresh commit, or `git filter-repo --path-glob ...` over the paths below. Also drop the `upstream` remote from the release clone. Do not push the current history to a public remote.
  5. Retail-submission gate: `bash Scripts/strip-upstream-ip.sh --list-only | wc -l` must print `0` and the residual keyword scan must be empty.

## 2. Verified inventory

Whole tree: 1,379 files in `Content/` (1,366 `.uasset`, 13 `.umap`); **604 files (603 in `Content/` + root `MarioKart.png`) are on the quarantine list.** The earlier estimate of "~375" (#9) undercounted `Content/Track` and `Content/Exported`.

| # | Path | Files | Category | What it is | KartWorld replacement |
|---|------|------:|----------|------------|-----------------------|
| 1 | `Content/Characters/TanookiMario/` | 69 | Character (Nintendo IP) | Tanooki Mario skeletal mesh, skeleton, physics, ABP, 2 anim assets, 11 materials, ~45 textures (incl. `pikmin.uasset`) | **Mountie** and **Lumberjack** (Canada) first; rest of roster from `Content/KartWorld/Meshes/Characters` (Blender generators). Rider socket `SOCKET_RiderSeat` |
| 2 | `Content/Characters/Koopa/` | 23 | Character (Nintendo IP) | Koopa mesh/skeleton/physics, 5 materials, 15 textures | **Beaver** / **Angry Thistle Knight** (AI rival visuals) |
| 3 | `Content/Blueprints/Characters/BP_Koopa_Pawn.uasset` | 1 | Character BP (Nintendo IP) | Koopa pawn | `AKartPawn` + `AKartAIController` with Thistle Knight / Beaver mesh |
| 4 | `Content/Exported/TanookiKart/` | 31 | Kart (Nintendo IP + unlicensed BP code) | `Mesh/` 6 (Tanooki body, Monster tyres), `Materials/` 18, `Blueprints/` 7: `BP_TanookiKart_Pawn`, `BP_HoverVehicle_Pawn(_Small)`, `BP_HoverComponent`, `BP_MovementComponent`, `BP_LateralStabiliser`, `BP_CameraActor` | 6 generated karts (Mining Cart, Log-Flume, Bagpipe-Rocket, Argyle Buggy, Soccer-Ball, Coco-Buggy). Behaviour: `AKartPawn` + `UKartMovementComponent` (clean-room). Camera: spring-arm on `AKartPawn` |
| 5 | `Content/Exported/Tyres/Monster/` | 12 | Kart part (MK8 ripped) | "Monster" tyre material and `Tire_Big_*` / `ArmK_Big*` textures | Generated wheel mesh (`SOCKET_Wheel_FL/FR/RL/RR`) with KartWorld toon/PBR material |
| 6 | `Content/Exported/Sounds/Karts/` | 12 | Audio (Nintendo IP) | `A_Bowser_Laugh`, `A_Mushroom`, `Cue_Tnk`, `Tnk_Idle_Cue`, `WAV_Tnk_{Dash,DashMini,Horn,Idle,Loop,PreCharge,PreCharge_Loop,Spin}` | Original engine/drift/boost loops; **Bagpipe Sonic Blast** horn; Moose/Beaver stingers (new recordings or CC0 with attribution file) |
| 7 | `Content/Exported/BP_InGameTanooki.uasset` | 1 | BP (Nintendo IP) | In-game Tanooki rider actor | Rider attach via `SOCKET_RiderSeat` on `AKartPawn` |
| 8 | `Content/Exported/Inputs/IMC_MarioKart.uasset` | 1 | Input mapping (named after IP) | Enhanced Input mapping context | **Must be replaced by `IMC_KartDriving`** (per-LocalPlayer, via `UEnhancedInputLocalPlayerSubsystem::AddMappingContext`). `BP_KartController` and `Inputs/Actions/IA_*` (9 files, generic) are kept only until `AKartPlayerController` lands |
| 9 | `Content/Track/` | 437 | Level art (MK8 Bowser's Castle, ripped) | `Mesh/` 109 (`Bowser_s_Castle_*`), `textures/` 221 (`ukc_*`, `wiigv_*`, `koopastat*`, `ef_*`, `yv_*`, ...), root 107 materials | 3 KartWorld tracks from `generate_track_pieces.py`: *Rocky Mountain Mine & Maple Run* (CA), *Highland Loch & Castle Circuit* (SCT), *Carnival Coast & Jungle Canopy* (BR) |
| 10 | `Content/Level/BowsersCastle.umap` | 1 | Map (Nintendo IP) | Bowser's Castle level | `L_CA_MapleRun`, `L_SCT_HighlandLoch`, `L_BR_CarnivalCoast` |
| 11 | `Content/Level/_GENERATED/xpsa0/` | 6 | Level art (Nintendo IP) | `SKM_/SK_/SM_BoswerFlag` (sic), `PHYS_BowserFlag`, `T_BowserFlag`, `Combined_72B2319E` (generated merge for the castle map) | Tartan banner / thistle banner / carnival flag props |
| 12 | `Content/M_bowserflag.uasset` | 1 | Material (Nintendo IP) | Bowser flag cloth | Tartan / carnival flag material function |
| 13 | `Content/UI/BootScreen/Textures/T_title_screen_mario_bg.uasset` | 1 | UI art (Nintendo IP) | Title background | KartWorld key art (Phase 4) |
| 14 | `Content/UI/BootScreen/NewRodin_Pro_B.uasset`, `F_NewRodin_Pro_B.uasset` | 2 | Commercial font (Fontworks / Nintendo UI) | Imported TTF + font asset | Licensed-for-use or OFL font (e.g. a rounded OFL face); record the licence in `Docs/` |
| 15 | `Content/UI/EndGame/MarioKart.uasset` | 1 | UI art (Nintendo IP) | "Mario Kart" logo texture | KartWorld logo |
| 16 | `Content/UI/InGame/T_Mushroom_{1,2,3}.uasset` | 3 | UI art (Nintendo IP) | Mushroom boost icons | Item icons: Espresso / Yerba Mate Triple Boost cup (1-3 charges) |
| 17 | `Content/UI/InGame/<non-ASCII name>.uasset` ("download" in Korean) | 1 | UI art, unknown origin | Browser-download texture, non-ASCII filename breaks cook/path tools | Remove; any needed art regenerated |
| 18 | `MarioKart.png` (repo root) | 1 | Branding | Project icon | KartWorld icon (`Build/XSX/Graphics/*`) |
| | **Total** | **604** | | | |

### Dependent references to fix *before* deletion
`WBP_InGame` (Mushroom icons, DS-DIGIT font), `L_BootScreen` (title bg, NewRodin font), `WBP_GameOver` (MarioKart logo), `Blueprints/GM`, `UI/BP_GM_UI`, `BP_KartController` (IMC_MarioKart), `BP_EndGameTrigger`, `BP_Dashboard`/`BP_Glideboard` (Track materials). The kept Blueprint/map shells are broken-reference stubs until rebuilt on KartWorld C++/UMG (`UKartHUDWidget`). Config/ source references (`/Script/MarioKart`, `ActiveGameNameRedirects`) are handled in `Config/DefaultEngine.ini`.

## 3. Needs a decision (not auto-deleted, licence unclear)

| Path | Files | Issue | Recommendation |
|------|------:|-------|----------------|
| `Content/Blueprints/BP_Dashboard`, `BP_Glideboard` (+ duplicates `Content/BP_Dashboard`, `Content/BP_Glideboard`) | 4 | Upstream gameplay BPs for MK8-style dash panel / glider; no licence | Reimplement as `ABoostPad` / `AGlideRamp` in C++, then delete |
| `Content/Blueprints/BP_SplineTool_Tiedtke_{Deformation,NoDeform,Wires}`, `Content/BP_SplineTool_Tiedtke_Deformation` | 4 | Third-party spline tool (named after its author), licence unknown | Replace with `ASplineTrackManager`; delete once unreferenced |
| `Content/UI/InGame/DS-DIGIT`, `F_DS-DIGIT_Font` | 2 | "DS-Digital" font: free for personal use only; commercial use needs a licence | Swap for an OFL digital/mono font |
| `Content/UI/InGame/T_UI_Coin`, `T_UI_Flag`, `T_UI_ItemFrame`, `Countdown_{1,2,3,Go}`, `WAV_Countdown` | 8 | Possibly ripped/derived MK8 UI and audio; provenance unknown | Replace with Phase 4 HUD art and an original countdown sting |
| `Content/UI/BootScreen/Textures/*`, `S_BootScreen`, `S_TitleScreen`, `New_Project*` | ~14 | Unknown provenance | Review; replace with KartWorld title art |
| `Content/Level/L_BootScreen`, `VehicleTest`, `Untitled` (`.umap`) | 3 | Maps reference quarantined assets | Rebuild on KartWorld assets |
| `Content/Exported/Particles/*` (Cascade) | 12 | Generic effects, unknown origin | Rebuild as Niagara (Cascade is also legacy) |
| `Content/FireSample` (426), `Content/StarterContent` (265), `Content/InfinityBladeEffects` (11) | 702 | Epic Games content: licensed for use in UE projects under the UE EULA, but it is bloat and `InfinityBladeEffects` is Marketplace-licensed | Strip from the XSX build (cook exclusions / delete); keep out of `Content/` for Shipping |
| `README.md` | 1 | Describes the "Mario Kart" demo | Rewritten for KartWorld; keep an attribution/provenance note |

## 4. Tooling

* `Scripts/strip-upstream-ip.sh` (Linux/macOS) and `Scripts/Strip-UpstreamIP.ps1` (Windows) delete exactly the section-2 list.
  * **Dry-run is the default** (lists counts and files, plus a residual keyword scan for `mario|bowser|koopa|tanooki|mushroom|nintendo|rodin|pikmin|boswer|koopastat|ukc_`). Dry-run on the audited tree: 604 files, 0 residual hits.
  * `--execute` / `-Execute` deletes using `git rm` inside a work tree (plain `rm` otherwise) and asks you to type `DELETE` unless `--yes` / `-Yes` is given. A manifest is written to `Saved/Logs/strip-upstream-ip-<utc>.txt`.
  * `--list-only` / `-ListOnly` prints every path (used by CI as an informational warning in `.github/workflows/xbox-build.yml`).
* Suggested order: (1) land `IMC_KartDriving`, `UKartHUDWidget`, generated karts/tracks; (2) fix references listed above; (3) run the strip script with `--execute`; (4) handle section 3; (5) squash/orphan the history for release.
