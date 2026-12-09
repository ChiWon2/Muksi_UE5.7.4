// Fill out your copyright notice in the Description page of Project Settings.


#include "Muksi/Contents/Battle/Targeting/Selection/Linear/LinearTileSelection.h"

#include "LinearTileSelectionData.h"
#include "Muksi/Contents/Battle/Grid/BattleGridManager.h"
#include "Muksi/Contents/Battle/Character/BattleCharacterBase.h"

namespace
{
	bool TryGetOpponentCoord(
		const ABattleGridManager* GridManager,
		const ABattleCharacterBase* SourceCharacter,
		EBattleSimulationWorldType WorldType,
		FHexOffsetCoord& OutOpponentCoord
	)
	{
		OutOpponentCoord = FHexOffsetCoord::Invalid();

		if (!IsValid(GridManager) ||
			!IsValid(SourceCharacter))
		{
			return false;
		}

		const FHexOffsetCoord SourceCoord =
			SourceCharacter->GetCharacterCoord();

		// 현재 1대1 전투를 기준으로 상대 캐릭터 탐색
		for (const FBattleGridCell& Cell :
			GridManager->GetGridCells(WorldType))
		{
			if (!Cell.bOccupied ||
				Cell.GridCoord == SourceCoord)
			{
				continue;
			}

			const ABattleCharacterBase* Character =
				Cast<ABattleCharacterBase>(
					Cell.OccupyingActor.Get()
				);

			if (!IsValid(Character))
			{
				continue;
			}

			OutOpponentCoord = Cell.GridCoord;
			return true;
		}

		return false;
	}
}

bool ULinearTileSelection::EvaluateCandidate(ABattleGridManager* GridManager, const FHexOffsetCoord& OriginCoord,
                                             const FHexOffsetCoord& CandidateCoord, const FInstancedStruct& SelectionData, FTargetingStep& OutStep) const
{
	InitializeStep(OriginCoord, OutStep);

	if (!GridManager ||
		!GridManager->IsValidCoord(OriginCoord) ||
		!GridManager->IsValidCoord(CandidateCoord) ||
		!IsRuleDataValid(SelectionData))
	{
		return false;
	}

	const FLinearTileSelectionData* Data = SelectionData.GetPtr<FLinearTileSelectionData>();

	if (!Data)
	{
		return false;
	}

	// 방향 및 사거리 판정은 다음 단계에서 구현
	return false;
}

void ULinearTileSelection::CollectCandidateCoords(ABattleGridManager* GridManager, const FHexOffsetCoord& OriginCoord,
	const FInstancedStruct& SelectionData, TArray<FHexOffsetCoord>& OutCoords) const
{
	OutCoords.Reset();

	TARGET_SELECTION_VALIDATE_COMMON_OR_RETURN(
		GridManager,
		OriginCoord,
		SelectionData
	);

}

bool ULinearTileSelection::EvaluateCandidateWithContext(ABattleGridManager* GridManager,
	const ABattleCharacterBase* SourceCharacter, EBattleSimulationWorldType WorldType,
	const FHexOffsetCoord& OriginCoord, const FHexOffsetCoord& CandidateCoord, const FInstancedStruct& SelectionData,
	FTargetingStep& OutStep) const
{
	InitializeStep(OriginCoord, OutStep);

    if (!IsValid(GridManager) ||
        !IsValid(SourceCharacter) ||
        !IsRuleDataValid(SelectionData) ||
        !GridManager->IsValidCoord(OriginCoord) ||
        !GridManager->IsValidCoord(CandidateCoord))
    {
        return false;
    }

    const FLinearTileSelectionData* Data =
        SelectionData.GetPtr<FLinearTileSelectionData>();

    if (!Data || Data->MaxRange < 1)
    {
        return false;
    }

    // 이번에는 MoveToTarget만 처리
    if (Data->ActionMode !=
        ELinearTargetActionMode::MoveToTarget)
    {
        return false;
    }

    // 일자형 그리드만 허용
    if (GridManager->GetGridHeight() != 1 ||
        OriginCoord.Y != CandidateCoord.Y)
    {
        return false;
    }

    // 1. 거리 확인
    const int32 DeltaX =
        CandidateCoord.X - OriginCoord.X;

    const int32 Distance = FMath::Abs(DeltaX);

    if (Distance == 0 || Distance > Data->MaxRange)
    {
        return false;
    }

    // 2. 상대방 위치 확인
    FHexOffsetCoord OpponentCoord;

    if (!TryGetOpponentCoord(
        GridManager,
        SourceCharacter,
        WorldType,
        OpponentCoord))
    {
        return false;
    }

    const int32 OpponentDeltaX =
        OpponentCoord.X - OriginCoord.X;

    if (OpponentDeltaX == 0)
    {
        return false;
    }

    // 3. 전방 방향 계산
    const int32 ForwardSign =
        OpponentDeltaX > 0 ? 1 : -1;

    const int32 CandidateSign =
        DeltaX > 0 ? 1 : -1;

    const bool bIsForward =
        CandidateSign == ForwardSign;

    // 4. 방향 필터
    switch (Data->Direction)
    {
    case ELinearTargetDirection::Forward:
        if (!bIsForward)
        {
            return false;
        }
        break;

    case ELinearTargetDirection::Backward:
        if (bIsForward)
        {
            return false;
        }
        break;

    case ELinearTargetDirection::Both:
        break;

    default:
        return false;
    }

    // 5. 이동 목적지 점유 확인
    const FBattleGridCell* Cell =
        GridManager->GetCellByCoord(
            WorldType,
            CandidateCoord
        );

    if (!Cell ||
        !Cell->bWalkable ||
        Cell->bOccupied)
    {
        return false;
    }

    // 6. 선택 결과 저장
    OutStep.TargetCoord = CandidateCoord;

    return true;
}

void ULinearTileSelection::CollectCandidateCoordsWithContext(ABattleGridManager* GridManager,
	const ABattleCharacterBase* SourceCharacter, EBattleSimulationWorldType WorldType,
	const FHexOffsetCoord& OriginCoord, const FInstancedStruct& SelectionData, TArray<FHexOffsetCoord>& OutCoords) const
{
	OutCoords.Reset();

	if (!IsValid(GridManager) ||
		!IsValid(SourceCharacter) ||
		!IsRuleDataValid(SelectionData))
	{
		return;
	}

	// 1차원 그리드의 모든 타일 검사
	for (int32 X = 0;
		 X < GridManager->GetGridWidth();
		 ++X)
	{
		const FHexOffsetCoord CandidateCoord(X, 0);

		FTargetingStep TestStep;

		if (EvaluateCandidateWithContext(
			GridManager,
			SourceCharacter,
			WorldType,
			OriginCoord,
			CandidateCoord,
			SelectionData,
			TestStep))
		{
			OutCoords.Add(CandidateCoord);
		}
	}
}

const UScriptStruct* ULinearTileSelection::GetRuleDataStruct() const
{
	return FLinearTileSelectionData::StaticStruct();
}


