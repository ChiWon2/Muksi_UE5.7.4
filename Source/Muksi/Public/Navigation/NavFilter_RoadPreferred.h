#pragma once

#include "CoreMinimal.h"
#include "NavFilters/NavigationQueryFilter.h"
#include "NavFilter_RoadPreferred.generated.h"

/** Create a Blueprint child to tune costs without recompiling. Costs are per unit of distance. */
UCLASS(Blueprintable)
class MUKSI_API UNavFilter_RoadPreferred : public UNavigationQueryFilter
{
	GENERATED_BODY()
public:
	UNavFilter_RoadPreferred();

	UPROPERTY(EditDefaultsOnly, Category = "Road Preference", meta = (ClampMin = "1.0"))
	float RoadTravelCost = 1.f;

	UPROPERTY(EditDefaultsOnly, Category = "Road Preference", meta = (ClampMin = "1.0"))
	float OffRoadTravelCost = 3.f;

protected:
	virtual void InitializeFilter(const ANavigationData& NavData, const UObject* Querier, FNavigationQueryFilter& Filter) const override;
};
