#include "Muksi/Contents/Battle/Targeting/BattleTargetingManager.h"

#include "Engine/World.h"
#include "TimerManager.h"
#include "Muksi/Contents/Battle/BattleManager.h"
#include "Muksi/Contents/Battle/Character/BattleCharacterBase.h"
#include "Muksi/Contents/Battle/Character/BattleCharacter_Enemy.h"
#include "Muksi/Contents/Battle/Character/Enemy/AI/MuksiBattleAIComponent.h"
#include "Muksi/Contents/Battle/Character/BattleCharacter_Player.h"
#include "Muksi/Contents/Battle/Character/BattleSkillComponent.h"
#include "Muksi/Contents/Battle/Character/Enemy/AI/EnemyBattleAITypes.h"
#include "Muksi/Widgets/Battle/Hand/Card/BattleCardManager.h"
#include "Muksi/Contents/Battle/Character/Panic/PanicStrategyBase.h"
#include "Muksi/Contents/Battle/Data/BattleAction.h"
#include "Muksi/Contents/Battle/Data/MuksiBattleCardDataAsset.h"
#include "Muksi/Contents/Battle/Grid/BattleGridManager.h"
#include "Muksi/Contents/Battle/Hex/HexGridMath.h"
#include "Muksi/Contents/Battle/Flow/BattlePhaseTask.h"
#include "Muksi/Contents/Battle/Runtime/BattleRuntimeContext.h"
#include "Muksi/Contents/Battle/Simulation/BattleSimulationManager.h"
#include "Muksi/Contents/Battle/StatusEffect/MuksiStatusEffectComponent.h"
#include "Muksi/Contents/Battle/Targeting/CardData/TargetingCardData.h"
#include "Muksi/Contents/Battle/Targeting/Presentation/TargetingPresentationController.h"
#include "Muksi/Contents/Battle/Targeting/Preview/Context/TargetingPreviewContext.h"
#include "Muksi/Contents/Battle/Targeting/Session/BattleTargetingSession.h"
#include "Muksi/Contents/Battle/Timer/BattleTimerComponent.h"
#include "Muksi/Contents/Battle/Targeting/Preview/Sidestep/BattleSidestepPreviewActor.h"
#include "Muksi/Contents/Battle/Grid/Generator/BattleGridTileGeneratorComponent.h"
#include "Muksi/Contents/Battle/Grid/Tiles/BattleGridTile.h"

namespace
{
    constexpr EBattleSimulationWorldType PlayerTargetingWorldType = EBattleSimulationWorldType::PlayerActualEnemyDeceived;
    constexpr EBattleSimulationWorldType EnemyTargetingWorldType = EBattleSimulationWorldType::PlayerDeceivedEnemyActual;
}

ABattleTargetingManager::ABattleTargetingManager()
{
    PrimaryActorTick.bCanEverTick = false;
    
    PlayerSelectTimer = CreateDefaultSubobject<UBattleTimerComponent>(TEXT("PlayerSelectTimer"));
    EnemySelectTimer = CreateDefaultSubobject<UBattleTimerComponent>(TEXT("EnemySelectTimer"));
}


void ABattleTargetingManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (BattleManager && BattleManager->GetBattleRuntimeContext())
    {
        if (ABattleCharacter_Enemy* EnemyCharacter = BattleManager->GetBattleRuntimeContext()->GetEnemyCharacter())
        {
            if (EnemyCharacter->BattleAIComponent)
                EnemyCharacter->BattleAIComponent->CancelDecision();
        }
    }

    GetWorldTimerManager().ClearTimer(EnemyCardSelectionTimerHandle);
    GetWorldTimerManager().ClearTimer(CardRevealPreviewTimerHandle);

    if (TargetingPresentationController)
        ClearAllTargeting();

    if (BattleManager)
        BattleManager->PhaseEntryRequestedDelegate.RemoveDynamic(this, &ABattleTargetingManager::HandlePhaseEntryRequested);

    if (BattleManager)
        BattleManager->PhaseUIRequestedDelegate.RemoveDynamic(this, &ABattleTargetingManager::HandlePhaseUIRequested);

    if (BattleManager)
        BattleManager->PhaseExecutionRequestedDelegate.RemoveDynamic(this, &ABattleTargetingManager::HandlePhaseExecutionRequested);

    CardRevealTask = nullptr;
    CardSelectTask = nullptr;
    TargetingTask = nullptr;
    PlayerTargetingCard = nullptr;
    BattleManager = nullptr;
    
    if (IsValid(SidestepPreviewActor))
    {
        SidestepPreviewActor->Destroy();
        SidestepPreviewActor = nullptr;
    }
    if (IsValid(SidestepRightPreviewActor))
    {
        SidestepRightPreviewActor->Destroy();
        SidestepRightPreviewActor = nullptr;
    }
    
    Super::EndPlay(EndPlayReason);
}

bool ABattleTargetingManager::InitializeBattleFlow(ABattleManager* InBattleManager)
{
    if (!IsValid(InBattleManager))
    {
        return false;
    }

    if (!IsValid(InBattleManager->GetBattleRuntimeContext()) || !IsValid(InBattleManager->GetBattleGridManager()) || !IsValid(InBattleManager->GetBattleSimulationManager()))
    {
        return false;
    }

    BattleManager = InBattleManager;
    BattleManager->PhaseEntryRequestedDelegate.AddUniqueDynamic(this, &ABattleTargetingManager::HandlePhaseEntryRequested);
    BattleManager->PhaseUIRequestedDelegate.AddUniqueDynamic(this, &ABattleTargetingManager::HandlePhaseUIRequested);
    BattleManager->PhaseExecutionRequestedDelegate.AddUniqueDynamic(this, &ABattleTargetingManager::HandlePhaseExecutionRequested);

    if (!TargetingPresentationController)
        TargetingPresentationController = NewObject<UTargetingPresentationController>(this);

    if (!TargetingPresentationController)
        return false;

    
    //---------------------------------------------------------------------------------
    TargetingPresentationController->Initialize(BattleManager->GetBattleGridManager());
    // Sidestep Preview Actor 생성
    if (SidestepPreviewActorClass)
    {
        FActorSpawnParameters SpawnParams;
        SpawnParams.Owner = this;

        SidestepPreviewActor =
            GetWorld()->SpawnActor<ABattleSidestepPreviewActor>(
                SidestepPreviewActorClass,
                FVector::ZeroVector,
                FRotator::ZeroRotator,
                SpawnParams
            );

        if (IsValid(SidestepPreviewActor))
        {
            SidestepPreviewActor->ClearPreview();
        }
    }
    
    // 오른쪽 횡이동 Preview Actor도 별도로 생성
    if (SidestepPreviewActorClass &&
        !IsValid(SidestepRightPreviewActor))
    {
        FActorSpawnParameters SpawnParams;
        SpawnParams.Owner = this;

        SidestepRightPreviewActor =
            GetWorld()->SpawnActor<ABattleSidestepPreviewActor>(
                SidestepPreviewActorClass,
                FVector::ZeroVector,
                FRotator::ZeroRotator,
                SpawnParams
            );

        if (IsValid(SidestepRightPreviewActor))
        {
            SidestepRightPreviewActor->ClearPreview();
        }
    }
    
    // 기존 1D 그리드에서 사용하는 타일 클래스를
    // 양쪽 Sidestep Preview Actor에 전달한다.
    ABattleGridManager* GridManager =
        BattleManager->GetBattleGridManager();

    if (IsValid(GridManager))
    {
        UBattleGridTileGeneratorComponent* Generator =
            GridManager->GetBattleGridGeneratorComponent();

        if (IsValid(Generator))
        {
            const TSubclassOf<ABattleGridTile> TileClass = Generator->GetLinearTileClass();

            if (TileClass)
            {
                if (IsValid(SidestepPreviewActor))
                {
                    SidestepPreviewActor->SetPreviewTileClass(
                        TileClass
                    );
                }

                if (IsValid(SidestepRightPreviewActor))
                {
                    SidestepRightPreviewActor->SetPreviewTileClass(
                        TileClass
                    );
                }
            }
            else
            {
                UE_LOG(
                    LogTemp,
                    Warning,
                    TEXT("[Sidestep] LinearTileClass is not assigned.")
                );
            }
        }
    }
    //---------------------------------------------------------------------------------
    
    PlayerSelectTimer->OnTimerExpired.AddUniqueDynamic(this, &ABattleTargetingManager::HandlePlayerSelectTimeout);
    EnemySelectTimer->OnTimerExpired.AddUniqueDynamic(this, &ABattleTargetingManager::HandleEnemySelectTimeout);

    return true;
}

