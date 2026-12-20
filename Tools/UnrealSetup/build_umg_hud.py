#!/usr/bin/env python3
"""
KartWorld UE5 4K Split-Screen UMG HUD Builder & C++ Binding Validator (Phase 4).

Reads Content/KartWorld/Data/hud_layout_4k.json and builds:
  - /Game/KartWorld/UI/HUD/WBP_KartHUD (parented to C++ /Script/KartWorld.KartHUDWidget,
    attached per LocalPlayer via AddToPlayerScreen(10), wrapped in Xbox 5% USafeZone)
  - /Game/KartWorld/UI/Overlays/WBP_PauseMenu (global AddToViewport(100))
  - /Game/KartWorld/UI/Overlays/WBP_ControllerDisconnectModal (global AddToViewport(120))
  - /Game/KartWorld/UI/Overlays/WBP_PodiumResults (global AddToViewport(90))

In `--dry-run` mode (or outside UE5 Editor), validates 100% alignment between:
  - `Content/KartWorld/Data/hud_layout_4k.json`
  - `Source/KartWorld/Public/KartHUDWidget.h` (all 17 BlueprintImplementableEvents & 6 getters)
  - `Source/KartWorld/Public/KartTypes.h` (all 4 EKartSplitScreenMode values + DataTable enums)
"""

from __future__ import annotations

import argparse
import json
import os
import re
import sys
from typing import Dict, List, Tuple

try:
    import unreal  # type: ignore
    HAS_UNREAL = True
except ImportError:
    unreal = None
    HAS_UNREAL = False


REPO_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
DEFAULT_HUD_SPEC = os.path.join(REPO_ROOT, "Content", "KartWorld", "Data", "hud_layout_4k.json")
HUD_HEADER_PATH = os.path.join(REPO_ROOT, "Source", "KartWorld", "Public", "KartHUDWidget.h")
TYPES_HEADER_PATH = os.path.join(REPO_ROOT, "Source", "KartWorld", "Public", "KartTypes.h")
DATA_DIR = os.path.join(REPO_ROOT, "Content", "KartWorld", "Data")


def _extract_cpp_enum_values(header_text: str, enum_name: str) -> List[str]:
    m = re.search(rf"enum\s+class\s+{enum_name}\s*:\s*\w+\s*\{{(.*?)\}};", header_text, re.S)
    if not m:
        return []
    body = m.group(1)
    vals = []
    for line in body.splitlines():
        line = re.sub(r"//.*", "", line).strip()
        if not line:
            continue
        tok = re.split(r"[\s,=]+", line)[0]
        if tok:
            vals.append(tok)
    return vals


def validate_cpp_alignment(hud_spec: Dict[str, object]) -> List[str]:
    errors: List[str] = []

    # 1. Verify all 17 BlueprintImplementableEvents & 6 getters against KartHUDWidget.h
    if os.path.isfile(HUD_HEADER_PATH):
        hud_hdr = open(HUD_HEADER_PATH, "r", encoding="utf-8").read()
        per_player = dict(hud_spec.get("per_player_widget", {}))

        for evt_sig in per_player.get("bound_cpp_events", []):
            evt_name = str(evt_sig).split("(")[0].strip()
            if f"void {evt_name}(" not in hud_hdr:
                errors.append(f"HUD spec event '{evt_name}' not found in KartHUDWidget.h")

        for getter in per_player.get("bound_cpp_getters", []):
            if f"{getter}(" not in hud_hdr:
                errors.append(f"HUD spec getter '{getter}' not found in KartHUDWidget.h")

        # Also verify every BlueprintImplementableEvent in KartHUDWidget.h is covered by hud_layout_4k.json
        cpp_events = re.findall(
            r"UFUNCTION\([^)]*BlueprintImplementableEvent[^)]*\)\s+void\s+(\w+)\s*\(",
            hud_hdr,
        )
        spec_event_names = {str(s).split("(")[0].strip() for s in per_player.get("bound_cpp_events", [])}
        for ce in cpp_events:
            if ce not in spec_event_names:
                errors.append(f"KartHUDWidget.h event '{ce}' missing from hud_layout_4k.json")

    # 2. Verify split-screen modes & DataTable row keys match KartTypes.h enums
    if os.path.isfile(TYPES_HEADER_PATH):
        types_hdr = open(TYPES_HEADER_PATH, "r", encoding="utf-8").read()
        split_modes = _extract_cpp_enum_values(types_hdr, "EKartSplitScreenMode")
        for sm in split_modes:
            if sm not in hud_spec.get("split_screen_profiles", {}):
                errors.append(f"EKartSplitScreenMode::{sm} missing from hud_layout_4k.json split_screen_profiles")

        dt_enum_checks = [
            ("DT_Racers.json", "Name", "EKartRacerId"),
            ("DT_Tracks.json", "Name", "EKartTrackId"),
            ("DT_Items.json", "Name", "EKartItemType"),
        ]
        for dt_file, field, enum_name in dt_enum_checks:
            full = os.path.join(DATA_DIR, dt_file)
            if not os.path.isfile(full):
                errors.append(f"Missing {dt_file}")
                continue
            valid_vals = set(_extract_cpp_enum_values(types_hdr, enum_name)) - {"None"}
            rows = json.load(open(full, "r", encoding="utf-8"))
            row_vals = {str(r[field]) for r in rows}
            if row_vals != valid_vals:
                errors.append(f"{dt_file} row names {sorted(row_vals)} != {enum_name} {sorted(valid_vals)}")

        # Check DT_Vehicles covers all EKartVehicleId + EKartMountId (excluding None)
        veh_full = os.path.join(DATA_DIR, "DT_Vehicles.json")
        if os.path.isfile(veh_full):
            valid_veh = (set(_extract_cpp_enum_values(types_hdr, "EKartVehicleId")) |
                         set(_extract_cpp_enum_values(types_hdr, "EKartMountId"))) - {"None"}
            rows = json.load(open(veh_full, "r", encoding="utf-8"))
            row_vals = {str(r["Name"]) for r in rows}
            if row_vals != valid_veh:
                errors.append(f"DT_Vehicles.json row names {sorted(row_vals)} != Vehicle+Mount enums {sorted(valid_veh)}")

    return errors


