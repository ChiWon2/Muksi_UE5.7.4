#include "Muksi/Contents/Battle/Targeting/Session/BattleTargetingSession.h"

#include "Muksi/Contents/Battle/Character/BattleCharacterBase.h"
#include "Muksi/Contents/Battle/Grid/BattleGridManager.h"
#include "Muksi/Contents/Battle/Hex/HexGridMath.h"
#include "Muksi/Contents/Battle/Targeting/Pattern/AreaPattern.h"
#include "Muksi/Contents/Battle/Targeting/Resolver/BattleTargetResolver.h"
#include "Muksi/Contents/Battle/Targeting/Selection/TargetSelection.h"
#include "Muksi/Contents/Battle/Targeting/Types/TargetingOriginSource.h"
#include "Muksi/Contents/Battle/Targeting/Resolver/LinearTargetingResolver.h"


bool UBattleTargetingSession::StartSession(ABattleCharacterBase* InSourceCharacter, ABattleGridManager* InGridManager,
    EBattleSimulationWorldType InGridWorldType, const FTargetingCardData& InCardTargetingData,
    const FLinearTargetingData& InLinearTargetingData)
{
    ResetSession();

    if (!IsValid(InSourceCharacter) || !IsValid(InGridManager))
        return false;

    SourceCharacter = InSourceCharacter;
    GridManager = InGridManager;
    GridWorldType = InGridWorldType;
    CardTargetingData = InCardTargetingData;
    
    LinearTargetingData = InLinearTargetingData;
    // ==========================================
    // 1차원 Sidestep Targeting
    // ==========================================
    if (GridManager->GetGridHeight() == 1 &&
        LinearTargetingData.TargetingType ==
            EBattleTargetingType::Sidestep)
    {
        // Sidestep은 기존 Stationary / MoveToTarget과
        // 다른 선택 방식을 사용한다.
        CurrentStepIndex = 0;
        State = EBattleTargetingSessionState::Selecting;

        return true;
    }
    
    // ==========================================
    // 새로운 1차원 Stationary Targeting
    // ==========================================
    if (GridManager->GetGridHeight() == 1 &&
        LinearTargetingData.ActionMode ==
            ELinearTargetActionMode::Stationary)
    {
        const FHexOffsetCoord OriginCoord =
            SourceCharacter->GetCharacterCoord();

        if (!GridManager->IsValidCoord(OriginCoord))
        {
            return false;
        }

        // 현재 Simulation World의 상대 좌표 조회
        FHexOffsetCoord OpponentCoord;

        if (!FLinearTargetingResolver::TryGetOpponentCoord(
            GridManager.Get(),
            SourceCharacter.Get(),
            GridWorldType,
            OpponentCoord))
        {
            return false;
        }

        // Stationary 결과 생성
        FTargetingStepResult NewResult;

        NewResult.Step.OriginCoord = OriginCoord;

        // Stationary는 별도의 선택 목적지가 없으므로
        // 현재 캐릭터 위치를 기준 좌표로 사용
        NewResult.Step.TargetCoord = OriginCoord;

        if (!FLinearTargetingResolver::BuildStationaryGroups(
            GridManager.Get(),
            LinearTargetingData,
            OriginCoord,
            OpponentCoord,
            NewResult.Groups))
        {
            return false;
        }
        
        //Stationary의 실제 대상 캐릭터 계산
        //AffectedCoords에 포함된 캐릭터를 찾아 Targets에 저장
        for (FTargetingGroup& Group : NewResult.Groups)
        {
            GridManager->GetCharactersAtCoords(
                GridWorldType,
                Group.AffectedCoords,
                Group.Targets
            );

            // 공격자 자신은 대상에서 제외
            Group.Targets.RemoveAll(
                [Source = SourceCharacter.Get()](
                    const TObjectPtr<ABattleCharacterBase>& Target)
                {
                    return !IsValid(Target.Get()) ||
                           Target.Get() == Source;
                }
            );
        }

        // 자동 확정된 결과 저장
        CurrentStepResult = MoveTemp(NewResult);
        CurrentStepIndex = 0;

        // 확정은 ConfirmStep()에서 처리
        State = EBattleTargetingSessionState::Selecting;
        return true;
    }

    // 새로운 1차원 Targeting
    if (GridManager->GetGridHeight() == 1)
    {
        if (LinearTargetingData.ActionMode ==
            ELinearTargetActionMode::MoveToTarget)
        {
            // 기존 TargetingData.Steps와 관계없이
            // 하나의 선택 단계를 시작한다.
            CurrentStepIndex = 0;
            State = EBattleTargetingSessionState::Selecting;
            return true;
        }

        // Stationary는 이후 단계에서 자동 범위와
        // Intent를 생성하도록 연결할 예정
    }

    // 기존 Targeting 시스템 유지
    if (!CardTargetingData.HasSteps())
    {
        State = EBattleTargetingSessionState::Completed;
        return true;
    }

    CurrentStepIndex = 0;
    State = EBattleTargetingSessionState::Selecting;
    return true;
}

