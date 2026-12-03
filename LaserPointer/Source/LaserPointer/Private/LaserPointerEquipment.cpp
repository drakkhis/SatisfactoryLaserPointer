#include "LaserPointerEquipment.h"

#include "Animation/AimOffsetBlendSpace.h"
#include "Animation/AnimSequence.h"
#include "Camera/PlayerCameraManager.h"
#include "CharacterAnimationTypes.h"
#include "CollisionQueryParams.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "CoreGlobals.h"
#include "Engine/EngineTypes.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "FGCharacterPlayer.h"
#include "FGPlayerState.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "Input/FGInputMappingContext.h"
#include "InputTriggers.h"
#include "Kismet/GameplayStatics.h"
#include "LaserPointerCore.h"
#include "LaserPointerModule.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Math/RotationMatrix.h"
#include "Misc/CoreMiscDefines.h"
#include "Net/UnrealNetwork.h"
#include "PlayerCustomizationData.h"
#include "Sound/SoundBase.h"
#include "UObject/UObjectGlobals.h"

namespace
{
constexpr const TCHAR* kInputMappingContextPath = TEXT("/LaserPointer/Input/MC_LaserPointer.MC_LaserPointer");
constexpr const TCHAR* kToggleInputActionPath = TEXT("/LaserPointer/Input/IA_LaserPointer_Toggle.IA_LaserPointer_Toggle");
constexpr const TCHAR* kPointerMeshPath = TEXT("/LaserPointer/Equipment/SM_LaserPointer.SM_LaserPointer");
constexpr const TCHAR* kBeamMeshPath = TEXT("/LaserPointer/VFX/SM_LaserBeam.SM_LaserBeam");
constexpr const TCHAR* kDotMeshPath = TEXT("/LaserPointer/VFX/SM_LaserDot.SM_LaserDot");
constexpr const TCHAR* kBeamMaterialPath = TEXT("/LaserPointer/VFX/M_LaserBeam.M_LaserBeam");
constexpr const TCHAR* kDotMaterialPath = TEXT("/LaserPointer/VFX/M_LaserDot.M_LaserDot");
constexpr const TCHAR* kToggleOnSoundPath = TEXT("/LaserPointer/Audio/SW_LaserToggleOn.SW_LaserToggleOn");
constexpr const TCHAR* kToggleOffSoundPath = TEXT("/LaserPointer/Audio/SW_LaserToggleOff.SW_LaserToggleOff");
constexpr const TCHAR* kIdleAnim1PPath = TEXT("/LaserPointer/Animation/Anim_LaserPointerIdle_1P.Anim_LaserPointerIdle_1P");
constexpr const TCHAR* kIdleAnim3PPath = TEXT("/LaserPointer/Animation/Anim_LaserPointerIdle_3P.Anim_LaserPointerIdle_3P");
constexpr const TCHAR* kCrouchAnim3PPath = TEXT("/Game/FactoryGame/Character/Player/Animation/ThirdPerson/CrouchMedkitPose_01.CrouchMedkitPose_01");
constexpr const TCHAR* kSlideAnim3PPath = TEXT("/Game/FactoryGame/Character/Player/Animation/ThirdPerson/SlideMedkitPose_01.SlideMedkitPose_01");
constexpr const TCHAR* kIdleAOPath = TEXT("/Game/FactoryGame/Character/Player/Animation/ThirdPerson/Idle_AO.Idle_AO");

const FName kAttachSocketName(TEXT("hand_rSocket"));
const FName kMuzzleSocketName(TEXT("Muzzle"));
const FName kHandRSocketName(TEXT("hand_r"));
const FName kParamBeamColor(TEXT("BeamColor"));
const FName kParamLensColor(TEXT("LensColor"));
const FName kParamLensEmissive(TEXT("LensEmissive"));

TWeakObjectPtr<UFGInputMappingContext> GCachedMappingContext;
TWeakObjectPtr<UInputAction> GCachedToggleAction;

#if !UE_SERVER
TWeakObjectPtr<UStaticMesh> GCachedPointerMesh;
TWeakObjectPtr<UStaticMesh> GCachedBeamMesh;
TWeakObjectPtr<UStaticMesh> GCachedDotMesh;
TWeakObjectPtr<UMaterialInterface> GCachedBeamMaterial;
TWeakObjectPtr<UMaterialInterface> GCachedDotMaterial;
TWeakObjectPtr<USoundBase> GCachedToggleOnSound;
TWeakObjectPtr<USoundBase> GCachedToggleOffSound;
TWeakObjectPtr<UAnimSequence> GCachedIdleAnim1P;
TWeakObjectPtr<UAnimSequence> GCachedIdleAnim3P;
TWeakObjectPtr<UAnimSequence> GCachedCrouchAnim3P;
TWeakObjectPtr<UAnimSequence> GCachedSlideAnim3P;
TWeakObjectPtr<UAimOffsetBlendSpace> GCachedIdleAO;
TWeakObjectPtr<UAnimMontage> GCachedEquipMontage1P;
TWeakObjectPtr<UAnimMontage> GCachedEquipMontage3P;
#endif

template <typename AssetType>
AssetType* LoadAndRootAsset(TWeakObjectPtr<AssetType>& Cache, const TCHAR* AssetPath)
{
	if (Cache.IsValid())
	{
		return Cache.Get();
	}
	if (IsRunningCommandlet())
	{
		return nullptr;
	}
	AssetType* Loaded = LoadObject<AssetType>(nullptr, AssetPath);
	if (IsValid(Loaded))
	{
		FLaserPointerModule::KeepAssetAlive(Loaded);
		Cache = Loaded;
	}
	return Loaded;
}

FORCEINLINE LaserPointerCore::Vec3 ToCoreVec3(const FVector& V)
{
	return LaserPointerCore::Vec3{ V.X, V.Y, V.Z };
}

FORCEINLINE FVector ToFVector(const LaserPointerCore::Vec3& V)
{
	return FVector(V.X, V.Y, V.Z);
}

FORCEINLINE LaserPointerCore::LinearRGBA ToCoreColor(const FLinearColor& C)
{
	return LaserPointerCore::LinearRGBA{ C.R, C.G, C.B, C.A };
}

FORCEINLINE FLinearColor ToFLinearColor(const LaserPointerCore::LinearRGBA& C)
{
	return FLinearColor(C.R, C.G, C.B, C.A);
}

FLinearColor ResolvePlayerLaserColor(const AFGCharacterPlayer* Player)
{
	if (!IsValid(Player))
	{
		return ToFLinearColor(LaserPointerCore::DefaultFicsitOrange);
	}

	bool bHasPlayerStateColor = false;
	LaserPointerCore::LinearRGBA PlayerStateColor{};

	if (const AFGPlayerState* FGPlayerState = Player->GetPlayerState<AFGPlayerState>())
	{
		bHasPlayerStateColor = true;
		PlayerStateColor = ToCoreColor(FGPlayerState->GetPlayerCustomizationData().PrimaryColor);
	}

	const LaserPointerCore::LinearRGBA CachedColor = ToCoreColor(Player->GetCachedPlayerCustomizationData().PrimaryColor);
	return ToFLinearColor(LaserPointerCore::ResolveLaserColor(bHasPlayerStateColor, PlayerStateColor, CachedColor));
}

bool IsDedicatedServerRuntime(const AActor* Actor)
{
	if (IsRunningDedicatedServer())
	{
		return true;
	}
	return IsValid(Actor) && Actor->GetNetMode() == NM_DedicatedServer;
}
} // namespace

