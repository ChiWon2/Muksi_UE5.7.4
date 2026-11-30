#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Muksi/Contents/Battle/Hex/HexOffsetCoord.h"
#include "Muksi/Contents/Battle/Grid/Core/BattleGridCell.h"
#include "Muksi/Contents/Battle/Grid/Core/BattleGridState.h"
#include "Muksi/Contents/Battle/Simulation/Data/BattleSimulationTypes.h"

#include "Muksi/Contents/Battle/Grid/Generator/BattleGridTileGeneratorComponent.h"
#include "Muksi/Contents/Battle/Grid/Navigation/BattleGridNavigationComponent.h"
#include "Muksi/Contents/Battle/Grid/Presentation/BattleGridIndicatorComponent.h"
#include "Muksi/Contents/Battle/Grid/Movement/BattleGridMoveTypes.h"
#include "Muksi/Contents/Battle/Targeting/CardData/LinearTargetingData.h"
#include "Muksi/Contents/Battle/Grid/BattleSidestepPlan.h"
#include "BattleGridManager.generated.h"

class ABattleGridTile;
class ABattleCharacterBase;
class ABattleSimulationCharacter;
class ABattleArenaBounds;


UCLASS()
class MUKSI_API ABattleGridManager : public AActor
{
	GENERATED_BODY()
	friend class UBattleGridNavigationComponent;
	friend class UBattleGridTileGeneratorComponent;
	friend class UBattleGridIndicatorComponent;

public:
	ABattleGridManager();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnConstruction(const FTransform& Transform) override;

protected:
	UPROPERTY(Transient)
	TMap<EBattleSimulationWorldType, FBattleGridState> GridStates;

protected:
	UPROPERTY(EditAnywhere, Category = "BattleGrid") FHexOffsetCoord PlayerStartPoint = FHexOffsetCoord(0, 0);
	UPROPERTY(EditAnywhere, Category = "BattleGrid") FHexOffsetCoord EnemyStartPoint = FHexOffsetCoord(4, 4);


	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "BattleGrid")
	TObjectPtr<UBattleGridTileGeneratorComponent> BattleGridGeneratorComponent = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "BattleGrid")
	TObjectPtr<UBattleGridIndicatorComponent> BattleGridIndicatorComponent = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "BattleGrid")
	TObjectPtr<UBattleGridNavigationComponent> BattleGridNavigationComponent = nullptr;

public:
	UFUNCTION(BlueprintPure, Category = "BattleGrid")
	UBattleGridTileGeneratorComponent* GetBattleGridGeneratorComponent() const { return BattleGridGeneratorComponent; }
	UFUNCTION(BlueprintPure, Category = "BattleGrid")
	UBattleGridIndicatorComponent* GetBattleGridIndicatorComponent() const { return BattleGridIndicatorComponent; }
	UFUNCTION(BlueprintPure, Category = "BattleGrid")
	UBattleGridNavigationComponent* GetNavigationComponent() const { return BattleGridNavigationComponent; }

public:
	bool IsValidCoord(const FHexOffsetCoord& Coord) const;
	int32 CoordToIndex(const FHexOffsetCoord& Coord) const;
	ABattleGridTile* GetTileActorByCoord(const FHexOffsetCoord& Coord) const;
	const FBattleGridCell* GetCellByCoord(EBattleSimulationWorldType WorldType, const FHexOffsetCoord& Coord) const;
	void GetCharactersAtCoords(EBattleSimulationWorldType WorldType, const TArray<FHexOffsetCoord>& Coords, TArray<TObjectPtr<ABattleCharacterBase>>& OutCharacters) const;

	FTransform GetTransformToPosition(const FHexOffsetCoord& InPosition);
	FVector GetWorldLocationByCoord(const FHexOffsetCoord& Coord) const;
	UFUNCTION(BlueprintPure, Category = "Battle|Grid")
	FVector GetGridCenterWorldLocation() const;
	bool GetPresentationWorldLocationByCoord(const FHexOffsetCoord& Coord, FVector& OutWorldLocation) const;
	bool GetPresentationCoordFromHit(const FHitResult& HitResult, FHexOffsetCoord& OutCoord) const;


public:
	const FBattleGridLayoutSettings& GetLayoutSettings() const;
	int32 GetGridWidth() const;
	int32 GetGridHeight() const;