bool UBattleTargetingSession::UpdateSelection(const FHexOffsetCoord& CandidateCoord, int32 Direction)
{
    
    if (IsValid(GridManager.Get()) &&
        GridManager->GetGridHeight() == 1 &&
        LinearTargetingData.TargetingType ==
            EBattleTargetingType::Sidestep)
    {
        // Sidestep은 기존 그리드 좌표 선택 방식을 사용하지 않는다.
        // 전용 좌우 방향 선택 기능은 다음 단계에서 연결한다.
        return false;
    }
    
    
    if (IsValid(GridManager.Get()) &&
    GridManager->GetGridHeight() == 1 &&
    LinearTargetingData.ActionMode ==
        ELinearTargetActionMode::Stationary)
    {
        return IsSelecting();
    }
    
    if (!IsSelecting())
    {
        return false;
    }

    if (!CandidateCoord.IsValid())
    {
        // 1차원 그리드에서는 마지막 Targeting 유지
        if (IsValid(GridManager.Get()) &&
            GridManager->GetGridHeight() == 1)
        {
            return false;
        }

        ResetCurrentStep();
        return false;
    }
    
    // =========================================
    // 새로운 1차원 MoveToTarget
    // =========================================
    if (IsValid(GridManager.Get()) &&
        GridManager->GetGridHeight() == 1 &&
        LinearTargetingData.ActionMode ==
            ELinearTargetActionMode::MoveToTarget)
    {
        FTargetingStep Step;

        // 유효하지 않은 좌표라면 마지막 Targeting 유지
        if (!EvaluateLinearMoveCandidate(CandidateCoord, Step))
        {
            return false;
        }

        // 기존 결과 구조와의 호환용
        Step.Direction = Direction;

        FTargetingStepResult NewResult;
        NewResult.Step = Step;

        FTargetingGroup& Group = NewResult.Groups.AddDefaulted_GetRef();
        
        Group.Direction = Step.Direction;

        const int32 DeltaX = Step.TargetCoord.X - Step.OriginCoord.X;

        const int32 StepX = DeltaX > 0 ? 1 : -1;

        const int32 Distance = FMath::Abs(DeltaX);

        Group.PathRange = Distance;

        // 시작 칸은 제외하고 선택한 사거리까지 저장
        for (int32 Index = 1; Index <= Distance; ++Index)
        {
            const FHexOffsetCoord CurrentCoord(
                Step.OriginCoord.X + StepX * Index,
                Step.OriginCoord.Y
            );

            Group.PathCoords.Add(CurrentCoord);
        }

        // 선택한 사거리를 효과 범위로 설정
        Group.AffectedCoords = Group.PathCoords;

        // 효과 범위에 포함된 캐릭터 조회
        GridManager->GetCharactersAtCoords(
            GridWorldType,
            Group.AffectedCoords,
            Group.Targets
        );

        // 스킬 사용자 자신과 유효하지 않은 대상 제외
        Group.Targets.RemoveAll(
            [this](const TObjectPtr<ABattleCharacterBase>& Target)
            {
                return !IsValid(Target.Get()) ||
                       Target.Get() == SourceCharacter.Get();
            }
        );

        CurrentStepResult = MoveTemp(NewResult);
        return true;
    }
    //------------------------------------------------------------------------------------------------------------------

    FTargetingStep Step;
    if (!EvaluateCandidate(CandidateCoord, Step) && !FindNearestValidSelectionStep(CandidateCoord, Step))
    {
        ResetCurrentStep();
        return false;
    }

    Step.Direction = Direction;

    const FTargetingStepCardData* StepData = GetCurrentStepData();
    if (!Step.HasDirection()
        && StepData
        && StepData->Origin.Source == ETargetingOriginSource::PreviousStep
        && !ConfirmedSteps.IsEmpty()
        && ConfirmedSteps.Last().Step.HasDirection())
    {
        Step.Direction = ConfirmedSteps.Last().Step.Direction;
    }

    if (StepData && StepData->Pattern.PatternClass)
    {
        const UAreaPattern* Pattern = StepData->Pattern.PatternClass->GetDefaultObject<UAreaPattern>();
        if (Pattern && Pattern->RequiresDirection() && !Step.HasDirection())
        {
            ResetCurrentStep();
            return false;
        }
    }

    FTargetingStepResult TargetingStepResult;

    if (!StepData || !FBattleTargetResolver::BuildStepResult(GridManager.Get(), GridWorldType, *StepData, Step, TargetingStepResult))
    {
        ResetCurrentStep();
        return false;
    }

    CurrentStepResult = MoveTemp(TargetingStepResult);
    return true;
}

