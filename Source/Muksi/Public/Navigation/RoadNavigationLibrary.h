#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "RoadNavigationLibrary.generated.h"

class AController;
class UNavigationQueryFilter;

UCLASS()
class MUKSI_API URoadNavigationLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	/** PlayerController-compatible SimpleMove equivalent, with an explicit navigation query filter. */
	UFUNCTION(BlueprintCallable, Category = "Navigation|Road")
	static bool MoveToLocationWithFilter(AController* Controller, FVector Destination,
		TSubclassOf<UNavigationQueryFilter> FilterClass, bool bAllowPartialPath = false);
};