AFGLaserPointerEquipment::AFGLaserPointerEquipment()
{
	PrimaryActorTick.bCanEverTick = false;
	PrimaryActorTick.bStartWithTickEnabled = false;
	bReplicates = true;

	if (!RootComponent)
	{
		RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("RootComponent"));
	}

	PointerMeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PointerMesh"));
	PointerMeshComp->SetupAttachment(RootComponent);
	PointerMeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PointerMeshComp->SetGenerateOverlapEvents(false);
	PointerMeshComp->SetCastShadow(false);
	PointerMeshComp->SetCanEverAffectNavigation(false);
	PointerMeshComp->SetRelativeLocation(FVector(0.0f, 0.0f, -1.8f));
	PointerMeshComp->SetRelativeRotation(FRotator(180.0f, 0.0f, 0.0f));

	mEquipmentSlot = EEquipmentSlot::ES_ARMS;
	mAttachSocket = kAttachSocketName;
	mArmAnimation = EArmEquipment::AE_Generic1Hand;
	mDefaultEquipmentActions = static_cast<uint8>(EDefaultEquipmentAction::PrimaryFire);
	mNeedsDefaultEquipmentMappingContext = true;
}

void AFGLaserPointerEquipment::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFGLaserPointerEquipment, bIsLaserActive);
}