ETargetingConfirmResult UBattleTargetingSession::ConfirmStep()
{
    // ==========================================
    // 새로운 1차원 Side Step
    // ==========================================
    if (IsValid(GridManager.Get()) &&
    GridManager->GetGridHeight() == 1 &&
    LinearTargetingData.TargetingType ==
        EBattleTargetingType::Sidestep)
    {
        // 1. Targeting 상태와 방향 선택 여부 확인
        if (!IsSelecting() ||
            !IsValid(SourceCharacter.Get()) ||
            SelectedSidestepDirection ==
                EBattleSidestepDirection::None ||
            !ConfirmedSteps.IsEmpty())
        {
            return ETargetingConfirmResult::Failed;
        }

        // 2. 선택한 방향의 횡이동 계획 검증
        FBattleSidestepPlan SidestepPlan;

        if (!TryBuildSidestepPreviewPlan(
            SelectedSidestepDirection,
            SidestepPlan))
        {
            return ETargetingConfirmResult::Failed;
        }

        // 3. 선택한 방향을 Intent에 저장
        Intent.Reset();

        Intent.SidestepDirection =
            SelectedSidestepDirection;

        // 4. Targeting 완료
        State = EBattleTargetingSessionState::Completed;

        return ETargetingConfirmResult::Completed;
    }
    
    // ==========================================
    // 새로운 1차원 MoveToTarget
    // ==========================================
    if (IsValid(GridManager.Get()) &&
    GridManager->GetGridHeight() == 1 &&
    LinearTargetingData.ActionMode ==
        ELinearTargetActionMode::Stationary)
    {
        if (!IsSelecting() ||
            !CurrentStepResult.Step.HasOriginCoord() ||
            CurrentStepResult.Groups.IsEmpty() ||
            !ConfirmedSteps.IsEmpty())
        {
            return ETargetingConfirmResult::Failed;
        }

        // 계산된 범위 확정
        ConfirmedSteps.Add(CurrentStepResult);

        FTargetingStepIntent StepIntent;
        StepIntent.RelativeOffset = FHexCubeCoord();

        // 단일 방향으로 설정된 Fixed Range
        if (LinearTargetingData.Direction !=
                ELinearTargetDirection::Both &&
            CurrentStepResult.Groups.Num() == 1)
        {
            const FTargetingGroup& Group =
                CurrentStepResult.Groups[0];

            if (!Group.PathCoords.IsEmpty())
            {
                const FHexOffsetCoord& OriginCoord =
                    CurrentStepResult.Step.OriginCoord;

                const FHexOffsetCoord& EndCoord =
                    Group.PathCoords.Last();

                // 시작 위치 기준 상대적인 사거리
                StepIntent.RelativeOffset =
                    FHexGridMath::OffsetToCube(EndCoord) -
                    FHexGridMath::OffsetToCube(OriginCoord);

                // 사거리 끝 좌표
                StepIntent.SelectedCoord = EndCoord;

                // 이전 단계에서 구현한 Group 방향
                StepIntent.Direction = Group.Direction;
            }
        }

        Intent.Reset();
        Intent.Steps.Add(MoveTemp(StepIntent));

        State = EBattleTargetingSessionState::Completed;

        return ETargetingConfirmResult::Completed;
    }
    
    if (IsValid(GridManager.Get()) &&
        GridManager->GetGridHeight() == 1 &&
        LinearTargetingData.ActionMode ==
            ELinearTargetActionMode::MoveToTarget)
    {
        if (!IsSelecting() ||
            !CurrentStepResult.Step.HasOriginCoord() ||
            !CurrentStepResult.Step.HasTargetCoord() ||
            !ConfirmedSteps.IsEmpty())
        {
            return ETargetingConfirmResult::Failed;
        }

        const FTargetingStep& Step =
            CurrentStepResult.Step;

        // 선택 결과를 Intent로 변환
        FTargetingStepIntent StepIntent;

        StepIntent.RelativeOffset =
            FHexGridMath::OffsetToCube(Step.TargetCoord) -
            FHexGridMath::OffsetToCube(Step.OriginCoord);

        // 선택한 절대 그리드 좌표 저장
        StepIntent.SelectedCoord = Step.TargetCoord;

        // 선택한 방향 저장
        StepIntent.Direction = Step.Direction;

        // 기존 결과 구조를 재사용
        Intent.Reset();
        Intent.Steps.Add(MoveTemp(StepIntent));

        ConfirmedSteps.Add(CurrentStepResult);

        // MoveToTarget은 선택 단계가 하나
        State = EBattleTargetingSessionState::Completed;

        return ETargetingConfirmResult::Completed;
    }

    // ==========================================
    // 기존 Targeting
    // 아래 코드는 그대로 유지
    // ==========================================
    if (!IsSelecting() ||
        !CardTargetingData.IsValidStepIndex(CurrentStepIndex) ||
        !CurrentStepResult.Step.HasOriginCoord())
    {
        return ETargetingConfirmResult::Failed;
    }

    ConfirmedSteps.Add(CurrentStepResult);

    const int32 NextStepIndex = CurrentStepIndex + 1;

    if (CardTargetingData.IsValidStepIndex(NextStepIndex))
    {
        CurrentStepIndex = NextStepIndex;
        ResetCurrentStep();

        return ETargetingConfirmResult::AdvancedToNextStep;
    }

    if (!BuildIntent())
    {
        ConfirmedSteps.Pop();
        return ETargetingConfirmResult::Failed;
    }

    State = EBattleTargetingSessionState::Completed;

    return ETargetingConfirmResult::Completed;
}

