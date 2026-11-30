#include "Muksi/Contents/Battle/Execution/Executions/Damage/DamageExecution.h"

#include "Muksi/Contents/Battle/Character/BattleCharacterBase.h"
#include "Muksi/Contents/Battle/Character/BattleStatComponent.h"
#include "Muksi/Contents/Battle/Grid/BattleGridManager.h"
#include "Muksi/Contents/Battle/Data/MuksiBattleCardDataAsset.h"
#include "Muksi/Contents/Battle/Execution/Data/BattleExecutionTypes.h"
#include "Muksi/Contents/Battle/Execution/Executions/Damage/DamageExecutionData.h"
#include "Muksi/Contents/Battle/Execution/Executions/Damage/Modifier/DamageModifier.h"
#include "Muksi/Contents/Battle/Execution/Executions/HitReaction/HitReactionExecution.h"
#include "Muksi/Contents/Battle/Execution/Executions/HitReaction/HitReactionExecutionData.h"
#include "Muksi/Contents/Battle/StatusEffect/MuksiStatusEffectComponent.h"
#include "Muksi/Contents/Battle/FX/MuksiBattleFXComponent.h"

namespace
{
	struct FPendingHitResponse
	{
		TArray<FBattleExecutionEntry> ExecutionEntries;
		FBattleExecutionContext Context;
	};
}

void UDamageExecution::Execute(const FBattleExecutionContext& Context, FBattleExecutionFinished OnFinished)
{
	CachedOnFinished = MoveTemp(OnFinished);

	const FDamageExecutionData* DamageData = Context.GetExecutionData<FDamageExecutionData>();

	if (!DamageData)
	{
		CompleteDamageExecution();
		return;
	}

	TArray<ABattleCharacterBase*> TargetCharacters;
	CollectTargets(Context, *DamageData, TargetCharacters);

	TArray<FPendingHitResponse> PendingHitResponses;

	for (ABattleCharacterBase* TargetCharacter : TargetCharacters)
	{
		FPendingHitResponse HitResponse;
		HitResponse.Context = Context;
		HitResponse.Context.ExecutionTarget = TargetCharacter;
		HitResponse.Context.ExecutionData.Reset();

		FName HitReactionAnimKey = NAME_None;

		const int32 AppliedDamage = ApplyDamageToTarget(Context, *DamageData, TargetCharacter, HitReactionAnimKey);
		PlayHitFX(Context, *DamageData, TargetCharacter, AppliedDamage, HitReactionAnimKey);
		BuildHitResponseExecutionEntries(HitResponse.Context, *DamageData, TargetCharacter, AppliedDamage, HitReactionAnimKey, HitResponse.ExecutionEntries);

		if (!HitResponse.ExecutionEntries.IsEmpty())
			PendingHitResponses.Add(MoveTemp(HitResponse));
	}

	for (const FPendingHitResponse& HitResponse : PendingHitResponses)
	{
		if (!Context.CanRequestRuntimeExecutionEntries())
			continue;

		Context.RequestRuntimeExecutionEntries.Execute(
			HitResponse.ExecutionEntries,
			HitResponse.Context,
			FSimpleDelegate());
	}

	CompleteDamageExecution();
}

void UDamageExecution::CollectTargets(const FBattleExecutionContext& Context, const FDamageExecutionData& DamageData, TArray<ABattleCharacterBase*>& OutTargets) const
{
	OutTargets.Reset();

	switch (DamageData.TargetPolicy)
	{
	case EBattleExecutionTargetPolicy::ExecutionTarget:
		if (Context.ExecutionTarget)
			OutTargets.Add(Context.ExecutionTarget);
		return;
	case EBattleExecutionTargetPolicy::Attacker:
		if (Context.Attacker)
			OutTargets.Add(Context.Attacker);
		return;
	case EBattleExecutionTargetPolicy::TargetingResult:
	default:
		break;
	}

	if (!Context.BattleGridManager)
		return;

	const FTargetingStepResult* StepResult = Context.GetLastTargetingStepResult();
	if (!StepResult)
		return;

	for (ABattleCharacterBase* TargetCharacter : StepResult->GetAllTargets())
	{
		if (TargetCharacter && TargetCharacter != Context.Attacker)
			OutTargets.AddUnique(TargetCharacter);
	}
}

int32 UDamageExecution::ApplyDamageModifiers(const FBattleExecutionContext& Context, const FDamageExecutionData& DamageData, ABattleCharacterBase* TargetCharacter) const
{
	int32 ModifiedDamage = DamageData.DamageValue;
	
	//무기 스탯 관련 대미지 계산
	if (DamageData.CalculationMode == EDamageCalculationMode::WeaponAttack)
	{
		if (!IsValid(Context.Attacker.Get()) || !IsValid(Context.Card.Get()))
		{
			UE_LOG(LogTemp, Warning,
				TEXT("[DamageExecution] Invalid Attacker or Card"));
			return 0;
		}

		const UBattleStatComponent* AttackerStat = Context.Attacker->GetBattleStatComponent();

		if (!IsValid(AttackerStat))
		{
			return 0;
		}

		const float Attack = AttackerStat->GetAttack();
		const int32 WeaponBonus = AttackerStat->GetWeaponMasteryBonus(Context.Card->WeaponType);

		ModifiedDamage = FMath::Max(0,FMath::RoundToInt(Attack + WeaponBonus));

		UE_LOG(LogTemp, Log,
			TEXT("[DamageExecution] Attack=%.1f WeaponBonus=%d BaseDamage=%d"),
			Attack,
			WeaponBonus,
			ModifiedDamage);
	}

	//기존 DamageModifier <- 출혈이나 화상같은 기본 대미지 계산
	for (const UMuksiDamageModifier* DamageModifier : DamageData.DamageModifiers)
	{
		if (!DamageModifier)
			continue;

		ModifiedDamage = DamageModifier->ModifyDamage(Context, TargetCharacter, ModifiedDamage);
	}

	return FMath::Max(0, ModifiedDamage);
}

