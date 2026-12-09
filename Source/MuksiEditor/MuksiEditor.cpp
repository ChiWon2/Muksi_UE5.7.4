#include "MuksiEditor.h"

#include "CoreMinimal.h"
#include "BattleSkillCompilerExtension.h"
#include "BlueprintCompilationManager.h"
#include "Engine/Blueprint.h"

void FMuksiEditorModule::StartupModule()
{
	UE_LOG(
		LogTemp,
		Display,
		TEXT("[MuksiEditor] StartupModule")
	);

	SkillCompilerExtension.Reset(
		NewObject<UBattleSkillCompilerExtension>(
			GetTransientPackage()
		)
	);

	FBlueprintCompilationManager::RegisterCompilerExtension(
		UBlueprint::StaticClass(),
		SkillCompilerExtension.Get()
	);

	UE_LOG(
		LogTemp,
		Display,
		TEXT("[MuksiEditor] SkillCompilerExtension registered.")
	);
}

void FMuksiEditorModule::ShutdownModule()
{
	SkillCompilerExtension.Reset();

	UE_LOG(
		LogTemp,
		Display,
		TEXT("[MuksiEditor] ShutdownModule")
	);
}

IMPLEMENT_MODULE(FMuksiEditorModule, MuksiEditor)