#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=tools/env.sh
source "${SCRIPT_DIR}/env.sh"

echo "=== Building FactoryEditor Linux Development (with LaserPointer plugin) ==="
exec "${UE_BUILD_SH}" FactoryEditor Linux Development -Project="${UPROJECT}" -NoHotReload "$@"
