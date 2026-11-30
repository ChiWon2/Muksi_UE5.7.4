#pragma once

#include "CoreMinimal.h"
#include "NavRelevantComponent.h"
#include "RoadNavigationModifierComponent.generated.h"

class UNavArea_Road;

/** Serialized modifier volumes; no collision geometry, raster sampling, or tick at runtime. */
UCLASS(ClassGroup = Navigation)
class MUKSI_API URoadNavigationModifierComponent : public UNavRelevantComponent
{
	GENERATED_BODY()
public:
	URoadNavigationModifierComponent();
	virtual void OnRegister() override;
	virtual void GetNavigationData(FNavigationRelevantData& Data) const override;
	virtual void CalcAndCacheBounds() const override;
	virtual bool IsNavigationRelevant() const override;
	void ReplaceBakedData(TArray<FBox>&& WorldBoxes, TSubclassOf<UNavArea_Road> InArea, FColor InColor);
	void ApplyDisplayColor();
	const TArray<FBox>& GetBakedBoxes() const { return BakedWorldBoxes; }
	TSubclassOf<UNavArea_Road> GetRoadAreaClass() const { return RoadAreaClass; }

private:
	UPROPERTY()
	TArray<FBox> BakedWorldBoxes;

	UPROPERTY()
	TSubclassOf<UNavArea_Road> RoadAreaClass;

	UPROPERTY()
	FColor RoadDisplayColor = FColor(30, 130, 255);
};
