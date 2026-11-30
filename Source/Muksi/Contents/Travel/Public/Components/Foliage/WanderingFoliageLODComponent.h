#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Muksi/Contents/Travel/Public/Camera/WanderingCameraManager.h"
#include "UObject/ObjectKey.h"
#include "WanderingFoliageLODComponent.generated.h"

class UPCGComponent;
class UStaticMeshComponent;

UCLASS(ClassGroup = (Wandering), meta = (BlueprintSpawnableComponent))
class MUKSI_API UWanderingFoliageLODComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWanderingFoliageLODComponent();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditAnywhere, Category = "Wandering Foliage|Tree LOD", meta = (ClampMin = "-1", ToolTip = "Static Mesh LOD index. -1 keeps the component's original LOD setting."))
	int32 NearLOD = 0;

	UPROPERTY(EditAnywhere, Category = "Wandering Foliage|Tree LOD", meta = (ClampMin = "-1"))
	int32 MediumLOD = 1;

	UPROPERTY(EditAnywhere, Category = "Wandering Foliage|Tree LOD", meta = (ClampMin = "-1"))
	int32 FarLOD = 2;

	UPROPERTY(EditAnywhere, Category = "Wandering Foliage|Tree LOD", meta = (ClampMin = "-1", ToolTip = "Static Mesh LOD index used when this actor has no top-view meshes."))
	int32 TopViewFallbackLOD = 3;

	UPROPERTY(EditAnywhere, Category = "Wandering Foliage|Grass LOD", meta = (DisplayName = "Near LOD", ClampMin = "-1", ToolTip = "Static Mesh LOD index. -1 hides grass in this stage."))
	int32 GrassNearLOD = 0;

	UPROPERTY(EditAnywhere, Category = "Wandering Foliage|Grass LOD", meta = (DisplayName = "Medium LOD", ClampMin = "-1", ToolTip = "Static Mesh LOD index. -1 hides grass in this stage."))
	int32 GrassMediumLOD = 1;

	UPROPERTY(EditAnywhere, Category = "Wandering Foliage|Grass LOD", meta = (DisplayName = "Far LOD", ClampMin = "-1", ToolTip = "Static Mesh LOD index. -1 hides grass in this stage."))
	int32 GrassFarLOD = -1;

	UPROPERTY(EditAnywhere, Category = "Wandering Foliage|Grass LOD", meta = (DisplayName = "Top View Fallback LOD", ClampMin = "-1", ToolTip = "Static Mesh LOD index. -1 hides grass in this stage."))
	int32 GrassTopViewFallbackLOD = -1;

private:
	struct FFoliageMeshState
	{
		void Restore(UStaticMeshComponent& MeshComponent) const;

		int32 OriginalForcedLOD = 0;
		bool bOriginallyVisible = true;
		bool bTopView = false;
		bool bGrass = false;
	};

	void WatchForCamera();
	void StopWatchingForCamera();
	void HandleActorSpawned(AActor* SpawnedActor);

	UFUNCTION()
	void HandleCameraEndPlay(AActor* CameraActor, EEndPlayReason::Type EndPlayReason);

	void HandlePCGChanged(UPCGComponent* PCGComponent);
	void RefreshFoliageMeshes();
	void ApplyViewStage(EWanderingFoliageViewStage Stage);
	int32 GetLODForStage(EWanderingFoliageViewStage Stage, bool bGrass) const;

	TWeakObjectPtr<AWanderingCameraManager> CameraManager;
	FDelegateHandle ActorSpawnedHandle;
	TMap<TObjectKey<UStaticMeshComponent>, FFoliageMeshState> FoliageMeshes;
};