void ABattleTargetingManager::HandlePhaseEntryRequested(EBattlePhase OldPhase, EBattlePhase NewPhase, UBattlePhaseTaskContext* TaskContext)
{
    (void)TaskContext;

    switch (NewPhase)
    {
    case EBattlePhase::CardSelect:
        ResetPlayerTargeting();

        if (OldPhase != EBattlePhase::Targeting)
        {
            ResetEnemyTargeting();

            bPlayerSelectTimedOut = false;
            bEnemySelectTimedOut = false;

            StartSelectTimers();

            RequestEnemyCardSelection();
        }
        break;

    case EBattlePhase::Targeting:
        if (!StartPlayerTargeting())
        {
            UE_LOG(LogTemp, Error, TEXT("[BattleTargetingManager] Failed to start player targeting."));
            GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
            {
                if (BattleManager->GetCurrentPhase() == EBattlePhase::Targeting)
                {
                    BattleManager->RestartCurrentExchangeCardSelection();
                }
            }));
        }
        break;
    case EBattlePhase::CardReveal:
        StopSelectTimers();
        break;
    case EBattlePhase::SimulationSequence:
        StopSelectTimers();
        break;
    case EBattlePhase::ExchangeEnd:
        StopSelectTimers();
        break;
    case EBattlePhase::RoundEnd:
        StopSelectTimers();
        break;
    case EBattlePhase::BattleEnd:
        StopSelectTimers();
        ClearAllTargeting();
        PlayerTargetingCard = nullptr;
        break;

    default:
        break;
    }

}

void ABattleTargetingManager::HandlePhaseUIRequested(EBattlePhase OldPhase, EBattlePhase NewPhase, UBattlePhaseTaskContext* TaskContext)
{
    (void)OldPhase;
    if (NewPhase != EBattlePhase::CardReveal || !TaskContext) 
        return;
    CardRevealTask = TaskContext->RegisterTask(this);
}

void ABattleTargetingManager::HandlePhaseExecutionRequested(EBattlePhase OldPhase, EBattlePhase NewPhase, UBattlePhaseTaskContext* TaskContext)
{
    (void)OldPhase;
    if (!TaskContext)
    {
        return;
    }

    if (NewPhase == EBattlePhase::CardSelect)
    {
        CardSelectTask = TaskContext->RegisterTask(this);
        return;
    }

    if (NewPhase == EBattlePhase::Targeting)
    {
        TargetingTask = TaskContext->RegisterTask(this);
    }
}

void ABattleTargetingManager::ResetPlayerTargeting()
{
    
    if (IsValid(SidestepPreviewActor))
    {
        SidestepPreviewActor->ClearPreview();
    }
    
    if (IsValid(SidestepRightPreviewActor))
    {
        SidestepRightPreviewActor->ClearPreview();
    }
    LeftSidestepPreviewCenters.Reset();
    RightSidestepPreviewCenters.Reset();
    
    TargetingTask = nullptr;
    PlayerTargetingSession = nullptr;
    TargetingPresentationController->ClearCurrentStepPreview();

    PlayerTargetingCard = nullptr;

    BattleManager->GetBattleRuntimeContext()->ClearPlayerExchangeAction(BattleManager->GetCurrentExchange());
}

void ABattleTargetingManager::ResetEnemyTargeting()
{
    GetWorldTimerManager().ClearTimer(EnemyCardSelectionTimerHandle);
    GetWorldTimerManager().ClearTimer(CardRevealPreviewTimerHandle);
    EnemyTargetingSession = nullptr;
    TargetingPresentationController->ClearAllPresentation();

    bEnemyCardPresentationFinished = false;

    BattleManager->GetBattleRuntimeContext()->ClearEnemyExchangeAction(BattleManager->GetCurrentExchange());
}

void ABattleTargetingManager::RefreshTargetingPresentation(const UBattleTargetingSession* Session)
{
    if (!IsValid(TargetingPresentationController.Get()))
    {
        return;
    }

    if (!IsValid(Session))
    {
        TargetingPresentationController->ClearCurrentStepPreview();
        return;
    }

    ABattleGridManager* GridManager =
        BattleManager
            ? BattleManager->GetBattleGridManager()
            : nullptr;
    
    
    // ==========================================
    // 1차원 Sidestep Preview
    // ==========================================
    if (IsValid(GridManager) &&
        GridManager->GetGridHeight() == 1 &&
        Session->GetLinearTargetingData().TargetingType ==
            EBattleTargetingType::Sidestep)
    {
        LeftSidestepPreviewCenters.Reset();
        RightSidestepPreviewCenters.Reset();
        
        TargetingPresentationController->ClearCurrentStepPreview();
        GridManager->ClearAllTargetIndicators();

        if (IsValid(SidestepPreviewActor))
        {
            SidestepPreviewActor->ClearPreview();
        }

        if (IsValid(SidestepRightPreviewActor))
        {
            SidestepRightPreviewActor->ClearPreview();
        }

        if (!Session->IsSelecting())
        {
            return;
        }
        // 요청 목적지에 가장 가까운 Preview 타일을 찾고,
        // 그 타일에 기존 Targeting 방식의 선택 표시를 생성
        const auto ShowSelectedDestination =
            [](ABattleSidestepPreviewActor* PreviewActor,
               const FBattleSidestepPlan& Plan,
               const TArray<FTransform>& ValidTransforms,
               const TArray<FTransform>& InvalidTransforms)
            {
                if (!IsValid(PreviewActor))
                {
                    return;
                }

                float BestDistanceSquared =
                    TNumericLimits<float>::Max();

                const FTransform* DestinationTransform = nullptr;

                const auto FindNearest =
                    [&](const TArray<FTransform>& Transforms)
                    {
                        for (const FTransform& Transform : Transforms)
                        {
                            const float DistanceSquared =
                                FVector::DistSquared2D(
                                    Transform.GetLocation(),
                                    Plan.RequestedDestination
                                );

                            if (DistanceSquared < BestDistanceSquared)
                            {
                                BestDistanceSquared = DistanceSquared;
                                DestinationTransform = &Transform;
                            }
                        }
                    };

                FindNearest(ValidTransforms);
                FindNearest(InvalidTransforms);

                if (DestinationTransform)
                {
                    PreviewActor->ShowDestinationIndicator(
                        *DestinationTransform
                    );
                }
            };

        // 왼쪽 Preview
        if (IsValid(SidestepPreviewActor))
        {
            FBattleSidestepPlan LeftPlan;
            

            if (Session->TryBuildSidestepPreviewPlan(
                EBattleSidestepDirection::Left,
                LeftPlan))
            {
                
                TArray<FTransform> LeftValidTransforms;
                TArray<FTransform> LeftInvalidTransforms;

                if (GridManager->BuildSidestepPreviewTileTransforms(
                    LeftPlan,
                    LeftValidTransforms,
                    LeftInvalidTransforms))
                {
                    SidestepPreviewActor->ShowPreview(
                        LeftValidTransforms,
                        LeftInvalidTransforms
                    );
                    // 실제 표시된 왼쪽 Preview의 타일 중심 저장
                    for (const FTransform& Transform : LeftValidTransforms)
                    {
                        LeftSidestepPreviewCenters.Add(
                            Transform.GetLocation()
                        );
                    }

                    for (const FTransform& Transform : LeftInvalidTransforms)
                    {
                        LeftSidestepPreviewCenters.Add(
                            Transform.GetLocation()
                        );
                    }
                }
                if (HoveredSidestepDirection == EBattleSidestepDirection::Left)
                {
                    ShowSelectedDestination(
                        SidestepPreviewActor,
                        LeftPlan,
                        LeftValidTransforms,
                        LeftInvalidTransforms
                    );
                }
            }
        }
        

        // 오른쪽 Preview
        if (IsValid(SidestepRightPreviewActor))
        {
            FBattleSidestepPlan RightPlan;

            if (Session->TryBuildSidestepPreviewPlan(
                EBattleSidestepDirection::Right,
                RightPlan))
            {
                TArray<FTransform> RightValidTransforms;
                TArray<FTransform> RightInvalidTransforms;

                if (GridManager->BuildSidestepPreviewTileTransforms(
                    RightPlan,
                    RightValidTransforms,
                    RightInvalidTransforms))
                {
                    SidestepRightPreviewActor->ShowPreview(
                        RightValidTransforms,
                        RightInvalidTransforms
                    );
                    
                    // 실제 표시된 오른쪽 Preview의 타일 중심 저장
                    for (const FTransform& Transform : RightValidTransforms)
                    {
                        RightSidestepPreviewCenters.Add(
                            Transform.GetLocation()
                        );
                    }

                    for (const FTransform& Transform : RightInvalidTransforms)
                    {
                        RightSidestepPreviewCenters.Add(
                            Transform.GetLocation()
                        );
                    }
                }
                if (HoveredSidestepDirection == EBattleSidestepDirection::Right)
                {
                    ShowSelectedDestination(
                        SidestepRightPreviewActor,
                        RightPlan,
                        RightValidTransforms,
                        RightInvalidTransforms
                    );
                }
            }
        }
        return;
    }
    

    // ==========================================
    // 1차원 Stationary Preview
    // ==========================================
    if (IsValid(GridManager) &&
        GridManager->GetGridHeight() == 1 &&
        Session->GetLinearTargetingData().ActionMode ==
            ELinearTargetActionMode::Stationary)
    {
        TargetingPresentationController->ClearCurrentStepPreview();

        if (!Session->IsSelecting())
        {
            return;
        }

        const FTargetingStepResult& TargetingStep =
            Session->GetCurrentStepResult();

        TArray<FHexOffsetCoord> HighlightCoords;

        // 캐릭터가 서 있는 칸도 Preview에 포함
        if (TargetingStep.Step.HasOriginCoord())
        {
            HighlightCoords.AddUnique(TargetingStep.Step.OriginCoord);
        }

        // Front / Back / Both 범위 전체 수집
        for (const FTargetingGroup& Group : TargetingStep.Groups)
        {
            for (const FHexOffsetCoord& Coord : Group.PathCoords)
            {
                HighlightCoords.AddUnique(Coord);
            }
        }

        GridManager->SetTargetIndicators(HighlightCoords);

        GridManager->SetTargetIndicators(HighlightCoords);

        return;
    }
    
    // ==========================================
    // 새로운 1차원 MoveToTarget Preview
    // ==========================================
    if (IsValid(GridManager) &&
        GridManager->GetGridHeight() == 1 &&
        Session->GetLinearTargetingData().ActionMode ==
            ELinearTargetActionMode::MoveToTarget)
    {
        // 기존 Step 기반 Preview 정리
        TargetingPresentationController->ClearCurrentStepPreview();

        if (!Session->IsSelecting())
        {
            return;
        }

        const FTargetingStepResult& TargetingStep = Session->GetCurrentStepResult();
        

        TArray<FHexOffsetCoord> HighlightCoords;


        // 목적지를 선택하지 않았더라도
        // 캐릭터가 서 있는 칸은 항상 표시
        if (const ABattleCharacterBase* SourceCharacter =
                Session->GetSourceCharacter())
        {
            const FHexOffsetCoord OriginCoord =
                SourceCharacter->GetCharacterCoord();

            if (GridManager->IsValidCoord(OriginCoord))
            {
                HighlightCoords.AddUnique(OriginCoord);
            }
        }

        // 유효한 목적지를 선택했다면 경로도 함께 표시
        if (TargetingStep.Step.HasOriginCoord() &&
            TargetingStep.Step.HasTargetCoord())
        {
            for (const FTargetingGroup& Group : TargetingStep.Groups)
            {
                for (const FHexOffsetCoord& Coord : Group.PathCoords)
                {
                    HighlightCoords.AddUnique(Coord);
                }
            }
        }

        GridManager->SetTargetIndicators(HighlightCoords);

        return;
    }

    // ==========================================
    // 기존 Targeting Preview 유지
    // ==========================================
    const FTargetingStepCardData* StepData =
        Session->GetCurrentStepData();

    if (!StepData)
    {
        TargetingPresentationController->ClearCurrentStepPreview();
        return;
    }

    const FTargetingStepResult& TargetingStep =
        Session->GetCurrentStepResult();

    if (!TargetingStep.Step.HasOriginCoord() ||
        !TargetingStep.Step.HasTargetCoord())
    {
        TargetingPresentationController->ClearCurrentStepPreview();
        return;
    }

    FTargetingPreviewContext PreviewContext;

    PreviewContext.SourceCharacter = Session->GetSourceCharacter();

    PreviewContext.GridManager = GridManager;
    PreviewContext.StepData = StepData;
    PreviewContext.TargetingStep = &TargetingStep;

    PreviewContext.PresentationSettings = &StepData->Presentation.Phases.Targeting;

    TargetingPresentationController->PresentCurrentStep(PreviewContext);
}

