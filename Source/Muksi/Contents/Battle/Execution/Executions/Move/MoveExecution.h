#pragma once

#include "CoreMinimal.h"
#include "Muksi/Contents/Battle/Execution/Core/BattleExecution.h"
#include "Muksi/Contents/Battle/Execution/Executions/Move/MoveExecutionData.h"
#include "MoveExecution.generated.h"

class ABattleCharacterBase;
class ABattleGridManager;
class UBattleGridNavigationComponent;
class UMuksiBattleAnimationComponent;
class UMuksiBattleMovementComponent;

UCLASS(Blueprintable, EditInlineNew, DefaultToInstanced)
class MUKSI_API UMoveExecution : public UBattleExecution
{
	GENERATED_BODY()

public:
	virtual void Execute(const FBattleExecutionContext& Context, FBattleExecutionFinished OnFinished) override;
	virtual const UScriptStruct* GetExecutionDataStruct() const override;

private:
	void StartTeleportMovement();
	void StartJumpMovement();
	void StartGroundPathMovement();
	bool CalculateNotifyMoveDuration(float& OutDuration) const;

	bool ValidateDestination() const;
	bool CommitGridMovement();
	
	bool ResolveStopBeforeDestination();

	void HandleMovementFinished(bool bInterrupted);
	void RestoreStartWorldLocation();
	void RequestMovementEndAnimation();
	void FinishMoveExecution(bool bRequestEndAnimation = false);

private:
	UPROPERTY(Transient)
	TObjectPtr<ABattleCharacterBase> MovingCharacter = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<ABattleGridManager> GridManager = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UBattleGridNavigationComponent> NavigationComponent = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UMuksiBattleMovementComponent> MovementComponent = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UMuksiBattleAnimationComponent> AnimationComponent = nullptr;
	
	// GrabAndCarry 이동 계획이 생성되었는지
	bool bHasGrabAndCarryPlan = false;

	// GrabAndCarry에서 계산한 실제 이동 경로
	TArray<FHexOffsetCoord> GrabAndCarryPath;

	// 붙잡힌 캐릭터
	UPROPERTY(Transient)
	TObjectPtr<ABattleCharacterBase> GrabbedCharacter = nullptr;

	// 붙잡힌 캐릭터의 기존 좌표
	FHexOffsetCoord GrabbedStartCoord = FHexOffsetCoord::Invalid();

	// 붙잡힌 캐릭터의 최종 좌표
	FHexOffsetCoord GrabbedDestinationCoord = FHexOffsetCoord::Invalid();

	FMoveExecutionData CachedMoveData;

	FHexOffsetCoord StartCoord = FHexOffsetCoord(INDEX_NONE, INDEX_NONE);
	FHexOffsetCoord DestinationCoord = FHexOffsetCoord(INDEX_NONE, INDEX_NONE);
	EBattleSimulationWorldType GridWorldType = EBattleSimulationWorldType::PlayerActualEnemyActual;

	FBattleExecutionFinished CachedOnFinished;

	bool bHasMoveData = false;
};
