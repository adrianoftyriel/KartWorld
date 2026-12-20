#!/usr/bin/env bash
# =============================================================================
# strip-upstream-ip.sh
#
# Removes the upstream Nintendo / Mario Kart IP quarantine set (see
# Docs/IP_Quarantine_Report.md) from the KartWorld repository.
#
#   Default            : DRY-RUN. Lists what WOULD be deleted. Deletes nothing.
#   --execute          : actually delete (git rm inside a git work tree, else rm).
#   --yes              : skip the interactive "type DELETE" confirmation
#                        (required for non-interactive --execute).
#   --root <dir>       : repo root (default: parent of this script's directory).
#   --list-only        : print only the resolved file list (one path per line).
#   -h | --help
#
# WARNING: Blueprints/maps that still reference these assets (WBP_InGame,
# L_BootScreen, GM, BP_KartController, ...) will show broken references until
# they are rebuilt. Content/Exported/Inputs/IMC_MarioKart.uasset MUST be
# replaced by IMC_KartDriving before/with deletion.
# =============================================================================
set -euo pipefail
export LC_ALL=C.UTF-8 2>/dev/null || export LC_ALL=C

EXECUTE=0
ASSUME_YES=0
LIST_ONLY=0
ROOT=""

usage() { sed -n '2,20p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; }

while [[ $# -gt 0 ]]; do
  case "$1" in
    --execute|-Execute) EXECUTE=1 ;;
    --dry-run|-n|-DryRun) EXECUTE=0 ;;
    --yes|-y) ASSUME_YES=1 ;;
    --list-only) LIST_ONLY=1 ;;
    --root) shift; ROOT="${1:?--root needs a directory}" ;;
    -h|--help) usage; exit 0 ;;
    *) echo "Unknown argument: $1" >&2; usage >&2; exit 2 ;;
  esac
  shift
done

if [[ -z "$ROOT" ]]; then
  ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
fi
cd "$ROOT"

if [[ ! -d Content ]]; then
  echo "ERROR: '$ROOT' does not look like the KartWorld root (no Content/)." >&2
  exit 2
fi

IN_GIT=0
if command -v git >/dev/null 2>&1 && git rev-parse --is-inside-work-tree >/dev/null 2>&1; then
  IN_GIT=1
fi

# --- Quarantine list (verified against the tree; see Docs/IP_Quarantine_Report.md)
# Whole directories (everything beneath is removed).
QUARANTINE_DIRS=(
  "Content/Characters/TanookiMario"
  "Content/Characters/Koopa"
  "Content/Exported/TanookiKart"
  "Content/Exported/Tyres/Monster"
  "Content/Exported/Sounds/Karts"
  "Content/Track"
  "Content/Level/_GENERATED/xpsa0"
)
# Individual files and shell globs (globs are expanded against the work tree).
QUARANTINE_FILES=(
  "Content/Blueprints/Characters/BP_Koopa_Pawn.uasset"
  "Content/Exported/BP_InGameTanooki.uasset"
  "Content/Exported/Inputs/IMC_MarioKart.uasset"   # replace with IMC_KartDriving
  "Content/Level/BowsersCastle.umap"
  "Content/M_bowserflag.uasset"
  "Content/UI/BootScreen/Textures/T_title_screen_mario_bg.uasset"
  "Content/UI/BootScreen/NewRodin_Pro_B*"          # NewRodin_Pro_B + F_ variants below
  "Content/UI/BootScreen/F_NewRodin_Pro_B*"
  "Content/UI/EndGame/MarioKart.uasset"
  "Content/UI/InGame/T_Mushroom_*.uasset"
  "Content/UI/InGame/다운로드.uasset"               # non-ASCII upstream filename ("download")
  "MarioKart.png"
)

# --- Resolve to a concrete, de-duplicated file list --------------------------
PLAN="$(mktemp)"; HITS="$(mktemp)"; trap 'rm -f "$PLAN" "$HITS"' EXIT
shopt -s nullglob

{
  for d in "${QUARANTINE_DIRS[@]}"; do
    if [[ -d "$d" ]]; then find "$d" -type f; fi
  done
  for f in "${QUARANTINE_FILES[@]}"; do
    for m in $f; do   # intentional glob expansion; no quoting
      if [[ -f "$m" ]]; then printf '%s\n' "$m"; fi
    done
  done
  true
} | sort -u > "$PLAN"

