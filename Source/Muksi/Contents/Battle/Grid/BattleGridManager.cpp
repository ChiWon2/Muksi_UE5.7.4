#include "Muksi/Contents/Battle/Grid/BattleGridManager.h"

#include "Muksi/Contents/Battle/Grid/Tiles/BattleGridTile.h"
#include "Muksi/Contents/Battle/Character/BattleCharacterBase.h"
#include "Muksi/Contents/Battle/Simulation/Character/BattleSimulationCharacter.h"

#include "Muksi/Contents/Battle/Grid/Navigation/BattleGridNavigationComponent.h"
#include "Muksi/Contents/Battle/Grid/Generator/BattleGridTileGeneratorComponent.h"
#include "Muksi/Contents/Battle/Grid/Presentation/BattleGridIndicatorComponent.h"
#include "Muksi/Contents/Battle/Hex/HexGridMath.h"
#include "Muksi/Contents/Battle/Grid/Arena/BattleArenaBounds.h"
#include "Components/StaticMeshComponent.h"

ABattleGridManager::ABattleGridManager()
{
	PrimaryActorTick.bCanEverTick = false;
	BattleGridGeneratorComponent = CreateDefaultSubobject<UBattleGridTileGeneratorComponent>(TEXT("BattleGridGeneratorComponent"));
	BattleGridIndicatorComponent = CreateDefaultSubobject<UBattleGridIndicatorComponent>(TEXT("BattleGridIndicatorComponent"));
	BattleGridNavigationComponent = CreateDefaultSubobject<UBattleGridNavigationComponent>(TEXT("BattleGridNavigationComponent"));
}

void ABattleGridManager::BeginPlay()
{
	Super::BeginPlay();

	CheckArenaBounds();
	
	GenerateGrid();
}

void ABattleGridManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearExtraGridVisualTiles();
	
	GridStates.Reset();
	Super::EndPlay(EndPlayReason);
}

void ABattleGridManager::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
}

bool ABattleGridManager::IsValidCoord(const FHexOffsetCoord& Coord) const
{
	return Coord.X >= 0 &&
		   Coord.X < GetGridWidth() &&
		   Coord.Y >= 0 &&
		   Coord.Y < GetGridHeight();
}

ABattleGridTile* ABattleGridManager::GetTileActorByCoord(const FHexOffsetCoord& Coord) const
{
	const FBattleGridCell* Cell = GetCellByCoord(EBattleSimulationWorldType::PlayerActualEnemyActual, Coord);
	return Cell ? Cell->TileActor.Get() : nullptr;
}

const FBattleGridLayoutSettings& ABattleGridManager::GetLayoutSettings() const
{
	check(BattleGridGeneratorComponent);
	return BattleGridGeneratorComponent->GetLayoutSettings();
}

int32 ABattleGridManager::GetGridWidth() const
{
	const FBattleGridState* State = GridStates.Find(
		EBattleSimulationWorldType::PlayerActualEnemyActual
	);

	if (State && State->LinearIndexRange.IsValid())
	{
		return State->LinearIndexRange.GetCellCount();
	}

	return GetLayoutSettings().GridWidth;
}

int32 ABattleGridManager::GetGridHeight() const
{
	const FBattleGridState* State = GridStates.Find(
		EBattleSimulationWorldType::PlayerActualEnemyActual
	);

	if (State && State->LinearIndexRange.IsValid())
	{
		return 1;
	}

	return GetLayoutSettings().GridHeight;
}

//Test Hex Cell Dir Cal
void ABattleGridManager::PlaceCharacter(EBattleSimulationWorldType WorldType, ABattleCharacterBase* CharacterBase, const FHexOffsetCoord& Coord)
{
	if (!CharacterBase)
	{
		return;
	}

	const FBattleGridCell* Cell = GetCellByCoord(WorldType, Coord);

	if (!Cell || !Cell->TileActor)
	{
		return;
	}

	UE_LOG(LogTemp, Log, TEXT("Move Character Index = %d"), CoordToIndex(Coord));

	CharacterBase->SetActorTransform(Cell->TileActor->GetCharacterSpawnTransform());
	CharacterBase->SetCharacterPosition(Coord);
	SetOccupied(WorldType, Coord, CharacterBase);
}

void ABattleGridManager::GenerateGrid()
{
	ClearExtraGridVisualTiles();
	
	if (BattleGridGeneratorComponent)
	{
		BattleGridGeneratorComponent->GenerateTiles();
	}

	

	// 기존 Simulation World 초기화
	for (auto It = GridStates.CreateIterator(); It; ++It)
	{
		if (It.Key() !=
			EBattleSimulationWorldType::PlayerActualEnemyActual)
		{
			It.RemoveCurrent();
		}
	}
}

void ABattleGridManager::ClearGrid()
{
	ClearExtraGridVisualTiles();

	if (BattleGridGeneratorComponent)
	{
		BattleGridGeneratorComponent->ClearTiles();
	}
	GridStates.Reset();
}

int32 ABattleGridManager::CoordToIndex(const FHexOffsetCoord& Coord) const
{
	return Coord.Y * GetGridWidth() + Coord.X;
}

FVector ABattleGridManager::GetWorldLocationByCoord(const FHexOffsetCoord& Coord) const
{
	const FBattleGridState* State = GridStates.Find(EBattleSimulationWorldType::PlayerActualEnemyActual);

	// 일자형 그리드
	if (State && State->LinearIndexRange.IsValid())
	{
		const int32 AxisIndex = State->LinearIndexRange.MinAxisIndex + Coord.X;
		const float LocalX = AxisIndex * GetLayoutSettings().GridSpacingX;

		return State->AxisTransform.TransformPosition(FVector(LocalX, 0.0f, 0.0f));
	}

	// 기존 헥사 그리드 위치 계산 (호환용)
	// Flat-top hex + Odd-R horizontal offset.
	// Y가 홀수인 행은 X 방향으로 반 칸 이동한다.
	const FBattleGridLayoutSettings& Layout = GetLayoutSettings();

	const float LocalX =
		Layout.GridSpacingX *
		(Coord.X +
		 Layout.OddRowXOffsetRatio * (Coord.Y & 1));

	const float LocalY = Layout.GridSpacingY * Coord.Y;

	return GetActorTransform().TransformPosition(FVector(LocalX, LocalY, 0.0f));
}

FVector ABattleGridManager::GetGridCenterWorldLocation() const
{
	const TArray<FBattleGridCell>& Cells = GetGridCells(EBattleSimulationWorldType::PlayerActualEnemyActual);

	if (Cells.IsEmpty())
	{
		return GetActorLocation();
	}

	FVector Sum = FVector::ZeroVector;

	for (const FBattleGridCell& Cell : Cells)
	{
		Sum += Cell.WorldLocation;
	}

	return Sum / static_cast<float>(Cells.Num());
}

bool ABattleGridManager::GetPresentationWorldLocationByCoord(const FHexOffsetCoord& Coord, FVector& OutWorldLocation) const
{
	OutWorldLocation = FVector::ZeroVector;
	if (!IsValidCoord(Coord)) return false;
	const int32 Index = CoordToIndex(Coord);
	const TArray<FBattleGridCell>& ActualCells = GetGridCells(EBattleSimulationWorldType::PlayerActualEnemyActual);
	if (!ActualCells.IsValidIndex(Index)) return false;
	OutWorldLocation = ActualCells[Index].WorldLocation;
	return true;
}

bool ABattleGridManager::GetPresentationCoordFromHit(const FHitResult& HitResult, FHexOffsetCoord& OutCoord) const
{
	OutCoord = FHexOffsetCoord::Invalid();

	AActor* HitActor = HitResult.GetActor();
	if (const ABattleGridTile* HitTile = Cast<ABattleGridTile>(HitActor))
	{
		OutCoord = HitTile->GetGridCoord();
		return OutCoord.IsValid();
	}

	if (const ABattleCharacterBase* HitCharacter = Cast<ABattleCharacterBase>(HitActor))
	{
		OutCoord = HitCharacter->GetCharacterCoord();
		return OutCoord.IsValid();
	}

	float BestDistanceSquared = TNumericLimits<float>::Max();
	for (int32 X = 0; X < GetGridWidth(); ++X)
	{
		for (int32 Y = 0; Y < GetGridHeight(); ++Y)
		{
			const FHexOffsetCoord Coord(X, Y);
			FVector PresentationLocation = FVector::ZeroVector;
			if (!GetPresentationWorldLocationByCoord(Coord, PresentationLocation))
			{
				continue;
			}

			const FVector Delta = PresentationLocation - HitResult.ImpactPoint;
			const float DistanceSquared = FVector2D(Delta.X, Delta.Y).SizeSquared();
			if (DistanceSquared < BestDistanceSquared)
			{
				BestDistanceSquared = DistanceSquared;
				OutCoord = Coord;
			}
		}
	}

	return OutCoord.IsValid();
}

float ABattleGridManager::GetAdjacentTileCenterDistance()
{
	float MinimumDistance = TNumericLimits<float>::Max();

	for (int32 X = 0; X < GetGridWidth(); ++X)
	{
		for (int32 Y = 0; Y < GetGridHeight(); ++Y)
		{
			const FHexOffsetCoord CellCoord(X, Y);
			const FVector CellLocation = GetWorldLocationByCoord(CellCoord);
			const TArray<FHexOffsetCoord> NeighborCoords = GetHexNeighbors(CellCoord);

			for (const FHexOffsetCoord& NeighborCoord : NeighborCoords)
			{
				const FVector NeighborLocation = GetWorldLocationByCoord(NeighborCoord);
				const float Distance = FVector::Dist2D(CellLocation, NeighborLocation);

				if (Distance <= KINDA_SMALL_NUMBER)
				{
					continue;
				}

				MinimumDistance = FMath::Min(MinimumDistance, Distance);
			}
		}
	}

	if (MinimumDistance != TNumericLimits<float>::Max())
	{
		return MinimumDistance;
	}

	const FBattleGridLayoutSettings& Layout = GetLayoutSettings();
	const float DiagonalDistance = FMath::Sqrt(FMath::Square(Layout.GridSpacingX * Layout.OddRowXOffsetRatio) + FMath::Square(Layout.GridSpacingY));

	return FMath::Min(Layout.GridSpacingX, DiagonalDistance);
}

