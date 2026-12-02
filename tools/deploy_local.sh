#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=tools/env.sh
source "${SCRIPT_DIR}/env.sh"

ZIP_CANDIDATE=""
for candidate in "${DIST_DIR}/LaserPointer-Windows.zip" "${DIST_DIR}/LaserPointer.zip"; do
  if [[ -f "${candidate}" ]]; then
    ZIP_CANDIDATE="${candidate}"
    break
  fi
done

if [[ -z "${ZIP_CANDIDATE}" ]]; then
  echo "ERROR: No packaged LaserPointer zip found in ${DIST_DIR}." >&2
  echo "Run ./tools/package_release.sh first." >&2
  exit 1
fi

deploy_to() {
  local dest_dir="$1"
  echo "=== Deploying ${ZIP_CANDIDATE} -> ${dest_dir} ==="
  rm -rf "${dest_dir}"
  mkdir -p "${dest_dir}"
  unzip -q -o "${ZIP_CANDIDATE}" -d "${dest_dir}"
  ls -la "${dest_dir}"
}

deploy_to "${SATISSWAP_PROFILE_DIR}/LaserPointer"

if [[ -d "${GAME_ROOT}/FactoryGame/Mods" ]]; then
  deploy_to "${GAME_ROOT}/FactoryGame/Mods/LaserPointer"
fi

echo "Deployed LaserPointer cleanly for local playtesting."
