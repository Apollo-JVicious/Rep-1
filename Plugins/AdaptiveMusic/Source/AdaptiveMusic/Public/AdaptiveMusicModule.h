#pragma once

#include "Modules/ModuleManager.h"

class FAdaptiveMusicModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
