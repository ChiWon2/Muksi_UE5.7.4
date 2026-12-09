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

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	EBattleExecutionTargetPolicy TargetPolicy = EBattleExecutionTargetPolicy::TargetingResult;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage", meta = (ClampMin = "0"))
	int32 DamageValue = 0;

	UPROPERTY(EditAnywhere, Instanced, BlueprintReadWrite, Category = "Damage")
	TArray<TObjectPtr<UMuksiDamageModifier>> DamageModifiers;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	EDamageDefensePolicy DefensePolicy = EDamageDefensePolicy::ApplyDefense;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	bool bTriggerHitReaction = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX")
	FName HitFXDataAssetKey = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Presentation")
	FName FloatingTextStyleKey = TEXT("Damage");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	EDamageCalculationMode CalculationMode = EDamageCalculationMode::Fixed;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	bool bTriggerStatusEffectReactions = true;
};
