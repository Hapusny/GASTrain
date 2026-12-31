// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Glyph/C_GlyphBase.h"
#include "C_Glyph_Gravel.generated.h"

//沉砾分级结构参数（§5.3.7）
USTRUCT(BlueprintType)
struct FGravelLevelParams
{
	GENERATED_BODY()

	//普攻：箭矢数量（1 / 2 上下错位 / 3 品字）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Gravel")
	int32 ArrowCount = 1;

	//技能 / 变位场：减速比例（0~1；L3 为 0，改走禁锢）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Gravel")
	float SlowPercent = 0.2f;

	//技能 / 变位场：禁锢时长（秒；L3 = 1）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Gravel")
	float RootDuration = 0.f;

	//位移：L3 破土伤害
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Gravel")
	bool bEmergeDamage = false;
};

/**
 * 12 枚 · 沉砾（土）：
 * - 普攻：箭矢 1×10 → 上下错位 2×6 → 品字 3×5
 * - 技能：周身减速场 3m/2s 减速 20/25% → L3 禁锢 1s
 * - 位移：遁地 Ghost 1/1.2/1.5s 可提前破土；L3 破土 10 点 / 2m
 * - 变位：命中位置生成减速区域 2m/20/25% → L3 流沙禁锢 1s
 */
UCLASS()
class GLYPH_API UC_Glyph_Gravel : public UC_GlyphBase
{
	GENERATED_BODY()

public:
	UC_Glyph_Gravel();

	virtual void ActivateGlyph() override;
	virtual void HandleTimelineEvent(const FGlyphTimelineEvent& Event) override;
	virtual void BaseEventReceived_Implementation(EBaseEventType EventType, const FGlyphEventContext& EventContext) override;
	virtual void OnExecutionEnded() override;

	//L2 上下错位 / L3 品字的偏移（cm）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Gravel")
	float VerticalSpread = 40.f;

	//普攻蓄力：蓄满耗时（秒）与蓄满对箭矢的伤害 / 速度 / 射程倍率（部分蓄力线性）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Gravel")
	float AttackChargeTime = 1.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Gravel")
	float ChargeDamageRate = 1.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Gravel")
	float ChargeSpeedRate = 1.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Gravel")
	float ChargeRangeRate = 3.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Gravel")
	float LateralSpread = 40.f;

	//技能 / 变位场的 tick 间隔（秒）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Gravel")
	float FieldTickInterval = 0.25f;

	//位移 L3 破土伤害半径（cm）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Gravel")
	float EmergeRadius = 200.f;

	//变位残留场（命中位置）：半径 2m、持续 2s
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Gravel")
	float VariantFieldRadius = 200.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Gravel")
	float VariantFieldDuration = 2.f;

	//分级结构参数（索引 0/1/2 = L1/L2/L3）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Gravel")
	TArray<FGravelLevelParams> LevelParams;

private:
	void DoFire();
	void DoField();
	void DoBurrow();
	void DoEmerge();

	bool bEmerged = false;
};
