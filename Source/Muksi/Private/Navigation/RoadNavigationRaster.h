#pragma once

#include "CoreMinimal.h"

namespace RoadNavigationRaster
{
	struct FRectangle
	{
		int32 X0 = 0, X1 = 0, Y0 = 0, Y1 = 0; // Half-open cell indices.
		float MinHeight = 0, MaxHeight = 0;
	};

	/** Merge only identical adjacent runs; never fill holes or bridge disconnected roads. */
	TArray<FRectangle> MergeRuns(const TBitArray<>& Mask, const TArray<FVector2f>& Heights,
		int32 Width, int32 Height, int32 MaxSpan, float MaxHeightRange);
}
