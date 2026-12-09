#include "Muksi/Contents/Battle/Targeting/Pattern/Straight/StraightPattern.h"

#include "Muksi/Contents/Battle/Character/BattleCharacterBase.h"
#include "Muksi/Contents/Battle/Grid/BattleGridManager.h"
#include "Muksi/Contents/Battle/Hex/HexGridMath.h"
#include "Muksi/Contents/Battle/Targeting/Pattern/Straight/StraightPatternData.h"

void UStraightPattern::ApplyPattern(
    ABattleGridManager* GridManager,
    EBattleSimulationWorldType WorldType,
    const FInstancedStruct& PatternData,
    const FHexOffsetCoord& OriginCoord,
    const FHexOffsetCoord& TargetCoord,
    int32 Direction,
    TArray<FTargetingGroup>& OutGroups) const
{
	AREA_PATTERN_VALIDATE_COMMON_OR_RETURN(
        GridManager,
        PatternData
    );

    const FStraightPatternData* StraightData =
        PatternData.GetPtr<FStraightPatternData>();

    if (!StraightData ||
        !GridManager->IsValidCoord(OriginCoord))
    {
        return;
    }

    // ==========================================
    // 1차원 그리드
    // ==========================================
    if (GridManager->GetGridHeight() == 1)
    {
        if (!GridManager->IsValidCoord(TargetCoord) ||
            OriginCoord.Y != TargetCoord.Y ||
            OriginCoord == TargetCoord)
        {
            return;
        }

        // 선택한 지점이 어느 방향인지 계산
        const int32 StepX =
            TargetCoord.X > OriginCoord.X ? 1 : -1;

        const int32 Distance =
            FMath::Abs(TargetCoord.X - OriginCoord.X);

        FTargetingGroup& Group =
            OutGroups.AddDefaulted_GetRef();

        Group.PathRange = Distance;

        // 시작 칸은 제외하고 목표 지점까지 탐색
        for (int32 Step = 1; Step <= Distance; ++Step)
        {
            const FHexOffsetCoord CurrentCoord(
                OriginCoord.X + StepX * Step,
                OriginCoord.Y
            );

            if (!GridManager->IsValidCoord(CurrentCoord))
            {
                break;
            }

            // 지나가는 타일 저장
            AddPathCoord(
                Group.PathCoords,
                CurrentCoord
            );

            const FBattleGridCell* Cell =
                GridManager->GetCellByCoord(
                    WorldType,
                    CurrentCoord
                );

            if (!Cell || !Cell->OccupyingActor)
            {
                continue;
            }

            // 기존 StraightPattern 정책 유지:
            // 처음 만난 캐릭터를 효과 대상으로 지정
            if (!Cast<ABattleCharacterBase>(
                Cell->OccupyingActor.Get()))
            {
                continue;
            }

            
            if (Group.AffectedCoords.IsEmpty())
            {
                AddAffectedCoord(
                    Group.AffectedCoords,
                    CurrentCoord
                );
            }
        }

        return;
    }

    // ==========================================
    // 기존 헥사 그리드
    // ==========================================
    if (Direction == INDEX_NONE ||
        StraightData->Range <= 0)
    {
        return;
    }

    FTargetingGroup& Group =
        OutGroups.AddDefaulted_GetRef();

    Group.PathRange = StraightData->Range;

    const FHexCubeCoord HexDirection =
        FHexGridMath::GetCubeDirection(Direction);

    FHexCubeCoord CurrentCube =
        FHexGridMath::OffsetToCube(OriginCoord);

    for (int32 Distance = 1;
         Distance <= StraightData->Range;
         ++Distance)
    {
        CurrentCube = FHexCubeCoord(
            CurrentCube.X + HexDirection.X,
            CurrentCube.Y + HexDirection.Y,
            CurrentCube.Z + HexDirection.Z
        );

        const FHexOffsetCoord CurrentCoord =
            FHexGridMath::CubeToOffset(CurrentCube);

        if (!GridManager->IsValidCoord(CurrentCoord))
        {
            break;
        }

        AddPathCoord(Group.PathCoords, CurrentCoord);

        const FBattleGridCell* Cell =
            GridManager->GetCellByCoord(
                WorldType,
                CurrentCoord
            );

        if (!Cell || !Cell->OccupyingActor)
        {
            continue;
        }

        if (!Cast<ABattleCharacterBase>(
            Cell->OccupyingActor.Get()))
        {
            continue;
        }

        AddAffectedCoord(
            Group.AffectedCoords,
            CurrentCoord
        );

        break;
    }
}

const UScriptStruct* UStraightPattern::GetPatternDataStruct() const
{
	return FStraightPatternData::StaticStruct();
}
