#include "Muksi/Contents/Battle/Sequence/Runtime/BattleActionExecutor.h"

#include "Muksi/Contents/Battle/Animations/MuksiBattleAnimationComponent.h"
#include "Muksi/Contents/Battle/Character/BattleCharacterBase.h"
#include "Muksi/Contents/Battle/Data/MuksiBattleCardDataAsset.h"
#include "Muksi/Contents/Battle/Execution/Core/BattleExecutionRunner.h"
#include "Muksi/Contents/Battle/Grid/BattleGridManager.h"
#include "Muksi/Contents/Battle/Movement/MuksiBattleMovementComponent.h"
#include "Muksi/Contents/Battle/Targeting/CardData/TargetingCardData.h"
#include "Muksi/Contents/Battle/Targeting/Context/TargetingStep.h"
#include "Muksi/Contents/Battle/Targeting/Resolver/BattleTargetResolver.h"
#include "Muksi/Contents/Battle/Targeting/Resolver/LinearTargetingResolver.h"
#include "Muksi/Contents/Battle/Execution/Skill/BattleSkillExecution.h"

bool UBattleActionExecutor::Initialize(ABattleGridManager* InGridManager, EBattleSimulationWorldType InGridWorldType)
{
	if (!IsValid(InGridManager))
		return false;
	GridManager = InGridManager;
	GridWorldType = InGridWorldType;
	return true;
}

bool UBattleActionExecutor::ExecuteBattleAction(const FBattleAction& Action)
{
	if (bRunning || !ValidateAction(Action) || !IsValid(GridManager))
		return false;

	UMuksiBattleCardDataAsset* ExecutionCard = ResolveExecutionCard(Action);
	if (!IsValid(ExecutionCard))
		return false;

	const bool bUseSkillExecution = ExecutionCard->SkillExecutionClass != nullptr;
	
	if (!bUseSkillExecution && Action.ExecutionEntries.IsEmpty())
		return false;

	FTargetingResult TargetingResult;
	if (!ResolveActionTargetingResult(Action, TargetingResult))
		return false;
	
	CurrentAction = Action;
	CurrentExecutionCard = ExecutionCard;
	ActionTargetingResult = MoveTemp(TargetingResult);
	PresentationCharacters = MakeShared<TArray<TWeakObjectPtr<ABattleCharacterBase>>>();
	bRunning = true;
	bStopAfterCurrentExecution = false;
	ActiveExecutionRunners.Reset();
	
	// Blueprint 기반 SkillExecution 초기화-------------------------------------------------------------------------------
	if (bUseSkillExecution)
	{
		// 최초 스킬의 ExecutionContext 생성
		FBattleExecutionContext Context;

		Context.Attacker = CurrentAction.Attacker.Get();
		Context.Card = CurrentExecutionCard;

		Context.ExecutionMode =
			BattleSimulationWorld::UsesSimulationRuntime(GridWorldType)
			? EBattleExecutionMode::Simulation
			: EBattleExecutionMode::ActualBattle;

		Context.TargetingResult = ActionTargetingResult;
		Context.BattleGridManager = GridManager;
		Context.GridWorldType = GridWorldType;
		Context.PresentationCharacters = PresentationCharacters;

		// 생성한 Context 전달
		if (!InitializeSkillExecution(Context))
		{
			UE_LOG(
				LogTemp,
				Error,
				TEXT("[BattleActionExecutor] Failed to initialize SkillExecution.")
			);

			ResetRuntime();
			return false;
		}

		AdvanceSkillPhase();

		return true;
	}
	//------------------------------------------------------------------------------------------------------------------
	// 기존 Execution 방식 유지
	if (!BindExecutionNotifySources())
	{
		ResetRuntime();
		return false;
	}

	if (!RunMainExecutionEntries())
	{
		ResetRuntime();
		return false;
	}
	return true;
}