public:
	const TArray<FBattleGridCell>& GetGridCells(EBattleSimulationWorldType WorldType) const;
	bool HasWorldState(EBattleSimulationWorldType WorldType) const;
	bool ResetSimulationWorldStateFromActual(EBattleSimulationWorldType WorldType, const TMap<TObjectPtr<ABattleCharacterBase>, TObjectPtr<ABattleSimulationCharacter>>& SimulationCharacterMap);
	void RemoveWorldState(EBattleSimulationWorldType WorldType);
public:
	UFUNCTION(BlueprintCallable, Category = "Battle|Character") 
	void PlaceCharacter(EBattleSimulationWorldType WorldType, ABattleCharacterBase* CharacterBase, const FHexOffsetCoord& InPoint);
	/**
	 * 캐릭터의 Grid 점유, 논리 좌표(CurrentPosition), 월드 위치를 한 번에 갱신한다.
	 * 이동/넉백/텔레포트처럼 캐릭터 좌표가 변하는 로직은 이 함수를 사용한다.
	 */
	UFUNCTION(BlueprintCallable, Category = "Battle|Grid")
	FBattleGridMoveResult ExecuteGridMove(const FBattleGridMoveRequest& Request);
	bool ExecuteGridMovePair(const FBattleGridMoveRequest& FirstRequest,const FBattleGridMoveRequest& SecondRequest);


	/** 일반 Actor용 이동. ABattleCharacterBase이면 ExecuteGridMove로 위임한다. */
	UFUNCTION(BlueprintCallable, Category = "Battle|Grid")
	bool MoveActorOnGrid(EBattleSimulationWorldType WorldType, AActor* Actor, const FHexOffsetCoord& FromCoord, const FHexOffsetCoord& ToCoord);
	void GenerateGrid();
	void ClearGrid();

public:
	UFUNCTION(BlueprintPure, Category = "Battle|Grid") float GetAdjacentTileCenterDistance();
	UFUNCTION(BlueprintPure, Category = "Battle|Grid") float GetWorldRadiusByGridRange(int32 GridRange, bool bIncludeOuterTileRadius = true);
public:
	UFUNCTION() bool CheckGridInRange(const FHexOffsetCoord& A, const FHexOffsetCoord& B, int32 Range);

	UFUNCTION(BlueprintCallable, Category = "Battle|Grid") 
	TArray<FHexOffsetCoord> GetHexNeighbors(const FHexOffsetCoord& Coord) const;
	UFUNCTION(BlueprintCallable, Category = "Battle|Grid") TArray<FHexOffsetCoord> 
	GetMovableCoords(EBattleSimulationWorldType WorldType, const FHexOffsetCoord& StartCoord, int32 MoveRange);
	UFUNCTION(BlueprintCallable, Category = "Battle|Grid") bool 
	SetOccupied(EBattleSimulationWorldType WorldType, const FHexOffsetCoord& Coord, AActor* Actor);
	UFUNCTION(BlueprintCallable, Category = "Battle|Grid") 
	bool ClearOccupied(EBattleSimulationWorldType WorldType, const FHexOffsetCoord& Coord);


	void SetTargetIndicators(const TArray<FHexOffsetCoord>& Coords);
	void ClearAllTargetIndicators();

private:
	FBattleGridCell* GetMutableCellByCoord(EBattleSimulationWorldType WorldType, const FHexOffsetCoord& Coord);
	TArray<FBattleGridCell>& GetMutableGridCells(EBattleSimulationWorldType WorldType);
	
	//일자 그리드 기능----------------------------------------------------------------------------------------------------
