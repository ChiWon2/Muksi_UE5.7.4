// Fill out your copyright notice in the Description page of Project Settings.


#include "Muksi/Contents/Battle/Execution/Skill/Nodes/MoveExecutionAsync.h"

#include "Muksi/Contents/Battle/Character/BattleCharacterBase.h"
#include "Muksi/Contents/Battle/Execution/Data/BattleExecutionContext.h"
#include "Muksi/Contents/Battle/Execution/Executions/Move/MoveExecution.h"
#include "Muksi/Contents/Battle/Execution/Skill/BattleSkillExecution.h"

UMoveExecutionAsync* UMoveExecutionAsync::ExecuteMove(UBattleSkillExecution* SkillExecution,
                                                      const FMoveExecutionData& MoveData, EBattleExecutionScope ExecutionScope)
{
	UMoveExecutionAsync* AsyncNode =
		NewObject<UMoveExecutionAsync>();

	AsyncNode->CachedSkillExecution = SkillExecution;

	AsyncNode->CachedEntry.ExecutionClass =
		UMoveExecution::StaticClass();

	AsyncNode->CachedEntry.ExecutionScope =
		ExecutionScope;

	AsyncNode->CachedEntry.ExecutionData
		.InitializeAs<FMoveExecutionData>(MoveData);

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

void UMoveExecutionAsync::Activate()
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
				&UMoveExecutionAsync::HandleExecutionFinished
			)
		);

	if (!bRequested)
	{
		FinishNode(false);
	}
}

void UMoveExecutionAsync::HandleExecutionFinished()
{
	FinishNode(true);
}

void UMoveExecutionAsync::FinishNode(bool bSuccess)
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
