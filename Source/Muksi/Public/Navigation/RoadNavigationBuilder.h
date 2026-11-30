#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RoadNavigationBuilder.generated.h"

class ALandscapeProxy;
class UNavArea_Road;
class UNavigationQueryFilter;
class URoadNavigationModifierComponent;

/** Editor-operated road baker. Keep this actor in the cooked map: its component holds baked modifiers. */
UCLASS(HideCategories = (Replication, Input, Movement, Collision))
class MUKSI_API ARoadNavigationBuilder : public AActor
{
	GENERATED_BODY()
public:
	ARoadNavigationBuilder();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Road Navigation")
	TObjectPtr<URoadNavigationModifierComponent> RoadModifiers;

	UPROPERTY(EditAnywhere, Category = "Road Navigation|Source")
	TObjectPtr<ALandscapeProxy> TargetLandscape;

	UPROPERTY(EditAnywhere, Category = "Road Navigation|Source")
	FName RoadLayerName = TEXT("Road");

	UPROPERTY(EditAnywhere, Category = "Road Navigation|Source", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float WeightThreshold = 0.5f;

	UPROPERTY(EditAnywhere, Category = "Road Navigation|Source", meta = (ClampMin = "10.0", Units = "cm"))
	float SampleSpacing = 50.f;

	UPROPERTY(EditAnywhere, Category = "Road Navigation|Bake", meta = (ClampMin = "10.0", Units = "cm"))
	float VerticalMargin = 100.f;

	UPROPERTY(EditAnywhere, Category = "Road Navigation|Bake", meta = (ClampMin = "100.0", Units = "cm"))
	float MaxMergedLength = 2000.f;

	UPROPERTY(EditAnywhere, Category = "Road Navigation|Bake", meta = (ClampMin = "1.0", Units = "cm"))
	float MaxMergedHeightRange = 200.f;

	UPROPERTY(EditAnywhere, Category = "Road Navigation|Bake", AdvancedDisplay, meta = (ClampMin = "1"))
	int32 MaxSampleCount = 4194304;

	UPROPERTY(EditAnywhere, Category = "Road Navigation|Bake", AdvancedDisplay, meta = (ClampMin = "1"))
	int32 MaxModifierCount = 20000;

	UPROPERTY(EditAnywhere, Category = "Road Navigation|Display")
	TSubclassOf<UNavArea_Road> RoadAreaClass;

	/** P-key color, shared by every builder using the same Road Area Class. */
	UPROPERTY(EditAnywhere, Category = "Road Navigation|Display")
	FColor RoadColor = FColor(30, 130, 255);

	UPROPERTY(EditAnywhere, Category = "Road Navigation|Display", meta = (ClampMin = "1.0", Units = "s"))
	float PreviewDuration = 30.f;

	UPROPERTY(EditAnywhere, Category = "Road Navigation|Display", meta = (ClampMin = "1"))
	int32 MaxPreviewBoxes = 2000;

	UPROPERTY(EditAnywhere, Category = "Road Navigation|Path Test")
	TObjectPtr<AActor> TestStart;

	UPROPERTY(EditAnywhere, Category = "Road Navigation|Path Test")
	TObjectPtr<AActor> TestEnd;

	UPROPERTY(EditAnywhere, Category = "Road Navigation|Path Test")
	TSubclassOf<UNavigationQueryFilter> TestFilterClass;

	UPROPERTY(VisibleInstanceOnly, Category = "Road Navigation|Results")
	FString LastResult;

	UPROPERTY(VisibleInstanceOnly, Category = "Road Navigation|Results")
	int32 SampledCellCount = 0;

	UPROPERTY(VisibleInstanceOnly, Category = "Road Navigation|Results")
	int32 RoadCellCount = 0;

	UPROPERTY(VisibleInstanceOnly, Category = "Road Navigation|Results")
	int32 GeneratedModifierCount = 0;

	UPROPERTY(VisibleInstanceOnly, Category = "Road Navigation|Results")
	bool bSettingsChangedSinceBake = true;

	UFUNCTION(CallInEditor, Category = "Road Navigation|Actions")
	void GenerateRoadNavigation();

	UFUNCTION(CallInEditor, Category = "Road Navigation|Actions")
	void ClearGeneratedRoadNavigation();

	UFUNCTION(CallInEditor, Category = "Road Navigation|Actions")
	void PreviewGeneratedRoadNavigation();

	UFUNCTION(CallInEditor, Category = "Road Navigation|Actions")
	void ApplyRoadColor();

	UFUNCTION(CallInEditor, Category = "Road Navigation|Actions")
	void RebuildNavigation();

	UFUNCTION(CallInEditor, Category = "Road Navigation|Actions")
	void ValidateGeneratedRoadNavigation();

	UFUNCTION(CallInEditor, Category = "Road Navigation|Actions")
	void CompareTestPaths();

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;
	virtual void PostEditUndo() override;
#endif
private:
	void Report(const FString& Message, bool bError = false);
};
