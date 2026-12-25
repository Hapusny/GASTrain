// Fill out your copyright notice in the Description page of Project Settings.


#include "Enemy/C_SmallMobCharacter.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "AIController.h"
#include "Ability/C_AttributeSet.h"
#include "Ability/C_Tags.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Enemy/C_EnemyHealthBar.h"
#include "Enemy/C_SmallMobProjectile.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Glyph/VFX/GreyVfx.h"
#include "GlyphLog.h"
#include "Kismet/GameplayStatics.h"
#include "Map/C_GameMode.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Player/C_PlayerCharacter.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const TCHAR* GetModeName(ESmallMobAttackMode Mode)
	{
		switch (Mode)
		{
		case ESmallMobAttackMode::Melee:   return TEXT("Melee");
		case ESmallMobAttackMode::Ranged:  return TEXT("Ranged");
		case ESmallMobAttackMode::Charger: return TEXT("Charger");
		case ESmallMobAttackMode::Bomber:  return TEXT("Bomber");
		default:                           return TEXT("Unknown");
		}
	}

	const TCHAR* const ShapeCube = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* const ShapeSphere = TEXT("/Engine/BasicShapes/Sphere.Sphere");
	const TCHAR* const ShapeCylinder = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	const TCHAR* const ShapeCone = TEXT("/Engine/BasicShapes/Cone.Cone");

	FLinearColor Lighten(const FLinearColor& Color, float Whiten)
	{
		const float W = FMath::Clamp(Whiten, 0.f, 1.f);
		return FLinearColor(FMath::Lerp(Color.R, 1.f, W), FMath::Lerp(Color.G, 1.f, W), FMath::Lerp(Color.B, 1.f, W), 1.f);
	}
}

AC_SmallMobCharacter::AC_SmallMobCharacter()
{
	//固定行为用 Tick 状态机 + 几何体外观，不需要行为树；
	//需要一个轻量 AIController 让 CharacterMovement 消费移动输入
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = AAIController::StaticClass();
	bUseControllerRotationYaw = false;

	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->bOrientRotationToMovement = false;
	}

	//默认伤害与初始化 GE；BP 可覆盖
	static ConstructorHelpers::FClassFinder<UGameplayEffect> DamageEffectFinder(TEXT("/Game/Game/AbilitySystem/Effect/GE_Damage"));
	if (DamageEffectFinder.Succeeded())AttackDamageEffect = DamageEffectFinder.Class;

	static ConstructorHelpers::FClassFinder<UGameplayEffect> InitEffectFinder(TEXT("/Game/Game/AbilitySystem/Effect/Test/GE_Init"));
	if (InitEffectFinder.Succeeded())InitialAttributesEffect = InitEffectFinder.Class;

	//远程投射物默认类（BP 可覆盖；之前 BP_C_Mob_Ranged 未配 ProjectileClass 导致远程小怪不射击）
	ProjectileClass = AC_SmallMobProjectile::StaticClass();

	//敌人开发：几何体外观部件（引擎 BasicShapes + 灰盒 Opaque 材质；BeginPlay 按类型配置，默认隐藏）
	auto MakeMeshPart = [this](const TCHAR* PartName) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(PartName);
		Part->SetupAttachment(GetCapsuleComponent());
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetVisibility(false);
		return Part;
	};
	BodyMeshComponent = MakeMeshPart(TEXT("BodyMesh"));
	FrontMeshComponent = MakeMeshPart(TEXT("FrontMesh"));
	TopMeshComponent = MakeMeshPart(TEXT("TopMesh"));
	AccentMeshComponentA = MakeMeshPart(TEXT("AccentMeshA"));
	AccentMeshComponentB = MakeMeshPart(TEXT("AccentMeshB"));
	PounceOrbComponent = MakeMeshPart(TEXT("PounceOrb"));

	//敌人开发：头顶血条（纯 C++ 控件树，屏幕空间；原 BP 敌人的血条在 BP 组件里，C++ 小怪类默认没有）
	HealthWidgetComponent = CreateDefaultSubobject<UWidgetComponent>(TEXT("HealthWidgetComponent"));
	HealthWidgetComponent->SetupAttachment(GetCapsuleComponent());
	EnemyHealthBar::Configure(HealthWidgetComponent, FVector(0.f, 0.f, 130.f), FVector2D(110.f, 12.f));
}

