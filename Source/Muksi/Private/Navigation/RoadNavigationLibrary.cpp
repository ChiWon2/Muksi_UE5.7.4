#include "Navigation/RoadNavigationLibrary.h"

#include "AIController.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationData.h"
#include "NavigationSystem.h"
#include "NavFilters/NavigationQueryFilter.h"

bool URoadNavigationLibrary::MoveToLocationWithFilter(AController* Controller, FVector Destination,
	TSubclassOf<UNavigationQueryFilter> FilterClass, bool bAllowPartialPath)
{
	if (!IsValid(Controller) || !Controller->GetPawn() || Destination.ContainsNaN())
		return false;
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(Controller->GetWorld());
	if (!NavSys)
		return false;

	UPathFollowingComponent* Following = nullptr;
	if (AAIController* AI = Cast<AAIController>(Controller))
		Following = AI->GetPathFollowingComponent();
	else
	{
		Following = Controller->FindComponentByClass<UPathFollowingComponent>();
		if (!Following)
		{
			Following = NewObject<UPathFollowingComponent>(Controller);
			Following->RegisterComponentWithWorld(Controller->GetWorld());
			Following->Initialize();
		}
	}
	if (!Following || !Following->IsPathFollowingAllowed())
		return false;

	const bool bAlreadyAtGoal = Following->HasReached(Destination, EPathFollowingReachMode::OverlapAgent);
	if (Following->GetStatus() != EPathFollowingStatus::Idle)
	{
		Following->AbortMove(*NavSys, FPathFollowingResultFlags::ForcedScript | FPathFollowingResultFlags::NewRequest,
			FAIRequestID::AnyRequest, bAlreadyAtGoal ? EPathFollowingVelocityMode::Reset : EPathFollowingVelocityMode::Keep);
	}
	if (Following->GetStatus() != EPathFollowingStatus::Idle)
		Following->AbortMove(*NavSys, FPathFollowingResultFlags::ForcedScript | FPathFollowingResultFlags::NewRequest);
	if (bAlreadyAtGoal)
	{
		Following->RequestMoveWithImmediateFinish(EPathFollowingResult::Success);
		return true;
	}

	const FVector Start = Controller->GetNavAgentLocation();
	const ANavigationData* NavData = NavSys->GetNavDataForProps(Controller->GetNavAgentPropertiesRef(), Start);
	if (!NavData)
		return false;
	const FSharedConstNavQueryFilter Filter = FilterClass
		? UNavigationQueryFilter::GetQueryFilter(*NavData, Controller, FilterClass) : NavData->GetDefaultQueryFilter();
	if (!Filter.IsValid())
		return false;
	FPathFindingQuery Query(Controller, *NavData, Start, Destination, Filter);
	Query.SetAllowPartialPaths(bAllowPartialPath);
	const FPathFindingResult Result = NavSys->FindPathSync(Query);
	if (!Result.IsSuccessful() || !Result.Path.IsValid() || (!bAllowPartialPath && Result.Path->IsPartial()))
	{
		Following->RequestMoveWithImmediateFinish(EPathFollowingResult::Invalid);
		return false;
	}
	FAIMoveRequest Request(Destination);
	Request.SetNavigationFilter(FilterClass);
	Request.SetAllowPartialPath(bAllowPartialPath);
	return Following->RequestMove(Request, Result.Path).IsValid();
}