void UBattleActionExecutor::StopAfterCurrentExecution()
{
	if (!bRunning || bStopAfterCurrentExecution)
		return;

	bStopAfterCurrentExecution = true;
	UnbindExecutionNotifySources();

	const auto Runners = GetActiveRunners();

	for (UBattleExecutionRunner* Runner : Runners)
	{
		if (IsValid(Runner))
			Runner->StopAfterCurrentExecution();
	}
}

void UBattleActionExecutor::Stop()
{
	if (!bRunning)
		return;
	ResetRuntime();
}

bool UBattleActionExecutor::ResolveActionTargetingResult(const FBattleAction& Action, FTargetingResult& OutTargetingResult) const
{
	OutTargetingResult.Reset();

	// 새로운 1차원 Targeting
	if (IsValid(GridManager.Get()) &&
	IsValid(Action.Attacker.Get()) &&
	IsValid(Action.Card.Get()) &&
	GridManager->GetGridHeight() == 1)
	{
		// ==========================================
		// Sidestep Targeting
		// ==========================================
		if (Action.Card->LinearTargeting.TargetingType ==
	EBattleTargetingType::Sidestep)
		{
			// 1. Targeting에서 확정한 방향 확인
			const EBattleSidestepDirection Direction =
				Action.TargetingIntent.SidestepDirection;

			if (Direction == EBattleSidestepDirection::None)
			{
				UE_LOG(
					LogTemp,
					Warning,
					TEXT("[Sidestep] Direction is not selected.")
				);

				return false;
			}

			// 2. 현재 Simulation World의 횡이동 계획 계산
			FBattleSidestepPlan SidestepPlan;

			if (!GridManager->TryBuildSidestepExecutionPlan(
				GridWorldType,
				Action.Attacker.Get(),
				Direction,
				SidestepPlan))
			{
				UE_LOG(
					LogTemp,
					Warning,
					TEXT("[Sidestep] Failed to build execution plan. "
						 "WorldType=%d"),
					static_cast<int32>(GridWorldType)
				);

				return false;
			}

			// 3. 계산 결과 확인용 로그
			UE_LOG(
				LogTemp,
				Display,
				TEXT("[Sidestep] World=%d, Direction=%s, "
					 "RequestedAngle=%.2f, ActualAngle=%.2f, "
					 "Reached=%s"),
				static_cast<int32>(GridWorldType),
				Direction == EBattleSidestepDirection::Left
					? TEXT("Left")
					: TEXT("Right"),
				SidestepPlan.RequestedAngleDegrees,
				SidestepPlan.ActualAngleDegrees,
				SidestepPlan.bReachedRequestedAngle
					? TEXT("true")
					: TEXT("false")
			);

			// 4. 계산한 Sidestep 실행 계획 저장
			OutTargetingResult.SidestepPlan = SidestepPlan;
			OutTargetingResult.bHasSidestepPlan = true;

			// 실행 처리 연결 전까지 기존 Execution 진입 방지
			return true;
		}

		// ==========================================
		// 기존 Linear Targeting
		// ==========================================
		return FLinearTargetingResolver::ResolveTargetingResult(
			Action.Attacker.Get(),
			GridManager.Get(),
			GridWorldType,
			Action.Card->LinearTargeting,
			Action.TargetingIntent,
			OutTargetingResult
		);
	}

	// 기존 헥사 Targeting 로직은 아래에 그대로 유지

	const FTargetingCardData& TargetingData = Action.Card->TargetingData;
	TArray<FTargetingStep> ResolvedSteps;

	if (!FBattleTargetResolver::ResolveIntent(Action.Attacker.Get(), GridManager, GridWorldType, TargetingData, Action.TargetingIntent, ResolvedSteps))
		return false;

	OutTargetingResult.Steps.Reserve(ResolvedSteps.Num());

	for (int32 StepIndex = 0; StepIndex < ResolvedSteps.Num(); ++StepIndex)
	{
		const FTargetingStepCardData* StepData = TargetingData.GetStep(StepIndex);

		if (!StepData)
			return false;

		FTargetingStepResult StepResult;

		if (!FBattleTargetResolver::BuildStepResult(GridManager, GridWorldType, *StepData, ResolvedSteps[StepIndex], StepResult))
			return false;

		OutTargetingResult.Steps.Add(MoveTemp(StepResult));
	}

	return true;
}

