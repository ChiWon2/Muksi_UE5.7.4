#pragma once

#include "CoreMinimal.h"

#include "Muksi/Contents/Battle/Hex/HexOffsetCoord.h"
#include "Muksi/Contents/Battle/Targeting/Context/TargetingGroup.h"
#include "Muksi/Contents/Battle/Simulation/Data/BattleSimulationTypes.h"
#include "Muksi/Contents/Battle/Targeting/Context/TargetingIntent.h"
#include "Muksi/Contents/Battle/Targeting/Context/TargetingResult.h"

#include "Muksi/Contents/Battle/Targeting/CardData/LinearTargetingData.h"

class ABattleGridManager;
class ABattleCharacterBase;
/**
 * 1차원 전투에서 Targeting 설정을 해석한다.
 *
 * - Direction
 * - ActionMode
 * - MaxRange
 *
 * 선택 방향, 사거리 및 효과 범위를 계산한다.
 * 실제 캐릭터 이동 및 EncounterPolicy는
 * MoveExecution에서 처리한다.
 */

class MUKSI_API FLinearTargetingResolver
{
public:
	// 현재 캐릭터 기준으로 Targeting 가능한 범위 계산
	static bool CollectRangeCoords(
		ABattleGridManager* GridManager,
		const FLinearTargetingData& TargetingData,
		const FHexOffsetCoord& OriginCoord,
		const FHexOffsetCoord& OpponentCoord,
		TArray<FHexOffsetCoord>& OutCoords
	);
	
	
	/**
	 * MoveToTarget에서 선택한 좌표가
	 * Direction과 MaxRange를 만족하는지 검사한다.
	 */
	static bool IsMoveToTargetCoordValid(
		ABattleGridManager* GridManager,
		const FLinearTargetingData& TargetingData,
		const FHexOffsetCoord& OriginCoord,
		const FHexOffsetCoord& OpponentCoord,
		const FHexOffsetCoord& CandidateCoord
	);
	
	/**
 * Stationary 전용.
 * 별도의 목적지 선택 없이 Direction과 MaxRange로
 * 범위를 계산하여 TargetingGroup을 생성한다.
 */
	static bool BuildStationaryGroups(
		ABattleGridManager* GridManager,
		const FLinearTargetingData& TargetingData,
		const FHexOffsetCoord& OriginCoord,
		const FHexOffsetCoord& OpponentCoord,
		TArray<FTargetingGroup>& OutGroups
	);
	
	/**
 * 현재 Simulation World에서 상대 캐릭터의 위치를 조회한다.
 * 1대1 전투 기준.
 */
	static bool TryGetOpponentCoord(
		const ABattleGridManager* GridManager,
		const ABattleCharacterBase* SourceCharacter,
		EBattleSimulationWorldType WorldType,
		FHexOffsetCoord& OutOpponentCoord
	);
	
	/**
 * 1차원 TargetingIntent를 현재 전투 World 기준으로
 * 다시 계산하여 TargetingResult를 생성한다.
 */
	static bool ResolveTargetingResult(
		ABattleCharacterBase* Attacker,
		ABattleGridManager* GridManager,
		EBattleSimulationWorldType WorldType,
		const FLinearTargetingData& TargetingData,
		const FTargetingIntent& TargetingIntent,
		FTargetingResult& OutResult
	);
	
	static bool BuildInheritedTargetingResult(
	ABattleCharacterBase* Attacker,
	ABattleGridManager* GridManager,
	EBattleSimulationWorldType WorldType,
	const FLinearTargetingData& NewTargetingData,
	const FTargetingResult& PreviousResult,
	FTargetingResult& OutResult
);
};