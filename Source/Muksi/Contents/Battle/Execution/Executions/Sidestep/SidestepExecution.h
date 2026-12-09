
#pragma once

#include "CoreMinimal.h"
#include "Muksi/Contents/Battle/Execution/Core/BattleExecution.h"
#include "SidestepExecution.generated.h"

UCLASS(Blueprintable, EditInlineNew, DefaultToInstanced)
class MUKSI_API USidestepExecution : public UBattleExecution
{
	GENERATED_BODY()

public:
	virtual void Execute(
		const FBattleExecutionContext& Context,
		FBattleExecutionFinished OnFinished
	) override;
};