int32 UDamageExecution::ApplyDamageToTarget(const FBattleExecutionContext& Context, const FDamageExecutionData& DamageData, ABattleCharacterBase* TargetCharacter, FName& OutHitReactionAnimKey) const
{
	if (!TargetCharacter)
		return 0;

	int32 FinalDamage = ApplyDamageModifiers(Context, DamageData, TargetCharacter);

	if (Context.ExecutionMode == EBattleExecutionMode::ActualBattle && DamageData.DefensePolicy == EDamageDefensePolicy::ApplyDefense)
	{
		if (UMuksiStatusEffectComponent* StatusEffectComponent = TargetCharacter->GetStatusEffectComponent())
			FinalDamage = StatusEffectComponent->ApplyIncomingDamageModifiers(FinalDamage, OutHitReactionAnimKey);
	}

	if (FinalDamage <= 0)
	{
		UE_LOG(LogTemp, Log, TEXT("[DamageExecution] BaseDamage=%d ModifiedDamage=0 Target=%s"), DamageData.DamageValue, *GetNameSafe(TargetCharacter));
		return 0;
	}

	const int32 PreviousHP = FMath::RoundToInt(TargetCharacter->GetCurrentHP());
	const int32 NewHP = FMath::Max(0, PreviousHP - FinalDamage);
	if (Context.ExecutionMode == EBattleExecutionMode::ActualBattle)
		TargetCharacter->GetBattleStatComponent()->ApplyHPChange(-FinalDamage, DamageData.FloatingTextStyleKey);
	else
		TargetCharacter->SetCurrentHP(NewHP);

	const int32 AppliedDamage = PreviousHP - NewHP;
	UE_LOG(LogTemp, Log, TEXT("[DamageExecution] BaseDamage=%d FinalDamage=%d AppliedDamage=%d Target=%s NewHP=%d"), DamageData.DamageValue, FinalDamage, AppliedDamage, *GetNameSafe(TargetCharacter), NewHP);

	return AppliedDamage;
}

void UDamageExecution::PlayHitFX(const FBattleExecutionContext& Context, const FDamageExecutionData& DamageData, ABattleCharacterBase* TargetCharacter, int32 AppliedDamage, FName HitReactionAnimKey) const
{
	if (Context.ExecutionMode != EBattleExecutionMode::ActualBattle)
		return;

	if (DamageData.HitFXDataAssetKey.IsNone())
		return;

	if (AppliedDamage <= 0 && HitReactionAnimKey.IsNone())
		return;

	if (!TargetCharacter)
		return;

	if (UMuksiBattleFXComponent* BattleFXComponent = TargetCharacter->GetBattleFXComponent())
		BattleFXComponent->PlayImpactFXByDataAssetKey(DamageData.HitFXDataAssetKey);
}

void UDamageExecution::BuildHitResponseExecutionEntries(const FBattleExecutionContext& Context, const FDamageExecutionData& DamageData, ABattleCharacterBase* TargetCharacter, int32 AppliedDamage, FName HitReactionAnimKey, TArray<FBattleExecutionEntry>& OutExecutionEntries) const
{
	if (!TargetCharacter)
		return;

	if (DamageData.bTriggerHitReaction && (AppliedDamage > 0 || !HitReactionAnimKey.IsNone()))
	{
		FBattleExecutionEntry HitReactionEntry;
		HitReactionEntry.ExecutionClass = UHitReactionExecution::StaticClass();

		if (!HitReactionAnimKey.IsNone())
		{
			FHitReactionExecutionData HitReactionData;
			HitReactionData.AnimKey = HitReactionAnimKey;
			HitReactionEntry.ExecutionData.InitializeAs<FHitReactionExecutionData>(HitReactionData);
		}

		OutExecutionEntries.Add(MoveTemp(HitReactionEntry));
	}

	if (AppliedDamage <= 0)
		return;

	if (Context.ExecutionMode != EBattleExecutionMode::ActualBattle || !DamageData.bTriggerStatusEffectReactions)
		return;

	if (Context.Attacker)
	{
		if (UMuksiStatusEffectComponent* AttackerStatusEffects = Context.Attacker->GetStatusEffectComponent())
			AttackerStatusEffects->AppendHitDealtExecutionEntries(Context, AppliedDamage, OutExecutionEntries);
	}

	if (UMuksiStatusEffectComponent* TargetStatusEffects = TargetCharacter->GetStatusEffectComponent())
		TargetStatusEffects->AppendHitReceivedExecutionEntries(Context, AppliedDamage, OutExecutionEntries);
}

void UDamageExecution::CompleteDamageExecution()
{
	if (IsExecutionFinished())
		return;

	FinishExecution(CachedOnFinished);
}

const UScriptStruct* UDamageExecution::GetExecutionDataStruct() const
{
	return FDamageExecutionData::StaticStruct();
}