bool UBattleTargetingSession::UndoStep()
{
    if (ConfirmedSteps.IsEmpty())
        return false;

    const int32 RestoredStepIndex = ConfirmedSteps.Num() - 1;

    if (!CardTargetingData.IsValidStepIndex(RestoredStepIndex))
        return false;

    CurrentStepResult = ConfirmedSteps.Pop();
    CurrentStepIndex = RestoredStepIndex;
    State = EBattleTargetingSessionState::Selecting;
    Intent.Reset();
    return true;
}

bool UBattleTargetingSession::IsSelecting() const
{
    return State == EBattleTargetingSessionState::Selecting;
}

bool UBattleTargetingSession::IsCompleted() const
{
    return State == EBattleTargetingSessionState::Completed;
}

int32 UBattleTargetingSession::GetCurrentStepIndex() const
{
    return CurrentStepIndex;
}

const FTargetingIntent& UBattleTargetingSession::GetIntent() const
{
    return Intent;
}

const FTargetingStepResult& UBattleTargetingSession::GetCurrentStepResult() const
{
    return CurrentStepResult;
}

const TArray<FTargetingStepResult>& UBattleTargetingSession::GetConfirmedSteps() const
{
    return ConfirmedSteps;
}

const FTargetingCardData& UBattleTargetingSession::GetCardTargetingData() const
{
    return CardTargetingData;
}

