// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BattleArenaBounds.generated.h"

class USceneComponent;
class UStaticMeshComponent;

UCLASS()
class MUKSI_API ABattleArenaBounds : public AActor
{
	GENERATED_BODY()
public:
	ABattleArenaBounds();

protected:
	virtual void BeginPlay() override;

	// 경기장 경계 디버그 표시
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle|Arena|Debug")
	bool bDebugDrawAxisRange = false;

	// 경기장 경계에서 확보할 여유 거리
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle|Arena|Debug", meta = (ClampMin = "0.0"))
	float DebugMargin = 100.0f;
	
protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Battle|Arena")
	TObjectPtr<USceneComponent> ArenaRoot;

	// 경기장 경계 Mesh
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Battle|Arena")
	TObjectPtr<UStaticMeshComponent> BoundaryMesh;

public:
	UStaticMeshComponent* GetBoundaryMesh() const
	{
		return BoundaryMesh;
	}
	// 경기장 경계 검출에 사용할 Trace Channel
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle|Arena|Trace")
	TEnumAsByte<ECollisionChannel> BoundaryTraceChannel = ECC_GameTraceChannel1;

	// 전투축의 양쪽 경계까지 거리 계산
	bool GetAxisRange(
		const FVector& AxisOrigin,
		const FVector& AxisDirection,
		float Margin,
		float& OutMinDistance,
		float& OutMaxDistance
	) const;

};
