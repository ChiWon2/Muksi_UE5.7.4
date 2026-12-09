// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Muksi/Contents/Battle/Execution/Data/BattleExecutionContext.h"
#include "Muksi/Contents/Battle/Execution/Core/BattleExecution.h"
#include "BattleSkillExecution.generated.h"

class UBattleSkillExecution;
class ABattleCharacterBase;
class UMuksiStatusEffect;
class UAnimMontage;

UENUM(BlueprintType)
enum class ESkillHitCheckResult : uint8
{
	Hit,
	Miss
};

/**
 * 
 */
DECLARE_DELEGATE_RetVal_ThreeParams(
	bool,
	FRequestSkillExecutionEntries,
	UBattleSkillExecution*,
	const TArray<FBattleExecutionEntry>&,
	FSimpleDelegate
);

DECLARE_DELEGATE_RetVal_ThreeParams(
	bool,
	FRequestOtherSkillExecution,
	UBattleSkillExecution*,
	UMuksiBattleCardDataAsset*,
	FSimpleDelegate
);


DECLARE_DELEGATE_OneParam(
	FSkillExecutionPhaseFinished,
	UBattleSkillExecution*
);

DECLARE_DELEGATE_RetVal_OneParam(
	bool,
	FSkillExecutionEndRequested,
	UBattleSkillExecution*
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
	const TArray<TSoftObjectPtr<UAnimMontage>>& GetPreloadMontages() const
	{
		return PreloadMontages;
	}
	
#if WITH_EDITOR
	void SetPreloadMontages(
		const TArray<TSoftObjectPtr<UAnimMontage>>& InMontages)
	{
		PreloadMontages = InMontages;
	}
#endif
	
	ABattleCharacterBase* ResolveTarget(ESkillExecutionTarget TargetPolicy) const;
	
	void SetExecutionRequestDelegate(FRequestSkillExecutionEntries InDelegate);
	bool RequestExecution(const FBattleExecutionEntry& Entry,FSimpleDelegate OnFinished);
	
	void SetPhaseFinishedDelegate(FSkillExecutionPhaseFinished InDelegate);
	void SetEndRequestedDelegate(FSkillExecutionEndRequested InDelegate);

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

	UFUNCTION(BlueprintCallable, Category = "Skill Execution|Combat", meta = (DisplayName = "Hit Check Execution", ExpandEnumAsExecs = "Result"))
	void HitCheckExecution(ESkillExecutionTarget TargetPolicy, ESkillHitCheckResult& Result);
	
	UFUNCTION(BlueprintCallable, Category = "Skill Execution", meta = (DisplayName = "Finish Skill Phase"))
	void FinishSkillPhase();
	
	UFUNCTION(BlueprintCallable, Category = "Skill Execution", meta = (DisplayName = "End Skill Execution"))
	void EndSkillExecution();
	
	UFUNCTION(BlueprintPure, Category = "Skill Execution|Damage", meta = (DisplayName = "Get Damage Value Execution"))
	int32 GetDamageValueExecution() const;
	
	UFUNCTION(BlueprintCallable, Category = "Skill Execution|Damage", meta = (DisplayName = "Set Damage Value Execution"))
	void SetDamageValueExecution(int32 Value);
	
	UFUNCTION(BlueprintPure, Category = "Skill Execution|Status Effect", meta = (DisplayName = "Get Status Effect Execution", ReturnDisplayName = "Stack Count"))
	int32 GetStatusEffectExecution(ESkillExecutionTarget TargetPolicy, FName EffectID) const;
	UFUNCTION(BlueprintCallable, Category = "Skill Execution|Status Effect", meta = (DisplayName = "Set Status Effect Execution"))
	void SetStatusEffectExecution(ESkillExecutionTarget TargetPolicy, FName EffectID, int32 StackCount);
	
	//스킬 종료
	void SetOtherSkillExecutionRequestDelegate(FRequestOtherSkillExecution InDelegate);
	bool RequestOtherSkill(UMuksiBattleCardDataAsset* NewSkill, FSimpleDelegate OnCompleted);
	
protected:
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Skill Execution")
	FBattleExecutionContext ExecutionContext;
	
	// Blueprint에서 사용하는 Montage의 자동 수집 결과
	UPROPERTY(VisibleDefaultsOnly, Category = "Skill Execution|Preload")
	TArray<TSoftObjectPtr<UAnimMontage>> PreloadMontages;
	
private:
	int32 CalculateInitialDamage() const;
	
	int32 DamageValue = 0;
	
	FRequestSkillExecutionEntries ExecutionRequestDelegate;
	FSkillExecutionPhaseFinished PhaseFinishedDelegate;
	
	FSkillExecutionEndRequested EndRequestedDelegate;
	
	FRequestOtherSkillExecution OtherSkillExecutionRequestDelegate;
	bool bEndRequested = false;
};
