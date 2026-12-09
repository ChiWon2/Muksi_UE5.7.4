#pragma once
#include "CoreMinimal.h"
#include "Muksi/Contents/Battle/Targeting/Selection/TargetSelectionData.h"

#include "LinearTileSelectionData.generated.h"
// 선택 방향
UENUM(BlueprintType)
enum class ELinearTargetDirection : uint8
{
	Forward,
	Backward,
	Both
};

// 사거리 선택 방식
UENUM(BlueprintType)
enum class ELinearTargetActionMode : uint8
{
	// 고정 사거리
	Stationary UMETA(DisplayName = "Fixed Range"),

	// 최대 사거리 이내에서 위치 선택
	MoveToTarget UMETA(DisplayName = "Selectable Range")
};

// 1차원 타일 선택 규칙 데이터
USTRUCT(BlueprintType)
struct FLinearTileSelectionData: public FTargetSelectionData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Linear Targeting")
	ELinearTargetDirection Direction = ELinearTargetDirection::Forward;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Linear Targeting")
	ELinearTargetActionMode ActionMode = ELinearTargetActionMode::Stationary;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Linear Targeting", meta = (ClampMin = "0"))
	int32 MaxRange = 3;
};
