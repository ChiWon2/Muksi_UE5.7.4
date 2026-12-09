#include "Navigation/RoadNavigationBuilder.h"

#include "Navigation/NavArea_Road.h"
#include "Navigation/NavFilter_RoadPreferred.h"
#include "Navigation/RoadNavigationModifierComponent.h"
#include "RoadNavigationRaster.h"
#include "Components/SceneComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "NavigationData.h"
#include "NavigationSystem.h"
#include "NavMesh/RecastNavMesh.h"

#if WITH_EDITOR
#include "LandscapeProxy.h"
#include "LandscapeInfo.h"
#include "LandscapeEdit.h"
#include "LandscapeDataAccess.h"
#include "LandscapeLayerInfoObject.h"
#include "Misc/ScopedSlowTask.h"
#include "ScopedTransaction.h"
#include "UObject/UnrealType.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogRoadNavigation, Log, All);

ARoadNavigationBuilder::ARoadNavigationBuilder()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RoadModifiers = CreateDefaultSubobject<URoadNavigationModifierComponent>(TEXT("BakedRoadModifiers"));
	RoadAreaClass = UNavArea_Road::StaticClass();
	TestFilterClass = UNavFilter_RoadPreferred::StaticClass();
}

void ARoadNavigationBuilder::Report(const FString& Message, bool bError)
{
	LastResult = Message;
	if (bError)
	{
		UE_LOG(LogRoadNavigation, Error, TEXT("%s: %s"), *GetName(), *Message);
	}
	else
	{
		UE_LOG(LogRoadNavigation, Display, TEXT("%s: %s"), *GetName(), *Message);
	}
}

