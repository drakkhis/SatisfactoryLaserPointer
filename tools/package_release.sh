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

echo "=== [2/4] Verifying VFX assets in ${PLUGIN_DIR}/Content/VFX ==="
for asset in M_LaserBeam.uasset M_LaserDot.uasset NS_LaserBeam.uasset; do
  if [[ ! -f "${PLUGIN_DIR}/Content/VFX/${asset}" ]]; then
    echo "ERROR: Missing ${PLUGIN_DIR}/Content/VFX/${asset}. Run ./tools/build_vfx.sh first." >&2
    exit 1
  fi
done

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
