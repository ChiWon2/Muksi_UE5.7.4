#pragma once

#include "CoreMinimal.h"
#include "BlueprintCompilerExtension.h"
#include "BattleSkillCompilerExtension.generated.h"

UCLASS()
class MUKSIEDITOR_API UBattleSkillCompilerExtension
	: public UBlueprintCompilerExtension
{
	GENERATED_BODY()

protected:
	virtual void ProcessBlueprintCompiled(
		const FKismetCompilerContext& CompilationContext,
		const FBlueprintCompiledData& Data
	) override;
};