void ARoadNavigationBuilder::GenerateRoadNavigation()
{
#if WITH_EDITOR
	if (!GetWorld() || GetWorld()->IsGameWorld())
		return;
	if (!IsValid(TargetLandscape) || !RoadAreaClass || RoadLayerName.IsNone())
	{
		Report(TEXT("Set Target Landscape, Road Layer Name and Road Area Class first. Existing bake retained."), true);
		return;
	}
	if (!FMath::IsFinite(SampleSpacing) || SampleSpacing < 10.f || !FMath::IsFinite(WeightThreshold)
		|| WeightThreshold <= 0.f || WeightThreshold > 1.f || !FMath::IsFinite(VerticalMargin) || VerticalMargin < 10.f
		|| !FMath::IsFinite(MaxMergedLength) || MaxMergedLength < 100.f
		|| !FMath::IsFinite(MaxMergedHeightRange) || MaxMergedHeightRange < 1.f || MaxSampleCount < 1 || MaxModifierCount < 1)
	{
		Report(TEXT("Invalid bake settings. Existing bake retained."), true);
		return;
	}
	ULandscapeInfo* Info = TargetLandscape->GetLandscapeInfo();
	ULandscapeLayerInfoObject* Layer = Info ? Info->GetLayerInfoByName(RoadLayerName) : nullptr;
	int32 MinX = 0, MinY = 0, MaxX = 0, MaxY = 0;
	if (!Info || !Layer || !Info->GetLandscapeExtent(MinX, MinY, MaxX, MaxY) || MaxX <= MinX || MaxY <= MinY)
	{
		Report(FString::Printf(TEXT("Landscape layer '%s' or loaded landscape extent not found. Use a painted Target Layer, not an Edit Layer name. Existing bake retained."), *RoadLayerName.ToString()), true);
		return;
	}
	if (Info->HasUnloadedComponentsInRegion(MinX, MinY, MaxX, MaxY))
	{
		Report(TEXT("Load all landscape components in the bake region before generating. Existing bake retained."), true);
		return;
	}
	ALandscapeProxy* MainProxy = Info->GetLandscapeProxy();
	const FTransform LandscapeTransform = MainProxy ? MainProxy->LandscapeActorToWorld() : TargetLandscape->LandscapeActorToWorld();
	const FVector Scale = LandscapeTransform.GetScale3D();
	// World-aligned cells avoid conservatively expanding rotated AABBs over adjacent ground.
	if (LandscapeTransform.ContainsNaN() || !LandscapeTransform.GetRotation().Equals(FQuat::Identity, 0.0001)
		|| Scale.X <= 0 || Scale.Y <= 0 || Scale.Z <= 0)
	{
		Report(TEXT("This baker requires an unrotated landscape with positive scale. Existing bake retained."), true);
		return;
	}
	const int32 SourceWidth = MaxX - MinX + 1, SourceHeight = MaxY - MinY + 1;
	const int64 SourceCount = int64(SourceWidth) * SourceHeight;
	if (SourceCount > 33554432)
	{
		Report(TEXT("Landscape exceeds the 32M-vertex source-memory limit. Bake a smaller landscape. Existing bake retained."), true);
		return;
	}
	const double StepX = SampleSpacing / Scale.X, StepY = SampleSpacing / Scale.Y;
	const double Columns = FMath::CeilToDouble((MaxX - MinX) / StepX);
	const double Rows = FMath::CeilToDouble((MaxY - MinY) / StepY);
	if (Columns * Rows > MaxSampleCount || Columns < 1 || Rows < 1)
	{
		Report(FString::Printf(TEXT("Sample budget exceeded (%.0f cells, budget %d). Increase Sample Spacing or Max Sample Count. Existing bake retained."), Columns * Rows, MaxSampleCount), true);
		return;
	}
	const int32 Width = int32(Columns), Height = int32(Rows), CellCount = Width * Height;
	FScopedSlowTask SlowTask(Height + 3.f, FText::FromString(TEXT("Baking Road navigation from Landscape weights")));
	SlowTask.MakeDialog(true);
	SlowTask.EnterProgressFrame(1.f, FText::FromString(TEXT("Reading composed height and weight maps")));
	TArray<uint8> Weights;
	TArray<uint16> Heights;
	Weights.SetNumZeroed(int32(SourceCount));
	Heights.Init(32768, int32(SourceCount));
	{
		// Invalid edit-layer GUID reads the final composed maps, not a particular edit layer.
		FLandscapeEditDataInterface Edit(Info, FGuid(), false);
		Edit.SetShouldDirtyPackage(false);
		Edit.GetWeightDataFast(Layer, MinX, MinY, MaxX, MaxY, Weights.GetData(), SourceWidth);
		Edit.GetHeightDataFast(MinX, MinY, MaxX, MaxY, Heights.GetData(), SourceWidth);
	}
	const auto Bilinear = [SourceWidth, SourceHeight](const auto& Data, double X, double Y) -> double
	{
		X = FMath::Clamp(X, 0.0, double(SourceWidth - 1));
		Y = FMath::Clamp(Y, 0.0, double(SourceHeight - 1));
		const int32 X0 = FMath::FloorToInt(X), Y0 = FMath::FloorToInt(Y);
		const int32 X1 = FMath::Min(X0 + 1, SourceWidth - 1), Y1 = FMath::Min(Y0 + 1, SourceHeight - 1);
		return FMath::Lerp(FMath::Lerp(double(Data[Y0 * SourceWidth + X0]), double(Data[Y0 * SourceWidth + X1]), X - X0),
			FMath::Lerp(double(Data[Y1 * SourceWidth + X0]), double(Data[Y1 * SourceWidth + X1]), X - X0), Y - Y0);
	};
	const auto WorldHeight = [&Bilinear, &Heights, &LandscapeTransform](double X, double Y)
	{
		const double LocalZ = (Bilinear(Heights, X, Y) - 32768.0) * LANDSCAPE_ZSCALE;
		return float(LandscapeTransform.TransformPosition(FVector(0, 0, LocalZ)).Z);
	};
	TBitArray<> Mask(false, CellCount);
	TArray<FVector2f> CellHeights;
	CellHeights.SetNumZeroed(CellCount);
	int32 Accepted = 0;
	for (int32 Y = 0; Y < Height; ++Y)
	{
		SlowTask.EnterProgressFrame(1.f);
		if (SlowTask.ShouldCancel())
		{
			Report(TEXT("Generation cancelled. Existing bake retained."));
			return;
		}
		const double Y0 = Y * StepY, Y1 = FMath::Min((Y + 1) * StepY, double(MaxY - MinY));
		for (int32 X = 0; X < Width; ++X)
		{
			const double X0 = X * StepX, X1 = FMath::Min((X + 1) * StepX, double(MaxX - MinX));
			const int32 Index = Y * Width + X;
			if (Bilinear(Weights, (X0 + X1) * 0.5, (Y0 + Y1) * 0.5) < WeightThreshold * 255.0)
				continue;
			Mask[Index] = true;
			++Accepted;
			const float A = WorldHeight(X0, Y0), B = WorldHeight(X1, Y0), C = WorldHeight(X0, Y1), D = WorldHeight(X1, Y1);
			CellHeights[Index] = FVector2f(FMath::Min(FMath::Min(A, B), FMath::Min(C, D)), FMath::Max(FMath::Max(A, B), FMath::Max(C, D)));
		}
	}
	if (!Accepted)
	{
		Report(TEXT("No cells meet the Road threshold. Check the layer name and threshold. Existing bake retained; use Clear Generated Road Navigation to remove it."), true);
		return;
	}
	SlowTask.EnterProgressFrame(1.f, FText::FromString(TEXT("Merging adjacent road cells")));
	const TArray<RoadNavigationRaster::FRectangle> Rectangles = RoadNavigationRaster::MergeRuns(Mask, CellHeights,
		Width, Height, FMath::Max(1, FMath::FloorToInt(MaxMergedLength / SampleSpacing)), MaxMergedHeightRange);
	if (Rectangles.Num() > MaxModifierCount || SlowTask.ShouldCancel())
	{
		Report(FString::Printf(TEXT("Generation cancelled or modifier budget exceeded (%d / %d). Existing bake retained."), Rectangles.Num(), MaxModifierCount), true);
		return;
	}
	TArray<FBox> Boxes;
	Boxes.Reserve(Rectangles.Num());
	for (const RoadNavigationRaster::FRectangle& R : Rectangles)
	{
		const FVector A = LandscapeTransform.TransformPosition(FVector(MinX + R.X0 * StepX, MinY + R.Y0 * StepY, 0));
		const FVector B = LandscapeTransform.TransformPosition(FVector(FMath::Min(MinX + R.X1 * StepX, double(MaxX)), FMath::Min(MinY + R.Y1 * StepY, double(MaxY)), 0));
		Boxes.Emplace(FVector(A.X, A.Y, R.MinHeight - VerticalMargin), FVector(B.X, B.Y, R.MaxHeight + VerticalMargin));
	}
	SlowTask.EnterProgressFrame(1.f, FText::FromString(TEXT("Saving baked modifier data")));
	const FScopedTransaction Transaction(FText::FromString(TEXT("Generate Road Navigation")));
	Modify(); RoadModifiers->Modify();
	RoadModifiers->ReplaceBakedData(MoveTemp(Boxes), RoadAreaClass, RoadColor);
	SampledCellCount = CellCount; RoadCellCount = Accepted; GeneratedModifierCount = Rectangles.Num();
	bSettingsChangedSinceBake = false;
	MarkPackageDirty();
	Report(FString::Printf(TEXT("Baked %d / %d road cells (%.2f%%), %d merged modifier volumes. Rebuild Navigation, then save the map."),
		Accepted, CellCount, 100.0 * Accepted / CellCount, GeneratedModifierCount));
#endif
}