float ABattleGridManager::GetWorldRadiusByGridRange(int32 GridRange, bool bIncludeOuterTileRadius)
{
	const int32 SafeGridRange = FMath::Max(0, GridRange);
	float WorldRadius = GetAdjacentTileCenterDistance() * SafeGridRange;

	if (bIncludeOuterTileRadius)
	{
		WorldRadius += GetLayoutSettings().HexRadius;
	}

	return WorldRadius;
}

const FBattleGridCell* ABattleGridManager::GetCellByCoord(EBattleSimulationWorldType WorldType, const FHexOffsetCoord& Coord) const
{
	const FBattleGridState* State =
		GridStates.Find(WorldType);

	if (!State)
	{
		return nullptr;
	}

	// 해당 World의 그리드 크기 사용
	const bool bLinear =
		State->LinearIndexRange.IsValid();

	const int32 Width = bLinear
		? State->LinearIndexRange.GetCellCount()
		: GetLayoutSettings().GridWidth;

	const int32 Height = bLinear
		? 1
		: GetLayoutSettings().GridHeight;

	if (Coord.X < 0 || Coord.X >= Width ||
		Coord.Y < 0 || Coord.Y >= Height)
	{
		return nullptr;
	}

	const int32 Index =
		Coord.Y * Width + Coord.X;

	return State->Cells.IsValidIndex(Index)
		? &State->Cells[Index]
		: nullptr;
}

void ABattleGridManager::GetCharactersAtCoords(EBattleSimulationWorldType WorldType, const TArray<FHexOffsetCoord>& Coords, TArray<TObjectPtr<ABattleCharacterBase>>& OutCharacters) const
{
	OutCharacters.Reset();
	for (const FHexOffsetCoord& Coord : Coords)
	{
		const FBattleGridCell* Cell = GetCellByCoord(WorldType, Coord);
		ABattleCharacterBase* Character = Cell ? Cast<ABattleCharacterBase>(Cell->OccupyingActor.Get()) : nullptr;
		if (IsValid(Character)) OutCharacters.AddUnique(Character);
	}
}


FBattleGridCell* ABattleGridManager::GetMutableCellByCoord(EBattleSimulationWorldType WorldType, const FHexOffsetCoord& Coord)
{
	FBattleGridState* State =
		GridStates.Find(WorldType);

	if (!State)
	{
		return nullptr;
	}

	const bool bLinear =
		State->LinearIndexRange.IsValid();

	const int32 Width = bLinear
		? State->LinearIndexRange.GetCellCount()
		: GetLayoutSettings().GridWidth;

	const int32 Height = bLinear
		? 1
		: GetLayoutSettings().GridHeight;

	if (Coord.X < 0 || Coord.X >= Width ||
		Coord.Y < 0 || Coord.Y >= Height)
	{
		return nullptr;
	}

	const int32 Index =
		Coord.Y * Width + Coord.X;

	return State->Cells.IsValidIndex(Index)
		? &State->Cells[Index]
		: nullptr;
}

TArray<FHexOffsetCoord> ABattleGridManager::GetHexNeighbors(const FHexOffsetCoord& Coord) const
{
	TArray<FHexOffsetCoord> Neighbors;

	if (!IsValidCoord(Coord))
	{
		return Neighbors;
	}

	Neighbors.Reserve(FHexGridMath::DirectionCount);

	for (int32 DirectionIndex = 0; DirectionIndex < FHexGridMath::DirectionCount; ++DirectionIndex)
	{
		const FHexOffsetCoord NeighborCoord = FHexGridMath::GetNeighborCoord(Coord, DirectionIndex);

		if (IsValidCoord(NeighborCoord))
		{
			Neighbors.Add(NeighborCoord);
		}
	}

	return Neighbors;
}

TArray<FHexOffsetCoord> ABattleGridManager::GetMovableCoords(EBattleSimulationWorldType WorldType, const FHexOffsetCoord& StartCoord, int32 MoveRange)
{
	TArray<FHexOffsetCoord> Result;

	if (!IsValidCoord(StartCoord))
	{
		return Result;
	}

	if (MoveRange <= 0)
	{
		return Result;
	}

	TQueue<TPair<FHexOffsetCoord, int32>> Queue;
	TSet<FHexOffsetCoord> Visited;

	Queue.Enqueue(TPair<FHexOffsetCoord, int32>(StartCoord, 0));
	Visited.Add(StartCoord);

	while (!Queue.IsEmpty())
	{
		TPair<FHexOffsetCoord, int32> Current;

		Queue.Dequeue(Current);

		const FHexOffsetCoord CurrentCoord = Current.Key;
		const int32 CurrentDistance = Current.Value;

		if (CurrentDistance > 0)
		{
			Result.Add(CurrentCoord);
		}

		if (CurrentDistance >= MoveRange)
		{
			continue;
		}

		const TArray<FHexOffsetCoord> Neighbors = GetHexNeighbors(CurrentCoord);

		for (const FHexOffsetCoord& NextCoord : Neighbors)
		{
			if (Visited.Contains(NextCoord))
			{
				continue;
			}

			const FBattleGridCell* NextCell = GetCellByCoord(WorldType, NextCoord);

			if (!NextCell)
			{
				continue;
			}

			if (!NextCell->bWalkable)
			{
				continue;
			}

			if (NextCell->bOccupied)
			{
				continue;
			}

			Visited.Add(NextCoord);
			Queue.Enqueue(TPair<FHexOffsetCoord, int32>(NextCoord, CurrentDistance + 1));
		}
	}

	return Result;
}

bool ABattleGridManager::SetOccupied(EBattleSimulationWorldType WorldType, const FHexOffsetCoord& Coord, AActor* Actor)
{
	if (!IsValid(Actor))
	{
		return false;
	}

	FBattleGridCell* DestinationCell = GetMutableCellByCoord(WorldType, Coord);
	if (!DestinationCell || !DestinationCell->bWalkable || DestinationCell->bOccupied)
	{
		return false;
	}

	// 같은 Actor가 이미 다른 셀에 있다면 기존 점유를 해제한다.
	for (FBattleGridCell& Cell : GetMutableGridCells(WorldType))
	{
		if (Cell.OccupyingActor == Actor)
		{
			Cell.OccupyingActor = nullptr;
			Cell.bOccupied = false;
			break;
		}
	}

	DestinationCell->OccupyingActor = Actor;
	DestinationCell->bOccupied = true;
	return true;
}

bool ABattleGridManager::ClearOccupied(EBattleSimulationWorldType WorldType, const FHexOffsetCoord& Coord)
{
	FBattleGridCell* Cell = GetMutableCellByCoord(WorldType, Coord);
	if (!Cell)
	{
		return false;
	}

	Cell->OccupyingActor = nullptr;
	Cell->bOccupied = false;
	return true;
}

FBattleGridMoveResult ABattleGridManager::ExecuteGridMove(const FBattleGridMoveRequest& Request)
{
	FBattleGridMoveResult Result;
	Result.FinalCoord = Request.FromCoord;

	ABattleCharacterBase* Character = Request.Character.Get();
	if (!IsValid(Character) || Request.FromCoord == Request.ToCoord)
	{
		return Result;
	}

	FBattleGridCell* FromCell = GetMutableCellByCoord(Request.WorldType, Request.FromCoord);
	FBattleGridCell* ToCell = GetMutableCellByCoord(Request.WorldType, Request.ToCoord);
	if (!FromCell || !ToCell || FromCell->OccupyingActor != Character || !ToCell->bWalkable || ToCell->bOccupied)
	{
		return Result;
	}

	FromCell->OccupyingActor = nullptr;
	FromCell->bOccupied = false;
	ToCell->OccupyingActor = Character;
	ToCell->bOccupied = true;
	Character->SetCharacterPosition(Request.ToCoord);

	if (Request.bSnapActorToGrid)
	{
		const FTransform DestinationTransform = GetTransformToPosition(Request.ToCoord);
		if (Request.bPreserveActorRotation)
		{
			Character->SetActorLocation(DestinationTransform.GetLocation());
		}
		else
		{
			Character->SetActorTransform(DestinationTransform);
		}
	}

	Result.bSucceeded = true;
	Result.FinalCoord = Request.ToCoord;
	return Result;
}

