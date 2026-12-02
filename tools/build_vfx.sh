#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=tools/env.sh
source "${SCRIPT_DIR}/env.sh"

echo "=== [1/2] Generating M_LaserBeam & M_LaserDot via UnrealEditor-Cmd Python ==="
"${UE_EDITOR_CMD}" "${UPROJECT}" \
  -run=pythonscript \
  -script="${REPO_ROOT}/tools/generate_vfx_assets.py" \
  -unattended -nop4 -nosplash -NullRHI

echo "=== [2/2] Building & compiling NS_LaserBeam via LaserPointerBuildVFX commandlet ==="
"${UE_EDITOR_CMD}" "${UPROJECT}" \
  -run=LaserPointerBuildVFX \
  -unattended -nop4 -nosplash -NullRHI

echo "=== VFX asset check ==="
ls -la "${PLUGIN_DIR}/Content/VFX"
