// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Enemy/C_EnemyBase.h"
#include "Glyph/C_GlyphBase.h"
#include "Map/C_GameFlow.h"
#include "C_GlyphMonsterCharacter.generated.h"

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

	//普攻本位、技能本位、位移本位、普攻变位、技能变位、位移变位分别对应6个等级解锁的槽位
	UFUNCTION(BlueprintCallable, Category = "C|Enemy|Glyph")
	void GiveGlyph(int32 Level, TMap<TSubclassOf<UC_GlyphBase>, float>GlyphPool);

	//D1-4：按显式槽位/等级入库，最后一次 BP_BeginInit；GiveGlyph 与 Boss 生成共用
	UFUNCTION(BlueprintCallable, Category = "C|Enemy|Glyph")
	void GiveGlyphAtSlots(const TArray<FGlyphSlotAssignment>& Assignments);

	//D1-4：记录 Boss 体型后按槽位方案填刻印；BP_BeginInit 可读取 BossSize
	UFUNCTION(BlueprintCallable, Category = "C|Enemy|Boss")
	void ApplyBossConfiguration(EBossSize InSize, const TArray<FGlyphSlotAssignment>& Assignments);

	//D1-4：体型，供 BP/HUD 读取；外观缩放在 D3 接入
	UPROPERTY(BlueprintReadOnly, Category = "C|Enemy|Boss")
	EBossSize BossSize = EBossSize::Small;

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
};