ABattleCharacterBase* UBattleTargetingSession::GetSourceCharacter() const
{
    return SourceCharacter.Get();
}

const FTargetingStepCardData* UBattleTargetingSession::GetCurrentStepData() const
{
    return CardTargetingData.GetStep(CurrentStepIndex);
}

bool UBattleTargetingSession::GetCurrentOriginCoord(FHexOffsetCoord& OutOriginCoord) const
{
    OutOriginCoord = FHexOffsetCoord::Invalid();

    const FTargetingStepCardData* StepData = GetCurrentStepData();
    
    // 새로운 1차원 MoveToTarget
    if (IsValid(GridManager.Get()) &&
        GridManager->GetGridHeight() == 1 &&
        LinearTargetingData.ActionMode ==
            ELinearTargetActionMode::MoveToTarget)
    {
        if (!IsValid(SourceCharacter.Get()))
        {
            return false;
        }

        OutOriginCoord = SourceCharacter->GetCharacterCoord();

        return GridManager->IsValidCoord(OutOriginCoord);
    }

    if (!StepData)
        return false;

    switch (StepData->Origin.Source)
    {
    case ETargetingOriginSource::SourceCharacter:
        if (!IsValid(SourceCharacter.Get()))
            return false;

        OutOriginCoord = SourceCharacter->GetCharacterCoord();
        break;

    case ETargetingOriginSource::PreviousStep:
        if (ConfirmedSteps.IsEmpty() || !ConfirmedSteps.Last().Step.HasTargetCoord())
            return false;

        OutOriginCoord = ConfirmedSteps.Last().Step.TargetCoord;
        break;

    case ETargetingOriginSource::SpecificStep:
        if (!ConfirmedSteps.IsValidIndex(StepData->Origin.StepIndex) || !ConfirmedSteps[StepData->Origin.StepIndex].Step.HasTargetCoord())
            return false;

        OutOriginCoord = ConfirmedSteps[StepData->Origin.StepIndex].Step.TargetCoord;
        break;

    default:
        return false;
    }

    return IsValid(GridManager.Get()) && GridManager->IsValidCoord(OutOriginCoord);
}

bool UBattleTargetingSession::TryGetSidestepAngleDegrees(EBattleSidestepDirection Direction, float& OutAngleDegrees) const
{
    OutAngleDegrees = 0.0f;

    // Sidestep Targeting인지 확인
    if (!IsSelecting() ||
        !IsValid(GridManager.Get()) ||
        !IsValid(SourceCharacter.Get()) ||
        GridManager->GetGridHeight() != 1 ||
        LinearTargetingData.TargetingType !=
            EBattleTargetingType::Sidestep)
    {
        return false;
    }

    // 방향 선택 여부 확인
    if (Direction == EBattleSidestepDirection::None)
    {
        return false;
    }

    // 현재 캐릭터 위치
    const FHexOffsetCoord MovingCoord =
        SourceCharacter->GetCharacterCoord();

    // 상대 캐릭터 위치
    FHexOffsetCoord OpponentCoord;

    if (!FLinearTargetingResolver::TryGetOpponentCoord(
        GridManager.Get(),
        SourceCharacter.Get(),
        GridWorldType,
        OpponentCoord))
    {
        return false;
    }

    // 그리드 좌표를 월드 위치로 변환
    const FVector MovingLocation =
        GridManager->GetWorldLocationByCoord(MovingCoord);

    const FVector OpponentLocation =
        GridManager->GetWorldLocationByCoord(OpponentCoord);

    // 상대와의 수평 거리
    const float DistanceToOpponent =
        FVector::Dist2D(
            MovingLocation,
            OpponentLocation
        );

    if (DistanceToOpponent <= KINDA_SMALL_NUMBER)
    {
        return false;
    }

    // 고정 횡이동 거리
    const float SidestepDistance =
        GridManager->GetSidestepDistanceCm();

    if (!FMath::IsFinite(SidestepDistance) ||
        SidestepDistance <= 0.0f)
    {
        return false;
    }

    // 원호 길이 = 반지름 * 회전각(라디안)
    const float AngleDegrees =
        FMath::RadiansToDegrees(
            SidestepDistance / DistanceToOpponent
        );

    if (!FMath::IsFinite(AngleDegrees))
    {
        return false;
    }

    // 상대를 바라보는 캐릭터 기준 좌우
    switch (Direction)
    {
    case EBattleSidestepDirection::Left:
        OutAngleDegrees = -AngleDegrees;
        return true;

    case EBattleSidestepDirection::Right:
        OutAngleDegrees = AngleDegrees;
        return true;

    default:
        return false;
    }
}

