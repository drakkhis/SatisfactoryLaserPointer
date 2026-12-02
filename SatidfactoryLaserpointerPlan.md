# SPEC: LaserPointer (Satisfactory 1.2 / SML 3.12+)

## 1. Objective
Build a multiplayer- and dedicated-server-compatible Satisfactory mod (`LaserPointer`) that extends the vanilla flashlight toggle into a 3-state cycle:
1. `Off`
2. `Flashlight` (vanilla behavior)
3. `Laser` (new 100m laser pointer mode)

**Fallback Mode:** If hooking the vanilla flashlight input is blocked or unstable in the current `FactoryGame` headers, implement an independent toggle bound to the `L` key via Enhanced Input (`FGChildInputMappingContext`).

### Functional Requirements
- **Beam:** Thin, lightsaber-like glowing beam emitted from the player up to **100m** (`10000.0` Unreal units), visually originating from the build-gun position in 1st person and the right hand in 3rd person.
- **Lighting & Damage:** Beam emits **zero** world lighting and deals **zero** damage/aggro. Only a small (~28cm radius) unshadowed light patch illuminates the exact surface point where the beam hits.
- **Color:** Dynamically matches the player's configured **Primary Outfit Color** (fallback: FICSIT Orange `FLinearColor(0.98f, 0.32f, 0.02f, 1.0f)`).
- **Networking:** Full Listen Server, Client, and Dedicated Server (Windows & Linux) compatibility, including late-joining players.

---

## 2. Hard Architectural Constraints (Do Not Violate)
1. **Zero-Bandwidth Beam Tracking:** NEVER replicate beam start/end vectors or hit results over the network. Replicate ONLY a single `uint8` enum (`ELaserLightMode`). Every client runs its own local 100m `ECC_Visibility` line trace for any player with `CurrentLightMode == ELaserLightMode::Laser` using `Player->GetPawnViewLocation()` and `Player->GetBaseAimRotation()`.
2. **Dedicated Server Guard:** When `GetNetMode() == NM_DedicatedServer`, NEVER enable component tick, NEVER run line traces, and NEVER load/spawn `UNiagaraComponent` or `UPointLightComponent`.
3. **1P vs. 3P Origin Split:**
   - **Trace Origin:** Always `Player->GetPawnViewLocation()` so the hit point matches the crosshair.
   - **Visual Origin (Local 1P):** Offset from eye location (`+35` Forward, `+20` Right, `-16` Down) to mimic the build gun barrel.
   - **Visual Origin (Remote 3P):** `Player->GetMesh3P()->GetSocketLocation(FName("hand_r"))` (fallback to eye + 35 forward if socket missing).
4. **SML 3.12+ / UE5 Build Rules:** `BuildSettingsVersion.V5` is enforced. All `#include` directives MUST use full relative paths.
5. **Editor Guard:** All `SUBSCRIBE_METHOD` / `SUBSCRIBE_METHOD_VIRTUAL` hooks MUST be wrapped in `if (!WITH_EDITOR)`.

---

## 3. Execution Plan

### Phase 1: Symbol Discovery (Mandatory Before Coding)
Inspect the local `FactoryGame` headers in `Source/FactoryGame/Public/` and confirm exact symbol names and signatures for:
1. `FGCharacterPlayer.h`:
   - Flashlight input handler (e.g., `Input_ToggleFlashlight`, `ToggleFlashlight`, or `Server_SetFlashlightOn`)
   - Flashlight state setter (e.g., `SetFlashlightOn(bool)`)
   - 3rd-person mesh getter (`GetMesh3P()`)
2. `FGPlayerState.h`:
   - Player customization color getter (e.g., `GetPlayerCustomizationData().OverrideColorData.PrimaryColor`)

Document the verified signatures in a brief note before proceeding to Phase 2.

---

### Phase 2: Plugin Build Configuration
Update `Source/LaserPointer/LaserPointer.Build.cs` to include these `PublicDependencyModuleNames`:
- `Core`, `CoreUObject`, `Engine`, `InputCore`
- `FactoryGame`, `SML`, `Niagara`, `EnhancedInput`

---

### Phase 3: C++ Implementation

#### 3.1 `Source/LaserPointer/Public/LaserPointerComponent.h` & `Private/LaserPointerComponent.cpp`
Create `UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))` `ULaserPointerComponent : public UActorComponent`:
- **Enum:** `UENUM(BlueprintType) enum class ELaserLightMode : uint8 { Off, Flashlight, Laser };`
- **Replicated Property:** `UPROPERTY(ReplicatedUsing = OnRep_LightMode) ELaserLightMode CurrentLightMode = ELaserLightMode::Off;`
- **Config Properties:**
  - `TSoftObjectPtr<UNiagaraSystem> LaserNiagaraSystem` (default path: `/LaserPointer/VFX/NS_LaserBeam.NS_LaserBeam`)
  - `float MaxLaserDistance = 10000.0f`
- **Transient Visuals (Client/Listen Server only):**
  - `TObjectPtr<UNiagaraComponent> BeamNiagaraComp`
  - `TObjectPtr<UPointLightComponent> ImpactPatchLight` (`bCastShadows = false`, `bUseInverseSquaredFalloff = false`, `LightFalloffExponent = 4.0f`, `AttenuationRadius = 28.0f`, `Intensity = 8.0f`)
