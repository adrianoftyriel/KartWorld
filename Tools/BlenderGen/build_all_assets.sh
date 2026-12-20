#!/usr/bin/env bash
# =============================================================================
# KartWorld Procedural 3D Asset Build Runner (Phase 2)
#
# Runs all headless Blender Python (bpy) scripts under Tools/BlenderGen/ to
# produce UE5-ready FBX 7.4 + binary GLB 2.0 assets with UV maps, sockets,
# skeletal rigs, material slots, and LOD0/LOD1/LOD2 meshes under:
#   Content/KartWorld/Meshes/{Karts,Mounts,Characters,Items,Tracks}/
# plus an aggregated Content/KartWorld/Meshes/asset_manifest.json.
#
# Usage:
#   bash Tools/BlenderGen/build_all_assets.sh [--standalone] [--blender /path/to/blender] [--output-dir DIR]
# =============================================================================

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/../.." && pwd)"
OUT_DIR="${REPO_ROOT}/Content/KartWorld/Meshes"
BLENDER_BIN="${BLENDER_BIN:-}"
FORCE_STANDALONE=0

while [[ $# -gt 0 ]]; do
  case "$1" in
    --standalone|--standalone-export)
      FORCE_STANDALONE=1
      shift
      ;;
    --blender)
      BLENDER_BIN="$2"
      shift 2
      ;;
    --output-dir)
      OUT_DIR="$2"
      shift 2
      ;;
    -h|--help)
      echo "Usage: $0 [--standalone] [--blender /path/to/blender] [--output-dir DIR]"
      exit 0
      ;;
    *)
      echo "Unknown option: $1" >&2
      exit 1
      ;;
  esac
done

if [[ -z "${BLENDER_BIN}" ]] && command -v blender >/dev/null 2>&1; then
  BLENDER_BIN="$(command -v blender)"
fi

MODE="blender"
if [[ "${FORCE_STANDALONE}" -eq 1 ]] || [[ -z "${BLENDER_BIN}" ]]; then
  MODE="standalone"
fi

echo "================================================================="
echo " KartWorld Phase 2 Procedural Asset Pipeline"
echo " Repo Root : ${REPO_ROOT}"
echo " Output Dir: ${OUT_DIR}"
if [[ "${MODE}" == "blender" ]]; then
  echo " Backend   : Native Blender (${BLENDER_BIN})"
else
  echo " Backend   : Standalone Python FBX 7.4 / GLB 2.0 Fallback"
  if [[ -z "${BLENDER_BIN}" ]]; then
    echo " Note      : 'blender' not found in PATH; using pure-Python exporter."
  fi
fi
echo "================================================================="

mkdir -p "${OUT_DIR}/Karts" "${OUT_DIR}/Mounts" "${OUT_DIR}/Characters" \
         "${OUT_DIR}/Items" "${OUT_DIR}/Tracks/Canada" \
         "${OUT_DIR}/Tracks/Scotland" "${OUT_DIR}/Tracks/Brazil"

TMP_DIR="$(mktemp -d)"
trap 'rm -rf "${TMP_DIR}"' EXIT

SCRIPTS=(
  "generate_karts.py"
  "generate_mounts.py"
  "generate_characters.py"
  "generate_items.py"
  "generate_track_pieces.py"
)

cd "${REPO_ROOT}"

for script_name in "${SCRIPTS[@]}"; do
  script_path="${SCRIPT_DIR}/${script_name}"
  cat_manifest="${TMP_DIR}/${script_name%.py}.json"
  echo ""
  echo "--- Running ${script_name} ---"
  if [[ "${MODE}" == "blender" ]]; then
    "${BLENDER_BIN}" --background --factory-startup --python-exit-code 1 \
      --python "${script_path}" -- \
      --output-dir "${OUT_DIR}" \
      --manifest-out "${cat_manifest}"
  else
    python3 "${script_path}" \
      --standalone-export \
      --output-dir "${OUT_DIR}" \
      --manifest-out "${cat_manifest}"
  fi
done

echo ""
echo "--- Aggregating asset_manifest.json & verifying all exports ---"
python3 - "${REPO_ROOT}" "${OUT_DIR}" "${TMP_DIR}" "${SCRIPT_DIR}" "${MODE}" <<'PYEOF'
import json
import os
import sys

repo_root, out_dir, tmp_dir, script_dir, mode = sys.argv[1:6]
sys.path.insert(0, script_dir)
from kartworld_bpy_utils import (
    CHARACTER_SOCKETS,
    ITEM_SOCKETS,
    KART_SOCKETS,
    MOUNT_SOCKETS,
    TRACK_SOCKETS,
)
from standalone_exporter import verify_exported_pair

order = [
    "generate_karts.json",
    "generate_mounts.json",
    "generate_characters.json",
    "generate_items.json",
    "generate_track_pieces.json",
]

all_assets = []
counts = {}
for fname in order:
    p = os.path.join(tmp_dir, fname)
    with open(p, "r", encoding="utf-8") as fh:
        entries = json.load(fh)
    for entry in entries:
        all_assets.append(entry)
        cat = entry["category"]
        counts[cat] = counts.get(cat, 0) + 1

# Verify every exported FBX + GLB pair
failures = []
for entry in all_assets:
    fbx_abs = os.path.join(repo_root, entry["fbx_path"])
    glb_abs = os.path.join(repo_root, entry["glb_path"])
    res = verify_exported_pair(fbx_abs, glb_abs)
    if not res["ok"]:
        failures.append((entry["name"], res["errors"]))

if failures:
    print("ASSET VERIFICATION FAILED:", file=sys.stderr)
    for name, errs in failures:
        print(f"  - {name}: {errs}", file=sys.stderr)
    sys.exit(1)

manifest = {
    "schema_version": "1.0.0",
    "project": "KartWorld",
    "generator_mode": mode,
    "coordinate_system": {
        "fbx": "UE5 centimeters, +Z Up, -Y Forward (maps to UE5 +X Forward)",
        "glb": "glTF 2.0 meters, +Y Up, right-handed",
    },
    "canonical_sockets": {
        "Karts": list(KART_SOCKETS),
        "Mounts": list(MOUNT_SOCKETS),
        "Characters": list(CHARACTER_SOCKETS),
        "Items": list(ITEM_SOCKETS),
        "Tracks": list(TRACK_SOCKETS),
    },
    "total_assets": len(all_assets),
    "counts_by_category": counts,
    "assets": all_assets,
}

manifest_path = os.path.join(out_dir, "asset_manifest.json")
with open(manifest_path, "w", encoding="utf-8") as fh:
    json.dump(manifest, fh, indent=2)

print(f"SUCCESS: Verified {len(all_assets)} assets ({len(all_assets)*2} FBX/GLB files).")
print(f"Counts: {counts}")
print(f"Manifest written to: {os.path.relpath(manifest_path, repo_root)}")
PYEOF
