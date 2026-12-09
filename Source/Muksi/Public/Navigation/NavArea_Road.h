#pragma once

#include "CoreMinimal.h"
#include "NavAreas/NavArea.h"
#include "NavArea_Road.generated.h"

/** A traversable road. Preference is controlled by the query filter, not by blocking other land. */
UCLASS(Blueprintable)
class MUKSI_API UNavArea_Road : public UNavArea
{
	GENERATED_BODY()
public:
	UNavArea_Road();
};
