#include "Muksi/Contents/Battle/Execution/Executions/PlayMontage/PlayMontageExecution.h"

#include "Muksi/Contents/Battle/Animations/MuksiBattleAnimationComponent.h"
#include "Muksi/Contents/Battle/Character/BattleCharacterBase.h"
#include "Muksi/Contents/Battle/Execution/Executions/PlayMontage/PlayMontageExecutionData.h"
#include "Muksi/Contents/Battle/FX/MuksiBattleFXComponent.h"

void UPlayMontageExecution::Execute(const FBattleExecutionContext& Context, FBattleExecutionFinished OnFinished)
{
	CachedOnFinished = OnFinished;

	if (!Context.Attacker)
	{
		FinishPlayMontage();
		return;
	}

	const FPlayMontageExecutionData* MontageData = Context.GetExecutionData<FPlayMontageExecutionData>();

	if (!MontageData || MontageData->AnimKey.IsNone() || (!MontageData->bUseCharacterMontage && MontageData->Montage.IsNull()))
	{
		UE_LOG(
		LogTemp,
		Warning,
		TEXT("[PlayMontageExecution] Invalid montage execution data. "
			 "Card=%s Attacker=%s World=%d "
			 "HasData=%s AnimKey=%s "
			 "UseCharacterMontage=%s Montage=%s"),

		*GetNameSafe(Context.Card.Get()),
		*GetNameSafe(Context.Attacker.Get()),
		static_cast<int32>(Context.GridWorldType),

		MontageData
			? TEXT("true")
			: TEXT("false"),

		MontageData
			? *MontageData->AnimKey.ToString()
			: TEXT("Invalid"),

		MontageData
			? (MontageData->bUseCharacterMontage
				? TEXT("true")
				: TEXT("false"))
			: TEXT("Invalid"),

		MontageData
			? *MontageData->Montage.ToSoftObjectPath().ToString()
			: TEXT("Invalid")
	);

		FinishPlayMontage();
		return;
	}

	AnimationComponent = Context.Attacker->FindComponentByClass<UMuksiBattleAnimationComponent>();

	if (!AnimationComponent)
	{
		UE_LOG(LogTemp, Warning, TEXT("[PlayMontageExecution] AnimationComponent not found. Attacker=%s"), *GetNameSafe(Context.Attacker.Get()));
		FinishPlayMontage();
		return;
	}

	// 애니메이션 참조 방식에 따라 Montage 검색
	if (MontageData->bUseCharacterMontage)
	{
		// 캐릭터 전용 AnimationDataAsset에서 검색
		PlayingMontage =
			AnimationComponent->FindMontage(MontageData->AnimKey);
	}
	else
	{
		// 스킬 Execution에 등록된 Montage 사용
		PlayingMontage = MontageData->Montage.Get();
	}

	// Montage 검색 실패
	if (!PlayingMontage)
	{
		UE_LOG(LogTemp, Error,
			TEXT("[PlayMontageExecution] Montage not found. AnimKey=%s, UseCharacterMontage=%s"),
			*MontageData->AnimKey.ToString(),
			MontageData->bUseCharacterMontage ? TEXT("true") : TEXT("false"));

		FinishPlayMontage();
		return;
	}

	BattleFXComponent = Context.Attacker->GetBattleFXComponent();
	if (BattleFXComponent && MontageData->bWaitForMontageEnd)
		BattleFXComponent->SetRuntimeFXMappings(MontageData->FXMappings);

	if (MontageData->bWaitForMontageEnd)
		AnimationComponent->OnBattleAnimationFinished.AddUniqueDynamic(this, &UPlayMontageExecution::HandleMontageFinished);

	if (!AnimationComponent->PlayBattleMontage(PlayingMontage, MontageData->AnimKey, MontageData->PlayRate))
	{
		if (MontageData->bWaitForMontageEnd)
			AnimationComponent->OnBattleAnimationFinished.RemoveDynamic(this, &UPlayMontageExecution::HandleMontageFinished);

		PlayingMontage = nullptr;
		FinishPlayMontage();
		return;
	}

	if (!MontageData->bWaitForMontageEnd)
		FinishPlayMontage();
}

void UPlayMontageExecution::HandleMontageFinished(UAnimMontage* Montage, bool bInterrupted)
{
	static_cast<void>(bInterrupted);

	if (Montage != PlayingMontage)
		return;

	FinishPlayMontage();
}

void UPlayMontageExecution::FinishPlayMontage()
{
	if (IsExecutionFinished())
		return;

	if (AnimationComponent)
		AnimationComponent->OnBattleAnimationFinished.RemoveDynamic(this, &UPlayMontageExecution::HandleMontageFinished);

	if (BattleFXComponent)
		BattleFXComponent->ClearRuntimeFXMappings();

	AnimationComponent = nullptr;
	PlayingMontage = nullptr;
	BattleFXComponent = nullptr;
	FinishExecution(CachedOnFinished);
}

const UScriptStruct* UPlayMontageExecution::GetExecutionDataStruct() const
{
	return FPlayMontageExecutionData::StaticStruct();
}