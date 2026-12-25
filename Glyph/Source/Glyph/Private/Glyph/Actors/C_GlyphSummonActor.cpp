// Fill out your copyright notice in the Description page of Project Settings.


#include "Glyph/Actors/C_GlyphSummonActor.h"
#include "Glyph/Actors/C_GlyphProjectile.h"
#include "Glyph/VFX/GreyVfx.h"
#include "AbilitySystemComponent.h"
#include "Ability/C_AttributeSet.h"
#include "Ability/C_Tags.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameplayEffect.h"
#include "Materials/MaterialInstanceDynamic.h"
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

	//灰盒美术（C++ 实现）：模式标记（Charge 前向锥 / Turret 顶部 1~3 球 / Taunt 脚下环）与血条（默认隐藏，按 SummonMode 显示）
	static ConstructorHelpers::FObjectFinder<UStaticMesh> MarkerSphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> MarkerConeMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> MarkerPlaneMesh(TEXT("/Engine/BasicShapes/Plane.Plane"));
	auto SetupMarker = [](UStaticMeshComponent* Marker, UStaticMesh* MarkerMesh)
	{
		Marker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Marker->SetGenerateOverlapEvents(false);
		Marker->SetCastShadow(false);
		Marker->SetVisibility(false);
		if (IsValid(MarkerMesh)) Marker->SetStaticMesh(MarkerMesh);
	};

	ConeMarker = CreateDefaultSubobject<UStaticMeshComponent>("ConeMarker");
	ConeMarker->SetupAttachment(GetCapsuleComponent());
	SetupMarker(ConeMarker, MarkerConeMesh.Succeeded() ? MarkerConeMesh.Object : nullptr);

	ArmOrb0 = CreateDefaultSubobject<UStaticMeshComponent>("ArmOrb0");
	ArmOrb0->SetupAttachment(GetCapsuleComponent());
	SetupMarker(ArmOrb0, MarkerSphereMesh.Succeeded() ? MarkerSphereMesh.Object : nullptr);
	ArmOrb1 = CreateDefaultSubobject<UStaticMeshComponent>("ArmOrb1");
	ArmOrb1->SetupAttachment(GetCapsuleComponent());
	SetupMarker(ArmOrb1, MarkerSphereMesh.Succeeded() ? MarkerSphereMesh.Object : nullptr);
	ArmOrb2 = CreateDefaultSubobject<UStaticMeshComponent>("ArmOrb2");
	ArmOrb2->SetupAttachment(GetCapsuleComponent());
	SetupMarker(ArmOrb2, MarkerSphereMesh.Succeeded() ? MarkerSphereMesh.Object : nullptr);

	TauntRing = CreateDefaultSubobject<UStaticMeshComponent>("TauntRing");
	TauntRing->SetupAttachment(GetCapsuleComponent());
	SetupMarker(TauntRing, MarkerPlaneMesh.Succeeded() ? MarkerPlaneMesh.Object : nullptr);

	HealthBarBack = CreateDefaultSubobject<UStaticMeshComponent>("HealthBarBack");
	HealthBarBack->SetupAttachment(GetCapsuleComponent());
	SetupMarker(HealthBarBack, CubeMesh.Succeeded() ? CubeMesh.Object : nullptr);
	HealthBarFill = CreateDefaultSubobject<UStaticMeshComponent>("HealthBarFill");
	HealthBarFill->SetupAttachment(GetCapsuleComponent());
	SetupMarker(HealthBarFill, CubeMesh.Succeeded() ? CubeMesh.Object : nullptr);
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

	//ASC 初始化、血量与外观放到 BeginPlay（SpawnActorDeferred 阶段 ASC 尚未收集 AttributeSet，在此 SetMaxHealth 会 ensure 且不生效）
}

