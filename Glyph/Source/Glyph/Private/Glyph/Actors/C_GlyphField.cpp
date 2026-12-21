// Fill out your copyright notice in the Description page of Project Settings.


#include "Glyph/Actors/C_GlyphField.h"
#include "Glyph/Actors/C_GlyphDust.h"
#include "Glyph/VFX/GreyVfx.h"
#include "Character/C_BaseCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "GameplayEffect.h"
#include "GlyphLog.h"

AC_GlyphField::AC_GlyphField()
{
	PrimaryActorTick.bCanEverTick = true;

	//默认基础形状外观（BP 子类可覆盖网格 / 材质）
	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>("Mesh");
	RootComponent = MeshComponent;
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MeshComponent->SetGenerateOverlapEvents(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMesh.Succeeded()) MeshComponent->SetStaticMesh(SphereMesh.Object);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (BasicMaterial.Succeeded()) MeshComponent->SetMaterial(0, BasicMaterial.Object);

	//灰盒美术（C++ 实现）：球形场的地面环 + 线段场的端点小球（默认隐藏，按 Shape 显示）
	RingMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>("RingMesh");
	RingMeshComponent->SetupAttachment(MeshComponent);
	RingMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RingMeshComponent->SetGenerateOverlapEvents(false);
	RingMeshComponent->SetCastShadow(false);
	RingMeshComponent->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> RingPlaneMesh(TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (RingPlaneMesh.Succeeded()) RingMeshComponent->SetStaticMesh(RingPlaneMesh.Object);

	EndSphereMeshA = CreateDefaultSubobject<UStaticMeshComponent>("EndSphereA");
	EndSphereMeshA->SetupAttachment(MeshComponent);
	EndSphereMeshA->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	EndSphereMeshA->SetGenerateOverlapEvents(false);
	EndSphereMeshA->SetCastShadow(false);
	EndSphereMeshA->SetVisibility(false);
	if (SphereMesh.Succeeded()) EndSphereMeshA->SetStaticMesh(SphereMesh.Object);

	EndSphereMeshB = CreateDefaultSubobject<UStaticMeshComponent>("EndSphereB");
	EndSphereMeshB->SetupAttachment(MeshComponent);
	EndSphereMeshB->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	EndSphereMeshB->SetGenerateOverlapEvents(false);
	EndSphereMeshB->SetCastShadow(false);
	EndSphereMeshB->SetVisibility(false);
	if (SphereMesh.Succeeded()) EndSphereMeshB->SetStaticMesh(SphereMesh.Object);

	SpawnActorType = EGlyphSpawnActorType::None;
}

void AC_GlyphField::InitField(const FGlyphFieldParams& InParams, UC_GlyphBase* InGlyph, AC_BaseCharacter* InOwnerCharacter)
{
	Params = InParams;
	if (IsValid(InGlyph)) Glyph = TWeakObjectPtr<UC_GlyphBase>(InGlyph);
	OwnerCharacter = InOwnerCharacter;
	Shape = Params.Shape;
	Damage = Params.DamagePerTick;
	DamageAttribute = Params.Attribute;

	NextTickTime = Params.TickInterval > 0.f ? Params.TickInterval : 0.f;

	if (!IsValid(MeshComponent)) return;

	UStaticMesh* SphereMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	UStaticMesh* CubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UMaterialInterface* BasicMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	if (Params.Shape == EGlyphFieldShape::Segment)
	{
		//沿路径的半透明长条：长度 = 起点到终点，宽度 = Params.Width
		if (IsValid(CubeMesh))
		{
			MeshComponent->SetStaticMesh(CubeMesh);
			if (IsValid(BasicMaterial)) MeshComponent->SetMaterial(0, BasicMaterial);
		}
		const FVector SegmentVector = Params.SegmentEnd - Params.SegmentStart;
		const float Length = FMath::Max(1.f, SegmentVector.Size());
		const FVector MidPoint = (Params.SegmentStart + Params.SegmentEnd) * 0.5f;
		SetActorLocationAndRotation(MidPoint, SegmentVector.Rotation());
		MeshComponent->SetRelativeScale3D(FVector(Length / 100.f, FMath::Max(0.05f, Params.Width / 100.f), 0.3f));
	}
	else
	{
		//球形场：基础球直径 100 → 缩放 = 半径 / 50
		if (IsValid(SphereMesh)) MeshComponent->SetStaticMesh(SphereMesh);
		SetActorLocation(Params.Location);
		const float UniformScale = FMath::Max(0.05f, Params.Radius / 50.f);
		MeshComponent->SetRelativeScale3D(FVector(UniformScale));
	}

	//灰盒美术（C++ 实现）：默认灰盒外观（在网格 / 缩放确定之后）
	ApplyDefaultVisual();

	//灰盒美术（§8.1 D4）：生成表现钩子
	BP_OnVisualEvent(FName(TEXT("Begin")));
}

float AC_GlyphField::GetFieldRadius() const
{
	return Params.Shape == EGlyphFieldShape::Segment
		? FMath::Max(1.f, Params.Width * 0.5f)
		: FMath::Max(10.f, Params.Radius);
}

float AC_GlyphField::DistanceToSegment(const FVector& Point) const
{
	const FVector Segment = Params.SegmentEnd - Params.SegmentStart;
	const float SegmentLengthSq = Segment.SizeSquared();
	if (SegmentLengthSq <= KINDA_SMALL_NUMBER)
	{
		return FVector::Dist(Point, Params.SegmentStart);
	}
	const float T = FMath::Clamp(FVector::DotProduct(Point - Params.SegmentStart, Segment) / SegmentLengthSq, 0.f, 1.f);
	const FVector ClosestPoint = Params.SegmentStart + Segment * T;
	return FVector::Dist(Point, ClosestPoint);
}

TArray<AActor*> AC_GlyphField::CollectTargets() const
{
	TArray<AActor*> Targets;
	UC_GlyphBase* G = Glyph.Get();
	if (!IsValid(G)) return Targets;

	if (Params.Shape == EGlyphFieldShape::Segment)
	{
		const FVector MidPoint = (Params.SegmentStart + Params.SegmentEnd) * 0.5f;
		const float HalfLength = FVector::Dist(Params.SegmentStart, Params.SegmentEnd) * 0.5f;
		const float HalfWidth = FMath::Max(1.f, Params.Width * 0.5f);
		const TArray<AActor*> Candidates = G->FindHostilesInSphere(MidPoint, HalfLength + HalfWidth);
		for (AActor* Candidate : Candidates)
		{
			if (!IsValid(Candidate)) continue;
			if (DistanceToSegment(Candidate->GetActorLocation()) <= HalfWidth)
			{
				Targets.Add(Candidate);
			}
		}
	}
	else
	{
		Targets = G->FindHostilesInSphere(Params.Location, Params.Radius);
	}
	return Targets;
}

void AC_GlyphField::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bFinished) return;

	Age += DeltaSeconds;
	UC_GlyphBase* G = Glyph.Get();

	//灰盒美术（C++ 实现）：球形场透明度缓慢呼吸 0.25↔0.35（周期 2s）
	if (Shape == EGlyphFieldShape::Sphere && IsValid(BodyMID))
	{
		BodyMID->SetScalarParameterValue(TEXT("Opacity"), 0.30f + 0.05f * FMath::Sin(Age * PI));
	}

	//牵引：每帧朝圆心拉（仅球形场）
	if (Params.PullSpeed > 0.f && Params.Shape == EGlyphFieldShape::Sphere && IsValid(G))
	{
		for (AActor* Target : CollectTargets())
		{
			if (IsValid(Target)) G->ApplyPullStep(Target, Params.Location, Params.PullSpeed, DeltaSeconds);
		}
	}

	//周期 tick
	if (Params.TickInterval > 0.f)
	{
		while (!bFinished && Age >= NextTickTime)
		{
			ApplyFieldTick();
			NextTickTime += Params.TickInterval;
		}
	}

	//结束：可爆散 / 击飞后销毁
	if (!bFinished && Age >= Params.Duration)
	{
		ApplyEndExplosion();
		FinishField();
	}
}

