#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=tools/env.sh
source "${SCRIPT_DIR}/env.sh"

echo "=== [1/4] Generating Blender equipment/VFX FBXs and studio icons ==="
blender --background --python-exit-code 1 --python "${REPO_ROOT}/tools/generate_equipment_models.py"

echo "=== [2/4] Generating LaserPointer toggle WAV sound assets ==="
python3 "${REPO_ROOT}/tools/generate_audio_assets.py"

echo "=== [3/4] Importing, building, and validating UE5 assets headless ==="
if [[ ! -f "${PLUGIN_DIR}/Binaries/Linux/libUnrealEditor-LaserPointer.so" ]]; then
  "${REPO_ROOT}/tools/build_editor.sh"
fi

"${UE_EDITOR_CMD}" \
  "${UPROJECT}" \
  -run=pythonscript \
  -script="${REPO_ROOT}/tools/import_laser_assets.py" \
  -unattended \
  -nop4 \
  -nosplash \
  -NullRHI \
  -AllowCommandletAudio

echo "=== [4/4] Verifying all 15 .uasset files and Content purity ==="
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
    echo "ERROR: Missing expected UE asset ${PLUGIN_DIR}/Content/${asset}" >&2
    exit 1
  fi
done

NON_UASSET="$(find "${PLUGIN_DIR}/Content" -type f ! -name "*.uasset")"
if [[ -n "${NON_UASSET}" ]]; then
  echo "ERROR: Found non-.uasset file(s) inside ${PLUGIN_DIR}/Content:" >&2
  echo "${NON_UASSET}" >&2
  exit 1
fi

echo "Done. All 15 LaserPointer v2.0.1 runtime assets built and verified."
