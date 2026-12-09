#pragma once

#include "Modules/ModuleManager.h"
#include "UObject/StrongObjectPtr.h"

class UBattleSkillCompilerExtension;

class FMuksiEditorModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

private:
	TStrongObjectPtr<UBattleSkillCompilerExtension>
		SkillCompilerExtension;
};