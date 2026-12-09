#include "BattleSkillExecution.h"
#include "Muksi/Contents/Battle/Character/BattleCharacterBase.h"
#include "Muksi/Contents/Battle/StatusEffect/MuksiStatusEffect.h"
#include "Muksi/Contents/Battle/StatusEffect/MuksiStatusEffectComponent.h"

void UBattleSkillExecution::Initialize(
	const FBattleExecutionContext& InContext)
{
	ExecutionContext = InContext;
	
	bEndRequested = false;
	
	DamageValue = CalculateInitialDamage();
}

ABattleCharacterBase* UBattleSkillExecution::ResolveTarget(ESkillExecutionTarget TargetPolicy) const
{
	switch (TargetPolicy)
	{
	case ESkillExecutionTarget::Self:
		return ExecutionContext.Attacker.Get();

	case ESkillExecutionTarget::Target:
		{
			const FTargetingStepResult* StepResult =
				ExecutionContext.GetLastTargetingStepResult();

			if (!StepResult)
			{
				return nullptr;
			}

			for (ABattleCharacterBase* TargetCharacter :
				StepResult->GetAllTargets())
			{
				if (IsValid(TargetCharacter) &&
					TargetCharacter != ExecutionContext.Attacker.Get())
				{
					return TargetCharacter;
				}
			}

			return nullptr;
		}

	default:
		return nullptr;
	}
}

void UBattleSkillExecution::SetExecutionRequestDelegate(
	FRequestSkillExecutionEntries InDelegate)
{
	ExecutionRequestDelegate = MoveTemp(InDelegate);
}

bool UBattleSkillExecution::RequestExecution(
	const FBattleExecutionEntry& Entry,
	FSimpleDelegate OnFinished)
{
	// 종료 요청 노드 이후에는 새로운 Execution 실행 금지
	if (bEndRequested)
		return false;
	
	if (!ExecutionContext.IsValidContext())
		return false;

	if (!ExecutionRequestDelegate.IsBound())
		return false;

	if (!Entry.IsValid())
		return false;

	if (!Entry.ExecutionClass ||
		Entry.ExecutionClass->HasAnyClassFlags(CLASS_Abstract))
	{
		return false;
	}

	const UBattleExecution* ExecutionCDO =
		Entry.ExecutionClass.GetDefaultObject();

	if (!IsValid(ExecutionCDO))
		return false;

	// ExecutionClass가 요구하는 데이터 구조체 확인
	const UScriptStruct* ExpectedStruct =
		ExecutionCDO->GetExecutionDataStruct();

	// 전달받은 ExecutionData의 타입 검증
	if (ExpectedStruct != Entry.ExecutionData.GetScriptStruct())
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[BattleSkillExecution] Invalid ExecutionData type. Class=%s"),
			*Entry.ExecutionClass->GetName()
		);

		return false;
	}

	TArray<FBattleExecutionEntry> Entries;
	Entries.Add(Entry);

	return ExecutionRequestDelegate.Execute(
		this,
		Entries,
		MoveTemp(OnFinished)
	);
}

void UBattleSkillExecution::SetPhaseFinishedDelegate(FSkillExecutionPhaseFinished InDelegate)
{
	PhaseFinishedDelegate = MoveTemp(InDelegate);
}

void UBattleSkillExecution::SetEndRequestedDelegate(FSkillExecutionEndRequested InDelegate)
{
	EndRequestedDelegate = MoveTemp(InDelegate);
}

void UBattleSkillExecution::HitCheckExecution(ESkillExecutionTarget TargetPolicy, ESkillHitCheckResult& Result)
{
	ABattleCharacterBase* TargetCharacter = ResolveTarget(TargetPolicy);

	if (IsValid(TargetCharacter))
	{
		Result = ESkillHitCheckResult::Hit;
	}
	else
	{
		Result = ESkillHitCheckResult::Miss;
	}
}

