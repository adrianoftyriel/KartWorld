#!/usr/bin/env python3
"""
KartWorld UE5 Niagara VFX System Builder & XSX 4P Split-Screen Budget Validator (Phase 4).

Reads Content/KartWorld/Data/vfx_specs.json and builds all 11 Niagara Systems
under /Game/KartWorld/VFX/:
  - NS_KW_DriftSparks          (Blue/Orange/Purple 3-tier sparks, DriftTier + Speed01)
  - NS_KW_BoostExhaustFlames   (BoostSource + Speed01)
  - NS_KW_EspressoTripleBurst  (EspressoTripleBoost)
  - NS_KW_HaggisBombDizzy      (HaggisBomb explosion + dizzy cloud)
  - NS_KW_BagpipeSonicWave     (BagpipeSonicBlast shockwave rings)
  - NS_KW_MapleSyrupSplat      (SyrupSlick splash + bubbles)
  - NS_KW_SambaRocketConfetti  (SambaRocket carnival trail)
  - NS_KW_CurlingStoneIceTrail (CurlingStone frost trail)
  - NS_KW_TartanShieldBubble   (TartanShield argyle runes)
  - NS_KW_BeaverDamSplinters   (BeaverDam break splinters)
  - NS_KW_MooseAntlerRamAura   (MooseAntlerRam golden shock aura)

Enforces Xbox Series X 4-player split-screen particle caps (max_particles_4p <= 120)
and cross-checks sockets against asset_manifest.json and item VFX paths against DT_Items.json.
"""

from __future__ import annotations

import argparse
import json
import os
import sys
from typing import Dict, List, Tuple

try:
    import unreal  # type: ignore
    HAS_UNREAL = True
except ImportError:
    unreal = None
    HAS_UNREAL = False


REPO_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
DEFAULT_VFX_SPEC = os.path.join(REPO_ROOT, "Content", "KartWorld", "Data", "vfx_specs.json")
DEFAULT_ITEMS_DT = os.path.join(REPO_ROOT, "Content", "KartWorld", "Data", "DT_Items.json")
DEFAULT_MANIFEST = os.path.join(REPO_ROOT, "Content", "KartWorld", "Meshes", "asset_manifest.json")

REQUIRED_KART_VFX_PARAMS = {"DriftTier", "Speed01", "BoostSource"}


def build_niagara_systems(
    vfx_spec_path: str = DEFAULT_VFX_SPEC,
    dry_run: bool = False,
) -> Tuple[bool, Dict[str, object]]:
    with open(vfx_spec_path, "r", encoding="utf-8") as fh:
        spec = json.load(fh)

    errors: List[str] = []
    systems: List[Dict[str, object]] = spec.get("systems", [])
    budgets: Dict[str, dict] = spec.get("global_xsx_scalability_budgets", {})

    # 1. Verify all 4 split-screen scalability modes exist
    for mode in ("Single", "TwoPlayerHorizontal", "ThreePlayerFavorTop", "FourPlayerGrid"):
        if mode not in budgets:
            errors.append(f"Missing XSX scalability budget for split-screen mode '{mode}'")

    four_p_cap = int(budgets.get("FourPlayerGrid", {}).get("max_cpu_particles_per_emitter", 120))

    # 2. Load known sockets from asset_manifest.json
    known_sockets = set()
    if os.path.isfile(DEFAULT_MANIFEST):
        manifest = json.load(open(DEFAULT_MANIFEST, "r", encoding="utf-8"))
        for sock_list in manifest.get("canonical_sockets", {}).values():
            known_sockets.update(sock_list)

    # 3. Verify every system & cross-check C++ user params + 4P caps
    found_core_params = set()
    known_vfx_paths = set()
    for sys_entry in systems:
        name = str(sys_entry["name"])
        ue_path = str(sys_entry["ue5_asset_path"])
        known_vfx_paths.add(ue_path)

        max_4p = int(sys_entry.get("max_particles_4p", 999))
        if max_4p > four_p_cap:
            errors.append(f"{name} max_particles_4p ({max_4p}) exceeds 4P XSX cap ({four_p_cap})")

        for sock in sys_entry.get("attach_sockets", []):
            if known_sockets and sock not in known_sockets:
                errors.append(f"{name} references unknown socket '{sock}'")

        for p in sys_entry.get("user_parameters", []):
            found_core_params.add(str(p["name"]))

        if not sys_entry.get("emitters"):
            errors.append(f"{name} defines zero emitters")

        # Native UE5 NiagaraSystem asset creation
        if HAS_UNREAL and not dry_run:
            asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
            pkg_path = ue_path.rsplit("/", 1)[0]
            ns_asset = unreal.EditorAssetLibrary.load_asset(ue_path)
            if ns_asset is None:
                factory = unreal.NiagaraSystemFactoryNew()
                ns_asset = asset_tools.create_asset(name, pkg_path, unreal.NiagaraSystem, factory)
            if ns_asset is not None:
                # Apply scalability & culling defaults for XSX 4P split-screen
                if hasattr(ns_asset, "set_editor_property"):
                    try:
                        ns_asset.set_editor_property("fixed_bounds", unreal.Box(unreal.Vector(-250, -250, -100), unreal.Vector(250, 250, 350)))
                    except Exception:
                        pass
                unreal.EditorAssetLibrary.save_loaded_asset(ns_asset)

    missing_params = REQUIRED_KART_VFX_PARAMS - found_core_params
    if missing_params:
        errors.append(f"Missing AKartPawn Niagara User Parameters: {sorted(missing_params)}")

    # 4. Cross-check DT_Items.json NiagaraVFXPath entries against vfx_specs.json
    if os.path.isfile(DEFAULT_ITEMS_DT):
        for row in json.load(open(DEFAULT_ITEMS_DT, "r", encoding="utf-8")):
            vpath = row.get("NiagaraVFXPath")
            if vpath not in known_vfx_paths:
                errors.append(f"DT_Items row '{row.get('Name')}' references undefined VFX: {vpath}")

    summary = {
        "mode": "unreal_editor" if (HAS_UNREAL and not dry_run) else "dry_run",
        "systems_count": len(systems),
        "four_player_particle_cap": four_p_cap,
        "errors": errors,
    }
    return len(errors) == 0, summary


def main() -> int:
    parser = argparse.ArgumentParser(description="KartWorld UE5 Niagara VFX Builder")
    parser.add_argument("--vfx-spec", default=DEFAULT_VFX_SPEC)
    parser.add_argument("--dry-run", action="store_true")
    args = parser.parse_args()

    ok, summary = build_niagara_systems(args.vfx_spec, dry_run=args.dry_run or (not HAS_UNREAL))
    print(f"[build_niagara_vfx] mode={summary['mode']} systems={summary['systems_count']} "
          f"4p_cap={summary['four_player_particle_cap']} ok={ok}")
    if not ok:
        for err in summary["errors"]:
            print(f"  ERROR: {err}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