void AC_GlyphSummonActor::BeginPlay()
{
	Super::BeginPlay();

	if (IsValid(AbilitySystemComponent))
	{
		AbilitySystemComponent->InitAbilityActorInfo(this, this);
	}

	//仅嘲讽泥偶需要生命值（可被摧毁 / L3 被毁爆炸）；冲撞与投石泥偶不设血量、不显示血条
	if (Params.Mode == EGlyphSummonMode::Taunt)
	{
		if (UC_AttributeSet* Attributes = Cast<UC_AttributeSet>(GetAttributeSet()))
		{
			//此时 ASC 已完成 InitializeComponent 收集 AttributeSet，Init* 直接写基础值
			const float MaxHealth = FMath::Max(1.f, Params.MaxHealth);
			Attributes->InitMaxHealth(MaxHealth);
			Attributes->InitHealth(MaxHealth);
		}
	}

	//体型：按等级 小 / 中 / 大（Actor 缩放，外观与胶囊一起缩放）
	SetActorScale3D(FVector(FMath::Clamp(Params.BodyScale, 0.1f, 3.f)));

	//灰盒美术（C++ 实现）：默认灰盒外观（组件已注册后统一构建）
	ApplyDefaultVisual();
}

void AC_GlyphSummonActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bFinished) return;

	Age += DeltaSeconds;
	UpdateVisual(DeltaSeconds);
	switch (Params.Mode)
	{
	case EGlyphSummonMode::Charge: TickCharge(DeltaSeconds); break;
	case EGlyphSummonMode::Turret: TickTurret(DeltaSeconds); break;
	case EGlyphSummonMode::Taunt:  TickTaunt(DeltaSeconds); break;
	default: break;
	}
}

