// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "C_GreyFxActor.generated.h"

class USceneComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

//灰盒美术（C++ 实现）：一次性 / 持续特效原型（替代《刻印灰盒美术方案》§8.5 的 6 个 BP_GreyFx_*）
UENUM()
enum class EGreyFxStyle : uint8
{
	Arc,        //贴地扇形 / 环形弧光（RadialMask Plane，扇面从 +X 起逆时针）
	Line,       //拉长 Cube（Actor 原点 = 线段起点，+X 为长度方向）
	Burst,      //贴地扩散环 + 半透明球闪
	Shield,     //前方扇面（Plane）或 360° 球罩（Sphere）
	ChargeRing, //贴地脉冲扩环
	Halo,       //常驻贴地细环（SetProgress 驱动蓄力）
	Pip         //常驻小圆点（连烽层数）
};

struct FGreyFxParams
{
	FLinearColor Color = FLinearColor::White;
	float Radius = 300.f;          //cm
	float AngleDeg = 90.f;         //Arc / Shield 扇面角度（>= 359 视为整环）
	float RingInnerRatio = 0.8f;   //Burst / ChargeRing 环内径比例（相对半径）
	float Width = 30.f;            //Line 宽度 / Halo 环宽（cm）
	float Length = 300.f;          //Line 长度（cm）
	float Opacity = 0.5f;          //基础不透明度（Halo 蓄力时由 SetProgress 接管）
	float Duration = 0.2f;         //<= 0 不自动销毁（Halo / Pip）
	float EmissiveBoost = 2.f;
};

UCLASS()
class GLYPH_API AC_GreyFxActor : public AActor
{
	GENERATED_BODY()

public:
	AC_GreyFxActor();

	virtual void Tick(float DeltaSeconds) override;

	//由 GreyVfx::Spawn* 调用：配置样式 / 网格 / MID / 初始参数
	void Setup(EGreyFxStyle InStyle, const FGreyFxParams& Params);

	//挂到跟随目标（相对位置 / 朝向）；目标失效时自毁
	void AttachToFollow(AActor* InFollowActor, const FVector& RelativeLocation, const FRotator& RelativeRotation);

	//Halo：蓄力进度 0~1（径向填充 + 环缩放 1.4→1.0 内收 + 透明度 0.15→1.0）
	void SetProgress(float Progress01);

	//Pip：点亮 / 熄灭
	void SetLit(bool bLit);

	EGreyFxStyle GetStyle() const { return Style; }

private:
	void SetPlaneOpacity(float Value);
	void SetSphereOpacity(float Value);
	void SetCubeOpacity(float Value);

	UPROPERTY()
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> PlaneMesh;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> SphereMesh;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> CubeMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> PlaneMID;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> SphereMID;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> CubeMID;

	EGreyFxStyle Style = EGreyFxStyle::Arc;
	FLinearColor Color = FLinearColor::White;
	float BaseOpacity = 0.5f;
	float Duration = 0.2f;
	float Elapsed = 0.f;
	float Radius = 300.f;
	FVector BasePlaneScale = FVector::OneVector;
	FVector BaseSphereScale = FVector::OneVector;
	bool bHasSpherePart = false;
	bool bFollows = false;
	TWeakObjectPtr<AActor> FollowActor;
};
