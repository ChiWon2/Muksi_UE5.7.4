#include "Muksi/Contents/Battle/Execution/Executions/Move/MoveExecution.h"

#include "Muksi/Contents/Battle/Animations/MuksiBattleAnimationComponent.h"
#include "Muksi/Contents/Battle/Character/BattleCharacterBase.h"
#include "Muksi/Contents/Battle/Grid/BattleGridManager.h"
#include "Muksi/Contents/Battle/Grid/Navigation/BattleGridNavigationComponent.h"
#include "Muksi/Contents/Battle/Movement/MuksiBattleMovementComponent.h"

void UMoveExecution::Execute(const FBattleExecutionContext& Context, FBattleExecutionFinished OnFinished)
{
	CachedOnFinished = OnFinished;
	
	bHasGrabAndCarryPlan = false;
	GrabAndCarryPath.Reset();
	GrabbedCharacter = nullptr;
	GrabbedStartCoord = FHexOffsetCoord::Invalid();
	GrabbedDestinationCoord = FHexOffsetCoord::Invalid();
	
	bHasMoveData = false;

	MovingCharacter = Context.Attacker.Get();
	GridManager = Context.BattleGridManager.Get();
	GridWorldType = Context.GridWorldType;

	const FMoveExecutionData* MoveData = Context.GetExecutionData<FMoveExecutionData>();

	if (!MovingCharacter || !GridManager || !MoveData)
	{
		FinishMoveExecution();
		return;
	}

	CachedMoveData = *MoveData;
	bHasMoveData = true;
	
	// ==========================================
	// 1차원 MoveToTarget의 EncounterPolicy 적용
	// ==========================================
	if (GridManager->GetGridHeight() == 1 &&
		CachedMoveData.MoveType ==
			EMuksiBattleMoveType::GroundPath &&
		IsValid(Context.Card.Get()) &&
		Context.Card->LinearTargeting.ActionMode ==
			ELinearTargetActionMode::MoveToTarget)
	{
		// ExecutionData가 아니라 카드의 Targeting 설정을 사용
		CachedMoveData.EncounterPolicy =
			Context.Card->LinearTargeting.EncounterPolicy;

		
		
	}

	NavigationComponent = GridManager->GetNavigationComponent();
	MovementComponent = MovingCharacter->GetBattleMovementComponent();
	AnimationComponent = MovingCharacter->FindComponentByClass<UMuksiBattleAnimationComponent>();

	if (!NavigationComponent || !MovementComponent || !AnimationComponent)
	{
		FinishMoveExecution(true);
		return;
	}

	StartCoord = MovingCharacter->GetCharacterCoord();
	DestinationCoord = Context.GetPrimaryTargetCoord();
	
	// ==========================================
	// GrabAndCarry 이동 계획 계산
	// ==========================================
	if (GridManager->GetGridHeight() == 1 &&
		CachedMoveData.MoveType ==
			EMuksiBattleMoveType::GroundPath &&
		CachedMoveData.EncounterPolicy ==
			EMuksiBattleMoveEncounterPolicy::GrabAndCarry)
	{
		FHexOffsetCoord MovingDestination;
		ABattleCharacterBase* FoundCharacter = nullptr;

		if (!NavigationComponent->FindLinearGrabAndCarryPlan(
			GridWorldType,
			StartCoord,
			DestinationCoord,
			MovingCharacter.Get(),
			GrabAndCarryPath,
			MovingDestination,
			FoundCharacter,
			GrabbedDestinationCoord))
		{
			UE_LOG(
				LogTemp,
				Warning,
				TEXT("[MoveExecution] GrabAndCarry plan failed.")
			);

			FinishMoveExecution(true);
			return;
		}

		// 선택 목적지가 아닌 실제 이동 목적지를 사용
		DestinationCoord = MovingDestination;

		if (IsValid(FoundCharacter))
		{
			GrabbedCharacter = FoundCharacter;

			GrabbedStartCoord =
				FoundCharacter->GetCharacterCoord();
		}

		bHasGrabAndCarryPlan = true;
	}

	// 1차원 GroundPath의 StopBefore 처리
	if (CachedMoveData.MoveType == EMuksiBattleMoveType::GroundPath &&
		CachedMoveData.EncounterPolicy == EMuksiBattleMoveEncounterPolicy::StopBefore &&
		GridManager->GetGridHeight() == 1)
	{
		if (!ResolveStopBeforeDestination())
		{
			FinishMoveExecution(true);
			return;
		}
	}
	
	// GrabAndCarry는 이동자 목적지가
	// 붙잡힌 캐릭터의 현재 위치일 수 있다.
	//
	// 해당 상황은 FindLinearGrabAndCarryPlan에서
	// 이미 검사했으므로 일반 점유 검사를 건너뛴다.
	if (!(bHasGrabAndCarryPlan &&
		  IsValid(GrabbedCharacter.Get())) &&
		!ValidateDestination())
	{
		FinishMoveExecution(true);
		return;
	}

	if (StartCoord == DestinationCoord)
	{
		FinishMoveExecution(true);
		return;
	}

	switch (CachedMoveData.MoveType)
	{
	case EMuksiBattleMoveType::Teleport:
		StartTeleportMovement();
		break;

	case EMuksiBattleMoveType::Jump:
		StartJumpMovement();
		break;

	case EMuksiBattleMoveType::GroundPath:
		StartGroundPathMovement();
		break;

	case EMuksiBattleMoveType::None:
	default:
		FinishMoveExecution();
		break;
	}
}

