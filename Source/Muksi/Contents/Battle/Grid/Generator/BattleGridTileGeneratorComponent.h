#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Muksi/Contents/Battle/Hex/HexOffsetCoord.h"
#include "Muksi/Contents/Battle/Grid/Generator/BattleGridLayoutSettings.h"
#include "BattleGridTileGeneratorComponent.generated.h"

class ABattleGridManager;
class ABattleGridTile;

UCLASS(ClassGroup=(Battle), meta=(BlueprintSpawnableComponent))
class MUKSI_API UBattleGridTileGeneratorComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBattleGridTileGeneratorComponent();

	void Initialize(ABattleGridManager* InGridManager);
	bool GenerateTiles();
	void ClearTiles();
	ABattleGridTile* FindTile(const FHexOffsetCoord& Coord) const;

	const FBattleGridLayoutSettings& GetLayoutSettings() const { return LayoutSettings; }

	const TArray<TSubclassOf<ABattleGridTile>>& GetTileClasses() const { return TileClasses; }

private:
	void GenerateTilesInternal();
	void ClearTilesInternal();
	ABattleGridManager* GetGridManager();

private:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Battle|Grid|Generator", meta=(AllowPrivateAccess="true", ShowOnlyInnerProperties))
	FBattleGridLayoutSettings LayoutSettings;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Battle|Grid|Generator", meta=(AllowPrivateAccess="true"))
	TArray<TSubclassOf<ABattleGridTile>> TileClasses;

	UPROPERTY(Transient)
	TObjectPtr<ABattleGridManager> GridManager;
	
	//일자 그리드 기능----------------------------------------------------------------------------------------------------
public:

	//회전 후 확장된 1차원 그리드 타일 생성
	ABattleGridTile* SpawnLinearTile(
		const FHexOffsetCoord& Coord,
		int32 AxisIndex,
		const FTransform& AxisTransform
	);
	
	float GetArenaBoundaryMargin() const
	{
		return ArenaBoundaryMargin;
	}
	
	TSubclassOf<ABattleGridTile> GetLinearTileClass() const
	{
		return LinearTileClass;
	}
	
private:
	// 일자형 그리드에 사용할 공통 타일 클래스
	UPROPERTY(EditAnywhere, BlueprintReadOnly,Category = "Battle|Grid|Generator", meta = (AllowPrivateAccess = "true"))
	TSubclassOf<ABattleGridTile> LinearTileClass;

	// 경기장 경계에서 확보할 거리
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle|Grid|Generator", meta = (AllowPrivateAccess = "true", ClampMin = "0.0"))
	float ArenaBoundaryMargin = 100.0f;
	//------------------------------------------------------------------------------------------------------------------
};
