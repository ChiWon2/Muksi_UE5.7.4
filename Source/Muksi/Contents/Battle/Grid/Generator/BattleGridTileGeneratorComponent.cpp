#include "Muksi/Contents/Battle/Grid/Generator/BattleGridTileGeneratorComponent.h"

#include "Muksi/Contents/Battle/Grid/BattleGridManager.h"
#include "Muksi/Contents/Battle/Grid/Tiles/BattleGridTile.h"
#include "EngineUtils.h"
#include "Muksi/Contents/Battle/Grid/Arena/BattleArenaBounds.h"
#include "Components/StaticMeshComponent.h"

UBattleGridTileGeneratorComponent::UBattleGridTileGeneratorComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UBattleGridTileGeneratorComponent::Initialize(ABattleGridManager* InGridManager)
{
	GridManager = InGridManager;
}

ABattleGridManager* UBattleGridTileGeneratorComponent::GetGridManager()
{
	if (!IsValid(GridManager))
	{
		GridManager = Cast<ABattleGridManager>(GetOwner());
	}

	return GridManager;
}

ABattleGridTile* UBattleGridTileGeneratorComponent::SpawnLinearTile(const FHexOffsetCoord& Coord, int32 AxisIndex,
	const FTransform& AxisTransform)
{
	ABattleGridManager* Manager = GetGridManager();

	if (!IsValid(Manager) ||
		!IsValid(Manager->GetWorld()) ||
		!LinearTileClass)
	{
		return nullptr;
	}

	const float GridSpacing = LayoutSettings.GridSpacingX;

	if (GridSpacing <= KINDA_SMALL_NUMBER)
	{
		return nullptr;
	}

	// 새로운 전투축에서 해당 타일의 월드 위치 계산
	const FVector LocalLocation(
		AxisIndex * GridSpacing,
		0.0f,
		0.0f
	);

	const FVector WorldLocation =
		AxisTransform.TransformPosition(LocalLocation);

	const FRotator SpawnRotation =
		AxisTransform.GetRotation().Rotator() +
		LayoutSettings.TileRotation;

	// 기존 타일과 동일한 클래스 및 Owner 사용
	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = Manager;

	ABattleGridTile* NewTile =
		Manager->GetWorld()->SpawnActor<ABattleGridTile>(
			LinearTileClass,
			WorldLocation,
			SpawnRotation,
			SpawnParams
		);

	if (!IsValid(NewTile))
	{
		return nullptr;
	}

	NewTile->SetGridCoord(Coord);
	NewTile->SetGridManager(Manager);

	return NewTile;
}

bool UBattleGridTileGeneratorComponent::GenerateTiles()
{
	if (!GetGridManager())
	{
		return false;
	}

	GenerateTilesInternal();
	return !GridManager->GetGridCells(EBattleSimulationWorldType::PlayerActualEnemyActual).IsEmpty();
}

void UBattleGridTileGeneratorComponent::ClearTiles()
{
	if (GetGridManager())
	{
		ClearTilesInternal();
	}
}

ABattleGridTile* UBattleGridTileGeneratorComponent::FindTile(const FHexOffsetCoord& Coord) const
{
	return IsValid(GridManager) ? GridManager->GetTileActorByCoord(Coord) : nullptr;
}

