// Fill out your copyright notice in the Description page of Project Settings.


#include "Glyph/Actors/C_GlyphSummonActor.h"
#include "Glyph/Actors/C_GlyphProjectile.h"
#include "AbilitySystemComponent.h"
#include "Ability/C_AttributeSet.h"
#include "Ability/C_Tags.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameplayEffect.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "GlyphLog.h"

AC_GlyphSummonActor::AC_GlyphSummonActor()
{
	PrimaryActorTick.bCanEverTick = true;

	//自带 ASC / AttributeSet：可受击、有生命
	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>("AbilitySystemComponent");
	AttributeSet = CreateDefaultSubobject<UC_AttributeSet>("AttributeSet");

	//默认基础形状外观（BP 子类可替换）
	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>("VisualMesh");
	MeshComponent->SetupAttachment(GetCapsuleComponent());
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MeshComponent->SetGenerateOverlapEvents(false);
	MeshComponent->SetRelativeScale3D(FVector(0.7f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded()) MeshComponent->SetStaticMesh(CubeMesh.Object);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (BasicMaterial.Succeeded()) MeshComponent->SetMaterial(0, BasicMaterial.Object);
}

UAbilitySystemComponent* AC_GlyphSummonActor::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

UAttributeSet* AC_GlyphSummonActor::GetAttributeSet() const
{
	return AttributeSet;
}

void AC_GlyphSummonActor::InitSummon(const FGlyphSummonParams& InParams, UC_GlyphBase* InOwnerGlyph, AC_BaseCharacter* InCaster, TSubclassOf<UGameplayEffect> FallbackDamageEffect)
{
	Params = InParams;
	if (!IsValid(Params.DamageEffect)) Params.DamageEffect = FallbackDamageEffect;
	OwnerGlyph = InOwnerGlyph;
	OwnerCharacter = InCaster;
	SummonMode = Params.Mode;

	//召唤体初始化继承施法者阵营
	if (IsValid(InCaster)) TeamId = InCaster->GetTeamId();

	//自带 ASC / AttributeSet：可受击、有生命
	if (IsValid(AbilitySystemComponent))
	{
		AbilitySystemComponent->InitAbilityActorInfo(this, this);
	}
	if (UC_AttributeSet* Attributes = Cast<UC_AttributeSet>(GetAttributeSet()))
	{
		const float MaxHealth = FMath::Max(1.f, Params.MaxHealth);
		Attributes->SetMaxHealth(MaxHealth);
		Attributes->SetHealth(MaxHealth);
	}
}

void AC_GlyphSummonActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bFinished) return;

	Age += DeltaSeconds;
	switch (Params.Mode)
	{
	case EGlyphSummonMode::Charge: TickCharge(DeltaSeconds); break;
	case EGlyphSummonMode::Turret: TickTurret(DeltaSeconds); break;
	case EGlyphSummonMode::Taunt:  TickTaunt(DeltaSeconds); break;
	default: break;
	}
}

void AC_GlyphSummonActor::HandleDeath(UClass* MarkedGlyphClass)
{
	//被摧毁：L3 嘲讽泥偶爆炸（半径 2m / 5 点）
	if (Params.ExplodeOnDeathRadius > 0.f)
	{
		if (UC_GlyphBase* G = OwnerGlyph.Get())
		{
			G->ApplyAreaDamage(GetActorLocation(), Params.ExplodeOnDeathRadius, Params.ExplodeOnDeathDamage, Params.Attribute, Params.DamageEffect);
		}
		//灰盒美术（§8.1 D4）：被毁爆炸表现钩子
		BP_OnVisualEvent(FName(TEXT("Explode")));
	}
	FinishSummon();
}