void ARoadNavigationBuilder::ClearGeneratedRoadNavigation()
{
#if WITH_EDITOR
	if (!GetWorld() || GetWorld()->IsGameWorld()) return;
	const FScopedTransaction Transaction(FText::FromString(TEXT("Clear Generated Road Navigation")));
	Modify(); RoadModifiers->Modify();
	RoadModifiers->ReplaceBakedData(TArray<FBox>(), RoadAreaClass, RoadColor);
	SampledCellCount = RoadCellCount = GeneratedModifierCount = 0;
	bSettingsChangedSinceBake = true;
	MarkPackageDirty();
	Report(TEXT("Cleared this builder's generated modifiers. Other navigation volumes are untouched. Rebuild Navigation and save."));
#endif
}

void ARoadNavigationBuilder::PreviewGeneratedRoadNavigation()
{
#if WITH_EDITOR
	if (!GetWorld() || GetWorld()->IsGameWorld()) return;
	const TArray<FBox>& Boxes = RoadModifiers->GetBakedBoxes();
	const int32 Count = FMath::Min(Boxes.Num(), FMath::Max(1, MaxPreviewBoxes));
	for (int32 I = 0; I < Count; ++I)
	{
		const FBox& B = Boxes[I];
		DrawDebugBox(GetWorld(), B.GetCenter(), B.GetExtent(), RoadColor, false, PreviewDuration, 0, 2.f);
	}
	Report(FString::Printf(TEXT("Previewing %d / %d baked modifier boxes for %.0fs. These outlines show the bake, not final walkability. Press P after rebuilding for the actual NavMesh."), Count, Boxes.Num(), PreviewDuration));
#endif
}