void ABattleTargetingManager::ClearAllTargeting()
{
    if (IsValid(SidestepPreviewActor))
    {
        SidestepPreviewActor->ClearPreview();
    }
    if (IsValid(SidestepRightPreviewActor))
    {
        SidestepRightPreviewActor->ClearPreview();
    }
    LeftSidestepPreviewCenters.Reset();
    RightSidestepPreviewCenters.Reset();
    PlayerTargetingSession = nullptr;
    EnemyTargetingSession = nullptr;

    TargetingPresentationController->ClearAllPresentation();
}

bool ABattleTargetingManager::RequestPlayerCardSelection(UMuksiBattleCardDataAsset* CardData)
{
    UBattleRuntimeContext* BattleRuntimeContext = BattleManager->GetBattleRuntimeContext();
    if (!IsValid(CardData) || BattleManager->GetCurrentPhase() != EBattlePhase::CardSelect)
    {
        return false;
    }

    PlayerTargetingCard = CardData;
    UBattlePhaseTask* CompletedTask = CardSelectTask;
    CardSelectTask = nullptr;
    if (CompletedTask)
    {
        CompletedTask->Complete();
    }

    
    ABattleGridManager* GridManager =
        BattleManager->GetBattleGridManager();

    const bool bAwaitingStationaryConfirmation =
        IsValid(GridManager) &&
        GridManager->GetGridHeight() == 1 &&
        IsValid(PlayerTargetingCard.Get()) &&
        PlayerTargetingCard->LinearTargeting.ActionMode ==
            ELinearTargetActionMode::Stationary &&
        IsValid(PlayerTargetingSession.Get()) &&
        PlayerTargetingSession->IsCompleted();

    // Stationary가 아닌 기존 자동 완료 카드 처리 유지
    if (PlayerTargetingSession &&
        PlayerTargetingSession->IsCompleted() &&
        !bAwaitingStationaryConfirmation)
    {
        CompletePlayerTargeting();
    }

    const FBattleAction* PlayerAction =
        BattleRuntimeContext->GetPlayerExchangeAction(
            BattleManager->GetCurrentExchange());

    return CanProcessPlayerTargetingInput() ||
           PlayerAction != nullptr ||
           bAwaitingStationaryConfirmation;
}

bool ABattleTargetingManager::RequestPlayerPanicTargeting(UMuksiBattleCardDataAsset* PanicCard)
{
    if (!BattleManager || !IsValid(PanicCard))
    {
        return false;
    }

    PlayerTargetingSkillInstanceId.Invalidate();
    
    UBattleRuntimeContext* RuntimeContext = BattleManager->GetBattleRuntimeContext();

    if (!RuntimeContext)
    {
        return false;
    }

    const EBattlePhase CurrentPhase = BattleManager->GetCurrentPhase();
    
    if (CurrentPhase == EBattlePhase::CardSelect)//카드 선택 못한 상태에서 타임아웃 된 경우
    {
        //일반 카드 선택 요청과 동일하게 CardSelectTask를 완료
      
        if (!RequestPlayerCardSelection(PanicCard))
        {
            UE_LOG(
                LogTemp,
                Error,
                TEXT(
                    "[BattleTargetingManager] "
                    "Failed to request panic card selection"));

            return false;
        }
    }
    else if (CurrentPhase == EBattlePhase::Targeting)//일반 카드 타게팅 도중 타임아웃된 경우 
    {
        //TargetingTask는 유지하고 기존 Player Session만 교체

        PlayerTargetingSession = nullptr;
        PlayerTargetingCard = PanicCard;

        if (TargetingPresentationController)
        {
            TargetingPresentationController->ClearCurrentStepPreview();
        }

        RuntimeContext->ClearPlayerExchangeAction(BattleManager->GetCurrentExchange());

        if (!StartPlayerTargeting())
        {
            UE_LOG(
                LogTemp,
                Error,
                TEXT(
                    "[BattleTargetingManager] "
                    "Failed to start panic targeting"));

            return false;
        }
    }
    else
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT(
                "[BattleTargetingManager] "
                "Panic targeting rejected. Phase=%d"),
            static_cast<int32>(CurrentPhase));

        return false;
    }

    return CompletePlayerPanicTargeting();
}

bool ABattleTargetingManager::RequestPlayerSkillSelection(const FGuid& SkillInstanceId, UMuksiBattleCardDataAsset* SkillData)
{
    if (bPlayerSelectTimedOut)
    {
        return false;
    }
    
    if (!SkillInstanceId.IsValid() ||
       !IsValid(SkillData))
    {
        return false;
    }

    PlayerTargetingSkillInstanceId = SkillInstanceId;

    if (!RequestPlayerCardSelection(SkillData))
    {
        PlayerTargetingSkillInstanceId.Invalidate();
        return false;
    }

    return true;
}