bool UBattleTargetingSession::TryBuildSidestepPreviewPlan(EBattleSidestepDirection Direction, FBattleSidestepPlan& OutPlan) const
{
    OutPlan = FBattleSidestepPlan{};

    if (!IsValid(GridManager.Get()) ||
        !IsValid(SourceCharacter.Get()))
    {
        return false;
    }

    // 1. 선택한 방향으로 회전각 계산
    float RequestedAngleDegrees = 0.0f;

    if (!TryGetSidestepAngleDegrees(Direction,RequestedAngleDegrees))
    {
        return false;
    }

    // 2. 상대 캐릭터 좌표 확인
    FHexOffsetCoord OpponentCoord;

    if (!FLinearTargetingResolver::TryGetOpponentCoord(
        GridManager.Get(),
        SourceCharacter.Get(),
        GridWorldType,
        OpponentCoord))
    {
        return false;
    }

    // 3. 현재 World의 캐릭터 위치 확인
    const FBattleGridCell* MovingCell =
        GridManager->GetCellByCoord(
            GridWorldType,
            SourceCharacter->GetCharacterCoord()
        );

    const FBattleGridCell* PivotCell =
        GridManager->GetCellByCoord(
            GridWorldType,
            OpponentCoord
        );

    if (!MovingCell || !PivotCell ||
        !MovingCell->bOccupied ||
        !PivotCell->bOccupied ||
        MovingCell->OccupyingActor.Get() !=
            SourceCharacter.Get())
    {
        return false;
    }

    // 4. 기존 경기장 경계 여유 거리 사용
    const UBattleGridTileGeneratorComponent* Generator =
        GridManager->GetBattleGridGeneratorComponent();

    if (!IsValid(Generator))
    {
        return false;
    }

    const float BoundaryMargin =
        Generator->GetArenaBoundaryMargin();

    // 5. 실제 위치 변경 없이 회전 계획 계산
    return GridManager->TryBuildSidestepPlan(
        PivotCell->WorldLocation,
        MovingCell->WorldLocation,
        RequestedAngleDegrees,
        BoundaryMargin,
        OutPlan
    );
}



bool UBattleTargetingSession::EvaluateCandidate(const FHexOffsetCoord& CandidateCoord, FTargetingStep& OutStep) const
{
    OutStep.Reset();

    const FTargetingStepCardData* StepData = GetCurrentStepData();

    if (!StepData || !StepData->Selection.RuleClass)
        return false;

    const UTargetSelection* Selection = StepData->Selection.RuleClass->GetDefaultObject<UTargetSelection>();

    if (!Selection)
        return false;

    FHexOffsetCoord OriginCoord;

    if (!GetCurrentOriginCoord(OriginCoord))
        return false;

    
    return Selection->EvaluateCandidateWithContext(
        GridManager.Get(),
        SourceCharacter.Get(),
        GridWorldType,
        OriginCoord,
        CandidateCoord,
        StepData->Selection.RuleData,
        OutStep
    );
}

bool UBattleTargetingSession::SelectSidestepDirection(EBattleSidestepDirection InDirection)
{
    if (!IsSelecting() ||
        !IsValid(GridManager.Get()) ||
        GridManager->GetGridHeight() != 1 ||
        LinearTargetingData.TargetingType !=
            EBattleTargetingType::Sidestep)
    {
        return false;
    }

    if (InDirection == EBattleSidestepDirection::None)
    {
        return false;
    }

    SelectedSidestepDirection = InDirection;

    return true;
}