void UBattleSkillExecution::FinishSkillPhase()
{
	// 종료 요청 노드 이후에는 새로운 Execution 실행 금지
	if (bEndRequested)
		return;
	
	if (!PhaseFinishedDelegate.IsBound())
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[BattleSkillExecution] PhaseFinishedDelegate is not bound.")
		);

		return;
	}

	PhaseFinishedDelegate.ExecuteIfBound(this);
}

void UBattleSkillExecution::EndSkillExecution()
{
	if (bEndRequested)
		return;

	if (!EndRequestedDelegate.IsBound())
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[BattleSkillExecution] EndRequestedDelegate is not bound.")
		);

		return;
	}

	bEndRequested = true;

	const bool bAccepted =
		EndRequestedDelegate.Execute(this);

	// 종료 요청이 거부되었다면 기존 상태 복구
	if (!bAccepted)
	{
		bEndRequested = false;
	}
}

int32 UBattleSkillExecution::GetDamageValueExecution() const
{
	return DamageValue;
}

void UBattleSkillExecution::SetDamageValueExecution(int32 Value)
{
	DamageValue = Value;
}

int32 UBattleSkillExecution::GetStatusEffectExecution(ESkillExecutionTarget TargetPolicy, FName EffectID) const
{
	if (EffectID.IsNone())
		return 0;

	ABattleCharacterBase* TargetCharacter =
		ResolveTarget(TargetPolicy);

	if (!IsValid(TargetCharacter))
		return 0;

	const UMuksiStatusEffectComponent* StatusEffectComponent =
		TargetCharacter->GetStatusEffectComponent();

	if (!IsValid(StatusEffectComponent))
		return 0;

	return StatusEffectComponent->GetEffectStackCount(EffectID);
}

void UBattleSkillExecution::SetStatusEffectExecution(ESkillExecutionTarget TargetPolicy, FName EffectID,
	int32 StackCount)
{
	if (EffectID.IsNone())
		return;

	// 기존 StatusEffectExecution의 Simulation 정책 유지
	if (ExecutionContext.ExecutionMode ==
		EBattleExecutionMode::Simulation)
	{
		return;
	}

	ABattleCharacterBase* TargetCharacter =
		ResolveTarget(TargetPolicy);

	if (!IsValid(TargetCharacter))
		return;

	UMuksiStatusEffectComponent* StatusEffectComponent =
		TargetCharacter->GetStatusEffectComponent();

	if (!IsValid(StatusEffectComponent))
		return;

	// 0 이하이면 상태 이상 제거
	if (StackCount <= 0)
	{
		StatusEffectComponent->RemoveStatusEffectByID(EffectID);
		return;
	}

	const int32 CurrentStack =
		StatusEffectComponent->GetEffectStackCount(EffectID);

	const int32 StackDifference = StackCount - CurrentStack;

	// 스택 증가
	if (StackDifference > 0)
	{
		StatusEffectComponent->AddStatusEffect(
			EffectID,
			StackDifference,
			1
		);
	}
	// 스택 감소
	else if (StackDifference < 0)
	{
		StatusEffectComponent->SubtractStatusEffect(
			EffectID,
			-StackDifference,
			0
		);
	}
}

void UBattleSkillExecution::SetOtherSkillExecutionRequestDelegate(FRequestOtherSkillExecution InDelegate)
{
	OtherSkillExecutionRequestDelegate = MoveTemp(InDelegate);
}

bool UBattleSkillExecution::RequestOtherSkill(UMuksiBattleCardDataAsset* NewSkill, FSimpleDelegate OnCompleted)
{
	if (bEndRequested)
		return false;

	if (!IsValid(NewSkill))
		return false;

	if (!OtherSkillExecutionRequestDelegate.IsBound())
		return false;

	return OtherSkillExecutionRequestDelegate.Execute(
		this,
		NewSkill,
		MoveTemp(OnCompleted)
	);
}

int32 UBattleSkillExecution::CalculateInitialDamage() const
{
	if (!IsValid(ExecutionContext.Card.Get()))
	{
		return 0;
	}

	return ExecutionContext.Card->DefaultDamage;
}
