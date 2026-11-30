// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BattleSidestepPreviewActor.generated.h"

class USceneComponent;
class ABattleGridTile;
class UMaterialInterface;


UCLASS()
class MUKSI_API ABattleSidestepPreviewActor : public AActor
{
	GENERATED_BODY()
public:
	ABattleSidestepPreviewActor();

	// 회전된 가상 그리드 표시
	void ShowPreview(const TArray<FTransform>& ValidTransforms, const TArray<FTransform>& InvalidTransforms);

	// Preview 제거
	void ClearPreview();
	
	void ShowDestinationIndicator(const FTransform& TileTransform);
	
	
	void SetPreviewTileClass(TSubclassOf<ABattleGridTile> InTileClass)
	{
		PreviewTileClass = InTileClass;
	}
	bool EnsurePreviewTileCount(int32 RequiredCount);
	
protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sidestep|Preview")
	TObjectPtr<USceneComponent> SceneRoot;
	
	// 실제 1D 그리드와 동일한 타일 클래스
	UPROPERTY(Transient)
	TSubclassOf<ABattleGridTile> PreviewTileClass;
	
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// Preview 전용으로 생성한 BattleGridTile 보관
	UPROPERTY(Transient)
	TArray<TObjectPtr<ABattleGridTile>> PreviewTiles;
	
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInterface>> PreviewTileOriginalMaterials;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sidestep|Preview|Material")
	TObjectPtr<UMaterialInterface> OutsideArenaMaterial = nullptr;
	
};