void AC_GlyphField::ApplyFieldTick()
{
	UC_GlyphBase* G = Glyph.Get();
	if (!IsValid(G)) return;

	const TArray<AActor*> Targets = CollectTargets();
	const TSubclassOf<UGameplayEffect> Effect = IsValid(Params.DamageEffect) ? Params.DamageEffect : G->DefaultDamageEffect;
	//减速 / 禁锢等状态持续到本次 tick 的下一跳或场结束
	const float StatusDuration = FMath::Max(Params.TickInterval, FMath::Max(0.05f, Params.Duration - Age));

	for (AActor* Target : Targets)
	{
		if (!IsValid(Target)) continue;

		if (Params.DamagePerTick > 0.f)
		{
			G->ApplyDamageToTarget(Target, Params.DamagePerTick, Params.Attribute, Effect);
		}
		if (Params.SlowPercent > 0.f)
		{
			G->ApplySlow(Target, Params.SlowPercent, StatusDuration);
		}
		if (Params.RootDuration > 0.f)
		{
			G->ApplyRoot(Target, Params.RootDuration);
		}
		if (Params.WetPercent > 0.f)
		{
			G->ApplyWet(Target, Params.WetPercent, Params.WetDuration);
		}
		if (Params.bBlind)
		{
			G->ApplyBlind(Target, Params.BlindDuration);
		}
	}

	if (Params.OnTick) Params.OnTick();

	//12 枚（P1）：火属性场 tick 命中判定附带范围内的粉尘球（ApplyDamageToTarget 粉尘分支）
	if (Params.Attribute == EGlyphAttribute::Fire && Params.DamagePerTick > 0.f)
	{
		UWorld* World = GetWorld();
		if (IsValid(World))
		{
			TArray<AC_GlyphDust*> Dusts;
			for (TActorIterator<AC_GlyphDust> It(World); It; ++It)
			{
				AC_GlyphDust* Dust = *It;
				if (!IsValid(Dust) || Dust->IsTriggered()) continue;
				const float R = Dust->GetDustRadius();
				const bool bOverlap = Params.Shape == EGlyphFieldShape::Segment
					? DistanceToSegment(Dust->GetActorLocation()) <= FMath::Max(1.f, Params.Width * 0.5f) + R
					: FVector::DistSquared(Params.Location, Dust->GetActorLocation()) <= FMath::Square(FMath::Max(0.f, Params.Radius) + R);
				if (bOverlap) Dusts.Add(Dust);
			}
			for (AC_GlyphDust* Dust : Dusts)
			{
				if (IsValid(Dust)) G->ApplyDamageToTarget(Dust, Params.DamagePerTick, Params.Attribute, Effect);
			}
		}
	}
}

