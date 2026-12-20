#!/usr/bin/env python3
"""
KartWorld Master UE5 Editor Python Setup Orchestrator (Phase 4).

Executes the full Unreal Engine 5 art, shader, VFX, DataTable, and 4K HUD
pipeline in dependency order:
  1. Stylized Toon/PBR Materials & HLSL Post-Process (`build_materials.py`)
  2. Batch 48-Asset FBX Import + LODs + Sockets + Material Wiring (`import_assets.py`)
  3. 11 Niagara VFX Systems & XSX 4P Split-Screen Particle Budgets (`build_niagara_vfx.py`)
  4. Gameplay & Art DataTables (`DT_Racers`, `DT_Vehicles`, `DT_Tracks`, `DT_Items`)
  5. 4K Split-Screen UMG HUD & Xbox XR Overlays (`build_umg_hud.py`)

Usage inside UE5 Editor:
  UnrealEditor-Cmd.exe KartWorld.uproject -ExecutePythonScript="Tools/UnrealSetup/setup_all_ue5.py"

Usage on Linux / CI (headless validation & cross-reference audit):
  python3 Tools/UnrealSetup/setup_all_ue5.py --dry-run
"""

from __future__ import annotations

import argparse
import json
import os
import sys
from typing import Dict, List, Tuple

_THIS_DIR = os.path.dirname(os.path.abspath(__file__))
if _THIS_DIR not in sys.path:
    sys.path.insert(0, _THIS_DIR)

try:
    import unreal  # type: ignore
    HAS_UNREAL = True
except ImportError:
    unreal = None
    HAS_UNREAL = False

import build_materials  # noqa: E402
import build_niagara_vfx  # noqa: E402
import build_umg_hud  # noqa: E402
import import_assets  # noqa: E402


REPO_ROOT = os.path.abspath(os.path.join(_THIS_DIR, "..", ".."))
DATA_DIR = os.path.join(REPO_ROOT, "Content", "KartWorld", "Data")

DATATABLE_SPECS = (
    ("DT_Racers.json", "/Game/KartWorld/Data/Structs/S_KW_RacerRow.S_KW_RacerRow"),
    ("DT_Vehicles.json", "/Game/KartWorld/Data/Structs/S_KW_VehicleRow.S_KW_VehicleRow"),
    ("DT_Tracks.json", "/Game/KartWorld/Data/Structs/S_KW_TrackRow.S_KW_TrackRow"),
    ("DT_Items.json", "/Game/KartWorld/Data/Structs/S_KW_ItemRow.S_KW_ItemRow"),
)


def setup_datatables(dry_run: bool = False) -> Tuple[bool, Dict[str, object]]:
    errors: List[str] = []
    warnings: List[str] = []
    counts: Dict[str, int] = {}

    for fname, row_struct_path in DATATABLE_SPECS:
        fpath = os.path.join(DATA_DIR, fname)
        if not os.path.isfile(fpath):
            errors.append(f"Missing DataTable file: {fpath}")
            continue
        rows = json.load(open(fpath, "r", encoding="utf-8"))
        if not isinstance(rows, list) or len(rows) == 0:
            errors.append(f"DataTable {fname} must be a non-empty JSON array")
            continue
        seen_names = set()
        for r in rows:
            name = r.get("Name")
            if not name or name in seen_names:
                errors.append(f"Duplicate or missing row Name '{name}' in {fname}")
            seen_names.add(name)
        counts[fname] = len(rows)

        if HAS_UNREAL and not dry_run:
            row_struct = unreal.load_object(None, row_struct_path)
            if row_struct is None:
                msg = (
                    f"Row struct '{row_struct_path}' not found yet for {fname}; "
                    f"create UserDefinedStruct or C++ FTableRowBase before automated JSON import."
                )
                unreal.log_warning(f"[KartWorld] {msg}")
                warnings.append(msg)
                continue

            factory = unreal.CSVImportFactory()
            settings = factory.automated_import_settings
            settings.import_row_struct = row_struct
            settings.import_type = unreal.CSVImportType.ECSV_DATA_TABLE

            task = unreal.AssetImportTask()
            task.filename = fpath
            task.destination_path = "/Game/KartWorld/Data"
            task.destination_name = fname.replace(".json", "")
            task.replace_existing = True
            task.automated = True
            task.save = True
            task.factory = factory
            unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

    return len(errors) == 0, {"counts": counts, "warnings": warnings, "errors": errors}


def run_all(dry_run: bool = False) -> Tuple[bool, Dict[str, object]]:
    effective_dry = dry_run or (not HAS_UNREAL)
    steps = [
        ("1_materials", lambda: build_materials.build_all_materials(dry_run=effective_dry)),
        ("2_import_assets", lambda: import_assets.import_all_assets(import_assets.DEFAULT_MANIFEST, dry_run=effective_dry)),
        ("3_niagara_vfx", lambda: build_niagara_vfx.build_niagara_systems(build_niagara_vfx.DEFAULT_VFX_SPEC, dry_run=effective_dry)),
        ("4_datatables", lambda: setup_datatables(dry_run=effective_dry)),
        ("5_umg_hud", lambda: build_umg_hud.build_umg_hud(build_umg_hud.DEFAULT_HUD_SPEC, dry_run=effective_dry)),
    ]

    report: Dict[str, object] = {
        "mode": "unreal_editor" if not effective_dry else "dry_run",
        "steps": {},
        "all_ok": True,
    }

    for step_name, fn in steps:
        ok, info = fn()
        report["steps"][step_name] = {"ok": ok, "summary": info}
        print(f"[setup_all_ue5] {step_name}: {'PASS' if ok else 'FAIL'}")
        if not ok:
            report["all_ok"] = False
            for err in info.get("errors", []):
                print(f"  ERROR ({step_name}): {err}", file=sys.stderr)

    return bool(report["all_ok"]), report


def main() -> int:
    parser = argparse.ArgumentParser(description="KartWorld Master UE5 Setup Pipeline")
    parser.add_argument("--dry-run", action="store_true", help="Run full cross-reference validation without UE5 Editor.")
    parser.add_argument("--report-out", default="", help="Optional JSON report path.")
    args = parser.parse_args()

    ok, report = run_all(dry_run=args.dry_run)
    if args.report_out:
        os.makedirs(os.path.dirname(os.path.abspath(args.report_out)), exist_ok=True)
        with open(args.report_out, "w", encoding="utf-8") as fh:
            json.dump(report, fh, indent=2)
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
