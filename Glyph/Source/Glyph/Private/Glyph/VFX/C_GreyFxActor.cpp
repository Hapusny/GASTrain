// Fill out your copyright notice in the Description page of Project Settings.


#include "Glyph/VFX/C_GreyFxActor.h"
#include "Glyph/VFX/GreyVfx.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AC_GreyFxActor::AC_GreyFxActor()
{
	PrimaryActorTick.bCanEverTick = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = SceneRoot;

	PlaneMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlaneMesh"));
	PlaneMesh->SetupAttachment(SceneRoot);
	SphereMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SphereMesh"));
	SphereMesh->SetupAttachment(SceneRoot);
	CubeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CubeMesh"));
	CubeMesh->SetupAttachment(SceneRoot);

	for (UStaticMeshComponent* Mesh : { PlaneMesh.Get(), SphereMesh.Get(), CubeMesh.Get() })
	{
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetGenerateOverlapEvents(false);
		Mesh->SetCastShadow(false);
		Mesh->SetVisibility(false);
	}

	//全部用引擎 BasicShapes，不依赖额外网格资产
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneFinder(TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (PlaneFinder.Succeeded()) PlaneMesh->SetStaticMesh(PlaneFinder.Object);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereFinder.Succeeded()) SphereMesh->SetStaticMesh(SphereFinder.Object);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeFinder.Succeeded()) CubeMesh->SetStaticMesh(CubeFinder.Object);
}

