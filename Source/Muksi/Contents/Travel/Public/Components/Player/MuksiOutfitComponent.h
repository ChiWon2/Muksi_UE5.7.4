#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Muksi/Contents/Travel/Public/MuksiTypes/MuksiItemTypes.h"
#include "MuksiOutfitComponent.generated.h"

class AMuksiWorldCharacter;
class UEquipmentComponent;
class UMuksiOutfitDataAsset;
class USkeletalMesh;
class USkeletalMeshComponent;
class UChaosClothComponent;

UCLASS(
	ClassGroup = (Custom),
	meta = (BlueprintSpawnableComponent,DisplayName = "Muksi Outfit")
)

class MUKSI_API UMuksiOutfitComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UMuksiOutfitComponent();

	UFUNCTION(BlueprintCallable, Category = "Outfit")
	void RefreshOutfit();

	UFUNCTION(CallInEditor, Category = "Outfit")
	void PreviewDefaultOutfit();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	virtual void OnRegister() override;
	virtual void OnUnregister() override;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:

	//Default Outfit
	UPROPERTY(EditDefaultsOnly, Category = "Outfit")
	TObjectPtr<UMuksiOutfitDataAsset> DefaultOutfit = nullptr;


	//Component
	UPROPERTY(EditDefaultsOnly, Category = "Outfit|Components")
	FName BodyComponentName = TEXT("CommonBody");

	UPROPERTY(EditDefaultsOnly, Category = "Outfit|Components")
	FName UpperComponentName = TEXT("Upper");

	UPROPERTY(EditDefaultsOnly, Category = "Outfit|Components")
	FName LowerComponentName = TEXT("Lower");

	UPROPERTY(EditDefaultsOnly, Category = "Outfit|Components")
	FName ClothComponentName = TEXT("Cloth");

	UPROPERTY(Transient)
	TObjectPtr<AMuksiWorldCharacter> OwnerCharacter;

	UPROPERTY(Transient)
	TObjectPtr<UEquipmentComponent> Equipment;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> BodyPart;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> UpperPart;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> LowerPart;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> ClothPart;

	UPROPERTY(Transient, DuplicateTransient)
	TObjectPtr<UChaosClothComponent> SharedClothPart;

	bool InitializeComponents();

	void CreateSharedClothPart();

	void HandleEquipmentSlotChanged(EMuksiEquipmentSlot Slot);

	void ApplyOutfit(const UMuksiOutfitDataAsset* Outfi);

	void ApplySkeletalPart(USkeletalMeshComponent& Part,USkeletalMesh* Mesh);

#if WITH_EDITOR
	bool TryPreviewDefaultOutfit();

	int32 PreviewAttemptsRemaining = 0;
#endif

};