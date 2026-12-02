#include "LaserPointerComponent.h"

#include "CollisionQueryParams.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "CoreGlobals.h"
#include "Engine/EngineTypes.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "FGCharacterPlayer.h"
#include "FGPlayerState.h"
#include "LaserPointerCore.h"
#include "LaserPointerModule.h"
#include "Math/RotationMatrix.h"
#include "Misc/CoreMiscDefines.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "PlayerCustomizationData.h"
#include "UObject/SoftObjectPath.h"

namespace
{
constexpr const TCHAR* kLaserBeamSystemAssetPath = TEXT("/LaserPointer/VFX/NS_LaserBeam.NS_LaserBeam");
const FName kHandRSocketName(TEXT("hand_r"));
const FName kParamBeamStart(TEXT("BeamStart"));
const FName kParamBeamEnd(TEXT("BeamEnd"));
const FName kParamBeamColor(TEXT("BeamColor"));
const FName kParamHasHit(TEXT("bHasHit"));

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
} // namespace

ULaserPointerComponent::ULaserPointerComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;

	SetIsReplicatedByDefault(true);
	LaserNiagaraSystem = FSoftObjectPath(kLaserBeamSystemAssetPath);
}

void ULaserPointerComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ULaserPointerComponent, CurrentLightMode);
}

void ULaserPointerComponent::InitializeFromVanillaFlashlight(const bool bVanillaFlashlightOn)
{
	const LaserPointerCore::ELightModeValue InitialMode = LaserPointerCore::InitialModeFromVanillaFlashlight(bVanillaFlashlightOn);
	CurrentLightMode = static_cast<ELaserLightMode>(static_cast<uint8>(InitialMode));
}

void ULaserPointerComponent::RequestCycleLightMode()
{
	const LaserPointerCore::ELightModeValue Current = static_cast<LaserPointerCore::ELightModeValue>(static_cast<uint8>(CurrentLightMode));
	const LaserPointerCore::ELightModeValue Next = LaserPointerCore::CycleLightMode(Current);
	Server_SetLightMode(static_cast<ELaserLightMode>(static_cast<uint8>(Next)));
}

void ULaserPointerComponent::RequestToggleLaserIndependent()
{
	const LaserPointerCore::ELightModeValue Current = static_cast<LaserPointerCore::ELightModeValue>(static_cast<uint8>(CurrentLightMode));
	const LaserPointerCore::ELightModeValue Next = LaserPointerCore::ToggleLaserIndependent(Current);
	Server_SetLightMode(static_cast<ELaserLightMode>(static_cast<uint8>(Next)));

	if (AFGCharacterPlayer* Player = Cast<AFGCharacterPlayer>(GetOwner()))
	{
		if (Player->IsLocallyControlled())
		{
			Player->NotifyOnToggleFlashlight();
		}
	}
}

void ULaserPointerComponent::Server_SetLightMode_Implementation(const ELaserLightMode NewMode)
{
	const LaserPointerCore::ELightModeValue Sanitized = LaserPointerCore::SanitizeLightMode(
		static_cast<LaserPointerCore::ELightModeValue>(static_cast<uint8>(NewMode)));
	CurrentLightMode = static_cast<ELaserLightMode>(static_cast<uint8>(Sanitized));

	if (AFGCharacterPlayer* Player = Cast<AFGCharacterPlayer>(GetOwner()))
	{
		Player->mIsFlashlightOn = (CurrentLightMode == ELaserLightMode::Flashlight);
		Player->ForceNetUpdate();
	}

	if (GetNetMode() != NM_DedicatedServer && !IsRunningDedicatedServer())
	{
		OnRep_LightMode();
	}
}

void ULaserPointerComponent::BeginPlay()
{
	Super::BeginPlay();

	if (GetNetMode() == NM_DedicatedServer || IsRunningDedicatedServer())
	{
		SetComponentTickEnabled(false);
		return;
	}

	ApplyLightModeLocal();
}

void ULaserPointerComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetComponentTickEnabled(false);
	DestroyVisuals();
	Super::EndPlay(EndPlayReason);
}

void ULaserPointerComponent::OnRep_LightMode()
{
	ApplyLightModeLocal();
}

