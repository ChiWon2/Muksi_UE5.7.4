#include "Muksi/Contents/Travel/Public/Components/Player/MuksiOutfitComponent.h"

#include "ChaosClothAsset/ClothAsset.h"
#include "ChaosClothAsset/ClothComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"

#include "Muksi/Contents/Travel/Public/Characters/MuksiWorldCharacter.h"
#include "Muksi/Contents/Travel/Public/Components/Player/EquipmentComponent.h"
#include "Muksi/Contents/Travel/Public/Components/WorldMap/WorldMapMarkerComponent.h"
#include "Muksi/Contents/Travel/Public/Data/Items/MuksiItemDataAsset.h"
#include "Muksi/Contents/Travel/Public/Data/Items/MuksiOutfitDataAsset.h"

UMuksiOutfitComponent::UMuksiOutfitComponent()
{
	PrimaryComponentTick.bStartWithTickEnabled = false;

#if WITH_EDITOR
	PrimaryComponentTick.bCanEverTick = true;
	bTickInEditor = true;
#else
	PrimaryComponentTick.bCanEverTick = false;
#endif
}

void UMuksiOutfitComponent::BeginPlay()
{
	Super::BeginPlay();

	SetComponentTickEnabled(false);

#if WITH_EDITOR
	PreviewAttemptsRemaining = 0;
#endif

	if (!InitializeComponents())
	{
		return;
	}

	CreateSharedClothPart();

	if (!IsValid(SharedClothPart.Get()))
	{
		return;
	}

	Equipment->OnEquipmentSlotChanged.AddUObject(
		this,
		&ThisClass::HandleEquipmentSlotChanged
	);

	RefreshOutfit();
}

void UMuksiOutfitComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (IsValid(Equipment.Get()))
	{
		Equipment->OnEquipmentSlotChanged.RemoveAll(this);
	}

	Super::EndPlay(EndPlayReason);
}

bool UMuksiOutfitComponent::InitializeComponents()
{
	OwnerCharacter = Cast<AMuksiWorldCharacter>(GetOwner());

	if (!IsValid(OwnerCharacter.Get()))
	{
		return false;
	}

	Equipment = OwnerCharacter->GetEquipmentComponent();

	if (!IsValid(Equipment.Get()))
	{
		return false;
	}

	TArray<USkeletalMeshComponent*> Components;
	OwnerCharacter->GetComponents<USkeletalMeshComponent>(
		Components
	);

	const auto FindPart =
		[&Components](FName Name)
		-> USkeletalMeshComponent*
		{
			for (USkeletalMeshComponent* Component : Components)
			{
				if (IsValid(Component)
					&& Component->GetFName() == Name)
				{
					return Component;
				}
			}

			return nullptr;
		};

	BodyPart = FindPart(BodyComponentName);
	UpperPart = FindPart(UpperComponentName);
	LowerPart = FindPart(LowerComponentName);
	ClothPart = FindPart(ClothComponentName);

	if (!IsValid(BodyPart.Get())
		|| !IsValid(UpperPart.Get())
		|| !IsValid(LowerPart.Get())
		|| !IsValid(ClothPart.Get()))
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("Muksi Outfit: required components are missing on %s"),
			*GetNameSafe(GetOwner())
		);
		return false;
	}

	if (!BodyPart->GetSkeletalMeshAsset())
	{
		return false;
	}

	TSet<USkeletalMeshComponent*> UniqueParts;
	UniqueParts.Add(BodyPart.Get());
	UniqueParts.Add(UpperPart.Get());
	UniqueParts.Add(LowerPart.Get());
	UniqueParts.Add(ClothPart.Get());

	if (UniqueParts.Num() != 4)
	{
		return false;
	}

	USkeletalMeshComponent* OutfitParts[] =
	{
		UpperPart.Get(),
		LowerPart.Get(),
		ClothPart.Get()
	};

	UWorldMapMarkerComponent* Marker =
		OwnerCharacter->FindComponentByClass<
		UWorldMapMarkerComponent
		>();

	const bool bGameWorld =
		GetWorld() && GetWorld()->IsGameWorld();

	for (USkeletalMeshComponent* Part : OutfitParts)
	{
		Part->SetLeaderPoseComponent(BodyPart.Get(), true);

		if (Marker && bGameWorld)
		{
			Marker->AddVisualComponent(Part);
		}
	}

	return true;
}

