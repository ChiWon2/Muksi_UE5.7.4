#include "Muksi/Contents/Battle/Targeting/Condition/Path/Cond_TargetingPathReachable.h"

#include "Muksi/Contents/Battle/Grid/BattleGridManager.h"
#include "Muksi/Contents/Battle/Grid/Navigation/BattleGridNavigationComponent.h"
#include "Muksi/Contents/Battle/Targeting/Condition/Context/TargetingConditionContext.h"
#include "Muksi/Contents/Battle/Character/BattleCharacterBase.h"

bool FCond_TargetingPathReachable::Evaluate(
    UObject* WorldContext,
    const FCond_TargetingPathReachable& Condition)
{
    const UTargetingConditionContext* Context =
        Cast<UTargetingConditionContext>(WorldContext);

    if (!Context || !IsValid(Context->GridManager))
    {
        return false;
    }

    const FHexOffsetCoord EvaluatedCoord = Context->TargetCoord;

    if (Condition.MaxDistance >= 0 &&
        FHexGridMath::GetHexDistance(Context->OriginCoord, EvaluatedCoord) >
            Condition.MaxDistance)
    {
        return false;
    }

    if (Context->OriginCoord == EvaluatedCoord)
    {
        return true;
    }

    UBattleGridNavigationComponent* Navigation =
        Context->GridManager->GetNavigationComponent();

    if (!Navigation)
    {
        return false;
    }

    const AActor* MovingActor = Context->SourceCharacter.Get();

    TArray<FHexOffsetCoord> Path;
    if (Navigation->FindGroundPath(
        Context->GridWorldType,
        Context->OriginCoord,
        EvaluatedCoord,
        Path,
        MovingActor))
    {
        return true;
    }
    
    // 1차원 그리드의 StopBefore 타겟팅 처리
    if (Condition.bAllowStopBeforeCharacter &&
        Context->GridManager->GetGridHeight() == 1 &&
        Context->OriginCoord.Y == EvaluatedCoord.Y &&
        Context->GridManager->IsValidCoord(EvaluatedCoord))
    {
        const int32 DeltaX =
            EvaluatedCoord.X - Context->OriginCoord.X;

        const int32 StepX = DeltaX > 0 ? 1 : -1;
        const int32 Distance = FMath::Abs(DeltaX);

        // 목적지 자체는 이동 가능한 지형이어야 함
        const FBattleGridCell* GoalCell =
            Context->GridManager->GetCellByCoord(
                Context->GridWorldType,
                EvaluatedCoord
            );

        if (!GoalCell || !GoalCell->bWalkable)
        {
            return false;
        }

        // 시작점 다음 칸부터 목적지 직전까지 확인
        for (int32 Step = 1; Step < Distance; ++Step)
        {
            const FHexOffsetCoord CurrentCoord(
                Context->OriginCoord.X + StepX * Step,
                Context->OriginCoord.Y
            );

            const FBattleGridCell* Cell =
                Context->GridManager->GetCellByCoord(
                    Context->GridWorldType,
                    CurrentCoord
                );

            if (!Cell || !Cell->bWalkable)
            {
                return false;
            }

            if (!Cell->bOccupied)
            {
                continue;
            }

            const ABattleCharacterBase* OtherCharacter =
                Cast<ABattleCharacterBase>(
                    Cell->OccupyingActor.Get()
                );

            // 처음 만난 점유자가 다른 캐릭터라면
            // 해당 캐릭터 바로 앞에서 정지 가능
            if (IsValid(OtherCharacter) &&
                OtherCharacter != Context->SourceCharacter.Get())
            {
                return true;
            }

            return false;
        }
    }

    if (!Condition.bAllowOccupiedGoal)
    {
        return false;
    }

    // 목적지 자체가 현재 점유되어 있어도, 목적지 주변까지 도달할 수 있다면
    // 선택 단계의 예측 목적지로 허용한다.
    for (const FHexOffsetCoord& Neighbor :
        Context->GridManager->GetHexNeighbors(EvaluatedCoord))
    {
        Path.Reset();

        if (Neighbor == Context->OriginCoord ||
            Navigation->FindGroundPath(
                Context->GridWorldType,
                Context->OriginCoord,
                Neighbor,
                Path,
                MovingActor))
        {
            return true;
        }
    }

    return false;
}