bool ABattleTargetingManager::StartPlayerTargeting()
{
    if (!IsValid(PlayerTargetingCard))
        return false;

    ABattleGridManager* RuntimeGridManager = BattleManager->GetBattleGridManager();

    TargetingPresentationController->ClearStepPreviews();
    PlayerTargetingSession = nullptr;

    ABattleCharacterBase* PlayerTargetingActor = BattleManager->GetBattleSimulationManager()->GetCharacterForWorld(BattleManager->GetBattleRuntimeContext()->GetPlayerCharacter(), PlayerTargetingWorldType);
    if (!PlayerTargetingActor)
    {
        return false;
    }

    PlayerTargetingSession = NewObject<UBattleTargetingSession>(this);
    if (!PlayerTargetingSession || !PlayerTargetingSession->StartSession(PlayerTargetingActor, RuntimeGridManager, PlayerTargetingWorldType, PlayerTargetingCard->TargetingData,PlayerTargetingCard->LinearTargeting))
    {
        PlayerTargetingSession = nullptr;
        return false;
    }
    
    // Targeting 진입 시 Preview 초기 표시
    RefreshTargetingPresentation(
        PlayerTargetingSession.Get()
    );

    return true;
}

bool ABattleTargetingManager::RequestConfirmPlayerTargeting()
{
    if (!CanProcessPlayerTargetingInput())
    {
        return false;
    }

    const ETargetingConfirmResult ConfirmResult = PlayerTargetingSession->ConfirmStep();


    RefreshTargetingPresentation(PlayerTargetingSession);
    if (ConfirmResult == ETargetingConfirmResult::Completed)
    {
        CompletePlayerTargeting();
    }

    return ConfirmResult != ETargetingConfirmResult::Failed;
}

bool ABattleTargetingManager::RequestSelectPlayerSidestepDirection(EBattleSidestepDirection Direction)
{
    // Targeting 단계에서만 입력 허용
    if (!CanProcessPlayerTargetingInput())
    {
        return false;
    }

    // Sidestep 카드인지 확인
    if (!IsValid(PlayerTargetingCard.Get()) ||
        PlayerTargetingCard->LinearTargeting.TargetingType !=
            EBattleTargetingType::Sidestep)
    {
        return false;
    }

    // 좌우 방향을 Session에 전달
    if (!PlayerTargetingSession->SelectSidestepDirection(Direction))
    {
        return false;
    }

    // 선택한 방향에 맞춰 Preview 갱신
    RefreshTargetingPresentation(PlayerTargetingSession.Get());

    return true;
}

bool ABattleTargetingManager::HandlePlayerSidestepClick(APlayerController* PlayerController)
{
    // Sidestep Targeting 중인지 확인
    if (!CanProcessPlayerTargetingInput() ||
        !IsValid(PlayerTargetingCard.Get()) ||
        PlayerTargetingCard->LinearTargeting.TargetingType !=
            EBattleTargetingType::Sidestep)
    {
        return false;
    }

    // 클릭 순간의 마우스 위치로 Hover 방향 갱신
    UpdatePlayerSidestepHover(PlayerController);

    // Preview 영역 밖이라면 방향을 선택하지 않음
    if (HoveredSidestepDirection ==
        EBattleSidestepDirection::None)
    {
        return true;
    }

    const EBattleSidestepDirection Direction =
        HoveredSidestepDirection;

    if (RequestSelectPlayerSidestepDirection(Direction))
    {
        UE_LOG(
            LogTemp,
            Log,
            TEXT("[Sidestep] Selected Direction: %s"),
            Direction == EBattleSidestepDirection::Left
                ? TEXT("Left")
                : TEXT("Right")
        );

        // 방향 선택 후 Targeting 확정
        return RequestConfirmPlayerTargeting();
    }


    // Sidestep 클릭만 처리하고 Targeting 확정은 하지 않음
    return true;
}

void ABattleTargetingManager::UpdatePlayerSidestepHover(APlayerController* PlayerController)
{
    if (!CanProcessPlayerTargetingInput() ||
        !IsValid(PlayerTargetingCard.Get()) ||
        PlayerTargetingCard->LinearTargeting.TargetingType !=
            EBattleTargetingType::Sidestep)
    {
        HoveredSidestepDirection =
            EBattleSidestepDirection::None;
        return;
    }

    EBattleSidestepDirection NewDirection =
        EBattleSidestepDirection::None;

    float MouseX = 0.0f;
    float MouseY = 0.0f;

    if (IsValid(PlayerController) &&
        PlayerController->GetMousePosition(MouseX, MouseY))
    {
        const FVector2D MousePosition(MouseX, MouseY);

        const auto GetNearestDistanceSquared =
            [&](const TArray<FVector>& Centers) -> float
        {
            float BestDistance = TNumericLimits<float>::Max();

            for (const FVector& Center : Centers)
            {
                FVector2D ScreenPosition;

                if (!PlayerController->ProjectWorldLocationToScreen(
                    Center, ScreenPosition))
                {
                    continue;
                }

                BestDistance = FMath::Min(
                    BestDistance,
                    FVector2D::DistSquared(
                        MousePosition, ScreenPosition)
                );
            }

            return BestDistance;
        };

        const float LeftDistance =
            GetNearestDistanceSquared(
                LeftSidestepPreviewCenters);

        const float RightDistance =
            GetNearestDistanceSquared(
                RightSidestepPreviewCenters);

        constexpr float HoverRadiusPx = 70.0f;
        constexpr float MinDifferencePx = 10.0f;

        if (FMath::Min(LeftDistance, RightDistance) <=
            FMath::Square(HoverRadiusPx))
        {
            const float Difference = FMath::Abs(
                FMath::Sqrt(LeftDistance) -
                FMath::Sqrt(RightDistance)
            );

            if (Difference >= MinDifferencePx)
            {
                NewDirection = LeftDistance < RightDistance
                    ? EBattleSidestepDirection::Left
                    : EBattleSidestepDirection::Right;
            }
        }
    }

    // 마우스가 가리키는 방향이 바뀐 경우에만 갱신
    if (HoveredSidestepDirection != NewDirection)
    {
        HoveredSidestepDirection = NewDirection;

        RefreshTargetingPresentation(
            PlayerTargetingSession.Get()
        );
    }
}

bool ABattleTargetingManager::RequestUndoOrCancelPlayerTargeting()
{
    if (!CanProcessPlayerTargetingInput())
    {
        return false;
    }

    if (!UndoPlayerCardTargetingStep())
    {
        CancelPlayerTargeting();
    }

    return true;
}

bool ABattleTargetingManager::RequestUpdatePlayerTargeting(const FHitResult& HitResult, bool bHasHitResult)
{

    if (!CanProcessPlayerTargetingInput())
    {
        return false;
    }
    // Sidestep Hover는 별도 함수에서 처리한다.
    if (IsValid(PlayerTargetingCard.Get()) &&
        PlayerTargetingCard->LinearTargeting.TargetingType ==
            EBattleTargetingType::Sidestep)
    {
        return true;
    }

    if (!bHasHitResult)
    {
        PlayerTargetingSession->UpdateSelection(FHexOffsetCoord::Invalid(), INDEX_NONE);
        RefreshTargetingPresentation(PlayerTargetingSession);
        return true;
    }
    FHexOffsetCoord CandidateCoord = FHexOffsetCoord::Invalid();
    if (!GetGridCoordFromHit(HitResult, CandidateCoord))
    {
        PlayerTargetingSession->UpdateSelection(FHexOffsetCoord::Invalid(), INDEX_NONE);
        RefreshTargetingPresentation(PlayerTargetingSession);
        return false;
    }

    const int32 Direction = CalculateDirectionToCoord(PlayerTargetingSession, CandidateCoord);
    const bool bUpdated = PlayerTargetingSession->UpdateSelection(CandidateCoord, Direction);


    RefreshTargetingPresentation(PlayerTargetingSession);
    return bUpdated;
}

bool ABattleTargetingManager::UndoPlayerCardTargetingStep()
{
    if (!PlayerTargetingSession || BattleManager->GetCurrentPhase() != EBattlePhase::Targeting)
    {
        return false;
    }

    if (!PlayerTargetingSession->UndoStep())
    {
        return false;
    }

    RefreshTargetingPresentation(PlayerTargetingSession);

    BattleManager->GetBattleRuntimeContext()->ClearPlayerExchangeAction(BattleManager->GetCurrentExchange());

    UE_LOG(LogTemp, Log, TEXT("[BattleTargetingManager] Player targeting undo. RestoredStep=%d"),
        PlayerTargetingSession->GetCurrentStepIndex());
    return true;
}

void ABattleTargetingManager::CancelPlayerTargeting()
{
    
    if (IsValid(SidestepPreviewActor))
    {
        SidestepPreviewActor->ClearPreview();
    }
    
    if (IsValid(SidestepRightPreviewActor))
    {
        SidestepRightPreviewActor->ClearPreview();
    }
    LeftSidestepPreviewCenters.Reset();
    RightSidestepPreviewCenters.Reset();
    
    PlayerTargetingSession = nullptr;
    TargetingPresentationController->ClearCurrentStepPreview();

    PlayerTargetingCard = nullptr;

    BattleManager->GetBattleRuntimeContext()->ClearPlayerExchangeAction(BattleManager->GetCurrentExchange());
    
    //commit에 카드 제거
    OnPlayerTargetingCancelled.Broadcast();
    PlayerTargetingSkillInstanceId.Invalidate();

    if (BattleManager->GetCurrentPhase() == EBattlePhase::Targeting)
    {
        BattleManager->RestartCurrentExchangeCardSelection();
    }
}

