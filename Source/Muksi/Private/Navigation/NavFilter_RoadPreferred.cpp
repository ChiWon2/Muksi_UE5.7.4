#include "Navigation/NavFilter_RoadPreferred.h"

#include "Navigation/NavArea_Road.h"
#include "NavigationData.h"
#include "NavAreas/NavArea_Default.h"
#include "NavAreas/NavArea_Null.h"

UNavFilter_RoadPreferred::UNavFilter_RoadPreferred()
{
	AddExcludedArea(UNavArea_Null::StaticClass());
}

void UNavFilter_RoadPreferred::InitializeFilter(const ANavigationData& NavData, const UObject* Querier, FNavigationQueryFilter& Filter) const
{
	Super::InitializeFilter(NavData, Querier, Filter);
	const int32 DefaultID = NavData.GetAreaID(UNavArea_Default::StaticClass());
	if (DefaultID != INDEX_NONE)
		Filter.SetAreaCost(static_cast<uint8>(DefaultID), FMath::Max(1.f, OffRoadTravelCost));

	TArray<FSupportedAreaData> SupportedAreas;
	NavData.GetSupportedAreas(SupportedAreas);
	for (const FSupportedAreaData& Area : SupportedAreas)
	{
		if (Area.AreaClass && Area.AreaClass->IsChildOf(UNavArea_Road::StaticClass()))
			Filter.SetAreaCost(static_cast<uint8>(Area.AreaID), FMath::Max(1.f, RoadTravelCost));
	}
}
