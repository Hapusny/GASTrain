// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Glyph/C_GlyphSpawnActor.h"
#include "Glyph/C_GlyphBase.h"
#include "C_GlyphProjectile.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

//投射物运动模式（§4.6）
UENUM(BlueprintType)
enum class EGlyphProjectileMotion : uint8
{
	Linear,
	Homing,
	Boomerang,
	Orbit
};

//投射物判定形状（Sphere 球形；Cross 十字 = 两条正交盒）
UENUM(BlueprintType)
enum class EGlyphProjectileShape : uint8
{
	Sphere,
	Cross
};

//投射物参数（含 TFunction 回调，纯 C++ 结构，非 USTRUCT）
struct FGlyphProjectileParams
{
	EGlyphProjectileMotion Motion = EGlyphProjectileMotion::Linear;
	FVector Origin = FVector::ZeroVector;
	FVector Direction = FVector::ForwardVector;
	TWeakObjectPtr<AActor> TargetActor;
	float Speed = 1000.f;                                          // cm/s
	float Range = 1000.f;                                          // 射程 / 飞行距离（cm）
	float Duration = 0.f;                                          // > 0 时作为生存时长（Orbit 环绕持续 / 其他运动硬上限）
	FVector Size = FVector(1.f, 1.f, 1.f);                         // 体积倍率（基础命中半径 50cm × Size.X）
	float Damage = 0.f;
	EGlyphAttribute Attribute = EGlyphAttribute::None;
	TSubclassOf<UGameplayEffect> DamageEffect;                     // 为空时回退施法刻印的 DefaultDamageEffect
	int32 PenetrateCount = 0;                                      // 0 = 命中销毁；-1 = 无限；N = 额外穿透 N 次
	float HitInterval = 0.f;                                       // 同目标再次命中冷却（秒）
	EGlyphProjectileShape CollisionShape = EGlyphProjectileShape::Sphere;
	bool bIgnoreObstacle = false;                                  // 穿透障碍
	float KnockbackDistance = 0.f;                                 // 命中击退距离（cm）
	float KnockbackDuration = 0.25f;
	//Orbit
	float OrbitRadius = 150.f;
	float OrbitAngleSpeed = 180.f;                                 // 度/秒
	float OrbitAngle = 0.f;
	bool bConsumeOnHit = false;
	//回调
	TFunction<void(AActor* HitActor, FVector HitLocation)> OnHit;
	TFunction<void(FVector ExpireLocation)> OnExpired;
};

/**
 * 12 枚：C++ 投射物（直线 / 追踪 / 回旋 / 环绕）；命中与伤害由自身 tick 判定，
 * 视觉可由 BP 子类覆盖（默认基础形状）。旧 SpawnActor 路径不受影响。
 */
UCLASS()
class GLYPH_API AC_GlyphProjectile : public AC_GlyphSpawnActor
{
	GENERATED_BODY()

public:
	AC_GlyphProjectile();

	virtual void Tick(float DeltaSeconds) override;

	//由 UC_GlyphBase::SpawnProjectile 初始化（SpawnActorDeferred 期间调用）
	void InitProjectile(const FGlyphProjectileParams& InParams, UC_GlyphBase* InGlyph, AC_BaseCharacter* InOwnerCharacter);

	UPROPERTY(BlueprintReadOnly, Category = "C|Projectile")
	EGlyphProjectileMotion Motion = EGlyphProjectileMotion::Linear;

	UPROPERTY(BlueprintReadOnly, Category = "C|Projectile")
	EGlyphProjectileShape CollisionShape = EGlyphProjectileShape::Sphere;

	//命中半径（cm）：基础 50 × Size.X
	UFUNCTION(BlueprintPure, Category = "C|Projectile")
	float GetHitRadius() const;

	//灰盒美术（§8.1 D4）：生成物瞬时表现钩子（"Hit" 每次命中 / "Expire" 消失）
	//灰盒美术（C++ 实现）：默认实现播 C++ 表现（HitSpark / 小环），BP 子类仍可覆盖
	UFUNCTION(BlueprintNativeEvent, Category = "C|Projectile")
	void BP_OnVisualEvent(FName EventName);

private:
	//灰盒美术（C++ 实现）：默认灰盒外观（球 / 细长条 / 十字 / 扁平圆盘 + 元素色）
	void ApplyDefaultVisual();

	void TickLinearOrHoming(float DeltaSeconds);
	void TickBoomerang(float DeltaSeconds);
	void TickOrbit(float DeltaSeconds);

	//移动一小步（不含 Steering）：障碍检测 → 位移 → 命中判定
	void MoveStep(float MoveDistance);
	bool IsBlockedByObstacle(const FVector& From, const FVector& To) const;
	int32 CheckHits(const FVector& Center);
	void CheckDustHits(const FVector& Center);
	void HandleHit(AActor* Target);
	void Expire();

	FGlyphProjectileParams Params;
	TWeakObjectPtr<AC_BaseCharacter> OwnerCharacter;
	FVector Direction = FVector::ForwardVector;
	float Age = 0.f;
	float Traveled = 0.f;
	float ReturnTraveled = 0.f;
	bool bReturning = false;
	float OrbitAngle = 0.f;
	int32 RemainingPenetrations = 0;
	float TravelEmitAccumulated = 0.f;
	bool bExpired = false;
	bool bPendingDestroy = false;
	TMap<TWeakObjectPtr<AActor>, double> LastHitTime;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	//灰盒美术（C++ 实现）：十字剑气副条 + 元素色 MID
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> CrossMeshComponent;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> BodyMID;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> CrossMID;
};