bool UBattleActionExecutor::ValidateAction(const FBattleAction& Action) const
{
	return IsValid(Action.Attacker.Get()) && IsValid(Action.Card.Get());
}

UMuksiBattleCardDataAsset* UBattleActionExecutor::ResolveExecutionCard(const FBattleAction& Action) const
{
	if (!BattleSimulationWorld::UsesActualCard(GridWorldType, Action.bPlayerAction))
		return Action.Card.Get();

	UMuksiBattleCardDataAsset* ActualCard = Action.Card;
	return IsValid(ActualCard) ? ActualCard : Action.Card.Get();
}

bool UBattleActionExecutor::BindExecutionNotifySources()
{
	NotifyAnimationComponents.Reset();

	for (const FBattleExecutionNotify& ExecutionNotify : CurrentAction.ExecutionNotifies)
	{
		if (!ExecutionNotify.IsValid())
			continue;

		ABattleCharacterBase* NotifySource = ResolveNotifySource(ExecutionNotify);
		if (!IsValid(NotifySource))
			return false;

		UMuksiBattleAnimationComponent* AnimationComponent = NotifySource->FindComponentByClass<UMuksiBattleAnimationComponent>();
		if (!IsValid(AnimationComponent))
			return false;

		if (NotifyAnimationComponents.Contains(AnimationComponent))
			continue;

		AnimationComponent->OnBattleExecutionNotifyWithSourceAndAnimKey.AddUniqueDynamic(this, &UBattleActionExecutor::HandleBattleExecutionNotify);
		NotifyAnimationComponents.Add(AnimationComponent);
	}

	return true;
}

void UBattleActionExecutor::UnbindExecutionNotifySources()
{
	for (UMuksiBattleAnimationComponent* AnimationComponent : NotifyAnimationComponents)
	{
		if (IsValid(AnimationComponent))
			AnimationComponent->OnBattleExecutionNotifyWithSourceAndAnimKey.RemoveDynamic(this, &UBattleActionExecutor::HandleBattleExecutionNotify);
	}

	NotifyAnimationComponents.Reset();
}

ABattleCharacterBase* UBattleActionExecutor::ResolveNotifySource(const FBattleExecutionNotify& ExecutionNotify) const
{
	return ExecutionNotify.NotifySourceOverride
		? ExecutionNotify.NotifySourceOverride.Get()
		: CurrentAction.Attacker.Get();
}

bool UBattleActionExecutor::RunMainExecutionEntries()
{
	const TArray<FBattleExecutionEntry> MainExecutionEntries = CurrentAction.ExecutionEntries;
	return RunExecutionEntries(MainExecutionEntries);
}

void UBattleActionExecutor::HandleBattleExecutionNotify(ABattleCharacterBase* NotifySource, FName NotifyKey, FName SourceAnimKey)
{
	if (bRunning && !bStopAfterCurrentExecution && IsValid(NotifySource) && !NotifyKey.IsNone())
		RunExecutionEntriesForNotify(NotifySource, NotifyKey, SourceAnimKey);
}

TArray<TObjectPtr<UBattleExecutionRunner>>& UBattleActionExecutor::GetActiveRunners()
{
	if (IsValid(CurrentSkillState.SkillExecution.Get()))
	{
		return CurrentSkillState.ActiveRunners;
	}

	return ActiveExecutionRunners;	
}

const TArray<TObjectPtr<UBattleExecutionRunner>>& UBattleActionExecutor::GetActiveRunners() const
{
	if (IsValid(CurrentSkillState.SkillExecution.Get()))
	{
		return CurrentSkillState.ActiveRunners;
	}

	return ActiveExecutionRunners;
}

