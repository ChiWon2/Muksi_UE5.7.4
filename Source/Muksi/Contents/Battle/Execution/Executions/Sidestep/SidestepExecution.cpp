#include "Muksi/Contents/Battle/Execution/Executions/Sidestep/SidestepExecution.h"

#include "Muksi/Contents/Battle/Grid/BattleGridManager.h"
#include "Muksi/Contents/Battle/Character/BattleCharacterBase.h"

void USidestepExecution::Execute(
	const FBattleExecutionContext& Context,
	FBattleExecutionFinished OnFinished)
{
	// 1. 실행에 필요한 데이터 확인
	if (!IsValid(Context.Attacker.Get()) ||
		!IsValid(Context.BattleGridManager.Get()) ||
		!Context.TargetingResult.bHasSidestepPlan)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[SidestepExecution] Invalid execution context.")
		);

		FinishExecution(OnFinished);
		return;
	}

	// 2. 계산된 횡이동 계획 읽기
	const FBattleSidestepPlan& Plan =
		Context.TargetingResult.SidestepPlan;

	UE_LOG(
		LogTemp,
		Display,
		TEXT("[SidestepExecution] World=%d, "
			 "RequestedAngle=%.2f, ActualAngle=%.2f, "
			 "Reached=%s"),
		static_cast<int32>(Context.GridWorldType),
		Plan.RequestedAngleDegrees,
		Plan.ActualAngleDegrees,
		Plan.bReachedRequestedAngle
			? TEXT("true")
			: TEXT("false")
	);

	// 3. Simulation World에서만 횡이동 회전 적용
	constexpr EBattleSimulationWorldType ActualWorld =
		EBattleSimulationWorldType::PlayerActualEnemyActual;

	if (Context.GridWorldType == ActualWorld)
{
    // 실제 전투 World 회전 적용
    ABattleCharacterBase* MovingCharacter =
        Context.Attacker.Get();

    ABattleCharacterBase* PivotCharacter = nullptr;

    // 1대1 전투 기준으로 상대 캐릭터 탐색
    const TArray<FBattleGridCell>& Cells =
        Context.BattleGridManager->GetGridCells(ActualWorld);

    for (const FBattleGridCell& Cell : Cells)
    {
        ABattleCharacterBase* Character =
            Cast<ABattleCharacterBase>(
                Cell.OccupyingActor.Get()
            );

        if (IsValid(Character) &&
            Character != MovingCharacter)
        {
            PivotCharacter = Character;
            break;
        }
    }

    if (!IsValid(PivotCharacter))
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("[SidestepExecution] Pivot character not found.")
        );

        FinishExecution(OnFinished);
        return;
    }

    // 실제 회전 적용
    FBattleSidestepPlan AppliedPlan;

    const bool bApplied =
        Context.BattleGridManager->TryApplySidestepRotation(
            MovingCharacter,
            PivotCharacter,
            Plan.ActualAngleDegrees,
            AppliedPlan
        );

    if (bApplied)
    {
        UE_LOG(
            LogTemp,
            Display,
            TEXT("[SidestepExecution] Actual rotation applied. Angle=%.2f"),
            AppliedPlan.ActualAngleDegrees
        );
    }
    else
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("[SidestepExecution] Actual rotation failed.")
        );
    }
}
else
{
    // Simulation World는 기존 방식 유지
    const bool bApplied =
        Context.BattleGridManager->TryApplySimulationSidestepRotation(
            Context.GridWorldType,
            Plan
        );

    if (bApplied)
    {
        UE_LOG(
            LogTemp,
            Display,
            TEXT("[SidestepExecution] Simulation rotation applied. World=%d"),
            static_cast<int32>(Context.GridWorldType)
        );
    }
    else
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("[SidestepExecution] Simulation rotation failed. World=%d"),
            static_cast<int32>(Context.GridWorldType)
        );
    }
}

	// 횡이동 회전 처리 완료
	FinishExecution(OnFinished);
}