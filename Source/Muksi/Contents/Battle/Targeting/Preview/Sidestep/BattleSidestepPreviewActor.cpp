// Fill out your copyright notice in the Description page of Project Settings.


#include "Muksi/Contents/Battle/Targeting/Preview/Sidestep/BattleSidestepPreviewActor.h"

#include "Muksi/Contents/Battle/Grid/Tiles/BattleGridTile.h"

// Sets default values
ABattleSidestepPreviewActor::ABattleSidestepPreviewActor()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(
		TEXT("SceneRoot")
	);

	SetRootComponent(SceneRoot);
}

void ABattleSidestepPreviewActor::ShowPreview(const TArray<FTransform>& ValidTransforms, const TArray<FTransform>& InvalidTransforms)
{
	ClearPreview();

	const int32 RequiredCount =
		ValidTransforms.Num() + InvalidTransforms.Num();

	if (!EnsurePreviewTileCount(RequiredCount))
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[SidestepPreview] Failed to create preview tiles.")
		);
		return;
	}

	UMaterialInterface* InvalidMaterial =
		OutsideArenaMaterial.Get();

	int32 TileIndex = 0;

	// 경기장 내부 타일
	for (const FTransform& Transform : ValidTransforms)
	{
		ABattleGridTile* Tile =
			PreviewTiles[TileIndex].Get();

		if (IsValid(Tile))
		{
			Tile->SetActorTransform(Transform);

			// 기존 Material 복원
			if (PreviewTileOriginalMaterials.IsValidIndex(TileIndex))
			{
				Tile->SetGridMeshMaterial(
					PreviewTileOriginalMaterials[TileIndex].Get()
				);
			}

			Tile->SetTargetIndicatorVisible(false);
			Tile->SetActorHiddenInGame(false);
		}

		++TileIndex;
	}

	// 경기장 외부 타일
	for (const FTransform& Transform : InvalidTransforms)
	{
		ABattleGridTile* Tile =
			PreviewTiles[TileIndex].Get();

		if (IsValid(Tile))
		{
			Tile->SetActorTransform(Transform);

			// 경기장 밖 Material
			if (IsValid(InvalidMaterial))
			{
				Tile->SetGridMeshMaterial(InvalidMaterial);
			}

			Tile->SetTargetIndicatorVisible(false);
			Tile->SetActorHiddenInGame(false);
		}

		++TileIndex;
	}
}

void ABattleSidestepPreviewActor::ClearPreview()
{
	for (ABattleGridTile* Tile : PreviewTiles)
	{
		if (!IsValid(Tile))
		{
			continue;
		}

		// 기존 Target Indicator 숨김
		Tile->SetTargetIndicatorVisible(false);

		// Preview 타일 숨김
		Tile->SetActorHiddenInGame(true);
	}
}


void ABattleSidestepPreviewActor::ShowDestinationIndicator(const FTransform& TileTransform)
{
	ABattleGridTile* DestinationTile = nullptr;

	float BestDistanceSquared =
		TNumericLimits<float>::Max();

	const FVector TargetLocation =
		TileTransform.GetLocation();

	// Preview용으로 생성된 BattleGridTile 중
	// 목적지에 해당하는 타일 찾기
	for (ABattleGridTile* Tile : PreviewTiles)
	{
		if (!IsValid(Tile))
		{
			continue;
		}

		// 현재 표시되지 않는 타일 제외
		if (Tile->IsHidden())
		{
			continue;
		}

		const float DistanceSquared =
			FVector::DistSquared(
				Tile->GetActorLocation(),
				TargetLocation
			);

		if (DistanceSquared < BestDistanceSquared)
		{
			BestDistanceSquared = DistanceSquared;
			DestinationTile = Tile;
		}
	}

	// 목적지와 일치하는 타일이 없으면 표시하지 않음
	constexpr float MatchToleranceCm = 1.0f;

	if (!IsValid(DestinationTile) ||
		BestDistanceSquared >
			FMath::Square(MatchToleranceCm))
	{
		return;
	}

	// 기존 스킬 Targeting과 같은 방식으로 표시
	DestinationTile->SetTargetIndicatorVisible(true);
}

bool ABattleSidestepPreviewActor::EnsurePreviewTileCount(int32 RequiredCount)
{
	if (RequiredCount < 0 ||
		!PreviewTileClass ||
		!IsValid(GetWorld()))
	{
		return false;
	}

	// 필요한 개수만큼 타일 생성
	while (PreviewTiles.Num() < RequiredCount)
	{
		FActorSpawnParameters SpawnParams;

		SpawnParams.Owner = this;

		SpawnParams.SpawnCollisionHandlingOverride =
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		ABattleGridTile* NewTile =
			GetWorld()->SpawnActor<ABattleGridTile>(
				PreviewTileClass,
				FTransform::Identity,
				SpawnParams
			);

		if (!IsValid(NewTile))
		{
			return false;
		}

		// 아직 기존 Preview와 교체하지 않았으므로 숨김
		NewTile->SetActorHiddenInGame(true);
		NewTile->SetActorEnableCollision(false);

		// 실제 BattleGridManager에는 등록하지 않음
		PreviewTiles.Add(NewTile);
		
		// 새로 생성된 타일의 기본 Material 보관
		PreviewTileOriginalMaterials.Add(NewTile->GetGridMeshMaterial());
	}

	return true;
}

void ABattleSidestepPreviewActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Preview에서 직접 생성한 타일 제거
	for (ABattleGridTile* Tile : PreviewTiles)
	{
		if (IsValid(Tile))
		{
			Tile->Destroy();
		}
	}

	PreviewTiles.Reset();
	Super::EndPlay(EndPlayReason);
}





