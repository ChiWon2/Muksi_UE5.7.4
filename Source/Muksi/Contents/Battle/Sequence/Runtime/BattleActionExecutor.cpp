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
	if (!IsValid(ExecutionCard) || Action.ExecutionEntries.IsEmpty())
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

	for (UBattleExecutionRunner* Runner : ActiveExecutionRunners)
	{
		if (Runner)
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

bool UBattleActionExecutor::RunExecutionEntries(const TArray<FBattleExecutionEntry>& ExecutionEntries, ABattleCharacterBase* ExecutionSource)
{
	if (!bRunning || bStopAfterCurrentExecution || ExecutionEntries.IsEmpty())
		return false;

	UBattleExecutionRunner* Runner = NewObject<UBattleExecutionRunner>(this);
	if (!Runner)
		return false;

	FBattleExecutionContext Context;
	Context.Attacker = IsValid(ExecutionSource) ? ExecutionSource : CurrentAction.Attacker.Get();
	Context.Card = CurrentExecutionCard;
	Context.ExecutionMode = BattleSimulationWorld::UsesSimulationRuntime(GridWorldType)? EBattleExecutionMode::Simulation : EBattleExecutionMode::ActualBattle;
	Context.TargetingResult = ActionTargetingResult;
	Context.BattleGridManager = GridManager;
	Context.GridWorldType = GridWorldType;
	Context.PresentationCharacters = PresentationCharacters;

	ActiveExecutionRunners.Add(Runner);

	FBattleExecutionEntryStarted OnEntryStarted;
	OnEntryStarted.BindUObject(this, &UBattleActionExecutor::HandleExecutionEntryStarted);

	FBattleExecutionRunnerFinished OnFinished;
	OnFinished.BindUObject(this, &UBattleActionExecutor::HandleExecutionRunnerFinished);

	Runner->RunExecutionEntries(ExecutionEntries, Context, OnEntryStarted, FBattleExecutionEntryFinished(), OnFinished);
	return true;
}

void UBattleActionExecutor::HandleExecutionEntryStarted(const FBattleExecutionEntry& Entry, int32 EntryIndex, FBattleExecutionContext& InOutExecutionContext)
{
	if (!bRunning)
		return;

	// Action 시작 시 Resolve한 Targeting 스냅샷을 모든 Entry에 유지한다.
	InOutExecutionContext.TargetingResult = ActionTargetingResult;
	OnExecutionEntryStarted.ExecuteIfBound(CurrentAction, Entry, EntryIndex, ActionTargetingResult);
}

void UBattleActionExecutor::HandleExecutionRunnerFinished(UBattleExecutionRunner* FinishedRunner)
{
	if (!bRunning || !FinishedRunner || ActiveExecutionRunners.RemoveSingle(FinishedRunner) == 0)
		return;
	TryCompleteAction();
}

void UBattleActionExecutor::TryCompleteAction()
{
	if (bRunning && ActiveExecutionRunners.IsEmpty())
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
