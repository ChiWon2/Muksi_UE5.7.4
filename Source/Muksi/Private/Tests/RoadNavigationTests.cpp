#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Navigation/RoadNavigationRaster.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoadMaskMergeTest, "Muksi.Navigation.RoadBake.PreservesMask",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRoadMaskMergeTest::RunTest(const FString& Parameters)
{
	// A winding road, a junction, a hole, and a disconnected island: merging must not create shortcuts.
	constexpr int32 Width = 9, Height = 7;
	const TCHAR* Rows[] = { TEXT("110000001"), TEXT("110000000"), TEXT("011000000"),
		TEXT("001111110"), TEXT("001101110"), TEXT("000111000"), TEXT("000011000") };
	TBitArray<> Mask(false, Width * Height);
	TArray<FVector2f> Heights; Heights.Init(FVector2f(0, 5), Width * Height);
	for (int32 Y = 0; Y < Height; ++Y)
		for (int32 X = 0; X < Width; ++X)
			Mask[Y * Width + X] = Rows[Y][X] == TEXT('1');
	for (int32 MaxSpan : { 1, 2, 64 })
	{
		const TArray<RoadNavigationRaster::FRectangle> Rects = RoadNavigationRaster::MergeRuns(Mask, Heights, Width, Height, MaxSpan, 100);
		TArray<int32> Coverage; Coverage.Init(0, Mask.Num());
		for (const auto& R : Rects)
		{
			TestTrue(TEXT("Rectangle stays within merge budget"), R.X1 - R.X0 <= MaxSpan && R.Y1 - R.Y0 <= MaxSpan);
			for (int32 Y = R.Y0; Y < R.Y1; ++Y)
				for (int32 X = R.X0; X < R.X1; ++X) ++Coverage[Y * Width + X];
		}
		for (int32 I = 0; I < Mask.Num(); ++I)
			TestEqual(FString::Printf(TEXT("Exact coverage of cell %d, merge budget %d"), I, MaxSpan), Coverage[I], Mask[I] ? 1 : 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoadHeightSplitTest, "Muksi.Navigation.RoadBake.HeightAndInputLimits",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRoadHeightSplitTest::RunTest(const FString& Parameters)
{
	TBitArray<> Mask(true, 4);
	TArray<FVector2f> Heights = { FVector2f(0, 5), FVector2f(0, 5), FVector2f(500, 505), FVector2f(500, 505) };
	const auto Rects = RoadNavigationRaster::MergeRuns(Mask, Heights, 2, 2, 10, 100);
	TestEqual(TEXT("Do not merge low and high road levels into one tall volume"), Rects.Num(), 2);
	for (const auto& R : Rects)
		TestTrue(TEXT("Merged height range remains bounded"), R.MaxHeight - R.MinHeight <= 100);
	TestEqual(TEXT("Reject inconsistent dimensions"), RoadNavigationRaster::MergeRuns(Mask, Heights, 3, 2, 10, 100).Num(), 0);
	TBitArray<> Empty(false, 4);
	TestEqual(TEXT("No modifier boxes for an empty mask"), RoadNavigationRaster::MergeRuns(Empty, Heights, 2, 2, 10, 100).Num(), 0);
	return true;
}

#endif