void UMuksiOutfitComponent::CreateSharedClothPart()
{
	if (IsValid(SharedClothPart.Get()))
	{
		return;
	}

	const FName PartName = MakeUniqueObjectName(
		OwnerCharacter.Get(),
		UChaosClothComponent::StaticClass(),
		TEXT("OutfitSharedCloth")
	);

	UChaosClothComponent* Part =
		NewObject<UChaosClothComponent>(
			OwnerCharacter.Get(),
			PartName,
			RF_Transient | RF_DuplicateTransient
		);

	Part->SetupAttachment(BodyPart.Get());
	Part->SetLeaderPoseComponent(BodyPart.Get(), true);
	Part->SetBindToLeaderComponent(false);
	Part->SetEnableSimulation(false);

#if WITH_EDITOR
	Part->SetSimulateInEditor(false);
#endif

	Part->SetCollisionProfileName(
		UCollisionProfile::NoCollision_ProfileName
	);
	Part->SetGenerateOverlapEvents(false);
	Part->SetCanEverAffectNavigation(false);

	Part->RegisterComponent();
	Part->AddTickPrerequisiteComponent(BodyPart.Get());
	Part->SetComponentTickEnabled(false);

	SharedClothPart = Part;

	if (GetWorld() && GetWorld()->IsGameWorld())
	{
		if (UWorldMapMarkerComponent* Marker =
			OwnerCharacter->FindComponentByClass<
			UWorldMapMarkerComponent
			>())
		{
			Marker->AddVisualComponent(Part);
		}
	}
}

void UMuksiOutfitComponent::HandleEquipmentSlotChanged(EMuksiEquipmentSlot Slot)
{
	if (Slot == EMuksiEquipmentSlot::Armor)
	{
		RefreshOutfit();
	}
}

void UMuksiOutfitComponent::RefreshOutfit()
{
	if (!IsValid(Equipment.Get())
		|| !IsValid(BodyPart.Get())
		|| !IsValid(UpperPart.Get())
		|| !IsValid(LowerPart.Get())
		|| !IsValid(ClothPart.Get())
		|| !IsValid(SharedClothPart.Get()))
	{
		return;
	}

	const UMuksiOutfitDataAsset* Outfit =
		DefaultOutfit.Get();

	FMuksiInventoryEntry Entry;

	if (Equipment->GetEquippedItem(
		EMuksiEquipmentSlot::Armor,
		Entry
	)
		&& IsValid(Entry.ItemData.Get())
		&& IsValid(Entry.ItemData->OutfitSet.Get()))
	{
		Outfit = Entry.ItemData->OutfitSet.Get();
	}

	ApplyOutfit(Outfit);
}

void UMuksiOutfitComponent::ApplySkeletalPart(USkeletalMeshComponent& Part, USkeletalMesh* Mesh)
{
	if (Part.GetSkeletalMeshAsset() != Mesh)
	{
		Part.SetSkeletalMeshAsset(Mesh);
	}

	Part.SetLeaderPoseComponent(BodyPart.Get(), true);
}

void UMuksiOutfitComponent::ApplyOutfit(const UMuksiOutfitDataAsset* Outfit)
{
	ApplySkeletalPart(
		*UpperPart,
		Outfit ? Outfit->UpperMesh.Get() : nullptr
	);

	ApplySkeletalPart(
		*LowerPart,
		Outfit ? Outfit->LowerMesh.Get() : nullptr
	);

	ApplySkeletalPart(
		*ClothPart,
		Outfit ? Outfit->ClothMesh.Get() : nullptr
	);

	UChaosClothAsset* SharedAsset =
		Outfit ? Outfit->SharedClothAsset.Get() : nullptr;

	const bool bAssetChanged =
		SharedClothPart->GetAsset() != SharedAsset;

	if (bAssetChanged)
	{
		SharedClothPart->SetEnableSimulation(false);
		SharedClothPart->SetAsset(SharedAsset);
	}

	const bool bHasSharedAsset = SharedAsset != nullptr;
	const bool bGameWorld =
		GetWorld() && GetWorld()->IsGameWorld();

	SharedClothPart->SetEnableSimulation(
		bGameWorld && bHasSharedAsset
	);

	SharedClothPart->SetComponentTickEnabled(
		bGameWorld && bHasSharedAsset
	);

#if WITH_EDITOR
	if (!bGameWorld)
	{
		SharedClothPart->SetSimulateInEditor(false);
	}
#endif

	if (bGameWorld && bHasSharedAsset && bAssetChanged)
	{
		SharedClothPart->ForceNextUpdateTeleportAndReset();
	}
}