bool UBattleActionExecutor::RunExecutionEntries(const TArray<FBattleExecutionEntry>& ExecutionEntries,
                                                ABattleCharacterBase* ExecutionSource, FSimpleDelegate CompletionDelegate)
{
	if (!bRunning ||
		bStopAfterCurrentExecution ||
		ExecutionEntries.IsEmpty())
	{
		return false;
	}

	UBattleExecutionRunner* Runner =
		NewObject<UBattleExecutionRunner>(this);

	if (!Runner)
		return false;

	FBattleExecutionContext Context;

	// Blueprint 기반 SkillExecution
	if (IsValid(CurrentSkillState.SkillExecution.Get()))
	{
		Context = CurrentSkillState.ExecutionContext;
	}
	else
	{
		// 기존 Execution 방식 유지
		Context.Attacker = CurrentAction.Attacker.Get();
		Context.Card = CurrentExecutionCard;

		Context.ExecutionMode =
			BattleSimulationWorld::UsesSimulationRuntime(GridWorldType)
			? EBattleExecutionMode::Simulation
			: EBattleExecutionMode::ActualBattle;

		Context.TargetingResult = ActionTargetingResult;
		Context.BattleGridManager = GridManager;
		Context.GridWorldType = GridWorldType;
		Context.PresentationCharacters = PresentationCharacters;
	}

	// 별도의 ExecutionSource가 지정된 경우
	if (IsValid(ExecutionSource))
	{
		Context.Attacker = ExecutionSource;
	}

	GetActiveRunners().Add(Runner);

	FBattleExecutionEntryStarted OnEntryStarted;

	OnEntryStarted.BindUObject(
		this,
		&UBattleActionExecutor::HandleExecutionEntryStarted
	);

	FBattleExecutionRunnerFinished OnFinished;

	if (IsValid(CurrentSkillState.SkillExecution.Get()))
	{
		OnFinished.BindUObject(
			this,
			&UBattleActionExecutor::HandleSkillExecutionRunnerFinished,
			MoveTemp(CompletionDelegate)
		);
	}
	else
	{
		OnFinished.BindUObject(
			this,
			&UBattleActionExecutor::HandleExecutionRunnerFinished
		);
	}

	Runner->RunExecutionEntries(
		ExecutionEntries,
		Context,
		OnEntryStarted,
		FBattleExecutionEntryFinished(),
		OnFinished
	);

	return true;
}

bool UBattleActionExecutor::HandleSkillExecutionRequested( UBattleSkillExecution* RequestingSkillExecution,
	const TArray<FBattleExecutionEntry>& ExecutionEntries,
	FSimpleDelegate CompletionDelegate)
{
	if (!IsCurrentSkillExecution(RequestingSkillExecution))
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[BattleActionExecutor] Execution request rejected. Inactive SkillExecution.")
		);

		return false;
	}

	return RunExecutionEntries(
		ExecutionEntries,
		nullptr,
		MoveTemp(CompletionDelegate)
	);
}

void UBattleActionExecutor::HandleSkillExecutionRunnerFinished(UBattleExecutionRunner* FinishedRunner,
	FSimpleDelegate CompletionDelegate)
{
	if (!bRunning || !FinishedRunner)
		return;

	if (CurrentSkillState.ActiveRunners.RemoveSingle(
		FinishedRunner) == 0)
	{
		return;
	}

	CompletionDelegate.ExecuteIfBound();

	TryCompleteAction();
}

