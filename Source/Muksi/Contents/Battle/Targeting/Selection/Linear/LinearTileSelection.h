// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Muksi/Contents/Battle/Targeting/Selection/TargetSelection.h"
#include "LinearTileSelection.generated.h"

class ABattleCharacterBase;
/**
 * 
 */
UCLASS()
class MUKSI_API ULinearTileSelection : public UTargetSelection
{
	GENERATED_BODY()
	
public:
	virtual bool EvaluateCandidate(
		ABattleGridManager* GridManager,
		const FHexOffsetCoord& OriginCoord,
		const FHexOffsetCoord& CandidateCoord,
		const FInstancedStruct& SelectionData,
		FTargetingStep& OutStep
	) const override;

	virtual void CollectCandidateCoords(
		ABattleGridManager* GridManager,
		const FHexOffsetCoord& OriginCoord,
		const FInstancedStruct& SelectionData,
		TArray<FHexOffsetCoord>& OutCoords
	) const override;
	
	virtual bool EvaluateCandidateWithContext(
	ABattleGridManager* GridManager,
	const ABattleCharacterBase* SourceCharacter,
	EBattleSimulationWorldType WorldType,
	const FHexOffsetCoord& OriginCoord,
	const FHexOffsetCoord& CandidateCoord,
	const FInstancedStruct& SelectionData,
	FTargetingStep& OutStep
) const override;

	virtual void CollectCandidateCoordsWithContext(
		ABattleGridManager* GridManager,
		const ABattleCharacterBase* SourceCharacter,
		EBattleSimulationWorldType WorldType,
		const FHexOffsetCoord& OriginCoord,
		const FInstancedStruct& SelectionData,
		TArray<FHexOffsetCoord>& OutCoords
	) const override;

	virtual const UScriptStruct* GetRuleDataStruct() const override;
	
	
};