bool ABattleGridManager::ExecuteGridMovePair(const FBattleGridMoveRequest& FirstRequest,
	const FBattleGridMoveRequest& SecondRequest)
{
	ABattleCharacterBase* FirstCharacter = FirstRequest.Character.Get();

    ABattleCharacterBase* SecondCharacter = SecondRequest.Character.Get();

    if (GetGridHeight() != 1 ||
        FirstRequest.WorldType != SecondRequest.WorldType ||
        !IsValid(FirstCharacter) ||
        !IsValid(SecondCharacter) ||
        FirstCharacter == SecondCharacter)
    {
        return false;
    }

    if (FirstRequest.FromCoord == FirstRequest.ToCoord ||
        SecondRequest.FromCoord == SecondRequest.ToCoord ||
        FirstRequest.FromCoord == SecondRequest.FromCoord ||
        FirstRequest.ToCoord == SecondRequest.ToCoord)
    {
        return false;
    }

    if (FirstCharacter->GetCharacterCoord() !=
            FirstRequest.FromCoord ||
        SecondCharacter->GetCharacterCoord() !=
            SecondRequest.FromCoord)
    {
        return false;
    }

    const EBattleSimulationWorldType WorldType = FirstRequest.WorldType;

    FBattleGridCell* FirstFrom = GetMutableCellByCoord(WorldType, FirstRequest.FromCoord);

    FBattleGridCell* FirstTo = GetMutableCellByCoord(WorldType, FirstRequest.ToCoord);

    FBattleGridCell* SecondFrom = GetMutableCellByCoord(WorldType, SecondRequest.FromCoord);

    FBattleGridCell* SecondTo = GetMutableCellByCoord(WorldType, SecondRequest.ToCoord);

    if (!FirstFrom || !FirstTo || !SecondFrom || !SecondTo)
    {
        return false;
    }

    // 두 출발지의 점유자가 올바른지 확인
    if (!FirstFrom->bOccupied ||
        !SecondFrom->bOccupied ||
        FirstFrom->OccupyingActor.Get() != FirstCharacter ||
        SecondFrom->OccupyingActor.Get() != SecondCharacter)
    {
        return false;
    }

    // 각 목적지는 비어 있거나
    // 함께 이동하는 다른 캐릭터의 출발지여야 한다.
    auto CanEnterDestination =
        [&](const FBattleGridCell* Cell,
            const FHexOffsetCoord& Coord) -> bool
    {
        if (!Cell->bOccupied)
        {
            return Cell->OccupyingActor == nullptr;
        }

        if (Coord == FirstRequest.FromCoord)
        {
            return Cell->OccupyingActor.Get() == FirstCharacter;
        }

        if (Coord == SecondRequest.FromCoord)
        {
            return Cell->OccupyingActor.Get() == SecondCharacter;
        }

        return false;
    };

    if (!CanEnterDestination(FirstTo, FirstRequest.ToCoord) || !CanEnterDestination(SecondTo, SecondRequest.ToCoord))
    {
        return false;
    }

    // ==========================================
    // 모든 검증이 끝난 후 함께 점유 갱신
    // ==========================================

    FirstFrom->OccupyingActor = nullptr;
    FirstFrom->bOccupied = false;

    SecondFrom->OccupyingActor = nullptr;
    SecondFrom->bOccupied = false;

    FirstTo->OccupyingActor = FirstCharacter;
    FirstTo->bOccupied = true;

    SecondTo->OccupyingActor = SecondCharacter;
    SecondTo->bOccupied = true;

    FirstCharacter->SetCharacterPosition(FirstRequest.ToCoord);
    SecondCharacter->SetCharacterPosition(SecondRequest.ToCoord);

    // 기존 ExecuteGridMove와 동일한 위치 동기화
    auto ApplyActorTransform =
        [this](
            const FBattleGridMoveRequest& Request,
            ABattleCharacterBase* Character)
    {
        if (!Request.bSnapActorToGrid)
        {
            return;
        }

        const FTransform DestinationTransform = GetTransformToPosition(Request.ToCoord);

        if (Request.bPreserveActorRotation)
        {
            Character->SetActorLocation(DestinationTransform.GetLocation());
        }
        else
        {
            Character->SetActorTransform(DestinationTransform);
        }
    };

    ApplyActorTransform(FirstRequest, FirstCharacter);

    ApplyActorTransform(SecondRequest, SecondCharacter);

    return true;
}

bool ABattleGridManager::MoveActorOnGrid(EBattleSimulationWorldType WorldType, AActor* Actor, const FHexOffsetCoord& FromCoord, const FHexOffsetCoord& ToCoord)
{
	if (ABattleCharacterBase* Character = Cast<ABattleCharacterBase>(Actor))
	{
		FBattleGridMoveRequest Request;
		Request.Character = Character;
		Request.WorldType = WorldType;
		Request.FromCoord = FromCoord;
		Request.ToCoord = ToCoord;
		Request.bSnapActorToGrid = true;
		return ExecuteGridMove(Request).bSucceeded;
	}

	if (!IsValid(Actor) || FromCoord == ToCoord)
	{
		return false;
	}

	FBattleGridCell* FromCell = GetMutableCellByCoord(WorldType, FromCoord);
	FBattleGridCell* ToCell = GetMutableCellByCoord(WorldType, ToCoord);

	if (!FromCell || !ToCell)
	{
		return false;
	}

	if (FromCell->OccupyingActor != Actor || !ToCell->bWalkable || ToCell->bOccupied)
	{
		return false;
	}

	FromCell->OccupyingActor = nullptr;
	FromCell->bOccupied = false;
	ToCell->OccupyingActor = Actor;
	ToCell->bOccupied = true;
	Actor->SetActorLocation(GetTransformToPosition(ToCoord).GetLocation());
	return true;
}

FTransform ABattleGridManager::GetTransformToPosition(const FHexOffsetCoord& InPosition)
{
	const FBattleGridCell* Cell = GetCellByCoord(EBattleSimulationWorldType::PlayerActualEnemyActual, InPosition);

	if (!Cell || !Cell->TileActor)
	{
		return FTransform::Identity;
	}

	return Cell->TileActor->GetCharacterSpawnTransform();
}

bool ABattleGridManager::CheckGridInRange(const FHexOffsetCoord& A, const FHexOffsetCoord& B, int32 Range)
{
	if (!IsValidCoord(A) || !IsValidCoord(B) || Range < 0)
	{
		return false;
	}

	const FHexCubeCoord CubeA = FHexGridMath::OffsetToCube(A);
	const FHexCubeCoord CubeB = FHexGridMath::OffsetToCube(B);
	const int32 Distance = FMath::Max3(FMath::Abs(CubeA.X - CubeB.X), FMath::Abs(CubeA.Y - CubeB.Y), FMath::Abs(CubeA.Z - CubeB.Z));

	return Distance <= Range;
}

void ABattleGridManager::SetTargetIndicators(const TArray<FHexOffsetCoord>& Coords)
{
	if (BattleGridIndicatorComponent) BattleGridIndicatorComponent->SetTargetIndicators(Coords);
}

void ABattleGridManager::ClearAllTargetIndicators()
{
	if (BattleGridIndicatorComponent) BattleGridIndicatorComponent->ClearAllTargetIndicators();
}

const TArray<FBattleGridCell>& ABattleGridManager::GetGridCells(EBattleSimulationWorldType WorldType) const
{
	if (const FBattleGridState* State = GridStates.Find(WorldType)) return State->Cells;
	static const TArray<FBattleGridCell> EmptyCells;
	return EmptyCells;
}

TArray<FBattleGridCell>& ABattleGridManager::GetMutableGridCells(EBattleSimulationWorldType WorldType)
{
	return GridStates.FindOrAdd(WorldType).Cells;
}

bool ABattleGridManager::ApplyWorldGridVisuals(EBattleSimulationWorldType WorldType)
{
	 constexpr EBattleSimulationWorldType ActualWorld =
        EBattleSimulationWorldType::PlayerActualEnemyActual;

    const FBattleGridState* VisualState =
        GridStates.Find(WorldType);

    const FBattleGridState* ActualState =
        GridStates.Find(ActualWorld);

    if (!VisualState ||
        !ActualState ||
        VisualState->Cells.IsEmpty() ||
        ActualState->Cells.IsEmpty() ||
        !VisualState->AxisTransform.IsValid() ||
        !VisualState->LinearIndexRange.IsValid() ||
        !IsValid(BattleGridGeneratorComponent.Get()))
    {
        return false;
    }

    const int32 VisualCount = VisualState->Cells.Num();
    const int32 ActualCount = ActualState->Cells.Num();

    // 기존 실제 타일 유효성 확인
    for (const FBattleGridCell& Cell : ActualState->Cells)
    {
        if (!IsValid(Cell.TileActor.Get()))
        {
            return false;
        }
    }

    // 1. 실제 타일 개수보다 부족한 수량 계산
    const int32 RequiredExtraCount =
        FMath::Max(0, VisualCount - ActualCount);

    const int32 OldExtraCount =
        ExtraGridVisualTiles.Num();

    // 2. 부족한 타일만 추가 생성
    while (ExtraGridVisualTiles.Num() < RequiredExtraCount)
    {
        const int32 X =
            ActualCount + ExtraGridVisualTiles.Num();

        const FBattleGridCell& Cell =
            VisualState->Cells[X];

        const int32 AxisIndex =
            VisualState->LinearIndexRange.MinAxisIndex + X;

        ABattleGridTile* NewTile =
            BattleGridGeneratorComponent->SpawnLinearTile(
                Cell.GridCoord,
                AxisIndex,
                VisualState->AxisTransform
            );

        if (!IsValid(NewTile))
        {
            // 이번 호출에서 추가한 타일만 정리
            for (int32 I = OldExtraCount;
                 I < ExtraGridVisualTiles.Num();
                 ++I)
            {
                if (IsValid(ExtraGridVisualTiles[I].Get()))
                {
                    ExtraGridVisualTiles[I]->Destroy();
                }
            }

            ExtraGridVisualTiles.SetNum(OldExtraCount);
            return false;
        }

        // 추가 표시용 타일은 클릭 판정에 사용하지 않음
        NewTile->SetActorEnableCollision(false);

        ExtraGridVisualTiles.Add(NewTile);
    }

    // 3. 회전된 그리드의 메시 회전값
    const FRotator TileRotation =
        VisualState->AxisTransform.GetRotation().Rotator()
        + GetLayoutSettings().TileRotation;

    const int32 TotalTileCount =
        ActualCount + ExtraGridVisualTiles.Num();

    // 4. 기존 타일 + 추가 타일을 회전된 그리드에 배치
    for (int32 X = 0; X < TotalTileCount; ++X)
    {
        ABattleGridTile* Tile = nullptr;

        if (X < ActualCount)
        {
            Tile = ActualState->Cells[X].TileActor.Get();
        }
        else
        {
            Tile = ExtraGridVisualTiles[X - ActualCount].Get();
        }

        if (!IsValid(Tile))
        {
            return false;
        }

        // 이번 World에서 필요 없는 타일은 숨김
        if (X >= VisualCount)
        {
            Tile->SetActorHiddenInGame(true);
            Tile->SetActorEnableCollision(false);
            continue;
        }

        const FBattleGridCell& Cell =
            VisualState->Cells[X];

        Tile->SetActorHiddenInGame(false);

        // 실제 타일은 기존 충돌 설정 유지
        // 추가 표시용 타일은 충돌 비활성화
        Tile->SetActorEnableCollision(X < ActualCount);

        Tile->SetGridCoord(Cell.GridCoord);

        // 5. 메시 회전
        Tile->SetActorRotation(
            TileRotation,
            ETeleportType::TeleportPhysics
        );

        // 6. CenterPointComponent 오프셋 보정
        const FVector CenterOffset =
            Tile->GetGridCenterWorldLocation()
            - Tile->GetActorLocation();

        const FVector NewLocation =
            Cell.WorldLocation - CenterOffset;

        // 7. 회전 후 그리드 셀 위치로 이동
        Tile->SetActorLocation(
            NewLocation,
            false,
            nullptr,
            ETeleportType::TeleportPhysics
        );
    }

    UE_LOG(
        LogTemp,
        Display,
        TEXT("[GridVisual] Applied World=%d Cells=%d "
             "ActualTiles=%d ExtraTiles=%d"),
        static_cast<int32>(WorldType),
        VisualCount,
        ActualCount,
        ExtraGridVisualTiles.Num()
    );

    return true;
}

