#include "Muksi/Contents/Battle/Execution/Skill/Nodes/ChangeSkillExecutionAsync.h"

#include "Muksi/Contents/Battle/Character/BattleCharacterBase.h"
#include "Muksi/Contents/Battle/Data/MuksiBattleCardDataAsset.h"
#include "Muksi/Contents/Battle/Execution/Data/BattleExecutionContext.h"
#include "Muksi/Contents/Battle/Execution/Skill/BattleSkillExecution.h"

UChangeSkillExecutionAsync*
UChangeSkillExecutionAsync::ChangeSkill(
    UBattleSkillExecution* SkillExecution,
    UMuksiBattleCardDataAsset* NewSkill)
{
    UChangeSkillExecutionAsync* AsyncNode =
        NewObject<UChangeSkillExecutionAsync>();

    AsyncNode->CachedSkillExecution = SkillExecution;
    AsyncNode->CachedNewSkill = NewSkill;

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

void UChangeSkillExecutionAsync::Activate()
{
    if (!IsValid(CachedSkillExecution.Get()) ||
        !IsValid(CachedNewSkill.Get()))
    {
        FinishNode(false);
        return;
    }

    const bool bRequested =
        CachedSkillExecution->RequestOtherSkill(
            CachedNewSkill.Get(),
            FSimpleDelegate::CreateUObject(
                this,
                &UChangeSkillExecutionAsync::
                    HandleSkillExecutionFinished
            )
        );

    if (!bRequested)
    {
        FinishNode(false);
    }
}

void UChangeSkillExecutionAsync::
HandleSkillExecutionFinished()
{
    FinishNode(true);
}

void UChangeSkillExecutionAsync::FinishNode(
    bool bSuccess)
{
    if (bFinished)
        return;

    bFinished = true;

    if (bSuccess)
    {
        Completed.Broadcast();
    }
    else
    {
        Failed.Broadcast();
    }

    CachedSkillExecution = nullptr;
    CachedNewSkill = nullptr;

    SetReadyToDestroy();
}