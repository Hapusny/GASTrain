// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Glyph/C_GlyphBase.h"
#include "C_Glyph_Zephyr.generated.h"

//轻风分级结构参数（§5.3.5）
USTRUCT(BlueprintType)
struct FZephyrLevelParams
{
	GENERATED_BODY()

	//普攻：每次投掷的飞镖枚数（L1 1 枚 / L2 每次连射 1 枚 / L3 扇形 3 枚）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Zephyr")
	int32 DartCount = 1;

	//普攻：追踪最近敌人（L3）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Zephyr")
	bool bHoming = false;

	//技能：牵引速度（cm/s；中/强 = 300/500）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Zephyr")
	float PullSpeed = 300.f;

	//技能：结束时爆散（L3：15 点伤害 + 击飞）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Zephyr")
	bool bExplodeOnEnd = false;

	//技能：风场圆心距施法者的前方距离（cm；半径取 CollisionSize.X）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Zephyr")
	float FieldCenterDistance = 400.f;

	//变位：位于变位槽期间移速加成（1.10 / 1.12 / 1.15；槽位效果，不随执行结束移除）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Zephyr")
	float VariantMoveSpeedRate = 1.10f;

	//变位：动作速度（本位时间轴播放速率 1.10 / 1.12 / 1.15；执行期配置修正）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Zephyr")
	float VariantActionSpeedRate = 1.10f;
};

/**
 * 12 枚 · 轻风（气）：
 * - 普攻：飞镖 1×10 → 2×6 快速连射 → 3×5 扇形追踪
 * - 技能：吸引风场（前方 4/5/6m，2/2.5/3s，牵引中/强/强；L3 结束爆散 15 + 击飞）
 * - 位移：向前腾跃 4/5/6m
 * - 变位：动作速度 +10/12/15%（本位时间轴播放速率）+ 位于变位槽期间移速 +10/12/15%（槽位效果）
 */
UCLASS()
class GLYPH_API UC_Glyph_Zephyr : public UC_GlyphBase
{
	GENERATED_BODY()

public:
	UC_Glyph_Zephyr();

	virtual FGlyphConfigurationContext PreProcessContext_Implementation(EGlyphType BaseGlyphType, FGlyphConfigurationContext Context) override;
	virtual void HandleTimelineEvent(const FGlyphTimelineEvent& Event) override;

	//槽位效果：位于任意变位槽时给持有者挂常驻移速加成，移出时移除
	virtual void ApplySlotEffect(EGlyphType SlotType, AC_BaseCharacter* OwnerCharacter) override;
	virtual void RemoveSlotEffect(EGlyphType SlotType, AC_BaseCharacter* OwnerCharacter) override;

	//L3 扇形每发间隔角度（度；±角度/2 对称展开）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Zephyr")
	float FanAngleDeg = 15.f;

	//腾跃耗时（秒）与 Z 轴抛物线高度（cm）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Zephyr")
	float LeapDuration = 0.35f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Zephyr")
	float LeapArcHeight = 200.f;

	//风场结束爆散击飞（L3：水平击退距离 + 垂直抛物线高度，cm）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Zephyr")
	float ExplodeKnockback = 200.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Zephyr")
	float ExplodeLaunchZ = 150.f;

	//分级结构参数（索引 0/1/2 = L1/L2/L3）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Zephyr")
	TArray<FZephyrLevelParams> LevelParams;

private:
	void DoThrow();
	void DoField();
	void DoLeap();
};