bool ABattleGridManager::GetArenaAxisRange(const FVector& AxisOrigin, const FVector& AxisDirection, float Margin,
                                           float& OutMinDistance, float& OutMaxDistance) const
{
	OutMinDistance = 0.0f;
	OutMaxDistance = 0.0f;

	if (!IsValid(ArenaBounds.Get()))
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[BattleGridManager] ArenaBounds is invalid."));
		return false;
	}

	return ArenaBounds->GetAxisRange(
		AxisOrigin,
		AxisDirection,
		Margin,
		OutMinDistance,
		OutMaxDistance
	);
}

bool ABattleGridManager::IsSidestepDestinationInsideArena(const FVector& PivotLocation, const FVector& TargetLocation,
	float Margin) const
{
	// 회전축에서 목적지까지의 수평 방향
	FVector Direction = TargetLocation - PivotLocation;
	Direction.Z = 0.0f;

	const float Distance = Direction.Size();

	if (Distance <= KINDA_SMALL_NUMBER)
	{
		return false;
	}

	Direction /= Distance;

	float MinDistance = 0.0f;
	float MaxDistance = 0.0f;

	// 회전축을 기준으로 경기장 양쪽 경계 검사
	if (!GetArenaAxisRange(
		PivotLocation,
		Direction,
		Margin,
		MinDistance,
		MaxDistance))
	{
		return false;
	}

	// 목적지가 경기장 경계보다 안쪽
	return Distance <= MaxDistance + KINDA_SMALL_NUMBER;
}

bool ABattleGridManager::TryBuildSidestepPlan(const FVector& PivotLocation, const FVector& MovingStartLocation,
	float RequestedAngleDegrees, float BoundaryMargin, FBattleSidestepPlan& OutPlan) const
{
	OutPlan = FBattleSidestepPlan{};

    if (!FMath::IsFinite(RequestedAngleDegrees))
    {
        return false;
    }

    // 상대와 이동자가 같은 수평 위치면 회전 불가
    FVector Offset = MovingStartLocation - PivotLocation;
    Offset.Z = 0.0f;

    if (Offset.IsNearlyZero())
    {
        return false;
    }

    const float SafeMargin = FMath::Max(0.0f, BoundaryMargin);

    // 시작 위치가 경기장 내부에 있어야 함
    if (!IsSidestepDestinationInsideArena(
        PivotLocation,
        MovingStartLocation,
        SafeMargin))
    {
        return false;
    }

    OutPlan.PivotLocation = PivotLocation;
    OutPlan.StartLocation = MovingStartLocation;
    OutPlan.RequestedAngleDegrees = RequestedAngleDegrees;
    OutPlan.ActualDestination = MovingStartLocation;

    // 상대를 중심으로 위치 회전
    const auto GetRotatedLocation =
        [&](float AngleDegrees) -> FVector
    {
        const FVector StartOffset =
            MovingStartLocation - PivotLocation;

        return PivotLocation +
            StartOffset.RotateAngleAxis(
                AngleDegrees,
                FVector::UpVector
            );
    };

    // 요청 목표 위치 계산
    OutPlan.RequestedDestination =
        GetRotatedLocation(RequestedAngleDegrees);

    OutPlan.bRequestedDestinationInsideArena =
        IsSidestepDestinationInsideArena(
            PivotLocation,
            OutPlan.RequestedDestination,
            SafeMargin
        );

    // 회전각이 0이면 현재 위치 유지
    if (FMath::IsNearlyZero(RequestedAngleDegrees))
    {
        OutPlan.bReachedRequestedAngle = true;
        return true;
    }

    // 회전 경로를 2도 간격 이하로 검사
    const int32 StepCount = FMath::Max(
        1,
        FMath::CeilToInt(
            FMath::Abs(RequestedAngleDegrees) / 2.0f
        )
    );

    float LastSafeAngle = 0.0f;

    for (int32 Step = 1; Step <= StepCount; ++Step)
    {
        const float CurrentAngle =
            RequestedAngleDegrees *
            static_cast<float>(Step) /
            static_cast<float>(StepCount);

        const FVector CurrentLocation =
            GetRotatedLocation(CurrentAngle);

        const bool bInside =
            IsSidestepDestinationInsideArena(
                PivotLocation,
                CurrentLocation,
                SafeMargin
            );

        if (!bInside)
        {
            // 마지막 안전 각도와 경계 밖 각도 사이를
            // 이분 탐색하여 정지 지점 계산
            float SafeAngle = LastSafeAngle;
            float BlockedAngle = CurrentAngle;

            for (int32 Iteration = 0;
                 Iteration < 16;
                 ++Iteration)
            {
                const float MiddleAngle =
                    (SafeAngle + BlockedAngle) * 0.5f;

                const FVector MiddleLocation =
                    GetRotatedLocation(MiddleAngle);

                if (IsSidestepDestinationInsideArena(
                    PivotLocation,
                    MiddleLocation,
                    SafeMargin))
                {
                    SafeAngle = MiddleAngle;
                }
                else
                {
                    BlockedAngle = MiddleAngle;
                }
            }

            OutPlan.ActualAngleDegrees = SafeAngle;
            OutPlan.ActualDestination = GetRotatedLocation(SafeAngle);

            // 일부 이동하더라도 전체 회전은 실패
            OutPlan.bReachedRequestedAngle = false;

            return true;
        }

        LastSafeAngle = CurrentAngle;
    }

    // 목표까지 모든 회전 경로가 유효
    OutPlan.ActualAngleDegrees = RequestedAngleDegrees;

    OutPlan.ActualDestination =
        OutPlan.RequestedDestination;

    OutPlan.bReachedRequestedAngle = true;

    return true;
}

bool ABattleGridManager::TryBuildSidestepExecutionPlan(EBattleSimulationWorldType WorldType,
	const ABattleCharacterBase* MovingCharacter, EBattleSidestepDirection Direction, FBattleSidestepPlan& OutPlan) const
{
	OutPlan = FBattleSidestepPlan{};

    if (GetGridHeight() != 1 ||
        !IsValid(MovingCharacter) ||
        !IsValid(BattleGridGeneratorComponent.Get()) ||
        Direction == EBattleSidestepDirection::None)
    {
        return false;
    }

    // 1. 해당 World의 그리드 상태 확인
    const FBattleGridState* State =
        GridStates.Find(WorldType);

    if (!State ||
        !State->LinearIndexRange.IsValid())
    {
        return false;
    }

    // 2. 해당 World에서 이동자와 상대의 Cell 확인
    const FBattleGridCell* MovingCell = nullptr;
    const FBattleGridCell* PivotCell = nullptr;

    for (const FBattleGridCell& Cell : State->Cells)
    {
        if (!Cell.bOccupied)
        {
            continue;
        }

        if (Cell.OccupyingActor.Get() == MovingCharacter)
        {
            MovingCell = &Cell;
        }
        else if (IsValid(
            Cast<ABattleCharacterBase>(
                Cell.OccupyingActor.Get())))
        {
            // 현재 전투는 1:1 구조
            if (PivotCell)
            {
                return false;
            }

            PivotCell = &Cell;
        }
    }

    if (!MovingCell || !PivotCell)
    {
        return false;
    }

    const FVector MovingLocation =
        MovingCell->WorldLocation;

    const FVector PivotLocation =
        PivotCell->WorldLocation;

    // 3. 상대와의 수평 거리
    const float DistanceToOpponent =
        FVector::Dist2D(
            MovingLocation,
            PivotLocation
        );

    if (!FMath::IsFinite(DistanceToOpponent) ||
        DistanceToOpponent <= KINDA_SMALL_NUMBER)
    {
        return false;
    }

    // 4. 고정 횡이동 거리를 회전각으로 변환
    const float SidestepDistance =
        GetSidestepDistanceCm();

    if (!FMath::IsFinite(SidestepDistance) ||
        SidestepDistance <= 0.0f)
    {
        return false;
    }

    float RequestedAngleDegrees =
        FMath::RadiansToDegrees(
            SidestepDistance / DistanceToOpponent
        );

    // 기존 Targeting과 동일한 좌우 부호 적용
    if (Direction == EBattleSidestepDirection::Left)
    {
        RequestedAngleDegrees *= -1.0f;
    }

    // 5. 경기장 경계 여유 거리
    const float BoundaryMargin =
        BattleGridGeneratorComponent
            ->GetArenaBoundaryMargin();

    // 6. 실제 위치 변경 없이 회전 계획 계산
    return TryBuildSidestepPlan(
        PivotLocation,
        MovingLocation,
        RequestedAngleDegrees,
        BoundaryMargin,
        OutPlan
    );
}

