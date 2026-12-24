// Fill out your copyright notice in the Description page of Project Settings.


#include "Enemy/C_GlyphMonsterCharacter.h"

#include "Ability/C_AttributeSet.h"
#include "Ability/C_Tags.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Abilities/GameplayAbility.h"
#include "AIController.h"
#include "BrainComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Enemy/C_EnemyHealthBar.h"
#include "GameplayEffect.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Glyph/C_GlyphBase.h"
#include "Glyph/C_GlyphInventoryComponent.h"
#include "Glyph/VFX/C_GreyFxActor.h"
#include "Glyph/VFX/GreyVfx.h"
#include "GlyphLog.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Player/C_PlayerCharacter.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    FString GetGlyphTypeName(EGlyphType Type)
    {
        const UEnum* TypeEnum = StaticEnum<EGlyphType>();
        return IsValid(TypeEnum) ? TypeEnum->GetNameStringByValue(static_cast<int64>(Type)) : TEXT("Unknown");
    }
}

AC_GlyphMonsterCharacter::AC_GlyphMonsterCharacter()
{
	//12 枚：刻印怪补开 Tick（基类移速结算 / 状态层懒过期，§3.6 / §3.7）
	PrimaryActorTick.bCanEverTick = true;

	//敌人开发：C++ 决策器需要 AI 控制器来消费移动输入（BP 可覆盖控制器类；brain 会在 BeginPlay 被停掉）
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = AAIController::StaticClass();

	//D1-1：库存组件只由玩家与刻印怪创建，小怪不持有
	GlyphInventoryComponent = CreateDefaultSubobject<UC_GlyphInventoryComponent>("GlyphInventoryComponent");

	//D3：Boss 颜色光；普通刻印怪默认关闭，由 GameMode 在 Boss 生成时点亮
	BossAuraLight = CreateDefaultSubobject<UPointLightComponent>("BossAuraLight");
	BossAuraLight->SetupAttachment(RootComponent);
	BossAuraLight->SetMobility(EComponentMobility::Movable);
	BossAuraLight->SetIntensity(0.f);
	BossAuraLight->SetAttenuationRadius(900.f);
	BossAuraLight->SetCastShadows(false);
	BossAuraLight->SetVisibility(false);

	//敌人开发：几何体外观部件（引擎 BasicShapes + 灰盒 Opaque 材质；BeginPlay 搭建，默认隐藏）
	auto MakeBossPart = [this](const TCHAR* PartName) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(PartName);
		Part->SetupAttachment(GetCapsuleComponent());
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetVisibility(false);
		return Part;
	};
	BossBodyMesh = MakeBossPart(TEXT("BossBodyMesh"));
	BossCoreMesh = MakeBossPart(TEXT("BossCoreMesh"));
	BossCrownMesh = MakeBossPart(TEXT("BossCrownMesh"));
	BossCrownMeshLeft = MakeBossPart(TEXT("BossCrownMeshLeft"));
	BossCrownMeshRight = MakeBossPart(TEXT("BossCrownMeshRight"));

	//敌人开发：头顶血条（纯 C++ 控件树，屏幕空间；原 BP 敌人靠 EnemyWidgetComponent，C++ 基类默认没有）
	HealthWidgetComponent = CreateDefaultSubobject<UWidgetComponent>(TEXT("HealthWidgetComponent"));
	HealthWidgetComponent->SetupAttachment(GetCapsuleComponent());
	EnemyHealthBar::Configure(HealthWidgetComponent, FVector(0.f, 0.f, 140.f), FVector2D(160.f, 16.f));

	//D3：Heal 门槛的短重试冷却复用技能 CD GE
	static ConstructorHelpers::FClassFinder<UGameplayEffect> SkillCDFinder(TEXT("/Game/Game/AbilitySystem/Effect/Cooldown/GE_SkillCD"));
	if (SkillCDFinder.Succeeded())SkillGateCooldownEffect = SkillCDFinder.Class;

	//敌人开发：C++ 基类自带基础生命 GE 与三槽 Ability（原只在 BP_C_EnemyCharacter 里配；
	//直接用 C++ 类当 BossClass 时靠这里的默认值，BP 仍可覆盖）
	static ConstructorHelpers::FClassFinder<UGameplayEffect> InitEffectFinder(TEXT("/Game/Game/AbilitySystem/Effect/Test/GE_Init"));
	if (InitEffectFinder.Succeeded())InitialAttributesEffect = InitEffectFinder.Class;

	static ConstructorHelpers::FClassFinder<UGameplayAbility> AttackGAFinder(TEXT("/Game/Game/AbilitySystem/Ability/BP_GA_Attack"));
	if (AttackGAFinder.Succeeded())StartupAbilities.AddUnique(AttackGAFinder.Class);
	static ConstructorHelpers::FClassFinder<UGameplayAbility> SkillGAFinder(TEXT("/Game/Game/AbilitySystem/Ability/BP_GA_Skill"));
	if (SkillGAFinder.Succeeded())StartupAbilities.AddUnique(SkillGAFinder.Class);
	static ConstructorHelpers::FClassFinder<UGameplayAbility> MoveGAFinder(TEXT("/Game/Game/AbilitySystem/Ability/BP_GA_Move"));
	if (MoveGAFinder.Succeeded())StartupAbilities.AddUnique(MoveGAFinder.Class);
}

