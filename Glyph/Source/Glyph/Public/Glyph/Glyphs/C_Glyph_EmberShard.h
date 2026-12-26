// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Glyph/C_GlyphBase.h"
#include "C_Glyph_EmberShard.generated.h"

//技能粉尘布置
UENUM(BlueprintType)
enum class EEmberDustPattern : uint8
{
	ForwardCluster, //前方 2m 一簇（3 颗横向排列）
	Ring45,         //周身 2m 环 4 颗（45° 起每 90°）
	Ring0           //周身 2m 环 5 颗（每 72°）
};

//燃屑分级结构参数（§5.3.2）
USTRUCT(BlueprintType)
struct FEmberShardLevelParams
{
	GENERATED_BODY()

	//技能：粉尘数量（3 / 4 / 5）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|EmberShard")
	int32 DustCount = 3;

	//技能：粉尘布置
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|EmberShard")
	EEmberDustPattern DustPattern = EEmberDustPattern::ForwardCluster;

	//变位：攻击命中 / 位移轨迹每次生成的粉尘数量（1 / 1 / 2）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|EmberShard")
	int32 VariantDustCount = 1;
};

/**
 * 12 枚 · 燃屑（火）：
 * - 普攻：前方拳击 8 → 2×5 → 3×4
 * - 技能：粉尘场 前方 3 颗 → 周身 4 颗 → 周身 5 颗 + 近身炸气（2m/5 点）
 * - 位移：向前翻滚 2/3/4m（无伤害）
 * - 变位：攻击命中 / 位移轨迹生成粉尘（1/1/2 颗）
 * 粉尘（AC_GlyphDust）：1m 球形判定、3s；小爆炸 2 点；火属性攻击激发大爆炸 5 点 + 击退；球相交自然连锁。
 */
UCLASS()
class GLYPH_API UC_Glyph_EmberShard : public UC_GlyphBase
{
	GENERATED_BODY()

public:
	UC_Glyph_EmberShard();

	virtual void HandleTimelineEvent(const FGlyphTimelineEvent& Event) override;
	virtual void BaseEventReceived_Implementation(EBaseEventType EventType, const FGlyphEventContext& Context) override;

	//技能 L1 前方粉尘簇：距离 2m、3 颗横向间隔（cm）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|EmberShard")
	float ForwardClusterDistance = 200.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|EmberShard")
	float ClusterSpacing = 80.f;

	//技能 L2/L3 周身粉尘环半径（cm）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|EmberShard")
	float RingRadius = 200.f;

	//粉尘参数：半径 1m、持续 3s、小爆 2、大爆 5、击退距离（cm）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|EmberShard")
	float DustRadius = 100.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|EmberShard")
	float DustDuration = 3.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|EmberShard")
	float DustSmallDamage = 2.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|EmberShard")
	float DustBigDamage = 5.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|EmberShard")
	float DustKnockback = 200.f;

	//翻滚耗时（秒）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|EmberShard")
	float RollDuration = 0.35f;

	//变位两颗粉尘时的横向错位（cm）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|EmberShard")
	float VariantDustSpacing = 60.f;

	//变位沿轨迹生成的粉尘半径（cm；比技能粉尘小）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|EmberShard")
	float VariantDustRadius = 45.f;

	//分级结构参数（索引 0/1/2 = L1/L2/L3）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|EmberShard")
	TArray<FEmberShardLevelParams> LevelParams;

private:
	void DoAttackHit();
	void DoSpawnDust();
	void DoBlast();
	void DoRoll();
	void SpawnDustAt(const FVector& Location, float Radius = -1.f);
};
