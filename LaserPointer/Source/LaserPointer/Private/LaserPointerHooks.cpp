#include "LaserPointerHooks.h"

#include "CoreGlobals.h"
#include "Delegates/IDelegateInstance.h"
#include "FGCharacterPlayer.h"
#include "FGPlayerController.h"
#include "LaserPointerComponent.h"
#include "LaserPointerModule.h"
#include "Misc/CoreMiscDefines.h"
#include "Patching/NativeHookManager.h"

namespace
{
bool GbHooksInstalled = false;
FDelegateHandle GCharacterBeginPlayHandle;
#if !UE_SERVER
FDelegateHandle GHandleFlashlightToggleHandle;
#endif
} // namespace

void FLaserPointerHooks::InstallRuntimeHooks()
{
	constexpr bool bIsEditorBuild = (WITH_EDITOR != 0);
	if (bIsEditorBuild || GIsEditor || IsRunningCommandlet() || GbHooksInstalled)
	{
		return;
	}

	GCharacterBeginPlayHandle = SUBSCRIBE_UOBJECT_METHOD_AFTER(
		AFGCharacterPlayer,
		BeginPlay,
		[](AFGCharacterPlayer* Self)
		{
			if (!IsValid(Self) || !Self->HasAuthority())
			{
				return;
			}
			if (Self->FindComponentByClass<ULaserPointerComponent>() != nullptr)
			{
				return;
			}

			ULaserPointerComponent* Comp = NewObject<ULaserPointerComponent>(
				Self,
				ULaserPointerComponent::StaticClass(),
				TEXT("LaserPointerComponent"));
			if (!IsValid(Comp))
			{
				return;
			}

			Comp->SetIsReplicated(true);
			Comp->InitializeFromVanillaFlashlight(Self->mIsFlashlightOn);
			Comp->RegisterComponent();

			if (Self->IsUsingRegisteredSubObjectList())
			{
				Self->AddReplicatedSubObject(Comp);
			}
		});

#if !UE_SERVER
	if (!IsRunningDedicatedServer())
	{
		GHandleFlashlightToggleHandle = SUBSCRIBE_METHOD(
			AFGCharacterPlayer::HandleFlashlightToggle,
			[](auto& Scope, AFGCharacterPlayer* Self)
			{
				if (!IsValid(Self) || !Self->IsLocallyControlled())
				{
					return;
				}

				ULaserPointerComponent* Comp = Self->FindComponentByClass<ULaserPointerComponent>();
				if (!IsValid(Comp))
				{
					return;
				}

				if (Comp->GetCurrentLightMode() == ELaserLightMode::Off)
				{
					if (const AFGPlayerController* PC = Cast<AFGPlayerController>(Self->GetController()))
					{
						if (PC->GetDisabledInputGate().mFlashLight)
						{
							Scope.Cancel();
							return;
						}
					}
				}

				Comp->RequestCycleLightMode();
				Self->NotifyOnToggleFlashlight();
				Scope.Cancel();
			});
	}
#endif

	GbHooksInstalled = true;
	UE_LOG(LogLaserPointer, Log, TEXT("Installed LaserPointer runtime hooks."));
}

void FLaserPointerHooks::UninstallRuntimeHooks()
{
	if (!GbHooksInstalled)
	{
		return;
	}

	if (GCharacterBeginPlayHandle.IsValid())
	{
		UNSUBSCRIBE_UOBJECT_METHOD(AFGCharacterPlayer, BeginPlay, GCharacterBeginPlayHandle);
		GCharacterBeginPlayHandle.Reset();
	}

#if !UE_SERVER
	if (GHandleFlashlightToggleHandle.IsValid())
	{
		UNSUBSCRIBE_METHOD(AFGCharacterPlayer::HandleFlashlightToggle, GHandleFlashlightToggleHandle);
		GHandleFlashlightToggleHandle.Reset();
	}
#endif

	GbHooksInstalled = false;
}
