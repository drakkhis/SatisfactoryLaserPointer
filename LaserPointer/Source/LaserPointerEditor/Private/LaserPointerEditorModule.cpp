#include "Modules/ModuleInterface.h"
#include "Modules/ModuleManager.h"

class FLaserPointerEditorModule final : public IModuleInterface
{
public:
	virtual void StartupModule() override {}
	virtual void ShutdownModule() override {}
};

IMPLEMENT_MODULE(FLaserPointerEditorModule, LaserPointerEditor)
