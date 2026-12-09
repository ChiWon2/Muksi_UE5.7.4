// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "MuksiSkillDatabase.generated.h"

/**
 * 
 */
class UMuksiBattleCardDataAsset;

UCLASS(BlueprintType)
class MUKSI_API UMuksiSkillDatabase : public UDataAsset
{
	GENERATED_BODY()
	
public:
	// ID를 이용해서 스킬 DataAsset 조회
	UFUNCTION(BlueprintPure, Category = "Skill Database")
	UMuksiBattleCardDataAsset* FindSkillData(FName SkillID) const;

	// 해당 스킬이 등록되어 있는지 확인
	UFUNCTION(BlueprintPure, Category = "Skill Database")
	bool ContainsSkill(FName SkillID) const;

	// 등록된 전체 스킬 반환
	UFUNCTION(BlueprintCallable, Category = "Skill Database")
	TArray<UMuksiBattleCardDataAsset*> GetAllSkills() const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

private:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Skill Database", meta = (AllowPrivateAccess = "true"))
	TMap<FName, TObjectPtr<UMuksiBattleCardDataAsset>> SkillDataMap;
};
