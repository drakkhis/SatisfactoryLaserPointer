#include "LaserPointerModule.h"

#include "CoreGlobals.h"
#include "LaserPointerHooks.h"
#include "Misc/CoreMiscDefines.h"
#include "Modules/ModuleManager.h"
#include "Templates/UniquePtr.h"
#include "UObject/GCObject.h"
#include "UObject/UObjectGlobals.h"

DEFINE_LOG_CATEGORY(LogLaserPointer);

namespace
{
class FLaserPointerAssetRooter final : public FGCObject
{
public:
	void Add(UObject* Object)
	{
		if (IsValid(Object))
		{
			KeepAliveObjects.AddUnique(Object);
		}
	}

	void Reset()
	{
		KeepAliveObjects.Reset();
	}

	virtual void AddReferencedObjects(FReferenceCollector& Collector) override
	{
		Collector.AddReferencedObjects(KeepAliveObjects);
	}

	virtual FString GetReferencerName() const override
	{
		return TEXT("FLaserPointerAssetRooter");
	}

private:
	TArray<TObjectPtr<UObject>> KeepAliveObjects;
};

TUniquePtr<FLaserPointerAssetRooter> GLaserPointerAssetRooter;
} // namespace

void FLaserPointerModule::StartupModule()
{
	constexpr bool bIsEditorBuild = (WITH_EDITOR != 0);
	if (!bIsEditorBuild && !GIsEditor && !IsRunningCommandlet())
	{
		FLaserPointerHooks::InstallRuntimeHooks();
		UE_LOG(LogLaserPointer, Log, TEXT("LaserPointer runtime module initialized."));
	}
	else
	{
		UE_LOG(LogLaserPointer, Log, TEXT("LaserPointer module initialized (Editor/Commandlet; runtime hooks skipped)."));
	}
}

void FLaserPointerModule::KeepAssetAlive(UObject* Object)
{
	if (!IsValid(Object) || IsRunningCommandlet() || IsEngineExitRequested() || !IsInGameThread())
	{
		return;
	}
	if (!GLaserPointerAssetRooter)
	{
		GLaserPointerAssetRooter = MakeUnique<FLaserPointerAssetRooter>();
	}
	GLaserPointerAssetRooter->Add(Object);
}

void FLaserPointerModule::ShutdownModule()
{
	FLaserPointerHooks::UninstallRuntimeHooks();
	if (GLaserPointerAssetRooter)
	{
		GLaserPointerAssetRooter->Reset();
		GLaserPointerAssetRooter.Reset();
	}
}

IMPLEMENT_MODULE(FLaserPointerModule, LaserPointer)