void AC_GlyphMonsterCharacter::BeginPlay()
{
	Super::BeginPlay();

	//敌人开发：不用骨骼网格 —— 隐藏 skeletal mesh，改用几何体外观
	if (USkeletalMeshComponent* SkelMesh = GetMesh())
	{
		SkelMesh->SetVisibility(false);
	}
	ApplyBossGeometryAppearance();

	//头顶血条（生命初始化 / 层倍率 / 受击变化都会刷新）
	EnemyHealthBar::Bind(this, HealthWidgetComponent);

	//受击 → 记下时间，作为「受威胁」触发位移槽的依据
	BindOwnerDamaged([this](float RawDamage, float FinalDamage)
	{
		if (RawDamage > 0.f && IsValid(this))
		{
			if (const UWorld* World = GetWorld()) AILastDamagedTime = World->GetTimeSeconds();
		}
	});

	if (bUseCppAI)
	{
		if (!GetController())
		{
			AIControllerClass = AAIController::StaticClass();
			SpawnDefaultController();
		}
		TryStopBehaviorTree();
	}
}

void AC_GlyphMonsterCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bUseCppAI) return;
	TryStopBehaviorTree();
	TickCppAI(DeltaSeconds);
}

void AC_GlyphMonsterCharacter::TryStopBehaviorTree()
{
	if (bBehaviorTreeStopped) return;

	AAIController* AIC = Cast<AAIController>(GetController());
	if (!IsValid(AIC)) return;

	if (UBrainComponent* Brain = AIC->GetBrainComponent())
	{
		Brain->StopLogic(TEXT("CppAI"));
	}
	bBehaviorTreeStopped = true;
	UE_LOG(LogGlyph, Log, TEXT("%s boss AI: BP behavior tree stopped (C++ decision maker active)"), *GetNameSafe(this));
}

bool AC_GlyphMonsterCharacter::IsAnySlotAbilityActive() const
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (!IsValid(ASC)) return false;

	for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
	{
		if (!Spec.IsActive() || !IsValid(Spec.Ability)) continue;
		const UGameplayAbility* Ability = Spec.Ability;
		if (Ability->AbilityTags.HasTag(CTags::Abilities::Attack)
			|| Ability->AbilityTags.HasTag(CTags::Abilities::Skill)
			|| Ability->AbilityTags.HasTag(CTags::Abilities::Move))
		{
			return true;
		}
	}
	return false;
}

bool AC_GlyphMonsterCharacter::HasSlotAITag(EGlyphType SlotType, const FGameplayTag& Tag) const
{
	if (!Tag.IsValid()) return false;

	const UC_GlyphBase* Glyph = IsValid(GlyphInventoryComponent) ? GlyphInventoryComponent->GetSlotContent(SlotType) : nullptr;
	if (!IsValid(Glyph)) return false;

	//与 HUD / Heal 门槛一致：按刻印所在槽位读对应配置的 BaseTags
	const FGlyphConfigurationContext* Config = nullptr;
	switch (Glyph->GlyphType)
	{
	case EGlyphType::AttackBase:
	case EGlyphType::AttackVariant: Config = &Glyph->AttackConfiguration; break;
	case EGlyphType::SkillBase:
	case EGlyphType::SkillVariant:  Config = &Glyph->SkillConfiguration; break;
	case EGlyphType::MoveBase:
	case EGlyphType::MoveVariant:   Config = &Glyph->MoveConfiguration; break;
	default: break;
	}
	return Config != nullptr && Config->BaseTags.HasTag(Tag);
}

bool AC_GlyphMonsterCharacter::TryActivateSlotByTag(EGlyphType SlotType)
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (!IsValid(ASC)) return false;

	FGameplayTag AbilityTag;
	switch (SlotType)
	{
	case EGlyphType::AttackBase: AbilityTag = CTags::Abilities::Attack; break;
	case EGlyphType::SkillBase:  AbilityTag = CTags::Abilities::Skill; break;
	case EGlyphType::MoveBase:   AbilityTag = CTags::Abilities::Move; break;
	default: return false;
	}

	const bool bActivated = ASC->TryActivateAbilitiesByTag(AbilityTag.GetSingleTagContainer());
	if (bActivated)
	{
		UE_LOG(LogGlyph, Verbose, TEXT("%s AI cast slot %d"), *GetNameSafe(this), static_cast<int32>(SlotType));
	}
	return bActivated;
}

void AC_GlyphMonsterCharacter::FaceDirection(const FVector& Direction, float DeltaSeconds)
{
	if (Direction.IsNearlyZero()) return;
	const FRotator DesiredRotation(0.f, Direction.Rotation().Yaw, 0.f);
	const FRotator NewRotation = FMath::RInterpTo(GetActorRotation(), DesiredRotation, DeltaSeconds, 6.f);
	SetActorRotation(FRotator(0.f, NewRotation.Yaw, 0.f));
}

