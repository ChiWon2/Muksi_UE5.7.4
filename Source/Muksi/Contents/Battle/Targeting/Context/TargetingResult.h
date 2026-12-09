#pragma once

#include "CoreMinimal.h"
#include "Muksi/Contents/Battle/Targeting/Context/TargetingStepResult.h"
#include "Muksi/Contents/Battle/Grid/BattleSidestepPlan.h"
#include "TargetingResult.generated.h"

USTRUCT(BlueprintType)
struct FTargetingResult
{
	GENERATED_BODY()

	// 기존 일반 Targeting 결과
	UPROPERTY(BlueprintReadOnly, Category = "Targeting")
	TArray<FTargetingStepResult> Steps;

	// Sidestep 결과 존재 여부
	UPROPERTY(BlueprintReadOnly, Category = "Targeting|Sidestep")
	bool bHasSidestepPlan = false;

	// Sidestep 회전 계획
	UPROPERTY(BlueprintReadOnly, Category = "Targeting|Sidestep")
	FBattleSidestepPlan SidestepPlan;

	bool HasResult() const
	{
		return !Steps.IsEmpty() || bHasSidestepPlan;
	}

	const FTargetingStepResult* GetStep(int32 StepIndex) const
	{
		return Steps.IsValidIndex(StepIndex)
			? &Steps[StepIndex]
			: nullptr;
	}

	FTargetingStepResult* GetMutableStep(int32 StepIndex)
	{
		return Steps.IsValidIndex(StepIndex)
			? &Steps[StepIndex]
			: nullptr;
	}

	const FTargetingStepResult* GetLastStep() const
	{
		return Steps.IsEmpty() ? nullptr : &Steps.Last();
	}

	void Reset()
	{
		Steps.Empty();

		bHasSidestepPlan = false;
		SidestepPlan = FBattleSidestepPlan{};
	}
};
