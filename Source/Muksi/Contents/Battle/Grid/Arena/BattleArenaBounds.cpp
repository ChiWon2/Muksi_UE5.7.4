// Fill out your copyright notice in the Description page of Project Settings.


#include "Muksi/Contents/Battle/Grid/Arena/BattleArenaBounds.h"

#include "Engine/World.h"
#include "DrawDebugHelpers.h"

// Sets default values
ABattleArenaBounds::ABattleArenaBounds()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;

	// Root
	ArenaRoot = CreateDefaultSubobject<USceneComponent>(TEXT("ArenaRoot"));
	SetRootComponent(ArenaRoot);

	// 경기장 경계 Mesh
	BoundaryMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BoundaryMesh"));
	BoundaryMesh->SetupAttachment(ArenaRoot);

	// 게임 실행 중 Mesh 숨김
	BoundaryMesh->SetHiddenInGame(true);

	// 물리 충돌 없이 쿼리만 사용
	BoundaryMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);

	// 기본적으로 모든 채널 무시
	// 전용 ArenaBoundary 채널은 다음 단계에서 설정
	BoundaryMesh->SetCollisionResponseToAllChannels(ECR_Ignore);

	BoundaryMesh->SetGenerateOverlapEvents(false);
}

void ABattleArenaBounds::BeginPlay()
{
    Super::BeginPlay();
    if (!bDebugDrawAxisRange || !BoundaryMesh || !GetWorld())
    {
        return;
    }

    // 테스트용 전투축 기준점
    const FVector AxisOrigin = BoundaryMesh->Bounds.Origin;

    // 현재 Actor의 X축 방향
    const FVector AxisDirection =
        GetActorForwardVector().GetSafeNormal2D();

    float MinDistance = 0.0f;
    float MaxDistance = 0.0f;

    // 양쪽 경기장 경계 계산
    const bool bSuccess = GetAxisRange(
        AxisOrigin,
        AxisDirection,
        DebugMargin,
        MinDistance,
        MaxDistance
    );

    if (!bSuccess)
    {
        UE_LOG(LogTemp, Error,
            TEXT("[BattleArenaBounds] Failed to detect arena boundary"));

        // 경계 감지 실패 시 빨간색으로 방향 표시
        DrawDebugLine(
            GetWorld(),
            AxisOrigin - AxisDirection * 1000.0f,
            AxisOrigin + AxisDirection * 1000.0f,
            FColor::Red,
            false,
            30.0f,
            0,
            4.0f
        );

        return;
    }

    // 양쪽 유효 경계 위치
    const FVector MinLocation =
        AxisOrigin + AxisDirection * MinDistance;

    const FVector MaxLocation =
        AxisOrigin + AxisDirection * MaxDistance;

    // 전투축 표시
    DrawDebugLine(
        GetWorld(),
        MinLocation,
        MaxLocation,
        FColor::Green,
        false,
        30.0f,
        0,
        5.0f
    );

    // 양 끝 표시
    DrawDebugSphere(
        GetWorld(),
        MinLocation,
        25.0f,
        12,
        FColor::Blue,
        false,
        30.0f
    );

    DrawDebugSphere(
        GetWorld(),
        MaxLocation,
        25.0f,
        12,
        FColor::Blue,
        false,
        30.0f
    );

    UE_LOG(LogTemp, Log,
        TEXT("[BattleArenaBounds] Min: %.2f, Max: %.2f"),
        MinDistance,
        MaxDistance
    );
}

bool ABattleArenaBounds::GetAxisRange(const FVector& AxisOrigin, const FVector& AxisDirection, float Margin,
                                      float& OutMinDistance, float& OutMaxDistance) const
{
	OutMinDistance = 0.0f;
    OutMaxDistance = 0.0f;

    if (!IsValid(BoundaryMesh) || !GetWorld())
    {
        return false;
    }

    // 수평 방향만 사용
    const FVector Direction = AxisDirection.GetSafeNormal2D();

    if (Direction.IsNearlyZero())
    {
        return false;
    }

    // 경계 Mesh의 월드 Bounds
    const FBoxSphereBounds Bounds = BoundaryMesh->Bounds;

    // 벽의 중간 높이에서 검사
    const FVector TraceOrigin(
        AxisOrigin.X,
        AxisOrigin.Y,
        Bounds.Origin.Z
    );

    // Mesh의 외부에서 시작하도록 충분한 거리 확보
    const float TraceLength =
        Bounds.SphereRadius * 2.0f +
        FVector::Dist2D(TraceOrigin, Bounds.Origin) +
        1000.0f;

    FCollisionQueryParams QueryParams(
        SCENE_QUERY_STAT(ArenaBoundaryTrace),
        true
    );

    QueryParams.bTraceComplex = true;

    const ECollisionChannel Channel = BoundaryTraceChannel.GetValue();

    // 양수 방향 경계
    const FVector PositiveStart = TraceOrigin + Direction * TraceLength;

    FHitResult PositiveHit;

    const bool bPositiveHit =
        GetWorld()->LineTraceSingleByChannel(
            PositiveHit,
            PositiveStart,
            TraceOrigin,
            Channel,
            QueryParams
        );

    // 음수 방향 경계
    const FVector NegativeStart = TraceOrigin - Direction * TraceLength;

    FHitResult NegativeHit;

    const bool bNegativeHit =
        GetWorld()->LineTraceSingleByChannel(
            NegativeHit,
            NegativeStart,
            TraceOrigin,
            Channel,
            QueryParams
        );
    
    UE_LOG(LogTemp, Warning,
    TEXT("[ArenaBounds] PositiveHit: %s, NegativeHit: %s"),
    bPositiveHit ? TEXT("True") : TEXT("False"),
    bNegativeHit ? TEXT("True") : TEXT("False")
);

    UE_LOG(LogTemp, Warning,
        TEXT("[ArenaBounds] PositiveComponent: %s, NegativeComponent: %s"),
        *GetNameSafe(PositiveHit.GetComponent()),
        *GetNameSafe(NegativeHit.GetComponent())
    );

    UE_LOG(LogTemp, Warning,
        TEXT("[ArenaBounds] PositiveDistance: %.2f, NegativeDistance: %.2f, Margin: %.2f"),
        FVector::Dist2D(TraceOrigin, PositiveHit.ImpactPoint),
        FVector::Dist2D(TraceOrigin, NegativeHit.ImpactPoint),
        Margin
    );

    // 양쪽 경계를 모두 찾아야 함
    if (!bPositiveHit || !bNegativeHit)
    {
        return false;
    }

    // 다른 Mesh의 Collision이 검출되지 않았는지 확인
    if (PositiveHit.GetComponent() != BoundaryMesh.Get() ||
        NegativeHit.GetComponent() != BoundaryMesh.Get())
    {
        return false;
    }

    const float PositiveDistance =
        FVector::Dist2D(
            TraceOrigin,
            PositiveHit.ImpactPoint
        );

    const float NegativeDistance =
        FVector::Dist2D(
            TraceOrigin,
            NegativeHit.ImpactPoint
        );

    // 기준점이 양쪽 유효 경계 안에 있어야 함
    const float SafeMargin = FMath::Max(0.0f, Margin);

    if (PositiveDistance <= SafeMargin ||
        NegativeDistance <= SafeMargin)
    {
        return false;
    }

    // 경계 안쪽으로 Margin만큼 보정
    OutMinDistance = -NegativeDistance + SafeMargin;
    OutMaxDistance = PositiveDistance - SafeMargin;

    return true;
}