void ULaserPointerComponent::ApplyLightModeLocal()
{
	if (GetNetMode() == NM_DedicatedServer || IsRunningDedicatedServer())
	{
		SetComponentTickEnabled(false);
		return;
	}

	if (!HasBegunPlay() || !IsRegistered())
	{
		return;
	}

	if (CurrentLightMode == ELaserLightMode::Laser)
	{
		bHasSmoothedRemoteAim = false;
		SpawnVisuals();
		SetComponentTickEnabled(true);
	}
	else
	{
		SetComponentTickEnabled(false);
		DestroyVisuals();
	}
}

void ULaserPointerComponent::SpawnVisuals()
{
#if !UE_SERVER
	if (GetNetMode() == NM_DedicatedServer || IsRunningDedicatedServer())
	{
		return;
	}

	AFGCharacterPlayer* Player = Cast<AFGCharacterPlayer>(GetOwner());
	USceneComponent* RootComp = IsValid(Player) ? Player->GetRootComponent() : nullptr;
	if (!IsValid(Player) || !IsValid(RootComp))
	{
		return;
	}

	if (!IsValid(BeamNiagaraComp))
	{
		UNiagaraSystem* System = LaserNiagaraSystem.LoadSynchronous();
		if (IsValid(System))
		{
			FLaserPointerModule::KeepAssetAlive(System);
			BeamNiagaraComp = UNiagaraFunctionLibrary::SpawnSystemAttached(
				System,
				RootComp,
				NAME_None,
				FVector::ZeroVector,
				FRotator::ZeroRotator,
				EAttachLocation::KeepRelativeOffset,
				/*bAutoDestroy=*/false,
				/*bAutoActivate=*/true,
				ENCPoolMethod::None,
				/*bPreCullCheck=*/false);

			if (IsValid(BeamNiagaraComp))
			{
				BeamNiagaraComp->SetCastShadow(false);
				BeamNiagaraComp->bNeverDistanceCull = true;
				BeamNiagaraComp->SetBoundsScale(100.0f);
				BeamNiagaraComp->SetCanEverAffectNavigation(false);
				BeamNiagaraComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
		}
		else
		{
			UE_LOG(LogLaserPointer, Warning, TEXT("Failed to load laser Niagara system: %s"), kLaserBeamSystemAssetPath);
		}
	}

	if (!IsValid(ImpactPatchLight))
	{
		ImpactPatchLight = NewObject<UPointLightComponent>(Player, NAME_None, RF_Transient);
		if (IsValid(ImpactPatchLight))
		{
			ImpactPatchLight->SetCastShadows(false);
			ImpactPatchLight->SetUseInverseSquaredFalloff(false);
			ImpactPatchLight->SetLightFalloffExponent(4.0f);
			ImpactPatchLight->SetAttenuationRadius(36.0f);
			ImpactPatchLight->SetIntensity(10.0f);
			ImpactPatchLight->SetMobility(EComponentMobility::Movable);
			ImpactPatchLight->SetCanEverAffectNavigation(false);
			ImpactPatchLight->SetVisibility(false);
			ImpactPatchLight->SetUsingAbsoluteLocation(true);
			ImpactPatchLight->SetUsingAbsoluteRotation(true);
			ImpactPatchLight->AttachToComponent(RootComp, FAttachmentTransformRules::KeepWorldTransform);
			ImpactPatchLight->RegisterComponent();
		}
	}
#endif
}

void ULaserPointerComponent::DestroyVisuals()
{
#if !UE_SERVER
	if (IsValid(BeamNiagaraComp))
	{
		BeamNiagaraComp->DeactivateImmediate();
		BeamNiagaraComp->DestroyComponent();
	}
	BeamNiagaraComp = nullptr;

	if (IsValid(ImpactPatchLight))
	{
		ImpactPatchLight->SetVisibility(false);
		ImpactPatchLight->DestroyComponent();
	}
	ImpactPatchLight = nullptr;
#endif
}

void ULaserPointerComponent::SetVisualsHidden(const bool bHidden)
{
#if !UE_SERVER
	if (IsValid(BeamNiagaraComp))
	{
		BeamNiagaraComp->SetVisibility(!bHidden);
	}
	if (IsValid(ImpactPatchLight) && bHidden)
	{
		ImpactPatchLight->SetVisibility(false);
	}
#else
	(void)bHidden;
#endif
}

void ULaserPointerComponent::TickComponent(
	const float DeltaTime,
	const ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

#if UE_SERVER
	(void)DeltaTime;
	(void)TickType;
	(void)ThisTickFunction;
	SetComponentTickEnabled(false);
	return;
#else
	if (GetNetMode() == NM_DedicatedServer || IsRunningDedicatedServer() || CurrentLightMode != ELaserLightMode::Laser)
	{
		SetComponentTickEnabled(false);
		DestroyVisuals();
		return;
	}

	AFGCharacterPlayer* Player = Cast<AFGCharacterPlayer>(GetOwner());
	UWorld* World = GetWorld();
	if (!IsValid(Player) || !IsValid(World))
	{
		DestroyVisuals();
		SetComponentTickEnabled(false);
		return;
	}

	if (!Player->IsAliveAndWell() || Player->IsDrivingVehicle() || Player->IsHidden())
	{
		SetVisualsHidden(true);
		return;
	}

	if (!IsValid(BeamNiagaraComp) || !IsValid(ImpactPatchLight))
	{
		SpawnVisuals();
	}
	if (!IsValid(BeamNiagaraComp))
	{
		return;
	}

	BeamNiagaraComp->SetVisibility(true);

	const FVector TraceOrigin = Player->GetPawnViewLocation();
	const FRotator RawAimRot = Player->GetBaseAimRotation();
	FRotator AimRot = RawAimRot;

	if (!Player->IsLocallyControlled())
	{
		if (!bHasSmoothedRemoteAim)
		{
			SmoothedRemoteAimRot = RawAimRot;
			bHasSmoothedRemoteAim = true;
		}
		else
		{
			SmoothedRemoteAimRot = FMath::RInterpTo(SmoothedRemoteAimRot, RawAimRot, DeltaTime, 25.0f);
		}
		AimRot = SmoothedRemoteAimRot;
	}

	const FRotationMatrix AimMatrix(AimRot);
	const FVector AimForward = AimMatrix.GetUnitAxis(EAxis::X);
	const FVector AimRight = AimMatrix.GetUnitAxis(EAxis::Y);
	const FVector AimUp = AimMatrix.GetUnitAxis(EAxis::Z);
	const FVector TraceEnd = TraceOrigin + AimForward * static_cast<double>(MaxLaserDistance);

	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(LaserPointerTrace), /*bTraceComplex=*/false, Player);
	TArray<AActor*> AttachedActors;
	Player->GetAttachedActors(AttachedActors, true, true);
	TraceParams.AddIgnoredActors(AttachedActors);

	FHitResult Hit;
	const bool bHit = World->LineTraceSingleByChannel(Hit, TraceOrigin, TraceEnd, ECC_Visibility, TraceParams);

	FVector BeamStart;
	if (Player->IsLocallyControlled() && Player->IsFirstPerson())
	{
		BeamStart = ToFVector(LaserPointerCore::ComputeFirstPersonOrigin(
			ToCoreVec3(TraceOrigin),
			ToCoreVec3(AimForward),
			ToCoreVec3(AimRight),
			ToCoreVec3(AimUp),
			bHit,
			static_cast<double>(Hit.Distance)));
	}
	else
	{
		USkeletalMeshComponent* Mesh3P = Player->GetMesh3P();
		if (IsValid(Mesh3P) && Mesh3P->IsRegistered() && Mesh3P->DoesSocketExist(kHandRSocketName))
		{
			BeamStart = Mesh3P->GetSocketLocation(kHandRSocketName);
		}
		else
		{
			BeamStart = TraceOrigin + AimForward * 35.0;
		}
	}

	const FVector BeamEnd = bHit
		? ToFVector(LaserPointerCore::ComputeImpactDotPosition(ToCoreVec3(Hit.ImpactPoint), ToCoreVec3(Hit.ImpactNormal)))
		: TraceEnd;

	const FLinearColor BeamColor = ResolvePlayerLaserColor(Player);

	BeamNiagaraComp->SetVariablePosition(kParamBeamStart, BeamStart);
	BeamNiagaraComp->SetVariablePosition(kParamBeamEnd, BeamEnd);
	BeamNiagaraComp->SetVariableLinearColor(kParamBeamColor, BeamColor);
	BeamNiagaraComp->SetVariableBool(kParamHasHit, bHit);

	if (IsValid(ImpactPatchLight))
	{
		if (bHit)
		{
			const FVector LightPos = ToFVector(
				LaserPointerCore::ComputeImpactLightPosition(ToCoreVec3(Hit.ImpactPoint), ToCoreVec3(Hit.ImpactNormal)));
			ImpactPatchLight->SetWorldLocation(LightPos);
			ImpactPatchLight->SetLightColor(BeamColor);
			ImpactPatchLight->SetVisibility(true);
		}
		else
		{
			ImpactPatchLight->SetVisibility(false);
		}
	}
#endif
}
