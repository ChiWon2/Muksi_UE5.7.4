#pragma once

#include "CoreMinimal.h"
#include "Muksi/Contents/Battle/Data/BattleAction.h"
#include "Muksi/Contents/Battle/Execution/Data/BattleExecutionContext.h"
#include "Muksi/Contents/Battle/Execution/Data/BattleExecutionTypes.h"
#include "BattleActionExecutor.generated.h"

class ABattleCharacterBase;
class ABattleGridManager;
class ABattleSequenceManager;
class UBattleSimulationWorldRuntime;
class UBattleExecutionRunner;
class UMuksiBattleAnimationComponent;
class UMuksiBattleCardDataAsset;
class UBattleSkillExecution;

enum class ESkillExecutionPhase : uint8
{
	None,		//스킬 실행 전 초기 상태 <- Blueprint 클래스 노드 진입 전
	Start,		//OnSkillStart 실행 중 
	Animation,	//OnSkillAnimation 실행 중
	End,		//OnSkillEnd 실행 중
	Completed	//모든 Skill Phase 실행 완료 <- Blueprint 클래스 노드 전부 끝난 후
};

USTRUCT()
struct FSkillExecutionState
{
	GENERATED_BODY()

	// 현재 실행 중인 SkillExecution 객체
	UPROPERTY(Transient)
	TObjectPtr<UBattleSkillExecution> SkillExecution = nullptr;
	
	UPROPERTY(Transient)
	FBattleExecutionContext ExecutionContext;
	
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBattleExecutionRunner>> ActiveRunners;
	
	// 현재 실행 단계
	ESkillExecutionPhase Phase = ESkillExecutionPhase::None;

	// 스킬 전체 실행 완료 여부
	bool bFinished = false;

	// 현재 Phase 종료 요청 여부
	bool bPhaseFinishRequested = false;
	
	// 해당 스킬의 전체 실행 완료 시 호출
	FSimpleDelegate OnSkillExecutionCompleted;
};

DECLARE_DELEGATE(FBattleActionCompletedDelegate);
DECLARE_DELEGATE_FourParams(FBattleActionExecutionEntryStartedDelegate, const FBattleAction&, const FBattleExecutionEntry&, int32, const FTargetingResult&);

UCLASS()
class MUKSI_API UBattleActionExecutor : public UObject
{
	GENERATED_BODY()

public:
	bool Initialize(ABattleGridManager* InGridManager, EBattleSimulationWorldType InGridWorldType);
	bool ExecuteBattleAction(const FBattleAction& Action);
	void Stop();
	void StopAfterCurrentExecution();
	bool IsRunning() const { return bRunning; }

private:
	friend class ABattleSequenceManager;
	friend class UBattleSimulationWorldRuntime;

	FBattleActionCompletedDelegate OnBattleActionCompleted;
	FBattleActionExecutionEntryStartedDelegate OnExecutionEntryStarted;

	bool ValidateAction(const FBattleAction& Action) const;
	bool ResolveActionTargetingResult(const FBattleAction& Action, FTargetingResult& OutTargetingResult) const;
	UMuksiBattleCardDataAsset* ResolveExecutionCard(const FBattleAction& Action) const;
	bool BindExecutionNotifySources();
	void UnbindExecutionNotifySources();
	ABattleCharacterBase* ResolveNotifySource(const FBattleExecutionNotify& ExecutionNotify) const;
	bool RunMainExecutionEntries();
	void RunExecutionEntriesForNotify(ABattleCharacterBase* NotifySource, FName NotifyKey, FName SourceAnimKey);
	
	void HandleExecutionEntryStarted(const FBattleExecutionEntry& Entry, int32 EntryIndex, FBattleExecutionContext& InOutExecutionContext);
	void HandleExecutionRunnerFinished(UBattleExecutionRunner* FinishedRunner);
	void TryCompleteAction();
	void CompleteAction();
	void ResetRuntime();
	void RestorePresentationCharacters();

	UFUNCTION()
	void HandleBattleExecutionNotify(ABattleCharacterBase* NotifySource, FName NotifyKey, FName SourceAnimKey);

private:
	UPROPERTY(Transient)
	TObjectPtr<ABattleGridManager> GridManager = nullptr;

	UPROPERTY(Transient)
	FBattleAction CurrentAction;

	UPROPERTY(Transient)
	TObjectPtr<UMuksiBattleCardDataAsset> CurrentExecutionCard = nullptr;
	
	

	UPROPERTY(Transient)
	FTargetingResult ActionTargetingResult;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMuksiBattleAnimationComponent>> NotifyAnimationComponents;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBattleExecutionRunner>> ActiveExecutionRunners;

	EBattleSimulationWorldType GridWorldType = EBattleSimulationWorldType::PlayerActualEnemyActual;
	TSharedPtr<TArray<TWeakObjectPtr<ABattleCharacterBase>>> PresentationCharacters;
	bool bRunning = false;
	bool bStopAfterCurrentExecution = false;
	
	//SkillExecution 노드 관한 내용---------------------------------------------------------------------------------------
public:
	
	TArray<TObjectPtr<UBattleExecutionRunner>>& GetActiveRunners();
	const TArray<TObjectPtr<UBattleExecutionRunner>>& GetActiveRunners() const;
	
protected:
	
private:
	bool RunExecutionEntries(const TArray<FBattleExecutionEntry>& ExecutionEntries, ABattleCharacterBase* ExecutionSource = nullptr,  FSimpleDelegate CompletionDelegate = FSimpleDelegate());
	
	bool HandleSkillExecutionRequested(
	UBattleSkillExecution* RequestingSkillExecution,
	const TArray<FBattleExecutionEntry>& ExecutionEntries,
	FSimpleDelegate CompletionDelegate
);
	
	void HandleSkillExecutionRunnerFinished(UBattleExecutionRunner* FinishedRunner, FSimpleDelegate CompletionDelegate);
	
	bool InitializeSkillExecution(const FBattleExecutionContext& InContext);
	
	void AdvanceSkillPhase();
	
	void HandleSkillPhaseFinished(
	UBattleSkillExecution* RequestingSkillExecution
);

	bool HandleSkillExecutionEndRequested(
		UBattleSkillExecution* RequestingSkillExecution
	);
	
	//스킬 stack 관리 함수
	bool PushSkillExecutionState();
	bool PopSkillExecutionState();
	void CompleteCurrentSkillExecution();

	UPROPERTY(Transient)
	FSkillExecutionState CurrentSkillState;
	
	//스킬 전체 스택
	UPROPERTY(Transient)
	TArray<FSkillExecutionState> SkillExecutionStack;
	
	bool HandleOtherSkillExecutionRequested(
	UBattleSkillExecution* RequestingSkillExecution,
	UMuksiBattleCardDataAsset* NewSkill,
	FSimpleDelegate CompletionDelegate
);
	
	bool IsCurrentSkillExecution(const UBattleSkillExecution* SkillExecution) const;
	
	bool IsSkillAlreadyInExecutionChain(const UMuksiBattleCardDataAsset* SkillCard) const;
	//------------------------------------------------------------------------------------------------------------------
};