bool UBattleActionExecutor::InitializeSkillExecution(const FBattleExecutionContext& InContext)
{
	UMuksiBattleCardDataAsset* SkillCard =
        InContext.Card.Get();

    if (!IsValid(SkillCard))
        return false;

    if (!SkillCard->SkillExecutionClass)
        return false;

    if (SkillCard->SkillExecutionClass
        ->HasAnyClassFlags(CLASS_Abstract))
    {
        return false;
    }

    // 전달받은 스킬의 Execution 객체 생성
    CurrentSkillState.SkillExecution =
        NewObject<UBattleSkillExecution>(
            this,
            SkillCard->SkillExecutionClass
        );

    if (!IsValid(CurrentSkillState.SkillExecution.Get()))
        return false;

    // 전달받은 Context 저장
    CurrentSkillState.ExecutionContext = InContext;

    // 실행 상태 초기화
    CurrentSkillState.Phase = ESkillExecutionPhase::None;
    CurrentSkillState.bFinished = false;
    CurrentSkillState.bPhaseFinishRequested = false;

    // SkillExecution 초기화
    CurrentSkillState.SkillExecution->Initialize(
        CurrentSkillState.ExecutionContext
    );

    // Execution 요청 Delegate
    FRequestSkillExecutionEntries RequestDelegate;

    RequestDelegate.BindUObject(
        this,
        &UBattleActionExecutor::HandleSkillExecutionRequested
    );

    CurrentSkillState.SkillExecution
        ->SetExecutionRequestDelegate(
            MoveTemp(RequestDelegate)
        );

    // Phase 종료 Delegate
    FSkillExecutionPhaseFinished PhaseFinishedDelegate;

    PhaseFinishedDelegate.BindUObject(
        this,
        &UBattleActionExecutor::HandleSkillPhaseFinished
    );

    CurrentSkillState.SkillExecution
        ->SetPhaseFinishedDelegate(
            MoveTemp(PhaseFinishedDelegate)
        );

    // SkillExecution 전체 종료 Delegate
    FSkillExecutionEndRequested EndRequestedDelegate;

    EndRequestedDelegate.BindUObject(
        this,
        &UBattleActionExecutor::HandleSkillExecutionEndRequested
    );

    CurrentSkillState.SkillExecution
        ->SetEndRequestedDelegate(
            MoveTemp(EndRequestedDelegate)
        );

    // 다른 스킬 실행 요청 Delegate
    FRequestOtherSkillExecution OtherSkillRequestDelegate;

    OtherSkillRequestDelegate.BindUObject(
        this,
        &UBattleActionExecutor::HandleOtherSkillExecutionRequested
    );

    CurrentSkillState.SkillExecution
        ->SetOtherSkillExecutionRequestDelegate(
            MoveTemp(OtherSkillRequestDelegate)
        );

    UE_LOG(
        LogTemp,
        Display,
        TEXT("[BattleActionExecutor] SkillExecution Initialized. Skill=%s Class=%s World=%d"),
        *SkillCard->GetName(),
        *CurrentSkillState.SkillExecution->GetClass()->GetName(),
        static_cast<int32>(GridWorldType)
    );

    return true;
}

void UBattleActionExecutor::AdvanceSkillPhase()
{
	if (!bRunning ||
		!IsValid(CurrentSkillState.SkillExecution.Get()) ||
		CurrentSkillState.bFinished ||
		bStopAfterCurrentExecution)
	{
		return;
	}

	CurrentSkillState.bPhaseFinishRequested = false;

	switch (CurrentSkillState.Phase)
	{
	case ESkillExecutionPhase::None:
		CurrentSkillState.Phase =
			ESkillExecutionPhase::Start;

		CurrentSkillState.SkillExecution->OnSkillStart();
		break;

	case ESkillExecutionPhase::Start:
		CurrentSkillState.Phase =
			ESkillExecutionPhase::Animation;

		CurrentSkillState.SkillExecution->OnSkillAnimation();
		break;

	case ESkillExecutionPhase::Animation:
		CurrentSkillState.Phase =
			ESkillExecutionPhase::End;

		CurrentSkillState.SkillExecution->OnSkillEnd();
		break;

	case ESkillExecutionPhase::End:
		CurrentSkillState.Phase =
			ESkillExecutionPhase::Completed;

		CurrentSkillState.bFinished = true;

		TryCompleteAction();
		break;

	case ESkillExecutionPhase::Completed:
	default:
		break;
	}
}