void AC_GreyFxActor::Setup(EGreyFxStyle InStyle, const FGreyFxParams& Params)
{
	Style = InStyle;
	Color = Params.Color;
	BaseOpacity = Params.Opacity;
	Duration = Params.Duration;
	Radius = FMath::Max(1.f, Params.Radius);
	Elapsed = 0.f;

	const float EmissiveBoost = Params.EmissiveBoost;
	const float PlaneScale = 2.f * Radius / 100.f;   //Plane 100×100cm：覆盖直径 2R 的缩放

	switch (Style)
	{
	case EGreyFxStyle::Arc:
	{
		PlaneMesh->SetVisibility(true);
		const float AngleFraction = FMath::Clamp(Params.AngleDeg / 360.f, 0.002f, 1.f);
		PlaneMID = GreyVfx::MakeRadialMID(PlaneMesh, Color, BaseOpacity, AngleFraction, 0.f, 1.f, EmissiveBoost);
		BasePlaneScale = FVector(PlaneScale, PlaneScale, 1.f);
		PlaneMesh->SetRelativeScale3D(BasePlaneScale);
		break;
	}
	case EGreyFxStyle::Line:
	{
		CubeMesh->SetVisibility(true);
		CubeMID = GreyVfx::MakeGreyMID(CubeMesh, EGreyMaterialKind::Unlit, Color, BaseOpacity, EmissiveBoost);
		const float Length = FMath::Max(1.f, Params.Length);
		const float Width = FMath::Max(1.f, Params.Width);
		CubeMesh->SetRelativeLocation(FVector(Length * 0.5f, 0.f, 0.f));
		CubeMesh->SetRelativeScale3D(FVector(Length / 100.f, Width / 100.f, Width / 100.f));
		break;
	}
	case EGreyFxStyle::Burst:
	{
		//贴地环：0.2R→R 扩开同时淡出
		PlaneMesh->SetVisibility(true);
		PlaneMID = GreyVfx::MakeRadialMID(PlaneMesh, Color, BaseOpacity, 1.f, FMath::Clamp(Params.RingInnerRatio, 0.f, 0.98f), 1.f, EmissiveBoost);
		BasePlaneScale = FVector(PlaneScale, PlaneScale, 1.f);
		PlaneMesh->SetRelativeScale3D(BasePlaneScale * 0.2f);

		//半透明球闪：前 35% 快速膨胀淡出
		SphereMesh->SetVisibility(true);
		bHasSpherePart = true;
		SphereMID = GreyVfx::MakeGreyMID(SphereMesh, EGreyMaterialKind::Unlit, Color, BaseOpacity * 0.8f, EmissiveBoost);
		BaseSphereScale = FVector(Radius * 0.75f / 50.f);
		SphereMesh->SetRelativeScale3D(BaseSphereScale * 0.3f);
		break;
	}
	case EGreyFxStyle::Shield:
	{
		if (Params.AngleDeg >= 359.f)
		{
			//360° 球罩
			SphereMesh->SetVisibility(true);
			SphereMID = GreyVfx::MakeGreyMID(SphereMesh, EGreyMaterialKind::Unlit, Color, BaseOpacity, EmissiveBoost);
			BaseSphereScale = FVector(Radius / 50.f);
			SphereMesh->SetRelativeScale3D(BaseSphereScale);
		}
		else
		{
			//前方扇面盾
			PlaneMesh->SetVisibility(true);
			PlaneMID = GreyVfx::MakeRadialMID(PlaneMesh, Color, BaseOpacity, FMath::Clamp(Params.AngleDeg / 360.f, 0.002f, 1.f), 0.f, 1.f, EmissiveBoost);
			BasePlaneScale = FVector(PlaneScale, PlaneScale, 1.f);
			PlaneMesh->SetRelativeScale3D(BasePlaneScale);
		}
		break;
	}
	case EGreyFxStyle::ChargeRing:
	{
		PlaneMesh->SetVisibility(true);
		PlaneMID = GreyVfx::MakeRadialMID(PlaneMesh, Color, BaseOpacity, 1.f, FMath::Clamp(Params.RingInnerRatio, 0.f, 0.98f), 1.f, EmissiveBoost);
		BasePlaneScale = FVector(PlaneScale, PlaneScale, 1.f);
		PlaneMesh->SetRelativeScale3D(BasePlaneScale * 0.3f);
		break;
	}
	case EGreyFxStyle::Halo:
	{
		PlaneMesh->SetVisibility(true);
		const float WidthRatio = FMath::Clamp(Params.Width / Radius, 0.01f, 0.9f);
		PlaneMID = GreyVfx::MakeRadialMID(PlaneMesh, Color, BaseOpacity, 1.f, 1.f - WidthRatio, 1.f, EmissiveBoost);
		BasePlaneScale = FVector(PlaneScale, PlaneScale, 1.f);
		PlaneMesh->SetRelativeScale3D(BasePlaneScale);
		break;
	}
	case EGreyFxStyle::Pip:
	{
		SphereMesh->SetVisibility(true);
		SphereMID = GreyVfx::MakeGreyMID(SphereMesh, EGreyMaterialKind::Unlit, Color, 1.f, 4.f);
		BaseSphereScale = FVector(Radius / 50.f);
		SphereMesh->SetRelativeScale3D(BaseSphereScale);
		break;
	}
	}
}

void AC_GreyFxActor::AttachToFollow(AActor* InFollowActor, const FVector& RelativeLocation, const FRotator& RelativeRotation)
{
	if (!IsValid(InFollowActor)) return;
	FollowActor = InFollowActor;
	bFollows = true;
	AttachToActor(InFollowActor, FAttachmentTransformRules::KeepRelativeTransform);
	SetActorRelativeLocation(RelativeLocation);
	SetActorRelativeRotation(RelativeRotation);
}

