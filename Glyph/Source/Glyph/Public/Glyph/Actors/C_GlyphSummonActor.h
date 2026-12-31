// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Character/C_BaseCharacter.h"
#include "Glyph/C_GlyphBase.h"
#include "C_GlyphSummonActor.generated.h"

class UAbilitySystemComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

//召唤模式（陶俑）
UENUM(BlueprintType)
enum class EGlyphSummonMode : uint8
{
	Charge,   //冲撞：在 TargetSearchRadius 内索敌后冲撞，命中结算一次；无目标 IdleExpire 后消失
	Turret,   //投石：静止，每 VolleyInterval 齐射 Arms 发投射物
	Taunt     //嘲讽：静止，持续时间内对 TauntRadius 内敌人施加嘲讽；被摧毁可爆炸
};

//召唤物参数（陶俑；纯 C++ 结构）
struct FGlyphSummonParams
{
	EGlyphSummonMode Mode = EGlyphSummonMode::Charge;
	FVector Location = FVector::ZeroVector;
	FVector Forward = FVector::ForwardVector;
	float TargetSearchRadius = 400.f;
	float Damage = 10.f;
	float ChargeSpeed = 1200.f;      //12m/s
	float IdleExpire = 2.f;          //Charge 无目标消失
	float Duration = 4.f;            //Turret / Taunt 持续
	int32 Arms = 1;                  //Turret 手臂数
	float VolleyInterval = 2.f;
	float ProjectileSpeed = 1400.f;  //14m/s
	float ProjectileRange = 1000.f;  //10m
	float MaxHealth = 20.f;
	float TauntRadius = 400.f;
	float ExplodeOnDeathRadius = 0.f;
	float ExplodeOnDeathDamage = 0.f;
	int32 SplitCount = 0;            //Charge 首次撞击分裂数
	float SplitDamage = 0.f;
	float SplitSearchRadius = 300.f;
	float SplitIdleExpire = 1.5f;
	float BodyScale = 1.f;           //体型缩放（陶俑按等级 小 0.6 / 中 0.8 / 大 1.0）
	EGlyphAttribute Attribute = EGlyphAttribute::Soil;
	TSubclassOf<UGameplayEffect> DamageEffect;
};

/**
 * 12 枚：召唤物（陶俑）——继承 AC_BaseCharacter，自带 ASC / AttributeSet（可受击、有生命）：
 * Charge（冲撞）/ Turret（投石）/ Taunt（嘲讽）；被毁爆炸、首次撞击分裂。
 * 阵营继承施法者（TeamId），因此不被己方技能误伤；被嘲讽（Taunted）的敌人以嘲讽泥偶为目标（AC_EnemyBase::FindAttackTarget）。
 */
UCLASS()
class GLYPH_API AC_GlyphSummonActor : public AC_BaseCharacter
{
	GENERATED_BODY()

public:
	AC_GlyphSummonActor();

	virtual void BeginPlay() override;

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual UAttributeSet* GetAttributeSet() const override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void HandleDeath(const FGlyphKillSource& KillSource) override;

	//由 UC_GlyphBase::SpawnSummon 初始化（SpawnActorDeferred 期间调用）
	void InitSummon(const FGlyphSummonParams& InParams, UC_GlyphBase* InOwnerGlyph, AC_BaseCharacter* InCaster, TSubclassOf<UGameplayEffect> FallbackDamageEffect);

	UPROPERTY(BlueprintReadOnly, Category = "C|Summon")
	EGlyphSummonMode SummonMode = EGlyphSummonMode::Charge;

	//灰盒美术（§8.1）：召唤参数只读访问器（外观 BP 用）
	UFUNCTION(BlueprintPure, Category = "C|Summon")
	int32 GetSummonArms() const { return FMath::Max(1, Params.Arms); }

	UFUNCTION(BlueprintPure, Category = "C|Summon")
	float GetTauntRadius() const { return Params.TauntRadius; }

	UFUNCTION(BlueprintPure, Category = "C|Summon")
	float GetSummonMaxHealth() const { return Params.MaxHealth; }

	//灰盒美术（§8.1 D4）：生成物瞬时表现钩子（"Fire" 齐射 / "Hit" 冲撞命中 / "Explode" 被毁爆炸 / "Expire" 消失）
	//灰盒美术（C++ 实现）：默认实现播 C++ 表现，BP 子类仍可覆盖
	UFUNCTION(BlueprintNativeEvent, Category = "C|Summon")
	void BP_OnVisualEvent(FName EventName);

private:
	//灰盒美术（C++ 实现）：默认灰盒外观（土色方块 + 模式标记 + 血条 + 受击闪白）
	void ApplyDefaultVisual();
	void UpdateVisual(float DeltaSeconds);

	void TickCharge(float DeltaSeconds);
	void TickTurret(float DeltaSeconds);
	void TickTaunt(float DeltaSeconds);
	void FireVolley();
	void ApplyTauntPulse();
	void ApplySummonDamage(AActor* Target);
	void ApplyFallbackDamage(AActor* Target);
	void SpawnSplitCharges();
	void FinishSummon();
	TArray<AActor*> CollectHostiles(float Radius) const;

	FGlyphSummonParams Params;
	TWeakObjectPtr<UC_GlyphBase> OwnerGlyph;
	TWeakObjectPtr<AC_BaseCharacter> OwnerCharacter;
	float Age = 0.f;
	float IdleTime = 0.f;
	float VolleyTimer = 0.f;
	float TauntTimer = 0.f;
	bool bFinished = false;

	UPROPERTY()
	TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY()
	TObjectPtr<UAttributeSet> AttributeSet;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	//灰盒美术（C++ 实现）：模式标记（Charge 前向锥 / Turret 顶部 1~3 球 / Taunt 脚下环）+ 血条
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> ConeMarker;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> ArmOrb0;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> ArmOrb1;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> ArmOrb2;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> TauntRing;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> HealthBarBack;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> HealthBarFill;

	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> BodyMIDs;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> FillMID;

	float LastHealth = -1.f;
	float HitFlashTime = 0.f;
	bool bHitFlashActive = false;
	bool bHealthBarVisible = false;
};
