#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintAsyncActionBase.h"
#include "PlaySkillMontageAsync.generated.h"

class UBattleSkillExecution;
class UAnimMontage;
class ABattleCharacterBase;
class UMuksiBattleAnimationComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
	FSkillMontageEvent,
	FName, NotifyKey,
	ABattleCharacterBase*, NotifySource,
	FName, SourceAnimKey
);

UCLASS()
class MUKSI_API UPlaySkillMontageAsync
	: public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable)
	FSkillMontageEvent Completed;

	UPROPERTY(BlueprintAssignable)
	FSkillMontageEvent Interrupted;

	UPROPERTY(BlueprintAssignable)
	FSkillMontageEvent OnNotify;

public:
	UFUNCTION(
		BlueprintCallable,
		Category = "Skill Execution|Animation",
		meta = (
			BlueprintInternalUseOnly = "true",
			DisplayName = "Play Skill Montage",
			DefaultToSelf = "SkillExecution",
			HidePin = "SkillExecution"
		)
	)
	static UPlaySkillMontageAsync* PlaySkillMontage(
		UBattleSkillExecution* SkillExecution,
		TSoftObjectPtr<UAnimMontage> Montage,
		float PlayRate = 1.0f
	);

	virtual void Activate() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UBattleSkillExecution> CachedSkillExecution;

	UPROPERTY(Transient)
	TSoftObjectPtr<UAnimMontage> CachedMontage;

	UPROPERTY(Transient)
	TObjectPtr<UMuksiBattleAnimationComponent> AnimationComponent;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> PlayingMontage;

	float CachedPlayRate = 1.0f;

	FName CachedSourceAnimKey = NAME_None;

	bool bFinished = false;

private:
	UFUNCTION()
	void HandleMontageFinished(
		UAnimMontage* Montage,
		bool bInterrupted
	);
	UFUNCTION()
	void HandleAnimationNotify(
		ABattleCharacterBase* NotifySource,
		FName NotifyKey,
		FName SourceAnimKey
	);

	void FinishMontage(bool bInterrupted);
};