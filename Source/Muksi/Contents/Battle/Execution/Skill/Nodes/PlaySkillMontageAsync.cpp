#include "PlaySkillMontageAsync.h"

#include "../BattleSkillExecution.h"
#include "Animation/AnimMontage.h"
#include "Muksi/Contents/Battle/Character/BattleCharacterBase.h"
#include "Muksi/Contents/Battle/Animations/MuksiBattleAnimationComponent.h"

UPlaySkillMontageAsync*
UPlaySkillMontageAsync::PlaySkillMontage(
    UBattleSkillExecution* SkillExecution,
    TSoftObjectPtr<UAnimMontage> Montage,
    float PlayRate)
{
    UPlaySkillMontageAsync* AsyncNode =
        NewObject<UPlaySkillMontageAsync>();

    AsyncNode->CachedSkillExecution = SkillExecution;
    AsyncNode->CachedMontage = Montage;
    AsyncNode->CachedPlayRate = PlayRate;

    if (IsValid(SkillExecution))
    {
        const FBattleExecutionContext& Context =
            SkillExecution->GetExecutionContext();

        if (IsValid(Context.Attacker.Get()))
        {
            AsyncNode->RegisterWithGameInstance(
                Context.Attacker.Get()
            );
        }
    }

    return AsyncNode;
}

void UPlaySkillMontageAsync::Activate()
{
    if (!IsValid(CachedSkillExecution.Get()))
    {
        FinishMontage(true);
        return;
    }

    const FBattleExecutionContext& Context =
        CachedSkillExecution->GetExecutionContext();

    ABattleCharacterBase* Attacker =
        Context.Attacker.Get();

    if (!IsValid(Attacker))
    {
        FinishMontage(true);
        return;
    }

    AnimationComponent =
        Attacker->FindComponentByClass<
            UMuksiBattleAnimationComponent>();

    if (!IsValid(AnimationComponent.Get()))
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("[PlaySkillMontageAsync] AnimationComponent not found.")
        );

        FinishMontage(true);
        return;
    }

    PlayingMontage = CachedMontage.Get();

    if (!IsValid(PlayingMontage.Get()))
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("[PlaySkillMontageAsync] Montage is not loaded.")
        );

        FinishMontage(true);
        return;
    }

    CachedSourceAnimKey = PlayingMontage->GetFName();

    // Montage 종료 이벤트 등록
    AnimationComponent->OnBattleAnimationFinished.AddUniqueDynamic(
        this,
        &UPlaySkillMontageAsync::HandleMontageFinished
    );
    
    // Animation Notify 이벤트 등록 
    AnimationComponent->OnBattleExecutionNotifyWithSourceAndAnimKey
        .AddUniqueDynamic(
            this,
            &UPlaySkillMontageAsync::HandleAnimationNotify
        );

    // Montage 재생
    const bool bPlayed =
        AnimationComponent->PlayBattleMontage(
            PlayingMontage.Get(),
            CachedSourceAnimKey,
            CachedPlayRate
        );

    if (!bPlayed)
    {
        FinishMontage(true);
        return;
    }
}

void UPlaySkillMontageAsync::HandleMontageFinished(
    UAnimMontage* Montage,
    bool bInterrupted)
{
    if (Montage != PlayingMontage.Get())
        return;

    FinishMontage(bInterrupted);
}

void UPlaySkillMontageAsync::HandleAnimationNotify(ABattleCharacterBase* NotifySource, FName NotifyKey,
    FName SourceAnimKey)
{
    if (bFinished)
        return;

    if (!IsValid(CachedSkillExecution.Get()))
        return;

    if (!IsValid(AnimationComponent.Get()))
        return;

    if (NotifyKey.IsNone())
        return;

    const FBattleExecutionContext& Context =
        CachedSkillExecution->GetExecutionContext();

    // 현재 스킬의 공격자가 발생시킨 Notify인지 확인
    if (NotifySource != Context.Attacker.Get())
        return;

    // 현재 노드에서 재생한 애니메이션인지 확인
    if (SourceAnimKey != CachedSourceAnimKey)
        return;

    if (AnimationComponent->GetCurrentMontage()
        != PlayingMontage.Get())
    {
        return;
    }

    UE_LOG(
        LogTemp,
        Display,
        TEXT("[PlaySkillMontageAsync] Notify=%s, AnimKey=%s"),
        *NotifyKey.ToString(),
        *SourceAnimKey.ToString()
    );

    // Blueprint의 On Notify 실행 핀 호출
    OnNotify.Broadcast(
        NotifyKey,
        NotifySource,
        SourceAnimKey
    );
}

void UPlaySkillMontageAsync::FinishMontage(
    bool bInterrupted)
{
    if (bFinished)
        return;

    bFinished = true;

    if (IsValid(AnimationComponent.Get()))
    {
        AnimationComponent->OnBattleAnimationFinished.RemoveDynamic(
            this,
            &UPlaySkillMontageAsync::HandleMontageFinished
        );

        // Animation Notify 이벤트 해제 (신규)
        AnimationComponent->OnBattleExecutionNotifyWithSourceAndAnimKey
            .RemoveDynamic(
                this,
                &UPlaySkillMontageAsync::HandleAnimationNotify
            );
    }

    ABattleCharacterBase* NotifySource = nullptr;

    if (IsValid(CachedSkillExecution.Get()))
    {
        NotifySource =
            CachedSkillExecution
                ->GetExecutionContext()
                .Attacker.Get();
    }

    if (bInterrupted)
    {
        Interrupted.Broadcast(
            NAME_None,
            NotifySource,
            CachedSourceAnimKey
        );
    }
    else
    {
        Completed.Broadcast(
            NAME_None,
            NotifySource,
            CachedSourceAnimKey
        );
    }

    AnimationComponent = nullptr;
    PlayingMontage = nullptr;
    CachedSkillExecution = nullptr;

    SetReadyToDestroy();
}