bool UMoveExecution::ValidateDestination() const
{
	if (!NavigationComponent || !MovingCharacter)
	{
		return false;
	}

	if (DestinationCoord.X == INDEX_NONE || DestinationCoord.Y == INDEX_NONE)
	{
		return false;
	}

	return NavigationComponent->IsCellAvailable(GridWorldType, DestinationCoord, MovingCharacter.Get());
}

void UMoveExecution::StartTeleportMovement()
{
	FVector TargetWorldLocation = FVector::ZeroVector;

	if (!NavigationComponent->GetGridWorldLocation(DestinationCoord, TargetWorldLocation))
	{
		FinishMoveExecution(true);
		return;
	}

	FMuksiBattleMovementFinished OnMovementFinished;
	OnMovementFinished.BindUObject(this, &UMoveExecution::HandleMovementFinished);

	MovementComponent->StartTeleportMove(TargetWorldLocation, OnMovementFinished);
}

void UMoveExecution::StartJumpMovement()
{
	FVector TargetWorldLocation = FVector::ZeroVector;

	if (!NavigationComponent->GetGridWorldLocation(DestinationCoord, TargetWorldLocation))
	{
		FinishMoveExecution(true);
		return;
	}

	FMuksiBattleMovementFinished OnMovementFinished;
	OnMovementFinished.BindUObject(this, &UMoveExecution::HandleMovementFinished);

	MovementComponent->StartArcMove(TargetWorldLocation, CachedMoveData.JumpDuration, CachedMoveData.JumpArcHeight, OnMovementFinished);
}

void UMoveExecution::StartGroundPathMovement()
{
	if (!IsValid(GridManager.Get()) ||
        !IsValid(NavigationComponent.Get()) ||
        !IsValid(MovementComponent.Get()) ||
        !IsValid(MovingCharacter.Get()))
    {
        FinishMoveExecution(true);
        return;
    }

    TArray<FHexOffsetCoord> GridPath;
    bool bPathFound = false;

    // ==========================================
    // 1. GrabAndCarry
    // ==========================================
    if (bHasGrabAndCarryPlan)
    {
        // Execute()에서 계산한 실제 이동 경로를 사용
        GridPath = GrabAndCarryPath;

        bPathFound =
            !GridPath.IsEmpty() &&
            GridPath.Last() == DestinationCoord;
    }

    // ==========================================
    // 2. PassThrough
    // ==========================================
    else if (GridManager->GetGridHeight() == 1 &&
        CachedMoveData.EncounterPolicy ==
            EMuksiBattleMoveEncounterPolicy::PassThrough)
    {
        // 캐릭터가 점유한 중간 칸 통과 가능
        bPathFound =
            NavigationComponent->FindLinearPassThroughPath(
                GridWorldType,
                StartCoord,
                DestinationCoord,
                GridPath
            );
    }

    // ==========================================
    // 3. StopBefore 및 기존 GroundPath
    // ==========================================
    else
    {
        // StopBefore는 Execute()에서 이미
        // DestinationCoord를 보정한 상태
        bPathFound =
            NavigationComponent->FindGroundPath(
                GridWorldType,
                StartCoord,
                DestinationCoord,
                GridPath,
                MovingCharacter.Get()
            );
    }

    // ==========================================
    // 4. 경로 검증
    // ==========================================
    if (!bPathFound)
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("[MoveExecution] Failed to find movement path.")
        );

        FinishMoveExecution(true);
        return;
    }

    // ==========================================
    // 5. GridPath -> WorldPath
    // ==========================================
    TArray<FVector> WorldPath;

    if (!NavigationComponent->ConvertGridPathToWorldPath(GridPath,WorldPath))
    {
        FinishMoveExecution(true);
        return;
    }

    if (WorldPath.IsEmpty())
    {
        FinishMoveExecution(true);
        return;
    }

    // ==========================================
    // 6. 이동 완료 콜백 등록
    // ==========================================
    FMuksiBattleMovementFinished OnMovementFinished;
    OnMovementFinished.BindUObject(this, &UMoveExecution::HandleMovementFinished);

    // ==========================================
    // 7. 실제 이동 시작
    // ==========================================
    MovementComponent->StartPathMove(WorldPath, CachedMoveData.GroundMoveSpeed,OnMovementFinished);
}