void AC_SmallMobCharacter::BeginPlay()
{
	Super::BeginPlay();

	ApplyInitialAttributes();

	//不用骨骼网格：隐藏 skeletal mesh，改用几何体外观
	if (USkeletalMeshComponent* SkelMesh = GetMesh())
	{
		SkelMesh->SetVisibility(false);
	}
	ApplyGeometryAppearance();

	//头顶血条：拿到控件实例并跟随 Health / MaxHealth 变化
	EnemyHealthBar::Bind(this, HealthWidgetComponent);

	if (UWorld* World = GetWorld())
	{
		NextAttackTime = World->GetTimeSeconds() + FMath::Max(0.1f, AttackInterval);
	}
	State = EMobState::Chase;
	StateTime = 0.f;

	UE_LOG(LogGlyph, Log, TEXT("%s small mob ready: Mode=%s Interval=%.2f Damage=%.1f Speed=%.0f"),
		*GetNameSafe(this), GetModeName(AttackMode), AttackInterval, AttackDamage,
		IsValid(GetCharacterMovement()) ? GetCharacterMovement()->MaxWalkSpeed : 0.f);
}

void AC_SmallMobCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	//自爆引信中（含被击杀后的延迟引爆）：即使 0 血也要走完引信
	if (State == EMobState::Fuse)
	{
		TickFuse(DeltaSeconds);
		return;
	}

	const UC_AttributeSet* Attributes = Cast<UC_AttributeSet>(GetAttributeSet());
	if (IsValid(Attributes) && Attributes->GetMaxHealth() > 0.f && Attributes->GetHealth() <= 0.f)
	{
		return;
	}

	StateTime += DeltaSeconds;

	AC_PlayerCharacter* Target = FindPlayer();
	if (!IsValid(Target))return;

	FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
	ToTarget.Z = 0.f;
	const float Distance = ToTarget.Size();
	const FVector Direction = Distance > KINDA_SMALL_NUMBER ? ToTarget / Distance : GetActorForwardVector();

	switch (State)
	{
	case EMobState::Windup:
		TickWindup(DeltaSeconds, Target, Distance, Direction);
		break;
	case EMobState::Pounce:
		TickPounce(DeltaSeconds, Target);
		break;
	case EMobState::Charge:
		TickCharge(DeltaSeconds, Target);
		break;
	case EMobState::Recover:
	case EMobState::Stagger:
		FaceDirection(Direction, DeltaSeconds);
		if (StateTime >= StateDuration) EnterState(EMobState::Chase);
		break;
	case EMobState::Chase:
	default:
		TickChase(DeltaSeconds, Target, Distance, Direction);
		break;
	}
}

void AC_SmallMobCharacter::HandleDeath(const FGlyphKillSource& KillSource)
{
	//自爆囊泡：被击杀也要先走完引信再爆炸（保留击杀归因，爆炸后真正死亡）
	if (AttackMode == ESmallMobAttackMode::Bomber && bExplodeOnKilled && !bExploded)
	{
		PendingKillSource = KillSource;
		bHasPendingKill = true;
		EnterFuse();
		return;
	}
	Super::HandleDeath(KillSource);
}

void AC_SmallMobCharacter::EnterState(EMobState NewState, float Duration)
{
	State = NewState;
	StateTime = 0.f;
	StateDuration = FMath::Max(0.f, Duration);
}

void AC_SmallMobCharacter::FaceDirection(const FVector& Direction, float DeltaSeconds)
{
	if (Direction.IsNearlyZero()) return;
	const FRotator DesiredRotation(0.f, Direction.Rotation().Yaw, 0.f);
	const FRotator NewRotation = FMath::RInterpTo(GetActorRotation(), DesiredRotation, DeltaSeconds, TurnInterpSpeed);
	SetActorRotation(FRotator(0.f, NewRotation.Yaw, 0.f));
}

