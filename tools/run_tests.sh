#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=tools/env.sh
source "${SCRIPT_DIR}/env.sh"

echo "=== [1/1] Compiling & running standalone C++20 LaserPointer core tests ==="
mkdir -p "${BUILD_DIR}"
g++ -std=c++20 -Wall -Wextra -Werror \
  -I "${PLUGIN_DIR}/Source/LaserPointer/Public" \
  "${REPO_ROOT}/tests/test_laser_pointer_core.cpp" \
  -o "${BUILD_DIR}/test_laser_pointer_core"
"${BUILD_DIR}/test_laser_pointer_core"
