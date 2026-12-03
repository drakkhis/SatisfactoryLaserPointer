#pragma once

#include "CoreMinimal.h"
#include "Delegates/IDelegateInstance.h"
#include "Engine/EngineTypes.h"
#include "Equipment/FGEquipment.h"
#include "LaserPointerEquipment.generated.h"

class UInputAction;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;
class UWorld;

/**
 * Standalone hand-slot Laser Pointer tool (ES_ARMS).
 * Replicates only a single boolean toggle state; each client runs local post-actor-tick
 * traces and synchronous mesh/light updates for zero movement or aim lag.
 */
UCLASS()
class LASERPOINTER_API AFGLaserPointerEquipment : public AFGEquipment
{
	GENERATED_BODY()

public:
	AFGLaserPointerEquipment();

	// Begin AActor interface
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	// End AActor interface

	// Begin AFGEquipment interface
	virtual void Equip(class AFGCharacterPlayer* character) override;
	virtual void UnEquip() override;
	virtual void DisableEquipment() override;
	virtual void WasEquipped_Implementation() override;
	virtual void SetEquipmentVisibility_Implementation(bool bNewEquipmentVisible) override;
	virtual void AddEquipmentActionBindings() override;
	// End AFGEquipment interface

	/** Loads input mapping context, toggle action, and client visual/audio assets safely. */
	void EnsureAssetsLoaded();

	/** Toggles laser emission on the local instigator and replicates to server. */
	void ToggleLaser();

	FORCEINLINE bool IsLaserActive() const { return bIsLaserActive; }

protected:
	virtual void HandleDefaultEquipmentActionEvent(EDefaultEquipmentAction action, EDefaultEquipmentActionEvent actionEvent) override;

	UFUNCTION(Server, Reliable)
	void Server_SetLaserActive(bool bNewActive);

	UFUNCTION()
	void OnRep_IsLaserActive();

	UPROPERTY(VisibleDefaultsOnly, Category = "LaserPointer")
	TObjectPtr<UStaticMeshComponent> PointerMeshComp;

private:
	void Input_ToggleLaser(const FInputActionValue& ActionValue);
	void ForceTurnOffOnHolster();
	void RefreshLaserVisualState();

#if !UE_SERVER
	void SpawnBeamVisuals();
	void DestroyBeamVisuals();
	void HideBeamVisuals();
	void UpdateBeamVisuals(float DeltaSeconds);
	void ApplyColorToVisuals(const FLinearColor& Color, bool bForceUpdate);
	void PlayToggleAudio(bool bTurningOn, bool bIsLocal);
	void RegisterPostActorTick();
	void UnregisterPostActorTick();
	void HandleWorldPostActorTick(UWorld* InWorld, ELevelTick TickType, float DeltaSeconds);
#endif

	UPROPERTY(ReplicatedUsing = OnRep_IsLaserActive)
	bool bIsLaserActive = false;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ToggleLaserInputAction;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> BeamMeshComp;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> DotMeshComp;

	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> ImpactPatchLight;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BeamMID;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DotMID;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> LensMID;

	bool bEquipmentVisible = true;
	uint32 ToggleActionBindingHandle = 0;

#if !UE_SERVER
	FDelegateHandle PostActorTickHandle;
	FRotator SmoothedRemoteAimRot = FRotator::ZeroRotator;
	bool bHasSmoothedRemoteAim = false;
	FLinearColor LastAppliedColor = FLinearColor(-1.0f, -1.0f, -1.0f, -1.0f);
#endif
};
