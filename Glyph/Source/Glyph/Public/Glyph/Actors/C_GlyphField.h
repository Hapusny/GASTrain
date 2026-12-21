// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Glyph/C_GlyphSpawnActor.h"
#include "Glyph/C_GlyphBase.h"
#include "C_GlyphField.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

//场的几何形状（Sphere 球形；Segment 线段，沿路径）
UENUM(BlueprintType)
enum class EGlyphFieldShape : uint8
{
	Sphere,
	Segment
};

//区域场 / 残留场参数（含 TFunction 回调，纯 C++ 结构，非 USTRUCT）
struct FGlyphFieldParams
{
	EGlyphFieldShape Shape = EGlyphFieldShape::Sphere;
	FVector Location = FVector::ZeroVector;            // Sphere 圆心
	FVector SegmentStart = FVector::ZeroVector;        // Segment 起点
	FVector SegmentEnd = FVector::ZeroVector;          // Segment 终点
	float Radius = 300.f;                              // Sphere 半径（cm）
	float Width = 150.f;                               // Segment 宽度（cm）
	float Duration = 2.f;                              // 持续（秒）
	float TickInterval = 0.25f;                        // 周期 tick；<= 0 不周期
	float DamagePerTick = 0.f;
	EGlyphAttribute Attribute = EGlyphAttribute::None;
	TSubclassOf<UGameplayEffect> DamageEffect;         // 为空时回退施法刻印的 DefaultDamageEffect
	float SlowPercent = 0.f;                           // 0~1
	float RootDuration = 0.f;                          // > 0 每次 tick 施加禁锢
	float WetPercent = 0.f;                            // 0~1
	float WetDuration = 3.f;
	bool bBlind = false;                               // 每次 tick 施加失明
	float BlindDuration = 0.5f;
	float PullSpeed = 0.f;                             // 牵引速度（cm/s，每帧拉向圆心）
	bool bExplodeOnEnd = false;                        // 结束爆散（仅 Sphere）
	float EndDamage = 0.f;
	float EndKnockback = 0.f;                          // 结束击退 / 击飞距离（cm）
	float EndLaunchZ = 0.f;                            // 结束击飞的垂直抛物线高度（cm）
	TFunction<void()> OnTick;                          // 每次周期 tick 可选回调
};

/**
 * 12 枚：C++ 区域场 / 残留场（球形或线段）；
 * 周期 tick 伤害 / 减速 / 禁锢 / 潮湿 / 失明 / 牵引，结束可爆散 / 击飞。
 */
UCLASS()
class GLYPH_API AC_GlyphField : public AC_GlyphSpawnActor
{
	GENERATED_BODY()

public:
	AC_GlyphField();

	virtual void Tick(float DeltaSeconds) override;

	//由 UC_GlyphBase::SpawnField 初始化（SpawnActorDeferred 期间调用）
	void InitField(const FGlyphFieldParams& InParams, UC_GlyphBase* InGlyph, AC_BaseCharacter* InOwnerCharacter);

	UPROPERTY(BlueprintReadOnly, Category = "C|Field")
	EGlyphFieldShape Shape = EGlyphFieldShape::Sphere;

	//灰盒美术（§8.1）：场半径（Sphere = 半径；Segment = Width / 2），供外观 BP 读取
	UFUNCTION(BlueprintPure, Category = "C|Field")
	float GetFieldRadius() const;

	//灰盒美术（§8.1 D4）：生成物瞬时表现钩子（"Begin" 生成 / "Explode" 结束爆散 / "Expire" 消失）
	//灰盒美术（C++ 实现）：默认实现播 C++ 表现（结束爆散），BP 子类仍可覆盖
	UFUNCTION(BlueprintNativeEvent, Category = "C|Field")
	void BP_OnVisualEvent(FName EventName);

private:
	//灰盒美术（C++ 实现）：默认灰盒外观（球 + 地面环 / 长条 + 端点小球 + 元素色半透明呼吸）
	void ApplyDefaultVisual();

	//场内目标（Sphere：球内；Segment：到线段距离 ≤ Width/2）
	TArray<AActor*> CollectTargets() const;
	void ApplyFieldTick();
	void ApplyEndExplosion();
	void FinishField();

	float DistanceToSegment(const FVector& Point) const;

	FGlyphFieldParams Params;
	TWeakObjectPtr<AC_BaseCharacter> OwnerCharacter;
	float Age = 0.f;
	float NextTickTime = 0.f;
	bool bFinished = false;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	//灰盒美术（C++ 实现）：地面环（Sphere）/ 端点小球（Segment）+ 元素色 MID
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> RingMeshComponent;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> EndSphereMeshA;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> EndSphereMeshB;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> BodyMID;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> RingMID;
};