void AC_SmallMobCharacter::TickChase(float DeltaSeconds, AC_PlayerCharacter* Target, float Distance, const FVector& Direction)
{
	UWorld* World = GetWorld();
	const double Now = IsValid(World) ? World->GetTimeSeconds() : 0.0;

	float MoveInput = 0.f;
	switch (AttackMode)
	{
	case ESmallMobAttackMode::Melee:
		if (Distance > MeleeRange + MoveTolerance) MoveInput = 1.f;
		break;
	case ESmallMobAttackMode::Ranged:
		if (Distance > RangedPreferredRange) MoveInput = 1.f;
		else if (Distance < RangedMinRange) MoveInput = -1.f;
		break;
	case ESmallMobAttackMode::Charger:
		if (Distance > ChargeTriggerRange) MoveInput = 1.f;
		break;
	case ESmallMobAttackMode::Bomber:
		if (Distance > ExplodeTriggerRange) MoveInput = 1.f;
		break;
	default:
		break;
	}

	if (!FMath::IsNearlyZero(MoveInput)) AddMovementInput(Direction, MoveInput);

	//群体分离：远离附近同伴（只影响移动输入，不改变朝向）
	const FVector Separation = ComputeSeparation();
	if (!Separation.IsNearlyZero()) AddMovementInput(Separation, 1.f);

	FaceDirection(Direction, DeltaSeconds);

	//进入前摇 / 引信
	switch (AttackMode)
	{
	case ESmallMobAttackMode::Melee:
		if (Distance <= MeleeRange + MoveTolerance && Now >= NextAttackTime)
		{
			EnterState(EMobState::Windup, WindupTime);
			//前摇预警（统一红色）：前方扇形（半径 = 扑击最远距离）
			if (GreyVfx::IsEnabled() && IsValid(World))
			{
				GreyVfx::SpawnArc(this, WarningColor, MeleePounceDistance, 80.f, 0.5f, FMath::Max(0.05f, WindupTime));
			}
		}
		break;
	case ESmallMobAttackMode::Ranged:
		if (Now >= NextAttackTime && Distance >= RangedMinRange - MoveTolerance && Distance <= RangedPreferredRange + MoveTolerance)
		{
			EnterState(EMobState::Windup, WindupTime);
			//瞄准预警（统一红色）：从自身到目标的一条细线
			if (GreyVfx::IsEnabled() && IsValid(World))
			{
				const FVector From = GetActorLocation() + FVector(0.f, 0.f, 20.f);
				GreyVfx::SpawnBeamAt(World, From, Target->GetActorLocation(), WarningColor, 12.f, 0.55f, FMath::Max(0.05f, WindupTime));
			}
		}
		break;
	case ESmallMobAttackMode::Charger:
		if (Distance <= ChargeTriggerRange && Now >= NextAttackTime)
		{
			//锁定方向：前摇期间不再跟踪（侧移可躲）
			LockedChargeDir = Direction;
			EnterState(EMobState::Windup, WindupTime);
			//冲锋直线预警（统一红色）：从当前位置沿锁定方向 ChargeDistance 的直线
			if (GreyVfx::IsEnabled() && IsValid(World))
			{
				const FVector Ground = GreyVfx::GetGroundPoint(this, 10.f);
				GreyVfx::SpawnBeamAt(World, Ground, Ground + LockedChargeDir * ChargeDistance, WarningColor, 40.f, 0.4f, FMath::Max(0.05f, WindupTime));
			}
		}
		break;
	case ESmallMobAttackMode::Bomber:
		if (Distance <= ExplodeTriggerRange)
		{
			EnterFuse();
		}
		break;
	default:
		break;
	}
}

