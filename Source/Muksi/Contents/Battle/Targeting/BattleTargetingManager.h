#pragma once

#include "CoreMinimal.h"
#include "CardData/LinearTargetingData.h"
#include "GameFramework/Actor.h"
#include "Muksi/Contents/Battle/Hex/HexOffsetCoord.h"
#include "Muksi/Contents/Battle/Data/BattlePhase.h"
#include "Muksi/Contents/Battle/Data/BattleAction.h"
#include "Muksi/Contents/Battle/Simulation/Data/BattleSimulationTypes.h"
#include "BattleTargetingManager.generated.h"

class ABattleCharacterBase;
class ABattleManager;
class UBattlePhaseTask;
class UBattlePhaseTaskContext;
class UBattleTargetingSession;
class UMuksiBattleCardDataAsset;
class UTargetingPresentationController;
class UBattleTimerComponent;
class UCurveFloat;
class ABattleSidestepPreviewActor;
class APlayerController;

struct FHitResult;
struct FTargetingIntent;
struct FEnemySkillSelectResult;


DECLARE_MULTICAST_DELEGATE_TwoParams(FOnEnemyCardSelectionReady, UMuksiBattleCardDataAsset*, int32);
DECLARE_MULTICAST_DELEGATE(FOnPlayerTargetingCancelled);

/**
 * Exchange 카드 선택, Targeting Session과 카드 공개 Preview를 담당한다.
 * Phase 순서는 결정하지 않으며 Pipeline의 Entry, UI, Execution Task 계약을 따른다.
 */
UCLASS()
class MUKSI_API ABattleTargetingManager : public AActor
{
    GENERATED_BODY()

public:
    ABattleTargetingManager();
    bool InitializeBattleFlow(ABattleManager* InBattleManager);

    // Widget command API. UI는 선택 요청과 UI 완료만 전달한다.
    bool RequestPlayerCardSelection(UMuksiBattleCardDataAsset* CardData);
    bool RequestPlayerPanicTargeting(UMuksiBattleCardDataAsset* PanicCard);
    bool RequestPlayerSkillSelection(const FGuid& SkillInstanceId, UMuksiBattleCardDataAsset* SkillData);
    bool RequestEnemyCardSelection();
    bool RequestEnemyPanicTargeting(UMuksiBattleCardDataAsset* PanicCard);
    void CancelPendingEnemyCardSelection();
    void NotifyEnemyCardSelectionUIFinished();
    void NotifyEnemyCardRevealUIFinished(int32 ExchangeIndex);
    

    // PlayerMode command API. 입력 상태 판단과 Confirm/Undo/Cancel 규칙은 Manager가 소유한다.
    bool RequestConfirmPlayerTargeting();
    
    // 플레이어의 Sidestep 좌우 방향 선택
    UFUNCTION(BlueprintCallable, Category = "Battle|Targeting|Sidestep")
    bool RequestSelectPlayerSidestepDirection(EBattleSidestepDirection Direction);
    bool HandlePlayerSidestepClick(APlayerController* PlayerController);
    void UpdatePlayerSidestepHover(APlayerController* PlayerController);
    
    bool RequestUndoOrCancelPlayerTargeting();
    void CancelPlayerTargeting();
    bool RequestUpdatePlayerTargeting(const FHitResult& HitResult, bool bHasHitResult);
    UTargetingPresentationController* GetPresentationController() const { return TargetingPresentationController.Get(); }

    FOnEnemyCardSelectionReady OnEnemyCardSelectionReady;
    FOnPlayerTargetingCancelled OnPlayerTargetingCancelled;


protected:
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    UFUNCTION()
    void HandlePhaseEntryRequested(EBattlePhase OldPhase, EBattlePhase NewPhase, UBattlePhaseTaskContext* TaskContext);

    UFUNCTION()
    void HandlePhaseUIRequested(EBattlePhase OldPhase, EBattlePhase NewPhase, UBattlePhaseTaskContext* TaskContext);

    UFUNCTION()
    void HandlePhaseExecutionRequested(EBattlePhase OldPhase, EBattlePhase NewPhase, UBattlePhaseTaskContext* TaskContext);