- **RPCs & State Flow:**
  - `RequestCycleLightMode()`: Cycles `Off -> Flashlight -> Laser -> Off` and calls `Server_SetLightMode(NextMode)`.
  - `RequestToggleLaserIndependent()`: Fallback toggle `Off <-> Laser` and calls `Server_SetLightMode(NextMode)`.
  - `UFUNCTION(Server, Reliable) void Server_SetLightMode(ELaserLightMode NewMode)`:
    - Updates `CurrentLightMode`.
    - Calls vanilla flashlight setter on `AFGCharacterPlayer` with `(CurrentLightMode == ELaserLightMode::Flashlight)`.
    - If `GetNetMode() != NM_DedicatedServer`, explicitly calls `OnRep_LightMode()`.
- **Lifecycle:**
  - `BeginPlay()`: If `NM_DedicatedServer`, disable tick and return. Otherwise call `ApplyLightModeLocal()` (handles late-joining clients).
  - `EndPlay()`: Call `DestroyVisuals()`.
  - `ApplyLightModeLocal()`: Enables tick and spawns visuals iff `CurrentLightMode == ELaserLightMode::Laser`; otherwise disables tick and destroys visuals.
- **Tick (`TickComponent`):**
  - Only ticks when laser is active on non-dedicated-server instances.
  - Runs `LineTraceSingleByChannel` (`ECC_Visibility`, ignoring owner) from `GetPawnViewLocation()` along `GetBaseAimRotation().Vector() * MaxLaserDistance`.
  - Updates Niagara parameters: `BeamStart` (`Vector`), `BeamEnd` (`Vector`), `BeamColor` (`LinearColor`), `bHasHit` (`Bool`).
  - If `bHit`: moves `ImpactPatchLight` to `Hit.ImpactPoint + Hit.ImpactNormal * 4.0f`, updates color, sets visible. Else hides `ImpactPatchLight`.

#### 3.2 `Source/LaserPointer/Private/LaserPointerModule.cpp`
In `FLaserPointerModule::StartupModule()` inside `if (!WITH_EDITOR)`:
1. **Component Attachment:** `SUBSCRIBE_METHOD_VIRTUAL` on `AFGCharacterPlayer::BeginPlay`. On `Self->HasAuthority()`, if `ULaserPointerComponent` is not already present, `NewObject` + `SetIsReplicated(true)` + `RegisterComponent()` + `AddReplicatedSubObject(Comp)` (if `IsUsingRegisteredSubObjectList()`).
2. **Flashlight Hook:** `SUBSCRIBE_METHOD` on the verified flashlight toggle function from Phase 1. If `Self->IsLocallyControlled()`, find `ULaserPointerComponent`, call `RequestCycleLightMode()`, and `Scope.Cancel()` to suppress vanilla 2-state toggling.

---

### Phase 4: Fallback Input (Only If Phase 1/3 Flashlight Hook Is Blocked)
If the vanilla flashlight toggle cannot be cleanly intercepted:
1. Create Input Action `IA_ToggleLaserPointer` (`Digital (bool)`), marked **Is Player Mappable** (`Name: LaserPointer_Toggle`, `Display Name: Toggle Laser Pointer`, `Category: Laser Pointer`).
2. Create `FGChildInputMappingContext` asset `IMC_LaserPointer` with `mParentContext = MC_PlayerActions`, mapping `IA_ToggleLaserPointer` to key `L`.
3. Register `IMC_LaserPointer` in the plugin's Game Feature Data Asset.
4. Bind `IA_ToggleLaserPointer` (`ETriggerEvent::Started`) to `RequestToggleLaserIndependent()` in `ULaserPointerComponent::BeginPlay` for locally controlled players.

---

### Phase 5: VFX Assets (Unreal Editor Setup)
Create in `/LaserPointer/VFX/`:
1. **`M_LaserBeam` (Material):**
   - Domain: `Surface` | Blend Mode: `Additive` | Shading Model: `Unlit` | Two Sided: `True`.
   - Use `TexCoord.G` mirrored (`1 - abs(G * 2 - 1)`) for radial falloff:
     - Hot white core: `Power(8.0) * (1,1,1) * 15.0`
     - Colored halo: `Power(2.0) * ParticleColor.RGB * 6.0`
     - Emissive = Core + Halo; Opacity = `Power(2.0) * ParticleColor.A`.
2. **`M_LaserDot` (Material):**
   - Unlit Additive radial gradient sprite tinted by `ParticleColor` with high emissive multiplier.
3. **`NS_LaserBeam` (Niagara System):**
   - Expose User Parameters: `BeamStart` (`Vector`), `BeamEnd` (`Vector`), `BeamColor` (`LinearColor`), `bHasHit` (`Bool`).
   - **Emitter 1 (Ribbon / Dynamic Beam):** Binds start/end to `User.BeamStart` / `User.BeamEnd`, width `2.0`, color `User.BeamColor`, material `M_LaserBeam`.
   - **Emitter 2 (Impact Dot Sprite):** Single persistent sprite at `User.BeamEnd`, material `M_LaserDot`, color `User.BeamColor`, distance-scaled size (`clamp(Dist * 0.008, 3.0, 18.0)`), alpha gated by `User.bHasHit`.

---

## 4. Verification Gates
- [ ] **Compile:** Zero errors/warnings in `Development Editor` and `Shipping` (Windows + LinuxServer if configured).
- [ ] **2-Player PIE:** Both Host and Client cycle `Off -> Flashlight -> Laser -> Off`; remote player sees beam from `hand_r` tracking pitch/yaw smoothly.
- [ ] **Dedicated Server:** Zero `Niagara` or `PointLight` warnings in server logs.
- [ ] **Late Join:** Player B joining while Player A has laser active immediately sees Player A's beam.
- [ ] **Color Sync:** Changing Pioneer Primary Outfit Color updates beam and impact patch color.
- [ ] **Sky / Range Test:** Aiming >100m terminates beam cleanly with no floating dot or light patch.