void AC_GlyphField::ApplyEndExplosion()
{
	if (!Params.bExplodeOnEnd || Params.Shape != EGlyphFieldShape::Sphere) return;
	UC_GlyphBase* G = Glyph.Get();
	if (!IsValid(G)) return;

	const TSubclassOf<UGameplayEffect> Effect = IsValid(Params.DamageEffect) ? Params.DamageEffect : G->DefaultDamageEffect;
	if (Params.EndDamage > 0.f)
	{
		G->ApplyAreaDamage(Params.Location, Params.Radius, Params.EndDamage, Params.Attribute, Effect);
	}
	if (Params.EndKnockback > 0.f || Params.EndLaunchZ > 0.f)
	{
		for (AActor* Target : CollectTargets())
		{
			if (!IsValid(Target)) continue;
			FVector Direction = Target->GetActorLocation() - Params.Location;
			Direction.Z = 0.f;
			if (!Direction.Normalize()) Direction = FVector::ForwardVector;
			G->ApplyKnockback(Target, Direction, Params.EndKnockback, 0.25f, Params.EndLaunchZ);
		}
	}

	//灰盒美术（§8.1 D4）：结束爆散表现钩子
	BP_OnVisualEvent(FName(TEXT("Explode")));
}

void AC_GlyphField::FinishField()
{
	if (bFinished) return;
	bFinished = true;
	//灰盒美术（§8.1 D4）：消失表现钩子
	BP_OnVisualEvent(FName(TEXT("Expire")));
	Destroy();
}