void AC_SmallMobCharacter::TickWindup(float DeltaSeconds, AC_PlayerCharacter* Target, float Distance, const FVector& Direction)
{
	//前摇：站定；近战 / 远程持续转向目标，冲锋不转向（方向已锁定）
	if (AttackMode != ESmallMobAttackMode::Charger)
	{
		FaceDirection(Direction, DeltaSeconds);
	}

	if (StateTime < StateDuration) return;

	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

	switch (AttackMode)
	{
	case ESmallMobAttackMode::Melee:
		//起跳前扑：锁定方向（前摇期间一直面向玩家），伤害改为扑击期间身体（橙色球）碰撞
		PounceStartLocation = GetActorLocation();
		PounceDirection = Direction;
		CurrentPounceDistance = FMath::Clamp(Distance + 60.f, 120.f, MeleePounceDistance);
		bPounceHitPlayer = false;
		//扑击期间关掉 CharacterMovement（避免重力/落地判定和抛物线路程打架），落地时恢复 Walking
		if (UCharacterMovementComponent* Movement = GetCharacterMovement())
		{
			Movement->StopMovementImmediately();
			Movement->SetMovementMode(MOVE_None);
		}
		if (IsValid(PounceOrbComponent)) PounceOrbComponent->SetVisibility(true);
		EnterState(EMobState::Pounce);
		break;

	case ESmallMobAttackMode::Ranged:
		FireProjectile(Target);
		NextAttackTime = Now + FMath::Max(0.05f, AttackInterval);
		EnterState(EMobState::Recover, RecoverTime);
		break;

	case ESmallMobAttackMode::Charger:
		ChargeStartLocation = GetActorLocation();
		bChargeHitPlayer = false;
		//冲锋碰撞球（橙色半透明球包裹身体，代表冲锋的攻击碰撞；Charge 期间显示）
		if (IsValid(PounceOrbComponent)) PounceOrbComponent->SetVisibility(true);
		EnterState(EMobState::Charge);
		break;

	default:
		EnterState(EMobState::Chase);
		break;
	}
}

void AC_SmallMobCharacter::TickPounce(float DeltaSeconds, AC_PlayerCharacter* Target)
{
	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		if (IsValid(PounceOrbComponent)) PounceOrbComponent->SetVisibility(false);
		if (UCharacterMovementComponent* Movement = GetCharacterMovement()) Movement->SetMovementMode(MOVE_Walking);
		EnterState(EMobState::Chase);
		return;
	}

	const float Duration = FMath::Max(0.05f, MeleePounceDuration);
	const float T = FMath::Clamp(StateTime / Duration, 0.f, 1.f);

	//抛物线位移：水平匀速前扑 + 竖直 4T(1-T) 弧线（最高点 = MeleePounceHeight，落地回到起跳高度）
	const FVector Desired(
		PounceStartLocation.X + PounceDirection.X * CurrentPounceDistance * T,
		PounceStartLocation.Y + PounceDirection.Y * CurrentPounceDistance * T,
		PounceStartLocation.Z + MeleePounceHeight * 4.f * T * (1.f - T));
	FHitResult Hit;
	SetActorLocation(Desired, true, &Hit);

	//扑击期间身体碰撞：橙色球（半径 MeleePounceRadius）碰到玩家即结算一次伤害（每扑只结算一次）
	if (!bPounceHitPlayer && IsValid(Target))
	{
		FVector ToPlayer = Target->GetActorLocation() - GetActorLocation();
		ToPlayer.Z = 0.f;
		if (ToPlayer.Size() <= MeleePounceRadius + 40.f)
		{
			bPounceHitPlayer = true;
			ApplyDamageToPlayer(Target, AttackDamage);
			if (GreyVfx::IsEnabled())
			{
				GreyVfx::SpawnHitSpark(World, Target->GetActorLocation(), BodyColor, 1.f);
			}
		}
	}

	if (T >= 1.f)
	{
		if (IsValid(PounceOrbComponent)) PounceOrbComponent->SetVisibility(false);
		if (UCharacterMovementComponent* Movement = GetCharacterMovement()) Movement->SetMovementMode(MOVE_Walking);
		NextAttackTime = World->GetTimeSeconds() + FMath::Max(0.05f, AttackInterval);
		EnterState(EMobState::Recover, RecoverTime);
	}
}

