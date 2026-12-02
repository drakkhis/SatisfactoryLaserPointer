# LaserPointer (Satisfactory 1.2 / SML 3.12+)

Multiplayer- and dedicated-server-compatible mod for **Satisfactory 1.2+** that turns the vanilla flashlight toggle (`B` by default) into a 3-state cycle:

1. **Off**
2. **Flashlight** (vanilla headlamp behavior)
3. **Laser** (100m glowing beam + small impact dot & unshadowed surface light patch)

## Features
- **Zero-bandwidth beam sync:** Only a single `uint8` mode enum (`ELaserLightMode`) replicates across server and clients. Each client traces locally at 100m (`ECC_Visibility`).
- **1P vs. 3P origin split:** First-person local view originates from a build-gun-aligned barrel offset (`+35` Forward, `+20` Right, `-16` Down, clamped cleanly near walls). Remote players / 3rd-person view originate from the `hand_r` skeletal socket.
- **Outfit color sync:** Beam, impact dot, and ~28cm impact patch light dynamically match each pioneer's Primary Outfit Color (falling back to FICSIT Orange).
- **Dedicated server safe:** Dedicated servers never enable component ticks, never trace, and never load/spawn Niagara or PointLight components.
- **Zero gameplay side effects:** Beam emits no world shadows/lighting and deals zero damage or creature aggro.

## Build & Verification Scripts
- `./tools/run_tests.sh` — Runs standalone C++20 unit tests (`-Wall -Wextra -Werror`).
- `./tools/build_editor.sh` — Builds `FactoryEditor Linux Development`.
- `./tools/build_vfx.sh` — Headlessly generates and compiles `/LaserPointer/VFX/M_LaserBeam`, `M_LaserDot`, and `NS_LaserBeam`.
- `./tools/package_release.sh` — Packages `Windows`, `WindowsServer`, and `LinuxServer` Shipping targets into `dist/LaserPointer-1.0.0.smod`.
- `./tools/deploy_local.sh` — Deploys the packaged Windows build to the local SatisSwap test profile and game `Mods/` directory.