    void ResetPlayerTargeting();
    void ResetEnemyTargeting();
    void RefreshTargetingPresentation(const UBattleTargetingSession* Session);
    void ClearAllTargeting();
    bool StartPlayerTargeting();
    bool CompletePlayerTargeting();
    bool CompleteEnemyTargeting(const FEnemySkillSelectResult& SkillResult, UMuksiBattleCardDataAsset*& OutSelectedSkill, FGuid& OutSkillInstanceId, FTargetingIntent& OutIntent);
    bool CompleteEnemyTargetingSession(UMuksiBattleCardDataAsset* SelectedCard, const FEnemySkillSelectResult& SkillResult);
    void FinishEnemyCardSelectionDecision(const FEnemySkillSelectResult& SkillResult);
    void CompleteEnemyCardSelectionRequest();
    void TryCompleteTargetingPhase();

    bool UndoPlayerCardTargetingStep();
    bool CanProcessPlayerTargetingInput() const;
    bool GetGridCoordFromHit(const FHitResult& HitResult, FHexOffsetCoord& OutCoord) const;
    int32 CalculateDirectionToCoord(const UBattleTargetingSession* Session, const FHexOffsetCoord& TargetCoord) const;

    void StartCardRevealPresentation(int32 ExchangeIndex);
    void PresentCardReveal(const UBattleTargetingSession* Session);
    void ClearCardRevealPresentation();
    void FinishCardRevealPresentation();

    bool CompletePlayerPanicTargeting();
    
private:
    UPROPERTY(Transient)
    TObjectPtr<ABattleManager> BattleManager = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UBattleTargetingSession> PlayerTargetingSession = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UBattleTargetingSession> EnemyTargetingSession = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UMuksiBattleCardDataAsset> PlayerTargetingCard = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UTargetingPresentationController> TargetingPresentationController = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UBattlePhaseTask> CardRevealTask = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UBattlePhaseTask> CardSelectTask = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UBattlePhaseTask> TargetingTask = nullptr;

    UPROPERTY(EditAnywhere, Category = "Battle|Targeting|Card Reveal", meta = (ClampMin = "0.1"))
    float CardRevealPreviewDuration = 1.25f;

    bool bEnemyCardPresentationFinished = false;


    FTimerHandle EnemyCardSelectionTimerHandle;
    FTimerHandle CardRevealPreviewTimerHandle;

    FGuid PlayerTargetingSkillInstanceId;
    
    EBattleSidestepDirection HoveredSidestepDirection = EBattleSidestepDirection::None;
    
    // 에디터에서 사용할 Sidestep Preview BP 지정
    UPROPERTY(EditInstanceOnly, Category = "Battle|Targeting|Sidestep")
    TSubclassOf<ABattleSidestepPreviewActor> SidestepPreviewActorClass;
    
    
    UPROPERTY(Transient)
    TObjectPtr<ABattleSidestepPreviewActor> SidestepRightPreviewActor = nullptr;

    // 실제 생성된 Preview Actor
    UPROPERTY(Transient)
    TObjectPtr<ABattleSidestepPreviewActor> SidestepPreviewActor = nullptr;
    
    
    // 화면에 표시된 Sidestep Preview 타일의 월드 중심 위치
    TArray<FVector> LeftSidestepPreviewCenters;
    TArray<FVector> RightSidestepPreviewCenters;
    
    //스킬 선택 타이머----------------------------------------------------------------------------------------------------
public:
    UBattleTimerComponent* GetPlayerSelectTimer() const
    {
        return PlayerSelectTimer.Get();
    }
private:
    
    void StartSelectTimers();
    void StopSelectTimers();

    UFUNCTION()
    void HandlePlayerSelectTimeout();

    UFUNCTION()
    void HandleEnemySelectTimeout();
    
private:
    UPROPERTY(VisibleAnywhere, Category = "Battle|Timer")
    TObjectPtr<UBattleTimerComponent> PlayerSelectTimer;

    UPROPERTY(VisibleAnywhere, Category = "Battle|Timer")
    TObjectPtr<UBattleTimerComponent> EnemySelectTimer;

    // 공용 기본 시간
    UPROPERTY(EditAnywhere, Category = "Battle|Timer", meta = (ClampMin = "1.0"))
    float DefaultSelectDuration = 15.0f;

    // 기존 ExchangeDurationCurve를 이쪽으로 이동
    UPROPERTY(EditAnywhere, Category = "Battle|Timer")
    TObjectPtr<UCurveFloat> ExchangeDurationCurve;

    // 캐릭터별 시간 만료 상태
    bool bPlayerSelectTimedOut = false;
    bool bEnemySelectTimedOut = false;
    //------------------------------------------------------------------------------------------------------------------
};