void AC_SmallMobCharacter::TickCharge(float DeltaSeconds, AC_PlayerCharacter* Target)
{
	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		if (IsValid(PounceOrbComponent)) PounceOrbComponent->SetVisibility(false);
		EnterState(EMobState::Chase);
		return;
	}

	//沿锁定方向高速推进（Sweep：撞墙 / 撞到别的怪会被挡住）
	const float Step = FMath::Max(0.f, ChargeSpeed) * DeltaSeconds;
	FHitResult Hit;
	SetActorLocation(GetActorLocation() + LockedChargeDir * Step, true, &Hit);

	//冲撞玩家：扫掠撞到玩家或进入命中半径（碰撞球半径 + 玩家胶囊半径容差），只结算一次
	if (!bChargeHitPlayer && IsValid(Target))
	{
		FVector ToPlayer = Target->GetActorLocation() - GetActorLocation();
		ToPlayer.Z = 0.f;
		const bool bBlockedByPlayer = Hit.bBlockingHit && Hit.GetActor() == Target;
		if (bBlockedByPlayer || ToPlayer.Size() <= ChargeHitRadius + 40.f)
		{
			bChargeHitPlayer = true;
			ApplyDamageToPlayer(Target, AttackDamage);
			if (GreyVfx::IsEnabled())
			{
				GreyVfx::SpawnHitSpark(World, Target->GetActorLocation(), BodyColor, 1.2f);
			}
		}
	}

	const float Traveled = FVector::Dist2D(GetActorLocation(), ChargeStartLocation);
	const bool bBlockedByWall = Hit.bBlockingHit && Hit.GetActor() != Target;
	const double Now = World->GetTimeSeconds();
	if (bBlockedByWall || bChargeHitPlayer || Traveled >= ChargeDistance)
	{
		if (IsValid(PounceOrbComponent)) PounceOrbComponent->SetVisibility(false);
		NextAttackTime = Now + FMath::Max(0.05f, AttackInterval);
		//撞墙 / 撞怪 → 长硬直；撞到人或跑完全程 → 普通后摇
		EnterState(bBlockedByWall ? EMobState::Stagger : EMobState::Recover, bBlockedByWall ? StaggerTime : RecoverTime);
		UE_LOG(LogGlyph, Verbose, TEXT("%s charge ended: %s (traveled %.0f)"),
			*GetNameSafe(this), bBlockedByWall ? TEXT("blocked") : (bChargeHitPlayer ? TEXT("hit player") : TEXT("distance")), Traveled);
	}
}

void AC_SmallMobCharacter::EnterFuse()
{
	if (State == EMobState::Fuse) return;

	EnterState(EMobState::Fuse, FuseTime);
	if (UWorld* World = GetWorld())
	{
		if (GreyVfx::IsEnabled())
		{
			//引信预警（统一红色）：从中心扩散到爆炸半径的脉冲环（时长 = 引信时长）
			GreyVfx::SpawnChargeRing(World, GreyVfx::GetGroundPoint(this, 10.f), WarningColor, ExplodeRadius, StateDuration);
		}
	}
	UE_LOG(LogGlyph, Verbose, TEXT("%s bomber fuse started (%.2fs, radius %.0f)"), *GetNameSafe(this), StateDuration, ExplodeRadius);
}

void AC_SmallMobCharacter::TickFuse(float DeltaSeconds)
{
	StateTime += DeltaSeconds;

	//引信闪烁：顶部小球明暗交替（约 0.16s 一个周期）
	if (IsValid(TopMeshMID))
	{
		const float Blink = 0.5f + 0.5f * FMath::Sin(StateTime * 2.f * PI / 0.16f);
		TopMeshMID->SetScalarParameterValue(TEXT("EmissiveBoost"), FMath::Lerp(2.f, 9.f, Blink));
	}

	if (StateTime >= StateDuration)
	{
		Explode();
	}
}

