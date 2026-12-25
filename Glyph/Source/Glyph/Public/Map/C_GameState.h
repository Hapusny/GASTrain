// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "Map/C_GameFlow.h"
#include "Map/C_PheromoneData.h"
#include "C_GameState.generated.h"

/**
 *
 */
UCLASS()
class GLYPH_API AC_GameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	//D1-2：由 GameMode 写入阶段/层；变化时广播 OnFlowChanged
	void SetFlowState(int32 NewLayer, EGamePhase NewPhase);

	UFUNCTION(BlueprintPure, Category = "C|GameState|Flow")
	int32 GetCurrentLayer() const { return CurrentLayer; }

	UFUNCTION(BlueprintPure, Category = "C|GameState|Flow")
	EGamePhase GetCurrentPhase() const { return CurrentPhase; }

	UPROPERTY(BlueprintAssignable, Category = "C|GameState|Flow")
	FGameFlowChanged OnFlowChanged;

	//D1-3：击杀归属计数；None/无来源由调用方过滤
	UFUNCTION(BlueprintCallable, Category = "C|Pheromone")
	void AddPheromone(EGlyphAttribute Attribute, float Amount);

	//击杀归因：元素累计 + 刻印 / 放置槽（槽位+位格）记录；Boss 抗性与各槽刻印权重使用
	//Amount = 单次击杀权重，KillCount = 击杀次数（默认 1）
	UFUNCTION(BlueprintCallable, Category = "C|Pheromone")
	void AddPheromoneKill(EGlyphAttribute Attribute, FName GlyphID, EGlyphType SlotType, float Amount, int32 KillCount = 1);

	//D1-3：返回快照并清零；Boss 波开始时调用
	UFUNCTION(BlueprintCallable, Category = "C|Pheromone")
	FPheromoneData AbsorbPheromone();

	UFUNCTION(BlueprintCallable, Category = "C|Pheromone")
	void ClearPheromone();

	UFUNCTION(BlueprintPure, Category = "C|Pheromone")
	float GetPheromoneAmount(EGlyphAttribute Attribute) const;

	UFUNCTION(BlueprintPure, Category = "C|Pheromone")
	float GetPheromoneTotal() const;

	UPROPERTY(BlueprintAssignable, Category = "C|Pheromone")
	FPheromoneChanged OnPheromoneChanged;

private:
	UPROPERTY(BlueprintReadOnly, Category = "C|GameState|Flow", meta = (AllowPrivateAccess = "true"))
	int32 CurrentLayer = 1;

	UPROPERTY(BlueprintReadOnly, Category = "C|GameState|Flow", meta = (AllowPrivateAccess = "true"))
	EGamePhase CurrentPhase = EGamePhase::None;

	//D1-3：层内账户；跨层不保留
	UPROPERTY(BlueprintReadOnly, Category = "C|Pheromone", meta = (AllowPrivateAccess = "true"))
	FPheromoneData PheromoneData;
};
