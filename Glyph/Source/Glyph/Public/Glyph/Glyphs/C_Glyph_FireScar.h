// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Glyph/C_GlyphBase.h"
#include "C_Glyph_FireScar.generated.h"

class UGameplayEffect;

//火痕分级结构参数（§5.3.1）
USTRUCT(BlueprintType)
struct FFireScarLevelParams
{
	GENERATED_BODY()

	//普攻：周身球判定（否则前方盒判定）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|FireScar")
	bool bRadialAttack = false;

	//技能：十字剑气判定（否则球形）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|FireScar")
	bool bCrossProjectile = false;

	//位移：沿突刺路径生成剑痕场
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|FireScar")
	bool bTrailField = false;
};

/**
 * 12 枚 · 火痕（火）：
 * - 普攻：前方斩 10 → 2 连 ×6 → 周身斩 15
 * - 技能：劈砍 + 剑气 10 → 十字剑气 12 → 3 段横斩 ×5（3 道剑气）
 * - 位移：突刺 2m/10 → 3m/12 → 4m/15 + 剑痕场（L3）
 * - 变位：命中挂灼烧 DOT（1/2/4 层 × 2 点/秒 × 3s）
 */
UCLASS()
class GLYPH_API UC_Glyph_FireScar : public UC_GlyphBase
{
	GENERATED_BODY()

public:
	UC_Glyph_FireScar();

	virtual void HandleTimelineEvent(const FGlyphTimelineEvent& Event) override;
	virtual void BaseEventReceived_Implementation(EBaseEventType EventType, const FGlyphEventContext& Context) override;

	//变位：命中挂灼烧层数（按变位等级 1/2/4）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|FireScar")
	TArray<int32> VariantFireDOTStacks;

	//灼烧 DOT GE（默认 GE_FireDOT）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Glyph|FireScar")
	TSubclassOf<UGameplayEffect> FireDOTEffect;

	//每层灼烧伤害（点/秒）与持续时间（秒）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|FireScar")
	float FireDOTDamagePerStack = 2.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|FireScar")
	float FireDOTDuration = 3.f;

	//突刺耗时（秒）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|FireScar")
	float ThrustDuration = 0.25f;

	//位移 L3 剑痕场（宽 1.5m、每秒 3 次、每次 2 点；持续取 EffectTime）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|FireScar")
	float TrailFieldWidth = 150.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|FireScar")
	float TrailFieldTickInterval = 0.3333f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|FireScar")
	float TrailFieldDamagePerTick = 2.f;

	//分级结构参数（索引 0/1/2 = L1/L2/L3）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|FireScar")
	TArray<FFireScarLevelParams> LevelParams;

private:
	void DoAttackHit();
	void DoSkillStrike();
	void DoThrust();
};
