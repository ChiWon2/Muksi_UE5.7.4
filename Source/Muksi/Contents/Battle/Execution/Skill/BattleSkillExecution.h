// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Muksi/Contents/Battle/Execution/Data/BattleExecutionContext.h"
#include "Muksi/Contents/Battle/Execution/Core/BattleExecution.h"
#include "BattleSkillExecution.generated.h"

class ABattleCharacterBase;
/**
 * 
 */
DECLARE_DELEGATE_RetVal_TwoParams(
	bool,
	FRequestSkillExecutionEntries,
	const TArray<FBattleExecutionEntry>&,
	FSimpleDelegate
);

UCLASS(Abstract, Blueprintable, BlueprintType)
class MUKSI_API UBattleSkillExecution : public UObject
{
	GENERATED_BODY()
public:
	void Initialize(const FBattleExecutionContext& InContext);

	const FBattleExecutionContext& GetExecutionContext() const
	{
		return ExecutionContext;
	}
	
	void SetExecutionRequestDelegate(FRequestSkillExecutionEntries InDelegate);
	bool RequestExecution(const FBattleExecutionEntry& Entry,FSimpleDelegate OnFinished);
	
public:
	// 공격 애니메이션 실행 전
	UFUNCTION(BlueprintImplementableEvent, Category = "Skill Execution")
	void OnSkillStart();

	// 공격 애니메이션 실행 단계
	UFUNCTION(BlueprintImplementableEvent, Category = "Skill Execution")
	void OnSkillAnimation();

	// 공격 애니메이션 종료 후
	UFUNCTION(BlueprintImplementableEvent, Category = "Skill Execution")
	void OnSkillEnd();

protected:
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Skill Execution")
	FBattleExecutionContext ExecutionContext;
private:
	FRequestSkillExecutionEntries ExecutionRequestDelegate;
};
