#include "LaserPointerModule.h"

#include "CoreGlobals.h"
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
	UE_LOG(LogLaserPointer, Log, TEXT("LaserPointer module started."));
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
	if (GLaserPointerAssetRooter)
	{
		GLaserPointerAssetRooter->Reset();
		GLaserPointerAssetRooter.Reset();
	}
}

IMPLEMENT_MODULE(FLaserPointerModule, LaserPointer)
