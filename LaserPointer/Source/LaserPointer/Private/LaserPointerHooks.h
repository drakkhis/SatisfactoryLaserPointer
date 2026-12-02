#pragma once

#include "CoreMinimal.h"

class FLaserPointerHooks final
{
public:
	static void InstallRuntimeHooks();
	static void UninstallRuntimeHooks();
};
