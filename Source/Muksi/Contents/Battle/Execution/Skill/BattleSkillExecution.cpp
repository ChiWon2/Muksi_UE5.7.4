#include "BattleSkillExecution.h"

void UBattleSkillExecution::Initialize(
	const FBattleExecutionContext& InContext)
{
	ExecutionContext = InContext;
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
		Entries,
		MoveTemp(OnFinished)
	);
}