void AC_GlyphSummonActor::HandleDeath(const FGlyphKillSource& KillSource)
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

	//撞击结算：命中伤害一次，L3 首次撞击分裂，随后销毁自身
	auto DoImpact = [this, Target]()
	{
		ApplySummonDamage(Target);
		//灰盒美术（§8.1 D4）：冲撞命中表现钩子
		BP_OnVisualEvent(FName(TEXT("Hit")));
		SpawnSplitCharges();
		FinishSummon();
	};
	constexpr float ContactDistance = 110.f;

	//已贴身：直接结算（先于扫掠判定，避免被目标胶囊挡住扫掠而直接消失、不造成伤害）
	if (Distance <= ContactDistance)
	{
		DoImpact();
		return;
	}

	//冲撞（12m/s，带碰撞扫掠）
	const float Step = FMath::Max(0.f, Params.ChargeSpeed * DeltaSeconds);
	if (!SetActorLocation(GetActorLocation() + Direction * Step, /*bSweep*/true))
	{
		//被挡：紧贴目标则按撞击结算；否则视为撞墙消失
		if (FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) <= ContactDistance + 100.f)
		{
			DoImpact();
		}
		else
		{
			FinishSummon();
		}
		return;
	}
	SetActorRotation(FRotator(0.f, Direction.Rotation().Yaw, 0.f));

	//移动后接触判定
	if (FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) <= ContactDistance)
	{
		DoImpact();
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
		Split.BodyScale = Params.BodyScale * 0.6f;   //小撞击：明显小于本体（避免被看成"没销毁"）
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

	//齐射：每个手臂同时发射 1 枚（共 Arms 枚）；目标按 DistributeTargets 分配（候选不足时多余手臂补发到已有目标）
	//各臂从自己的手臂点（顶部小球位置）出弹，避免多臂同点同向叠在一起看起来只有 1 发
	const int32 Arms = FMath::Clamp(GetSummonArms(), 1, 3);
	const TArray<AActor*> Targets = G->DistributeTargets(Candidates, Arms);
	for (int32 ArmIndex = 0; ArmIndex < Targets.Num(); ++ArmIndex)
	{
		AActor* Target = Targets[ArmIndex];
		if (!IsValid(Target)) continue;

		const FVector LocalArmOffset(0.f, (ArmIndex - (Arms - 1) * 0.5f) * 32.f, 66.f);
		const FVector ArmOrigin = GetActorLocation() + GetActorTransform().TransformVector(LocalArmOffset);
		FVector Direction = Target->GetActorLocation() - ArmOrigin;
		Direction.Z = 0.f;
		if (!Direction.Normalize()) Direction = GetActorForwardVector();

		FGlyphProjectileParams Projectile;
		Projectile.Motion = EGlyphProjectileMotion::Linear;
		Projectile.Origin = ArmOrigin + Direction * 40.f;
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

//---- 灰盒美术（C++ 实现）：默认外观与表现（替代 BP_GlyphSummon_Grey） ----

void AC_GlyphSummonActor::ApplyDefaultVisual()
{
	const FLinearColor Soil = GreyVfx::GetElementColor(EGlyphAttribute::Soil);
	BodyMIDs.Reset();

	auto ApplyBodyMID = [this, &Soil](UStaticMeshComponent* MeshComp, float EmissiveBoost)
	{
		if (!IsValid(MeshComp)) return;
		if (UMaterialInstanceDynamic* MID = GreyVfx::MakeGreyMID(MeshComp, EGreyMaterialKind::Opaque, Soil, 1.f, EmissiveBoost))
		{
			BodyMIDs.Add(MID);
		}
	};

	ApplyBodyMID(MeshComponent, 2.2f);

	const float HalfHeight = IsValid(GetCapsuleComponent()) ? GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() : 88.f;

	//模式标记：Charge = 前向锥；Turret = 顶部按手臂数显示 1~3 个小球；Taunt = 脚下环（Scale = 2×TauntRadius/100）
	if (Params.Mode == EGlyphSummonMode::Charge)
	{
		if (IsValid(ConeMarker))
		{
			ConeMarker->SetVisibility(true);
			//Cone 默认沿 +Z：Pitch -90 朝前（+X）
			ConeMarker->SetRelativeLocation(FVector(55.f, 0.f, 0.f));
			ConeMarker->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
			ConeMarker->SetRelativeScale3D(FVector(0.35f));
			ApplyBodyMID(ConeMarker, 2.2f);
		}
	}
	else if (Params.Mode == EGlyphSummonMode::Turret)
	{
		UStaticMeshComponent* Orbs[3] = { ArmOrb0, ArmOrb1, ArmOrb2 };
		const int32 Arms = FMath::Clamp(GetSummonArms(), 1, 3);
		for (int32 Index = 0; Index < 3; ++Index)
		{
			if (!IsValid(Orbs[Index]) || Index >= Arms) continue;
			Orbs[Index]->SetVisibility(true);
			Orbs[Index]->SetRelativeLocation(FVector(0.f, (Index - (Arms - 1) * 0.5f) * 32.f, 66.f));
			Orbs[Index]->SetRelativeScale3D(FVector(0.36f));
			ApplyBodyMID(Orbs[Index], 2.6f);
		}
	}
	else if (Params.Mode == EGlyphSummonMode::Taunt)
	{
		if (IsValid(TauntRing))
		{
			const float RingScale = 2.f * FMath::Max(50.f, Params.TauntRadius) / 100.f;
			TauntRing->SetVisibility(true);
			TauntRing->SetRelativeLocation(FVector(0.f, 0.f, -HalfHeight + 5.f));
			TauntRing->SetRelativeScale3D(FVector(RingScale, RingScale, 1.f));
			GreyVfx::MakeRadialMID(TauntRing, Soil, 0.5f, 1.f, 0.94f, 1.f, 2.f);
		}
	}

	//头顶血条：只有嘲讽泥偶有生命值（冲撞 / 投石泥偶不显示血条）
	if (Params.Mode == EGlyphSummonMode::Taunt)
	{
		if (IsValid(HealthBarBack))
		{
			HealthBarBack->SetVisibility(true);
			HealthBarBack->SetRelativeLocation(FVector(0.f, 0.f, HalfHeight + 30.f));
			HealthBarBack->SetRelativeScale3D(FVector(0.9f, 0.12f, 0.04f));
			GreyVfx::MakeGreyMID(HealthBarBack, EGreyMaterialKind::Opaque, FLinearColor(0.04f, 0.04f, 0.04f), 1.f, 0.2f);
		}
		if (IsValid(HealthBarFill))
		{
			HealthBarFill->SetVisibility(true);
			HealthBarFill->SetRelativeLocation(FVector(0.f, 0.f, HalfHeight + 31.f));
			HealthBarFill->SetRelativeScale3D(FVector(0.86f, 0.08f, 0.05f));
			FillMID = GreyVfx::MakeGreyMID(HealthBarFill, EGreyMaterialKind::Opaque, FLinearColor(0.2f, 0.9f, 0.25f), 1.f, 1.5f);
		}
		bHealthBarVisible = true;
	}
}

void AC_GlyphSummonActor::UpdateVisual(float DeltaSeconds)
{
	if (BodyMIDs.Num() == 0) return;

	const FLinearColor Soil = GreyVfx::GetElementColor(EGlyphAttribute::Soil);

	//受击闪白计时
	if (HitFlashTime > 0.f) HitFlashTime = FMath::Max(0.f, HitFlashTime - DeltaSeconds);

	//血条 + 受击检测（血量下降 → 0.12s 闪白）；只有带血条的嘲讽泥偶处理
	if (bHealthBarVisible)
	{
		if (const UC_AttributeSet* Attributes = Cast<UC_AttributeSet>(GetAttributeSet()))
		{
			const float MaxHealth = FMath::Max(1.f, Attributes->GetMaxHealth());
			const float Health = Attributes->GetHealth();
			if (LastHealth < 0.f) LastHealth = Health;
			if (Health < LastHealth - KINDA_SMALL_NUMBER) HitFlashTime = 0.12f;
			LastHealth = Health;

			const float Fraction = FMath::Clamp(Health / MaxHealth, 0.f, 1.f);
			if (IsValid(HealthBarFill))
			{
				const float HalfHeight = IsValid(GetCapsuleComponent()) ? GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() : 88.f;
				HealthBarFill->SetRelativeScale3D(FVector(FMath::Max(0.001f, 0.86f * Fraction), 0.08f, 0.05f));
				HealthBarFill->SetRelativeLocation(FVector(-43.f + 43.f * Fraction, 0.f, HalfHeight + 31.f));
			}
			if (IsValid(FillMID))
			{
				//绿→红
				FillMID->SetVectorParameterValue(TEXT("Color"),
					FLinearColor::LerpUsingHSV(FLinearColor(1.f, 0.15f, 0.1f), FLinearColor(0.2f, 0.9f, 0.25f), Fraction));
			}
		}
	}

	const bool bFlash = HitFlashTime > 0.f;
	if (bFlash != bHitFlashActive)
	{
		bHitFlashActive = bFlash;
		const FLinearColor Color = bFlash ? FLinearColor(1.f, 1.f, 1.f) : Soil;
		const float EmissiveBoost = bFlash ? 6.f : 2.2f;
		for (UMaterialInstanceDynamic* MID : BodyMIDs)
		{
			if (!IsValid(MID)) continue;
			MID->SetVectorParameterValue(TEXT("Color"), Color);
			MID->SetScalarParameterValue(TEXT("EmissiveBoost"), EmissiveBoost);
		}
	}
}

void AC_GlyphSummonActor::BP_OnVisualEvent_Implementation(FName EventName)
{
	if (!GreyVfx::IsEnabled()) return;
	UWorld* World = GetWorld();
	if (!IsValid(World)) return;

	const FLinearColor Soil = GreyVfx::GetElementColor(EGlyphAttribute::Soil);
	if (EventName == FName(TEXT("Fire")))
	{
		//齐射：顶部 HitSpark
		GreyVfx::SpawnHitSpark(World, GetActorLocation() + FVector(0.f, 0.f, 70.f), Soil, 1.f);
	}
	else if (EventName == FName(TEXT("Hit")))
	{
		//冲撞命中：小 Burst
		GreyVfx::SpawnBurst(World, GreyVfx::GetGroundPoint(this), Soil, 120.f, 0.5f, 0.3f);
	}
	else if (EventName == FName(TEXT("Explode")))
	{
		//被毁爆炸：Burst 200 + HitSpark
		GreyVfx::SpawnBurst(World, GreyVfx::GetGroundPoint(this), Soil, 200.f, 0.6f, 0.35f);
		GreyVfx::SpawnHitSpark(World, GetActorLocation(), Soil, 1.5f);
	}
}