void UMuksiOutfitComponent::OnRegister()
{
	Super::OnRegister();

#if WITH_EDITOR
	PreviewDefaultOutfit();
#endif
}

void UMuksiOutfitComponent::OnUnregister()
{
	// Editor Preview
#if WITH_EDITOR
	PreviewAttemptsRemaining = 0;

	const UWorld* World = GetWorld();

	if (World && !World->IsGameWorld())
	{
		if (IsValid(SharedClothPart.Get()))
		{
			UChaosClothComponent* PreviewPart =
				SharedClothPart.Get();

			SharedClothPart = nullptr;
			PreviewPart->DestroyComponent();
		}
	}
#endif

	Super::OnUnregister();
}

void UMuksiOutfitComponent::PreviewDefaultOutfit()
{
#if WITH_EDITOR
	const UWorld* World = GetWorld();
	const AActor* Owner = GetOwner();

	if (!World
		|| World->IsGameWorld()
		|| !Owner
		|| Owner->IsTemplate()
		|| IsTemplate())
	{
		return;
	}

	PreviewAttemptsRemaining = 8;
	SetComponentTickEnabled(true);
#endif
}

void UMuksiOutfitComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(
		DeltaTime,
		TickType,
		ThisTickFunction
	);

#if WITH_EDITOR
	const UWorld* World = GetWorld();

	if (!World
		|| World->IsGameWorld()
		|| PreviewAttemptsRemaining <= 0)
	{
		SetComponentTickEnabled(false);
		return;
	}

	--PreviewAttemptsRemaining;

	if (TryPreviewDefaultOutfit())
	{
		PreviewAttemptsRemaining = 0;
		SetComponentTickEnabled(false);
	}
	else if (PreviewAttemptsRemaining <= 0)
	{
		SetComponentTickEnabled(false);

		UE_LOG(
			LogTemp,
			Warning,
			TEXT(
				"Muksi Outfit preview could not initialize on %s. "
				"Check Body/Upper/Lower/Cloth component names."
			),
			*GetNameSafe(GetOwner())
		);
	}
#endif
}

#if WITH_EDITOR
bool UMuksiOutfitComponent::TryPreviewDefaultOutfit()
{
	AMuksiWorldCharacter* Character =
		Cast<AMuksiWorldCharacter>(GetOwner());

	if (!Character || Character->IsTemplate())
	{
		return false;
	}

	TArray<USkeletalMeshComponent*> Components;
	Character->GetComponents<USkeletalMeshComponent>(
		Components
	);

	const auto FindRegisteredPart =
		[&Components](FName Name)
		-> USkeletalMeshComponent*
		{
			for (USkeletalMeshComponent* Component : Components)
			{
				if (IsValid(Component)
					&& Component->IsRegistered()
					&& Component->GetFName() == Name)
				{
					return Component;
				}
			}

			return nullptr;
		};

	USkeletalMeshComponent* PreviewBody =
		FindRegisteredPart(BodyComponentName);

	if (!PreviewBody
		|| !PreviewBody->GetSkeletalMeshAsset()
		|| !FindRegisteredPart(UpperComponentName)
		|| !FindRegisteredPart(LowerComponentName)
		|| !FindRegisteredPart(ClothComponentName))
	{
		return false;
	}

	if (!InitializeComponents())
	{
		return false;
	}

	CreateSharedClothPart();

	if (!IsValid(SharedClothPart.Get()))
	{
		return false;
	}

	// 에디터에서는 장착 아이템을 조회하지 않고
	// BP에서 지정한 기본 의상을 표시합니다.
	ApplyOutfit(DefaultOutfit.Get());

	return true;
}
#endif