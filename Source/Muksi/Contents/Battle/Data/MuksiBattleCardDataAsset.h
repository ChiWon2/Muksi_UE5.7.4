// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "MuksiBattleCardDisplayData.h"
#include "Muksi/Public/MuksiTypes/MuksiWeaponTypes.h"

#include "MuksiBattleCardType.h"
#include "Muksi/Contents/Battle/Execution/Data/BattleExecutionTypes.h"
#include "Muksi/Contents/Battle/Targeting/CardData/TargetingCardData.h"
#include "Muksi/Contents/Battle/Targeting/CardData/LinearTargetingData.h"

#include "MuksiBattleCardDataAsset.generated.h"

class UTexture2D;
class UPanicStrategyBase;
class UBattleActionRuntimeModifier;
class UBattleSkillExecution;

UCLASS(PrioritizeCategories = ("CardData", "Battle"))
class MUKSI_API UMuksiBattleCardDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UMuksiBattleCardDataAsset();

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
	void SyncExecutionDataTypes();
	void SyncTargetingDataTypes();
#endif

public:
	// 카드 내부 식별용 이름.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, AssetRegistrySearchable, Category = "CardData")
	FName CardID = NAME_None;

	// 카드 표시 이름.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, AssetRegistrySearchable, Category = "CardData")
	FText CardName;
	
	// 카드 설명.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, AssetRegistrySearchable, Category = "CardData", meta = (MultiLine = true))
	FText CardDescription;

	// 카드 이미지.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CardData")
	TObjectPtr<UTexture2D> CardTexture = nullptr;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CardData")
	TObjectPtr<UTexture2D> CardIcon = nullptr;

	// 카드 행동 순서 결정에 사용하는 속도.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CardData")
	int Cost = 0;

	// 카드 행동 순서 결정에 사용하는 속도.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CardData")
	float CardSpeed = 1.0f;

	// 카드 행동 순서 결정에 사용하는 속도.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CardData")
	int Cooldown = 0;

	UPROPERTY(EditAnywhere,BlueprintReadOnly,Category = "CardData")
	FBattleCardTypeInfoData CardTypeInfo;
	
	// 스킬의 공격력 보정에 사용할 무기 타입
	UPROPERTY(EditAnywhere, BlueprintReadOnly, AssetRegistrySearchable, Category = "CardData|Combat")
	EMuksiWeaponTypes WeaponType = EMuksiWeaponTypes::None;
	
	// 스킬 자체의 기본 대미지
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CardData|Combat", meta = (ClampMin = "0"))
	int32 DefaultDamage = 0;

	//카드 발동 효과 묘사
public:
	//카드 발동 효과 정보 <- 여기에 다 적힐 예정
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CardData|DisplayData")
	TArray<FCardEffectDisplayData> EffectDisplayData;
	
	// 스킬의 Blueprint Execution 클래스
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle|Execution")
	TSubclassOf<UBattleSkillExecution> SkillExecutionClass;

	// 카드 시작 시 순서대로 실행할 Main BattleExecutionEntry 목록.
	UPROPERTY(BlueprintReadOnly, Category = "Battle|Execution")
	TArray<FBattleExecutionEntry> MainExecutionEntries;

	// Montage NotifyKey와 해당 시점에 실행할 ExecutionEntries를 연결한다.
	UPROPERTY(BlueprintReadOnly, Category = "Battle|Execution")
	TArray<FBattleExecutionNotify> ExecutionNotifies;

	// BattleAction 실행 직전에 카드 고유의 런타임 Execution 구성을 편집한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle|Execution")
	TSubclassOf<UBattleActionRuntimeModifier> RuntimeModifierClass;
	
	//새로운 1차원 Targeting 설정.
	//스킬 제작자는 이 데이터만 설정한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle|Targeting", meta = (ShowOnlyInnerProperties))
	FLinearTargetingData LinearTargeting;


	//기존 Targeting 데이터
	//Details 패널에서는 안보임
	UPROPERTY(BlueprintReadOnly, Category = "Battle|Targeting|Legacy")
	FTargetingCardData TargetingData;
	
	
	/*// Selection / Resolve / Presentation으로 구성되는 카드 Targeting 설정.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle|Targeting", meta = (DisplayName = "Targeting"))
	FTargetingCardData TargetingData;*/

	// 기만 카드는 자신의 CardData / Targeting / Execution을 표시 정보로 사용하고, 실제 전투에서는 DeceivedCard의 Execution을 사용한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle|Deceive")
	bool bIsDeceiveCard = false;
	
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle|Deceive", meta = (EditCondition = "bIsDeceiveCard"))
	TObjectPtr<UMuksiBattleCardDataAsset> DeceivedCard = nullptr;

	UFUNCTION(BlueprintPure, Category = "Battle|Deceive")
	UMuksiBattleCardDataAsset* GetDeceivedCard() const;
	
	// 전투 중 강화 또는 변형되어 사용될 수 있는 스킬
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle|Preload")
	TArray<TObjectPtr<UMuksiBattleCardDataAsset>> PreloadRelatedCards;

	
public:
	// 패닉 상황에서 이 카드를 자동으로 사용할 때의 좌표 선택 방식.
	// Targeting Step이 없는 카드는 설정하지 않아도 된다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle Card|Panic")
	TSubclassOf<UPanicStrategyBase> PanicStrategyClass;

	
	
};