#pragma once

#include "CoreMinimal.h"
#include "Muksi/Contents/Battle/Hex/HexOffsetCoord.h"
#include "Muksi/Contents/Battle/Hex/HexGridMath.h"
#include "Muksi/Contents/Battle/Simulation/Data/BattleSimulationTypes.h"
#include "Components/ActorComponent.h"
#include "BattleGridNavigationComponent.generated.h"

class ABattleGridManager;
class ABattleCharacterBase;


UCLASS(ClassGroup = (Battle), meta = (BlueprintSpawnableComponent))
class MUKSI_API UBattleGridNavigationComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBattleGridNavigationComponent();

protected:
	virtual void BeginPlay() override;
public:

	UFUNCTION(BlueprintPure, Category = "Battle|Grid|Navigation")
	bool IsCellAvailable(EBattleSimulationWorldType WorldType, const FHexOffsetCoord& Coord, const AActor* IgnoredActor = nullptr) const;


	UFUNCTION(BlueprintCallable, Category = "Battle|Grid|Navigation")
	bool FindGroundPath(EBattleSimulationWorldType WorldType, const FHexOffsetCoord& StartCoord, const FHexOffsetCoord& DestinationCoord, TArray<FHexOffsetCoord>& OutPath, const AActor* MovingActor = nullptr) const;

	
	/**
	 * 1차원 그리드의 PassThrough 전용 경로 탐색.
	 *
	 * - 중간에 있는 캐릭터는 통과 가능
	 * - 이동 불가능한 지형은 통과 불가
	 * - 목적지는 비어 있어야 함
	 * - 시작 칸은 OutPath에 포함하지 않음
	 */
	bool FindLinearPassThroughPath(EBattleSimulationWorldType WorldType, const FHexOffsetCoord& StartCoord, const FHexOffsetCoord& DestinationCoord, TArray<FHexOffsetCoord>& OutPath) const;
	/**
	 * GrabAndCarry 이동 계획 계산.
	 *
	 * - 처음 만난 캐릭터를 붙잡을 대상으로 지정
	 * - 이동자는 DestinationCoord까지 이동
	 * - 붙잡힌 캐릭터는 이동자 앞 한 칸으로 이동
	 * - 모든 좌표는 경기장 경계 안에 있어야 함
	 * - 실제 이동과 점유 갱신은 수행하지 않음
 */
	bool FindLinearGrabAndCarryPlan(
	EBattleSimulationWorldType WorldType,
	const FHexOffsetCoord& StartCoord,
	const FHexOffsetCoord& DestinationCoord,
	const ABattleCharacterBase* MovingCharacter,
	TArray<FHexOffsetCoord>& OutPath,
	FHexOffsetCoord& OutMovingDestination,
	ABattleCharacterBase*& OutGrabbedCharacter,
	FHexOffsetCoord& OutGrabbedDestination
) const;

	UFUNCTION(BlueprintPure, Category = "Battle|Grid|Navigation")
	float GetCellMovementCost(EBattleSimulationWorldType WorldType, const FHexOffsetCoord& Coord) const;


	UFUNCTION(BlueprintPure, Category = "Battle|Grid|Navigation")
	float CalculateHexDistance(const FHexOffsetCoord& A, const FHexOffsetCoord& B) const;

	UFUNCTION(BlueprintPure, Category = "Battle|Grid|Navigation")
	ABattleGridManager* GetGridManager() const
	{
		return GridManager;
	}

	UFUNCTION(BlueprintCallable, Category = "Battle|Grid|Navigation")
	bool ConvertGridPathToWorldPath(const TArray<FHexOffsetCoord>& GridPath, TArray<FVector>& OutWorldPath) const;


	UFUNCTION(BlueprintPure, Category = "Battle|Grid|Navigation")
	bool GetGridWorldLocation(const FHexOffsetCoord& Coord, FVector& OutWorldLocation) const;

private:
	void CacheGridManager();

	bool ReconstructPath(const FHexOffsetCoord& StartCoord, const FHexOffsetCoord& DestinationCoord, const TMap<FHexOffsetCoord, FHexOffsetCoord>& CameFrom, TArray<FHexOffsetCoord>& OutPath) const;

	bool FindLowestScoreCoord(const TArray<FHexOffsetCoord>& OpenSet, const TMap<FHexOffsetCoord, float>& FScore, FHexOffsetCoord& OutCoord) const;

private:
	UPROPERTY(Transient)
	TObjectPtr<ABattleGridManager> GridManager = nullptr;

	UPROPERTY(EditAnywhere, Category = "Battle|Grid|Navigation")
	float DefaultMovementCost = 1.0f;

	UPROPERTY(EditAnywhere, Category = "Battle|Grid|Navigation")
	float MinimumMovementCost = 1.0f;
};