bool ABattleTargetingManager::CanProcessPlayerTargetingInput() const
{
    return PlayerTargetingSession
        && BattleManager->GetCurrentPhase() == EBattlePhase::Targeting
        && PlayerTargetingSession->IsSelecting();
}

bool ABattleTargetingManager::CompletePlayerTargeting()
{
    if (!PlayerTargetingSession || !PlayerTargetingSession->IsCompleted() || !IsValid(PlayerTargetingCard))
    {
        return false;
    }

    ABattleCharacterBase* PlayerCharacter = BattleManager->GetBattleRuntimeContext()->GetPlayerCharacter();
    if (!IsValid(PlayerCharacter))
    {
        return false;
    }

    if (!BattleManager->SubmitTargetingAction(
        PlayerCharacter,
        PlayerTargetingCard,
        PlayerTargetingSession->GetIntent(),
        true))
    {
        return false;
    }
    
    if (PlayerSelectTimer)
    {
        PlayerSelectTimer->StopTimer();
    }
    
    if (PlayerTargetingSkillInstanceId.IsValid())
    {
        UBattleSkillComponent* SkillComponent = PlayerCharacter->GetBattleSkillComponent();

        if (SkillComponent)
        {
            SkillComponent->ConsumeSkillCost(PlayerTargetingSkillInstanceId, EBattleSkillCostApplyType::Player);
            SkillComponent->StartCooldown(PlayerTargetingSkillInstanceId);
        }
    }
    PlayerTargetingSkillInstanceId.Invalidate();

    TryCompleteTargetingPhase();
    return true;
}

bool ABattleTargetingManager::RequestEnemyCardSelection()
{
    if (bEnemySelectTimedOut)
    {
        return false;
    }
    
    UBattleRuntimeContext* BattleRuntimeContext = BattleManager->GetBattleRuntimeContext();
    if (BattleManager->GetCurrentPhase() != EBattlePhase::CardSelect
        && BattleManager->GetCurrentPhase() != EBattlePhase::Targeting)
    {
        return false;
    }

    const int32 ExchangeIndex = BattleManager->GetCurrentExchange();
    if (BattleRuntimeContext->GetEnemyExchangeAction(ExchangeIndex))
    {
        return true;
    }

    if (GetWorldTimerManager().IsTimerActive(EnemyCardSelectionTimerHandle))
    {
        return true;
    }

    ABattleCharacter_Enemy* EnemyCharacter = BattleRuntimeContext->GetEnemyCharacter();
    if (!IsValid(EnemyCharacter))
    {
        return false;
    }

    const FVector2D SelectSpeed = EnemyCharacter->GetCurrentSelectCardTime();
    const float RandomDelay = FMath::FRandRange(SelectSpeed.X, SelectSpeed.Y);

    GetWorldTimerManager().ClearTimer(EnemyCardSelectionTimerHandle);
    GetWorldTimerManager().SetTimer(
        EnemyCardSelectionTimerHandle,
        this,
        &ABattleTargetingManager::CompleteEnemyCardSelectionRequest,
        RandomDelay,
        false);


    return true;
}

bool ABattleTargetingManager::RequestEnemyPanicTargeting(UMuksiBattleCardDataAsset* PanicCard)
{
    if (!BattleManager || !IsValid(PanicCard))
    {
        return false;
    }

    const EBattlePhase CurrentPhase = BattleManager->GetCurrentPhase();

    if (CurrentPhase != EBattlePhase::CardSelect && CurrentPhase != EBattlePhase::Targeting)
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT(
                "[BattleTargetingManager] "
                "Enemy panic targeting rejected. Phase=%d"),
            static_cast<int32>(CurrentPhase));

        return false;
    }

    UBattleRuntimeContext* RuntimeContext = BattleManager->GetBattleRuntimeContext();

    ABattleGridManager* GridManager = BattleManager->GetBattleGridManager();

    ABattleSimulationManager* SimulationManager = BattleManager->GetBattleSimulationManager();

    if (!RuntimeContext || !GridManager || !SimulationManager)
    {
        return false;
    }

    const int32 ExchangeIndex = BattleManager->GetCurrentExchange();

    // 이미 EnemyAction이 완성됐다면 패닉 처리하지 않는다.
    if (RuntimeContext->GetEnemyExchangeAction(ExchangeIndex))
    {
        return true;
    }

    ABattleCharacter_Enemy* EnemyCharacter = RuntimeContext->GetEnemyCharacter();

    if (!IsValid(EnemyCharacter))
    {
        return false;
    }


    GetWorldTimerManager().ClearTimer(EnemyCardSelectionTimerHandle);

    EnemyTargetingSession = nullptr;
    bEnemyCardPresentationFinished = false;

    ABattleCharacterBase* EnemyTargetingActor = SimulationManager->GetCharacterForWorld(EnemyCharacter, EnemyTargetingWorldType);

    if (!IsValid(EnemyTargetingActor))
    {
        return false;
    }

    EnemyTargetingSession = NewObject<UBattleTargetingSession>(this);

    if (!EnemyTargetingSession
        || !EnemyTargetingSession->StartSession(
            EnemyTargetingActor,
            GridManager,
            EnemyTargetingWorldType,
            PanicCard->TargetingData,
            PanicCard->LinearTargeting))
    {
        EnemyTargetingSession = nullptr;
        return false;
    }

    //Targeting Step이 있으면 타임아웃 전용 Strategy 사용

    if (EnemyTargetingSession->IsSelecting())
    {
        UClass* StrategyClass = PanicCard->PanicStrategyClass.Get();

        if (!StrategyClass || StrategyClass->HasAnyClassFlags(CLASS_Abstract))
        {
            UE_LOG(
                LogTemp,
                Error,
                TEXT(
                    "[BattleTargetingManager] "
                    "Enemy PanicStrategyClass is invalid. "
                    "Card=%s"),
                *GetNameSafe(PanicCard));

            EnemyTargetingSession = nullptr;
            return false;
        }

        UPanicStrategyBase* PanicStrategy = NewObject<UPanicStrategyBase>(this, StrategyClass);

        if (!PanicStrategy)
        {
            EnemyTargetingSession = nullptr;
            return false;
        }

        FPanicStrategyContext Context;
        Context.SourceCharacter = EnemyTargetingActor;
        Context.BattleManager = BattleManager;
        Context.PanicCard = PanicCard;
        Context.WorldType = EnemyTargetingWorldType;

        while (EnemyTargetingSession->IsSelecting())
        {
            const int32 StepIndex = EnemyTargetingSession->GetCurrentStepIndex();

            // Enemy 패닉 좌표 결정
            const FPanicStrategyResult StrategyResult = PanicStrategy->SelectTarget(Context);

            if (!StrategyResult.IsValid())
            {
                UE_LOG(
                    LogTemp,
                    Error,
                    TEXT(
                        "[BattleTargetingManager] "
                        "Enemy panic strategy returned "
                        "invalid target. Card=%s Step=%d"),
                    *GetNameSafe(PanicCard),
                    StepIndex);

                EnemyTargetingSession = nullptr;
                return false;
            }

            // 카드 TargetingData로 좌표 검증
            if (!EnemyTargetingSession->UpdateSelection(StrategyResult.TargetCoord, StrategyResult.Direction))
            {
                UE_LOG(
                    LogTemp,
                    Error,
                    TEXT(
                        "[BattleTargetingManager] "
                        "Enemy panic target rejected. "
                        "Card=%s Target=(%d,%d)"),
                    *GetNameSafe(PanicCard),
                    StrategyResult.TargetCoord.X,
                    StrategyResult.TargetCoord.Y);

                EnemyTargetingSession = nullptr;
                return false;
            }

            if (EnemyTargetingSession->ConfirmStep() == ETargetingConfirmResult::Failed)
            {
                UE_LOG(
                    LogTemp,
                    Error,
                    TEXT(
                        "[BattleTargetingManager] "
                        "Enemy panic target confirm failed. "
                        "Card=%s Step=%d"),
                    *GetNameSafe(PanicCard),
                    StepIndex);

                EnemyTargetingSession = nullptr;
                return false;
            }
        }
    }

    if (!EnemyTargetingSession->IsCompleted())
    {
        EnemyTargetingSession = nullptr;
        return false;
    }

    //EnemyAction 생성
    if (!BattleManager->SubmitTargetingAction(
        EnemyCharacter,
        PanicCard,
        EnemyTargetingSession->GetIntent(),
        false))
    {
        EnemyTargetingSession = nullptr;
        return false;
    }
    
    OnEnemyCardSelectionReady.Broadcast(PanicCard, ExchangeIndex);//위젯 표시
    return true;
}

