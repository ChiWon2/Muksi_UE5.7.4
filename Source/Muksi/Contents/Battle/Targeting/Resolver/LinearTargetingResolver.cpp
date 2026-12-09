
#include "Muksi/Contents/Battle/Targeting/Resolver/LinearTargetingResolver.h"

#include "Muksi/Contents/Battle/Grid/BattleGridManager.h"
#include "Muksi/Contents/Battle/Character/BattleCharacterBase.h"

bool FLinearTargetingResolver::CollectRangeCoords(
    ABattleGridManager* GridManager,
    const FLinearTargetingData& TargetingData,
    const FHexOffsetCoord& OriginCoord,
    const FHexOffsetCoord& OpponentCoord,
    TArray<FHexOffsetCoord>& OutCoords
)
{
    OutCoords.Reset();

    // 1차원 그리드만 처리
    if (!IsValid(GridManager) ||
        GridManager->GetGridHeight() != 1 ||
        !GridManager->IsValidCoord(OriginCoord) ||
        !GridManager->IsValidCoord(OpponentCoord) ||
        OriginCoord.Y != OpponentCoord.Y ||
        OriginCoord.X == OpponentCoord.X ||
        TargetingData.MaxRange <= 0)
    {
        return false;
    }

    // 상대방이 위치한 방향
    const int32 FrontStep =
        OpponentCoord.X > OriginCoord.X ? 1 : -1;

    const int32 BackStep = -FrontStep;

    const bool bIncludeFront =
        TargetingData.Direction ==
            ELinearTargetDirection::Forward ||
        TargetingData.Direction ==
            ELinearTargetDirection::Both;

    const bool bIncludeBack =
        TargetingData.Direction ==
            ELinearTargetDirection::Backward ||
        TargetingData.Direction ==
            ELinearTargetDirection::Both;

    // 방향별 최대 사거리까지 계산
    auto CollectDirection = [&](int32 StepX)
    {
        for (int32 Distance = 1;
             Distance <= TargetingData.MaxRange;
             ++Distance)
        {
            const FHexOffsetCoord CurrentCoord(
                OriginCoord.X + StepX * Distance,
                OriginCoord.Y
            );

            // 경기장 경계 밖으로 나가면 중지
            if (!GridManager->IsValidCoord(CurrentCoord))
            {
                break;
            }

            OutCoords.Add(CurrentCoord);
        }
    };

    if (bIncludeFront)
    {
        CollectDirection(FrontStep);
    }

    if (bIncludeBack)
    {
        CollectDirection(BackStep);
    }

    return true;
}

bool FLinearTargetingResolver::IsMoveToTargetCoordValid(ABattleGridManager* GridManager,
    const FLinearTargetingData& TargetingData, const FHexOffsetCoord& OriginCoord, const FHexOffsetCoord& OpponentCoord,
    const FHexOffsetCoord& CandidateCoord)
{
    // MoveToTarget이 아니면 좌표 선택을 허용하지 않음
    if (TargetingData.ActionMode !=
        ELinearTargetActionMode::MoveToTarget)
    {
        return false;
    }

    TArray<FHexOffsetCoord> SelectableCoords;

    // Direction, MaxRange, 경기장 경계 검사
    if (!CollectRangeCoords(
        GridManager,
        TargetingData,
        OriginCoord,
        OpponentCoord,
        SelectableCoords))
    {
        return false;
    }

    // 선택한 좌표가 허용 범위에 포함되는지 확인
    return SelectableCoords.Contains(CandidateCoord);
}

