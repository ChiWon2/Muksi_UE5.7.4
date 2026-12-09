#include "Muksi/Contents/Travel/Public/Components/Foliage/WanderingFoliageLODComponent.h"

#include "Muksi/Contents/Travel/Public/Camera/WanderingCameraManager.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "PCGComponent.h"

namespace
{
	const FName TreeMeshTag(TEXT("WanderingFoliage.Tree"));
	const FName TopViewMeshTag(TEXT("WanderingFoliage.TopView"));
	const FName GrassMeshTag(TEXT("WanderingFoliage.Grass"));
}

UWanderingFoliageLODComponent::UWanderingFoliageLODComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UWanderingFoliageLODComponent::FFoliageMeshState::Restore(UStaticMeshComponent& MeshComponent) const
{
	MeshComponent.SetForcedLodModel(OriginalForcedLOD);
	MeshComponent.SetVisibility(bOriginallyVisible);
}

void UWanderingFoliageLODComponent::BeginPlay()
{
	Super::BeginPlay();

	const TInlineComponentArray<UPCGComponent*> PCGComponents(GetOwner());
	for (UPCGComponent* PCGComponent : PCGComponents)
	{
		PCGComponent->OnPCGGraphGeneratedDelegate.AddUObject(this, &ThisClass::HandlePCGChanged);
		PCGComponent->OnPCGGraphCleanedDelegate.AddUObject(this, &ThisClass::HandlePCGChanged);
	}

	for (TActorIterator<AWanderingCameraManager> CameraIterator(GetWorld()); CameraIterator && !CameraManager.IsValid(); ++CameraIterator)
		HandleActorSpawned(*CameraIterator);

	if (!CameraManager.IsValid())
		WatchForCamera();

	RefreshFoliageMeshes();
}

void UWanderingFoliageLODComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopWatchingForCamera();
	if (AWanderingCameraManager* Camera = CameraManager.Get())
	{
		Camera->OnFoliageViewStageChanged.RemoveAll(this);
		Camera->OnEndPlay.RemoveDynamic(this, &ThisClass::HandleCameraEndPlay);
	}
	CameraManager.Reset();

	const TInlineComponentArray<UPCGComponent*> PCGComponents(GetOwner());
	for (UPCGComponent* PCGComponent : PCGComponents)
	{
		PCGComponent->OnPCGGraphGeneratedDelegate.RemoveAll(this);
		PCGComponent->OnPCGGraphCleanedDelegate.RemoveAll(this);
	}

	for (const auto& Entry : FoliageMeshes)
	{
		if (UStaticMeshComponent* MeshComponent = Entry.Key.ResolveObjectPtr())
			Entry.Value.Restore(*MeshComponent);
	}
	FoliageMeshes.Reset();

	Super::EndPlay(EndPlayReason);
}

void UWanderingFoliageLODComponent::WatchForCamera()
{
	if (UWorld* World = GetWorld())
		ActorSpawnedHandle = World->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &ThisClass::HandleActorSpawned));
}

void UWanderingFoliageLODComponent::StopWatchingForCamera()
{
	if (!ActorSpawnedHandle.IsValid())
		return;

	if (UWorld* World = GetWorld())
		World->RemoveOnActorSpawnedHandler(ActorSpawnedHandle);
	ActorSpawnedHandle.Reset();
}

void UWanderingFoliageLODComponent::HandleActorSpawned(AActor* SpawnedActor)
{
	AWanderingCameraManager* Camera = Cast<AWanderingCameraManager>(SpawnedActor);
	if (!IsValid(Camera))
		return;

	const APlayerController* PlayerController = Cast<APlayerController>(Camera->GetOwner());
	const ULocalPlayer* LocalPlayer = PlayerController ? PlayerController->GetLocalPlayer() : nullptr;
	if (!LocalPlayer || !LocalPlayer->IsPrimaryPlayer())
		return;

	StopWatchingForCamera();
	CameraManager = Camera;
	Camera->OnFoliageViewStageChanged.AddUObject(this, &ThisClass::ApplyViewStage);
	Camera->OnEndPlay.AddDynamic(this, &ThisClass::HandleCameraEndPlay);
	ApplyViewStage(Camera->GetFoliageViewStage());
}

void UWanderingFoliageLODComponent::HandleCameraEndPlay(AActor* CameraActor, EEndPlayReason::Type EndPlayReason)
{
	AWanderingCameraManager* Camera = CastChecked<AWanderingCameraManager>(CameraActor);
	Camera->OnFoliageViewStageChanged.RemoveAll(this);
	Camera->OnEndPlay.RemoveDynamic(this, &ThisClass::HandleCameraEndPlay);
	CameraManager.Reset();

	if (EndPlayReason == EEndPlayReason::Destroyed || EndPlayReason == EEndPlayReason::RemovedFromWorld)
	{
		ApplyViewStage(EWanderingFoliageViewStage::Near);
		WatchForCamera();
	}
}

