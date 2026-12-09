#include "BattleSkillCompilerExtension.h"

#include "Engine/Blueprint.h"
#include "KismetCompiler.h"
#include "Muksi/Contents/Battle/Execution/Skill/BattleSkillExecution.h"

void UBattleSkillCompilerExtension::ProcessBlueprintCompiled(
	const FKismetCompilerContext& CompilationContext,
	const FBlueprintCompiledData& Data)
{
	Super::ProcessBlueprintCompiled(CompilationContext, Data);

	UBlueprint* Blueprint = CompilationContext.Blueprint;

	if (!IsValid(Blueprint) || !Blueprint->ParentClass)
		return;

	// BattleSkillExecution을 상속받은 BP만 처리
	if (!Blueprint->ParentClass->IsChildOf(
		UBattleSkillExecution::StaticClass()))
	{
		return;
	}

	UE_LOG(
		LogTemp,
		Display,
		TEXT("[BattleSkillCompilerExtension] Compiled. Blueprint=%s"),
		*Blueprint->GetName()
	);
}