void ABattleTargetingManager::CancelPendingEnemyCardSelection()
{
    const bool bWasTimerActive = GetWorldTimerManager().IsTimerActive(EnemyCardSelectionTimerHandle);

    GetWorldTimerManager().ClearTimer(EnemyCardSelectionTimerHandle);

    if (BattleManager && BattleManager->GetBattleRuntimeContext())
    {
        if (ABattleCharacter_Enemy* EnemyCharacter = BattleManager->GetBattleRuntimeContext()->GetEnemyCharacter())
        {
            if (EnemyCharacter->BattleAIComponent)
                EnemyCharacter->BattleAIComponent->CancelDecision();
        }
    }

    // 아직 완성되지 않은 Enemy Targeting 결과 제거
    EnemyTargetingSession = nullptr;
    bEnemyCardPresentationFinished = false;

    UE_LOG(
        LogTemp,
        Warning,
        TEXT(
            "[BattleTargetingManager] "
            "Pending enemy card selection cancelled. "
            "TimerActive=%s"),
        bWasTimerActive ? TEXT("true") : TEXT("false"));
}

void ABattleTargetingManager::CompleteEnemyCardSelectionRequest()
{
    if (!BattleManager || !BattleManager->GetBattleRuntimeContext() || !BattleManager->GetBattleSimulationManager())
        return;

    UBattleRuntimeContext* RuntimeContext = BattleManager->GetBattleRuntimeContext();
    ABattleCharacter_Enemy* EnemyCharacter = RuntimeContext->GetEnemyCharacter();
    ABattleCharacterBase* EnemyDA = BattleManager->GetBattleSimulationManager()->GetCharacterForWorld(EnemyCharacter, EnemyTargetingWorldType);
    ABattleCharacterBase* PlayerDA = BattleManager->GetBattleSimulationManager()->GetCharacterForWorld(RuntimeContext->GetPlayerCharacter(), EnemyTargetingWorldType);

    if (!EnemyCharacter || !EnemyCharacter->BattleAIComponent || !EnemyDA || !PlayerDA)
        return;

    const bool bStarted = EnemyCharacter->BattleAIComponent->RequestDecision(EnemyDA, PlayerDA, EnemyCharacter, RuntimeContext->GetPlayerCharacter(), BattleManager->GetBattleGridManager(),
        [WeakThis = TWeakObjectPtr<ABattleTargetingManager>(this)](const FEnemySkillSelectResult& Result)
        {
            if (WeakThis.IsValid())
                WeakThis->FinishEnemyCardSelectionDecision(Result);
        });

    if (!bStarted)
        UE_LOG(LogTemp, Error, TEXT("[EnemyAI] Cannot start BT decision. Check DecisionTree and Blackboard."));
}

void ABattleTargetingManager::FinishEnemyCardSelectionDecision(const FEnemySkillSelectResult& SkillResult)
{
    if (!BattleManager || (BattleManager->GetCurrentPhase() != EBattlePhase::CardSelect && BattleManager->GetCurrentPhase() != EBattlePhase::Targeting))
        return;

    if (bEnemySelectTimedOut)
    {
        return;
    }
    
    UBattleRuntimeContext* RuntimeContext = BattleManager->GetBattleRuntimeContext();
    ABattleCharacter_Enemy* EnemyCharacter = RuntimeContext ? RuntimeContext->GetEnemyCharacter() : nullptr;
    if (!EnemyCharacter)
        return;

    if (SkillResult.State == EEnemySkillSelectState::PanicRequested)
    {
        UBattleCardManager* CardManager = BattleManager->GetBattleCardManager();
        FCharacterPanicTimeoutResult PanicResult;

        if (!CardManager || !CardManager->ResolveEnemyPanicOnTimeout(BattleManager->GetCurrentExchange(), PanicResult))
        {
            UE_LOG(LogTemp, Error, TEXT("[EnemyAI] Unable to resolve PanicCard; waiting for timeout."));
            return;
        }

        if (!RequestEnemyPanicTargeting(PanicResult.PanicCard))
            UE_LOG(LogTemp, Error, TEXT("[EnemyAI] PanicCard targeting failed; waiting for timeout."));

        return;
    }

    UBattleSkillComponent* SkillComponent = EnemyCharacter->GetBattleSkillComponent();
    if (SkillResult.State == EEnemySkillSelectState::Selected && (!SkillComponent || !SkillComponent->CanUseSkill(SkillResult.SelectedSkillInstanceId)))
    {
        UE_LOG(LogTemp, Warning, TEXT("[EnemyAI] Selected skill is no longer usable."));
        return;
    }

    UMuksiBattleCardDataAsset* SelectedSkill = nullptr;
    FGuid SelectedSkillInstanceId;
    FTargetingIntent TargetingIntent;

    if (!CompleteEnemyTargeting(SkillResult, SelectedSkill, SelectedSkillInstanceId, TargetingIntent))
        return;

    if (!BattleManager->SubmitTargetingAction(EnemyCharacter, SelectedSkill, TargetingIntent, false))
        return;
    
    if (EnemySelectTimer)
    {
        EnemySelectTimer->StopTimer();
    }

    if (UBattleSkillComponent* Skills = EnemyCharacter->GetBattleSkillComponent())
    {
        Skills->ConsumeSkillCost(SelectedSkillInstanceId, EBattleSkillCostApplyType::Enemy);
        Skills->StartCooldown(SelectedSkillInstanceId);
    }

    OnEnemyCardSelectionReady.Broadcast(SelectedSkill, BattleManager->GetCurrentExchange());
}

bool ABattleTargetingManager::CompleteEnemyTargeting(const FEnemySkillSelectResult& SkillResult, UMuksiBattleCardDataAsset*& OutSelectedSkill, FGuid& OutSkillInstanceId, FTargetingIntent& OutIntent)
{
    OutSelectedSkill = nullptr;
    OutSkillInstanceId.Invalidate();
    OutIntent.Reset();

    UBattleRuntimeContext* BattleRuntimeContext = BattleManager->GetBattleRuntimeContext();
    if (BattleManager->GetCurrentPhase() != EBattlePhase::CardSelect
        && BattleManager->GetCurrentPhase() != EBattlePhase::Targeting)
    {
        return false;
    }

    ABattleGridManager* RuntimeGridManager = BattleManager->GetBattleGridManager();
    ABattleCharacter_Enemy* EnemyCharacter = BattleRuntimeContext->GetEnemyCharacter();
    ABattleCharacterBase* EnemyTargetingActor = BattleManager->GetBattleSimulationManager()->GetCharacterForWorld(EnemyCharacter, EnemyTargetingWorldType);
    ABattleCharacterBase* PlayerTargetingActor = BattleManager->GetBattleSimulationManager()->GetCharacterForWorld(BattleRuntimeContext->GetPlayerCharacter(), EnemyTargetingWorldType);


    if (!IsValid(EnemyCharacter) || !EnemyTargetingActor || !PlayerTargetingActor)
    {
        return false;
    }

    
    if (SkillResult.State == EEnemySkillSelectState::NoUsableSkill)
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT(
                "[BattleTargetingManager] "
                "Enemy has no usable skill. Waiting for timeout."
            )
        );

        return false;
    }

    if (SkillResult.State != EEnemySkillSelectState::Selected)
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT(
                "[BattleTargetingManager] "
                "Enemy skill selection failed."
            )
        );

        return false;
    }

    UMuksiBattleCardDataAsset* SelectedSkill = SkillResult.SelectedSkill;
    if (!IsValid(SelectedSkill) || !SkillResult.SelectedSkillInstanceId.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("[BattleTargetingManager] Enemy card selection failed."));
        return false;
    }


    TargetingPresentationController->ClearStepPreviews();
    EnemyTargetingSession = NewObject<UBattleTargetingSession>(this);
    if (!EnemyTargetingSession || !EnemyTargetingSession->StartSession(EnemyTargetingActor,RuntimeGridManager, EnemyTargetingWorldType,SelectedSkill->TargetingData, SelectedSkill->LinearTargeting))
    {
        EnemyTargetingSession = nullptr;
        return false;
    }

    if (!CompleteEnemyTargetingSession(SelectedSkill, SkillResult))
    {
        EnemyTargetingSession = nullptr;
        return false;
    }

    OutSelectedSkill = SelectedSkill;
    OutSkillInstanceId = SkillResult.SelectedSkillInstanceId;
    OutIntent = EnemyTargetingSession->GetIntent();
    return true;
}