//---- 灰盒美术（C++ 实现）：默认外观与表现（替代 BP_GlyphField_Grey） ----

void AC_GlyphField::ApplyDefaultVisual()
{
	if (!IsValid(MeshComponent)) return;

	const TWeakObjectPtr<UC_GlyphBase> GlyphWeak = Glyph;
	const FLinearColor Color = GreyVfx::ResolveActorColor(Params.Attribute, GlyphWeak.Get());

	if (Params.Shape == EGlyphFieldShape::Segment)
	{
		//沿路径的半透明长条（Cube）+ 端点小球
		BodyMID = GreyVfx::MakeGreyMID(MeshComponent, EGreyMaterialKind::Unlit, Color, 0.32f, 1.8f);

		const FVector ParentScale = MeshComponent->GetRelativeScale3D();
		if (IsValid(EndSphereMeshA) && IsValid(EndSphereMeshB)
			&& ParentScale.X > KINDA_SMALL_NUMBER && ParentScale.Y > KINDA_SMALL_NUMBER && ParentScale.Z > KINDA_SMALL_NUMBER)
		{
			//子球相对缩放 = 期望世界缩放 / 父缩放（按分量）；父 Cube 局部 ±50（cm 局部单位）= 线段两端
			const float WorldScale = 0.4f;
			const FVector ChildScale(WorldScale / ParentScale.X, WorldScale / ParentScale.Y, WorldScale / ParentScale.Z);
			EndSphereMeshA->SetVisibility(true);
			EndSphereMeshB->SetVisibility(true);
			EndSphereMeshA->SetRelativeLocation(FVector(50.f, 0.f, 0.f));
			EndSphereMeshB->SetRelativeLocation(FVector(-50.f, 0.f, 0.f));
			EndSphereMeshA->SetRelativeScale3D(ChildScale);
			EndSphereMeshB->SetRelativeScale3D(ChildScale);
			GreyVfx::MakeGreyMID(EndSphereMeshA, EGreyMaterialKind::Unlit, Color, 0.5f, 2.f);
			GreyVfx::MakeGreyMID(EndSphereMeshB, EGreyMaterialKind::Unlit, Color, 0.5f, 2.f);
		}
	}
	else
	{
		//半透明球 + 贴地细环（环挂在球网格下，相对缩放 1 = 与球同半径；相对 Z=-49（球局部半径 50）落在球底）
		BodyMID = GreyVfx::MakeGreyMID(MeshComponent, EGreyMaterialKind::Unlit, Color, 0.30f, 1.6f);
		if (IsValid(RingMeshComponent))
		{
			RingMeshComponent->SetVisibility(true);
			RingMeshComponent->SetRelativeLocation(FVector(0.f, 0.f, -49.f));
			RingMeshComponent->SetRelativeScale3D(FVector::OneVector);
			RingMID = GreyVfx::MakeRadialMID(RingMeshComponent, Color, 0.45f, 1.f, 0.9f, 1.f, 2.f);
		}
	}
}

void AC_GlyphField::BP_OnVisualEvent_Implementation(FName EventName)
{
	if (!GreyVfx::IsEnabled()) return;
	if (EventName != FName(TEXT("Explode"))) return;

	UWorld* World = GetWorld();
	if (!IsValid(World)) return;

	const UC_GlyphBase* G = Glyph.Get();
	const TWeakObjectPtr<UC_GlyphBase> GlyphWeak = Glyph;
	const FLinearColor Color = GreyVfx::ResolveActorColor(Params.Attribute, GlyphWeak.Get());

	//结束爆散：贴地环半径 = GetFieldRadius()
	FVector Center = Params.Shape == EGlyphFieldShape::Segment
		? (Params.SegmentStart + Params.SegmentEnd) * 0.5f
		: Params.Location;
	if (const AActor* Caster = (IsValid(G) ? G->GetAvatar() : nullptr))
	{
		Center.Z = GreyVfx::GetFootZ(Caster) + 10.f;
	}
	else
	{
		Center.Z -= 80.f;
	}
	GreyVfx::SpawnBurst(World, Center, Color, FMath::Max(50.f, GetFieldRadius()), 0.55f, 0.3f);
}
