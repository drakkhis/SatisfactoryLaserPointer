#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UObject/SoftObjectPtr.h"
#include "LaserPointerComponent.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;
class UPointLightComponent;

UENUM(BlueprintType)
enum class ELaserLightMode : uint8
{
	Off = 0,
	Flashlight = 1,
	Laser = 2
};

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class LASERPOINTER_API ULaserPointerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	ULaserPointerComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION(BlueprintPure, Category = "LaserPointer")
	ELaserLightMode GetCurrentLightMode() const { return CurrentLightMode; }

	void InitializeFromVanillaFlashlight(bool bVanillaFlashlightOn);

	UFUNCTION(BlueprintCallable, Category = "LaserPointer")
	void RequestCycleLightMode();

	UFUNCTION(BlueprintCallable, Category = "LaserPointer")
	void RequestToggleLaserIndependent();

protected:
	UFUNCTION(Server, Reliable)
	void Server_SetLightMode(ELaserLightMode NewMode);

	UFUNCTION()
	void OnRep_LightMode();

	void ApplyLightModeLocal();
	void SpawnVisuals();
	void DestroyVisuals();
	void SetVisualsHidden(bool bHidden);

public:
	UPROPERTY(EditDefaultsOnly, Category = "LaserPointer")
	TSoftObjectPtr<UNiagaraSystem> LaserNiagaraSystem;

	UPROPERTY(EditDefaultsOnly, Category = "LaserPointer")
	float MaxLaserDistance = 10000.0f;

protected:
	UPROPERTY(ReplicatedUsing = OnRep_LightMode)
	ELaserLightMode CurrentLightMode = ELaserLightMode::Off;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> BeamNiagaraComp = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> ImpactPatchLight = nullptr;

private:
	FRotator SmoothedRemoteAimRot = FRotator::ZeroRotator;
	bool bHasSmoothedRemoteAim = false;
};
