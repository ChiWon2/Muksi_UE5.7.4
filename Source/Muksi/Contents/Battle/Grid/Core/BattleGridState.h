#pragma once

#include "CoreMinimal.h"
#include "Muksi/Contents/Battle/Grid/Core/BattleGridCell.h"
#include "BattleGridState.generated.h"

USTRUCT(BlueprintType)
struct MUKSI_API FBattleLinearIndexRange
{
	GENERATED_BODY()

	// 전투축의 최소 인덱스
	UPROPERTY()
	int32 MinAxisIndex = 0;

	// 전투축의 최대 인덱스
	UPROPERTY()
	int32 MaxAxisIndex = -1;

	bool IsValid() const
	{
		return MinAxisIndex <= MaxAxisIndex;
	}

	// 그리드 칸 개수
	int32 GetCellCount() const
	{
		return IsValid()
			? MaxAxisIndex - MinAxisIndex + 1
			: 0;
	}

	// 전투축 인덱스 -> 기존 그리드 좌표
	bool TryToGridCoord(
		int32 AxisIndex,
		FHexOffsetCoord& OutCoord
	) const
	{
		OutCoord = FHexOffsetCoord::Invalid();

		if (!IsValid() ||
			AxisIndex < MinAxisIndex ||
			AxisIndex > MaxAxisIndex)
		{
			return false;
		}

		OutCoord = FHexOffsetCoord(
			AxisIndex - MinAxisIndex,
			0
		);

		return true;
	}

	// 기존 그리드 좌표 -> 전투축 인덱스
	bool TryToAxisIndex(
		const FHexOffsetCoord& Coord,
		int32& OutAxisIndex
	) const
	{
		if (!IsValid() ||
			Coord.Y != 0 ||
			Coord.X < 0 ||
			Coord.X >= GetCellCount())
		{
			return false;
		}

		OutAxisIndex = MinAxisIndex + Coord.X;
		return true;
	}
};

USTRUCT(BlueprintType)
struct MUKSI_API FBattleGridState
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FBattleGridCell> Cells;
	
	// 전투축의 월드 위치와 회전
	UPROPERTY()
	FTransform AxisTransform = FTransform::Identity;
	
	// 일자형 그리드의 유효 범위
	UPROPERTY()
	FBattleLinearIndexRange LinearIndexRange;
};
