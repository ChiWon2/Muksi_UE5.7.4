#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "MuksiBattleAnimationDataAsset.generated.h"

UCLASS(BlueprintType)
class MUKSI_API UMuksiBattleAnimationDataAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle Animation|Common")
	TMap<FName, TSoftObjectPtr<UAnimMontage>> CommonMontageMap;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Battle Animation")
	UAnimMontage* FindMontage(FName AnimKey) const;
	void CollectMontageAssetPaths(const TSet<FName>& AnimKeys, TArray<FSoftObjectPath>& OutAssetPaths) const;
};