TArray<AActor*> AC_GlyphSummonActor::CollectHostiles(float Radius) const
{
	if (UC_GlyphBase* G = OwnerGlyph.Get())
	{
		return G->FindHostilesInRange(GetActorLocation(), Radius);
	}

	//退路：按施法者阵营过滤
	TArray<AActor*> Results;
	AC_BaseCharacter* Caster = OwnerCharacter.Get();
	UWorld* World = GetWorld();
	if (!IsValid(Caster) || !IsValid(World)) return Results;

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);
	QueryParams.AddIgnoredActor(Caster);
	FCollisionResponseParams ResponseParams;
	ResponseParams.CollisionResponse.SetAllChannels(ECR_Ignore);
	ResponseParams.CollisionResponse.SetResponse(ECC_Pawn, ECR_Block);

	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByChannel(Overlaps, GetActorLocation(), FQuat::Identity, ECC_Pawn,
		FCollisionShape::MakeSphere(FMath::Max(1.f, Radius)), QueryParams, ResponseParams);
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AC_BaseCharacter* Character = Cast<AC_BaseCharacter>(Overlap.GetActor());
		if (IsValid(Character) && Caster->IsHostileTo(Character))
		{
			Results.AddUnique(Character);
		}
	}
	return Results;
}

void AC_GlyphSummonActor::TickCharge(float DeltaSeconds)
{
	//索敌（按距离最近）
	const TArray<AActor*> Hostiles = CollectHostiles(Params.TargetSearchRadius);
	AActor* Target = Hostiles.Num() > 0 ? Hostiles[0] : nullptr;
	if (!IsValid(Target))
	{
		//无目标 IdleExpire 后消失
		IdleTime += DeltaSeconds;
		if (IdleTime >= Params.IdleExpire) FinishSummon();
		return;
	}
	IdleTime = 0.f;

	FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
	ToTarget.Z = 0.f;
	const float Distance = ToTarget.Size();
	if (Distance <= KINDA_SMALL_NUMBER) return;
	const FVector Direction = ToTarget / Distance;

	//冲撞（12m/s，带碰撞扫掠）
	const float Step = FMath::Max(0.f, Params.ChargeSpeed * DeltaSeconds);
	if (!SetActorLocation(GetActorLocation() + Direction * Step, /*bSweep*/true))
	{
		//撞墙消失
		FinishSummon();
		return;
	}
	SetActorRotation(FRotator(0.f, Direction.Rotation().Yaw, 0.f));

	//接触判定：命中结算一次，L3 首次撞击分裂，随后消失
	constexpr float ContactDistance = 110.f;
	if (FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) <= ContactDistance)
	{
		ApplySummonDamage(Target);
		//灰盒美术（§8.1 D4）：冲撞命中表现钩子
		BP_OnVisualEvent(FName(TEXT("Hit")));
		SpawnSplitCharges();
		FinishSummon();
	}
}

void AC_GlyphSummonActor::SpawnSplitCharges()
{
	if (Params.SplitCount <= 0) return;
	UC_GlyphBase* G = OwnerGlyph.Get();
	if (!IsValid(G)) return;

	for (int32 Index = 0; Index < Params.SplitCount; ++Index)
	{
		FGlyphSummonParams Split = Params;
		Split.Mode = EGlyphSummonMode::Charge;
		Split.Location = GetActorLocation();
		const float AngleDeg = (360.f / static_cast<float>(Params.SplitCount)) * Index;
		Split.Forward = Params.Forward.RotateAngleAxis(AngleDeg, FVector::UpVector);
		Split.TargetSearchRadius = Params.SplitSearchRadius;
		Split.Damage = Params.SplitDamage;
		Split.IdleExpire = Params.SplitIdleExpire;
		Split.SplitCount = 0;
		G->SpawnSummon(Split);
	}
}

void AC_GlyphSummonActor::TickTurret(float DeltaSeconds)
{
	//每 VolleyInterval 齐射一轮
	VolleyTimer += DeltaSeconds;
	if (VolleyTimer >= Params.VolleyInterval)
	{
		VolleyTimer -= Params.VolleyInterval;
		FireVolley();
	}
	if (Age >= Params.Duration) FinishSummon();
}