void AC_SmallMobCharacter::Explode()
{
	UWorld* World = GetWorld();

	//爆炸伤害：只伤玩家（半径内）
	AC_PlayerCharacter* Target = FindPlayer();
	if (IsValid(Target))
	{
		FVector ToPlayer = Target->GetActorLocation() - GetActorLocation();
		ToPlayer.Z = 0.f;
		if (ToPlayer.Size() <= ExplodeRadius)
		{
			ApplyDamageToPlayer(Target, AttackDamage);
		}
	}

	if (IsValid(World) && GreyVfx::IsEnabled())
	{
		GreyVfx::SpawnBurst(World, GreyVfx::GetGroundPoint(this, 10.f), BodyColor, ExplodeRadius, 0.7f, 0.35f);
	}

	UE_LOG(LogGlyph, Log, TEXT("%s bomber exploded: radius=%.0f damage=%.1f killedByPlayer=%d"),
		*GetNameSafe(this), ExplodeRadius, AttackDamage, bHasPendingKill ? 1 : 0);

	const bool bWasKilled = bHasPendingKill;
	const FGlyphKillSource KillSource = bHasPendingKill ? PendingKillSource : FGlyphKillSource();
	bExploded = true;
	//走统一死亡流程：被击杀 → 带击杀归因计入信息素；自爆 → 无来源
	Super::HandleDeath(KillSource);
}

FVector AC_SmallMobCharacter::ComputeSeparation() const
{
	FVector Push = FVector::ZeroVector;
	if (SeparationRadius <= 0.f) return Push;

	const UWorld* World = GetWorld();
	const AC_GameMode* GameMode = IsValid(World) ? Cast<AC_GameMode>(World->GetAuthGameMode()) : nullptr;
	if (!IsValid(GameMode)) return Push;

	const FVector SelfLocation = GetActorLocation();
	for (const TWeakObjectPtr<AC_EnemyBase>& Entry : GameMode->GetEnemies())
	{
		const AC_EnemyBase* Other = Entry.Get();
		if (!IsValid(Other) || Other == this) continue;

		FVector Away = SelfLocation - Other->GetActorLocation();
		Away.Z = 0.f;
		const float Dist = Away.Size();
		if (Dist >= SeparationRadius) continue;

		if (Dist <= KINDA_SMALL_NUMBER)
		{
			Away = FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), 0.f);
			if (!Away.Normalize()) Away = FVector::ForwardVector;
		}
		else
		{
			Away /= Dist;
		}
		Push += Away * (1.f - Dist / SeparationRadius);
	}

	Push.Z = 0.f;
	if (!Push.Normalize()) return FVector::ZeroVector;
	return Push;
}

void AC_SmallMobCharacter::ApplyInitialAttributes()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	UC_AttributeSet* Attributes = Cast<UC_AttributeSet>(GetAttributeSet());
	if (!IsValid(ASC) || !IsValid(Attributes))return;

	//已有 BP 初始化（MaxHealth > 0）时不重复应用
	if (Attributes->GetMaxHealth() > 0.f)return;

	if (!IsValid(InitialAttributesEffect))
	{
		UE_LOG(LogGlyph, Warning, TEXT("%s has no InitialAttributesEffect; health stays at 0"), *GetNameSafe(this));
		return;
	}

	FGameplayEffectContextHandle ContextHandle = ASC->MakeEffectContext();
	ContextHandle.AddSourceObject(this);
	ASC->ApplyGameplayEffectToSelf(InitialAttributesEffect.GetDefaultObject(), 1.f, ContextHandle);

	UE_LOG(LogGlyph, Verbose, TEXT("%s initial attributes applied: Health=%.1f/%.1f"),
		*GetNameSafe(this), Attributes->GetHealth(), Attributes->GetMaxHealth());
}

AC_PlayerCharacter* AC_SmallMobCharacter::FindPlayer()
{
	if (!TargetPlayer.IsValid())
	{
		TargetPlayer = Cast<AC_PlayerCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	}
	return TargetPlayer.Get();
}

void AC_SmallMobCharacter::ApplyDamageToPlayer(AC_PlayerCharacter* Target, float Damage)
{
	//敌人开发：统一走 AC_EnemyBase::ApplyDamageToPlayer（小怪用自己的 AttackDamageEffect / AttackAttribute）
	Super::ApplyDamageToPlayer(Target, Damage, AttackAttribute, AttackDamageEffect);
}

