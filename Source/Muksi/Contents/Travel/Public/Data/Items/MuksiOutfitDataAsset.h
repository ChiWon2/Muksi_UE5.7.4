#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "MuksiOutfitDataAsset.generated.h"

class USkeletalMesh;
class UChaosClothAsset;

UCLASS(BlueprintType)
class MUKSI_API UMuksiOutfitDataAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outfit")
	TObjectPtr<USkeletalMesh> UpperMesh = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outfit")
	TObjectPtr<USkeletalMesh> LowerMesh = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outfit")
	TObjectPtr<USkeletalMesh> ClothMesh = nullptr;

	// Optional shared simulation garment. ClothMesh can contain skinned trim.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outfit")
	TObjectPtr<UChaosClothAsset> SharedClothAsset = nullptr;
};