void UMoveExecution::HandleMovementFinished(bool bInterrupted)
{
	if (IsExecutionFinished())
	{
		return;
	}

	if (bInterrupted)
	{
		RestoreStartWorldLocation();
		FinishMoveExecution(true);
		return;
	}

	if (!CommitGridMovement())
	{
		RestoreStartWorldLocation();
		FinishMoveExecution(true);
		return;
	}

	UE_LOG(LogTemp, Log, TEXT("[MoveExecution] Movement completed. Character=%s Start=(%d, %d) Destination=(%d, %d)"), *GetNameSafe(MovingCharacter.Get()), StartCoord.X, StartCoord.Y, DestinationCoord.X, DestinationCoord.Y);

	FinishMoveExecution(true);
}

bool UMoveExecution::CommitGridMovement()
{
	if (!IsValid(MovingCharacter.Get()) ||
        !IsValid(GridManager.Get()) ||
        !IsValid(NavigationComponent.Get()))
    {
        return false;
    }

    // ==========================================
    // 이동자 요청 생성
    // ==========================================
    FBattleGridMoveRequest MovingRequest;

    MovingRequest.Character = MovingCharacter.Get();
    MovingRequest.WorldType = GridWorldType;
    MovingRequest.FromCoord = StartCoord;
    MovingRequest.ToCoord = DestinationCoord;
    MovingRequest.bSnapActorToGrid = true;
    MovingRequest.bPreserveActorRotation = true;

    // ==========================================
    // 1. GrabAndCarry
    // ==========================================
    if (bHasGrabAndCarryPlan &&
        IsValid(GrabbedCharacter.Get()))
    {
        // 붙잡힌 캐릭터의 좌표 검증
        if (!GridManager->IsValidCoord(GrabbedStartCoord) ||
            !GridManager->IsValidCoord(GrabbedDestinationCoord) ||
            GrabbedCharacter.Get() == MovingCharacter.Get())
        {
            return false;
        }

        // 붙잡힌 캐릭터의 이동 요청
        FBattleGridMoveRequest GrabbedRequest;

        GrabbedRequest.Character = GrabbedCharacter.Get();
        GrabbedRequest.WorldType = GridWorldType;
        GrabbedRequest.FromCoord = GrabbedStartCoord;
        GrabbedRequest.ToCoord = GrabbedDestinationCoord;
        GrabbedRequest.bSnapActorToGrid = true;
        GrabbedRequest.bPreserveActorRotation = true;

        // 두 캐릭터의 점유 상태를 함께 갱신
        const bool bSucceeded =
            GridManager->ExecuteGridMovePair(
                MovingRequest,
                GrabbedRequest
            );

        if (!bSucceeded)
        {
            UE_LOG(
                LogTemp,
                Warning,
                TEXT("[MoveExecution] GrabAndCarry grid move failed.")
            );
        }

        return bSucceeded;
    }

    // ==========================================
    // 2. 일반 이동
    // StopBefore / PassThrough /
    // 붙잡을 캐릭터가 없는 GrabAndCarry
    // ==========================================
    if (!NavigationComponent->IsCellAvailable(
        GridWorldType,
        DestinationCoord,
        MovingCharacter.Get()))
    {
        return false;
    }

    return GridManager->ExecuteGridMove(
        MovingRequest
    ).bSucceeded;
}