void AC_SmallMobCharacter::FireProjectile(AC_PlayerCharacter* Target)
{
	if (!IsValid(Target))return;

	if (!IsValid(ProjectileClass))
	{
		UE_LOG(LogGlyph, Warning, TEXT("%s is Ranged but ProjectileClass is not configured"), *GetNameSafe(this));
		return;
	}

	UWorld* World = GetWorld();
	if (!IsValid(World))return;

	const FVector SpawnLocation = GetActorLocation() + GetActorForwardVector() * 80.f + FVector(0.f, 0.f, 40.f);
	const FRotator SpawnRotation = (Target->GetActorLocation() - SpawnLocation).Rotation();

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Owner = this;
	SpawnParameters.Instigator = this;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AC_SmallMobProjectile* Projectile = World->SpawnActor<AC_SmallMobProjectile>(
		ProjectileClass, SpawnLocation, SpawnRotation, SpawnParameters);
	if (!IsValid(Projectile))return;

	Projectile->InitProjectile(AttackDamage, AttackAttribute, AttackDamageEffect, this, ProjectileSpeed, BodyColor);

	UE_LOG(LogGlyph, Verbose, TEXT("%s fired projectile at %s (Damage=%.1f)"), *GetNameSafe(this), *GetNameSafe(Target), AttackDamage);
}

//---- 敌人开发：几何体外观（引擎 BasicShapes + 灰盒 Opaque 材质染色，不依赖骨骼网格） ----

UMaterialInstanceDynamic* AC_SmallMobCharacter::ConfigureMeshPart(UStaticMeshComponent* MeshComp, const TCHAR* MeshPath, const FVector& Location,
	const FRotator& Rotation, const FVector& Scale, const FLinearColor& Color, float EmissiveBoost)
{
	if (!IsValid(MeshComp)) return nullptr;
	if (UStaticMesh* LoadedMesh = LoadObject<UStaticMesh>(nullptr, MeshPath))
	{
		MeshComp->SetStaticMesh(LoadedMesh);
	}
	MeshComp->SetRelativeLocation(Location);
	MeshComp->SetRelativeRotation(Rotation);
	MeshComp->SetRelativeScale3D(Scale);
	MeshComp->SetVisibility(true);
	return GreyVfx::MakeGreyMID(MeshComp, EGreyMaterialKind::Opaque, Color, 1.f, EmissiveBoost);
}

