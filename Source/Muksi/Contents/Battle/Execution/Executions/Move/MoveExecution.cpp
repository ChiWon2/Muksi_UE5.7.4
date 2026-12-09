#include "Muksi/Contents/Battle/Execution/Executions/Move/MoveExecution.h"

#include "Muksi/Contents/Battle/Animations/MuksiBattleAnimationComponent.h"
#include "Muksi/Contents/Battle/Animations/Notifies/MuksiBattleExecutionAnimNotify.h"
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
	CachedMoveData.IsGroundMovement() &&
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
	if (CachedMoveData.IsGroundMovement() &&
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

	switch (CachedMoveData.MoveMode)
	{
	case EMuksiBattleMoveMode::SpeedBased:
	case EMuksiBattleMoveMode::NotifyBased:
		StartGroundPathMovement();
		break;

	case EMuksiBattleMoveMode::Teleport:
		StartTeleportMovement();
		break;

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
	// 7. 이동 속도 계산
	// ==========================================
	float MoveSpeed = CachedMoveData.GroundMoveSpeed;

	if (CachedMoveData.MoveMode ==
		EMuksiBattleMoveMode::NotifyBased)
	{
		float Duration = 0.0f;

		// MoveStart ~ MoveEnd 사이의 시간 계산
		if (!CalculateNotifyMoveDuration(Duration))
		{
			UE_LOG(
				LogTemp,
				Warning,
				TEXT("[MoveExecution] Failed to calculate notify duration.")
			);

			FinishMoveExecution();
			return;
		}

		// 실제 이동 경로의 전체 길이 계산
		double TotalDistance = 0.0;

		FVector PreviousLocation =
			MovingCharacter->GetActorLocation();

		for (const FVector& PathLocation : WorldPath)
		{
			TotalDistance += FVector::Distance(
				PreviousLocation,
				PathLocation
			);

			PreviousLocation = PathLocation;
		}

		if (TotalDistance <= KINDA_SMALL_NUMBER)
		{
			FinishMoveExecution(true);
			return;
		}

		// 이동 거리와 Notify 구간 시간으로 속도 계산
		MoveSpeed = TotalDistance / Duration;

		UE_LOG(
			LogTemp,
			Log,
			TEXT("[MoveExecution] NotifyBased Move. Distance=%.2f Duration=%.3f Speed=%.2f"),
			TotalDistance,
			Duration,
			MoveSpeed
		);
	}

	// ==========================================
	// 8. 실제 이동 시작
	// ==========================================
	MovementComponent->StartPathMove(
		WorldPath,
		MoveSpeed,
		OnMovementFinished
	);
}

bool UMoveExecution::CalculateNotifyMoveDuration(float& OutDuration) const
{
	OutDuration = 0.0f;

    if (!IsValid(AnimationComponent.Get()) ||
        !IsValid(MovingCharacter.Get()))
    {
        return false;
    }

    // 현재 재생 중인 Montage 가져오기
    UAnimMontage* Montage =
        AnimationComponent->GetCurrentMontage();

    if (!IsValid(Montage))
    {
        return false;
    }

    // AnimInstance 가져오기
    USkeletalMeshComponent* MeshComponent =
        MovingCharacter->GetMeshComponent();

    if (!IsValid(MeshComponent))
    {
        return false;
    }

    UAnimInstance* AnimInstance =
        MeshComponent->GetAnimInstance();

    if (!IsValid(AnimInstance))
    {
        return false;
    }

    // 시작 및 종료 Notify 시간
    float StartTime = -1.0f;
    float EndTime = -1.0f;

    int32 StartCount = 0;
    int32 EndCount = 0;

    // Montage에 등록된 Notify 검색
    for (const FAnimNotifyEvent& NotifyEvent : Montage->Notifies)
    {
        const UMuksiBattleExecutionAnimNotify* BattleNotify =
            Cast<UMuksiBattleExecutionAnimNotify>(
                NotifyEvent.Notify
            );

        if (!IsValid(BattleNotify))
        {
            continue;
        }

        if (BattleNotify->NotifyKey ==
            CachedMoveData.StartNotifyKey)
        {
            StartTime = NotifyEvent.GetTriggerTime();
            ++StartCount;
        }

        if (BattleNotify->NotifyKey ==
            CachedMoveData.EndNotifyKey)
        {
            EndTime = NotifyEvent.GetTriggerTime();
            ++EndCount;
        }
    }

    // Notify 누락, 중복 및 시간 순서 검증
    if (StartCount != 1 ||
        EndCount != 1 ||
        StartTime < 0.0f ||
        EndTime <= StartTime)
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("[MoveExecution] Invalid move notify range. Start=%s End=%s"),
            *CachedMoveData.StartNotifyKey.ToString(),
            *CachedMoveData.EndNotifyKey.ToString()
        );

        return false;
    }

    // Montage의 실제 재생 속도
    const float PlayRate =
        AnimInstance->Montage_GetEffectivePlayRate(Montage);

    if (PlayRate <= KINDA_SMALL_NUMBER)
    {
        return false;
    }

    // 재생 속도를 반영한 이동 시간 계산
    OutDuration = (EndTime - StartTime) / PlayRate;

    UE_LOG(
        LogTemp,
        Log,
        TEXT("[MoveExecution] Notify Duration. Start=%.3f End=%.3f PlayRate=%.3f Duration=%.3f"),
        StartTime,
        EndTime,
        PlayRate,
        OutDuration
    );

    return OutDuration > KINDA_SMALL_NUMBER;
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

	// SpeedBased에서만 Loop 종료 처리
	if (CachedMoveData.MoveMode !=
		EMuksiBattleMoveMode::SpeedBased)
	{
		return;
	}

	const FName EndSection =
		CachedMoveData.GroundPathEndSection;

	if (EndSection.IsNone())
		return;

	const bool bJumpedToSection =
		AnimationComponent->JumpCurrentMontageToSection(
			EndSection
		);

	UE_LOG(
		LogTemp,
		Log,
		TEXT("[MoveExecution] Request End Section. MoveMode=%d Section=%s Result=%s"),
		static_cast<int32>(CachedMoveData.MoveMode),
		*EndSection.ToString(),
		bJumpedToSection
			? TEXT("Success")
			: TEXT("Failed")
	);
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