void UWanderingFoliageLODComponent::HandlePCGChanged(UPCGComponent*)
{
	RefreshFoliageMeshes();
}

void UWanderingFoliageLODComponent::RefreshFoliageMeshes()
{
	auto PreviousMeshes = MoveTemp(FoliageMeshes);
	const TInlineComponentArray<UStaticMeshComponent*> MeshComponents(GetOwner());
	for (UStaticMeshComponent* MeshComponent : MeshComponents)
	{
		const bool bGrass = MeshComponent->ComponentHasTag(GrassMeshTag);
		const bool bTopView = !bGrass && MeshComponent->ComponentHasTag(TopViewMeshTag);
		if ((!bGrass && !bTopView && !MeshComponent->ComponentHasTag(TreeMeshTag)) || !MeshComponent->GetStaticMesh())
			continue;

		const UInstancedStaticMeshComponent* InstancedMesh = Cast<UInstancedStaticMeshComponent>(MeshComponent);
		if (InstancedMesh && InstancedMesh->GetInstanceCount() == 0)
			continue;

		FFoliageMeshState State;
		const TObjectKey<UStaticMeshComponent> MeshKey(MeshComponent);
		if (!PreviousMeshes.RemoveAndCopyValue(MeshKey, State))
		{
			State.OriginalForcedLOD = MeshComponent->GetForcedLodModel();
			State.bOriginallyVisible = MeshComponent->GetVisibleFlag();
		}
		State.bTopView = bTopView;
		State.bGrass = bGrass;
		FoliageMeshes.Add(MeshKey, State);
	}

	for (const auto& Entry : PreviousMeshes)
	{
		if (UStaticMeshComponent* MeshComponent = Entry.Key.ResolveObjectPtr())
			Entry.Value.Restore(*MeshComponent);
	}

	const AWanderingCameraManager* Camera = CameraManager.Get();
	ApplyViewStage(Camera ? Camera->GetFoliageViewStage() : EWanderingFoliageViewStage::Near);
}

void UWanderingFoliageLODComponent::ApplyViewStage(EWanderingFoliageViewStage Stage)
{
	bool bShowTopView = false;
	if (Stage == EWanderingFoliageViewStage::TopView)
	{
		for (const auto& Entry : FoliageMeshes)
		{
			if (Entry.Value.bTopView && Entry.Key.ResolveObjectPtr())
			{
				bShowTopView = true;
				break;
			}
		}
	}

	for (const auto& Entry : FoliageMeshes)
	{
		UStaticMeshComponent* MeshComponent = Entry.Key.ResolveObjectPtr();
		if (!MeshComponent)
			continue;

		const FFoliageMeshState& State = Entry.Value;
		const int32 RequestedLOD = GetLODForStage(Stage, State.bGrass);
		const bool bShowRegularMesh = (State.bGrass ? RequestedLOD >= 0 : !bShowTopView) && State.bOriginallyVisible;
		MeshComponent->SetVisibility(State.bTopView ? bShowTopView : bShowRegularMesh);

		if (State.bTopView || !bShowRegularMesh || MeshComponent->IsA<UHierarchicalInstancedStaticMeshComponent>())
			continue;

		const UStaticMesh* Mesh = MeshComponent->GetStaticMesh();
		if (!Mesh || (MeshComponent->HasValidNaniteData() && !MeshComponent->IsDisallowNanite()))
			continue;

		const int32 MaxLOD = Mesh->GetNumLODs() - 1;
		const int32 ForcedLOD = RequestedLOD < 0 || MaxLOD < 0 ? State.OriginalForcedLOD : FMath::Min(RequestedLOD, MaxLOD) + 1;
		MeshComponent->SetForcedLodModel(ForcedLOD);
	}
}

int32 UWanderingFoliageLODComponent::GetLODForStage(EWanderingFoliageViewStage Stage, bool bGrass) const
{
	switch (Stage)
	{
	case EWanderingFoliageViewStage::Medium:
		return bGrass ? GrassMediumLOD : MediumLOD;
	case EWanderingFoliageViewStage::Far:
		return bGrass ? GrassFarLOD : FarLOD;
	case EWanderingFoliageViewStage::TopView:
		return bGrass ? GrassTopViewFallbackLOD : TopViewFallbackLOD;
	default:
		return bGrass ? GrassNearLOD : NearLOD;
	}
}
