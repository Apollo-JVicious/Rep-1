#pragma once

#include "Modules/ModuleManager.h"

class FHairPhysicsModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
