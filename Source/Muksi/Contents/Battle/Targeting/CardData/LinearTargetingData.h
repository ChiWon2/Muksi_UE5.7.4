#pragma once

#include "CoreMinimal.h"

#include "Muksi/Contents/Battle/Targeting/Selection/Linear/LinearTileSelectionData.h"
#include "Muksi/Contents/Battle/Execution/Executions/Move/MoveExecutionData.h"

#include "LinearTargetingData.generated.h"

// Targeting 이동 유형
UENUM(BlueprintType)
enum class EBattleTargetingType : uint8
{
	Linear UMETA(DisplayName = "Linear"),
	Sidestep UMETA(DisplayName = "Sidestep")
};

UENUM(BlueprintType)
enum class EBattleSidestepDirection : uint8
{
	None UMETA(DisplayName = "None"),
	Left UMETA(DisplayName = "Left"),
	Right UMETA(DisplayName = "Right")
};

USTRUCT(BlueprintType)
struct FLinearTargetingData
{
	GENERATED_BODY()

	// 직선 이동 또는 횡이동
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Targeting", meta = (DisplayName = "Targeting Type"))
	EBattleTargetingType TargetingType = EBattleTargetingType::Linear;

	// 공격 또는 이동 방향
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Targeting",
		meta = (
			DisplayName = "Direction",
			EditCondition = "TargetingType == EBattleTargetingType::Linear",
			EditConditionHides
		))
	ELinearTargetDirection Direction = ELinearTargetDirection::Forward;

	// 고정 범위 / 목적지 선택
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Targeting",
		meta = (
			DisplayName = "Action Mode",
			EditCondition = "TargetingType == EBattleTargetingType::Linear",
			EditConditionHides
		))
	ELinearTargetActionMode ActionMode = ELinearTargetActionMode::Stationary;

	// 이동 중 다른 캐릭터와 만났을 때 처리
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Targeting",
		meta = (
			DisplayName = "Encounter Policy",
			EditCondition = "TargetingType == EBattleTargetingType::Linear && ActionMode == ELinearTargetActionMode::MoveToTarget",
			EditConditionHides
		))
	EMuksiBattleMoveEncounterPolicy EncounterPolicy = EMuksiBattleMoveEncounterPolicy::StopBefore;

	// 최대 사거리
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Targeting",
		meta = (
			DisplayName = "Max Range",
			EditCondition = "TargetingType == EBattleTargetingType::Linear",
			EditConditionHides,
			ClampMin = "1",
			UIMin = "1"
		))
	int32 MaxRange = 1;
	
};
