#pragma once

#include "CoreMinimal.h"
#include "Muksi/Contents/Battle/Execution/Data/BattleExecutionTypes.h"
#include "Muksi/Contents/Battle/Execution/Executions/Damage/Modifier/DamageModifier.h"
#include "DamageExecutionData.generated.h"

UENUM(BlueprintType)
enum class EDamageDefensePolicy : uint8
{
	ApplyDefense,
	IgnoreDefense
};

UENUM(BlueprintType)
enum class EDamageCalculationMode : uint8
{
	Fixed,
	WeaponAttack
};

USTRUCT(BlueprintType)
struct FDamageExecutionData : public FBattleExecutionData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage")
	EBattleExecutionTargetPolicy TargetPolicy = EBattleExecutionTargetPolicy::TargetingResult;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage", meta = (ClampMin = "0"))
	int32 DamageValue = 0;

	UPROPERTY(EditAnywhere, Instanced, BlueprintReadOnly, Category = "Damage")
	TArray<TObjectPtr<UMuksiDamageModifier>> DamageModifiers;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage")
	EDamageDefensePolicy DefensePolicy = EDamageDefensePolicy::ApplyDefense;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage")
	bool bTriggerHitReaction = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FX")
	FName HitFXDataAssetKey = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
	FName FloatingTextStyleKey = TEXT("Damage");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage")
	EDamageCalculationMode CalculationMode = EDamageCalculationMode::Fixed;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage")
	bool bTriggerStatusEffectReactions = true;
};
