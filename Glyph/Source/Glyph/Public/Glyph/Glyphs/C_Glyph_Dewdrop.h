// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Glyph/C_GlyphBase.h"
#include "C_Glyph_Dewdrop.generated.h"

class AC_GlyphProjectile;

//露珠分级结构参数（§5.3.3）
USTRUCT(BlueprintType)
struct FDewdropLevelParams
{
	GENERATED_BODY()

	//技能：环绕水球数量（1 / 2 / 3）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Dewdrop")
	int32 OrbCount = 1;

	//技能：L3 连段（环绕期间再次施放 → 合体巨型水球）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Dewdrop")
	bool bCanMerge = false;

	//变位：附加蓄力段数（1 / 1 / 2）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Dewdrop")
	int32 VariantStageCount = 1;

	//变位：第 1 段蓄力倍率
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Dewdrop")
	float VariantStage1DamageRate = 1.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Dewdrop")
	float VariantStage1CollisionSizeRate = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Dewdrop")
	float VariantStage1SizeRate = 1.f;

	//变位：第 2 段蓄力倍率（仅 L3）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Dewdrop")
	float VariantStage2DamageRate = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Dewdrop")
	float VariantStage2SizeRate = 1.f;

	//变位：蓄满击退距离（仅 L3）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Dewdrop")
	float VariantKnockback = 0.f;
};

/**
 * 12 枚 · 露珠（水）：
 * - 普攻：蓄力水球（蓄满耗时 1.2/0.9/0.6s，伤害 10→20 线性，体积 ×1.0→1.5；10m/s、8m）
 * - 技能：环绕水球 1/2/3 颗 ×10/6/5（半径 1.5m、2s/圈、持续 2/2.5/3s、命中消耗）；
 *         L3 连段：环绕期间再次施放 → 剩余水球合体为巨型水球（5×剩余 ≤15、12m/s、10m、击退、无穿透）
 * - 位移：隐身 2/2.5/3s（攻击或受击解除；L3 解隐攻击 ×1.5）
 * - 变位：附加蓄力段（+50/60/75%；L2 范围扩大 1.25；L3 两段 + 第二段击退 300）
 */
UCLASS()
class GLYPH_API UC_Glyph_Dewdrop : public UC_GlyphBase
{
	GENERATED_BODY()

public:
	UC_Glyph_Dewdrop();

	virtual void ActivateGlyph() override;
	virtual FGlyphConfigurationContext PreProcessContext_Implementation(EGlyphType BaseGlyphType, FGlyphConfigurationContext Context) override;
	virtual void HandleTimelineEvent(const FGlyphTimelineEvent& Event) override;
	virtual void ExecuteComboStage(int32 StageIndex) override;

	//环绕参数：半径 1.5m、2s/圈（180°/s）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Dewdrop")
	float OrbitRadius = 150.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Dewdrop")
	float OrbitAngleSpeed = 180.f;

	//L3 合体巨型水球：12m/s、10m、体积 1.5、击退（cm）、无穿透；伤害 = SpawnActorContext.Damage × 剩余颗数（≤ 3 颗）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Dewdrop")
	float MergeSpeed = 1200.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Dewdrop")
	float MergeRange = 1000.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Dewdrop")
	float MergeSize = 1.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Dewdrop")
	float MergeKnockback = 200.f;

	//合体段收尾时长（秒）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Dewdrop")
	float MergeActionTime = 0.5f;

	//变位附加蓄力段：每段蓄力时长（秒；§8-9 建议 1.0s/段）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Dewdrop")
	float VariantStageChargeTime = 1.f;

	//变位 L2：范围扩大倍率（§8-9 建议 1.25）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Dewdrop")
	float VariantRangeExpandRate = 1.25f;

	//分级结构参数（索引 0/1/2 = L1/L2/L3）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Dewdrop")
	TArray<FDewdropLevelParams> LevelParams;

private:
	void DoFire();
	void DoSpawnOrbiters();
	void DoStealth();
	void DoMerge();

	//类内记录存活环绕物（合体时消耗）
	TArray<TWeakObjectPtr<AC_GlyphProjectile>> ActiveOrbiters;
};