def _create_widget_blueprint_ue5(asset_path: str, parent_cpp_class_path: str) -> None:
    if unreal.EditorAssetLibrary.does_asset_exist(asset_path):
        return
    pkg_path, asset_name = asset_path.rsplit("/", 1)
    asset_name = asset_name.split(".")[0]
    factory = unreal.WidgetBlueprintFactory()
    parent_cls = unreal.load_class(None, parent_cpp_class_path)
    if parent_cls is not None:
        factory.set_editor_property("parent_class", parent_cls)
    wbp = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        asset_name, pkg_path, unreal.WidgetBlueprint, factory
    )
    if wbp is not None:
        unreal.EditorAssetLibrary.save_loaded_asset(wbp)


def build_umg_hud(
    hud_spec_path: str = DEFAULT_HUD_SPEC,
    dry_run: bool = False,
) -> Tuple[bool, Dict[str, object]]:
    with open(hud_spec_path, "r", encoding="utf-8") as fh:
        hud_spec = json.load(fh)

    errors = validate_cpp_alignment(hud_spec)

    # Check 4K reference resolution & 5% Xbox title-safe margin
    ref_res = hud_spec.get("reference_resolution", {})
    if ref_res.get("width") != 3840 or ref_res.get("height") != 2160:
        errors.append(f"Expected 3840x2160 reference resolution, got {ref_res}")
    if float(hud_spec.get("xbox_title_safe_margin_percent", 0.0)) < 5.0:
        errors.append("xbox_title_safe_margin_percent must be >= 5.0% for Xbox XR compliance")

    per_player = hud_spec.get("per_player_widget", {})
    overlays = hud_spec.get("global_overlay_widgets", [])

    if HAS_UNREAL and not dry_run and not errors:
        _create_widget_blueprint_ue5(
            str(per_player["asset_path"]),
            str(per_player["parent_cpp_class"]),
        )
        for ov in overlays:
            _create_widget_blueprint_ue5(
                str(ov["asset_path"]),
                "/Script/UMG.UserWidget",
            )

    summary = {
        "mode": "unreal_editor" if (HAS_UNREAL and not dry_run) else "dry_run",
        "per_player_widgets": len(per_player.get("widgets", [])),
        "global_overlays": len(overlays),
        "split_screen_profiles": len(hud_spec.get("split_screen_profiles", {})),
        "bound_events": len(per_player.get("bound_cpp_events", [])),
        "errors": errors,
    }
    return len(errors) == 0, summary


def main() -> int:
    parser = argparse.ArgumentParser(description="KartWorld UE5 4K Split-Screen UMG HUD Builder")
    parser.add_argument("--hud-spec", default=DEFAULT_HUD_SPEC)
    parser.add_argument("--dry-run", action="store_true")
    args = parser.parse_args()

    ok, summary = build_umg_hud(args.hud_spec, dry_run=args.dry_run or (not HAS_UNREAL))
    print(f"[build_umg_hud] mode={summary['mode']} widgets={summary['per_player_widgets']} "
          f"overlays={summary['global_overlays']} bound_events={summary['bound_events']} ok={ok}")
    if not ok:
        for err in summary["errors"]:
            print(f"  ERROR: {err}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