bool ABattleGridManager::BuildSidestepPreviewTileTransforms(
    const FBattleSidestepPlan& Plan,
    TArray<FTransform>& OutValidTransforms,
    TArray<FTransform>& OutInvalidTransforms) const
{
    OutValidTransforms.Reset();
    OutInvalidTransforms.Reset();

    constexpr EBattleSimulationWorldType ActualWorld =
        EBattleSimulationWorldType::PlayerActualEnemyActual;

    const FBattleGridState* State =
        GridStates.Find(ActualWorld);

    if (GetGridHeight() != 1 ||
        !State ||
        !State->LinearIndexRange.IsValid() ||
        State->Cells.IsEmpty() ||
        !IsValid(BattleGridGeneratorComponent.Get()) ||
        !FMath::IsFinite(Plan.RequestedAngleDegrees))
    {
        return false;
    }

    const float GridSpacing =
        GetLayoutSettings().GridSpacingX;

    if (GridSpacing <= KINDA_SMALL_NUMBER)
    {
        return false;
    }

    // Preview Mesh의 회전과 Scale을
    // 기존 타일에서 가져온다.
    const ABattleGridTile* ReferenceTile =
        State->Cells[0].TileActor.Get();

    if (!IsValid(ReferenceTile))
    {
        return false;
    }

    // 1. 목표 회전각 기준 전투축 계산
    FTransform PreviewAxisTransform;

    if (!BuildRotatedLinearAxisTransform(
        ActualWorld,
        Plan.PivotLocation,
        Plan.RequestedAngleDegrees,
        PreviewAxisTransform))
    {
        return false;
    }

    const FVector AxisDirection =
        PreviewAxisTransform.GetRotation()
        .RotateVector(FVector::ForwardVector)
        .GetSafeNormal2D();

    if (AxisDirection.IsNearlyZero())
    {
        return false;
    }

    // 2. 상대를 기준으로 경기장 양쪽 경계 계산
    // 회전된 전투축 원점이 경기장 밖일 수도 있으므로
    // 경기장 내부에 있는 상대 위치를 기준으로 한다.
    float MinDistance = 0.0f;
    float MaxDistance = 0.0f;

    const float BoundaryMargin =
        BattleGridGeneratorComponent
        ->GetArenaBoundaryMargin();

    if (!GetArenaAxisRange(
        Plan.PivotLocation,
        AxisDirection,
        BoundaryMargin,
        MinDistance,
        MaxDistance))
    {
        return false;
    }

    // 3. 현재 전투축에서 상대와 이동자의 인덱스 계산
    const FTransform& CurrentAxisTransform =
        State->AxisTransform;

    const int32 PivotAxisIndex = FMath::RoundToInt(
        CurrentAxisTransform
        .InverseTransformPosition(Plan.PivotLocation).X
        / GridSpacing
    );

    const int32 MovingAxisIndex = FMath::RoundToInt(
        CurrentAxisTransform
        .InverseTransformPosition(Plan.StartLocation).X
        / GridSpacing
    );

    // 실제 월드에서 타일 하나의 간격
    const float WorldGridSpacing =
        PreviewAxisTransform.TransformVector(
            FVector(GridSpacing, 0.0f, 0.0f)
        ).Size2D();

    if (WorldGridSpacing <= KINDA_SMALL_NUMBER)
    {
        return false;
    }

    // 상대 위치를 기준으로 새 인덱스 범위 계산
    const int32 NewMinAxisIndex =
        PivotAxisIndex +
        FMath::CeilToInt(MinDistance / WorldGridSpacing);

    const int32 NewMaxAxisIndex =
        PivotAxisIndex +
        FMath::FloorToInt(MaxDistance / WorldGridSpacing);

    if (NewMinAxisIndex > NewMaxAxisIndex)
    {
        return false;
    }

    // 4. 회전된 타일 Transform 생성 함수
    const FQuat RotationDelta(
        FVector::UpVector,
        FMath::DegreesToRadians(
            Plan.RequestedAngleDegrees
        )
    );

    const FQuat PreviewTileRotation =
        (
            RotationDelta *
            ReferenceTile->GetActorQuat()
        ).GetNormalized();

    const FVector PreviewTileScale =
        ReferenceTile->GetActorScale3D();

    const auto MakeTileTransform =
        [&](int32 AxisIndex) -> FTransform
    {
        const FVector Location =
            PreviewAxisTransform.TransformPosition(
                FVector(
                    AxisIndex * GridSpacing,
                    0.0f,
                    0.0f
                )
            );

        return FTransform(
            PreviewTileRotation,
            Location,
            PreviewTileScale
        );
    };

	// ==========================================
	// 5. 경기장 내부 + 목적지까지의 외부 타일 생성
	// ==========================================

	// 경기장 내부 범위를 기준으로,
	// 횡이동 목적지가 외부라면 해당 위치까지 확장
	const int32 PreviewMinAxisIndex = FMath::Min(
		NewMinAxisIndex,
		MovingAxisIndex
	);

	const int32 PreviewMaxAxisIndex = FMath::Max(
		NewMaxAxisIndex,
		MovingAxisIndex
	);

	for (int32 AxisIndex = PreviewMinAxisIndex;
		 AxisIndex <= PreviewMaxAxisIndex;
		 ++AxisIndex)
	{
		const FTransform TileTransform =
			MakeTileTransform(AxisIndex);

		// 회전 후 경기장 내부에 포함되는 타일인지 확인
		const bool bInsideArena =
			AxisIndex >= NewMinAxisIndex &&
			AxisIndex <= NewMaxAxisIndex;

		if (bInsideArena)
		{
			OutValidTransforms.Add(TileTransform);
		}
		else
		{
			// 경기장 밖으로 나간 타일은 모두 빨간색
			OutInvalidTransforms.Add(TileTransform);
		}
	}

    return true;
}

bool ABattleGridManager::BuildRotatedLinearAxisTransform(EBattleSimulationWorldType WorldType,
                                                         const FVector& PivotLocation, float RotationDegrees, FTransform& OutAxisTransform) const
{
	OutAxisTransform = FTransform::Identity;

	const FBattleGridState* State = GridStates.Find(WorldType);

	if (!State ||
		!State->LinearIndexRange.IsValid() ||
		!FMath::IsFinite(RotationDegrees))
	{
		return false;
	}

	const FTransform& CurrentAxisTransform =
		State->AxisTransform;

	// 월드 Z축 기준으로 회전
	const FQuat RotationDelta(
		FVector::UpVector,
		FMath::DegreesToRadians(RotationDegrees)
	);

	// 상대를 중심으로 전투축의 원점을 회전
	const FVector CurrentOrigin =
		CurrentAxisTransform.GetLocation();

	const FVector RotatedOrigin =
		PivotLocation +
		RotationDelta.RotateVector(
			CurrentOrigin - PivotLocation
		);

	// 전투축 방향도 같은 각도만큼 회전
	const FQuat RotatedRotation =
		(
			RotationDelta *
			CurrentAxisTransform.GetRotation()
		).GetNormalized();

	OutAxisTransform = FTransform(
		RotatedRotation,
		RotatedOrigin,
		CurrentAxisTransform.GetScale3D()
	);

	return true;
}

bool ABattleGridManager::TryCalculateRotatedLinearRange(EBattleSimulationWorldType WorldType, const FTransform& NewAxisTransform, float BoundaryMargin,
	FBattleLinearIndexRange& OutNewRange, int32& OutCoordShiftX) const
{
	OutNewRange = FBattleLinearIndexRange{};
	OutCoordShiftX = 0;

	const FBattleGridState* State = GridStates.Find(WorldType);

	if (!State ||
		!State->LinearIndexRange.IsValid() ||
		State->Cells.Num() !=
			State->LinearIndexRange.GetCellCount())
	{
		return false;
	}

	// 회전 후 전투축의 X 방향
	const FVector AxisDirection =
		NewAxisTransform.GetRotation()
		.RotateVector(FVector::ForwardVector)
		.GetSafeNormal2D();

	if (AxisDirection.IsNearlyZero())
	{
		return false;
	}

	// 경기장 경계에 맞는 새로운 인덱스 범위
	int32 NewMinIndex = 0;
	int32 NewMaxIndex = 0;

	if (!GetArenaGridIndexRange(
		NewAxisTransform.GetLocation(),
		AxisDirection,
		FMath::Max(0.0f, BoundaryMargin),
		NewMinIndex,
		NewMaxIndex))
	{
		return false;
	}

	FBattleLinearIndexRange NewRange;
	NewRange.MinAxisIndex = NewMinIndex;
	NewRange.MaxAxisIndex = NewMaxIndex;

	// 기존 AxisIndex를 유지하기 위한 좌표 보정값
	const int32 CoordShiftX =
		State->LinearIndexRange.MinAxisIndex -
		NewRange.MinAxisIndex;

	// 회전 후에도 점유된 캐릭터의 칸이
	// 새로운 그리드 범위에 포함되는지 확인
	for (const FBattleGridCell& Cell : State->Cells)
	{
		if (!Cell.bOccupied)
		{
			continue;
		}

		const int32 NewX =
			Cell.GridCoord.X + CoordShiftX;

		if (NewX < 0 ||
			NewX >= NewRange.GetCellCount())
		{
			return false;
		}
	}

	OutNewRange = NewRange;
	OutCoordShiftX = CoordShiftX;

	return true;
}