bool ABattleTargetingManager::CompleteEnemyTargetingSession(UMuksiBattleCardDataAsset* SelectedCard, const FEnemySkillSelectResult& SkillResult)
{
    if (!EnemyTargetingSession || !IsValid(SelectedCard))
    {
        return false;
    }

    while (EnemyTargetingSession->IsSelecting())
    {
        const int32 StepIndex = EnemyTargetingSession->GetCurrentStepIndex();
        if (!SkillResult.TargetingStepCoords.IsValidIndex(StepIndex) || !SkillResult.TargetingStepDirections.IsValidIndex(StepIndex))
            return false;

        const FHexOffsetCoord TargetCoord = SkillResult.TargetingStepCoords[StepIndex];
        const int32 Direction = SkillResult.TargetingStepDirections[StepIndex];

        if (!EnemyTargetingSession->UpdateSelection(TargetCoord, Direction))
        {
            UE_LOG(LogTemp, Error,
                TEXT("[BattleTargetingManager] Enemy targeting selection failed. Step=%d Card=%s Target=(%d,%d) Direction=%d"),
                StepIndex,
                *GetNameSafe(SelectedCard),
                TargetCoord.X,
                TargetCoord.Y,
                Direction);
            return false;
        }

        if (EnemyTargetingSession->ConfirmStep() == ETargetingConfirmResult::Failed)
        {
            UE_LOG(LogTemp, Error,
                TEXT("[BattleTargetingManager] Enemy targeting confirm failed. Step=%d Card=%s Target=(%d,%d) Direction=%d"),
                StepIndex,
                *GetNameSafe(SelectedCard),
                TargetCoord.X,
                TargetCoord.Y,
                Direction);
            return false;
        }
    }

    return EnemyTargetingSession->IsCompleted();
}

void ABattleTargetingManager::NotifyEnemyCardSelectionUIFinished()
{
    UBattleRuntimeContext* BattleRuntimeContext = BattleManager->GetBattleRuntimeContext();
    if (!BattleRuntimeContext->GetEnemyExchangeAction(BattleManager->GetCurrentExchange()))
    {
        return;
    }

    bEnemyCardPresentationFinished = true;
    TryCompleteTargetingPhase();
}

void ABattleTargetingManager::TryCompleteTargetingPhase()
{
    UBattleRuntimeContext* BattleRuntimeContext = BattleManager->GetBattleRuntimeContext();
    if (!bEnemyCardPresentationFinished)
    {
        return;
    }

    const int32 ExchangeIndex = BattleManager->GetCurrentExchange();
    if (BattleManager->GetCurrentPhase() != EBattlePhase::Targeting
        || !BattleRuntimeContext->HasExchangeActions(ExchangeIndex))
    {
        return;
    }

    UBattlePhaseTask* CompletedTask = TargetingTask;
    TargetingTask = nullptr;
    if (CompletedTask)
    {
        CompletedTask->Complete();
    }
}

void ABattleTargetingManager::NotifyEnemyCardRevealUIFinished(int32 ExchangeIndex)
{
    if (BattleManager->GetCurrentPhase() != EBattlePhase::CardReveal
        || ExchangeIndex != BattleManager->GetCurrentExchange())
    {
        return;
    }

    StartCardRevealPresentation(ExchangeIndex);
}

void ABattleTargetingManager::StartCardRevealPresentation(int32 ExchangeIndex)
{
    UBattleRuntimeContext* BattleRuntimeContext = BattleManager->GetBattleRuntimeContext();
    const FBattleAction* PlayerAction = BattleRuntimeContext->GetPlayerExchangeAction(ExchangeIndex);
    const FBattleAction* EnemyAction = BattleRuntimeContext->GetEnemyExchangeAction(ExchangeIndex);

    TargetingPresentationController->ClearCurrentStepPreview();
    ClearCardRevealPresentation();

    if (PlayerAction && PlayerTargetingSession && PlayerTargetingSession->IsCompleted())
        PresentCardReveal(PlayerTargetingSession);
    if (EnemyAction && EnemyTargetingSession && EnemyTargetingSession->IsCompleted())
        PresentCardReveal(EnemyTargetingSession);
    
    // ==========================================
    // 1차원 Stationary 범위 Preview
    // ==========================================
    ABattleGridManager* GridManager =
        BattleManager->GetBattleGridManager();

    if (IsValid(GridManager) &&
        GridManager->GetGridHeight() == 1)
    {
        TArray<FHexOffsetCoord> HighlightCoords;

        // Stationary Session의 범위 수집
        auto AppendStationaryRange =
            [&HighlightCoords](
                const UBattleTargetingSession* Session)
            {
                if (!IsValid(Session) ||
                    !Session->IsCompleted() ||
                    Session->GetLinearTargetingData().ActionMode !=
                        ELinearTargetActionMode::Stationary)
                {
                    return;
                }

                const TArray<FTargetingStepResult>& Steps =
                    Session->GetConfirmedSteps();

                for (const FTargetingStepResult& Step : Steps)
                {
                    // Front / Back / Both 그룹 모두 포함
                    for (const FTargetingGroup& Group : Step.Groups)
                    {
                        for (const FHexOffsetCoord& Coord :
                             Group.PathCoords)
                        {
                            HighlightCoords.AddUnique(Coord);
                        }
                    }
                }
            };

        // 플레이어와 적의 Stationary 범위 수집
        if (PlayerAction)
        {
            AppendStationaryRange(
                PlayerTargetingSession.Get()
            );
        }

        if (EnemyAction)
        {
            AppendStationaryRange(
                EnemyTargetingSession.Get()
            );
        }

        // 수집된 범위를 그리드에 표시
        if (!HighlightCoords.IsEmpty())
        {
            GridManager->SetTargetIndicators(
                HighlightCoords
            );
        }
    }

    if (!PlayerAction && !EnemyAction)
    {
        FinishCardRevealPresentation();
        return;
    }

    GetWorldTimerManager().ClearTimer(CardRevealPreviewTimerHandle);
    GetWorldTimerManager().SetTimer(CardRevealPreviewTimerHandle, this,&ABattleTargetingManager::FinishCardRevealPresentation, FMath::Max(CardRevealPreviewDuration, 0.05f), false);
}

void ABattleTargetingManager::PresentCardReveal(const UBattleTargetingSession* Session)
{
    if (!Session || !Session->IsCompleted())
        return;

    ABattleGridManager* GridManager = BattleManager->GetBattleGridManager();
    ABattleCharacterBase* PreviewSource = Session->GetSourceCharacter();
    if (!IsValid(GridManager) || !IsValid(PreviewSource))
        return;

    const FTargetingCardData& TargetingData = Session->GetCardTargetingData();
    const TArray<FTargetingStepResult>& ConfirmedSteps = Session->GetConfirmedSteps();
    const int32 StepCount = FMath::Min(TargetingData.Steps.Num(), ConfirmedSteps.Num());

    for (int32 StepIndex = 0; StepIndex < StepCount; ++StepIndex)
    {
        const FTargetingStepCardData* StepData = TargetingData.GetStep(StepIndex);
        if (!StepData)
            continue;

        const FTargetingPhasePresentationSettings& PresentationSettings = StepData->Presentation.Phases.CardReveal;
        if (!PresentationSettings.HasAnyPresentation())
            continue;

        const FTargetingStepResult& TargetingStep = ConfirmedSteps[StepIndex];
        if (!TargetingStep.Step.HasOriginCoord() || !TargetingStep.Step.HasTargetCoord())
            continue;

        FTargetingPreviewContext PreviewContext;
        PreviewContext.SourceCharacter = PreviewSource;
        PreviewContext.GridManager = GridManager;
        PreviewContext.StepData = StepData;
        PreviewContext.TargetingStep = &TargetingStep;
        PreviewContext.PresentationSettings = &PresentationSettings;

        TargetingPresentationController->AddStepPreview(PreviewContext);
    }
}

void ABattleTargetingManager::ClearCardRevealPresentation()
{
    TargetingPresentationController->ClearStepPreviews();
}

void ABattleTargetingManager::FinishCardRevealPresentation()
{
    GetWorldTimerManager().ClearTimer(CardRevealPreviewTimerHandle);
    ClearCardRevealPresentation();

    ClearAllTargeting();
    PlayerTargetingCard = nullptr;

    if (BattleManager->GetCurrentPhase() != EBattlePhase::CardReveal)
        return;

    UBattlePhaseTask* CompletedTask = CardRevealTask;
    CardRevealTask = nullptr;
    if (CompletedTask)
        CompletedTask->Complete();
}

