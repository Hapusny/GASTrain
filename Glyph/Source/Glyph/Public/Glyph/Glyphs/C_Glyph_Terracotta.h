// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Glyph/C_GlyphBase.h"
#include "C_Glyph_Terracotta.generated.h"

//陶俑分级结构参数（§5.3.9）
USTRUCT(BlueprintType)
struct FTerracottaLevelParams
{
	GENERATED_BODY()

	//普攻：冲撞泥偶索敌范围（4 / 5 / 6m）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Terracotta")
	float ChargeSearchRadius = 400.f;

	//普攻 L3：首次撞击分裂数（2 只小撞击，各 SplitDamage 点，索敌 SplitSearchRadius）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Terracotta")
	int32 SplitCount = 0;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Terracotta")
	float SplitDamage = 3.f;

	//技能：投石泥偶手臂数（1 / 2 / 3）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Terracotta")
	int32 Arms = 1;

	//位移：嘲讽泥偶生命（20 / 30 / 40）与 L3 被摧毁爆炸
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Terracotta")
	float TauntMaxHealth = 20.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Terracotta")
	bool bTauntExplode = false;

	//---- 变位低配数值（按变位等级）----
	//变位·冲撞：伤害 4/5/6、索敌 4/5/5m、L3 分裂 2 只
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Terracotta")
	float VariantChargeDamage = 4.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Terracotta")
	float VariantChargeSearchRadius = 400.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Terracotta")
	int32 VariantChargeSplitCount = 0;

	//变位·投石：手臂 1/2/3、单发 4/3/3
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Terracotta")
	int32 VariantTurretArms = 1;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Terracotta")
	float VariantTurretDamage = 4.f;

	//变位·嘲讽：生命 10/15/20、持续 2/3/4s
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Terracotta")
	float VariantTauntHealth = 10.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Terracotta")
	float VariantTauntDuration = 2.f;

	//变位·嘲讽 L3：被毁爆炸
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Glyph|Terracotta")
	bool bVariantTauntExplode = false;
};

/**
 * 12 枚 · 陶俑（土）：
 * - 普攻：掷撞击泥偶（前方 6m，索敌 4/5/6m，冲撞 12m/s，伤害 10/12/9，无目标 2s 消失；L3 首次撞击分裂 2×3）
 * - 技能：投石泥偶（身旁 1m，4s，手臂 1/2/3，每 2s 齐射一轮：每臂 1 枚 14m/s、10m、单发 10/6/5，10m 索敌）
 * - 位移：原点嘲讽泥偶（生命 20/30/40、3/4/5s、嘲讽 4m；L3 被毁爆炸 2m/5 点）+ 后翻 2/3/4m
 * - 变位：施放本位时 OnCast 按本位槽召唤对应泥偶（低配数值，按变位自身等级）
 */
UCLASS()
class GLYPH_API UC_Glyph_Terracotta : public UC_GlyphBase
{
	GENERATED_BODY()

public:
	UC_Glyph_Terracotta();

	virtual void ActivateGlyph() override;
	virtual void HandleTimelineEvent(const FGlyphTimelineEvent& Event) override;
	virtual void BaseEventReceived_Implementation(EBaseEventType EventType, const FGlyphEventContext& Context) override;

	//体型缩放（按等级 小 / 中 / 大；本位与变位同表）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Terracotta")
	TArray<float> BodyScales;

	//普攻：投掷距离 6m、冲撞速度 12m/s、待机消失 2s、泥偶生命
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Terracotta")
	float ChargeThrowDistance = 600.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Terracotta")
	float ChargeSpeed = 1200.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Terracotta")
	float ChargeIdleExpire = 2.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Terracotta")
	float ChargeMaxHealth = 10.f;

	//分裂小撞击：索敌 3m、待机 1.5s
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Terracotta")
	float SplitSearchRadius = 300.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Terracotta")
	float SplitIdleExpire = 1.5f;

	//投石泥偶：身旁 1m、齐射间隔 2s、投射物 14m/s、10m、索敌 10m、生命
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Terracotta")
	float SideOffset = 100.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Terracotta")
	float TurretVolleyInterval = 2.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Terracotta")
	float TurretProjectileSpeed = 1400.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Terracotta")
	float TurretProjectileRange = 1000.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Terracotta")
	float TurretSearchRadius = 1000.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Terracotta")
	float TurretMaxHealth = 15.f;

	//嘲讽泥偶：半径 4m、L3 被毁爆炸 2m/5 点
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Terracotta")
	float TauntRadius = 400.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Terracotta")
	float TauntExplodeRadius = 200.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Terracotta")
	float TauntExplodeDamage = 5.f;

	//后翻耗时（秒）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Terracotta")
	float FlipDuration = 0.3f;

	//变位共享数值：分裂小撞击伤害 1、嘲讽半径 3m、L3 被毁爆炸伤害 3
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Terracotta")
	float VariantChargeSplitDamage = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Terracotta")
	float VariantTauntRadius = 300.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Terracotta")
	float VariantTauntExplodeDamage = 3.f;

	//分级结构参数（索引 0/1/2 = L1/L2/L3）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph|Terracotta")
	TArray<FTerracottaLevelParams> LevelParams;

private:
	void DoSpawn();
	void DoFlip();
	void SpawnVariantSummon(EGlyphType BaseSlot, const FGlyphEventContext& Context);

	//位移槽：施法起点（后翻结束后在此处生成嘲讽泥偶，不卡玩家）
	FVector MoveStartLocation = FVector::ZeroVector;
};
