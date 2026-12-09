#pragma once

#include "CoreMinimal.h"
#include "BattleSidestepPlan.generated.h"

USTRUCT(BlueprintType)
struct FBattleSidestepPlan
{
	GENERATED_BODY()

	// 상대 위치 (회전 중심)
	UPROPERTY(BlueprintReadOnly, Category = "Battle|Sidestep")
	FVector PivotLocation = FVector::ZeroVector;

	// 이동자 시작 위치
	UPROPERTY(BlueprintReadOnly, Category = "Battle|Sidestep")
	FVector StartLocation = FVector::ZeroVector;

	// 요청한 목적지
	UPROPERTY(BlueprintReadOnly, Category = "Battle|Sidestep")
	FVector RequestedDestination = FVector::ZeroVector;

	// 실제 도달 가능한 목적지
	UPROPERTY(BlueprintReadOnly, Category = "Battle|Sidestep")
	FVector ActualDestination = FVector::ZeroVector;

	// 요청 회전각
	UPROPERTY(BlueprintReadOnly, Category = "Battle|Sidestep")
	float RequestedAngleDegrees = 0.0f;

	// 실제 회전각
	UPROPERTY(BlueprintReadOnly, Category = "Battle|Sidestep")
	float ActualAngleDegrees = 0.0f;

	// 요청 목적지가 경기장 내부인지
	UPROPERTY(BlueprintReadOnly, Category = "Battle|Sidestep")
	bool bRequestedDestinationInsideArena = false;

	// 목표 회전각까지 도달했는지
	UPROPERTY(BlueprintReadOnly, Category = "Battle|Sidestep")
	bool bReachedRequestedAngle = false;
};