void UBattleActionExecutor::HandleSkillPhaseFinished(UBattleSkillExecution* RequestingSkillExecution)
{
	if (!IsCurrentSkillExecution(RequestingSkillExecution) ||
		CurrentSkillState.bPhaseFinishRequested ||
		bStopAfterCurrentExecution)
	{
		return;
	}

	if (CurrentSkillState.Phase == ESkillExecutionPhase::None ||
		CurrentSkillState.Phase == ESkillExecutionPhase::Completed)
	{
		return;
	}

	CurrentSkillState.bPhaseFinishRequested = true;

	TryCompleteAction();
}

bool UBattleActionExecutor::HandleSkillExecutionEndRequested( UBattleSkillExecution* RequestingSkillExecution)
{
	if (!IsCurrentSkillExecution(RequestingSkillExecution))
	{
		return false;
	}

	CurrentSkillState.bPhaseFinishRequested = false;

	CurrentSkillState.Phase =
		ESkillExecutionPhase::Completed;

	CurrentSkillState.bFinished = true;

	UE_LOG(
		LogTemp,
		Display,
		TEXT("[BattleActionExecutor] SkillExecution ended manually. World=%d"),
		static_cast<int32>(GridWorldType)
	);

	TryCompleteAction();

	return true;
}

bool UBattleActionExecutor::PushSkillExecutionState()
{
	if (!bRunning ||
		!IsValid(CurrentSkillState.SkillExecution.Get()) ||
		CurrentSkillState.bFinished ||
		bStopAfterCurrentExecution)
	{
		return false;
	}

	// 실행 중인 Runner가 있다면 상태 보관 불가
	if (!CurrentSkillState.ActiveRunners.IsEmpty())
		return false;

	SkillExecutionStack.Add(
		MoveTemp(CurrentSkillState)
	);

	CurrentSkillState = FSkillExecutionState();

	UE_LOG(
		LogTemp,
		Display,
		TEXT("[BattleActionExecutor] SkillExecution Pushed. Depth=%d"),
		SkillExecutionStack.Num()
	);

	return true;
}

bool UBattleActionExecutor::PopSkillExecutionState()
{
	if (SkillExecutionStack.IsEmpty())
		return false;

	CurrentSkillState =
		MoveTemp(SkillExecutionStack.Last());

	SkillExecutionStack.Pop();

	UE_LOG(
		LogTemp,
		Display,
		TEXT("[BattleActionExecutor] SkillExecution Popped. Depth=%d"),
		SkillExecutionStack.Num()
	);

	return true;
}

void UBattleActionExecutor::CompleteCurrentSkillExecution()
{
	if (!bRunning ||
		!IsValid(CurrentSkillState.SkillExecution.Get()) ||
		!CurrentSkillState.bFinished ||
		!CurrentSkillState.ActiveRunners.IsEmpty())
	{
		return;
	}

	// 기존 스킬이 없다면 전체 BattleAction 종료
	if (SkillExecutionStack.IsEmpty())
	{
		CompleteAction();
		return;
	}

	// 현재 스킬의 완료 Delegate 보관
	FSimpleDelegate CompletionDelegate = MoveTemp(CurrentSkillState.OnSkillExecutionCompleted);

	// 이전 스킬 상태 복구
	if (!PopSkillExecutionState())
		return;

	// 이전 스킬의 Blueprint 실행 흐름 재개
	CompletionDelegate.ExecuteIfBound();

	// 완료 콜백에서 실행 상태가 변경될 수 있으므로
	// 여기서는 추가로 상태를 변경하지 않음
}

