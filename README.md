# LaserPointer v2.0.0 (Satisfactory 1.2+ / SML 3.12+)

Multiplayer- and dedicated-server-compatible mod for **Satisfactory 1.2+** adding a standalone handheld **Laser Pointer** hand-slot equipment item (`ES_ARMS`). Operates completely independently of the Pioneer's vanilla flashlight (`B`).

## Features
- **Standalone Hand Tool (`ES_ARMS`):** Craftable immediately at the **Equipment Workshop** (`2x Iron Rod` + `4x Wire`, auto-unlocked from the start on both new and existing saves).
- **Controls:** While held in your active hand slot, toggle the beam on/off with **`L`** (rebindable under Satisfactory's **Keybindings -> Laser Pointer**) or **Left-Click**. Automatically switches off when holstered or swapped away.
- **Independent Flashlight:** Leaves the vanilla headlamp (`B`) untouched so you can inspect dark factories with both your flashlight and laser pointer active at the same time.
- **Zero-Lag Post-Actor-Tick Tracking:** Uses synchronous post-actor-tick rendering (`FWorldDelegates::OnWorldPostActorTick`) paired with standard unlit additive meshes (`SM_LaserBeam` + `SM_LaserDot`) and an unshadowed impact surface light (`UPointLightComponent`)—eliminating frame-delayed particle interpolation lag when sprinting, flying, or panning the camera.
- **Zero-Bandwidth Multiplayer Sync:** Replicates only a single `bool bIsLaserActive` property across server and clients; each client performs local `100m` (`ECC_Visibility`) traces and updates smoothly on its own tick.
- **Outfit Color Sync & Tactile Audio:** Beam, glowing lens emitter, impact dot, and ~36cm surface light patch automatically match your Pioneer Primary Outfit Color (falling back to FICSIT Orange), accompanied by crisp mechanical toggle clicks.
- **Cross-API & Dedicated Server Safe:** Materials use standard `FLocalVertexFactory` shaders compiled for `PCD3D_SM5` (DX11), `PCD3D_SM6` (DX12), and `VULKAN_SM5`/`SM6`. Dedicated servers skip all visual/audio/post-actor-tick logic.

## Build & Verification Scripts
- `./tools/run_tests.sh` — Runs standalone C++20 core unit tests (`-Wall -Wextra -Werror`).
- `./tools/build_editor.sh` — Builds `FactoryEditor Linux Development`.
- `./tools/build_assets.sh` — Generates Blender FBXs/studio icons, procedural toggle WAVs, and headlessly imports/validates all 13 `.uasset` files in UE 5.6.
- `./tools/package_release.sh` — Packages `Windows`, `WindowsServer`, and `LinuxServer` Shipping targets into `dist/LaserPointer-2.0.0.smod` and platform zips.
- `./tools/deploy_local.sh` — Deploys the packaged Windows build to the local SatisSwap test profile and game `Mods/` directory.
