// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Glyph/C_GlyphBase.h"
#include "C_Glyph_Echo.generated.h"

//回音分级结构参数（§5.3.11）
USTRUCT(BlueprintType)
struct FEchoLevelParams
{
	GENERATED_BODY()

	//技能：弹射次数（1 / 2 / 3）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Echo")
	int32 BounceCount = 1;

	//技能：弹射伤害（5 / 3 / 3）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Echo")
	float BounceDamage = 5.f;

	//技能 L3：每次弹射在命中点追加范围伤害（半径 2m，剩余次数 × 弹射伤害）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Echo")
	bool bBounceArea = false;

	//位移：前方击退距离（1 / 1.5 / 2m）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Echo")
	float KnockbackDistance = 100.f;

	//变位：音刃伤害比例（0.35 / 0.40 / 0.50）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Echo")
	float VariantDamageRatio = 0.35f;
};

/**
 * 12 枚 · 回音（气）：
 * - 普攻：回旋风刃（速度 12/14/16m/s、射程 6/8/10m、大小 ×1.0/1.3/1.6、单次 5/6/7；去/返程各命中 1 次）
 * - 技能：音波 10/12/15（10m、16m/s），弹射 1/2/3 次（4m、弹射伤害 5/3/3）；L3 每次弹射追加范围伤害；
 *         无弹射目标 / 飞到射程上限 → 原地音爆（半径 2m，剩余次数 × 弹射伤害）
 * - 位移：前方 2m 击退 1/1.5/2m（无伤害）+ 向后飞 3/4/5m
 * - 变位：命中 → 对 4m 内最近的其他敌人生成直线弹射音刃（本次伤害 × 35/40/50%，只命中 1 次、不再弹射）
 */
UCLASS()
class GLYPH_API UC_Glyph_Echo : public UC_GlyphBase
{
	GENERATED_BODY()

public:
	UC_Glyph_Echo();

	virtual void HandleTimelineEvent(const FGlyphTimelineEvent& Event) override;
	virtual void BaseEventReceived_Implementation(EBaseEventType EventType, const FGlyphEventContext& Context) override;

	//音爆范围（半径 2m）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Echo")
	float BoomRadius = 200.f;

	//弹射范围（6m；同时作为弹射音波的射程）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Echo")
	float BounceRange = 600.f;

	//弹射音波起点沿方向偏移（避免立即再次命中上一目标，cm）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Echo")
	float BounceSpawnOffset = 120.f;

	//后飞耗时（秒）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Echo")
	float BackflyDuration = 0.25f;

	//变位音刃：弹射范围 6m、速度与大小（伤害比例见 LevelParams.VariantDamageRatio）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Echo")
	float VariantBounceRange = 600.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Echo")
	float VariantBladeSpeed = 1600.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Echo")
	float VariantBladeSize = 0.8f;

	//分级结构参数（索引 0/1/2 = L1/L2/L3）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Echo")
	TArray<FEchoLevelParams> LevelParams;

private:
	void DoThrow();
	void DoWave();
	void DoBlast();
	void DoBackfly();
	void SpawnWave(const FVector& Origin, const FVector& Direction, float Range, float Damage, int32 RemainingBounces);
	void HandleWaveHit(AActor* HitActor, const FVector& HitLocation, int32 RemainingBounces);
	void HandleWaveExpired(const FVector& ExpireLocation, int32 RemainingBounces);
	EGlyphAttribute GetWaveAttribute() const;
};