bool FLinearTargetingResolver::BuildStationaryGroups(ABattleGridManager* GridManager,
    const FLinearTargetingData& TargetingData, const FHexOffsetCoord& OriginCoord, const FHexOffsetCoord& OpponentCoord,
    TArray<FTargetingGroup>& OutGroups)
{
    OutGroups.Reset();

    // Stationary인 경우에만 자동 범위 생성
    if (TargetingData.ActionMode !=
        ELinearTargetActionMode::Stationary)
    {
        return false;
    }
    // 사거리 0인 제자리 스킬 처리
    if (TargetingData.MaxRange == 0)
    {
        if (!IsValid(GridManager) ||
        GridManager->GetGridHeight() != 1 ||
        !GridManager->IsValidCoord(OriginCoord))
        {
            return false;
        }

        FTargetingGroup& SelfGroup =
            OutGroups.AddDefaulted_GetRef();

        SelfGroup.Direction = INDEX_NONE;
        SelfGroup.PathRange = 0;

        // 자신의 위치를 범위에 포함
        SelfGroup.PathCoords.Add(OriginCoord);
        SelfGroup.AffectedCoords.Add(OriginCoord);

        return true;
    }

    TArray<FHexOffsetCoord> RangeCoords;

    if (!CollectRangeCoords(
        GridManager,
        TargetingData,
        OriginCoord,
        OpponentCoord,
        RangeCoords))
    {
        return false;
    }

    // 상대를 바라보는 방향
    const int32 FrontStep =
        OpponentCoord.X > OriginCoord.X ? 1 : -1;

    FTargetingGroup FrontGroup;
    FTargetingGroup BackGroup;

    for (const FHexOffsetCoord& Coord : RangeCoords)
    {
        const int32 DeltaX = Coord.X - OriginCoord.X;

        if (DeltaX * FrontStep > 0)
        {
            FrontGroup.PathCoords.Add(Coord);
        }
        else
        {
            BackGroup.PathCoords.Add(Coord);
        }
    }

    // 전방 범위
    if (!FrontGroup.PathCoords.IsEmpty())
    {
        FrontGroup.PathRange = FrontGroup.PathCoords.Num();

        FrontGroup.AffectedCoords = FrontGroup.PathCoords;

        FrontGroup.Direction =
            FHexGridMath::GetClosestDirection(
                OriginCoord,
                FrontGroup.PathCoords.Last()
            );

        OutGroups.Add(MoveTemp(FrontGroup));
    }
    // 후방 범위
    if (!BackGroup.PathCoords.IsEmpty())
    {
        BackGroup.PathRange = BackGroup.PathCoords.Num();

        BackGroup.AffectedCoords = BackGroup.PathCoords;

        BackGroup.Direction =
            FHexGridMath::GetClosestDirection(
                OriginCoord,
                BackGroup.PathCoords.Last()
            );

        OutGroups.Add(MoveTemp(BackGroup));
    }

    return !OutGroups.IsEmpty();
}

bool FLinearTargetingResolver::TryGetOpponentCoord(const ABattleGridManager* GridManager,
    const ABattleCharacterBase* SourceCharacter, EBattleSimulationWorldType WorldType,
    FHexOffsetCoord& OutOpponentCoord)
{
    OutOpponentCoord = FHexOffsetCoord::Invalid();

    if (!IsValid(GridManager) ||
        !IsValid(SourceCharacter))
    {
        return false;
    }

    const FHexOffsetCoord SourceCoord =
        SourceCharacter->GetCharacterCoord();

    for (const FBattleGridCell& Cell :
         GridManager->GetGridCells(WorldType))
    {
        if (!Cell.bOccupied ||
            Cell.GridCoord == SourceCoord)
        {
            continue;
        }

        const ABattleCharacterBase* Character =
            Cast<ABattleCharacterBase>(
                Cell.OccupyingActor.Get()
            );

        if (!IsValid(Character) ||
            Character == SourceCharacter)
        {
            continue;
        }

        OutOpponentCoord = Cell.GridCoord;
        return true;
    }

    return false;
}