void AFGLaserPointerEquipment::EnsureAssetsLoaded()
{
	if (IsRunningCommandlet())
	{
		return;
	}

	if (!IsValid(mMappingContext))
	{
		mMappingContext = LoadAndRootAsset(GCachedMappingContext, kInputMappingContextPath);
	}
	if (!IsValid(ToggleLaserInputAction))
	{
		ToggleLaserInputAction = LoadAndRootAsset(GCachedToggleAction, kToggleInputActionPath);
	}

#if !UE_SERVER
	if (IsDedicatedServerRuntime(this))
	{
		return;
	}

	if (IsValid(PointerMeshComp) && !IsValid(PointerMeshComp->GetStaticMesh()))
	{
		if (UStaticMesh* Mesh = LoadAndRootAsset(GCachedPointerMesh, kPointerMeshPath))
		{
			for (const FStaticMaterial& MatSlot : Mesh->GetStaticMaterials())
			{
				FLaserPointerModule::KeepAssetAlive(MatSlot.MaterialInterface);
			}
			PointerMeshComp->SetStaticMesh(Mesh);
		}
	}

	if (IsValid(PointerMeshComp) && PointerMeshComp->GetNumMaterials() > 1 && !IsValid(LensMID) && !HasAnyFlags(RF_ClassDefaultObject))
	{
		if (UMaterialInterface* BaseLensMat = PointerMeshComp->GetMaterial(1))
		{
			FLaserPointerModule::KeepAssetAlive(BaseLensMat);
			LensMID = PointerMeshComp->CreateDynamicMaterialInstance(1, BaseLensMat);
		}
	}

	LoadAndRootAsset(GCachedBeamMesh, kBeamMeshPath);
	LoadAndRootAsset(GCachedDotMesh, kDotMeshPath);
	LoadAndRootAsset(GCachedBeamMaterial, kBeamMaterialPath);
	LoadAndRootAsset(GCachedDotMaterial, kDotMaterialPath);
	LoadAndRootAsset(GCachedToggleOnSound, kToggleOnSoundPath);
	LoadAndRootAsset(GCachedToggleOffSound, kToggleOffSoundPath);

	if (!IsValid(mIdlePoseAnimation))
	{
		mIdlePoseAnimation = LoadAndRootAsset(GCachedIdleAnim1P, kIdleAnim1PPath);
	}
	if (!IsValid(mIdlePoseAnimation3p))
	{
		mIdlePoseAnimation3p = LoadAndRootAsset(GCachedIdleAnim3P, kIdleAnim3PPath);
	}
	if (!IsValid(mCrouchPoseAnimation3p))
	{
		mCrouchPoseAnimation3p = LoadAndRootAsset(GCachedCrouchAnim3P, kCrouchAnim3PPath);
	}
	if (!IsValid(mSlidePoseAnimation3p))
	{
		mSlidePoseAnimation3p = LoadAndRootAsset(GCachedSlideAnim3P, kSlideAnim3PPath);
	}
	if (!IsValid(mAttachmentIdleAO))
	{
		mAttachmentIdleAO = LoadAndRootAsset(GCachedIdleAO, kIdleAOPath);
	}
#endif
}

void AFGLaserPointerEquipment::BeginPlay()
{
	Super::BeginPlay();
	EnsureAssetsLoaded();
	RefreshLaserVisualState();
}

void AFGLaserPointerEquipment::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ForceTurnOffOnHolster();
	Super::EndPlay(EndPlayReason);
}

void AFGLaserPointerEquipment::Equip(AFGCharacterPlayer* character)
{
	bEquipmentVisible = true;
	EnsureAssetsLoaded();
	Super::Equip(character);
	RefreshLaserVisualState();
}

