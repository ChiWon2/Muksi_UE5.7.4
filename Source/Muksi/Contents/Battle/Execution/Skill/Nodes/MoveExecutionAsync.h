// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintAsyncActionBase.h"
#include "Muksi/Contents/Battle/Execution/Data/BattleExecutionTypes.h"
#include "UObject/Object.h"
#include "MoveExecutionAsync.generated.h"

struct FMoveExecutionData;
class UBattleSkillExecution;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FMoveExecutionAsyncEvent);

/**
 * 
 */
UCLASS()
class MUKSI_API UMoveExecutionAsync : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()
public:
	UPROPERTY(BlueprintAssignable)
	FMoveExecutionAsyncEvent Completed;

	UPROPERTY(BlueprintAssignable)
	FMoveExecutionAsyncEvent Failed;

public:
	UFUNCTION(
		BlueprintCallable,
		Category = "Skill Execution|Movement",
		meta = (
			BlueprintInternalUseOnly = "true",
			DisplayName = "Move Execution",
			DefaultToSelf = "SkillExecution",
			HidePin = "SkillExecution"
		)
	)
	static UMoveExecutionAsync* ExecuteMove(
		UBattleSkillExecution* SkillExecution,
		const FMoveExecutionData& MoveData,
		EBattleExecutionScope ExecutionScope =
			EBattleExecutionScope::Both
	);

	virtual void Activate() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UBattleSkillExecution> CachedSkillExecution;

	UPROPERTY(Transient)
	FBattleExecutionEntry CachedEntry;

	bool bFinished = false;

private:
	void HandleExecutionFinished();

	void FinishNode(bool bSuccess);
};
