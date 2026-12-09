#pragma once

#include "CoreMinimal.h"
#include "Muksi/Contents/Battle/Data/MuksiBattleMoveType.h"
#include "Muksi/Contents/Battle/Execution/Data/BattleExecutionTypes.h"
#include "MoveExecutionData.generated.h"


UENUM(BlueprintType)
enum class EMuksiBattleMoveEncounterPolicy : uint8
{
	// 중간에 캐릭터가 있으면 바로 앞에서 멈춤
	StopBefore UMETA(DisplayName = "Stop Before"),

	// 중간에 있는 캐릭터를 통과
	PassThrough UMETA(DisplayName = "Pass Through"),

	// 처음 만난 캐릭터를 붙잡고 함께 전진
	GrabAndCarry UMETA(DisplayName = "Grab And Carry")
};

UENUM(BlueprintType)
enum class EMuksiBattleMoveMode : uint8
{
	SpeedBased UMETA(DisplayName = "Speed Based"),
	NotifyBased UMETA(DisplayName = "Notify Based"),
	Teleport UMETA(DisplayName = "Teleport")
};

USTRUCT(BlueprintType)
struct FMoveExecutionData : public FBattleExecutionData
{
	GENERATED_BODY()

	/*UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement")
	EMuksiBattleMoveType MoveType = EMuksiBattleMoveType::None;*/
	
	// 이동 시간 결정 방식
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement")
	EMuksiBattleMoveMode  MoveMode  = EMuksiBattleMoveMode ::SpeedBased;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Ground", meta = (
		EditCondition = "MoveMode == EMuksiBattleMoveMode::SpeedBased",
		EditConditionHides,
		ClampMin = "0.0"))
	float GroundMoveSpeed = 600.0f;
	
	// 이동 시작 Notify Key
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Ground", 
		meta = (EditCondition = "MoveMode == EMuksiBattleMoveMode::NotifyBased", EditConditionHides))
	FName StartNotifyKey = TEXT("MoveStart");
	// 이동 종료 Notify Key
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Ground",
		meta = (EditCondition = "MoveMode == EMuksiBattleMoveMode::NotifyBased", EditConditionHides))
	FName EndNotifyKey = TEXT("MoveEnd");
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Ground", meta = (EditCondition = "MoveMode != EMuksiBattleMoveMode::Teleport", EditConditionHides))
	EMuksiBattleMoveEncounterPolicy EncounterPolicy = EMuksiBattleMoveEncounterPolicy::StopBefore;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Ground", meta = (EditCondition = "MoveMode == EMuksiBattleMoveMode::SpeedBased", EditConditionHides))
	FName GroundPathEndSection = TEXT("Run_End");

	/*UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Jump", meta = (EditCondition = "MoveType == EMuksiBattleMoveType::Jump", EditConditionHides, ClampMin = "0.0"))
	float JumpDuration = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Jump", meta = (EditCondition = "MoveType == EMuksiBattleMoveType::Jump", EditConditionHides, ClampMin = "0.0"))
	float JumpArcHeight = 200.0f;*/
	
	UPROPERTY()
	float JumpDuration = 0.8f;

	UPROPERTY()
	float JumpArcHeight = 200.0f;
	
	// 지상 이동 방식인지 확인
	bool IsGroundMovement() const
	{
		return MoveMode == EMuksiBattleMoveMode::SpeedBased ||
			   MoveMode == EMuksiBattleMoveMode::NotifyBased;
	}
};