bool UBattleTargetingSession::EvaluateLinearMoveCandidate(const FHexOffsetCoord& CandidateCoord,
                                                          FTargetingStep& OutStep) const
{
    OutStep.Reset();

    if (!IsValid(GridManager.Get()) ||
        !IsValid(SourceCharacter.Get()))
    {
        return false;
    }

    // MoveToTarget인 경우에만 처리
    if (LinearTargetingData.ActionMode !=
        ELinearTargetActionMode::MoveToTarget)
    {
        return false;
    }

    // 현재 캐릭터의 위치
    const FHexOffsetCoord OriginCoord =
        SourceCharacter->GetCharacterCoord();

    // 상대 캐릭터의 위치
    FHexOffsetCoord OpponentCoord;

    if (!FLinearTargetingResolver::TryGetOpponentCoord(
        GridManager.Get(),
        SourceCharacter.Get(),
        GridWorldType,
        OpponentCoord))
    {
        return false;
    }

    // 선택 가능한 전체 좌표 수집
    TArray<FHexOffsetCoord> SelectableCoords;

    if (!FLinearTargetingResolver::CollectRangeCoords(
        GridManager.Get(),
        LinearTargetingData,
        OriginCoord,
        OpponentCoord,
        SelectableCoords))
    {
        return false;
    }

    if (!GridManager->IsValidCoord(CandidateCoord) ||
        CandidateCoord.Y != OriginCoord.Y)
    {
        return false;
    }

    const int32 CandidateDeltaX =
        CandidateCoord.X - OriginCoord.X;

    // 자기 위치 선택은 기존처럼 허용하지 않음
    if (CandidateDeltaX == 0)
    {
        return false;
    }

    FHexOffsetCoord ResolvedCoord = FHexOffsetCoord::Invalid();
    int32 BestDistance = MAX_int32;

    // 마우스가 가리키는 방향에서 가장 가까운 유효 좌표 탐색
    for (const FHexOffsetCoord& Coord : SelectableCoords)
    {
        const int32 DeltaX = Coord.X - OriginCoord.X;

        // 마우스와 반대 방향인 좌표는 제외
        if ((CandidateDeltaX > 0 && DeltaX <= 0) ||
            (CandidateDeltaX < 0 && DeltaX >= 0))
        {
            continue;
        }

        const int32 Distance =
            FMath::Abs(CandidateCoord.X - Coord.X);

        if (Distance < BestDistance)
        {
            BestDistance = Distance;
            ResolvedCoord = Coord;
        }
    }

    if (!ResolvedCoord.IsValid())
    {
        return false;
    }

    // 보정된 좌표로 TargetingStep 생성
    OutStep.OriginCoord = OriginCoord;
    OutStep.TargetCoord = ResolvedCoord;

    return true;
}

bool UBattleTargetingSession::FindNearestValidSelectionStep(const FHexOffsetCoord& DesiredCoord, FTargetingStep& OutStep) const
{
    OutStep.Reset();

    const FTargetingStepCardData* StepData = GetCurrentStepData();
    if (!StepData || !StepData->Selection.RuleClass || !IsValid(GridManager.Get()))
        return false;

    const UTargetSelection* Selection = StepData->Selection.RuleClass->GetDefaultObject<UTargetSelection>();
    if (!Selection)
        return false;

    FHexOffsetCoord OriginCoord;
    if (!GetCurrentOriginCoord(OriginCoord))
        return false;

    TArray<FHexOffsetCoord> CandidateCoords;
    //Selection->CollectCandidateCoords(GridManager.Get(), OriginCoord, StepData->Selection.RuleData, CandidateCoords);
    Selection->CollectCandidateCoordsWithContext(GridManager.Get(), SourceCharacter.Get(), GridWorldType, OriginCoord, StepData->Selection.RuleData, CandidateCoords);

    int32 BestDesiredDistance = MAX_int32;
    int32 BestOriginDistance = MAX_int32;

    for (const FHexOffsetCoord& CandidateCoord : CandidateCoords)
    {
        FTargetingStep CandidateStep;
        /*if (!Selection->EvaluateCandidate(GridManager.Get(), OriginCoord, CandidateCoord, StepData->Selection.RuleData, CandidateStep))
            continue;*/
        if (!Selection->EvaluateCandidateWithContext(GridManager.Get(), SourceCharacter.Get(), GridWorldType, OriginCoord, CandidateCoord, StepData->Selection.RuleData, CandidateStep))
        {
            continue;
        }

        const int32 DesiredDistance = FHexGridMath::GetHexDistance(DesiredCoord, CandidateCoord);
        const int32 OriginDistance = FHexGridMath::GetHexDistance(OriginCoord, CandidateCoord);

        if (DesiredDistance > BestDesiredDistance || (DesiredDistance == BestDesiredDistance && OriginDistance >= BestOriginDistance))
            continue;

        BestDesiredDistance = DesiredDistance;
        BestOriginDistance = OriginDistance;
        OutStep = MoveTemp(CandidateStep);
    }

    return OutStep.HasTargetCoord();
}