public:
	bool ApplyWorldGridVisuals(EBattleSimulationWorldType WorldType);
	
	UFUNCTION(BlueprintPure, Category = "Battle|Grid|Arena")
	ABattleArenaBounds* GetArenaBounds() const
	{
		return ArenaBounds.Get();
	}
	

	//현재 전투축을 기준으로 경기장 내부의 유효 거리 계산
	bool GetArenaAxisRange(
		const FVector& AxisOrigin,		//전투축 기준 월드 위치
		const FVector& AxisDirection,	//전투축 방향
		float Margin,					//경기장 외곽에서 확보할 여유 거리
		float& OutMinDistance,			//음수 방향 거리
		float& OutMaxDistance			//양수 방향 거리
	) const;
	

	//상대를 회전축으로 횡이동 목적지가 경기장 내부인지 검사용
	bool IsSidestepDestinationInsideArena(
		const FVector& PivotLocation,	//PivotLocation 회전 중심 (상대 위치)
		const FVector& TargetLocation,	//TargetLocation 회전 후 이동자 위치
		float Margin					//Margin 경기장 경계에서 확보할 거리
	) const;
	
	
	bool TryBuildSidestepPlan(
		const FVector& PivotLocation,
		const FVector& MovingStartLocation,
		float RequestedAngleDegrees,
		float BoundaryMargin,
		FBattleSidestepPlan& OutPlan
	) const;
	
	
	bool TryBuildSidestepExecutionPlan(
		EBattleSimulationWorldType WorldType,
		const ABattleCharacterBase* MovingCharacter,
		EBattleSidestepDirection Direction,
		FBattleSidestepPlan& OutPlan
	) const;
	
	bool BuildSidestepPreviewTileTransforms(
	const FBattleSidestepPlan& Plan,
	TArray<FTransform>& OutValidTransforms,
	TArray<FTransform>& OutInvalidTransforms
) const;
	
	bool BuildRotatedLinearAxisTransform(
	EBattleSimulationWorldType WorldType,
	const FVector& PivotLocation,
	float RotationDegrees,
	FTransform& OutAxisTransform
) const;
	
	
	bool TryCalculateRotatedLinearRange(
	EBattleSimulationWorldType WorldType,
	const FTransform& NewAxisTransform,
	float BoundaryMargin,
	FBattleLinearIndexRange& OutNewRange,
	int32& OutCoordShiftX
	) const;
	
	
	
	bool TryBuildReindexedLinearCells(
		EBattleSimulationWorldType WorldType,
		const FBattleLinearIndexRange& NewRange,
		TArray<FBattleGridCell>& OutCells
	) const;
	
	bool ApplyRotatedLinearSimulationGrid(
	EBattleSimulationWorldType WorldType,
	const FTransform& NewAxisTransform,
	const FBattleLinearIndexRange& NewRange
);
	
	// Simulation World에만 횡이동 회전 적용
	bool TryApplySimulationSidestepRotation(
		EBattleSimulationWorldType WorldType,
		const FBattleSidestepPlan& Plan
	);

	//새로운 전투축을 적용
	//AxisTransform 갱신, 타일 Actor 위치 및 회전 갱신, Cell.WorldLocation 갱신
	bool ApplyLinearAxisTransformToTiles(const FTransform& NewAxisTransform);
	

	//회전한 전투축, 새 인덱스 범위를 실제 그리드에 적용
	bool ApplyRotatedLinearGrid(
		const FTransform& NewAxisTransform,
		const FBattleLinearIndexRange& NewRange
	);
	

	//실제 전투 월드에서 횡이동 회전 적용
	bool TryApplySidestepRotation(
		ABattleCharacterBase* MovingCharacter,
		ABattleCharacterBase* PivotCharacter,
		float RequestedAngleDegrees,
		FBattleSidestepPlan& OutPlan
	);
	//true -> 회전 결과를 그리드에 정상적으로 적용
	//false -> 적용 실패
	
	
	/**
 * 경기장 경계를 기준으로
 * 일자형 그리드의 최소/최대 칸 인덱스를 계산한다.
 */
	bool GetArenaGridIndexRange(
		const FVector& AxisOrigin,
		const FVector& AxisDirection,
		float Margin,
		int32& OutMinGridIndex,
		int32& OutMaxGridIndex
	) const;
	
	float GetSidestepDistanceCm() const
	{
		return SidestepDistanceCm;
	}
protected:
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Battle|Grid|Arena")
	TObjectPtr<ABattleArenaBounds> ArenaBounds = nullptr;
	
	void CheckArenaBounds();
private:
	UPROPERTY(EditDefaultsOnly, Category = "Battle|Sidestep", meta = (ClampMin = "1.0", UIMin = "1.0"))
	float SidestepDistanceCm = 100.0f;
	// 실제 전투 그리드보다 표시할 셀이 많을 때 사용하는 추가 타일
	UPROPERTY(Transient)
	TArray<TObjectPtr<ABattleGridTile>> ExtraGridVisualTiles;

	// 추가 표시용 타일 정리
	void ClearExtraGridVisualTiles();
	//------------------------------------------------------------------------------------------------------------------
};
