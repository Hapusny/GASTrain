// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Glyph/C_GlyphBase.h"
#include "C_Glyph_Rift.generated.h"

//间隙分级结构参数（§5.3.6）
USTRUCT(BlueprintType)
struct FRiftLevelParams
{
	GENERATED_BODY()

	//普攻 L3：前方横扫（盒判定）而非直线突刺
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Rift")
	bool bSweepAttack = false;

	//技能 L3：每段后开强普窗口（按普攻键：瞬移回技能原点 + 前方 3m 强普，不打断技能段）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Rift")
	bool bStrongAttackWindow = false;

	//技能：每段间隔（秒；同时作为时间轴 Interval）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Rift")
	float StageInterval = 0.33f;

	//变位：无视抗性概率（0.10 / 0.12 / 0.15）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Rift")
	float VariantIgnoreResistanceChance = 0.10f;
};

/**
 * 12 枚 · 间隙（气）：
 * - 普攻：突刺 10 → 2 连 ×6 → 横扫 15
 * - 技能：3 段突刺 8/10/12，每段前进 2/3/4m（L3 每段后 0.4s 强普窗口）
 * - 位移：瞬身 2/3/4m
 * - 变位：攻击穿透障碍 + 无视抗性概率 10/12/15%
 */
UCLASS()
class GLYPH_API UC_Glyph_Rift : public UC_GlyphBase
{
	GENERATED_BODY()

public:
	UC_Glyph_Rift();

	virtual void ActivateGlyph() override;
	virtual FGlyphConfigurationContext PreProcessContext_Implementation(EGlyphType BaseGlyphType, FGlyphConfigurationContext Context) override;
	virtual void HandleTimelineEvent(const FGlyphTimelineEvent& Event) override;

	//技能分段（连段）：第二/三段由技能键在窗口内推进
	virtual void ExecuteComboStage(int32 StageIndex) override;

	//技能每段输入窗口（秒）与最后一段收尾时长（秒）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Rift")
	float SkillComboWindow = 0.9f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Rift")
	float SkillComboRecover = 0.25f;

	//技能 L3 强普：窗口时长（秒）、伤害 / 距离取 SpawnActorContext.Damage / CollisionSize.X（3m）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Rift")
	float StrongAttackWindow = 0.4f;

	//技能每段位移耗时 = 段间隔 × 该比例
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Rift")
	float StageMoveDurationScale = 0.8f;

	//分级结构参数（索引 0/1/2 = L1/L2/L3）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Rift")
	TArray<FRiftLevelParams> LevelParams;

private:
	void DoAttackHit();
	void DoSkillStage();
	void DoStrongAttack();
	void DoBlink();

	//技能原点（激活时记录；L3 强普瞬移回该点）
	FVector SkillOrigin = FVector::ZeroVector;
};
