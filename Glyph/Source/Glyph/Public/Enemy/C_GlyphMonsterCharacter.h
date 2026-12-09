// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Enemy/C_EnemyBase.h"
#include "Glyph/C_GlyphBase.h"
#include "Map/C_GameFlow.h"
#include "C_GlyphMonsterCharacter.generated.h"

class UGameplayEffect;
class UPointLightComponent;

/**
 * D1-4：按槽位填充刻印的分配项；用于 Boss 按体型生成的槽位方案。
 */
USTRUCT(BlueprintType)
struct FGlyphSlotAssignment
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Enemy|Glyph")
	TSubclassOf<UC_GlyphBase> GlyphClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Enemy|Glyph")
	EGlyphType SlotType = EGlyphType::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Enemy|Glyph")
	int32 Level = 1;

	//D3：Boss 刻印词条；玩家掉落/图鉴/HUD 共用同一词条结构
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Enemy|Glyph")
	TArray<FGlyphAffix> Affixes;
};

/**
 * D1-1：刻印怪，持有刻印库容与三槽能力；后续 Boss 也使用本类。
 */
UCLASS()
class GLYPH_API AC_GlyphMonsterCharacter : public AC_EnemyBase
{
	GENERATED_BODY()

public:
	AC_GlyphMonsterCharacter();

	//D3：AI 槽位门槛；Heal 技能在生命 >= 阈值时不施放，改为短重试冷却
	virtual bool CanActivateGlyphSlot(EGlyphType SlotType, const UC_GlyphBase* BaseGlyph) override;

	//D3：Boss 颜色表现；由 GameMode 按主导信息素写入
	UFUNCTION(BlueprintCallable, Category = "C|Enemy|Boss")
	void SetBossVisualTint(const FLinearColor& Color);

	//普攻本位、技能本位、位移本位、普攻变位、技能变位、位移变位分别对应6个等级解锁的槽位
	UFUNCTION(BlueprintCallable, Category = "C|Enemy|Glyph")
	void GiveGlyph(int32 Level, TMap<TSubclassOf<UC_GlyphBase>, float>GlyphPool);

	//D1-4：按显式槽位/等级入库，最后一次 BP_BeginInit；GiveGlyph 与 Boss 生成共用
	UFUNCTION(BlueprintCallable, Category = "C|Enemy|Glyph")
	void GiveGlyphAtSlots(const TArray<FGlyphSlotAssignment>& Assignments);

	//D1-4：记录 Boss 体型后按槽位方案填刻印；BP_BeginInit 可读取 BossSize
	UFUNCTION(BlueprintCallable, Category = "C|Enemy|Boss")
	void ApplyBossConfiguration(EBossSize InSize, const TArray<FGlyphSlotAssignment>& Assignments);

	//D1-4：体型，供 BP/HUD 读取；D3 起同时驱动 Actor 缩放
	UPROPERTY(BlueprintReadOnly, Category = "C|Enemy|Boss")
	EBossSize BossSize = EBossSize::Small;

	//D3：AI Heal 生命阈值（生命 < 阈值才允许施放）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|AI")
	float HealHealthThreshold = 0.5f;

	//D3：Heal 被门槛拒绝时的短重试冷却，避免行为树每帧重试
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|AI")
	float HealGateRetryCooldown = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|AI")
	TSubclassOf<UGameplayEffect> SkillGateCooldownEffect;

	//D3：Boss 颜色光；普通刻印怪保持关闭
	UPROPERTY(VisibleAnywhere, Category = "C|Enemy|Boss")
	TObjectPtr<UPointLightComponent> BossAuraLight;

	UFUNCTION(BlueprintImplementableEvent, Category = "C|Enemy|Init")
	void BP_BeginInit(int32 Level);

private:
	/*
	 从权重池中一次性抽取 N 个不同的刻印（无放回）
	 GlyphPool        权重池
	 Count            需要抽取的数量
	 bAllowFallback   如果池子不够大，是否允许返回部分结果（false则返回空数组）
	 return           抽取到的刻印类数组
	 */
	static TArray<TSubclassOf<UC_GlyphBase>> GetMultipleRandomWeightedGlyphs(TMap<TSubclassOf<UC_GlyphBase>, float> Pool, int32 Count, bool bAllowFallback = true);

	//D3：Heal 门槛日志节流
	double LastHealGateLogTime = -2.0;
};
