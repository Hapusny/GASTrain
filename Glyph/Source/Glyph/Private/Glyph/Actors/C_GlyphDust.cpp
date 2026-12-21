// Fill out your copyright notice in the Description page of Project Settings.


#include "Glyph/Actors/C_GlyphDust.h"
#include "Glyph/VFX/GreyVfx.h"
#include "Character/C_BaseCharacter.h"
#include "AbilitySystemComponent.h"
#include "Ability/C_Tags.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameplayEffect.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "GlyphLog.h"

AC_GlyphDust::AC_GlyphDust()
{
	PrimaryActorTick.bCanEverTick = true;

	//1m 球形判定框：QueryOnly，不阻挡角色移动 / 位移 Sweep（仅 Pawn Overlap，由检测工具单独求交）
	DustSphere = CreateDefaultSubobject<USphereComponent>("DustSphere");
	RootComponent = DustSphere;
	DustSphere->InitSphereRadius(100.f);
	DustSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	DustSphere->SetCollisionObjectType(ECC_WorldDynamic);
	DustSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	DustSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	DustSphere->SetGenerateOverlapEvents(false);

	//默认基础形状外观（火色半透明球由 BP 子类替换）
	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>("Mesh");
	MeshComponent->SetupAttachment(DustSphere);
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MeshComponent->SetGenerateOverlapEvents(false);
	MeshComponent->SetRelativeScale3D(FVector(2.f)); //基础球直径 100 → 缩放 2 = 半径 100（1m）

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMesh.Succeeded()) MeshComponent->SetStaticMesh(SphereMesh.Object);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (BasicMaterial.Succeeded()) MeshComponent->SetMaterial(0, BasicMaterial.Object);

	//灰盒美术（C++ 实现）：中心自发光核（挂在外壳球下，0.35 倍直径）
	CoreMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>("CoreMesh");
	CoreMeshComponent->SetupAttachment(MeshComponent);
	CoreMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CoreMeshComponent->SetGenerateOverlapEvents(false);
	CoreMeshComponent->SetCastShadow(false);
	CoreMeshComponent->SetRelativeScale3D(FVector(0.35f));
	if (SphereMesh.Succeeded()) CoreMeshComponent->SetStaticMesh(SphereMesh.Object);

	SpawnActorType = EGlyphSpawnActorType::None;
}

void AC_GlyphDust::InitDust(const FGlyphDustParams& InParams, UC_GlyphBase* InOwnerGlyph, AC_BaseCharacter* InCaster, TSubclassOf<UGameplayEffect> FallbackDamageEffect)
{
	Params = InParams;
	if (IsValid(InOwnerGlyph)) Glyph = TWeakObjectPtr<UC_GlyphBase>(InOwnerGlyph);
	OwnerGlyph = InOwnerGlyph;
	OwnerCharacter = InCaster;
	if (!IsValid(Params.DamageEffect))
	{
		Params.DamageEffect = FallbackDamageEffect;
	}

	Damage = Params.BigDamage;
	DamageAttribute = EGlyphAttribute::Fire;

	//判定球半径 / 外观随参数
	const float Radius = FMath::Max(10.f, Params.Radius);
	if (IsValid(DustSphere))
	{
		DustSphere->SetSphereRadius(Radius);
	}
	if (IsValid(MeshComponent))
	{
		MeshComponent->SetRelativeScale3D(FVector(FMath::Max(0.05f, Radius / 50.f)));
	}
	ApplyDefaultVisual();
	SetActorLocation(Params.Location);
}

void AC_GlyphDust::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bTriggered) return;

	Age += DeltaSeconds;
	//灰盒美术（C++ 实现）：外壳呼吸 ~1s（透明度 0.2↔0.4）
	if (IsValid(BodyMID))
	{
		BodyMID->SetScalarParameterValue(TEXT("Opacity"), 0.30f + 0.10f * FMath::Sin(Age * 2.f * PI));
	}
	if (Age >= Params.Duration)
	{
		TriggerSmallExplosion();
	}
}

void AC_GlyphDust::TriggerExplosion()
{
	if (bTriggered) return;
	//引爆先置 bTriggered 再结算（A 引爆 B，B 不再引爆 A）
	bTriggered = true;
	//灰盒美术（§8.1 D4）：大爆炸表现钩子
	BP_OnVisualEvent(FName(TEXT("Explode")));
	Explode(Params.BigDamage, Params.Knockback);
	Destroy();
}

void AC_GlyphDust::TriggerSmallExplosion()
{
	if (bTriggered) return;
	bTriggered = true;
	//灰盒美术（§8.1 D4）：自然消失小爆炸表现钩子
	BP_OnVisualEvent(FName(TEXT("SmallExplode")));
	Explode(Params.SmallDamage, 0.f);
	Destroy();
}

void AC_GlyphDust::CollectHostilesInExplosion(TArray<AC_BaseCharacter*>& OutHostiles) const
{
	OutHostiles.Reset();
	AC_BaseCharacter* Caster = OwnerCharacter.Get();
	UWorld* World = GetWorld();
	if (!IsValid(Caster) || !IsValid(World)) return;

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);
	QueryParams.AddIgnoredActor(Caster);
	FCollisionResponseParams ResponseParams;
	ResponseParams.CollisionResponse.SetAllChannels(ECR_Ignore);
	ResponseParams.CollisionResponse.SetResponse(ECC_Pawn, ECR_Block);

	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByChannel(Overlaps, GetActorLocation(), FQuat::Identity, ECC_Pawn,
		FCollisionShape::MakeSphere(FMath::Max(10.f, Params.Radius)), QueryParams, ResponseParams);
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AC_BaseCharacter* Character = Cast<AC_BaseCharacter>(Overlap.GetActor());
		if (IsValid(Character) && Caster->IsHostileTo(Character))
		{
			OutHostiles.AddUnique(Character);
		}
	}
}