void AFGLaserPointerEquipment::WasEquipped_Implementation()
{
	Super::WasEquipped_Implementation();

#if !UE_SERVER
	if (IsDedicatedServerRuntime(this) || IsRunningCommandlet())
	{
		return;
	}

	UAnimMontage* Equip1P = LoadAndRootAsset(
		GCachedEquipMontage1P,
		TEXT("/Game/FactoryGame/Character/Player/Animation/FirstPerson/OneHandEquipmentEquip_01_Montage.OneHandEquipmentEquip_01_Montage"));
	UAnimMontage* Equip3P = LoadAndRootAsset(
		GCachedEquipMontage3P,
		TEXT("/Game/FactoryGame/Character/Player/Animation/ThirdPerson/StunSpearEquip_02_Montage.StunSpearEquip_02_Montage"));

	if (IsValid(Equip1P) || IsValid(Equip3P))
	{
		FFGEquipmentMontage EquipMontage;
		EquipMontage.Montage_1P = Equip1P;
		EquipMontage.Montage_3P = Equip3P;
		PlayEquipmentMontage(EquipMontage);
	}
#endif
}

void AFGLaserPointerEquipment::UnEquip()
{
	ForceTurnOffOnHolster();
	Super::UnEquip();
}

void AFGLaserPointerEquipment::DisableEquipment()
{
	ForceTurnOffOnHolster();
	Super::DisableEquipment();
}

void AFGLaserPointerEquipment::SetEquipmentVisibility_Implementation(bool bNewEquipmentVisible)
{
	Super::SetEquipmentVisibility_Implementation(bNewEquipmentVisible);
	bEquipmentVisible = bNewEquipmentVisible;

	if (IsValid(PointerMeshComp))
	{
		PointerMeshComp->SetVisibility(bNewEquipmentVisible, true);
	}

	RefreshLaserVisualState();
}

void AFGLaserPointerEquipment::AddEquipmentActionBindings()
{
	Super::AddEquipmentActionBindings();

	EnsureAssetsLoaded();
	AFGCharacterPlayer* Player = GetInstigatorCharacter();
	if (!IsLocalInstigator() || !IsValid(Player) || !IsValid(Player->InputComponent) || !IsValid(ToggleLaserInputAction))
	{
		return;
	}

	if (UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(Player->InputComponent))
	{
		if (ToggleActionBindingHandle != 0)
		{
			EnhancedInput->RemoveBindingByHandle(ToggleActionBindingHandle);
			ToggleActionBindingHandle = 0;
		}
		const FEnhancedInputActionEventBinding& Binding = EnhancedInput->BindAction(
			ToggleLaserInputAction.Get(),
			ETriggerEvent::Started,
			this,
			&AFGLaserPointerEquipment::Input_ToggleLaser);
		ToggleActionBindingHandle = Binding.GetHandle();
	}
}

void AFGLaserPointerEquipment::HandleDefaultEquipmentActionEvent(
	const EDefaultEquipmentAction action,
	const EDefaultEquipmentActionEvent actionEvent)
{
	Super::HandleDefaultEquipmentActionEvent(action, actionEvent);

	if (action == EDefaultEquipmentAction::PrimaryFire
		&& actionEvent == EDefaultEquipmentActionEvent::Pressed
		&& IsLocalInstigator())
	{
		ToggleLaser();
	}
}

void AFGLaserPointerEquipment::Input_ToggleLaser(const FInputActionValue& ActionValue)
{
	(void)ActionValue;
	if (IsLocalInstigator() && IsEquipped())
	{
		ToggleLaser();
	}
}

void AFGLaserPointerEquipment::ToggleLaser()
{
	if (!IsLocalInstigator() || !IsEquipped())
	{
		return;
	}

	const bool bNextActive = LaserPointerCore::ToggleLaserActive(bIsLaserActive);
	bIsLaserActive = bNextActive;

#if !UE_SERVER
	PlayToggleAudio(bNextActive, true);
#endif
	RefreshLaserVisualState();

	if (HasAuthority())
	{
		ForceNetUpdate();
	}
	else
	{
		Server_SetLaserActive(bNextActive);
	}
}

void AFGLaserPointerEquipment::Server_SetLaserActive_Implementation(const bool bNewActive)
{
	bIsLaserActive = bNewActive && IsEquipped();
	ForceNetUpdate();

	if (!IsDedicatedServerRuntime(this) && !IsLocalInstigator())
	{
		OnRep_IsLaserActive();
	}
}

void AFGLaserPointerEquipment::OnRep_IsLaserActive()
{
	RefreshLaserVisualState();
#if !UE_SERVER
	if (!IsLocalInstigator() && IsEquipped() && bEquipmentVisible)
	{
		PlayToggleAudio(bIsLaserActive, false);
	}
#endif
}