void ARoadNavigationBuilder::ApplyRoadColor()
{
#if WITH_EDITOR
	if (!GetWorld() || GetWorld()->IsGameWorld()) return;
	const FScopedTransaction Transaction(FText::FromString(TEXT("Set Road Navigation Color")));
	Modify(); RoadModifiers->Modify();
	TArray<FBox> Boxes = RoadModifiers->GetBakedBoxes();
	// Changing the area class requires a new bake; color changes do not.
	RoadModifiers->ReplaceBakedData(MoveTemp(Boxes), RoadModifiers->GetRoadAreaClass(), RoadColor);
	for (TActorIterator<ANavigationData> It(GetWorld()); It; ++It)
		It->MarkComponentsRenderStateDirty();
	MarkPackageDirty();
#endif
}

void ARoadNavigationBuilder::RebuildNavigation()
{
#if WITH_EDITOR
	if (!GetWorld() || GetWorld()->IsGameWorld()) return;
	if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		NavSys->Build();
		Report(TEXT("Navigation rebuild requested. Wait until building finishes, then validate / press P and save the map."));
	}
	else Report(TEXT("No Navigation System found. Add a NavMeshBoundsVolume covering the playable area."), true);
#endif
}

void ARoadNavigationBuilder::ValidateGeneratedRoadNavigation()
{
#if WITH_EDITOR
	if (!GetWorld() || GetWorld()->IsGameWorld()) return;
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!NavSys || NavSys->IsNavigationBuildInProgress())
	{
		Report(TEXT("Navigation is unavailable or still building. Rebuild and wait before validating."), true); return;
	}
	const ANavigationData* NavData = NavSys->GetDefaultNavDataInstance(FNavigationSystem::DontCreate);
	const ARecastNavMesh* Recast = Cast<ARecastNavMesh>(NavData);
	const TArray<FBox>& Boxes = RoadModifiers->GetBakedBoxes();
	if (!Recast || Boxes.IsEmpty()) { Report(TEXT("No baked roads or Recast NavMesh found."), true); return; }
	int32 Projected = 0, OnRoad = 0;
	const int32 Count = FMath::Min(256, Boxes.Num());
	for (int32 I = 0; I < Count; ++I)
	{
		const FBox& B = Boxes[int64(I) * Boxes.Num() / Count];
		FNavLocation Hit;
		if (NavSys->ProjectPointToNavigation(B.GetCenter(), Hit, FVector(10, 10, B.GetExtent().Z), NavData))
		{
			++Projected;
			const UClass* Area = NavData->GetAreaClass(Recast->GetPolyAreaID(Hit.NodeRef));
			if (Area && Area->IsChildOf(UNavArea_Road::StaticClass())) ++OnRoad;
		}
	}
	Report(FString::Printf(TEXT("Checked %d baked box centers: %d project to walkable nav, %d are Road. Blocked / Null / steep areas may correctly have no nav. Settings changed since bake: %s. Painting changes require manual regeneration."),
		Count, Projected, OnRoad, bSettingsChangedSinceBake ? TEXT("YES") : TEXT("no")));
#endif
}