void AC_GlyphMonsterCharacter::TickCppAI(float DeltaSeconds)
{
	//施法中：站定不决策（位移 / 动作由刻印自己完成）
	if (IsAnySlotAbilityActive())
	{
		ResetProgressWindow();
		return;
	}

	UWorld* World = GetWorld();
	if (!IsValid(World)) return;

	const double Now = World->GetTimeSeconds();
	AC_PlayerCharacter* Target = Cast<AC_PlayerCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!IsValid(Target)) return;

	FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
	ToTarget.Z = 0.f;
	const float Distance = ToTarget.Size();
	const FVector Direction = Distance > KINDA_SMALL_NUMBER ? ToTarget / Distance : GetActorForwardVector();

	//---- 蓄势 / 基础攻击前摇：站定，时间到结算（横扫正面锁定朝向；其余继续面向玩家）----
	if (PendingAction != EBossAction::None)
	{
		ResetProgressWindow();
		if (PendingAction != EBossAction::SweepWindup) FaceDirection(Direction, DeltaSeconds);
		TickPendingAction(World, Target, Direction, Distance, Now);
		return;
	}

	FaceDirection(Direction, DeltaSeconds);

	if (Now < AICastBusyUntil)
	{
		ResetProgressWindow();
		return;
	}

	UC_GlyphInventoryComponent* Inventory = GlyphInventoryComponent;
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (!IsValid(Inventory) || !IsValid(ASC)) return;

	//七标签（GDD）；旧 Tags.AI.Range 等价于 Ranged
	static const FGameplayTag RangedTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Tags.AI.Ranged")), false);
	static const FGameplayTag LegacyRangeTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Tags.AI.Range")), false);
	static const FGameplayTag AoeTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Tags.AI.AOE")), false);
	static const FGameplayTag DashTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Tags.AI.Dash")), false);
	static const FGameplayTag EscapeTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Tags.AI.Escape")), false);
	static const FGameplayTag HealTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Tags.AI.Heal")), false);
	static const FGameplayTag SummonTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Tags.AI.Summon")), false);

	const float Tol = FMath::Max(0.f, AIApproachTolerance);
	const float SizeRangeScale = GetBossRangeScale();
	const float SweepRange = FMath::Max(50.f, BasicSweepRange * SizeRangeScale);
	const float SlamRadius = FMath::Max(50.f, BasicSlamRadius * SizeRangeScale);

	//---- 1) 位移槽触发：开局首次 / 受击（威胁）/ Dash 时玩家过远 / Escape 时玩家贴脸 ----
	const bool bThreatened = (Now - AILastDamagedTime) <= AIThreatMemory;
	const UC_GlyphBase* MoveGlyph = Inventory->GetSlotContent(EGlyphType::MoveBase);
	bool bMoveTrigger = false;
	if (IsValid(MoveGlyph) && !ASC->HasMatchingGameplayTag(CTags::Cooldowns::Move))
	{
		const bool bHasDash = HasSlotAITag(EGlyphType::MoveBase, DashTag);
		const bool bHasEscape = HasSlotAITag(EGlyphType::MoveBase, EscapeTag);
		if (!bAIMoveSlotTried) bMoveTrigger = bHasDash || bHasEscape;
		if (bThreatened && (bHasDash || bHasEscape)) bMoveTrigger = true;
		if (bHasDash && Distance >= AIRangedMax * FMath::Max(1.f, AIFarDashFactor)) bMoveTrigger = true;
		if (bHasEscape && Distance <= AIMeleeRange) bMoveTrigger = true;
	}
	if (!bAIMoveSlotTried) bAIMoveSlotTried = true;

	//---- 2) 刻印技能 / 普攻：冷却 + 标签 → 距离带 ----
	bool bSkillReady = false;
	float SkillMin = 0.f;
	float SkillMax = AIMeleeRange;
	const UC_GlyphBase* SkillGlyph = Inventory->GetSlotContent(EGlyphType::SkillBase);
	if (IsValid(SkillGlyph) && !ASC->HasMatchingGameplayTag(CTags::Cooldowns::Skill))
	{
		if (HasSlotAITag(EGlyphType::SkillBase, HealTag))
		{
			const UC_AttributeSet* Attributes = Cast<UC_AttributeSet>(GetAttributeSet());
			const bool bLowHealth = IsValid(Attributes) && Attributes->GetMaxHealth() > 0.f
				&& (Attributes->GetHealth() / Attributes->GetMaxHealth()) < HealHealthThreshold;
			if (bLowHealth)
			{
				bSkillReady = true;
				SkillMin = 0.f;
				SkillMax = FLT_MAX;   // 原地施放
			}
		}
		else if (HasSlotAITag(EGlyphType::SkillBase, RangedTag) || HasSlotAITag(EGlyphType::SkillBase, LegacyRangeTag))
		{
			bSkillReady = true;
			SkillMin = AIRangedMin;
			SkillMax = AIRangedMax;
		}
		else if (HasSlotAITag(EGlyphType::SkillBase, AoeTag))
		{
			bSkillReady = true;
			SkillMin = 0.f;
			SkillMax = AIMeleeRange + 60.f;
		}
		else if (HasSlotAITag(EGlyphType::SkillBase, SummonTag))
		{
			bSkillReady = true;
			SkillMin = 0.f;
			SkillMax = AIRangedMax;
		}
		else
		{
			//Melee 或无标签：默认近战范围释放
			bSkillReady = true;
			SkillMin = 0.f;
			SkillMax = AIMeleeRange;
		}
	}

	bool bAttackReady = false;
	float AttackMin = 0.f;
	float AttackMax = AIMeleeRange;
	const UC_GlyphBase* AttackGlyph = Inventory->GetSlotContent(EGlyphType::AttackBase);
	const bool bAttackRanged = IsValid(AttackGlyph) && (HasSlotAITag(EGlyphType::AttackBase, RangedTag) || HasSlotAITag(EGlyphType::AttackBase, LegacyRangeTag));
	if (IsValid(AttackGlyph) && !ASC->HasMatchingGameplayTag(CTags::Cooldowns::Attack))
	{
		bAttackReady = true;
		if (bAttackRanged)
		{
			AttackMin = AIRangedMin;
			AttackMax = AIRangedMax;
		}
	}

	//基础攻击（Boss 自带，不占槽）：冷却好即可，玩家进入范围才用（不主动追）
	const bool bSlamReady = Now >= BasicSlamReadyTime;
	const bool bSweepReady = Now >= BasicSweepReadyTime;

	//---- 3) 走位意图（刻印意图优先）：技能 → 位移 → 普攻；冷却中待在普攻距离带（无普攻刻印则贴近）----
	float WantMin = 0.f;
	float WantMax = AIMeleeRange;
	if (bSkillReady)
	{
		WantMin = SkillMin;
		WantMax = SkillMax;
	}
	else if (bMoveTrigger)
	{
		WantMin = 0.f;
		WantMax = FLT_MAX;
	}
	else if (bAttackReady || bAttackRanged)
	{
		WantMin = AttackMin;
		WantMax = AttackMax;
	}

	//---- 4) 走位：径向靠近 / 后撤 + 带内切向环绕 + 被挡时沿切线绕行 ----
	const FVector Tangent = FVector::CrossProduct(FVector::UpVector, Direction).GetSafeNormal();
	if (Now < AvoidUntilTime)
	{
		//避障：沿切线绕行（暂停径向 / 环绕）
		AddMovementInput(Tangent, static_cast<float>(AvoidSign));
		bHadMoveCommand = true;
	}
	else if (Distance > WantMax + Tol)
	{
		AddMovementInput(Direction, 1.f);
		bHadMoveCommand = true;
	}
	else if (Distance < WantMin - Tol)
	{
		AddMovementInput(Direction, -1.f);
		bHadMoveCommand = true;
	}
	else if (bEnableStrafe && StrafeInputScale > 0.f)
	{
		//带内：切向环绕（每 StrafeFlipMin~Max 秒换向），站桩变走位
		if (Now >= StrafeFlipTime)
		{
			StrafeSign = -StrafeSign;
			StrafeFlipTime = Now + FMath::FRandRange(FMath::Max(0.5f, StrafeFlipMin), FMath::Max(0.6f, StrafeFlipMax));
		}
		AddMovementInput(Tangent, static_cast<float>(StrafeSign) * FMath::Clamp(StrafeInputScale, 0.f, 1.f));
		bHadMoveCommand = true;
	}

	//避障检测：每 AvoidCheckInterval 秒看一次实际位移；有移动命令却几乎没动 → 被挡，切线绕行 AvoidDuration 秒
	ProgressTimer += DeltaSeconds;
	if (ProgressTimer >= FMath::Max(0.05f, AvoidCheckInterval))
	{
		const float Moved = FVector::Dist2D(GetActorLocation(), LastProgressLocation);
		if (bHadMoveCommand && Moved < AvoidStuckThreshold && Now >= AvoidUntilTime)
		{
			AvoidSign = ChooseAvoidSign(World, Tangent, Target);
			AvoidUntilTime = Now + FMath::Max(0.15f, AvoidDuration);
			UE_LOG(LogGlyph, Verbose, TEXT("%s boss blocked: sidestep %d for %.2fs"), *GetNameSafe(this), AvoidSign, AvoidDuration);
		}
		LastProgressLocation = GetActorLocation();
		ProgressTimer = 0.0;
		bHadMoveCommand = false;
	}

	//---- 5) 到位后按决策间隔从「当前在范围内的可用能力」按优先级挑一个出手 ----
	//优先级：刻印技能 > 刻印位移 > 基础震地 > 刻印普攻 > 基础横扫
	AIThinkTimer -= DeltaSeconds;
	if (AIThinkTimer > 0.0) return;

	const bool bInSkillRange = bSkillReady && Distance <= SkillMax + Tol && Distance >= SkillMin - Tol;
	const bool bInSlamRange = bSlamReady && Distance <= SlamRadius + Tol;
	const bool bInAttackRange = bAttackReady && Distance <= AttackMax + Tol && Distance >= AttackMin - Tol;
	const bool bInSweepRange = bSweepReady && Distance <= SweepRange + Tol;

	if (bInSkillRange)
	{
		AIThinkTimer = FMath::Max(0.05f, AIThinkInterval);
		StartGlyphAction(World, EGlyphType::SkillBase, Now);
		return;
	}
	if (bMoveTrigger)
	{
		AIThinkTimer = FMath::Max(0.05f, AIThinkInterval);
		StartGlyphAction(World, EGlyphType::MoveBase, Now);
		return;
	}
	if (bInSlamRange)
	{
		AIThinkTimer = FMath::Max(0.05f, AIThinkInterval);
		StartPendingAction(EBossAction::SlamWindup, Now + FMath::Max(0.05f, BasicSlamWindup));
		if (GreyVfx::IsEnabled())
		{
			//震地预警（统一红色）：从中心扩散到爆炸半径的脉冲环
			GreyVfx::SpawnChargeRing(World, GreyVfx::GetGroundPoint(this, 10.f), WarningColor, SlamRadius, FMath::Max(0.05f, BasicSlamWindup));
		}
		return;
	}
	if (bInAttackRange)
	{
		AIThinkTimer = FMath::Max(0.05f, AIThinkInterval);
		StartGlyphAction(World, EGlyphType::AttackBase, Now);
		return;
	}
	if (bInSweepRange)
	{
		AIThinkTimer = FMath::Max(0.05f, AIThinkInterval);
		PendingSweepDirection = Direction;
		SetActorRotation(FRotator(0.f, Direction.Rotation().Yaw, 0.f));   // 锁定朝向（扇形预警与命中都用这个方向）
		StartPendingAction(EBossAction::SweepWindup, Now + FMath::Max(0.05f, BasicSweepWindup));
		if (GreyVfx::IsEnabled())
		{
			//横扫预警（统一红色）：前方扇形
			GreyVfx::SpawnArc(this, WarningColor, SweepRange, BasicSweepAngle, 0.5f, FMath::Max(0.05f, BasicSweepWindup));
		}
	}
}