void AFGLaserPointerEquipment::ForceTurnOffOnHolster()
{
	const bool bWasActive = bIsLaserActive;
	bIsLaserActive = LaserPointerCore::ResolveLaserActiveOnUnequip(bIsLaserActive);

	if (bWasActive)
	{
		if (HasAuthority())
		{
			ForceNetUpdate();
		}
		else if (IsLocalInstigator())
		{
			Server_SetLaserActive(false);
		}
	}

#if !UE_SERVER
	bHasSmoothedRemoteAim = false;
	UnregisterPostActorTick();
	DestroyBeamVisuals();
	if (IsValid(LensMID))
	{
		LensMID->SetScalarParameterValue(kParamLensEmissive, 0.0f);
	}
#endif
}

void AFGLaserPointerEquipment::RefreshLaserVisualState()
{
#if UE_SERVER
	return;
#else
	if (IsDedicatedServerRuntime(this))
	{
		return;
	}

	if (IsValid(LensMID))
	{
		const FLinearColor Color = ResolvePlayerLaserColor(GetInstigatorCharacter());
		LensMID->SetVectorParameterValue(kParamLensColor, Color);
		LensMID->SetScalarParameterValue(kParamLensEmissive, bIsLaserActive ? 12.0f : 0.0f);
	}

	if (bIsLaserActive && IsEquipped() && bEquipmentVisible)
	{
		bHasSmoothedRemoteAim = false;
		SpawnBeamVisuals();
		RegisterPostActorTick();
		UpdateBeamVisuals(0.0f);
	}
	else
	{
		UnregisterPostActorTick();
		HideBeamVisuals();
	}
#endif
}

#if !UE_SERVER
void AFGLaserPointerEquipment::SpawnBeamVisuals()
{
	if (IsDedicatedServerRuntime(this) || !IsValid(RootComponent) || !GetWorld())
	{
		return;
	}

	if (!IsValid(BeamMeshComp))
	{
		UStaticMesh* BeamMesh = LoadAndRootAsset(GCachedBeamMesh, kBeamMeshPath);
		UMaterialInterface* BeamMat = LoadAndRootAsset(GCachedBeamMaterial, kBeamMaterialPath);
		if (IsValid(BeamMesh) && IsValid(BeamMat))
		{
			BeamMeshComp = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
			if (IsValid(BeamMeshComp))
			{
				BeamMeshComp->SetStaticMesh(BeamMesh);
				BeamMID = UMaterialInstanceDynamic::Create(BeamMat, this);
				if (IsValid(BeamMID))
				{
					BeamMeshComp->SetMaterial(0, BeamMID);
				}
				BeamMeshComp->SetCastShadow(false);
				BeamMeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				BeamMeshComp->SetGenerateOverlapEvents(false);
				BeamMeshComp->SetCanEverAffectNavigation(false);
				BeamMeshComp->bNeverDistanceCull = true;
				BeamMeshComp->SetBoundsScale(100.0f);
				BeamMeshComp->SetUsingAbsoluteLocation(true);
				BeamMeshComp->SetUsingAbsoluteRotation(true);
				BeamMeshComp->SetUsingAbsoluteScale(true);
				BeamMeshComp->SetVisibility(false);
				BeamMeshComp->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepWorldTransform);
				BeamMeshComp->RegisterComponent();
			}
		}
	}

	if (!IsValid(DotMeshComp))
	{
		UStaticMesh* DotMesh = LoadAndRootAsset(GCachedDotMesh, kDotMeshPath);
		UMaterialInterface* DotMat = LoadAndRootAsset(GCachedDotMaterial, kDotMaterialPath);
		if (IsValid(DotMesh) && IsValid(DotMat))
		{
			DotMeshComp = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
			if (IsValid(DotMeshComp))
			{
				DotMeshComp->SetStaticMesh(DotMesh);
				DotMID = UMaterialInstanceDynamic::Create(DotMat, this);
				if (IsValid(DotMID))
				{
					DotMeshComp->SetMaterial(0, DotMID);
				}
				DotMeshComp->SetCastShadow(false);
				DotMeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				DotMeshComp->SetGenerateOverlapEvents(false);
				DotMeshComp->SetCanEverAffectNavigation(false);
				DotMeshComp->bNeverDistanceCull = true;
				DotMeshComp->SetUsingAbsoluteLocation(true);
				DotMeshComp->SetUsingAbsoluteRotation(true);
				DotMeshComp->SetUsingAbsoluteScale(true);
				DotMeshComp->SetVisibility(false);
				DotMeshComp->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepWorldTransform);
				DotMeshComp->RegisterComponent();
			}
		}
	}

	if (!IsValid(ImpactPatchLight))
	{
		ImpactPatchLight = NewObject<UPointLightComponent>(this, NAME_None, RF_Transient);
		if (IsValid(ImpactPatchLight))
		{
			ImpactPatchLight->SetCastShadows(false);
			ImpactPatchLight->SetUseInverseSquaredFalloff(false);
			ImpactPatchLight->SetLightFalloffExponent(4.0f);
			ImpactPatchLight->SetAttenuationRadius(36.0f);
			ImpactPatchLight->SetIntensity(10.0f);
			ImpactPatchLight->SetMobility(EComponentMobility::Movable);
			ImpactPatchLight->SetCanEverAffectNavigation(false);
			ImpactPatchLight->SetUsingAbsoluteLocation(true);
			ImpactPatchLight->SetUsingAbsoluteRotation(true);
			ImpactPatchLight->SetUsingAbsoluteScale(true);
			ImpactPatchLight->SetVisibility(false);
			ImpactPatchLight->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepWorldTransform);
			ImpactPatchLight->RegisterComponent();
		}
	}

	LastAppliedColor = FLinearColor(-1.0f, -1.0f, -1.0f, -1.0f);
}