bool UBattleActionExecutor::HandleOtherSkillExecutionRequested(
	UBattleSkillExecution* RequestingSkillExecution,
	UMuksiBattleCardDataAsset* NewSkill,
	FSimpleDelegate CompletionDelegate)
{
	if (!bRunning ||
		bStopAfterCurrentExecution ||
		CurrentSkillState.bFinished ||
		CurrentSkillState.bPhaseFinishRequested)
	{
		return false;
	}

	// OnSkillStart에서만 스킬 변경 허용
	if (CurrentSkillState.Phase != ESkillExecutionPhase::Start)
	{
		return false;
	}

	if (!IsValid(RequestingSkillExecution) ||
		!IsValid(NewSkill))
	{
		return false;
	}

	// 현재 실행 중인 SkillExecution만 요청 가능
	if (CurrentSkillState.SkillExecution.Get() !=
		RequestingSkillExecution)
	{
		return false;
	}

	// 실행 중인 Runner가 있다면 전환 불가
	if (!CurrentSkillState.ActiveRunners.IsEmpty())
		return false;

	// 새로운 스킬의 ExecutionClass 검사
	if (!NewSkill->SkillExecutionClass ||
		NewSkill->SkillExecutionClass
			->HasAnyClassFlags(CLASS_Abstract))
	{
		return false;
	}

	// 자기 자신 및 순환 스킬 변경 방지
	if (IsSkillAlreadyInExecutionChain(NewSkill))
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[BattleActionExecutor] Circular skill change blocked. Current=%s Requested=%s Depth=%d World=%d"),
			*GetNameSafe(CurrentSkillState.ExecutionContext.Card.Get()),
			*GetNameSafe(NewSkill),
			SkillExecutionStack.Num(),
			static_cast<int32>(GridWorldType)
		);

		return false;
	}
	
	UE_LOG(
		LogTemp,
		Display,
		TEXT("[BattleActionExecutor] Other Skill Requested. Skill=%s World=%d"),
		*NewSkill->GetName(),
		static_cast<int32>(GridWorldType)
	);
	
	//기존 Targeting 범위 상속, 스킬 교체 처리
	FTargetingResult InheritedTargetingResult;

	if (!FLinearTargetingResolver::BuildInheritedTargetingResult(
		CurrentSkillState.ExecutionContext.Attacker.Get(),
		GridManager.Get(),
		GridWorldType,
		NewSkill->LinearTargeting,
		CurrentSkillState.ExecutionContext.TargetingResult,
		InheritedTargetingResult))
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[BattleActionExecutor] Failed to inherit TargetingResult. Skill=%s"),
			*NewSkill->GetName()
		);

		return false;
	}

	FBattleExecutionContext NewContext =
	CurrentSkillState.ExecutionContext;

	// 변경할 스킬 지정
	NewContext.Card = NewSkill;

	// 상속받은 TargetingResult 지정
	NewContext.TargetingResult =
		MoveTemp(InheritedTargetingResult);

	// 이전 Execution의 개별 실행 데이터 제거
	NewContext.ExecutionData.Reset();
	NewContext.ExecutionTarget = nullptr;
	NewContext.NestedRunnerDepth = 0;
	NewContext.RequestRuntimeExecutionEntries.Unbind();
	
	if (!PushSkillExecutionState())
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[BattleActionExecutor] Failed to push current SkillExecution.")
		);

		return false;
	}
	
	if (!InitializeSkillExecution(NewContext))
	{
		// 초기화 실패 시 기존 스킬 복구
		PopSkillExecutionState();

		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[BattleActionExecutor] Failed to initialize new SkillExecution.")
		);

		return false;
	}
	CurrentSkillState.OnSkillExecutionCompleted =
	MoveTemp(CompletionDelegate);

	UE_LOG(
		LogTemp,
		Display,
		TEXT("[BattleActionExecutor] Skill Changed. Skill=%s Depth=%d World=%d"),
		*NewSkill->GetName(),
		SkillExecutionStack.Num(),
		static_cast<int32>(GridWorldType)
	);

	AdvanceSkillPhase();

	return true;
}

bool UBattleActionExecutor::IsCurrentSkillExecution(const UBattleSkillExecution* SkillExecution) const
{
	return bRunning &&
		   IsValid(SkillExecution) &&
		   IsValid(CurrentSkillState.SkillExecution.Get()) &&
		   CurrentSkillState.SkillExecution.Get() ==
			   SkillExecution &&
		   !CurrentSkillState.bFinished;
}

