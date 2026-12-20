// Fill out your copyright notice in the Description page of Project Settings.


#include "Glyph/Actors/C_GlyphProjectile.h"
#include "Glyph/Actors/C_GlyphDust.h"
#include "Character/C_BaseCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "GameplayEffect.h"
#include "GlyphLog.h"

namespace
{
	//12 枚：指定朝向的盒内敌对角色（十字判定用；调用方再做阵营过滤）
	void OverlapHostilesInBox(UWorld* World, const FVector& Center, const FQuat& Rot, const FVector& Extent, const AActor* IgnoreActor, TArray<AActor*>& Out)
	{
		if (!IsValid(World)) return;
		FCollisionQueryParams QueryParams;
		if (IsValid(IgnoreActor)) QueryParams.AddIgnoredActor(IgnoreActor);
		FCollisionResponseParams ResponseParams;
		ResponseParams.CollisionResponse.SetAllChannels(ECR_Ignore);
		ResponseParams.CollisionResponse.SetResponse(ECC_Pawn, ECR_Block);

		TArray<FOverlapResult> Overlaps;
		World->OverlapMultiByChannel(Overlaps, Center, Rot, ECC_Pawn, FCollisionShape::MakeBox(Extent), QueryParams, ResponseParams);
		for (const FOverlapResult& Overlap : Overlaps)
		{
			if (AC_BaseCharacter* Character = Cast<AC_BaseCharacter>(Overlap.GetActor()))
			{
				Out.AddUnique(Character);
			}
		}
	}
}

AC_GlyphProjectile::AC_GlyphProjectile()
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

void AC_GlyphProjectile::InitProjectile(const FGlyphProjectileParams& InParams, UC_GlyphBase* InGlyph, AC_BaseCharacter* InOwnerCharacter)
{
	Params = InParams;
	if (IsValid(InGlyph)) Glyph = TWeakObjectPtr<UC_GlyphBase>(InGlyph);
	OwnerCharacter = InOwnerCharacter;

	Damage = Params.Damage;
	DamageAttribute = Params.Attribute;
	FireSpeed = Params.Speed;
	Motion = Params.Motion;
	CollisionShape = Params.CollisionShape;

	Direction = Params.Direction;
	Direction.Z = 0.f;
	if (!Direction.Normalize())
	{
		Direction = FVector::ForwardVector;
	}

	RemainingPenetrations = Params.PenetrateCount;
	OrbitAngle = Params.OrbitAngle;

	if (IsValid(MeshComponent))
	{
		MeshComponent->SetRelativeScale3D(FVector(FMath::Max(0.05f, Params.Size.X), FMath::Max(0.05f, Params.Size.Y), FMath::Max(0.05f, Params.Size.Z)));
	}

	SetActorLocationAndRotation(Params.Origin, Direction.Rotation());

	//环绕物立即落到环绕轨道上
	if (Params.Motion == EGlyphProjectileMotion::Orbit && IsValid(OwnerCharacter.Get()))
	{
		const FVector Offset = FVector(Params.OrbitRadius, 0.f, 0.f).RotateAngleAxis(OrbitAngle, FVector::UpVector);
		SetActorLocationAndRotation(OwnerCharacter->GetActorLocation() + Offset, Offset.Rotation());
	}
}

float AC_GlyphProjectile::GetHitRadius() const
{
	return 50.f * FMath::Max(0.05f, Params.Size.X);
}

void AC_GlyphProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bExpired) return;

	Age += DeltaSeconds;

	//生存上限：Duration > 0 时生效；Orbit 缺省 3s；Linear / Homing / Boomerang 由射程决定
	if (Params.Duration > 0.f && Age >= Params.Duration) { Expire(); return; }
	if (Params.Motion == EGlyphProjectileMotion::Orbit && Params.Duration <= 0.f && Age >= 3.f) { Expire(); return; }

	switch (Params.Motion)
	{
	case EGlyphProjectileMotion::Orbit:
		TickOrbit(DeltaSeconds);
		break;
	case EGlyphProjectileMotion::Boomerang:
		TickBoomerang(DeltaSeconds);
		break;
	case EGlyphProjectileMotion::Linear:
	case EGlyphProjectileMotion::Homing:
	default:
		TickLinearOrHoming(DeltaSeconds);
		break;
	}
}

void AC_GlyphProjectile::TickLinearOrHoming(float DeltaSeconds)
{
	if (Params.Motion == EGlyphProjectileMotion::Homing)
	{
		AActor* Target = Params.TargetActor.Get();
		if (!IsValid(Target))
		{
			if (UC_GlyphBase* G = Glyph.Get())
			{
				Target = G->FindNearestHostile(GetActorLocation(), FMath::Max(Params.Range, 2000.f) + 20000.f);
				if (IsValid(Target)) Params.TargetActor = Target;
			}
		}
		if (IsValid(Target))
		{
			const FVector To = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal();
			if (!To.IsNearlyZero())
			{
				Direction = FMath::VInterpTo(Direction, To, DeltaSeconds, 8.f).GetSafeNormal();
			}
		}
	}

	//子步不超过命中半径，防止高速投射物穿透目标
	const float StepLength = FMath::Max(1.f, GetHitRadius());
	float Remaining = Params.Speed * DeltaSeconds;
	while (Remaining > KINDA_SMALL_NUMBER && !bExpired && !bPendingDestroy)
	{
		const float MoveDist = FMath::Min(Remaining, StepLength);
		Remaining -= MoveDist;
		MoveStep(MoveDist);
		if (bExpired) return;
		if (Traveled >= Params.Range)
		{
			Expire();
			return;
		}
	}
	if (bPendingDestroy && !bExpired) Expire();
}

