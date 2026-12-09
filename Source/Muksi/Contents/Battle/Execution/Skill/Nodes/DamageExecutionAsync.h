// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintAsyncActionBase.h"
#include "Muksi/Contents/Battle/Execution/Executions/Damage/DamageExecutionData.h"
#include "DamageExecutionAsync.generated.h"

class UBattleSkillExecution;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDamageExecutionAsyncEvent);

UCLASS()
class MUKSI_API UDamageExecutionAsync
	: public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable)
	FDamageExecutionAsyncEvent Completed;

	UPROPERTY(BlueprintAssignable)
	FDamageExecutionAsyncEvent Failed;

public:
	UFUNCTION(
		BlueprintCallable,
		Category = "Skill Execution|Combat",
		meta = (
			BlueprintInternalUseOnly = "true",
			DisplayName = "Damage Execution",
			DefaultToSelf = "SkillExecution",
			HidePin = "SkillExecution"
		)
	)
	static UDamageExecutionAsync* ExecuteDamage(
		UBattleSkillExecution* SkillExecution,
		const FDamageExecutionData& DamageData,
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