void AC_GlyphMonsterCharacter::StartGlyphAction(UWorld* World, EGlyphType SlotType, double Now)
{
	const float Windup = FMath::Max(0.f, BossCastWindup);
	if (Windup <= 0.f)
	{
		if (TryActivateSlotByTag(SlotType))
		{
			AICastBusyUntil = Now + FMath::Max(0.f, AICastBusyTime);
			if (SlotType == EGlyphType::MoveBase) AILastDamagedTime = -100.0;
		}
		return;
	}

	PendingAction = EBossAction::GlyphWindup;
	PendingSlot = SlotType;
	PendingActionEndTime = Now + Windup;
	if (GreyVfx::IsEnabled() && IsValid(World))
	{
		//刻印能力蓄势（统一红色）：Boss 脚下扩散环
		GreyVfx::SpawnChargeRing(World, GreyVfx::GetGroundPoint(this, 10.f), WarningColor, 150.f, Windup);
	}
}

void AC_GlyphMonsterCharacter::StartPendingAction(EBossAction Action, double EndTime)
{
	PendingAction = Action;
	PendingSlot = EGlyphType::None;
	PendingActionEndTime = EndTime;
}

void AC_GlyphMonsterCharacter::TickPendingAction(UWorld* World, AC_PlayerCharacter* Target, const FVector& Direction, float Distance, double Now)
{
	if (Now < PendingActionEndTime) return;   // 蓄势 / 前摇中：站定

	const EBossAction Action = PendingAction;
	PendingAction = EBossAction::None;

	if (Action == EBossAction::GlyphWindup)
	{
		const EGlyphType SlotType = PendingSlot;
		PendingSlot = EGlyphType::None;
		if (TryActivateSlotByTag(SlotType))
		{
			AICastBusyUntil = Now + FMath::Max(0.f, AICastBusyTime);
			if (SlotType == EGlyphType::MoveBase) AILastDamagedTime = -100.0;   // 威胁已应对
		}
		return;
	}

	const float SizeRangeScale = GetBossRangeScale();
	const float SizeDamageScale = GetBossDamageScale();
	const float Recover = FMath::Max(0.f, BasicAttackRecover);

	if (Action == EBossAction::SweepWindup)
	{
		//横扫：前方扇形（朝向在蓄势开始时已锁定）—— 玩家还在扇形内才命中（看预警侧移可躲）
		const float SweepRange = FMath::Max(50.f, BasicSweepRange * SizeRangeScale);
		const float HalfAngleRad = FMath::DegreesToRadians(FMath::Clamp(BasicSweepAngle, 1.f, 360.f) * 0.5f);
		const bool bHit = Distance <= SweepRange && FVector::DotProduct(Direction, PendingSweepDirection) >= FMath::Cos(HalfAngleRad);
		if (bHit && IsValid(Target))
		{
			ApplyDamageToPlayer(Target, BasicSweepDamage * SizeDamageScale, EGlyphAttribute::None);
			if (GreyVfx::IsEnabled() && IsValid(World))
			{
				GreyVfx::SpawnHitSpark(World, Target->GetActorLocation(), WarningColor, 1.f);
			}
		}
		BasicSweepReadyTime = Now + FMath::Max(0.1f, BasicSweepCooldown);
		AICastBusyUntil = Now + Recover;
		return;
	}

	if (Action == EBossAction::SlamWindup)
	{
		//震地：自身周围环形 —— 玩家在半径内才命中
		const float SlamRadius = FMath::Max(50.f, BasicSlamRadius * SizeRangeScale);
		if (Distance <= SlamRadius && IsValid(Target))
		{
			ApplyDamageToPlayer(Target, BasicSlamDamage * SizeDamageScale, EGlyphAttribute::None);
			if (GreyVfx::IsEnabled() && IsValid(World))
			{
				GreyVfx::SpawnHitSpark(World, Target->GetActorLocation(), WarningColor, 1.2f);
			}
		}
		if (GreyVfx::IsEnabled() && IsValid(World))
		{
			GreyVfx::SpawnBurst(World, GreyVfx::GetGroundPoint(this, 10.f), BossAccentColor, SlamRadius, 0.6f, 0.3f);
		}
		BasicSlamReadyTime = Now + FMath::Max(0.1f, BasicSlamCooldown);
		AICastBusyUntil = Now + Recover;
	}
}

