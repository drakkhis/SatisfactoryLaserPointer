#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=tools/env.sh
source "${SCRIPT_DIR}/env.sh"

ARCHIVE_SRC="${SML_ROOT}/Saved/ArchivedPlugins/LaserPointer"

echo "=== [1/4] Running C++20 LaserPointer core tests ==="
"${REPO_ROOT}/tools/run_tests.sh"

if [[ ! -f "${PLUGIN_DIR}/Binaries/Linux/libUnrealEditor-LaserPointer.so" ]]; then
  echo "=== [1.5/4] Building Linux UnrealEditor module for LaserPointer ==="
  "${REPO_ROOT}/tools/build_editor.sh"
fi

echo "=== [2/4] Verifying v2.0.1 runtime assets in ${PLUGIN_DIR}/Content ==="
REQUIRED_ASSETS=(
  "Equipment/SM_LaserPointer.uasset"
  "Equipment/M_LaserPointerBody.uasset"
  "Equipment/M_LaserPointerLens.uasset"
  "VFX/SM_LaserBeam.uasset"
  "VFX/SM_LaserDot.uasset"
  "VFX/M_LaserBeam.uasset"
  "VFX/M_LaserDot.uasset"
  "Input/IA_LaserPointer_Toggle.uasset"
  "Input/MC_LaserPointer.uasset"
  "UI/T_Icon_LaserPointer_256.uasset"
  "UI/T_Icon_LaserPointer_512.uasset"
  "Audio/SW_LaserToggleOn.uasset"
  "Audio/SW_LaserToggleOff.uasset"
  "Animation/Anim_LaserPointerIdle_1P.uasset"
  "Animation/Anim_LaserPointerIdle_3P.uasset"
)
for asset in "${REQUIRED_ASSETS[@]}"; do
  if [[ ! -f "${PLUGIN_DIR}/Content/${asset}" ]]; then
    echo "ERROR: Missing ${PLUGIN_DIR}/Content/${asset}. Run ./tools/build_assets.sh first." >&2
    exit 1
  fi
done
NON_UASSET="$(find "${PLUGIN_DIR}/Content" -type f ! -name "*.uasset")"
if [[ -n "${NON_UASSET}" ]]; then
  echo "ERROR: Non-.uasset file(s) found inside ${PLUGIN_DIR}/Content:" >&2
  echo "${NON_UASSET}" >&2
  exit 1
fi

echo "=== [3/4] Packaging LaserPointer for Windows, WindowsServer, LinuxServer ==="
UE_WINE_MSVC="${UE_WINE_MSVC}" \
WINE_MSVC_SHORT_PREFIX="${SML_ROOT}" \
WINE_MSVC_SHORT_DRIVE="s" \
WINEDLLOVERRIDES="${WINEDLLOVERRIDES}" \
"${UE_RUN_UAT}" \
  -ScriptsForProject="${UPROJECT}" \
  PackagePlugin \
  -project="${UPROJECT}" \
  -clientconfig=Shipping \
  -serverconfig=Shipping \
  -utf8output \
  -DLCName=LaserPointer \
  -build \
  -platform=Win64 \
  -server \
  -serverplatform=Win64+Linux \
  -nocompileeditor \
  -installed \
  -merge

echo "=== [4/4] Staging release archives to ${DIST_DIR} ==="
mkdir -p "${DIST_DIR}"
rm -f "${DIST_DIR}"/LaserPointer*.zip "${DIST_DIR}"/LaserPointer*.smod
cp -v "${ARCHIVE_SRC}"/LaserPointer*.zip "${DIST_DIR}/"

SEMVER="$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["SemVersion"])' "${PLUGIN_DIR}/LaserPointer.uplugin")"
if [[ -f "${DIST_DIR}/LaserPointer.zip" ]]; then
  cp -v "${DIST_DIR}/LaserPointer.zip" "${DIST_DIR}/LaserPointer-${SEMVER}.smod"
fi

echo "Done. Archives staged in ${DIST_DIR}."
