// Fill out your copyright notice in the Description page of Project Settings.


#include "Glyph/Actors/C_GlyphField.h"
#include "Glyph/Actors/C_GlyphDust.h"
#include "Character/C_BaseCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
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
