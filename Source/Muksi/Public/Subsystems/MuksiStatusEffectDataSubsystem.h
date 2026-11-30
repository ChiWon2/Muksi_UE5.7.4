// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MuksiStatusEffectDataSubsystem.generated.h"

/**
 * 
 */
class UMuksiStatusEffectRegistry;
class UStatusEffectDefinitionDataAsset;

UCLASS()
class MUKSI_API UMuksiStatusEffectDataSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	static UMuksiStatusEffectDataSubsystem* Get(const UObject* WorldContextObject);
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	UStatusEffectDefinitionDataAsset* FindDefinition(FName EffectID) const;

	UMuksiStatusEffectRegistry* GetRegistry() const { return Registry.Get(); }

private:
	UPROPERTY(Transient)
	TObjectPtr<UMuksiStatusEffectRegistry> Registry = nullptr;
};
