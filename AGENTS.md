# LaserPointer — Workspace Rules & Modding Context

**LaserPointer** is a multiplayer- and dedicated-server-compatible mod for **Satisfactory `1.2+`** built on **Satisfactory Mod Loader (`SML ^3.12.1`)** and **Unreal Engine `5.6.1-CSS`** (`C++20` + cooked Equipment/Input/Mesh/Material/UI/Audio assets).

## 1. Verified Local Environment & Paths

- **Workspace Root:** `/mnt/Workspace/Antigravity/SatisfactoryLaserPointer`
- **Plugin Root:** `/mnt/Workspace/Antigravity/SatisfactoryLaserPointer/LaserPointer`
- **Unreal Engine `5.6.1-CSS`:** `/mnt/Workspace/UnrealEngineCSS` (`Build.sh`, `RunUAT.sh`, `UnrealEditor-Cmd`)
- **Shared SML Starter Project (`SML 3.12.1`, `CL520140`):**
  - `/mnt/Workspace/Antigravity/SatisfactorySpaceElevatorMOD/tools/SatisfactoryModLoader`
  - Plugin symlinked at `Mods/LaserPointer -> /mnt/Workspace/Antigravity/SatisfactoryLaserPointer/LaserPointer`
  - **Rule:** Never alter sibling mod symlinks or SML core files inside the shared Starter Project.
- **Windows Cross-Compilation (`msvc-wine`):** `/home/drakkhis/.local/share/msvc-wine`
- **Local Playtest Targets (`./tools/deploy_local.sh`):**
  - `/home/drakkhis/.local/share/SatisSwap/profiles/FanyisFactory Testing/LaserPointer`
  - `/mnt/Games/SteamLibrary/steamapps/common/Satisfactory/FactoryGame/Mods/LaserPointer` (when present)

## 2. Hard Architectural & Coding Rules

1. **Zero-Bandwidth Beam Tracking:** Replicate ONLY `bool bIsLaserActive` on `AFGLaserPointerEquipment` (`ES_ARMS`). Never replicate beam start/end vectors or hit results.
2. **Dedicated Server Guard:** When `GetNetMode() == NM_DedicatedServer || IsRunningDedicatedServer()` (and under `#if UE_SERVER`), never subscribe to `FWorldDelegates::OnWorldPostActorTick`, never run line traces, and never load/spawn `UStaticMeshComponent`, `UPointLightComponent`, `UMaterialInstanceDynamic`, or audio assets.
3. **SML 3.12+ / UE 5.6 Build Rules:** `BuildSettingsVersion.V5` and `bLegacyPublicIncludePaths = false` are enforced. Use full relative case-sensitive `#include` paths.
4. **GC Root Guards:** Keep post-startup loaded assets rooted via `FLaserPointerModule::KeepAssetAlive(...)` and clean them up in `ShutdownModule()`.
5. **Keep `LaserPointer/Content/` Pure:** Only valid `.uasset` files generated/updated via `./tools/build_assets.sh` belong inside `LaserPointer/Content/`.
6. **Pure-C++20 Core Tests:** Keep `LaserPointerCore.h` free of Unreal headers so `./tools/run_tests.sh` compiles and passes directly with `g++ -std=c++20 -Wall -Wextra -Werror`.