int32 AC_GlyphMonsterCharacter::ChooseAvoidSign(UWorld* World, const FVector& Tangent, const AActor* Target) const
{
	if (!IsValid(World) || Tangent.IsNearlyZero()) return 1;

	const FVector Origin = GetActorLocation();
	FCollisionQueryParams QueryParams(FName(TEXT("BossAvoidProbe")), false, this);
	if (IsValid(Target)) QueryParams.AddIgnoredActor(Target);

	const float Probe = FMath::Max(50.f, AvoidProbeDistance);
	FHitResult Hit;
	const bool bBlockedPos = World->LineTraceSingleByChannel(Hit, Origin, Origin + Tangent * Probe, ECC_Visibility, QueryParams);
	const bool bBlockedNeg = World->LineTraceSingleByChannel(Hit, Origin, Origin - Tangent * Probe, ECC_Visibility, QueryParams);
	if (bBlockedPos && !bBlockedNeg) return -1;
	if (bBlockedNeg && !bBlockedPos) return 1;
	return FMath::RandBool() ? 1 : -1;
}

void AC_GlyphMonsterCharacter::ResetProgressWindow()
{
	ProgressTimer = 0.0;
	LastProgressLocation = GetActorLocation();
	bHadMoveCommand = false;
}

float AC_GlyphMonsterCharacter::GetSizeScaleValue(const TArray<float>& Scales, float Default) const
{
	const int32 Index = static_cast<int32>(BossSize);
	return Scales.IsValidIndex(Index) ? Scales[Index] : Default;
}

float AC_GlyphMonsterCharacter::GetBossMoveSpeed() const
{
	return GetSizeScaleValue(BossMoveSpeeds, 600.f);
}