void AFGLaserPointerEquipment::DestroyBeamVisuals()
{
	if (IsValid(BeamMeshComp))
	{
		BeamMeshComp->SetVisibility(false);
		BeamMeshComp->DestroyComponent();
	}
	BeamMeshComp = nullptr;
	BeamMID = nullptr;

	if (IsValid(DotMeshComp))
	{
		DotMeshComp->SetVisibility(false);
		DotMeshComp->DestroyComponent();
	}
	DotMeshComp = nullptr;
	DotMID = nullptr;

	if (IsValid(ImpactPatchLight))
	{
		ImpactPatchLight->SetVisibility(false);
		ImpactPatchLight->DestroyComponent();
	}
	ImpactPatchLight = nullptr;
}

void AFGLaserPointerEquipment::HideBeamVisuals()
{
	if (IsValid(BeamMeshComp))
	{
		BeamMeshComp->SetVisibility(false);
	}
	if (IsValid(DotMeshComp))
	{
		DotMeshComp->SetVisibility(false);
	}
	if (IsValid(ImpactPatchLight))
	{
		ImpactPatchLight->SetVisibility(false);
	}
}

void AFGLaserPointerEquipment::RegisterPostActorTick()
{
	if (IsDedicatedServerRuntime(this) || PostActorTickHandle.IsValid())
	{
		return;
	}
	PostActorTickHandle = FWorldDelegates::OnWorldPostActorTick.AddUObject(
		this,
		&AFGLaserPointerEquipment::HandleWorldPostActorTick);
}

void AFGLaserPointerEquipment::UnregisterPostActorTick()
{
	if (PostActorTickHandle.IsValid())
	{
		FWorldDelegates::OnWorldPostActorTick.Remove(PostActorTickHandle);
		PostActorTickHandle.Reset();
	}
}

void AFGLaserPointerEquipment::HandleWorldPostActorTick(
	UWorld* InWorld,
	const ELevelTick TickType,
	const float DeltaSeconds)
{
	if (InWorld != GetWorld() || TickType == LEVELTICK_TimeOnly)
	{
		return;
	}
	if (!bIsLaserActive || !IsEquipped() || !bEquipmentVisible || IsDedicatedServerRuntime(this))
	{
		UnregisterPostActorTick();
		HideBeamVisuals();
		return;
	}

	UpdateBeamVisuals(DeltaSeconds);
}

void AFGLaserPointerEquipment::ApplyColorToVisuals(const FLinearColor& Color, const bool bForceUpdate)
{
	if (!bForceUpdate && Color.Equals(LastAppliedColor, 0.002f))
	{
		return;
	}
	LastAppliedColor = Color;

	if (IsValid(BeamMID))
	{
		BeamMID->SetVectorParameterValue(kParamBeamColor, Color);
	}
	if (IsValid(DotMID))
	{
		DotMID->SetVectorParameterValue(kParamBeamColor, Color);
	}
	if (IsValid(LensMID))
	{
		LensMID->SetVectorParameterValue(kParamLensColor, Color);
		LensMID->SetScalarParameterValue(kParamLensEmissive, bIsLaserActive ? 12.0f : 0.0f);
	}
	if (IsValid(ImpactPatchLight))
	{
		ImpactPatchLight->SetLightColor(Color);
	}
}

