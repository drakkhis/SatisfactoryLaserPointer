#!/usr/bin/env bash
# Shared environment variables for LaserPointer scripts.

if [[ -n "${BASH_SOURCE[0]:-}" ]]; then
  _TOOLS_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
else
  _TOOLS_DIR="$(cd "$(dirname "$0")" && pwd)"
fi

export REPO_ROOT="$(cd "${_TOOLS_DIR}/.." && pwd)"
export UE_ROOT="${UE_ROOT:-/mnt/Workspace/UnrealEngineCSS}"
export SML_ROOT="${SML_ROOT:-/mnt/Workspace/Antigravity/SatisfactorySpaceElevatorMOD/tools/SatisfactoryModLoader}"
export UPROJECT="${UPROJECT:-${SML_ROOT}/FactoryGame.uproject}"
export GAME_ROOT="${GAME_ROOT:-/mnt/Games/SteamLibrary/steamapps/common/Satisfactory}"
export SATISSWAP_PROFILE_DIR="${SATISSWAP_PROFILE_DIR:-/home/drakkhis/.local/share/SatisSwap/profiles/FanyisFactory Testing}"
export UE_WINE_MSVC="${UE_WINE_MSVC:-/home/drakkhis/.local/share/msvc-wine}"
export UE_BUILD_SH="${UE_BUILD_SH:-${UE_ROOT}/Engine/Build/BatchFiles/Linux/Build.sh}"
export UE_RUN_UAT="${UE_RUN_UAT:-${UE_ROOT}/Engine/Build/BatchFiles/RunUAT.sh}"
export UE_EDITOR_CMD="${UE_EDITOR_CMD:-${UE_ROOT}/Engine/Binaries/Linux/UnrealEditor-Cmd}"
export PLUGIN_DIR="${REPO_ROOT}/LaserPointer"
export DIST_DIR="${REPO_ROOT}/dist"
export BUILD_DIR="${REPO_ROOT}/build"
export WINEDLLOVERRIDES="${WINEDLLOVERRIDES:+${WINEDLLOVERRIDES};}d3dcompiler_47=n"