bool UBattleActionExecutor::IsSkillAlreadyInExecutionChain(const UMuksiBattleCardDataAsset* SkillCard) const
{
	if (!IsValid(SkillCard))
		return false;

	// 현재 실행 중인 스킬 검사
	if (CurrentSkillState.ExecutionContext.Card.Get() == SkillCard)
	{
		return true;
	}

	// Stack에 보관된 스킬 검사
	for (const FSkillExecutionState& SkillState : SkillExecutionStack)
	{
		if (SkillState.ExecutionContext.Card.Get() == SkillCard)
		{
			return true;
		}
	}

	return false;
}

void UBattleActionExecutor::RunExecutionEntriesForNotify(ABattleCharacterBase* NotifySource, FName NotifyKey, FName SourceAnimKey)
{
	for (const FBattleExecutionNotify& ExecutionNotify : CurrentAction.ExecutionNotifies)
	{
		if (!ExecutionNotify.IsValid() || ExecutionNotify.NotifyKey != NotifyKey)
			continue;

		if (ResolveNotifySource(ExecutionNotify) != NotifySource)
			continue;

		if (!ExecutionNotify.SourceAnimKey.IsNone() && ExecutionNotify.SourceAnimKey != SourceAnimKey)
			continue;

		RunExecutionEntries(ExecutionNotify.ExecutionEntries, NotifySource);
	}
}


void UBattleActionExecutor::HandleExecutionEntryStarted(const FBattleExecutionEntry& Entry, int32 EntryIndex, FBattleExecutionContext& InOutExecutionContext)
{
	if (!bRunning)
		return;

	OnExecutionEntryStarted.ExecuteIfBound(CurrentAction, Entry, EntryIndex, InOutExecutionContext.TargetingResult);
}

void UBattleActionExecutor::HandleExecutionRunnerFinished(UBattleExecutionRunner* FinishedRunner)
{
	if (!bRunning || !FinishedRunner || ActiveExecutionRunners.RemoveSingle(FinishedRunner) == 0)
		return;
	TryCompleteAction();
}

void UBattleActionExecutor::TryCompleteAction()
{
	if (!bRunning)
		return;

	if (!GetActiveRunners().IsEmpty())
		return;

	// 전체 BattleAction 중단 요청
	if (bStopAfterCurrentExecution)
	{
		CompleteAction();
		return;
	}

	if (IsValid(CurrentSkillState.SkillExecution.Get()))
	{
		// 현재 SkillExecution 종료
		if (CurrentSkillState.bFinished)
		{
			CompleteCurrentSkillExecution();
			return;
		}

		// 다음 Phase 진행
		if (CurrentSkillState.bPhaseFinishRequested)
		{
			AdvanceSkillPhase();
		}

		return;
	}

	// 기존 Execution 방식
	CompleteAction();
}

void UBattleActionExecutor::CompleteAction()
{
	if (!bRunning)
		return;
	ResetRuntime();
	OnBattleActionCompleted.ExecuteIfBound();
}

void UBattleActionExecutor::ResetRuntime()
{
	UnbindExecutionNotifySources();

	bRunning = false;

	RestorePresentationCharacters();
	PresentationCharacters.Reset();

	bStopAfterCurrentExecution = false;

	CurrentAction = FBattleAction();
	CurrentExecutionCard = nullptr;

	ActionTargetingResult.Reset();
	NotifyAnimationComponents.Reset();
	ActiveExecutionRunners.Reset();
	
	//스킬 stack
	SkillExecutionStack.Reset();
	
	CurrentSkillState = FSkillExecutionState();
}

void UBattleActionExecutor::RestorePresentationCharacters()
{
	if (!PresentationCharacters)
		return;

	for (const TWeakObjectPtr<ABattleCharacterBase>& Character : *PresentationCharacters)
	{
		if (!Character.IsValid())
			continue;

		UMuksiBattleMovementComponent* MovementComponent = Character->GetBattleMovementComponent();
		if (!MovementComponent || !MovementComponent->HasSavedPresentationTransform())
			continue;

		MovementComponent->StopMovement(false);
		MovementComponent->RestorePresentationTransform(GridManager, true, false);
	}

	PresentationCharacters->Reset();
}
