// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Glyph/C_GlyphBase.h"
#include "Glyph/VFX/C_GreyFxActor.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

//灰盒美术（C++ 实现）：对应 /Game/Game/VFX/Materials 下的 3 个材质（参数名见《刻印灰盒美术方案》§8.10）
enum class EGreyMaterialKind : uint8
{
	Unlit,       //M_Grey_Unlit：Color / Opacity / EmissiveBoost
	Opaque,      //M_Grey_Opaque：Color / EmissiveBoost
	RadialMask   //M_Grey_RadialMask：+ AngleFraction / InnerRadius / OuterRadius / Softness
};

/**
 * 刻印灰盒表现（C++ 实现，替代《刻印灰盒美术方案》§8 的 6 个原型 BP + 4 个生成物 BP + 12 个刻印 BP）：
 * - 元素色板（A-01）、原型生成（Arc / Line / Burst / Shield / ChargeRing / Halo / Pip / HitSpark）
 * - 刻印时间轴通知路由 HandleGlyphVisualEvent（§8.7 表；尺寸取 RunningConfiguration）
 * - 控制台变量 Glyph.GreyVfx 0/1 可整体关闭
 */
namespace GreyVfx
{
	//控制台变量 Glyph.GreyVfx（默认开）
	GLYPH_API bool IsEnabled();

	//A-01 色板：火 / 水 / 风 / 土；None → 白
	GLYPH_API FLinearColor GetElementColor(EGlyphAttribute Attribute);

	//刻印颜色：RunningConfiguration.DamageAttribute 非 None 用它，否则 GlyphAttribute
	GLYPH_API FLinearColor GetGlyphColor(const UC_GlyphBase* Glyph);

	//发光体颜色：DamageAttribute 非 None 用它，否则回退刻印 GlyphAttribute
	GLYPH_API FLinearColor ResolveActorColor(EGlyphAttribute Attribute, const UC_GlyphBase* Glyph);

	//材质 / MID 构造（材质缺失时回退 BasicShapeMaterial，不崩溃）
	GLYPH_API UMaterialInstanceDynamic* MakeGreyMID(UStaticMeshComponent* MeshComp, EGreyMaterialKind Kind, const FLinearColor& Color, float Opacity, float EmissiveBoost = 2.f);
	GLYPH_API UMaterialInstanceDynamic* MakeRadialMID(UStaticMeshComponent* MeshComp, const FLinearColor& Color, float Opacity, float AngleFraction, float InnerRadius, float OuterRadius, float EmissiveBoost = 2.f);

	//贴地高度：角色脚下 = 位置 Z − 胶囊半高；非角色直接用位置 Z
	GLYPH_API float GetFootZ(const AActor* Actor);
	GLYPH_API FVector GetGroundPoint(const AActor* Actor, float ExtraZ = 10.f);

	//---- 一次性 / 持续原型（以施法者位置 / 朝向为基准） ----
	//贴地弧光：扇形居中于施法者正前方（按材质“从 +X 起逆时针”约定整体偏 -Angle/2）
	GLYPH_API AC_GreyFxActor* SpawnArc(AActor* Caster, const FLinearColor& Color, float Radius, float AngleDeg, float Opacity = 0.5f, float Duration = 0.2f);
	GLYPH_API AC_GreyFxActor* SpawnArcAt(UWorld* World, const FVector& Center, float Yaw, const FLinearColor& Color, float Radius, float AngleDeg, float Opacity, float Duration);
	//线束：从施法者脚下沿 Direction 射出
	GLYPH_API AC_GreyFxActor* SpawnLine(AActor* Caster, const FVector& Direction, const FLinearColor& Color, float Length, float Width = 60.f, float Opacity = 0.6f, float Duration = 0.25f);
	//两点连线：从 From 到 To 的线段（浸润激光引导连接施法者与命中目标）
	GLYPH_API AC_GreyFxActor* SpawnBeamAt(UWorld* World, const FVector& From, const FVector& To, const FLinearColor& Color, float Width = 24.f, float Opacity = 0.6f, float Duration = 0.15f);
	//爆点：贴地环 + 半透明球闪（Center 传入即用，调用方自行取脚底）
	GLYPH_API AC_GreyFxActor* SpawnBurst(UWorld* World, const FVector& Center, const FLinearColor& Color, float Radius, float Opacity = 0.5f, float Duration = 0.3f);
	//盾 / 罩：前方扇面（挂 FollowActor，正前方 ForwardOffset）或 360° 球罩（挂 FollowActor 中心）
	GLYPH_API AC_GreyFxActor* SpawnShieldFan(AActor* FollowActor, const FLinearColor& Color, float Radius, float AngleDeg, float ForwardOffset, float Opacity, float Duration);
	GLYPH_API AC_GreyFxActor* SpawnShieldSphere(AActor* FollowActor, const FLinearColor& Color, float Radius, float Opacity, float Duration);
	//输入窗口脉冲环
	GLYPH_API AC_GreyFxActor* SpawnChargeRing(UWorld* World, const FVector& Center, const FLinearColor& Color, float Radius, float Duration);
	//常驻光环（挂 FollowActor 脚下，不自动销毁）
	GLYPH_API AC_GreyFxActor* SpawnHalo(AActor* FollowActor, const FLinearColor& Color, float Radius = 120.f, float Width = 10.f, float Opacity = 0.3f);
	//常驻小圆点（连烽层数；相对 FollowActor 根组件定位）
	GLYPH_API AC_GreyFxActor* SpawnPip(AActor* FollowActor, const FLinearColor& Color, float Radius, const FVector& RelativeLocation);
	//命中点爆（无 Niagara：小球闪 + 小环，0.2s）
	GLYPH_API void SpawnHitSpark(UWorld* World, const FVector& Location, const FLinearColor& Color, float Scale = 1.f);

	//刻印时间轴通知路由（§8.7 表）：Begin/End 管 Halo + 临时盾罩；其余按 GlyphID + GlyphType + CurrentLevel 播原型
	GLYPH_API void HandleGlyphVisualEvent(UC_GlyphBase* Glyph, FName EventName);
}