void AC_GlyphSummonActor::FireVolley()
{
	UC_GlyphBase* G = OwnerGlyph.Get();
	if (!IsValid(G)) return;

	const TArray<AActor*> Candidates = CollectHostiles(Params.TargetSearchRadius);
	if (Candidates.Num() == 0) return;

	//灰盒美术（§8.1 D4）：齐射表现钩子
	BP_OnVisualEvent(FName(TEXT("Fire")));

	//每臂 1 枚投射物：目标按 DistributeTargets（先每候选 1 个，多余随机分配到已有目标）
	const TArray<AActor*> Targets = G->DistributeTargets(Candidates, FMath::Max(1, Params.Arms));
	for (AActor* Target : Targets)
	{
		if (!IsValid(Target)) continue;
		FVector Direction = Target->GetActorLocation() - GetActorLocation();
		Direction.Z = 0.f;
		if (!Direction.Normalize()) Direction = GetActorForwardVector();

		FGlyphProjectileParams Projectile;
		Projectile.Motion = EGlyphProjectileMotion::Linear;
		Projectile.Origin = GetActorLocation() + Direction * 60.f;
		Projectile.Direction = Direction;
		Projectile.Speed = Params.ProjectileSpeed;
		Projectile.Range = Params.ProjectileRange;
		Projectile.Size = FVector(0.6f, 0.6f, 0.6f);
		Projectile.Damage = Params.Damage;
		Projectile.Attribute = Params.Attribute;
		Projectile.DamageEffect = Params.DamageEffect;
		Projectile.PenetrateCount = 0;
		G->SpawnProjectile(Projectile);
	}
}

void AC_GlyphSummonActor::TickTaunt(float DeltaSeconds)
{
	TauntTimer += DeltaSeconds;
	if (TauntTimer >= 0.25f)
	{
		TauntTimer = 0.f;
		ApplyTauntPulse();
	}
	if (Age >= Params.Duration) FinishSummon();
}

void AC_GlyphSummonActor::ApplyTauntPulse()
{
	//嘲讽半径内敌人施加 Taunted（嘲讽体 = 本召唤物；0.5s 刷新）
	for (AActor* Hostile : CollectHostiles(Params.TauntRadius))
	{
		if (AC_BaseCharacter* Enemy = Cast<AC_BaseCharacter>(Hostile))
		{
			Enemy->SetTaunt(this, 0.5f);
		}
	}
}

void AC_GlyphSummonActor::ApplySummonDamage(AActor* Target)
{
	if (!IsValid(Target)) return;
	if (UC_GlyphBase* G = OwnerGlyph.Get())
	{
		G->ApplyDamageToTarget(Target, Params.Damage, Params.Attribute, Params.DamageEffect);
		return;
	}
	ApplyFallbackDamage(Target);
}

void AC_GlyphSummonActor::ApplyFallbackDamage(AActor* Target)
{
	if (!IsValid(Target) || !IsValid(Params.DamageEffect)) return;
	AC_BaseCharacter* TargetCharacter = Cast<AC_BaseCharacter>(Target);
	if (!IsValid(TargetCharacter)) return;
	UAbilitySystemComponent* ASC = TargetCharacter->GetAbilitySystemComponent();
	if (!IsValid(ASC)) return;

	FGameplayEffectContextHandle ContextHandle = ASC->MakeEffectContext();
	ContextHandle.AddSourceObject(this);
	FGameplayEffectSpecHandle SpecHandle = ASC->MakeOutgoingSpec(Params.DamageEffect, 1.f, ContextHandle);
	if (!SpecHandle.IsValid() || !SpecHandle.Data.IsValid()) return;

	UAbilitySystemBlueprintLibrary::AssignTagSetByCallerMagnitude(SpecHandle, CTags::Datas::Damage, FMath::Max(0.f, Params.Damage));
	FGameplayTag ElementTag;
	switch (Params.Attribute)
	{
	case EGlyphAttribute::Fire:  ElementTag = CTags::Datas::Elements::Fire; break;
	case EGlyphAttribute::Water: ElementTag = CTags::Datas::Elements::Water; break;
	case EGlyphAttribute::Wind:  ElementTag = CTags::Datas::Elements::Wind; break;
	case EGlyphAttribute::Soil:  ElementTag = CTags::Datas::Elements::Soil; break;
	default: break;
	}
	if (ElementTag.IsValid()) SpecHandle.Data->AddDynamicAssetTag(ElementTag);
	ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
}

void AC_GlyphSummonActor::FinishSummon()
{
	if (bFinished) return;
	bFinished = true;
	//灰盒美术（§8.1 D4）：消失表现钩子
	BP_OnVisualEvent(FName(TEXT("Expire")));
	Destroy();
}
