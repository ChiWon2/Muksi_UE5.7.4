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

USTRUCT(BlueprintType)
struct FMoveExecutionData : public FBattleExecutionData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement")
	EMuksiBattleMoveType MoveType = EMuksiBattleMoveType::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement|Ground", meta = (EditCondition = "MoveType == EMuksiBattleMoveType::GroundPath", EditConditionHides, ClampMin = "0.0"))
	float GroundMoveSpeed = 600.0f;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly,Category = "Movement|Ground", meta = (EditCondition = "MoveType == EMuksiBattleMoveType::GroundPath", EditConditionHides))
	EMuksiBattleMoveEncounterPolicy EncounterPolicy = EMuksiBattleMoveEncounterPolicy::StopBefore;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement|Ground", meta = (EditCondition = "MoveType == EMuksiBattleMoveType::GroundPath", EditConditionHides))
	FName GroundPathEndSection = TEXT("Run_End");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement|Teleport", meta = (EditCondition = "MoveType == EMuksiBattleMoveType::Teleport", EditConditionHides))
	FName TeleportEndSection = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement|Jump", meta = (EditCondition = "MoveType == EMuksiBattleMoveType::Jump", EditConditionHides, ClampMin = "0.0"))
	float JumpDuration = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement|Jump", meta = (EditCondition = "MoveType == EMuksiBattleMoveType::Jump", EditConditionHides, ClampMin = "0.0"))
	float JumpArcHeight = 200.0f;
};