float AC_GlyphMonsterCharacter::GetBossRangeScale() const
{
	return GetSizeScaleValue(BossRangeScales, 1.f);
}

float AC_GlyphMonsterCharacter::GetBossDamageScale() const
{
	return GetSizeScaleValue(BossDamageScales, 1.f);
}

float AC_GlyphMonsterCharacter::GetBossCooldownScale() const
{
	return GetSizeScaleValue(BossCooldownScales, 1.f);
}

void AC_GlyphMonsterCharacter::ModifyGlyphRunningContext(EGlyphType SlotType, UC_GlyphBase* ExecuteBase, FGlyphConfigurationContext& Context)
{
	//Boss 特异化：同一枚刻印在 Boss 手里范围更大、伤害按体型、冷却更长（且不低于 MinBossGlyphCooldown）
	const float RangeScale = GetBossRangeScale();
	const float DamageScale = GetBossDamageScale();
	const float CooldownScale = GetBossCooldownScale();

	Context.Damage *= DamageScale;
	Context.CollisionSize *= RangeScale;
	Context.SpawnActorContext.Damage *= DamageScale;
	Context.SpawnActorContext.Size *= RangeScale;
	Context.SpawnActorContext.Range *= RangeScale;
	Context.Cooldown = FMath::Max(FMath::Max(0.f, MinBossGlyphCooldown), Context.Cooldown * CooldownScale);

	UE_LOG(LogGlyph, Verbose, TEXT("%s boss glyph mods: Slot=%d RangeX=%.2f DamageX=%.2f Cooldown=%.2f"),
		*GetNameSafe(this), static_cast<int32>(SlotType), RangeScale, DamageScale, Context.Cooldown);
}

void AC_GlyphMonsterCharacter::ApplyBossGeometryAppearance()
{
	const FLinearColor BodyColor(0.3f, 0.28f, 0.38f, 1.f);
	const FLinearColor AccentColor(0.82f, 0.82f, 0.88f, 1.f);

	auto Configure = [](UStaticMeshComponent* Part, const TCHAR* MeshPath, const FVector& Location, const FRotator& Rotation,
		const FVector& Scale, const FLinearColor& Color, float EmissiveBoost) -> UMaterialInstanceDynamic*
	{
		if (!IsValid(Part)) return nullptr;
		if (UStaticMesh* LoadedMesh = LoadObject<UStaticMesh>(nullptr, MeshPath)) Part->SetStaticMesh(LoadedMesh);
		Part->SetRelativeLocation(Location);
		Part->SetRelativeRotation(Rotation);
		Part->SetRelativeScale3D(Scale);
		Part->SetVisibility(true);
		return GreyVfx::MakeGreyMID(Part, EGreyMaterialKind::Opaque, Color, 1.f, EmissiveBoost);
	};

	//坐标相对胶囊中心（Z=0；地面约 -88）：大方身 + 胸口核心 + 三根王冠角（体型缩放由 Actor Scale 负责）
	BossBodyMID = Configure(BossBodyMesh, TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(0.f, 0.f, -6.f), FRotator::ZeroRotator, FVector(1.1f, 1.0f, 1.7f), BodyColor, 1.3f);
	BossCoreMID = Configure(BossCoreMesh, TEXT("/Engine/BasicShapes/Sphere.Sphere"), FVector(52.f, 0.f, 12.f), FRotator::ZeroRotator, FVector(0.45f), AccentColor, 4.f);
	BossCrownMID = Configure(BossCrownMesh, TEXT("/Engine/BasicShapes/Cone.Cone"), FVector(0.f, 0.f, 70.f), FRotator::ZeroRotator, FVector(0.4f, 0.4f, 0.55f), AccentColor, 2.5f);
	BossCrownLeftMID = Configure(BossCrownMeshLeft, TEXT("/Engine/BasicShapes/Cone.Cone"), FVector(0.f, 30.f, 62.f), FRotator::ZeroRotator, FVector(0.28f, 0.28f, 0.4f), AccentColor, 2.5f);
	BossCrownRightMID = Configure(BossCrownMeshRight, TEXT("/Engine/BasicShapes/Cone.Cone"), FVector(0.f, -30.f, 62.f), FRotator::ZeroRotator, FVector(0.28f, 0.28f, 0.4f), AccentColor, 2.5f);
}

void AC_GlyphMonsterCharacter::UpdateBossTintVisuals(const FLinearColor& Color)
{
	//主体 = 主导色压暗；核心 / 王冠 = 主导色提亮（白热）；脚下地环 = 主导色
	const FLinearColor BodyColor(Color.R * 0.55f + 0.04f, Color.G * 0.55f + 0.04f, Color.B * 0.55f + 0.04f, 1.f);
	const FLinearColor AccentColor(FMath::Lerp(Color.R, 1.f, 0.3f), FMath::Lerp(Color.G, 1.f, 0.3f), FMath::Lerp(Color.B, 1.f, 0.3f), 1.f);
	BossAccentColor = AccentColor;

	if (IsValid(BossBodyMID)) BossBodyMID->SetVectorParameterValue(TEXT("Color"), BodyColor);
	if (IsValid(BossCoreMID))
	{
		BossCoreMID->SetVectorParameterValue(TEXT("Color"), AccentColor);
		BossCoreMID->SetScalarParameterValue(TEXT("EmissiveBoost"), 5.f);
	}
	UMaterialInstanceDynamic* CrownMIDs[] = { BossCrownMID.Get(), BossCrownLeftMID.Get(), BossCrownRightMID.Get() };
	for (UMaterialInstanceDynamic* CrownMID : CrownMIDs)
	{
		if (IsValid(CrownMID)) CrownMID->SetVectorParameterValue(TEXT("Color"), AccentColor);
	}

	//脚下主导色环（先销毁旧的；跟随本体，本体失效自动销毁）
	if (IsValid(BossGroundRing)) BossGroundRing->Destroy();
	BossGroundRing = nullptr;
	if (GreyVfx::IsEnabled() && IsValid(this) && IsValid(GetWorld()))
	{
		BossGroundRing = GreyVfx::SpawnHalo(this, Color, 190.f, 16.f, 0.35f);
	}
}

