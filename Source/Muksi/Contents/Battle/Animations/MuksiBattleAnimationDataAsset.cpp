#include "MuksiBattleAnimationDataAsset.h"

UAnimMontage* UMuksiBattleAnimationDataAsset::FindMontage(FName AnimKey) const
{
	if (AnimKey.IsNone())
		return nullptr;

	if (const TSoftObjectPtr<UAnimMontage>* FoundCommonMontage = CommonMontageMap.Find(AnimKey))
		return FoundCommonMontage->LoadSynchronous();

	return nullptr;
}

void UMuksiBattleAnimationDataAsset::CollectMontageAssetPaths(const TSet<FName>& AnimKeys, TArray<FSoftObjectPath>& OutAssetPaths) const
{
	for (const TPair<FName, TSoftObjectPtr<UAnimMontage>>& MontagePair : CommonMontageMap)
	{
		if (AnimKeys.Contains(MontagePair.Key) && !MontagePair.Value.IsNull())
			OutAssetPaths.AddUnique(MontagePair.Value.ToSoftObjectPath());
	}
}
