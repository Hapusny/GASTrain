// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Glyph/C_GlyphBase.h"
#include "C_Glyph_Slab.generated.h"

//岩片分级结构参数（§5.3.8）
USTRUCT(BlueprintType)
struct FSlabLevelParams
{
	GENERATED_BODY()

	//普攻持盾：减伤比例（0.20 / 0.25 / 0.30）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Slab")
	float GuardPercent = 0.2f;

	//技能：盾反成功 L3 获得护盾
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Slab")
	bool bCounterShield = false;

	//位移：格挡成功 L3 获得护盾
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Slab")
	bool bBlockShield = false;

	//变位（位于变位槽期间的槽位效果）：移速倍率（0.90 / 0.88 / 0.85）与 L3 额外减伤比例
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Slab")
	float VariantMoveSpeedRate = 0.90f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Slab")
	float VariantDamageReduction = 0.f;

	//变位（执行期配置修正）：伤害加成比例与范围加成（cm）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Slab")
	float VariantDamageBonus = 0.10f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Slab")
	float VariantRangeBonus = 100.f;

	//变位（执行期配置修正）：动作速度（本位时间轴播放速率 0.90 / 0.88 / 0.85）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Slab")
	float VariantActionSpeedRate = 0.90f;
};

/**
 * 12 枚 · 岩片（土）：
 * - 普攻（按住 / 松开）：前摇 0.3s → 持盾减伤 20/25/30%（最长 2s）；松开或持满 → 盾击 10/12/15
 * - 技能：前摇 0.4/0.3/0.2s → 盾反窗口 1.5/2/2.5s 免伤，受击成功反击（半径 2/2.5/3m、15/18/22；L3 获护盾 20/3s）
 * - 位移：前摇 0.3/0.2/0.1s → 格挡窗口 1.5/2/2.5s 免伤（L3 成功获护盾 20/3s）
 * - 变位：动作 / 移速 −10/12/15%、伤害 +10/12/15%、范围 +1/1.5/2m，L3 额外减伤 15%
 */
UCLASS()
class GLYPH_API UC_Glyph_Slab : public UC_GlyphBase
{
	GENERATED_BODY()

public:
	UC_Glyph_Slab();

	virtual void ActivateGlyph() override;
	virtual FGlyphConfigurationContext PreProcessContext_Implementation(EGlyphType BaseGlyphType, FGlyphConfigurationContext Context) override;
	virtual void HandleTimelineEvent(const FGlyphTimelineEvent& Event) override;
	virtual void OnSlotInputReleased(EGlyphType SlotType) override;

	//槽位效果：位于任意变位槽时移速降低；L3 额外获得常驻减伤
	virtual void ApplySlotEffect(EGlyphType SlotType, AC_BaseCharacter* OwnerCharacter) override;
	virtual void RemoveSlotEffect(EGlyphType SlotType, AC_BaseCharacter* OwnerCharacter) override;

	//持盾最长时间（秒；持满自动盾击）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Slab")
	float GuardMaxDuration = 2.f;

	//松手后的盾击时间轴（Duration 0.5s、BashHit@0.15）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Slab")
	FGlyphTimeline ShieldBashTimeline;

	//盾反 / 格挡成功（L3）的护盾：20 点 / 3s
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Slab")
	float SuccessShieldAmount = 20.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Slab")
	float SuccessShieldDuration = 3.f;

	//分级结构参数（索引 0/1/2 = L1/L2/L3）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Slab")
	TArray<FSlabLevelParams> LevelParams;

private:
	void DoGuardStart();
	void DoShieldBash();
	void DoCounterStart();
	void DoBlockStart();
	void ClearGuard();

	bool bBashTriggered = false;
	bool bCounterSucceeded = false;
	bool bBlockSucceeded = false;
};