void AC_GlyphProjectile::TickBoomerang(float DeltaSeconds)
{
	const float StepLength = FMath::Max(1.f, GetHitRadius());
	float Remaining = Params.Speed * DeltaSeconds;
	while (Remaining > KINDA_SMALL_NUMBER && !bExpired && !bPendingDestroy)
	{
		const float MoveDist = FMath::Min(Remaining, StepLength);
		Remaining -= MoveDist;

		//飞出 Range 后折返；返程清空命中记录（去程、返程各可命中同目标 1 次）
		if (!bReturning && Traveled + MoveDist >= Params.Range)
		{
			bReturning = true;
			Direction = -Direction;
			LastHitTime.Reset();
			ReturnTraveled = 0.f;
		}

		MoveStep(MoveDist);
		if (bExpired) return;

		if (bReturning)
		{
			ReturnTraveled += MoveDist;
			const AActor* OwnerActor = OwnerCharacter.Get();
			const float OwnerDist = IsValid(OwnerActor)
				? FVector::Dist(GetActorLocation(), OwnerActor->GetActorLocation())
				: TNumericLimits<float>::Max();
			if (ReturnTraveled >= Params.Range || OwnerDist <= GetHitRadius())
			{
				Expire();
				return;
			}
		}
	}
	if (bPendingDestroy && !bExpired) Expire();
}

void AC_GlyphProjectile::TickOrbit(float DeltaSeconds)
{
	AActor* OwnerActor = OwnerCharacter.Get();
	if (!IsValid(OwnerActor))
	{
		Expire();
		return;
	}

	OrbitAngle += Params.OrbitAngleSpeed * DeltaSeconds;
	OrbitAngle = FMath::Wrap(OrbitAngle, 0.f, 360.f);

	const FVector Offset = FVector(Params.OrbitRadius, 0.f, 0.f).RotateAngleAxis(OrbitAngle, FVector::UpVector);
	const FVector NewLocation = OwnerActor->GetActorLocation() + Offset;
	SetActorLocationAndRotation(NewLocation, Offset.Rotation());

	CheckHits(NewLocation);
	if (bPendingDestroy && !bExpired) Expire();
}

void AC_GlyphProjectile::MoveStep(float MoveDistance)
{
	const FVector From = GetActorLocation();
	const FVector To = From + Direction * MoveDistance;

	if (!Params.bIgnoreObstacle && IsBlockedByObstacle(From, To))
	{
		Expire();
		return;
	}

	SetActorLocationAndRotation(To, Direction.Rotation());
	Traveled += MoveDistance;
	CheckHits(To);
	if (bPendingDestroy && !bExpired) Expire();
}

bool AC_GlyphProjectile::IsBlockedByObstacle(const FVector& From, const FVector& To) const
{
	UWorld* World = GetWorld();
	if (!IsValid(World)) return false;

	TArray<FHitResult> Hits;
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);
	if (AActor* OwnerActor = OwnerCharacter.Get()) QueryParams.AddIgnoredActor(OwnerActor);
	World->LineTraceMultiByChannel(Hits, From, To, ECC_Visibility, QueryParams);
	for (const FHitResult& Hit : Hits)
	{
		if (!IsValid(Hit.GetActor())) continue;
		//角色由敌我判定处理，这里的阻挡只看世界几何体
		if (Hit.GetActor()->IsA<APawn>()) continue;
		return true;
	}
	return false;
}

int32 AC_GlyphProjectile::CheckHits(const FVector& Center)
{
	UC_GlyphBase* G = Glyph.Get();
	UWorld* World = GetWorld();
	if (!IsValid(G) || !IsValid(World)) return 0;

	//12 枚（P1）：火属性投射物命中判定附带粉尘球（引爆粉尘不算命中）
	if (Params.Attribute == EGlyphAttribute::Fire)
	{
		CheckDustHits(Center);
	}

	TArray<AActor*> Targets;
	const float HitRadius = GetHitRadius();
	if (Params.CollisionShape == EGlyphProjectileShape::Cross)
	{
		//十字判定 = 两条正交盒（沿飞行方向 / 侧向 90°）
		const FQuat ForwardRot = Direction.Rotation().Quaternion();
		const FQuat SideRot = (Direction.Rotation() + FRotator(0.f, 90.f, 0.f)).Quaternion();
		const FVector Extent(HitRadius * 2.f, FMath::Max(10.f, HitRadius * 0.4f), FMath::Max(10.f, HitRadius * 0.4f));
		OverlapHostilesInBox(World, Center, ForwardRot, Extent, this, Targets);
		OverlapHostilesInBox(World, Center, SideRot, Extent, this, Targets);
	}
	else
	{
		Targets = G->FindHostilesInSphere(Center, HitRadius);
	}

	const double Now = World->GetTimeSeconds();
	int32 HitCount = 0;
	for (AActor* Target : Targets)
	{
		if (!IsValid(Target) || !G->IsHostileActor(Target)) continue;

		const TWeakObjectPtr<AActor> Key(Target);
		if (Params.HitInterval > 0.f)
		{
			const double* Last = LastHitTime.Find(Key);
			if (Last && Now - *Last < Params.HitInterval) continue;
		}
		LastHitTime.FindOrAdd(Key) = Now;

		HandleHit(Target);
		++HitCount;
		if (bPendingDestroy || bExpired) break;
	}
	return HitCount;
}