void AC_SmallMobCharacter::ApplyGeometryAppearance()
{
	UStaticMeshComponent* Parts[] = { BodyMeshComponent, FrontMeshComponent, TopMeshComponent, AccentMeshComponentA, AccentMeshComponentB, PounceOrbComponent };
	for (UStaticMeshComponent* Part : Parts)
	{
		if (IsValid(Part)) Part->SetVisibility(false);
	}
	TopMeshMID = nullptr;

	const FLinearColor Hot = Lighten(BodyColor, 0.45f);

	//坐标相对胶囊中心（Z=0 为胶囊中心；地面约在 -88）
	switch (AttackMode)
	{
	case ESmallMobAttackMode::Melee:
	{
		//近战·爪兵：方身 + 前伸双爪 + 头顶尖角
		ConfigureMeshPart(BodyMeshComponent, ShapeCube, FVector(0.f, 0.f, -18.f), FRotator::ZeroRotator, FVector(0.7f, 0.7f, 1.0f), BodyColor, 1.4f);
		ConfigureMeshPart(AccentMeshComponentA, ShapeCube, FVector(46.f, 22.f, 6.f), FRotator(0.f, -12.f, 0.f), FVector(0.55f, 0.12f, 0.12f), Hot, 2.5f);
		ConfigureMeshPart(AccentMeshComponentB, ShapeCube, FVector(46.f, -22.f, 6.f), FRotator(0.f, 12.f, 0.f), FVector(0.55f, 0.12f, 0.12f), Hot, 2.5f);
		ConfigureMeshPart(TopMeshComponent, ShapeCone, FVector(0.f, 0.f, 30.f), FRotator::ZeroRotator, FVector(0.34f, 0.34f, 0.42f), Hot, 2.0f);
		//扑击碰撞球（橙色半透明球包裹身体，代表攻击碰撞；默认隐藏，Pounce 期间显示）
		ConfigureAttackOrb(MeleePounceRadius);
		break;
	}
	case ESmallMobAttackMode::Ranged:
	{
		//远程·射手：细圆柱身 + 球形头 + 前伸枪管
		ConfigureMeshPart(BodyMeshComponent, ShapeCylinder, FVector(0.f, 0.f, -18.f), FRotator::ZeroRotator, FVector(0.42f, 0.42f, 1.0f), BodyColor, 1.4f);
		ConfigureMeshPart(TopMeshComponent, ShapeSphere, FVector(0.f, 0.f, 38.f), FRotator::ZeroRotator, FVector(0.34f), Hot, 2.0f);
		ConfigureMeshPart(FrontMeshComponent, ShapeCylinder, FVector(42.f, 0.f, 6.f), FRotator(-90.f, 0.f, 0.f), FVector(0.12f, 0.12f, 0.8f), Hot, 2.5f);
		break;
	}
	case ESmallMobAttackMode::Charger:
	{
		//冲锋·蛮牛：宽厚低重心方身 + 前向大撞角 + 两侧肩甲
		ConfigureMeshPart(BodyMeshComponent, ShapeCube, FVector(0.f, 0.f, -24.f), FRotator::ZeroRotator, FVector(0.95f, 0.85f, 0.72f), BodyColor, 1.4f);
		ConfigureMeshPart(FrontMeshComponent, ShapeCone, FVector(52.f, 0.f, -18.f), FRotator(-90.f, 0.f, 0.f), FVector(0.5f, 0.5f, 0.75f), Hot, 2.5f);
		ConfigureMeshPart(AccentMeshComponentA, ShapeCube, FVector(0.f, 38.f, -4.f), FRotator::ZeroRotator, FVector(0.36f, 0.28f, 0.44f), Hot, 1.8f);
		ConfigureMeshPart(AccentMeshComponentB, ShapeCube, FVector(0.f, -38.f, -4.f), FRotator::ZeroRotator, FVector(0.36f, 0.28f, 0.44f), Hot, 1.8f);
		//冲锋碰撞球（橙色半透明球包裹身体，代表冲锋的攻击碰撞；默认隐藏，Charge 期间显示）
		ConfigureAttackOrb(ChargeHitRadius);
		break;
	}
	case ESmallMobAttackMode::Bomber:
	{
		//自爆·囊泡：大球体 + 顶部引信球（引信期间闪烁）+ 两侧小囊泡
		ConfigureMeshPart(BodyMeshComponent, ShapeSphere, FVector(0.f, 0.f, -25.f), FRotator::ZeroRotator, FVector(0.95f), BodyColor, 1.5f);
		TopMeshMID = ConfigureMeshPart(TopMeshComponent, ShapeSphere, FVector(0.f, 0.f, 36.f), FRotator::ZeroRotator, FVector(0.3f), Hot, 3.f);
		ConfigureMeshPart(AccentMeshComponentA, ShapeSphere, FVector(0.f, 34.f, -38.f), FRotator::ZeroRotator, FVector(0.34f), BodyColor, 1.5f);
		ConfigureMeshPart(AccentMeshComponentB, ShapeSphere, FVector(0.f, -34.f, -38.f), FRotator::ZeroRotator, FVector(0.34f), BodyColor, 1.5f);
		break;
	}
	default:
		break;
	}
}

void AC_SmallMobCharacter::ConfigureAttackOrb(float Radius)
{
	if (!IsValid(PounceOrbComponent)) return;
	if (UStaticMesh* OrbMesh = LoadObject<UStaticMesh>(nullptr, ShapeSphere)) PounceOrbComponent->SetStaticMesh(OrbMesh);
	PounceOrbComponent->SetRelativeLocation(FVector::ZeroVector);
	PounceOrbComponent->SetRelativeRotation(FRotator::ZeroRotator);
	PounceOrbComponent->SetRelativeScale3D(FVector(FMath::Max(0.2f, Radius * 2.f / 100.f)));
	PounceOrbComponent->SetVisibility(false);
	GreyVfx::MakeGreyMID(PounceOrbComponent, EGreyMaterialKind::Unlit, FLinearColor(1.f, 0.45f, 0.1f, 1.f), 0.5f, 2.5f);
}