bool ABattleGridManager::TryBuildReindexedLinearCells(EBattleSimulationWorldType WorldType,
	const FBattleLinearIndexRange& NewRange, TArray<FBattleGridCell>& OutCells) const
{
	OutCells.Reset();

    const FBattleGridState* State =
        GridStates.Find(WorldType);

    if (!State ||
        !State->LinearIndexRange.IsValid() ||
        !NewRange.IsValid())
    {
        return false;
    }

    const FBattleLinearIndexRange& OldRange =
        State->LinearIndexRange;

    if (State->Cells.Num() != OldRange.GetCellCount())
    {
        return false;
    }

    // ------------------------------------------
    // 1. 기존 점유 캐릭터가 새 범위에 포함되는지 검사
    // ------------------------------------------

    for (const FBattleGridCell& Cell : State->Cells)
    {
        if (!Cell.bOccupied)
        {
            continue;
        }

        if (!IsValid(Cell.OccupyingActor.Get()))
        {
            return false;
        }

        const int32 AxisIndex =
            OldRange.MinAxisIndex + Cell.GridCoord.X;

        if (AxisIndex < NewRange.MinAxisIndex ||
            AxisIndex > NewRange.MaxAxisIndex)
        {
            return false;
        }
    }

    // ------------------------------------------
    // 2. 새 범위 기준으로 셀 재배열
    // ------------------------------------------

    const int32 NewCellCount = NewRange.GetCellCount();

    OutCells.Reserve(NewCellCount);

    for (int32 NewX = 0; NewX < NewCellCount; ++NewX)
    {
        const int32 AxisIndex =
            NewRange.MinAxisIndex + NewX;

        const int32 OldX =
            AxisIndex - OldRange.MinAxisIndex;

        FBattleGridCell NewCell;

        // 기존 범위에 해당 AxisIndex가 있으면 재사용
        if (State->Cells.IsValidIndex(OldX))
        {
            NewCell = State->Cells[OldX];
        }
        else
        {
            // 새로 확장된 구간은 빈 셀로 생성
            NewCell.bWalkable = true;
            NewCell.bOccupied = false;
            NewCell.OccupyingActor = nullptr;
            NewCell.TileActor = nullptr;
        }

        // 새 범위에 맞는 좌표 부여
        NewCell.GridCoord = FHexOffsetCoord(NewX, 0);

        // 회전 후 위치는 실제 적용 단계에서 계산
        NewCell.WorldLocation = FVector::ZeroVector;

        OutCells.Add(MoveTemp(NewCell));
    }

    return true;
}

bool ABattleGridManager::ApplyRotatedLinearSimulationGrid(EBattleSimulationWorldType WorldType,
	const FTransform& NewAxisTransform, const FBattleLinearIndexRange& NewRange)
{
	constexpr EBattleSimulationWorldType ActualWorld =
        EBattleSimulationWorldType::PlayerActualEnemyActual;

    // 1. 실제 전투 World는 변경하지 않는다.
    if (WorldType == ActualWorld ||
        GetGridHeight() != 1 ||
        !NewRange.IsValid() ||
        !NewAxisTransform.IsValid())
    {
        return false;
    }

    // 2. 지정한 Simulation World 확인
    FBattleGridState* State = GridStates.Find(WorldType);

    if (!State ||
        !State->LinearIndexRange.IsValid() ||
        State->Cells.IsEmpty() ||
        State->Cells.Num() !=
            State->LinearIndexRange.GetCellCount() ||
        !State->AxisTransform.IsValid())
    {
        return false;
    }

    const float GridSpacing =
        GetLayoutSettings().GridSpacingX;

    if (GridSpacing <= KINDA_SMALL_NUMBER)
    {
        return false;
    }

    // 3. 기존 타일 중심점의 로컬 오프셋 보존
    const int32 OldMinAxisIndex =
        State->LinearIndexRange.MinAxisIndex;

    const FVector OldTileOrigin =
        FVector(OldMinAxisIndex * GridSpacing, 0.0f, 0.0f);

    const FVector LocalCenterOffset =
        State->AxisTransform.InverseTransformPosition(
            State->Cells[0].WorldLocation
        ) - OldTileOrigin;

    // 4. 새 범위 기준으로 Cell 배열 준비
    TArray<FBattleGridCell> NewCells;

    if (!TryBuildReindexedLinearCells(
        WorldType,
        NewRange,
        NewCells))
    {
        return false;
    }
	
	// 새 그리드에 포함된 점유 캐릭터가
	// 해당 Simulation World의 캐릭터인지 검사
	for (const FBattleGridCell& Cell : NewCells)
	{
		if (!Cell.bOccupied)
		{
			continue;
		}

		ABattleSimulationCharacter* SimulationCharacter =
			Cast<ABattleSimulationCharacter>(
				Cell.OccupyingActor.Get()
			);

		if (!IsValid(SimulationCharacter))
		{
			UE_LOG(
				LogTemp,
				Warning,
				TEXT("[Sidestep] Invalid simulation occupant. World=%d"),
				static_cast<int32>(WorldType)
			);

			return false;
		}
	}

    // 5. 회전한 전투축을 기준으로
    //    각 Cell의 논리적 월드 위치 계산
    for (int32 X = 0; X < NewCells.Num(); ++X)
    {
        FBattleGridCell& Cell = NewCells[X];

        const int32 AxisIndex =
            NewRange.MinAxisIndex + X;

        const FVector LocalLocation =
            FVector(
                AxisIndex * GridSpacing,
                0.0f,
                0.0f
            ) + LocalCenterOffset;

        Cell.WorldLocation =
            NewAxisTransform.TransformPosition(
                LocalLocation
            );
    }

	// 6. Simulation World의 논리 그리드 상태 갱신
	State->Cells = MoveTemp(NewCells);
	State->AxisTransform = NewAxisTransform;
	State->LinearIndexRange = NewRange;
    
	// 회전 후 Simulation 캐릭터의 논리 좌표 동기화
	for (const FBattleGridCell& Cell : State->Cells)
	{
		if (!Cell.bOccupied)
		{
			continue;
		}

		ABattleSimulationCharacter* SimulationCharacter =
			Cast<ABattleSimulationCharacter>(
				Cell.OccupyingActor.Get()
			);

		if (!IsValid(SimulationCharacter))
		{
			continue;
		}

		// 변경 전 좌표
		const FHexOffsetCoord OldCoord =
			SimulationCharacter->GetCharacterCoord();

		const FVector OldActorLocation =
			SimulationCharacter->GetActorLocation();

		// 회전 후 논리 좌표 갱신
		SimulationCharacter->SetCharacterPosition(
			Cell.GridCoord
		);

		// 변경 후 좌표
		const FHexOffsetCoord NewCoord =
			SimulationCharacter->GetCharacterCoord();

		const FVector NewActorLocation =
			SimulationCharacter->GetActorLocation();

		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[SidestepCharacter] World=%d, "
				 "Character=%s, "
				 "OldCoord=(%d,%d), "
				 "NewCoord=(%d,%d), "
				 "OldLocation=%s, "
				 "NewLocation=%s, "
				 "CellLocation=%s"),
			static_cast<int32>(WorldType),
			*SimulationCharacter->GetName(),
			OldCoord.X,
			OldCoord.Y,
			NewCoord.X,
			NewCoord.Y,
			*OldActorLocation.ToString(),
			*NewActorLocation.ToString(),
			*Cell.WorldLocation.ToString()
		);
	}
	
    return true;
}

bool ABattleGridManager::TryApplySimulationSidestepRotation(EBattleSimulationWorldType WorldType,
	const FBattleSidestepPlan& Plan)
{
	constexpr EBattleSimulationWorldType ActualWorld =
		EBattleSimulationWorldType::PlayerActualEnemyActual;

	// 실제 전투 World는 이 함수에서 변경하지 않는다.
	if (WorldType == ActualWorld ||
		GetGridHeight() != 1 ||
		!FMath::IsFinite(Plan.ActualAngleDegrees) ||
		!IsValid(BattleGridGeneratorComponent.Get()))
	{
		return false;
	}

	// 1. 회전 후 전투축 계산
	FTransform NewAxisTransform;

	if (!BuildRotatedLinearAxisTransform(
		WorldType,
		Plan.PivotLocation,
		Plan.ActualAngleDegrees,
		NewAxisTransform))
	{
		return false;
	}

	// 2. 경기장 경계 기준으로 새 그리드 범위 계산
	const float BoundaryMargin =
		BattleGridGeneratorComponent->GetArenaBoundaryMargin();

	FBattleLinearIndexRange NewRange;
	int32 CoordShiftX = 0;

	if (!TryCalculateRotatedLinearRange(
		WorldType,
		NewAxisTransform,
		BoundaryMargin,
		NewRange,
		CoordShiftX))
	{
		return false;
	}

	// 회전 적용 전 그리드 범위
	const FBattleGridState* OldState = GridStates.Find(WorldType);

	if (OldState)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[SidestepGrid] Before: World=%d, Min=%d, Max=%d, Count=%d"),
			static_cast<int32>(WorldType),
			OldState->LinearIndexRange.MinAxisIndex,
			OldState->LinearIndexRange.MaxAxisIndex,
			OldState->Cells.Num()
		);
	}

	// 회전 후 새로 계산된 그리드 범위
	UE_LOG(LogTemp, Warning,
		TEXT("[SidestepGrid] Calculated: Min=%d, Max=%d, Count=%d"),
		NewRange.MinAxisIndex,
		NewRange.MaxAxisIndex,
		NewRange.GetCellCount()
	);
	
	// 3. Simulation World의 그리드만 변경
	if (!ApplyRotatedLinearSimulationGrid(
		WorldType,
		NewAxisTransform,
		NewRange))
	{
		return false;
	}
	// 계산된 Simulation 그리드에 맞춰 실제 메시 배치
	if (!ApplyWorldGridVisuals(WorldType))
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[Sidestep] Failed to update grid visuals. World=%d"),
			static_cast<int32>(WorldType));

		return false;
	}
	
	const FBattleGridState* UpdatedState = GridStates.Find(WorldType);

	if (UpdatedState)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[SidestepGrid] After: World=%d, Min=%d, Max=%d, Count=%d"),
			static_cast<int32>(WorldType),
			UpdatedState->LinearIndexRange.MinAxisIndex,
			UpdatedState->LinearIndexRange.MaxAxisIndex,
			UpdatedState->Cells.Num()
		);
	}
	return true;
}