bool FLinearTargetingResolver::ResolveTargetingResult(ABattleCharacterBase* Attacker, ABattleGridManager* GridManager,
    EBattleSimulationWorldType WorldType, const FLinearTargetingData& TargetingData,
    const FTargetingIntent& TargetingIntent, FTargetingResult& OutResult)
{
    OutResult.Reset();

    if (!IsValid(Attacker) ||
        !IsValid(GridManager) ||
        GridManager->GetGridHeight() != 1 ||
        TargetingIntent.Steps.Num() != 1)
    {
        return false;
    }

    const FHexOffsetCoord OriginCoord =
        Attacker->GetCharacterCoord();

    if (!GridManager->IsValidCoord(OriginCoord))
    {
        return false;
    }

    FHexOffsetCoord OpponentCoord;

    if (!TryGetOpponentCoord(
        GridManager,
        Attacker,
        WorldType,
        OpponentCoord))
    {
        return false;
    }

    FTargetingStepResult StepResult;
    StepResult.Step.OriginCoord = OriginCoord;

    // =========================================
    // Stationary
    // =========================================
    if (TargetingData.ActionMode == ELinearTargetActionMode::Stationary)
    {
        StepResult.Step.TargetCoord = OriginCoord;

        if (!BuildStationaryGroups(
            GridManager,
            TargetingData,
            OriginCoord,
            OpponentCoord,
            StepResult.Groups))
        {
            return false;
        }

        // 단일 방향의 Fixed Range인 경우
        if (TargetingData.Direction !=
                ELinearTargetDirection::Both &&
            StepResult.Groups.Num() == 1)
        {
            const FTargetingGroup& Group =
                StepResult.Groups[0];

            StepResult.Step.Direction = Group.Direction;
        }
    }
    // =========================================
    // MoveToTarget
    // =========================================
    else if (TargetingData.ActionMode ==
        ELinearTargetActionMode::MoveToTarget)
    {
        const FTargetingStepIntent& StepIntent =
            TargetingIntent.Steps[0];

        // 기존 Intent에는 시작점 기준 상대 이동량이 저장됨
        // 1차원에서는 X축 이동량만 사용
        const int32 DeltaX =
            StepIntent.RelativeOffset.X;

        const FHexOffsetCoord TargetCoord(
            OriginCoord.X + DeltaX,
            OriginCoord.Y
        );

        if (!IsMoveToTargetCoordValid(
            GridManager,
            TargetingData,
            OriginCoord,
            OpponentCoord,
            TargetCoord))
        {
            return false;
        }

        StepResult.Step.TargetCoord = TargetCoord;
        StepResult.Step.Direction = StepIntent.Direction;

        FTargetingGroup& Group =
            StepResult.Groups.AddDefaulted_GetRef();

        Group.Direction = StepIntent.Direction;
        Group.PathRange = FMath::Abs(DeltaX);

        const int32 StepX = DeltaX > 0 ? 1 : -1;

        // 시작 칸을 제외한 선택 사거리
        for (int32 Index = 1;
             Index <= Group.PathRange;
             ++Index)
        {
            const FHexOffsetCoord CurrentCoord(
                OriginCoord.X + StepX * Index,
                OriginCoord.Y
            );

            Group.PathCoords.Add(CurrentCoord);
        }

        // 선택한 사거리 전체를 효과 범위로 설정
        Group.AffectedCoords = Group.PathCoords;
    }
    else
    {
        return false;
    }

    // 실제 효과 범위에 있는 캐릭터 조회
    for (FTargetingGroup& Group : StepResult.Groups)
    {
        GridManager->GetCharactersAtCoords(
            WorldType,
            Group.AffectedCoords,
            Group.Targets
        );

        // 공격자 자신은 대상에서 제외
        Group.Targets.RemoveAll(
            [Attacker](
                const TObjectPtr<ABattleCharacterBase>& Target)
            {
                return !IsValid(Target.Get()) ||
                       Target.Get() == Attacker;
            }
        );
    }
    
    OutResult.Steps.Add(MoveTemp(StepResult));

    return true;
}

