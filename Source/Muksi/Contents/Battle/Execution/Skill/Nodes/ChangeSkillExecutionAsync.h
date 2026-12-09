#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintAsyncActionBase.h"
#include "ChangeSkillExecutionAsync.generated.h"

class UBattleSkillExecution;
class UMuksiBattleCardDataAsset;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(
	FChangeSkillExecutionAsyncEvent
);

UCLASS()
class MUKSI_API UChangeSkillExecutionAsync
	: public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable)
	FChangeSkillExecutionAsyncEvent Completed;

	UPROPERTY(BlueprintAssignable)
	FChangeSkillExecutionAsyncEvent Failed;

public:
	UFUNCTION(
		BlueprintCallable,
		Category = "Skill Execution",
		meta = (
			BlueprintInternalUseOnly = "true",
			DisplayName = "Change Skill Execution",
			DefaultToSelf = "SkillExecution",
			HidePin = "SkillExecution"
		)
	)
	static UChangeSkillExecutionAsync* ChangeSkill(
		UBattleSkillExecution* SkillExecution,
		UMuksiBattleCardDataAsset* NewSkill
	);

	virtual void Activate() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UBattleSkillExecution> CachedSkillExecution;

	UPROPERTY(Transient)
	TObjectPtr<UMuksiBattleCardDataAsset> CachedNewSkill;

	bool bFinished = false;

private:
	void HandleSkillExecutionFinished();

	void FinishNode(bool bSuccess);
};