void AC_GlyphProjectile::CheckDustHits(const FVector& Center)
{
	UC_GlyphBase* G = Glyph.Get();
	UWorld* World = GetWorld();
	if (!IsValid(G) || !IsValid(World)) return;

	//先收集再引爆，避免引爆销毁粉尘时打断迭代
	const float HitRadius = GetHitRadius();
	TArray<AC_GlyphDust*> HitDusts;
	for (TActorIterator<AC_GlyphDust> It(World); It; ++It)
	{
		AC_GlyphDust* Dust = *It;
		if (!IsValid(Dust) || Dust->IsTriggered()) continue;

		const float R = Dust->GetDustRadius();
		bool bOverlap = false;
		if (Params.CollisionShape == EGlyphProjectileShape::Cross)
		{
			const FVector Offset = Dust->GetActorLocation() - Center;
			const FVector Local = Direction.Rotation().Quaternion().UnrotateVector(Offset);
			const float ArmExtent = HitRadius * 2.f + R;
			const float ThinExtent = R + HitRadius * 0.4f;
			bOverlap = (FMath::Abs(Local.X) <= ArmExtent && FMath::Abs(Local.Y) <= ThinExtent && FMath::Abs(Local.Z) <= ThinExtent)
				|| (FMath::Abs(Local.X) <= ThinExtent && FMath::Abs(Local.Y) <= ArmExtent && FMath::Abs(Local.Z) <= ThinExtent);
		}
		else
		{
			const float Reach = HitRadius + R;
			bOverlap = FVector::DistSquared(Center, Dust->GetActorLocation()) <= Reach * Reach;
		}

		if (bOverlap) HitDusts.Add(Dust);
	}

	const TSubclassOf<UGameplayEffect> Effect = IsValid(Params.DamageEffect) ? Params.DamageEffect : G->DefaultDamageEffect;
	for (AC_GlyphDust* Dust : HitDusts)
	{
		if (!IsValid(Dust)) continue;
		//引爆粉尘不算命中：不触发 OnHit、不扣穿透次数、不记 HitInterval、不销毁
		G->ApplyDamageToTarget(Dust, Params.Damage, EGlyphAttribute::Fire, Effect);
	}
}

void AC_GlyphProjectile::HandleHit(AActor* Target)
{
	UC_GlyphBase* G = Glyph.Get();
	if (!IsValid(Target) || !IsValid(G)) return;

	const TSubclassOf<UGameplayEffect> Effect = IsValid(Params.DamageEffect) ? Params.DamageEffect : G->DefaultDamageEffect;
	G->ApplyDamageToTarget(Target, Params.Damage, Params.Attribute, Effect);

	//命中击退
	if (Params.KnockbackDistance > 0.f)
	{
		FVector KnockDir = Direction;
		if (Params.Motion == EGlyphProjectileMotion::Orbit && IsValid(OwnerCharacter.Get()))
		{
			KnockDir = Target->GetActorLocation() - OwnerCharacter->GetActorLocation();
		}
		KnockDir.Z = 0.f;
		G->ApplyKnockback(Target, KnockDir.GetSafeNormal(), Params.KnockbackDistance, Params.KnockbackDuration, 0.f);
	}

	if (Params.OnHit) Params.OnHit(Target, Target->GetActorLocation());

	//灰盒美术（§8.1 D4）：命中表现钩子
	BP_OnVisualEvent(FName(TEXT("Hit")));

	//穿透次数：0 = 命中销毁；-1 = 无限；N = 额外穿透 N 次
	if (RemainingPenetrations == 0)
	{
		bPendingDestroy = true;
	}
	else if (RemainingPenetrations > 0)
	{
		--RemainingPenetrations;
	}
}

void AC_GlyphProjectile::Expire()
{
	if (bExpired) return;
	bExpired = true;
	//灰盒美术（§8.1 D4）：消失表现钩子
	BP_OnVisualEvent(FName(TEXT("Expire")));
	TFunction<void(FVector)> OnExpiredCallback = MoveTemp(Params.OnExpired);
	if (OnExpiredCallback) OnExpiredCallback(GetActorLocation());
	Destroy();
}