void AC_GlyphMonsterCharacter::GiveGlyph(int32 Level, TMap<TSubclassOf<UC_GlyphBase>, float> GlyphPool)
{
    const TArray<TSubclassOf<UC_GlyphBase>> SelectedGlyphs = GetMultipleRandomWeightedGlyphs(GlyphPool, Level);
    static const EGlyphType SlotTypes[] = {
        EGlyphType::AttackBase, EGlyphType::SkillBase, EGlyphType::MoveBase,
        EGlyphType::AttackVariant, EGlyphType::SkillVariant, EGlyphType::MoveVariant
    };

    TArray<FGlyphSlotAssignment> Assignments;
    Assignments.Reserve(FMath::Min(SelectedGlyphs.Num(), 6));
    for (int32 i = 0; i < SelectedGlyphs.Num() && i < 6; i++)
    {
        FGlyphSlotAssignment& Assignment = Assignments.AddDefaulted_GetRef();
        Assignment.GlyphClass = SelectedGlyphs[i];
        Assignment.SlotType = SlotTypes[i];
        Assignment.Level = 1;
    }

    UE_LOG(LogGlyph, Log, TEXT("%s GiveGlyph: Level=%d selected=%d"),
        *GetNameSafe(this), Level, SelectedGlyphs.Num());

    GiveGlyphAtSlots(Assignments);
}

void AC_GlyphMonsterCharacter::GiveGlyphAtSlots(const TArray<FGlyphSlotAssignment>& Assignments)
{
    FString SlotLog;
    for (const FGlyphSlotAssignment& Assignment : Assignments)
    {
        const UC_GlyphBase* SelectedDefault = IsValid(Assignment.GlyphClass) ? Assignment.GlyphClass->GetDefaultObject<UC_GlyphBase>() : nullptr;
        const FString SelectedID = IsValid(SelectedDefault) ? SelectedDefault->GetGlyphID().ToString() : TEXT("Invalid");
        const FString Entry = FString::Printf(TEXT("%s=%s(Lv%d)"), *GetGlyphTypeName(Assignment.SlotType), *SelectedID, Assignment.Level);
        SlotLog += SlotLog.IsEmpty() ? Entry : TEXT(", ") + Entry;
    }
    UE_LOG(LogGlyph, Log, TEXT("%s GiveGlyphAtSlots: Slots=%d [%s]"),
        *GetNameSafe(this), Assignments.Num(), *SlotLog);

    if (!IsValid(GlyphInventoryComponent))
    {
        UE_LOG(LogGlyph, Warning, TEXT("%s GiveGlyphAtSlots: GlyphInventoryComponent is invalid"), *GetNameSafe(this));
        BP_BeginInit(Assignments.Num());
        ApplyInitialAttributes();
        return;
    }

    for (const FGlyphSlotAssignment& Assignment : Assignments)
    {
        if (Assignment.SlotType == EGlyphType::None)continue;

        UC_GlyphBase* Glyph = GlyphInventoryComponent->AddGlyph(Assignment.GlyphClass);
        if (!IsValid(Glyph))continue;

        Glyph->CurrentLevel = FMath::Clamp(Assignment.Level, 1, FMath::Max(1, Glyph->MaxLevel));
        Glyph->Affixes = Assignment.Affixes;
        GlyphInventoryComponent->SetGlyphType(Glyph, Assignment.SlotType);
    }

    BP_BeginInit(Assignments.Num());

    //敌人开发：BP_BeginInit 没结算基础生命时（纯 C++ 类 / BP 未实现）用 GE_Init 兜底，否则后续 ApplyHealthScale 会因 MaxHealth=0 被忽略
    ApplyInitialAttributes();
}

void AC_GlyphMonsterCharacter::ApplyInitialAttributes()
{
    UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
    UC_AttributeSet* Attributes = Cast<UC_AttributeSet>(GetAttributeSet());
    if (!IsValid(ASC) || !IsValid(Attributes))return;

    //已有初始化（BP_BeginInit / GE_Init 已结算）时不重复应用
    if (Attributes->GetMaxHealth() > 0.f)return;

    if (!IsValid(InitialAttributesEffect))
    {
        UE_LOG(LogGlyph, Warning, TEXT("%s has no InitialAttributesEffect; health stays at 0"), *GetNameSafe(this));
        return;
    }

    FGameplayEffectContextHandle ContextHandle = ASC->MakeEffectContext();
    ContextHandle.AddSourceObject(this);
    ASC->ApplyGameplayEffectToSelf(InitialAttributesEffect.GetDefaultObject(), 1.f, ContextHandle);

    UE_LOG(LogGlyph, Log, TEXT("%s initial attributes applied by C++ fallback: Health=%.1f/%.1f"),
        *GetNameSafe(this), Attributes->GetHealth(), Attributes->GetMaxHealth());
}

