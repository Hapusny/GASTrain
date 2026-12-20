// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Glyph/C_GlyphBase.h"
#include "C_Glyph_BeaconFire.generated.h"

//连烽分级结构参数（§5.3.12）
USTRUCT(BlueprintType)
struct FBeaconFireLevelParams
{
	GENERATED_BODY()

	//普攻：子弹数（1 / 1 / 2 双枪左右各 1 发）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|BeaconFire")
	int32 AttackBulletCount = 1;

	//技能 L3：每次扇形 3 发
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|BeaconFire")
	bool bSkillFan = false;

	//位移：后跃后朝前射击发数（2 / 3 / 4）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|BeaconFire")
	int32 LeapBulletCount = 2;

	//变位：命中叠加烽火层数（1 / 2 / 3）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|BeaconFire")
	int32 VariantStacks = 1;
};

/**
 * 12 枚 · 连烽（火）：
 * - 普攻：手枪 8（12m、20m/s）→ L3 双枪左右各 1 发（各 4）
 * - 技能：机枪 2s（L1/L2 每 0.25/0.2s 一发、单发 2；L3 每 0.5s 扇形 3 发）→ 命中各 +1 层
 * - 位移：后跃 3m + 朝前 2/3/4 发（单发 5/4/4、8m、20m/s）
 * - 烽火（自身状态，存于刻印实例）：上限 5、5s 过期（每次获得刷新）；每层 +1；达 5 扣 5（溢出保留）
 *   → 全图最近敌人发射追踪导弹（10 点、15m/s、单体、火属性）
 * - 变位：命中叠层 1/2/3
 */
UCLASS()
class GLYPH_API UC_Glyph_BeaconFire : public UC_GlyphBase
{
	GENERATED_BODY()

public:
	UC_Glyph_BeaconFire();

	virtual void HandleTimelineEvent(const FGlyphTimelineEvent& Event) override;
	virtual void BaseEventReceived_Implementation(EBaseEventType EventType, const FGlyphEventContext& Context) override;

	//烽火层数：上限 5、5s 过期（每次获得刷新）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|BeaconFire")
	int32 MaxBeaconStacks = 5;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|BeaconFire")
	float BeaconStackDuration = 5.f;

	//追踪导弹：全图索敌、10 点、15m/s、单体、火属性
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|BeaconFire")
	float MissileDamage = 10.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|BeaconFire")
	float MissileSpeed = 1500.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|BeaconFire")
	float MissileSearchRadius = 100000.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|BeaconFire")
	float MissileMaxDuration = 6.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|BeaconFire")
	float MissileSize = 0.8f;

	//L3 双枪左右偏移（cm）与技能 L3 扇形每发间隔角度（度）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|BeaconFire")
	float DoubleGunSpread = 30.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|BeaconFire")
	float SkillFanAngle = 15.f;

	//后跃耗时（秒）与后跃后射击的扇形每发间隔角度（度）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|BeaconFire")
	float LeapDuration = 0.3f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|BeaconFire")
	float LeapFanStepDeg = 10.f;

	//分级结构参数（索引 0/1/2 = L1/L2/L3）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|BeaconFire")
	TArray<FBeaconFireLevelParams> LevelParams;

	//当前烽火层数（懒过期；供 UI / 调试读取）
	UFUNCTION(BlueprintPure, Category = "C|Glyph|BeaconFire")
	int32 GetBeaconStacks() const;

	//叠加烽火层数（每次获得刷新 5s 过期）；达 5 扣 5（溢出保留）并发射追踪导弹
	void AddBeaconStack(int32 Count);

private:
	void DoAttackFire();
	void DoSkillShot();
	void DoLeap();
	void DoLeapFire();
	void FireBeaconMissile();
	FGlyphProjectileParams MakeBulletParams(const FGlyphSpawnActorContext& SpawnConfig) const;

	int32 BeaconStacks = 0;
	double BeaconStackExpireTime = 0.0;
};
