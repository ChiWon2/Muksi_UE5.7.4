#include "RoadNavigationRaster.h"

TArray<RoadNavigationRaster::FRectangle> RoadNavigationRaster::MergeRuns(const TBitArray<>& Mask,
	const TArray<FVector2f>& Heights, int32 Width, int32 Height, int32 MaxSpan, float MaxHeightRange)
{
	TArray<FRectangle> Result;
	if (Width <= 0 || Height <= 0 || int64(Width) * Height != Mask.Num() || Heights.Num() != Mask.Num())
		return Result;
	MaxSpan = FMath::Max(1, MaxSpan);
	TMap<FIntPoint, int32> PreviousRuns;
	for (int32 Y = 0; Y < Height; ++Y)
	{
		TMap<FIntPoint, int32> CurrentRuns;
		int32 X = 0;
		while (X < Width)
		{
			if (!Mask[Y * Width + X]) { ++X; continue; }
			const int32 Start = X;
			float Low = Heights[Y * Width + X].X, High = Heights[Y * Width + X].Y;
			++X;
			while (X < Width && X - Start < MaxSpan && Mask[Y * Width + X])
			{
				const FVector2f H = Heights[Y * Width + X];
				if (FMath::Max(High, H.Y) - FMath::Min(Low, H.X) > MaxHeightRange)
					break;
				Low = FMath::Min(Low, H.X); High = FMath::Max(High, H.Y); ++X;
			}
			const FIntPoint Key(Start, X);
			int32 Index = INDEX_NONE;
			if (const int32* Previous = PreviousRuns.Find(Key))
			{
				FRectangle& R = Result[*Previous];
				if (Y - R.Y0 < MaxSpan && FMath::Max(R.MaxHeight, High) - FMath::Min(R.MinHeight, Low) <= MaxHeightRange)
				{
					R.Y1 = Y + 1; R.MinHeight = FMath::Min(R.MinHeight, Low); R.MaxHeight = FMath::Max(R.MaxHeight, High);
					Index = *Previous;
				}
			}
			if (Index == INDEX_NONE)
			{
				FRectangle R;
				R.X0 = Start; R.X1 = X; R.Y0 = Y; R.Y1 = Y + 1; R.MinHeight = Low; R.MaxHeight = High;
				Index = Result.Add(R);
			}
			CurrentRuns.Add(Key, Index);
		}
		PreviousRuns = MoveTemp(CurrentRuns);
	}
	return Result;
}
