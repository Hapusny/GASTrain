// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Glyph/C_GlyphSpawnActor.h"
#include "Glyph/C_GlyphBase.h"
#include "C_GlyphDust.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

//粉尘参数（燃屑；含 TFunction 无、纯 C++ 结构）
struct FGlyphDustParams
{
	FVector Location = FVector::ZeroVector;
	float Radius = 100.f;                                       //判定球 / 爆炸半径（cm，默认 1m）
	float Duration = 3.f;                                       //持续（秒）
	float SmallDamage = 2.f;                                    //自然消失小爆炸伤害
	float BigDamage = 5.f;                                      //被火属性攻击激发的大爆炸伤害
	float Knockback = 200.f;                                    //大爆炸击退距离（cm）
	TSubclassOf<UGameplayEffect> DamageEffect;                  //为空时回退施法刻印的 DefaultDamageEffect
};

/**
 * 12 枚：粉尘（燃屑）——带 1m 球形判定框（QueryOnly、不阻挡移动 / 位移 Sweep）的可受击生成体。
 * 自然消失：小爆炸 2 点；火属性攻击判定命中粉尘球（ApplyDamageToTarget 粉尘分支）→ 大爆炸 5 点 + 击退；
 * 爆炸同为火属性范围伤害，与周围粉尘球按球相交（中心距 ≤ 2m）自然连锁；bTriggered 防重入。
 * 爆炸参数与归属在 InitDust 时自存，不依赖 Glyph 弱引用存活。
 */
UCLASS()
class GLYPH_API AC_GlyphDust : public AC_GlyphSpawnActor
{
	GENERATED_BODY()

public:
	AC_GlyphDust();

	virtual void Tick(float DeltaSeconds) override;

	//由 UC_GlyphBase::SpawnDust 初始化（SpawnActorDeferred 期间调用）
	void InitDust(const FGlyphDustParams& InParams, UC_GlyphBase* InOwnerGlyph, AC_BaseCharacter* InCaster, TSubclassOf<UGameplayEffect> FallbackDamageEffect);

	//火属性攻击命中粉尘球：大爆炸 + 击退（先置 bTriggered 再结算，递归自然终止）
	void TriggerExplosion();

	UFUNCTION(BlueprintPure, Category = "C|Dust")
	float GetDustRadius() const { return Params.Radius; }

	UFUNCTION(BlueprintPure, Category = "C|Dust")
	bool IsTriggered() const { return bTriggered; }

	//灰盒美术（§8.1 D4）：生成物瞬时表现钩子（"Explode" 大爆炸 / "SmallExplode" 自然消失小爆炸）
	//灰盒美术（C++ 实现）：默认实现播 C++ 表现（Burst + HitSpark），BP 子类仍可覆盖
	UFUNCTION(BlueprintNativeEvent, Category = "C|Dust")
	void BP_OnVisualEvent(FName EventName);

private:
	//灰盒美术（C++ 实现）：默认灰盒外观（火色半透明球 + 中心自发光核，呼吸 ~1s）
	void ApplyDefaultVisual();

	//自然消失：小爆炸（同为火属性，同样会连锁）
	void TriggerSmallExplosion();
	void Explode(float InDamage, float Knockback);
	void CollectHostilesInExplosion(TArray<AC_BaseCharacter*>& OutHostiles) const;
	void ApplyFallbackDamage(AC_BaseCharacter* Hostile, float InDamage);

	FGlyphDustParams Params;
	TWeakObjectPtr<UC_GlyphBase> OwnerGlyph;
	TWeakObjectPtr<AC_BaseCharacter> OwnerCharacter;
	float Age = 0.f;
	bool bTriggered = false;

	UPROPERTY()
	TObjectPtr<USphereComponent> DustSphere;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	//灰盒美术（C++ 实现）：中心自发光核 + 元素色 MID
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> CoreMeshComponent;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> BodyMID;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> CoreMID;
};