bool ABattleGridManager::ApplyLinearAxisTransformToTiles(const FTransform& NewAxisTransform)
{
	// 실제 전투 월드의 그리드 상태
    FBattleGridState* State = GridStates.Find(
        EBattleSimulationWorldType::PlayerActualEnemyActual
    );

    if (!State || !State->LinearIndexRange.IsValid())
    {
        return false;
    }

    const int32 CellCount =
        State->LinearIndexRange.GetCellCount();

    if (State->Cells.Num() != CellCount)
    {
        return false;
    }

    const float GridSpacing =
        GetLayoutSettings().GridSpacingX;

    if (GridSpacing <= KINDA_SMALL_NUMBER)
    {
        return false;
    }

    // ------------------------------------------
    // 1. 변경할 모든 타일의 위치를 먼저 계산
    // ------------------------------------------

    TArray<FVector> NewTileLocations;
    NewTileLocations.Reserve(CellCount);

    for (int32 X = 0; X < CellCount; ++X)
    {
        const FBattleGridCell& Cell = State->Cells[X];

        if (!IsValid(Cell.TileActor.Get()) ||
            Cell.GridCoord != FHexOffsetCoord(X, 0))
        {
            return false;
        }

        const int32 AxisIndex =
            State->LinearIndexRange.MinAxisIndex + X;

        const FVector LocalLocation(
            AxisIndex * GridSpacing,
            0.0f,
            0.0f
        );

        NewTileLocations.Add(
            NewAxisTransform.TransformPosition(
                LocalLocation
            )
        );
    }

    // 생성할 때 사용했던 타일 회전 보정 유지
    const FRotator NewTileRotation =
        NewAxisTransform.GetRotation().Rotator() +
        GetLayoutSettings().TileRotation;

    // ------------------------------------------
    // 2. 전투축 갱신
    // ------------------------------------------

    State->AxisTransform = NewAxisTransform;

    // ------------------------------------------
    // 3. 실제 타일 Transform 갱신
    // ------------------------------------------

    for (int32 X = 0; X < CellCount; ++X)
    {
        FBattleGridCell& Cell = State->Cells[X];

        ABattleGridTile* Tile = Cell.TileActor.Get();

        Tile->SetActorLocationAndRotation(
            NewTileLocations[X],
            NewTileRotation,
            false,
            nullptr,
            ETeleportType::TeleportPhysics
        );

        // CenterPointComponent 위치를 기준으로 갱신
        Cell.WorldLocation =
            Tile->GetGridCenterWorldLocation();
    }

    return true;
}

bool ABattleGridManager::ApplyRotatedLinearGrid(const FTransform& NewAxisTransform,
	const FBattleLinearIndexRange& NewRange)
{
	constexpr EBattleSimulationWorldType ActualWorld =
        EBattleSimulationWorldType::PlayerActualEnemyActual;

    const FBattleGridState* OldActual =
        GridStates.Find(ActualWorld);

    if (!OldActual ||
        !OldActual->LinearIndexRange.IsValid() ||
        !NewRange.IsValid() ||
        !NewAxisTransform.IsValid() ||
        !IsValid(BattleGridGeneratorComponent.Get()) ||
        GetGridHeight() != 1)
    {
        return false;
    }

    // 1. 모든 World의 새 셀 배열을 먼저 준비
    TMap<EBattleSimulationWorldType, TArray<FBattleGridCell>>
        PreparedStates;

	for (const auto& Entry : GridStates)
	{
		// 실제 전투 World만 갱신 대상으로 사용
		if (Entry.Key != ActualWorld)
		{
			continue;
		}

		if (Entry.Value.Cells.IsEmpty())
		{
			continue;
		}

        TArray<FBattleGridCell> NewCells;

        if (!TryBuildReindexedLinearCells(
            Entry.Key,
            NewRange,
            NewCells))
        {
            return false;
        }

        PreparedStates.Add(
            Entry.Key,
            MoveTemp(NewCells)
        );
    }

    TArray<FBattleGridCell>* PreparedActual =
        PreparedStates.Find(ActualWorld);

    if (!PreparedActual)
    {
        return false;
    }

    // 새 타일 생성에 실패하면 이 배열만 정리
    TArray<ABattleGridTile*> SpawnedTiles;

    const auto DestroyNewTiles = [&SpawnedTiles]()
    {
        for (ABattleGridTile* Tile : SpawnedTiles)
        {
            if (IsValid(Tile))
            {
                Tile->Destroy();
            }
        }
    };

    // 2. 확장된 구간의 타일만 생성
    for (int32 X = 0; X < PreparedActual->Num(); ++X)
    {
        FBattleGridCell& Cell = (*PreparedActual)[X];

        if (IsValid(Cell.TileActor.Get()))
        {
            continue;
        }

        const int32 AxisIndex =
            NewRange.MinAxisIndex + X;

        ABattleGridTile* NewTile =
            BattleGridGeneratorComponent->SpawnLinearTile(
                Cell.GridCoord,
                AxisIndex,
                NewAxisTransform
            );

        if (!IsValid(NewTile))
        {
            DestroyNewTiles();
            return false;
        }

        SpawnedTiles.Add(NewTile);
        Cell.TileActor = NewTile;
    }

	// 실제 전투 World의 타일 참조만 갱신
	for (int32 X = 0; X < PreparedActual->Num(); ++X)
	{
		(*PreparedActual)[X].TileActor =
			(*PreparedActual)[X].TileActor;
	}

    // 3. 범위에서 제외될 기존 타일 확인
    TArray<ABattleGridTile*> TilesToRemove;

    const FBattleLinearIndexRange OldRange =
        OldActual->LinearIndexRange;

    for (int32 X = 0; X < OldActual->Cells.Num(); ++X)
    {
        const int32 AxisIndex =
            OldRange.MinAxisIndex + X;

        if (AxisIndex < NewRange.MinAxisIndex ||
            AxisIndex > NewRange.MaxAxisIndex)
        {
            ABattleGridTile* Tile =
                OldActual->Cells[X].TileActor.Get();

            if (IsValid(Tile))
            {
                TilesToRemove.AddUnique(Tile);
            }
        }
    }

    // 실패 시 되돌리기 위한 이전 상태 보관
    struct FOriginalTileState
    {
        TWeakObjectPtr<ABattleGridTile> Tile;
        FTransform Transform;
        FHexOffsetCoord Coord;
    };

    TArray<FOriginalTileState> OriginalTiles;

    for (const FBattleGridCell& Cell : OldActual->Cells)
    {
        ABattleGridTile* Tile = Cell.TileActor.Get();

        if (!IsValid(Tile))
        {
            continue;
        }

        FOriginalTileState Original;
        Original.Tile = Tile;
        Original.Transform = Tile->GetActorTransform();
        Original.Coord = Tile->GetGridCoord();

        OriginalTiles.Add(Original);
    }

    const TMap<EBattleSimulationWorldType, FBattleGridState>
        PreviousStates = GridStates;

    // 4. 기존 Targeting 표시 제거
    ClearAllTargetIndicators();

	// 5. 실제 전투 World의 범위와 전투축만 갱신
	for (auto& Entry : GridStates)
	{
		if (Entry.Key != ActualWorld)
		{
			continue;
		}
        TArray<FBattleGridCell>* Prepared =
            PreparedStates.Find(Entry.Key);

        if (!Prepared)
        {
            continue;
        }

        Entry.Value.Cells = MoveTemp(*Prepared);
        Entry.Value.LinearIndexRange = NewRange;
        Entry.Value.AxisTransform = NewAxisTransform;
    }

    // 6. 실제 타일에 회전된 전투축 적용
    if (!ApplyLinearAxisTransformToTiles(NewAxisTransform))
    {
        // 상태 및 기존 타일 위치 복구
        GridStates = PreviousStates;

        for (const FOriginalTileState& Original : OriginalTiles)
        {
            if (ABattleGridTile* Tile = Original.Tile.Get())
            {
                Tile->SetActorTransform(
                    Original.Transform,
                    false,
                    nullptr,
                    ETeleportType::TeleportPhysics
                );

                Tile->SetGridCoord(Original.Coord);
            }
        }

        DestroyNewTiles();
        return false;
    }

    FBattleGridState* NewActual =
        GridStates.Find(ActualWorld);

	// 7. 실제 전투 World의 셀과 캐릭터 좌표만 갱신
	for (auto& Entry : GridStates)
	{
		if (Entry.Key != ActualWorld)
		{
			continue;
		}

		FBattleGridState& State = Entry.Value;

        if (State.Cells.IsEmpty())
        {
            continue;
        }

        for (int32 X = 0; X < State.Cells.Num(); ++X)
        {
            FBattleGridCell& Cell = State.Cells[X];
            const FBattleGridCell& ActualCell =
                NewActual->Cells[X];

            Cell.TileActor = ActualCell.TileActor;
            Cell.WorldLocation = ActualCell.WorldLocation;

            ABattleGridTile* Tile =
                ActualCell.TileActor.Get();

            if (!IsValid(Tile))
            {
                continue;
            }

            // 실제 타일 좌표도 새 범위에 맞춰 변경
            Tile->SetGridCoord(Cell.GridCoord);

            if (!Cell.bOccupied)
            {
                continue;
            }

            AActor* Occupant = Cell.OccupyingActor.Get();

            if (!IsValid(Occupant))
            {
                continue;
            }

            if (ABattleCharacterBase* Character =
                    Cast<ABattleCharacterBase>(Occupant))
            {
                Character->SetCharacterPosition(
                    Cell.GridCoord
                );
            }

            // 이번 단계에서는 위치만 변경
            // 바라보는 방향과 이동 애니메이션은 추후 연결
            Occupant->SetActorLocation(
                Tile->GetCharacterSpawnTransform().GetLocation(),
                false,
                nullptr,
                ETeleportType::TeleportPhysics
            );
        }
    }

    // 8. 새 범위에서 제외된 타일 제거
    for (ABattleGridTile* Tile : TilesToRemove)
    {
        if (IsValid(Tile))
        {
            Tile->Destroy();
        }
    }

    return true;
}

