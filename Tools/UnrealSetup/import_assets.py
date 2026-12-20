#!/usr/bin/env python3
"""
KartWorld UE5 Editor Batch Asset & DataTable Importer (Phase 4).

Reads Content/KartWorld/Meshes/asset_manifest.json and batch-imports all 48
procedural FBX assets (Karts, Mounts, Characters, Items, Track Pieces) into
Unreal Engine 5 with:
  - Proper StaticMesh vs SkeletalMesh classification (armature/bones detection)
  - LOD0/LOD1/LOD2 import (`import_mesh_lods = True`)
  - UE5 Sockets (`SOCKET_*`) preserved
  - Simple convex/box collision generation
  - Automatic `MI_KW_*` stylized toon material instance assignment
  - Batch import of Content/KartWorld/Data/DT_*.json DataTables

Runs natively inside Unreal Editor Python (`UnrealEditor-Cmd.exe ... -ExecutePythonScript`)
OR in `--dry-run` validation mode on Linux/CI without Unreal installed.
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
DEFAULT_MANIFEST = os.path.join(REPO_ROOT, "Content", "KartWorld", "Meshes", "asset_manifest.json")
DEFAULT_DATA_DIR = os.path.join(REPO_ROOT, "Content", "KartWorld", "Data")

# Mapping from asset name prefix / theme to stylized UE5 Material Instance path
MATERIAL_ASSIGNMENT_RULES: Dict[str, str] = {
    "SK_Kart_MiningCart": "/Game/KartWorld/Materials/Instances/MI_KW_Kart_MiningCart.MI_KW_Kart_MiningCart",
    "SK_Kart_LogFlume": "/Game/KartWorld/Materials/Instances/MI_KW_Kart_LogFlume.MI_KW_Kart_LogFlume",
    "SK_Kart_BagpipeRocket": "/Game/KartWorld/Materials/Instances/MI_KW_Tartan_HighlandRed.MI_KW_Tartan_HighlandRed",
    "SK_Kart_ArgyleBuggy": "/Game/KartWorld/Materials/Instances/MI_KW_Argyle_ThistleNavy.MI_KW_Argyle_ThistleNavy",
    "SK_Kart_SoccerTurbo": "/Game/KartWorld/Materials/Instances/MI_KW_Kart_SoccerTurbo.MI_KW_Kart_SoccerTurbo",
    "SK_Kart_CocoBuggy": "/Game/KartWorld/Materials/Instances/MI_KW_Kart_CocoBuggy.MI_KW_Kart_CocoBuggy",
    "SM_Track_CA_BoostPad": "/Game/KartWorld/Materials/Instances/MI_KW_BoostPad_Canada.MI_KW_BoostPad_Canada",
    "SM_Track_SC_TartanBoostPad": "/Game/KartWorld/Materials/Instances/MI_KW_BoostPad_ScotlandTartan.MI_KW_BoostPad_ScotlandTartan",
    "SM_Track_BR_BoostPad": "/Game/KartWorld/Materials/Instances/MI_KW_BoostPad_BrazilSamba.MI_KW_BoostPad_BrazilSamba",
    "SM_Track_CA_IceRiverBridge": "/Game/KartWorld/Materials/Instances/MI_KW_IceRiver.MI_KW_IceRiver",
    "SM_Track_CA_MapleSyrupVat": "/Game/KartWorld/Materials/Instances/MI_KW_MapleSyrup.MI_KW_MapleSyrup",
    "SM_Item_MapleSyrupSlick": "/Game/KartWorld/Materials/Instances/MI_KW_MapleSyrup.MI_KW_MapleSyrup",
    "SM_Item_TartanShield": "/Game/KartWorld/Materials/Instances/MI_KW_Tartan_ShieldGlow.MI_KW_Tartan_ShieldGlow",
    "SM_Track_BR_CarnivalFloat": "/Game/KartWorld/Materials/Instances/MI_KW_CarnivalGlitter.MI_KW_CarnivalGlitter",
}


def resolve_material_instance(asset_entry: Dict[str, object]) -> str:
    name = str(asset_entry["name"])
    if name in MATERIAL_ASSIGNMENT_RULES:
        return MATERIAL_ASSIGNMENT_RULES[name]
    cat = str(asset_entry["category"])
    theme = str(asset_entry.get("theme", "Global"))
    if cat == "Characters":
        short = name.replace("SK_Char_", "")
        return f"/Game/KartWorld/Materials/Instances/MI_KW_Char_{short}.MI_KW_Char_{short}"
    if cat == "Mounts":
        short = name.replace("SK_Mount_", "")
        return f"/Game/KartWorld/Materials/Instances/MI_KW_Mount_{short}.MI_KW_Mount_{short}"
    return f"/Game/KartWorld/Materials/Instances/MI_KW_Toon_{theme}.MI_KW_Toon_{theme}"


def _build_ue5_fbx_options(is_skeletal: bool, category: str) -> object:
    opts = unreal.FbxImportUI()
    opts.import_mesh = True
    opts.import_materials = False  # We assign stylized MI_KW_* material instances directly
    opts.import_textures = False
    opts.import_animations = False
    opts.automated_import_should_detect_type = False
    opts.import_as_skeletal = is_skeletal

    if is_skeletal:
        opts.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
        opts.skeletal_mesh_import_data.import_mesh_lo_ds = True
        opts.skeletal_mesh_import_data.normal_import_method = unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
        opts.skeletal_mesh_import_data.convert_scene = True
    else:
        opts.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
        opts.static_mesh_import_data.combine_meshes = False
        opts.static_mesh_import_data.import_mesh_lo_ds = True
        opts.static_mesh_import_data.auto_generate_collision = True
        opts.static_mesh_import_data.generate_lightmap_u_vs = (category == "Tracks")
        opts.static_mesh_import_data.normal_import_method = unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
        opts.static_mesh_import_data.convert_scene = True
    return opts


def import_all_assets(manifest_path: str, dry_run: bool = False) -> Tuple[bool, Dict[str, object]]:
    with open(manifest_path, "r", encoding="utf-8") as fh:
        manifest = json.load(fh)

    assets: List[Dict[str, object]] = manifest.get("assets", [])
    errors: List[str] = []
    imported: List[Dict[str, object]] = []
    tasks = []

    for entry in assets:
        fbx_abs = os.path.join(REPO_ROOT, str(entry["fbx_path"]))
        if not os.path.isfile(fbx_abs):
            errors.append(f"Missing FBX file: {fbx_abs}")
            continue
        ue_path = str(entry["ue5_asset_path"])
        dest_pkg = ue_path.rsplit("/", 1)[0]
        is_skeletal = len(entry.get("bones", [])) > 0
        mat_path = resolve_material_instance(entry)

        record = {
            "name": entry["name"],
            "fbx_abs": fbx_abs,
            "dest_package": dest_pkg,
            "ue5_asset_path": ue_path,
            "is_skeletal": is_skeletal,
            "assigned_material": mat_path,
            "lod_tris": entry.get("lods", {}),
            "socket_count": len(entry.get("sockets", [])),
        }
        imported.append(record)

        if HAS_UNREAL and not dry_run:
            task = unreal.AssetImportTask()
            task.filename = fbx_abs
            task.destination_path = dest_pkg
            task.destination_name = str(entry["name"])
            task.replace_existing = True
            task.automated = True
            task.save = True
            task.options = _build_ue5_fbx_options(is_skeletal, str(entry["category"]))
            tasks.append((task, record))

    if HAS_UNREAL and not dry_run and tasks:
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t for t, _ in tasks])
        for _, rec in tasks:
            asset_obj = unreal.EditorAssetLibrary.load_asset(rec["ue5_asset_path"])
            mat_obj = unreal.EditorAssetLibrary.load_asset(rec["assigned_material"])
            if asset_obj and mat_obj:
                if rec["is_skeletal"]:
                    mats = asset_obj.get_editor_property("materials")
                    for idx in range(len(mats)):
                        mats[idx].material_interface = mat_obj
                    asset_obj.set_editor_property("materials", mats)
                else:
                    num_slots = len(asset_obj.get_editor_property("static_materials"))
                    for idx in range(num_slots):
                        asset_obj.set_material(idx, mat_obj)
                unreal.EditorAssetLibrary.save_loaded_asset(asset_obj)

    # Validate DataTable cross-references against asset_manifest.json
    known_ue_paths = {str(a["ue5_asset_path"]) for a in assets}
    for dt_name, path_fields in (
        ("DT_Racers.json", ("CharacterMeshPath",)),
        ("DT_Vehicles.json", ("MeshPath",)),
        ("DT_Items.json", ("MeshPath",)),
        ("DT_Tracks.json", ("BoostPadMeshPath", "RoadMeshPaths", "HazardMeshPaths", "PropMeshPaths")),
    ):
        dt_file = os.path.join(DEFAULT_DATA_DIR, dt_name)
        if not os.path.isfile(dt_file):
            errors.append(f"Missing DataTable JSON: {dt_file}")
            continue
        rows = json.load(open(dt_file, "r", encoding="utf-8"))
        for row in rows:
            for field in path_fields:
                val = row.get(field)
                paths = val if isinstance(val, list) else ([val] if val else [])
                for p in paths:
                    if p not in known_ue_paths:
                        errors.append(f"{dt_name} row '{row.get('Name')}' references unknown mesh: {p}")

    summary = {
        "mode": "unreal_editor" if (HAS_UNREAL and not dry_run) else "dry_run",
        "assets_processed": len(imported),
        "skeletal_count": sum(1 for r in imported if r["is_skeletal"]),
        "static_count": sum(1 for r in imported if not r["is_skeletal"]),
        "errors": errors,
    }
    return len(errors) == 0, summary


def main() -> int:
    parser = argparse.ArgumentParser(description="KartWorld UE5 Batch Asset Importer")
    parser.add_argument("--manifest", default=DEFAULT_MANIFEST)
    parser.add_argument("--dry-run", action="store_true")
    args = parser.parse_args()

    ok, summary = import_all_assets(args.manifest, dry_run=args.dry_run or (not HAS_UNREAL))
    print(f"[import_assets] mode={summary['mode']} assets={summary['assets_processed']} "
          f"(skeletal={summary['skeletal_count']}, static={summary['static_count']}) ok={ok}")
    if not ok:
        for err in summary["errors"]:
            print(f"  ERROR: {err}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