void AC_GreyFxActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	//跟随目标失效（死亡 / 销毁）：自毁（IsValid 把待销毁的 Actor 也算作无效）
	if (bFollows && !IsValid(FollowActor.Get()))
	{
		Destroy();
		return;
	}

	//常驻样式不自动销毁
	if (Style == EGreyFxStyle::Halo || Style == EGreyFxStyle::Pip) return;

	Elapsed += DeltaSeconds;
	const float T = Duration > 0.f ? FMath::Clamp(Elapsed / Duration, 0.f, 1.f) : 1.f;

	switch (Style)
	{
	case EGreyFxStyle::Arc:
	case EGreyFxStyle::Line:
	{
		//前 50% 保持，后 50% 淡出
		const float Fade = T < 0.5f ? 1.f : 1.f - (T - 0.5f) / 0.5f;
		SetPlaneOpacity(BaseOpacity * Fade);
		SetCubeOpacity(BaseOpacity * Fade);
		break;
	}
	case EGreyFxStyle::Shield:
	{
		//0.1s 淡入，最后 20% 淡出
		const float FadeIn = FMath::Clamp(Elapsed / 0.1f, 0.f, 1.f);
		const float FadeOut = Duration > 0.f ? FMath::Clamp((Duration - Elapsed) / FMath::Max(0.05f, Duration * 0.2f), 0.f, 1.f) : 1.f;
		const float Opacity = BaseOpacity * FMath::Min(FadeIn, FadeOut);
		SetPlaneOpacity(Opacity);
		SetSphereOpacity(Opacity);
		break;
	}
	case EGreyFxStyle::Burst:
	{
		const float Ease = 1.f - FMath::Square(1.f - T);
		PlaneMesh->SetRelativeScale3D(BasePlaneScale * FMath::Lerp(0.2f, 1.f, Ease));
		SetPlaneOpacity(BaseOpacity * (1.f - T));
		if (bHasSpherePart)
		{
			const float SphereT = FMath::Clamp(T / 0.35f, 0.f, 1.f);
			SphereMesh->SetRelativeScale3D(BaseSphereScale * FMath::Lerp(0.3f, 1.f, SphereT));
			SetSphereOpacity(BaseOpacity * 0.8f * (1.f - SphereT));
		}
		break;
	}
	case EGreyFxStyle::ChargeRing:
	{
		const float Ease = 1.f - FMath::Square(1.f - T);
		PlaneMesh->SetRelativeScale3D(BasePlaneScale * FMath::Lerp(0.3f, 1.f, Ease));
		SetPlaneOpacity(BaseOpacity * (1.f - T));
		break;
	}
	default:
		break;
	}

	if (Duration > 0.f && Elapsed >= Duration)
	{
		Destroy();
	}
}

void AC_GreyFxActor::SetProgress(float Progress01)
{
	if (Style != EGreyFxStyle::Halo) return;

	const float Progress = FMath::Clamp(Progress01, 0.f, 1.f);
	if (IsValid(PlaneMID))
	{
		//亮度 / 不透明度 0.15→1.0；径向填充（AngleFraction 0→1）
		PlaneMID->SetScalarParameterValue(TEXT("Opacity"), FMath::Lerp(0.15f, 1.0f, Progress));
		PlaneMID->SetScalarParameterValue(TEXT("AngleFraction"), FMath::Clamp(Progress, 0.015f, 1.f));
	}
	if (IsValid(PlaneMesh))
	{
		//环半径 1.4m→1.0m 内收（相对基准缩放）
		PlaneMesh->SetRelativeScale3D(BasePlaneScale * FMath::Lerp(1.4f, 1.0f, Progress));
	}
}

void AC_GreyFxActor::SetLit(bool bLit)
{
	if (Style != EGreyFxStyle::Pip) return;
	if (IsValid(SphereMID))
	{
		SphereMID->SetScalarParameterValue(TEXT("Opacity"), bLit ? 1.f : 0.18f);
		SphereMID->SetScalarParameterValue(TEXT("EmissiveBoost"), bLit ? 6.f : 1.f);
	}
}

void AC_GreyFxActor::SetPlaneOpacity(float Value)
{
	if (IsValid(PlaneMID)) PlaneMID->SetScalarParameterValue(TEXT("Opacity"), FMath::Clamp(Value, 0.f, 1.f));
}

void AC_GreyFxActor::SetSphereOpacity(float Value)
{
	if (IsValid(SphereMID)) SphereMID->SetScalarParameterValue(TEXT("Opacity"), FMath::Clamp(Value, 0.f, 1.f));
}

void AC_GreyFxActor::SetCubeOpacity(float Value)
{
	if (IsValid(CubeMID)) CubeMID->SetScalarParameterValue(TEXT("Opacity"), FMath::Clamp(Value, 0.f, 1.f));
}
