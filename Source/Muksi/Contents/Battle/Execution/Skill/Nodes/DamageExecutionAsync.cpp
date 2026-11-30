#include "DamageExecutionAsync.h"

#include "../BattleSkillExecution.h"
#include "Muksi/Contents/Battle/Character/BattleCharacterBase.h"
#include "Muksi/Contents/Battle/Execution/Executions/Damage/DamageExecution.h"

UDamageExecutionAsync* UDamageExecutionAsync::ExecuteDamage(
	UBattleSkillExecution* SkillExecution,
	const FDamageExecutionData& DamageData,
	EBattleExecutionScope ExecutionScope)
{
	UDamageExecutionAsync* AsyncNode =
		NewObject<UDamageExecutionAsync>();

	AsyncNode->CachedSkillExecution = SkillExecution;

	AsyncNode->CachedEntry.ExecutionClass =
		UDamageExecution::StaticClass();

	AsyncNode->CachedEntry.ExecutionScope =
		ExecutionScope;

	AsyncNode->CachedEntry.ExecutionData
		.InitializeAs<FDamageExecutionData>(DamageData);

	if (IsValid(SkillExecution))
	{
		const FBattleExecutionContext& Context =
			SkillExecution->GetExecutionContext();

		if (IsValid(Context.Attacker.Get()))
		{
			AsyncNode->RegisterWithGameInstance(
				Context.Attacker.Get()
			);
		}
	}

	return AsyncNode;
}

void UDamageExecutionAsync::Activate()
{
	if (!IsValid(CachedSkillExecution.Get()))
	{
		FinishNode(false);
		return;
	}

	const bool bRequested =
		CachedSkillExecution->RequestExecution(
			CachedEntry,
			FSimpleDelegate::CreateUObject(
				this,
				&UDamageExecutionAsync::HandleExecutionFinished
			)
		);

	if (!bRequested)
	{
		FinishNode(false);
	}
}

void UDamageExecutionAsync::HandleExecutionFinished()
{
	FinishNode(true);
}

void UDamageExecutionAsync::FinishNode(bool bSuccess)
{
	if (bFinished)
		return;

	bFinished = true;

	if (bSuccess)
	{
		Completed.Broadcast();
	}
	else
	{
		Failed.Broadcast();
	}

	CachedSkillExecution = nullptr;

	SetReadyToDestroy();
}