bool UBattleTargetingSession::BuildIntent()
{
    Intent.Reset();

    if (ConfirmedSteps.Num() != CardTargetingData.Steps.Num())
        return false;

    Intent.Steps.Reserve(ConfirmedSteps.Num());

    for (int32 StepIndex = 0; StepIndex < ConfirmedSteps.Num(); ++StepIndex)
    {
        const FTargetingStepCardData* StepData = CardTargetingData.GetStep(StepIndex);
        if (!StepData)
        {
            Intent.Reset();
            return false;
        }

        FTargetingStepIntent StepIntent;
        if (!BuildStepIntent(ConfirmedSteps[StepIndex], *StepData, StepIntent))
        {
            Intent.Reset();
            return false;
        }

        Intent.Steps.Add(MoveTemp(StepIntent));
    }

    return true;
}

bool UBattleTargetingSession::BuildStepIntent(const FTargetingStepResult& StepResult, const FTargetingStepCardData& StepData, FTargetingStepIntent& OutIntent) const
{
    OutIntent.Reset();

    const FTargetingStep& Step = StepResult.Step;
    if (!Step.HasOriginCoord() || !Step.HasTargetCoord())
        return false;

    OutIntent.Direction = Step.Direction;

    switch (StepData.Intent.Binding)
    {
    case ETargetingIntentBinding::TargetCharacter:
        OutIntent.RelativeOffset = FHexGridMath::OffsetToCube(Step.TargetCoord) - FHexGridMath::OffsetToCube(Step.OriginCoord);

        if (const FBattleGridCell* Cell = GridManager->GetCellByCoord(GridWorldType, Step.TargetCoord))
        {
            if (const ABattleCharacterBase* TargetCharacter = Cast<ABattleCharacterBase>(Cell->OccupyingActor.Get()))
                OutIntent.TargetCharacterKey = TargetCharacter->GetTargetingCharacterKey();
        }

        return OutIntent.HasTargetCharacterKey();

    case ETargetingIntentBinding::WorldFixed:
        OutIntent.SelectedCoord = Step.TargetCoord;
        return OutIntent.SelectedCoord.IsValid();

    case ETargetingIntentBinding::OriginRelative:
    default:
        OutIntent.RelativeOffset = FHexGridMath::OffsetToCube(Step.TargetCoord) - FHexGridMath::OffsetToCube(Step.OriginCoord);
        return true;
    }
}

void UBattleTargetingSession::ResetCurrentStep()
{
    CurrentStepResult.Reset();
}

void UBattleTargetingSession::ResetSession()
{
    SourceCharacter = nullptr;
    GridManager = nullptr;
    GridWorldType = EBattleSimulationWorldType::PlayerActualEnemyActual;
    CardTargetingData = FTargetingCardData();
    //새로운 Line Grid Targeting Data
    LinearTargetingData = FLinearTargetingData();
    SelectedSidestepDirection = EBattleSidestepDirection::None;
    CurrentStepIndex = INDEX_NONE;
    CurrentStepResult.Reset();
    ConfirmedSteps.Empty();
    Intent.Reset();
    State = EBattleTargetingSessionState::Idle;
}