bool ABattleTargetingManager::CompletePlayerPanicTargeting()
{
    if (!BattleManager || !PlayerTargetingSession || !IsValid(PlayerTargetingCard))
    {
        return false;
    }

    UBattleRuntimeContext* RuntimeContext = BattleManager->GetBattleRuntimeContext();

    if (!RuntimeContext)
    {
        return false;
    }

    const int32 ExchangeIndex = BattleManager->GetCurrentExchange();

    //Targeting Step이 없는 카드 ex)그냥 방어, 자체 디버프 부여 같은 아무것도 안하는 카드
    //바로 Completed
    if (PlayerTargetingSession->IsCompleted())
    {
       
        if (RuntimeContext->GetPlayerExchangeAction(ExchangeIndex))
        {
            // RequestPlayerCardSelection() 안에서
            // 이미 Action을 만들졌으면 그거 보내기
            return true;
        }

        return CompletePlayerTargeting();
    }


    //Targeting Step이 존재하는데 Strategy가 없다면 Error
    UClass* StrategyClass = PlayerTargetingCard->PanicStrategyClass.Get();
    if (!StrategyClass || StrategyClass->HasAnyClassFlags(CLASS_Abstract))
    {
        UE_LOG(LogTemp, Error, TEXT("PanicStrategyClass is invalid. Card=%s (BattleTargetingManager.cpp)"), *GetNameSafe(PlayerTargetingCard));
        return false;
    }
    
    UPanicStrategyBase* PanicStrategy = NewObject<UPanicStrategyBase>(this, StrategyClass);
    if (!PanicStrategy)
    {
        return false;
    }

    FPanicStrategyContext Context;
    Context.SourceCharacter = PlayerTargetingSession->GetSourceCharacter();
    Context.BattleManager = BattleManager;
    Context.PanicCard = PlayerTargetingCard;
    Context.WorldType = PlayerTargetingWorldType;

    while (PlayerTargetingSession->IsSelecting())
    {
        const int32 StepIndex = PlayerTargetingSession->GetCurrentStepIndex();

        // 실제 좌표를 결정하는 부분
        const FPanicStrategyResult StrategyResult = PanicStrategy->SelectTarget(Context);

        if (!StrategyResult.IsValid())
        {
            UE_LOG(
                LogTemp,
                Error,
                TEXT(
                    "[BattleTargetingManager] "
                    "Panic strategy returned invalid target. "
                    "Card=%s Step=%d"),
                *GetNameSafe(PlayerTargetingCard),
                StepIndex);

            return false;
        }

        // 카드 TargetingData의 Selection Rule로 좌표 검증
        if (!PlayerTargetingSession->UpdateSelection(
            StrategyResult.TargetCoord,
            StrategyResult.Direction))
        {
            UE_LOG(
                LogTemp,
                Error,
                TEXT(
                    "[BattleTargetingManager] "
                    "Panic target rejected. "
                    "Card=%s Step=%d Target=(%d,%d)"),
                *GetNameSafe(PlayerTargetingCard),
                StepIndex,
                StrategyResult.TargetCoord.X,
                StrategyResult.TargetCoord.Y);

            return false;
        }

        const ETargetingConfirmResult ConfirmResult = PlayerTargetingSession->ConfirmStep();

        if (ConfirmResult == ETargetingConfirmResult::Failed)
        {
            UE_LOG(
                LogTemp,
                Error,
                TEXT(
                    "[BattleTargetingManager] "
                    "Panic target confirm failed. "
                    "Card=%s Step=%d"),
                *GetNameSafe(PlayerTargetingCard),
                StepIndex);

            return false;
        }
    }

    if (!PlayerTargetingSession->IsCompleted())
    {
        return false;
    }

    // FBattleAction 생성
    return CompletePlayerTargeting();
}

void ABattleTargetingManager::StartSelectTimers()
{
    if (!BattleManager || !PlayerSelectTimer || !EnemySelectTimer)
    {
        return;
    }

    UBattleRuntimeContext* RuntimeContext = BattleManager->GetBattleRuntimeContext();

    if (!RuntimeContext)
    {
        return;
    }

    //여기에 만약 첫 Round의 첫 Exchange일 경우 시간 무한 넣기
    const int32 ExchangeIndex = BattleManager->GetCurrentExchange();

    // 두 캐릭터가 공통으로 사용할 기본 시간
    const float BaseDuration = ExchangeDurationCurve
        ? ExchangeDurationCurve->GetFloatValue(
            static_cast<float>(ExchangeIndex))
        : DefaultSelectDuration;

    auto CalculateDuration = [BaseDuration](ABattleCharacterBase* Character)
        {
        if (!IsValid(Character))
        {
            return BaseDuration;
        }

        UMuksiStatusEffectComponent* EffectComponent =
            Character->GetStatusEffectComponent();

        const float Bonus = EffectComponent ? EffectComponent->CaptureSelectTimeBonusForExchange()
            : 0.0f;

        return FMath::Max(1.0f, BaseDuration + Bonus);
        };

    const float PlayerDuration = CalculateDuration(RuntimeContext->GetPlayerCharacter());
    const float EnemyDuration = CalculateDuration(RuntimeContext->GetEnemyCharacter());

    PlayerSelectTimer->StartTimer(PlayerDuration, 5.0f);
    EnemySelectTimer->StartTimer(EnemyDuration, 5.0f);
}

void ABattleTargetingManager::StopSelectTimers()
{
    if (PlayerSelectTimer)
    {
        PlayerSelectTimer->StopTimer();
    }

    if (EnemySelectTimer)
    {
        EnemySelectTimer->StopTimer();
    }
}

void ABattleTargetingManager::HandlePlayerSelectTimeout()
{
    if (!BattleManager)
        return;

    const EBattlePhase Phase = BattleManager->GetCurrentPhase();

    if (Phase != EBattlePhase::CardSelect && Phase != EBattlePhase::Targeting)
        return;

    UBattleRuntimeContext* RuntimeContext = BattleManager->GetBattleRuntimeContext();

    UBattleCardManager* CardManager = BattleManager->GetBattleCardManager();

    if (!RuntimeContext || !CardManager)
        return;

    const int32 ExchangeIndex = BattleManager->GetCurrentExchange();

    if (RuntimeContext->GetPlayerExchangeAction(ExchangeIndex))
        return;

    bPlayerSelectTimedOut = true;

    FCharacterPanicTimeoutResult Result;

    if (!CardManager->ResolvePlayerPanicOnTimeout(
        ExchangeIndex, Result))
    {
        UE_LOG(LogTemp, Error, TEXT("Failed to resolve Player Panic"));
        return;
    }

    if (!RequestPlayerPanicTargeting(Result.PanicCard))
    {
        UE_LOG(LogTemp, Error, TEXT("Failed Player Panic Targeting"));
    }
}

void ABattleTargetingManager::HandleEnemySelectTimeout()
{
    if (!BattleManager)
        return;

    const EBattlePhase Phase = BattleManager->GetCurrentPhase();

    if (Phase != EBattlePhase::CardSelect && Phase != EBattlePhase::Targeting)
        return;

    UBattleRuntimeContext* RuntimeContext = BattleManager->GetBattleRuntimeContext();

    UBattleCardManager* CardManager = BattleManager->GetBattleCardManager();

    if (!RuntimeContext || !CardManager)
        return;

    const int32 ExchangeIndex = BattleManager->GetCurrentExchange();

    if (RuntimeContext->GetEnemyExchangeAction(ExchangeIndex))
        return;

    bEnemySelectTimedOut = true;

    // 진행 중인 AI 선택 취소
    CancelPendingEnemyCardSelection();

    FCharacterPanicTimeoutResult Result;

    if (!CardManager->ResolveEnemyPanicOnTimeout(
        ExchangeIndex, Result))
    {
        UE_LOG(LogTemp, Error, TEXT("Failed to resolve Enemy Panic"));
        return;
    }

    if (!RequestEnemyPanicTargeting(Result.PanicCard))
    {
        UE_LOG(LogTemp, Error, TEXT("Failed Enemy Panic Targeting"));
    }
}

int32 ABattleTargetingManager::CalculateDirectionToCoord(const UBattleTargetingSession* Session, const FHexOffsetCoord& TargetCoord) const
{
    if (!Session || !TargetCoord.IsValid())
        return INDEX_NONE;

    FHexOffsetCoord OriginCoord;

    if (!Session->GetCurrentOriginCoord(OriginCoord))
        return INDEX_NONE;

    return FHexGridMath::GetClosestDirection(OriginCoord, TargetCoord);
}

bool ABattleTargetingManager::GetGridCoordFromHit(const FHitResult& HitResult, FHexOffsetCoord& OutCoord) const
{
    OutCoord = FHexOffsetCoord::Invalid();

    if (ABattleCharacterBase* HitCharacter = Cast<ABattleCharacterBase>(HitResult.GetActor()))
    {
        ABattleCharacterBase* RuntimeCharacter = BattleManager->GetBattleSimulationManager()->GetCharacterForWorld(HitCharacter, PlayerTargetingWorldType);
        OutCoord = RuntimeCharacter ? RuntimeCharacter->GetCharacterCoord() : FHexOffsetCoord::Invalid();
        return OutCoord.IsValid();
    }

    ABattleGridManager* RuntimeGridManager = BattleManager->GetBattleGridManager();
    return RuntimeGridManager && RuntimeGridManager->GetPresentationCoordFromHit(HitResult, OutCoord);
}