void ARoadNavigationBuilder::CompareTestPaths()
{
#if WITH_EDITOR
	if (!GetWorld() || GetWorld()->IsGameWorld()) return;
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const ANavigationData* NavData = NavSys ? NavSys->GetDefaultNavDataInstance(FNavigationSystem::DontCreate) : nullptr;
	if (!NavData || !IsValid(TestStart) || !IsValid(TestEnd) || !TestFilterClass)
	{
		Report(TEXT("Assign Test Start, Test End and Test Filter Class, and build navigation first."), true); return;
	}
	const FSharedConstNavQueryFilter PreferredFilter = UNavigationQueryFilter::GetQueryFilter(*NavData, this, TestFilterClass);
	if (!PreferredFilter.IsValid()) { Report(TEXT("Test filter is invalid."), true); return; }
	FNavLocation Start, End;
	const FVector Extent(100, 100, 500);
	if (!NavSys->ProjectPointToNavigation(TestStart->GetActorLocation(), Start, Extent, NavData, PreferredFilter)
		|| !NavSys->ProjectPointToNavigation(TestEnd->GetActorLocation(), End, Extent, NavData, PreferredFilter))
	{
		Report(TEXT("Test endpoints cannot project to walkable navigation. Place them on land near the ground."), true); return;
	}
	FPathFindingQuery DefaultQuery(this, *NavData, Start.Location, End.Location, NavData->GetDefaultQueryFilter());
	FPathFindingQuery RoadQuery(this, *NavData, Start.Location, End.Location, PreferredFilter);
	DefaultQuery.SetAllowPartialPaths(false); RoadQuery.SetAllowPartialPaths(false);
	const FPathFindingResult Normal = NavSys->FindPathSync(DefaultQuery), Preferred = NavSys->FindPathSync(RoadQuery);
	const auto DrawPath = [this](const FPathFindingResult& Result, FColor Color, double Offset)
	{
		if (!Result.IsSuccessful() || !Result.Path.IsValid()) return;
		const TArray<FNavPathPoint>& Points = Result.Path->GetPathPoints();
		for (int32 I = 1; I < Points.Num(); ++I)
			DrawDebugLine(GetWorld(), Points[I - 1].Location + FVector(0, 0, Offset), Points[I].Location + FVector(0, 0, Offset), Color, false, PreviewDuration, 0, 5.f);
	};
	DrawPath(Normal, FColor::Yellow, 80); DrawPath(Preferred, FColor::Cyan, 100);
	Report(FString::Printf(TEXT("Yellow default path: %s, %.1fm. Cyan road-preferred path: %s, %.1fm. Costs use different filters; compare route choice and distance. Preview %.0fs."),
		Normal.IsSuccessful() && Normal.Path.IsValid() && !Normal.Path->IsPartial() ? TEXT("complete") : TEXT("FAILED"),
		Normal.Path.IsValid() ? Normal.Path->GetLength() / 100.0 : 0.0,
		Preferred.IsSuccessful() && Preferred.Path.IsValid() && !Preferred.Path->IsPartial() ? TEXT("complete") : TEXT("FAILED"),
		Preferred.Path.IsValid() ? Preferred.Path->GetLength() / 100.0 : 0.0, PreviewDuration));
#endif
}

#if WITH_EDITOR
void ARoadNavigationBuilder::PostEditChangeProperty(FPropertyChangedEvent& Event)
{
	Super::PostEditChangeProperty(Event);
	const FName Name = Event.GetPropertyName();
	if (Name == GET_MEMBER_NAME_CHECKED(ARoadNavigationBuilder, RoadColor))
		ApplyRoadColor();
	else if (Name == GET_MEMBER_NAME_CHECKED(ARoadNavigationBuilder, TargetLandscape)
		|| Name == GET_MEMBER_NAME_CHECKED(ARoadNavigationBuilder, RoadLayerName)
		|| Name == GET_MEMBER_NAME_CHECKED(ARoadNavigationBuilder, WeightThreshold)
		|| Name == GET_MEMBER_NAME_CHECKED(ARoadNavigationBuilder, SampleSpacing)
		|| Name == GET_MEMBER_NAME_CHECKED(ARoadNavigationBuilder, VerticalMargin)
		|| Name == GET_MEMBER_NAME_CHECKED(ARoadNavigationBuilder, MaxMergedLength)
		|| Name == GET_MEMBER_NAME_CHECKED(ARoadNavigationBuilder, MaxMergedHeightRange)
		|| Name == GET_MEMBER_NAME_CHECKED(ARoadNavigationBuilder, RoadAreaClass))
		bSettingsChangedSinceBake = true;
}

void ARoadNavigationBuilder::PostEditUndo()
{
	Super::PostEditUndo();
	RoadModifiers->ApplyDisplayColor();
	RoadModifiers->UpdateNavigationBounds();
	RoadModifiers->RefreshNavigationModifiers();
	for (TActorIterator<ANavigationData> It(GetWorld()); It; ++It)
		It->MarkComponentsRenderStateDirty();
}
#endif
