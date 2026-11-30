// Fill out your copyright notice in the Description page of Project Settings.


#include "Subsystems/MuksiStatusEffectDataSubsystem.h"

#include "Muksi/Contents/Battle/StatusEffect/MuksiStatusEffectRegistry.h"
#include "MuksiSettings/MuksiSubsystemSettings.h"
#include "Muksi/Contents/Battle/StatusEffect/StatusEffectRegistryDataAsset.h"

UMuksiStatusEffectDataSubsystem* UMuksiStatusEffectDataSubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject || !GEngine)
	{
		return nullptr;
	}

	UWorld* World = GEngine->GetWorldFromContextObject(
		WorldContextObject,
		EGetWorldErrorMode::ReturnNull
	);

	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;

	return GameInstance ? GameInstance->GetSubsystem<UMuksiStatusEffectDataSubsystem>() : nullptr;
}

void UMuksiStatusEffectDataSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	
	const UMuksiSubsystemSettings* Settings = GetDefault<UMuksiSubsystemSettings>();

	if (!Settings || Settings->StatusEffectRegistryDataAsset.IsNull())
	{
		UE_LOG(LogTemp, Error, TEXT("[StatusEffectDataSubsystem] Registry asset is not configured."));
		return;
	}

	UStatusEffectRegistryDataAsset* RegistryDataAsset = Settings->StatusEffectRegistryDataAsset.LoadSynchronous();

	if (!RegistryDataAsset)
	{
		UE_LOG(LogTemp, Error, TEXT("[StatusEffectDataSubsystem] Failed to load registry asset."));
		return;
	}

	Registry = NewObject<UMuksiStatusEffectRegistry>(this);

	if (!Registry || !Registry->Initialize(RegistryDataAsset))
	{
		UE_LOG(LogTemp, Error, TEXT("[StatusEffectDataSubsystem] Registry initialization failed."));
		Registry = nullptr;
	}
}

UStatusEffectDefinitionDataAsset* UMuksiStatusEffectDataSubsystem::FindDefinition(FName EffectID) const
{
	return Registry ? Registry->FindDefinition(EffectID) : nullptr;
}