bool ABattleGridManager::TryApplySidestepRotation(ABattleCharacterBase* MovingCharacter,
	ABattleCharacterBase* PivotCharacter, float RequestedAngleDegrees, FBattleSidestepPlan& OutPlan)
{
	OutPlan = FBattleSidestepPlan{};

    constexpr EBattleSimulationWorldType ActualWorld =
        EBattleSimulationWorldType::PlayerActualEnemyActual;

    if (GetGridHeight() != 1 ||
        !IsValid(MovingCharacter) ||
        !IsValid(PivotCharacter) ||
        MovingCharacter == PivotCharacter ||
        !IsValid(BattleGridGeneratorComponent.Get()))
    {
        return false;
    }

    // ==========================================
    // 1. 실제 전투 월드의 캐릭터 점유 확인
    // ==========================================

    const FHexOffsetCoord MovingCoord =
        MovingCharacter->GetCharacterCoord();

    const FHexOffsetCoord PivotCoord =
        PivotCharacter->GetCharacterCoord();

    const FBattleGridCell* MovingCell =
        GetCellByCoord(ActualWorld, MovingCoord);

    const FBattleGridCell* PivotCell =
        GetCellByCoord(ActualWorld, PivotCoord);

    if (!MovingCell || !PivotCell ||
        MovingCell->OccupyingActor.Get() != MovingCharacter ||
        PivotCell->OccupyingActor.Get() != PivotCharacter)
    {
        return false;
    }

    // 기존 전투축 기준의 정확한 타일 위치 사용
    const FVector MovingStartLocation =
        GetWorldLocationByCoord(MovingCoord);

    const FVector PivotLocation =
        GetWorldLocationByCoord(PivotCoord);

    const float BoundaryMargin =
        BattleGridGeneratorComponent->GetArenaBoundaryMargin();

    // ==========================================
    // 2. 횡이동 회전 계획 계산
    // ==========================================

    FBattleSidestepPlan Plan;

    if (!TryBuildSidestepPlan(
        PivotLocation,
        MovingStartLocation,
        RequestedAngleDegrees,
        BoundaryMargin,
        Plan))
    {
        return false;
    }

    // ==========================================
    // 3. 실제 도달 가능한 각도로 전투축 계산
    // ==========================================

    FTransform NewAxisTransform;

    if (!BuildRotatedLinearAxisTransform(
        ActualWorld,
        PivotLocation,
        Plan.ActualAngleDegrees,
        NewAxisTransform))
    {
        return false;
    }

    // ==========================================
    // 4. 회전 후 그리드 범위 계산
    // ==========================================

    FBattleLinearIndexRange NewRange;
    int32 CoordShiftX = 0;

    
	if (!TryCalculateRotatedLinearRange(
		ActualWorld,
		NewAxisTransform,
		BoundaryMargin,
		NewRange,
		CoordShiftX))
	{
		return false;
	}

    // ==========================================
    // 5. 실제 그리드에 회전 적용
    // ==========================================

    if (!ApplyRotatedLinearGrid(
        NewAxisTransform,
        NewRange))
    {
        return false;
    }

    // 적용이 완료된 경우에만 결과 반환
    OutPlan = Plan;

    return true;
}

bool ABattleGridManager::GetArenaGridIndexRange(const FVector& AxisOrigin, const FVector& AxisDirection, float Margin,
                                                int32& OutMinGridIndex, int32& OutMaxGridIndex) const
{
	OutMinGridIndex = 0;
	OutMaxGridIndex = 0;

	// 현재 그리드 간격
	const float GridSpacing =
		GetLayoutSettings().GridSpacingX;

	if (GridSpacing <= KINDA_SMALL_NUMBER)
	{
		return false;
	}

	float MinDistance = 0.0f;
	float MaxDistance = 0.0f;

	// 경기장 양쪽 경계까지 거리 계산
	if (!GetArenaAxisRange(
		AxisOrigin,
		AxisDirection,
		Margin,
		MinDistance,
		MaxDistance))
	{
		return false;
	}

	// 경계 내부에 들어가는 칸 번호 계산
	OutMinGridIndex = FMath::CeilToInt(
		MinDistance / GridSpacing
	);

	OutMaxGridIndex = FMath::FloorToInt(
		MaxDistance / GridSpacing
	);

	return OutMinGridIndex <= OutMaxGridIndex;
}

void ABattleGridManager::CheckArenaBounds()
{
	if (!IsValid(ArenaBounds.Get()))
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[BattleGridManager] ArenaBounds is not assigned."));
	}
	else
	{
		UE_LOG(LogTemp, Log,
			TEXT("[BattleGridManager] ArenaBounds connected: %s"),
			*GetNameSafe(ArenaBounds.Get()));
	}
	
	if (IsValid(ArenaBounds.Get()))
	{
		const UStaticMeshComponent* BoundaryMesh = ArenaBounds->GetBoundaryMesh();

		if (IsValid(BoundaryMesh))
		{
			const FVector AxisOrigin = BoundaryMesh->Bounds.Origin;

			const FVector AxisDirection = GetActorForwardVector().GetSafeNormal2D();

			int32 MinIndex = 0;
			int32 MaxIndex = 0;

			if (GetArenaGridIndexRange(
				AxisOrigin,
				AxisDirection,
				100.0f,
				MinIndex,
				MaxIndex))
			{
				// 실제 전투 그리드 상태 가져오기
				FBattleGridState& ActualState = GridStates.FindOrAdd(
					EBattleSimulationWorldType::PlayerActualEnemyActual
				);

				// 경기장 경계에서 계산한 인덱스 저장
				ActualState.LinearIndexRange.MinAxisIndex = MinIndex;
				ActualState.LinearIndexRange.MaxAxisIndex = MaxIndex;

				// 변환 기능 테스트
				FHexOffsetCoord TestCoord;

				if (ActualState.LinearIndexRange.TryToGridCoord(
					-1, TestCoord))
				{
					UE_LOG(LogTemp, Warning,
						TEXT("[LinearGrid] AxisIndex=-1 -> Coord=(%d,%d)"),
						TestCoord.X,
						TestCoord.Y
					);
				}
			}
			else
			{
				UE_LOG(LogTemp, Error,
					TEXT("[BattleGridManager] Failed to calculate grid index range."));
			}
		}
	}
}

void ABattleGridManager::ClearExtraGridVisualTiles()
{
	for (const TObjectPtr<ABattleGridTile>& TileRef :
		 ExtraGridVisualTiles)
	{
		ABattleGridTile* Tile = TileRef.Get();

		if (IsValid(Tile))
		{
			Tile->Destroy();
		}
	}

	ExtraGridVisualTiles.Reset();
}

bool ABattleGridManager::HasWorldState(EBattleSimulationWorldType WorldType) const
{
	const FBattleGridState* State = GridStates.Find(WorldType);
	return State && !State->Cells.IsEmpty();
}

bool ABattleGridManager::ResetSimulationWorldStateFromActual(EBattleSimulationWorldType WorldType, const TMap<TObjectPtr<ABattleCharacterBase>, TObjectPtr<ABattleSimulationCharacter>>& SimulationCharacterMap)
{
	if (WorldType == EBattleSimulationWorldType::PlayerActualEnemyActual || SimulationCharacterMap.IsEmpty()) return false;
	const FBattleGridState* ActualState = GridStates.Find(EBattleSimulationWorldType::PlayerActualEnemyActual);
	if (!ActualState || ActualState->Cells.IsEmpty()) return false;

	FBattleGridState RuntimeState;

	// 실제 전투 그리드의 셀 정보를 Simulation에 복사
	RuntimeState.Cells = ActualState->Cells;

	RuntimeState.LinearIndexRange = ActualState->LinearIndexRange;

	// 전투축 상태 복사
	RuntimeState.AxisTransform = ActualState->AxisTransform;

	for (const TPair<TObjectPtr<ABattleCharacterBase>, TObjectPtr<ABattleSimulationCharacter>>& Pair : SimulationCharacterMap)
	{
		ABattleCharacterBase* SourceCharacter = Pair.Key.Get();
		ABattleSimulationCharacter* SimulationCharacter = Pair.Value.Get();
		if (!IsValid(SourceCharacter) || !IsValid(SimulationCharacter)) return false;
		bool bReplaced = false;
		for (FBattleGridCell& Cell : RuntimeState.Cells)
		{
			if (Cell.OccupyingActor != SourceCharacter) continue;
			Cell.OccupyingActor = SimulationCharacter;
			Cell.bOccupied = true;
			bReplaced = true;
			break;
		}
		if (!bReplaced) return false;
	}

	GridStates.Add(WorldType, MoveTemp(RuntimeState));
	return true;
}

void ABattleGridManager::RemoveWorldState(EBattleSimulationWorldType WorldType)
{
	constexpr EBattleSimulationWorldType ActualWorld = EBattleSimulationWorldType::PlayerActualEnemyActual;

	if (WorldType == ActualWorld)
	{
		return;
	}

	// Simulation 상태만 제거한다.
	// 실제 타일 Actor는 삭제하지 않는다.
	GridStates.Remove(WorldType);
}
