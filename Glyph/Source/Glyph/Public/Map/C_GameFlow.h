// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Templates/SubclassOf.h"
#include "C_GameFlow.generated.h"

class AC_EnemyBase;

//D1-2：单层流程阶段
//流程控制：StartScreen（开始界面）与 Equip（初始刻印装配窗口）追加在末尾，保持已有枚举值不变
UENUM(BlueprintType)
enum class EGamePhase : uint8
{
	None,
	LayerStart,
	MobWave,
	BossTransition,
	BossWave,
	Epiphany,
	Fall,
	PlayerDeath,
	Victory,
	StartScreen,
	Equip
};

//D1-4：Boss 体型，决定功能槽数量、槽位概率与生命倍率
UENUM(BlueprintType)
enum class EBossSize : uint8
{
	Small,
	Medium,
	Large,
	Giant
};

//D1-2：Boss 体型权重
USTRUCT(BlueprintType)
struct FBossSizeWeights
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Flow")
	float Small = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Flow")
	float Medium = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Flow")
	float Large = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Flow")
	float Giant = 0.f;
};

//D1-2：层配置放在 GameMode/BP 默认值，不建 DataTable
USTRUCT(BlueprintType)
struct FLayerConfig
{
	GENERATED_BODY()

	//一次性生成的小怪数量
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Flow")
	int32 MobCount = 5;

	//小怪类与权重；D3 起可配 2 种小怪
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Flow")
	TMap<TSubclassOf<AC_EnemyBase>, float> MobWeight;

	//小怪生命倍率
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Flow")
	float MobHealthScale = 1.f;

	//Boss 生命倍率
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Flow")
	float BossHealthScale = 1.f;

	//Boss 体型权重（D1-4 使用）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Flow")
	FBossSizeWeights BossSizeWeights;

	//第 5 层变位槽开关（D3 使用）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Flow")
	bool bEnableVariantSlot = false;

	//异象标识（D3 使用；None 表示无异象；代码当前实现 "Dusk"）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Flow")
	FName AnomalyType;

	//D3：层环境；未勾选覆盖时保持地图默认
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Flow|Environment")
	bool bOverrideDirectionalLight = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Flow|Environment")
	FLinearColor DirectionalLightColor = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Flow|Environment")
	float DirectionalLightIntensity = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Flow|Environment")
	bool bOverrideFog = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Flow|Environment")
	FLinearColor FogColor = FLinearColor(0.5f, 0.55f, 0.6f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Flow|Environment")
	float FogDensity = 0.02f;
};

//D1-2：GameState 向 UI 广播阶段/层变化
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGameFlowChanged, EGamePhase, NewPhase, int32, NewLayer);

//流程控制：本轮残响收获明细（按刻印 ID 汇总）
USTRUCT(BlueprintType)
struct FRunResonanceGain
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "C|Flow")
	FName GlyphID;

	UPROPERTY(BlueprintReadOnly, Category = "C|Flow")
	int32 Amount = 0;
};

//流程控制：死亡/通关结算数据；进入 PlayerDeath / Victory 时按本轮开始时的元存档快照对比生成
USTRUCT(BlueprintType)
struct FRunResultSummary
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "C|Flow")
	bool bVictory = false;

	UPROPERTY(BlueprintReadOnly, Category = "C|Flow")
	int32 LayerReached = 1;

	UPROPERTY(BlueprintReadOnly, Category = "C|Flow")
	int32 LayerCount = 1;

	UPROPERTY(BlueprintReadOnly, Category = "C|Flow")
	int32 TotalResonanceGained = 0;

	UPROPERTY(BlueprintReadOnly, Category = "C|Flow")
	TArray<FRunResonanceGain> ResonanceGains;

	UPROPERTY(BlueprintReadOnly, Category = "C|Flow")
	TArray<FName> NewlyUnlockedPoolIDs;

	UPROPERTY(BlueprintReadOnly, Category = "C|Flow")
	int32 TotalResonanceAfter = 0;
};
