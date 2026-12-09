#pragma once

#include "CoreMinimal.h"

#include "Muksi/Contents/Battle/Targeting/Selection/Linear/LinearTileSelectionData.h"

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

	// 사거리 선택 방식
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Targeting",
		meta = (
			DisplayName = "Range Mode",
			EditCondition = "TargetingType == EBattleTargetingType::Linear",
			EditConditionHides
		))
	ELinearTargetActionMode ActionMode = ELinearTargetActionMode::Stationary;

	// 최대 사거리
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Targeting",
		meta = (
			DisplayName = "Max Range",
			EditCondition = "TargetingType == EBattleTargetingType::Linear",
			EditConditionHides,
			ClampMin = "0",
			UIMin = "0"
		))
	int32 MaxRange = 1;
	
};
