#pragma once

#include "CoreMinimal.h"
#include "FGRecipe.h"
#include "FGSchematic.h"
#include "Module/GameInstanceModule.h"
#include "Module/GameWorldModule.h"
#include "Resources/FGEquipmentDescriptor.h"
#include "LaserPointerContent.generated.h"

class UWorld;

class FLaserPointerContent final
{
public:
	static void ConfigureContentCDOs();
	static void EnsureLaserPointerUnlocked(UWorld* World);
};

UCLASS()
class LASERPOINTER_API UDesc_LaserPointer : public UFGEquipmentDescriptor
{
	GENERATED_BODY()

public:
	UDesc_LaserPointer();
};

UCLASS()
class LASERPOINTER_API URecipe_LaserPointer : public UFGRecipe
{
	GENERATED_BODY()

public:
	URecipe_LaserPointer();
};

UCLASS()
class LASERPOINTER_API USchematic_LaserPointer : public UFGSchematic
{
	GENERATED_BODY()

public:
	USchematic_LaserPointer();
};

UCLASS()
class LASERPOINTER_API ULaserPointerGameWorldModule : public UGameWorldModule
{
	GENERATED_BODY()

public:
	ULaserPointerGameWorldModule();

	virtual void DispatchLifecycleEvent(ELifecyclePhase Phase) override;
};

UCLASS()
class LASERPOINTER_API ULaserPointerGameInstanceModule : public UGameInstanceModule
{
	GENERATED_BODY()

public:
	ULaserPointerGameInstanceModule();

	virtual void DispatchLifecycleEvent(ELifecyclePhase Phase) override;
};