TOTAL="$(wc -l < "$PLAN" | tr -d ' ')"

if [[ "$LIST_ONLY" -eq 1 ]]; then
  cat "$PLAN"
  exit 0
fi

echo "KartWorld upstream-IP quarantine"
echo "  root      : $ROOT"
echo "  git tree  : $([[ $IN_GIT -eq 1 ]] && echo yes '(git rm)' || echo no '(rm)')"
echo "  mode      : $([[ $EXECUTE -eq 1 ]] && echo EXECUTE || echo 'DRY-RUN (nothing will be deleted)')"
echo
echo "Per-item match counts:"
for d in "${QUARANTINE_DIRS[@]}"; do
  n=0; [[ -d "$d" ]] && n="$(find "$d" -type f | wc -l | tr -d ' ')"
  printf '  %5s  %s/  (dir)\n' "$n" "$d"
done
for f in "${QUARANTINE_FILES[@]}"; do
  n=0; for m in $f; do [[ -f "$m" ]] && n=$((n+1)); done
  printf '  %5s  %s\n' "$n" "$f"
done
echo
echo "Total unique files: $TOTAL"

if [[ "$EXECUTE" -eq 0 ]]; then
  echo
  echo "Individual files that WOULD be removed (directory contents summarised above;"
  echo "use --list-only for all $TOTAL paths):"
  DIR_RE="^($(printf '%s/|' "${QUARANTINE_DIRS[@]}" | sed 's/|$//'))"
  { grep -vE "$DIR_RE" "$PLAN" || true; } | sed 's/^/  - /'
fi

# --- Residual scan: keyword hits in Content/ that are NOT in the plan --------
find Content -type f 2>/dev/null \
  | grep -iE 'mario|bowser|koopa|tanooki|mushroom|nintendo|rodin|pikmin|boswer|koopastat|ukc_' \
  | sort -u > "$HITS" || true
RESIDUAL="$(comm -13 "$PLAN" "$HITS" | sed 's/^/  ? /')"
if [[ -n "$RESIDUAL" ]]; then
  echo
  echo "Keyword hits NOT covered by the quarantine list (review manually):"
  echo "$RESIDUAL"
fi

echo
echo "NOTE: replace Content/Exported/Inputs/IMC_MarioKart with IMC_KartDriving and"
echo "      rebuild WBP_InGame / L_BootScreen / GM / BP_KartController references first."

if [[ "$EXECUTE" -eq 0 ]]; then
  echo
  echo "Dry-run only. Re-run with --execute (and --yes for non-interactive) to delete."
  exit 0
fi

# --- Execute -----------------------------------------------------------------
if [[ "$ASSUME_YES" -ne 1 ]]; then
  if [[ ! -t 0 ]]; then
    echo "ERROR: --execute without a TTY requires --yes." >&2
    exit 3
  fi
  read -r -p "Type DELETE to remove $TOTAL files: " ans
  [[ "$ans" == "DELETE" ]] || { echo "Aborted."; exit 3; }
fi

mkdir -p Saved/Logs
MANIFEST="Saved/Logs/strip-upstream-ip-$(date -u +%Y%m%dT%H%M%SZ).txt"
cp "$PLAN" "$MANIFEST"

removed=0
while IFS= read -r p; do
  [[ -e "$p" ]] || continue
  if [[ "$IN_GIT" -eq 1 ]] && git ls-files --error-unmatch -- "$p" >/dev/null 2>&1; then
    git rm -q -f -- "$p"
  else
    rm -f -- "$p"
  fi
  removed=$((removed+1))
done < "$PLAN"

# Remove directories left empty (git already prunes tracked ones).
for d in "${QUARANTINE_DIRS[@]}" Content/Exported/Tyres Content/Exported/Sounds Content/Characters Content/Blueprints/Characters; do
  [[ -d "$d" ]] && find "$d" -depth -type d -empty -delete 2>/dev/null || true
done

echo "Removed $removed / $TOTAL files. Manifest: $MANIFEST"
echo "Review with: git status --short | head; then commit manually."