void AC_GlyphMonsterCharacter::ApplyBossConfiguration(EBossSize InSize, const TArray<FGlyphSlotAssignment>& Assignments)
{
    //D1-4：先写体型，BP_BeginInit 内可直接读取用于外观/初始化
    BossSize = InSize;

    //D3：Actor 缩放任体型；颜色由 GameMode 在抗性计算后写入
    float VisualScale = 1.f;
    switch (InSize)
    {
    case EBossSize::Medium: VisualScale = 1.25f; break;
    case EBossSize::Large:  VisualScale = 1.6f; break;
    case EBossSize::Giant:  VisualScale = 2.f; break;
    case EBossSize::Small:
    default: break;
    }
    SetActorScale3D(FVector(VisualScale));

    //移速重排：Boss 移速按体型（小 600 / 中 560 / 大 530 / 巨 500）；同时写 BaseWalkSpeed 供 AC_BaseCharacter::Tick 结算
    const float MoveSpeed = GetBossMoveSpeed();
    if (UCharacterMovementComponent* Movement = GetCharacterMovement())
    {
        Movement->MaxWalkSpeed = MoveSpeed;
    }
    BaseWalkSpeed = MoveSpeed;

    UE_LOG(LogGlyph, Log, TEXT("%s boss configured: Size=%d Scale=%.2f Speed=%.0f RangeX=%.2f Slots=%d"),
        *GetNameSafe(this), static_cast<int32>(InSize), VisualScale, MoveSpeed, GetBossRangeScale(), Assignments.Num());

    GiveGlyphAtSlots(Assignments);
}

bool AC_GlyphMonsterCharacter::CanActivateGlyphSlot(EGlyphType SlotType, const UC_GlyphBase* BaseGlyph)
{
    if (!IsValid(BaseGlyph) || SlotType != EGlyphType::SkillBase)
    {
        return Super::CanActivateGlyphSlot(SlotType, BaseGlyph);
    }

    //D3：Heal 技能只在生命低于阈值时施放
    static const FGameplayTag HealTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Tags.AI.Heal")), false);
    if (!HealTag.IsValid() || !BaseGlyph->SkillConfiguration.BaseTags.HasTag(HealTag))
    {
        return true;
    }

    const UC_AttributeSet* Attributes = Cast<UC_AttributeSet>(GetAttributeSet());
    if (!IsValid(Attributes) || Attributes->GetMaxHealth() <= 0.f)
    {
        return true;
    }

    const float HealthFraction = Attributes->GetHealth() / Attributes->GetMaxHealth();
    if (HealthFraction < HealHealthThreshold)
    {
        return true;
    }

    //拒绝施放时给一个短重试冷却，避免行为树每帧重新激活
    if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
    {
        if (IsValid(SkillGateCooldownEffect))
        {
            FGameplayEffectContextHandle ContextHandle = ASC->MakeEffectContext();
            FGameplayEffectSpecHandle SpecHandle = ASC->MakeOutgoingSpec(SkillGateCooldownEffect, 1.f, ContextHandle);
            if (SpecHandle.IsValid())
            {
                UAbilitySystemBlueprintLibrary::AssignTagSetByCallerMagnitude(
                    SpecHandle, CTags::Datas::Duration, FMath::Max(0.1f, HealGateRetryCooldown));
                ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
            }
        }
    }

    const UWorld* World = GetWorld();
    const double Now = IsValid(World) ? World->GetTimeSeconds() : 0.0;
    if (Now - LastHealGateLogTime >= 2.0)
    {
        LastHealGateLogTime = Now;
        UE_LOG(LogGlyph, Verbose, TEXT("%s heal gate: Health=%.2f >= %.2f, skill cast skipped (retry %.1fs)"),
            *GetNameSafe(this), HealthFraction, HealHealthThreshold, HealGateRetryCooldown);
    }
    return false;
}

void AC_GlyphMonsterCharacter::SetBossVisualTint(const FLinearColor& Color)
{
    if (!IsValid(BossAuraLight))
    {
        UE_LOG(LogGlyph, Warning, TEXT("%s SetBossVisualTint ignored: BossAuraLight is invalid"), *GetNameSafe(this));
        return;
    }

    BossAuraLight->SetLightColor(Color);
    BossAuraLight->SetIntensity(2500.f);
    BossAuraLight->SetAttenuationRadius(900.f);
    BossAuraLight->SetVisibility(true);

    //敌人开发：几何体外观同步染成主导色（主体压暗 / 核心与王冠提亮 / 脚下地环）
    UpdateBossTintVisuals(Color);

    UE_LOG(LogGlyph, Log, TEXT("%s boss tint: R=%.2f G=%.2f B=%.2f"),
        *GetNameSafe(this), Color.R, Color.G, Color.B);
}

TArray<TSubclassOf<UC_GlyphBase>> AC_GlyphMonsterCharacter::GetMultipleRandomWeightedGlyphs(TMap<TSubclassOf<UC_GlyphBase>, float> Pool, int32 Count, bool bAllowFallback)
{
    TArray<TSubclassOf<UC_GlyphBase>> Result;
    if (Count <= 0 || Pool.Num() == 0)return Result;
    if (!bAllowFallback && Pool.Num() < Count)return Result;

    int32 ActualCount = FMath::Min(Count, Pool.Num());

    for (int32 i = 0; i < ActualCount; i++)
    {
        // 计算当前池子的总权重
        float TotalWeight = 0.0f;
        for (const auto& Pair : Pool)TotalWeight += Pair.Value;

        if (TotalWeight <= 0.0f)break;

        // 加权随机选择
        float RandomValue = FMath::FRandRange(0.0f, TotalWeight);
        float AccumulatedWeight = 0.0f;
        TSubclassOf<UC_GlyphBase> SelectedClass = nullptr;

        for (const auto& Pair : Pool)
        {
            AccumulatedWeight += Pair.Value;
            if (RandomValue <= AccumulatedWeight)
            {
                SelectedClass = Pair.Key;
                break;
            }
        }
        if (SelectedClass != nullptr)
        {
            Result.Add(SelectedClass);
            Pool.Remove(SelectedClass);
        }
    }
    return Result;
}