void AC_GlyphDust::Explode(float InDamage, float Knockback)
{
	const FVector Center = GetActorLocation();
	UC_GlyphBase* G = OwnerGlyph.Get();

	if (IsValid(G))
	{
		//爆炸 = 火属性范围伤害（半径 1m）：敌对角色 + 相交粉尘球自然连锁（ApplyAreaDamage 火属性纳入粉尘）
		G->ApplyAreaDamage(Center, Params.Radius, InDamage, EGlyphAttribute::Fire, Params.DamageEffect);
	}
	else
	{
		//退路：不依赖 Glyph 弱引用存活——用粉尘自存的归属直接结算
		TArray<AC_BaseCharacter*> Hostiles;
		CollectHostilesInExplosion(Hostiles);
		for (AC_BaseCharacter* Hostile : Hostiles)
		{
			ApplyFallbackDamage(Hostile, InDamage);
		}
		//连锁：与爆炸球相交的其他粉尘球（中心距 ≤ 爆炸半径 + 粉尘半径）
		if (UWorld* World = GetWorld())
		{
			for (TActorIterator<AC_GlyphDust> It(World); It; ++It)
			{
				AC_GlyphDust* Other = *It;
				if (!IsValid(Other) || Other == this || Other->IsTriggered()) continue;
				const float Reach = Params.Radius + Other->GetDustRadius();
				if (FVector::DistSquared(Center, Other->GetActorLocation()) <= Reach * Reach)
				{
					Other->TriggerExplosion();
				}
			}
		}
	}

	//大爆炸击退（不依赖刻印引用）
	if (Knockback > 0.f)
	{
		TArray<AC_BaseCharacter*> Hostiles;
		CollectHostilesInExplosion(Hostiles);
		for (AC_BaseCharacter* Hostile : Hostiles)
		{
			FVector Direction = Hostile->GetActorLocation() - Center;
			Direction.Z = 0.f;
			if (!Direction.Normalize()) Direction = FVector::ForwardVector;
			Hostile->ApplyKnockbackMotion(Direction, Knockback, 0.25f, 0.f);
		}
	}
}

void AC_GlyphDust::ApplyFallbackDamage(AC_BaseCharacter* Hostile, float InDamage)
{
	if (!IsValid(Hostile) || !IsValid(Params.DamageEffect)) return;
	UAbilitySystemComponent* ASC = Hostile->GetAbilitySystemComponent();
	if (!IsValid(ASC)) return;

	FGameplayEffectContextHandle ContextHandle = ASC->MakeEffectContext();
	ContextHandle.AddSourceObject(this);
	FGameplayEffectSpecHandle SpecHandle = ASC->MakeOutgoingSpec(Params.DamageEffect, 1.f, ContextHandle);
	if (!SpecHandle.IsValid() || !SpecHandle.Data.IsValid()) return;

	UAbilitySystemBlueprintLibrary::AssignTagSetByCallerMagnitude(SpecHandle, CTags::Datas::Damage, FMath::Max(0.f, InDamage));
	SpecHandle.Data->AddDynamicAssetTag(CTags::Datas::Elements::Fire);
	ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
}

//---- 灰盒美术（C++ 实现）：默认外观与表现（替代 BP_GlyphDust_Grey） ----

void AC_GlyphDust::ApplyDefaultVisual()
{
	if (!IsValid(MeshComponent)) return;

	const FLinearColor FireColor = GreyVfx::GetElementColor(EGlyphAttribute::Fire);
	BodyMID = GreyVfx::MakeGreyMID(MeshComponent, EGreyMaterialKind::Unlit, FireColor, 0.30f, 1.8f);
	if (IsValid(CoreMeshComponent))
	{
		//中心亮核：不透明、高自发光
		CoreMID = GreyVfx::MakeGreyMID(CoreMeshComponent, EGreyMaterialKind::Opaque, FireColor, 1.f, 4.f);
	}
}

void AC_GlyphDust::BP_OnVisualEvent_Implementation(FName EventName)
{
	if (!GreyVfx::IsEnabled()) return;
	UWorld* World = GetWorld();
	if (!IsValid(World)) return;

	const FLinearColor FireColor = GreyVfx::GetElementColor(EGlyphAttribute::Fire);
	FVector BurstCenter = GetActorLocation();
	if (const AC_BaseCharacter* Caster = OwnerCharacter.Get())
	{
		//贴地环放在施法者脚下
		BurstCenter.Z = GreyVfx::GetFootZ(Caster) + 10.f;
	}

	if (EventName == FName(TEXT("Explode")))
	{
		//大爆炸：Burst（半径 = 粉尘半径）+ HitSpark
		GreyVfx::SpawnBurst(World, BurstCenter, FireColor, FMath::Max(30.f, GetDustRadius()), 0.6f, 0.3f);
		GreyVfx::SpawnHitSpark(World, GetActorLocation(), FireColor, 1.5f);
	}
	else if (EventName == FName(TEXT("SmallExplode")))
	{
		//自然消失小爆炸：同 Burst、低不透明度
		GreyVfx::SpawnBurst(World, BurstCenter, FireColor, FMath::Max(30.f, GetDustRadius() * 0.8f), 0.25f, 0.3f);
	}
}