void UBattleGridTileGeneratorComponent::GenerateTilesInternal()
{
	ABattleGridManager* Manager = GetGridManager();

    if (!IsValid(Manager) || !Manager->GetWorld())
    {
        return;
    }

    // 경기장 경계 Actor 가져오기
    ABattleArenaBounds* Arena = Manager->GetArenaBounds();

    if (!IsValid(Arena))
    {
        UE_LOG(LogTemp, Error,
            TEXT("[LinearGrid] ArenaBounds is invalid."));
        return;
    }

    const UStaticMeshComponent* BoundaryMesh =
        Arena->GetBoundaryMesh();

    if (!IsValid(BoundaryMesh) || !LinearTileClass)
    {
        UE_LOG(LogTemp, Error,
            TEXT("[LinearGrid] BoundaryMesh or LinearTileClass is invalid."));
        return;
    }

    // 경기장 중심을 기준으로 계산
    const FVector TraceOrigin = BoundaryMesh->Bounds.Origin;

    // GridManager의 수평 X축 방향
    const FVector AxisDirection =
        Manager->GetActorForwardVector().GetSafeNormal2D();

    int32 MinIndex = 0;
    int32 MaxIndex = 0;

    if (!Manager->GetArenaGridIndexRange(
        TraceOrigin,
        AxisDirection,
        ArenaBoundaryMargin,
        MinIndex,
        MaxIndex))
    {
        UE_LOG(LogTemp, Error,
            TEXT("[LinearGrid] Failed to calculate grid range."));
        return;
    }

    // 기존 타일 제거
    ClearTilesInternal();

    // 실제 전투 그리드 상태
    FBattleGridState& State = Manager->GridStates.FindOrAdd(
        EBattleSimulationWorldType::PlayerActualEnemyActual
    );

    State.LinearIndexRange.MinAxisIndex = MinIndex;
    State.LinearIndexRange.MaxAxisIndex = MaxIndex;

    // 경기장 중심 XY + GridManager 높이 Z
    const FVector AxisOrigin(
        TraceOrigin.X,
        TraceOrigin.Y,
        Manager->GetActorLocation().Z
    );

    // 전투축은 수평 회전만 사용
    const FRotator AxisRotation(
        0.0f,
        AxisDirection.Rotation().Yaw,
        0.0f
    );

    State.AxisTransform = FTransform(
        AxisRotation,
        AxisOrigin
    );

    const int32 CellCount =
        State.LinearIndexRange.GetCellCount();

    // 일자형 그리드 생성
    for (int32 X = 0; X < CellCount; ++X)
    {
        const FHexOffsetCoord Coord(X, 0);

        const FVector WorldLocation =
            Manager->GetWorldLocationByCoord(Coord);

        const FRotator SpawnRotation =
            AxisRotation + LayoutSettings.TileRotation;

        FActorSpawnParameters SpawnParams;
        SpawnParams.Owner = Manager;

        ABattleGridTile* SpawnedTile =
            Manager->GetWorld()->SpawnActor<ABattleGridTile>(
                LinearTileClass,
                WorldLocation,
                SpawnRotation,
                SpawnParams
            );

        if (!IsValid(SpawnedTile))
        {
            UE_LOG(LogTemp, Error,
                TEXT("[LinearGrid] Failed to spawn tile %d"), X);

            ClearTilesInternal();
            return;
        }

        SpawnedTile->SetGridCoord(Coord);
        SpawnedTile->SetGridManager(Manager);

        FBattleGridCell NewCell;

        NewCell.GridCoord = Coord;
        NewCell.WorldLocation =
            SpawnedTile->GetGridCenterWorldLocation();

        NewCell.bWalkable = true;
        NewCell.bOccupied = false;
        NewCell.OccupyingActor = nullptr;
        NewCell.TileActor = SpawnedTile;

        State.Cells.Add(NewCell);
    }

    UE_LOG(LogTemp, Warning,
        TEXT("[LinearGrid] Generated %d cells. AxisRange=%d~%d"),
        State.Cells.Num(),
        MinIndex,
        MaxIndex
    );
}

void UBattleGridTileGeneratorComponent::ClearTilesInternal()
{
	if (!IsValid(GridManager))
	{
		return;
	}

	UWorld* World = GridManager->GetWorld();

	if (World)
	{
		for (TActorIterator<ABattleGridTile> It(World); It; ++It)
		{
			ABattleGridTile* Tile = *It;

			if (IsValid(Tile) && Tile->GetOwner() == GridManager)
			{
				Tile->Destroy();
			}
		}
	}

	GridManager->GetMutableGridCells(EBattleSimulationWorldType::PlayerActualEnemyActual).Empty();
	
	FBattleGridState& State = GridManager->GridStates.FindOrAdd(EBattleSimulationWorldType::PlayerActualEnemyActual);
	State.LinearIndexRange = FBattleLinearIndexRange{};
}