bool FLinearTargetingResolver::BuildInheritedTargetingResult(ABattleCharacterBase* Attacker,
    ABattleGridManager* GridManager, EBattleSimulationWorldType WorldType, const FLinearTargetingData& NewTargetingData,
    const FTargetingResult& PreviousResult, FTargetingResult& OutResult)
{
    OutResult.Reset();

    if (!IsValid(Attacker) ||
        !IsValid(GridManager) ||
        GridManager->GetGridHeight() != 1 ||
        NewTargetingData.MaxRange <= 0)
    {
        return false;
    }

    // 현재는 Linear Targeting만 지원
    if (NewTargetingData.TargetingType !=
            EBattleTargetingType::Linear ||
        PreviousResult.bHasSidestepPlan)
    {
        return false;
    }

    if (PreviousResult.Steps.Num() != 1)
        return false;

    const FTargetingStepResult& PreviousStep =
        PreviousResult.Steps[0];

    // 현재는 단일 방향 Targeting만 지원
    if (PreviousStep.Groups.Num() != 1)
        return false;

    const FTargetingGroup& PreviousGroup =
        PreviousStep.Groups[0];

    if (PreviousGroup.PathCoords.IsEmpty())
        return false;

    const FHexOffsetCoord PreviousOrigin =
        PreviousStep.Step.OriginCoord;

    const FHexOffsetCoord PreviousEnd =
        PreviousGroup.GetRangeEndCoord();

    const FHexOffsetCoord CurrentOrigin =
        Attacker->GetCharacterCoord();

    if (!GridManager->IsValidCoord(PreviousOrigin) ||
        !GridManager->IsValidCoord(PreviousEnd) ||
        !GridManager->IsValidCoord(CurrentOrigin))
    {
        return false;
    }
    // 기존 Targeting 방향 계산
    const int32 OriginalDeltaX =
        PreviousEnd.X - PreviousOrigin.X;

    if (OriginalDeltaX == 0)
        return false;

    const int32 StepX =
        OriginalDeltaX > 0 ? 1 : -1;

    const int32 OriginalRange =
        FMath::Abs(OriginalDeltaX);

    // 기존 시작 위치에서 실제로 이동한 거리
    const int32 ConsumedRange =
        (CurrentOrigin.X - PreviousOrigin.X) * StepX;

    // 기존 Targeting 범위 밖으로 이동한 경우
    if (ConsumedRange < 0 ||
        ConsumedRange > OriginalRange ||
        CurrentOrigin.Y != PreviousOrigin.Y)
    {
        return false;
    }

    const int32 RemainingRange =
        OriginalRange - ConsumedRange;

    // 새로운 스킬의 최대 사거리 적용
    const int32 EffectiveRange =
        FMath::Min(
            RemainingRange,
            NewTargetingData.MaxRange
        );
    FTargetingStepResult NewStepResult;

    NewStepResult.Step.OriginCoord =
        CurrentOrigin;

    NewStepResult.Step.Direction =
        PreviousGroup.Direction;

    FTargetingGroup& NewGroup =
        NewStepResult.Groups.AddDefaulted_GetRef();

    NewGroup.Direction =
        PreviousGroup.Direction;

    // 기존 Targeting 범위 내에서만 좌표 생성
    for (int32 Distance = 1;
         Distance <= EffectiveRange;
         ++Distance)
    {
        const FHexOffsetCoord Coord(
            CurrentOrigin.X + StepX * Distance,
            CurrentOrigin.Y
        );

        if (!GridManager->IsValidCoord(Coord))
            break;

        // 기존 스킬의 범위를 벗어나지 않도록 제한
        if (!PreviousGroup.PathCoords.Contains(Coord))
            break;

        NewGroup.PathCoords.Add(Coord);
    }

    NewGroup.PathRange =
        NewGroup.PathCoords.Num();

    NewGroup.AffectedCoords =
        NewGroup.PathCoords;
    if (NewTargetingData.ActionMode ==
     ELinearTargetActionMode::Stationary)
    {
        // 기존 Fixed Range 동작 유지
        NewStepResult.Step.TargetCoord =
            CurrentOrigin;
    }
    else if (NewTargetingData.ActionMode ==
        ELinearTargetActionMode::MoveToTarget)
    {
        // Selectable Range의 목적지 설정
        NewStepResult.Step.TargetCoord =
            NewGroup.PathCoords.IsEmpty()
            ? CurrentOrigin
            : NewGroup.GetRangeEndCoord();
    }
    else
    {
        return false;
    }
    GridManager->GetCharactersAtCoords(
        WorldType,
        NewGroup.AffectedCoords,
        NewGroup.Targets
    );

    // 공격자 자신과 유효하지 않은 대상 제외
    NewGroup.Targets.RemoveAll(
        [Attacker](
            const TObjectPtr<ABattleCharacterBase>& Target)
        {
            return !IsValid(Target.Get()) ||
                   Target.Get() == Attacker;
        }
    );

    UE_LOG(
        LogTemp,
        Display,
        TEXT("[LinearTargetingResolver] Inherited Range. "
             "Original=%d Consumed=%d Remaining=%d "
             "NewMax=%d Applied=%d World=%d"),
        OriginalRange,
        ConsumedRange,
        RemainingRange,
        NewTargetingData.MaxRange,
        NewGroup.PathRange,
        static_cast<int32>(WorldType)
    );

    OutResult.Steps.Add(
        MoveTemp(NewStepResult)
    );

    return true;
}