bool UMoveExecution::ResolveStopBeforeDestination()
{
	if (!GridManager ||
		!MovingCharacter ||
		!GridManager->IsValidCoord(StartCoord) ||
		!GridManager->IsValidCoord(DestinationCoord) ||
		StartCoord.Y != DestinationCoord.Y)
	{
		return false;
	}

	const int32 StepX =
		DestinationCoord.X >= StartCoord.X ? 1 : -1;

	const int32 Distance =
		FMath::Abs(DestinationCoord.X - StartCoord.X);

	// 마지막으로 이동 가능한 빈 칸
	FHexOffsetCoord LastFreeCoord = StartCoord;

	for (int32 Step = 1; Step <= Distance; ++Step)
	{
		const FHexOffsetCoord CurrentCoord(
			StartCoord.X + StepX * Step,
			StartCoord.Y
		);

		const FBattleGridCell* Cell =
			GridManager->GetCellByCoord(
				GridWorldType,
				CurrentCoord
			);

		if (!Cell || !Cell->bWalkable)
		{
			return false;
		}

		if (Cell->bOccupied)
		{
			const ABattleCharacterBase* OtherCharacter =
				Cast<ABattleCharacterBase>(
					Cell->OccupyingActor.Get()
				);

			// 캐릭터가 아닌 점유 객체나 비정상 점유는
			// 이번 정책에서 처리하지 않는다.
			if (!IsValid(OtherCharacter) ||
				OtherCharacter == MovingCharacter.Get())
			{
				return false;
			}

			const FHexOffsetCoord RequestedCoord =
				DestinationCoord;

			// 처음 만난 캐릭터 바로 앞에서 멈춤
			DestinationCoord = LastFreeCoord;

			UE_LOG(LogTemp, Warning,
				TEXT("[MoveExecution][StopBefore] Requested=(%d,%d) Blocker=(%d,%d) Resolved=(%d,%d)"),
				RequestedCoord.X,
				RequestedCoord.Y,
				CurrentCoord.X,
				CurrentCoord.Y,
				DestinationCoord.X,
				DestinationCoord.Y
			);

			return true;
		}

		LastFreeCoord = CurrentCoord;
	}

	// 중간에 캐릭터가 없으면 기존 목적지 유지
	return true;
}

void UMoveExecution::RestoreStartWorldLocation()
{
	if (!MovingCharacter || !NavigationComponent)
	{
		return;
	}

	FVector StartWorldLocation = FVector::ZeroVector;

	if (NavigationComponent->GetGridWorldLocation(StartCoord, StartWorldLocation))
	{
		MovingCharacter->SetActorLocation(StartWorldLocation);
	}
}

void UMoveExecution::RequestMovementEndAnimation()
{
	if (!AnimationComponent || !bHasMoveData)
		return;

	FName EndSection = NAME_None;

	switch (CachedMoveData.MoveType)
	{
	case EMuksiBattleMoveType::GroundPath:
		EndSection = CachedMoveData.GroundPathEndSection;
		break;

	case EMuksiBattleMoveType::Teleport:
		EndSection = CachedMoveData.TeleportEndSection;
		break;

	default:
		return;
	}

	if (EndSection.IsNone())
		return;

	const bool bJumpedToSection = AnimationComponent->JumpCurrentMontageToSection(EndSection);

	UE_LOG(LogTemp, Log, TEXT("[MoveExecution] Request End Section. MoveType=%d Section=%s Result=%s"), static_cast<int32>(CachedMoveData.MoveType), *EndSection.ToString(), bJumpedToSection ? TEXT("Success") : TEXT("Failed"));
}

void UMoveExecution::FinishMoveExecution(bool bRequestEndAnimation)
{
	if (IsExecutionFinished())
	{
		return;
	}

	if (bRequestEndAnimation)
	{
		RequestMovementEndAnimation();
	}

	MovingCharacter = nullptr;
	GridManager = nullptr;
	NavigationComponent = nullptr;
	MovementComponent = nullptr;
	AnimationComponent = nullptr;
	
	bHasGrabAndCarryPlan = false;
	GrabAndCarryPath.Reset();

	GrabbedCharacter = nullptr;
	GrabbedStartCoord = FHexOffsetCoord::Invalid();
	GrabbedDestinationCoord = FHexOffsetCoord::Invalid();

	CachedMoveData = FMoveExecutionData();
	StartCoord = FHexOffsetCoord(INDEX_NONE, INDEX_NONE);
	DestinationCoord = FHexOffsetCoord(INDEX_NONE, INDEX_NONE);
	GridWorldType = EBattleSimulationWorldType::PlayerActualEnemyActual;
	bHasMoveData = false;

	FinishExecution(CachedOnFinished);
}

const UScriptStruct* UMoveExecution::GetExecutionDataStruct() const
{
	return FMoveExecutionData::StaticStruct();
}
