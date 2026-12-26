// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Glyph/C_GlyphBase.h"
#include "C_Glyph_Soak.generated.h"

//浸润分级结构参数（§5.3.4）
USTRUCT(BlueprintType)
struct FSoakLevelParams
{
	GENERATED_BODY()

	//普攻：持续激光道数（1 / 2 / 4）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Soak")
	int32 LaserCount = 1;

	//技能：每秒恢复最大生命的比例（0.02 / 0.025 / 0.03）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Soak")
	float HealPercent = 0.02f;

	//技能：L3 溢出治疗转护盾
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Soak")
	bool bOverflowShield = false;

	//变位：伤害转水属性 + 伤害倍率（1.10 / 1.12 / 1.15）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Soak")
	float VariantDamageRate = 1.10f;
};

/**
 * 12 枚 · 浸润（水）：
 * - 普攻：持续激光（前摇 0.3s → 2s，每 0.2s 一 tick，10 tick → 过载 0.6s），1/2/4 道自动索敌 + 同目标衰减
 * - 技能：HoT 每秒 2/2.5/3% 最大生命 ×3；L3 溢出转护盾（上限 15%，3s）
 * - 位移：净化 + 免疫 debuff 2/2.5/3s
 * - 变位：伤害转水属性 + 10/12/15%
 */
UCLASS()
class GLYPH_API UC_Glyph_Soak : public UC_GlyphBase
{
	GENERATED_BODY()

public:
	UC_Glyph_Soak();

	virtual FGlyphConfigurationContext PreProcessContext_Implementation(EGlyphType BaseGlyphType, FGlyphConfigurationContext Context) override;
	virtual void HandleTimelineEvent(const FGlyphTimelineEvent& Event) override;
	//普攻为按住引导：松开按键立即结束
	virtual void OnSlotInputReleased(EGlyphType SlotType) override;

	//同目标第 1/2/3/4 道激光的衰减率（0 = 不衰减；后续道按上一道累积乘 (1 − 衰减率)）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Soak")
	TArray<float> BeamDecayRates;

	//L3 溢出护盾：持续时间（秒）与上限（最大生命比例）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Soak")
	float ShieldDuration = 3.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Soak")
	float ShieldCapPercent = 0.15f;

	//分级结构参数（索引 0/1/2 = L1/L2/L3）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Soak")
	TArray<FSoakLevelParams> LevelParams;

private:
	void DoLaserTick();
	void DoHeal();
	void DoCleanse();
};