void AFGLaserPointerEquipment::PlayToggleAudio(const bool bTurningOn, const bool bIsLocal)
{
	if (IsDedicatedServerRuntime(this) || IsRunningCommandlet())
	{
		return;
	}

	USoundBase* Sound = bTurningOn
		? LoadAndRootAsset(GCachedToggleOnSound, kToggleOnSoundPath)
		: LoadAndRootAsset(GCachedToggleOffSound, kToggleOffSoundPath);
	if (!IsValid(Sound))
	{
		return;
	}

	if (bIsLocal)
	{
		UGameplayStatics::PlaySound2D(this, Sound, 0.75f, 1.0f);
	}
	else
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation(), 0.75f, 1.0f);
	}
}

void AFGLaserPointerEquipment::UpdateBeamVisuals(const float DeltaSeconds)
{
	AFGCharacterPlayer* Player = GetInstigatorCharacter();
	UWorld* World = GetWorld();
	if (!IsValid(Player) || !IsValid(World) || !bIsLaserActive || !bEquipmentVisible)
	{
		HideBeamVisuals();
		return;
	}

	if (!Player->IsAliveAndWell() || Player->IsDrivingVehicle() || Player->IsHidden())
	{
		HideBeamVisuals();
		return;
	}

	if (!IsValid(BeamMeshComp))
	{
		SpawnBeamVisuals();
	}
	if (!IsValid(BeamMeshComp))
	{
		return;
	}

	const bool bIsLocalFP = Player->IsLocallyControlled() && Player->IsFirstPerson();
	FVector TraceOrigin = Player->GetPawnViewLocation();
	FRotator AimRot = Player->GetBaseAimRotation();

	if (bIsLocalFP)
	{
		if (APlayerController* PC = Cast<APlayerController>(Player->GetController()))
		{
			if (IsValid(PC->PlayerCameraManager))
			{
				TraceOrigin = PC->PlayerCameraManager->GetCameraLocation();
				AimRot = PC->PlayerCameraManager->GetCameraRotation();
			}
		}
	}
	else if (!Player->IsLocallyControlled())
	{
		if (!bHasSmoothedRemoteAim)
		{
			SmoothedRemoteAimRot = AimRot;
			bHasSmoothedRemoteAim = true;
		}
		else if (DeltaSeconds > 0.0f)
		{
			SmoothedRemoteAimRot = FMath::RInterpTo(SmoothedRemoteAimRot, AimRot, DeltaSeconds, 25.0f);
		}
		AimRot = SmoothedRemoteAimRot;
	}

	const FRotationMatrix AimMatrix(AimRot);
	const FVector AimForward = AimMatrix.GetUnitAxis(EAxis::X);
	const FVector AimRight = AimMatrix.GetUnitAxis(EAxis::Y);
	const FVector AimUp = AimMatrix.GetUnitAxis(EAxis::Z);
	const FVector TraceEnd = TraceOrigin + AimForward * LaserPointerCore::DefaultMaxLaserDistance;

	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(LaserPointerTrace), /*bTraceComplex=*/false, Player);
	TraceParams.AddIgnoredActor(Player);
	TraceParams.AddIgnoredActor(this);
	TArray<AActor*> AttachedActors;
	Player->GetAttachedActors(AttachedActors, true, true);
	TraceParams.AddIgnoredActors(AttachedActors);

	FHitResult HitResult;
	const bool bHit = World->LineTraceSingleByChannel(HitResult, TraceOrigin, TraceEnd, ECC_Visibility, TraceParams);

	FVector BeamStart = FVector::ZeroVector;
	if (IsValid(PointerMeshComp) && IsValid(PointerMeshComp->GetStaticMesh()) && PointerMeshComp->DoesSocketExist(kMuzzleSocketName))
	{
		TArray<USceneComponent*, TInlineAllocator<8>> AttachChain;
		for (USceneComponent* Comp = PointerMeshComp.Get(); IsValid(Comp); Comp = Comp->GetAttachParent())
		{
			AttachChain.Add(Comp);
		}
		for (int32 Idx = AttachChain.Num() - 1; Idx >= 0; --Idx)
		{
			if (IsValid(AttachChain[Idx]))
			{
				AttachChain[Idx]->UpdateComponentToWorld();
			}
		}

		const FVector RawMuzzle = PointerMeshComp->GetSocketLocation(kMuzzleSocketName);
		BeamStart = ToFVector(LaserPointerCore::ClampMuzzleOriginNearWall(
			ToCoreVec3(TraceOrigin),
			ToCoreVec3(RawMuzzle),
			bHit,
			bHit ? HitResult.Distance : 0.0));
	}
	else if (bIsLocalFP)
	{
		BeamStart = ToFVector(LaserPointerCore::ComputeFirstPersonOrigin(
			ToCoreVec3(TraceOrigin),
			ToCoreVec3(AimForward),
			ToCoreVec3(AimRight),
			ToCoreVec3(AimUp),
			bHit,
			bHit ? HitResult.Distance : 0.0));
	}
	else
	{
		USkeletalMeshComponent* Mesh3P = Player->GetMesh3P();
		if (IsValid(Mesh3P) && Mesh3P->DoesSocketExist(kHandRSocketName))
		{
			Mesh3P->UpdateComponentToWorld();
			BeamStart = Mesh3P->GetSocketLocation(kHandRSocketName);
		}
		else
		{
			BeamStart = TraceOrigin + AimForward * 35.0;
		}
	}

	const FVector BeamEnd = bHit ? FVector(HitResult.ImpactPoint) : TraceEnd;
	const FVector BeamDelta = BeamEnd - BeamStart;
	const double BeamLength = LaserPointerCore::ComputeBeamSegmentLength(ToCoreVec3(BeamStart), ToCoreVec3(BeamEnd));
	const FVector BeamDir = BeamLength > 0.001 ? (BeamDelta / BeamLength) : AimForward;

	const FLinearColor BeamColor = ResolvePlayerLaserColor(Player);
	ApplyColorToVisuals(BeamColor, false);

	if (IsValid(BeamMeshComp))
	{
		BeamMeshComp->SetWorldLocationAndRotation(
			BeamStart,
			BeamDir.Rotation(),
			false,
			nullptr,
			ETeleportType::TeleportPhysics);
		BeamMeshComp->SetWorldScale3D(FVector(static_cast<float>(BeamLength), 2.0f, 2.0f));
		BeamMeshComp->SetVisibility(BeamLength > 0.5);
	}

	if (bHit)
	{
		const FVector ImpactPt(HitResult.ImpactPoint);
		const FVector ImpactNormal(HitResult.ImpactNormal);

		if (IsValid(DotMeshComp))
		{
			const FVector DotPos = ToFVector(LaserPointerCore::ComputeImpactDotPosition(
				ToCoreVec3(ImpactPt),
				ToCoreVec3(ImpactNormal)));

			FVector ViewerCamLoc = TraceOrigin;
			if (const APlayerController* LocalPC = World->GetFirstPlayerController())
			{
				if (IsValid(LocalPC->PlayerCameraManager))
				{
					ViewerCamLoc = LocalPC->PlayerCameraManager->GetCameraLocation();
				}
			}

			const FVector ToViewer = (ViewerCamLoc - DotPos).GetSafeNormal();
			const FRotator DotRot = !ToViewer.IsNearlyZero() ? ToViewer.Rotation() : (-AimForward).Rotation();
			const float DotSize = LaserPointerCore::ComputeImpactDotSize(BeamLength);

			DotMeshComp->SetWorldLocationAndRotation(
				DotPos,
				DotRot,
				false,
				nullptr,
				ETeleportType::TeleportPhysics);
			DotMeshComp->SetWorldScale3D(FVector(1.0f, DotSize, DotSize));
			DotMeshComp->SetVisibility(true);
		}

		if (IsValid(ImpactPatchLight))
		{
			ImpactPatchLight->SetWorldLocation(
				ToFVector(LaserPointerCore::ComputeImpactLightPosition(ToCoreVec3(ImpactPt), ToCoreVec3(ImpactNormal))),
				false,
				nullptr,
				ETeleportType::TeleportPhysics);
			ImpactPatchLight->SetVisibility(true);
		}
	}
	else
	{
		if (IsValid(DotMeshComp))
		{
			DotMeshComp->SetVisibility(false);
		}
		if (IsValid(ImpactPatchLight))
		{
			ImpactPatchLight->SetVisibility(false);
		}
	}
}
#endif
