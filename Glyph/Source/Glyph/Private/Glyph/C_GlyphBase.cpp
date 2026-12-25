// Fill out your copyright notice in the Description page of Project Settings.


#include "Glyph/C_GlyphBase.h"
#include "Ability/C_GameplayAbility.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Glyph/C_GlyphSpawnActor.h"
#include "Glyph/Actors/C_GlyphProjectile.h"
#include "Glyph/Actors/C_GlyphField.h"
#include "Glyph/Actors/C_GlyphDust.h"
#include "Glyph/Actors/C_GlyphSummonActor.h"
#include "Glyph/VFX/GreyVfx.h"
#include "Glyph/VFX/C_GreyFxActor.h"
#include "EngineUtils.h"
#include "Glyph/C_GlyphInventoryComponent.h"
#include "Glyph/C_FusedGlyph.h"
#include "Character/C_BaseCharacter.h"
#include "AbilitySystemComponent.h"
#include "Ability/C_AttributeSet.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Ability/C_Tags.h"
#include "GlyphLog.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "GameplayEffect.h"
#include "UObject/ConstructorHelpers.h"
#include "Algo/Sort.h"

UC_GlyphBase::UC_GlyphBase()
{
    //12 枚：冷却与默认伤害 GE 在基类构造中给默认值，EditDefaultsOnly 可被 BP 覆盖
    static ConstructorHelpers::FClassFinder<UGameplayEffect> AttackCDFinder(TEXT("/Game/Game/AbilitySystem/Effect/Cooldown/GE_AttackCD"));
    if (AttackCDFinder.Succeeded()) AttackCooldownEffect = AttackCDFinder.Class;

    static ConstructorHelpers::FClassFinder<UGameplayEffect> SkillCDFinder(TEXT("/Game/Game/AbilitySystem/Effect/Cooldown/GE_SkillCD"));
    if (SkillCDFinder.Succeeded()) SkillCooldownEffect = SkillCDFinder.Class;

    static ConstructorHelpers::FClassFinder<UGameplayEffect> MoveCDFinder(TEXT("/Game/Game/AbilitySystem/Effect/Cooldown/GE_MoveCD"));
    if (MoveCDFinder.Succeeded()) MoveCooldownEffect = MoveCDFinder.Class;

    static ConstructorHelpers::FClassFinder<UGameplayEffect> DamageFinder(TEXT("/Game/Game/AbilitySystem/Effect/GE_Damage"));
    if (DamageFinder.Succeeded()) DefaultDamageEffect = DamageFinder.Class;
}

void UC_GlyphBase::ActivateGlyph()
{
    //缓存施法者，供能力结束后生成物命中回调使用
    if (OwningAbility.IsValid())
    {
        if (AActor* Avatar = OwningAbility->GetAvatarActorFromActorInfo())
        {
            CachedAvatar = Avatar;
        }
    }

    //12 枚：连段技能延迟冷却（§3.4.1）；非连段照旧激活即冷却
    bCooldownPending = false;
    ComboStageIndex = -1;
    ++ComboGeneration;
    const TArray<float>* ComboWindows = GetActiveComboWindows();
    if (ComboWindows && ComboWindows->Num() > 0)
    {
        bCooldownPending = true;
        ComboStageIndex = 0;
    }
    else
    {
        ApplyCooldown(GlyphType);
    }

    //执行令牌自增：上一次执行的计时器 / 时间轴回调全部失效
    ++ExecutionToken;

    //12 枚：按 GlyphType + CurrentLevel 取本级对应槽时间轴；非空 → 时间轴驱动（§3.5）
    const FGlyphTimeline* Timeline = GetActiveTimeline();
    if (Timeline && !IsTimelineEmpty(*Timeline))
    {
        BroadcastCastEvent();
        StartTimeline(*Timeline);
        return;
    }

    //空时间轴（旧 BP）：仍走蓝图事件 + 蒙太奇回调结束，行为不变
    if (GlyphType == EGlyphType::AttackBase) AttackBase();
    if (GlyphType == EGlyphType::SkillBase) SkillBase();
    if (GlyphType == EGlyphType::MoveBase) MoveBase();
}

FName UC_GlyphBase::GetGlyphID() const
{
    //D0-2：GlyphID 未填时回退 GlyphName，保证 8 枚 BP 迁移期唯一性可用
    return GlyphID.IsNone() ? GlyphName : GlyphID;
}

FString UC_GlyphBase::GetDisplayName() const
{
    //融合刻印默认显示名 = 主源显示名 + "+" + 副源显示名（如 火痕+燃屑）；GlyphID 仍为合成 ID
    if (const UC_FusedGlyph* Fused = Cast<UC_FusedGlyph>(this))
    {
        if (IsValid(Fused->MainGlyph) && IsValid(Fused->SecondaryGlyph))
        {
            return FString::Printf(TEXT("%s+%s"), *Fused->MainGlyph->GetDisplayName(), *Fused->SecondaryGlyph->GetDisplayName());
        }
    }

    struct FEntry { const TCHAR* ID; const TCHAR* Name; };
    static const FEntry Entries[] = {
        { TEXT("FireScar"), TEXT("火痕") },
        { TEXT("EmberShard"), TEXT("燃屑") },
        { TEXT("Dewdrop"), TEXT("露珠") },
        { TEXT("Soak"), TEXT("浸润") },
        { TEXT("Zephyr"), TEXT("轻风") },
        { TEXT("Rift"), TEXT("间隙") },
        { TEXT("Gravel"), TEXT("沉砾") },
        { TEXT("Slab"), TEXT("岩片") },
        { TEXT("Terracotta"), TEXT("陶俑") },
        { TEXT("TideMist"), TEXT("潮雾") },
        { TEXT("Echo"), TEXT("回音") },
        { TEXT("BeaconFire"), TEXT("连烽") },
    };
    const FName OwnID = GetGlyphID();
    for (const FEntry& Entry : Entries)
    {
        if (OwnID == FName(Entry.ID))return FString(Entry.Name);
    }
    return OwnID.ToString();
}

void UC_GlyphBase::ApplyAITags(const TArray<FName>& AttackTags, const TArray<FName>& SkillTags, const TArray<FName>& MoveTags)
{
    auto AddTags = [](FGameplayTagContainer& Container, const TArray<FName>& TagNames)
    {
        for (const FName& TagName : TagNames)
        {
            const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(TagName, false);
            if (Tag.IsValid()) Container.AddTag(Tag);
        }
    };

    //三档配置（L1~L3）与 L1 镜像都写入，HUD / AI / Heal 门槛读到一致的标签
    for (FGlyphLevelConfig& LevelConfig : LevelConfigurations)
    {
        AddTags(LevelConfig.Attack.BaseTags, AttackTags);
        AddTags(LevelConfig.Skill.BaseTags, SkillTags);
        AddTags(LevelConfig.Move.BaseTags, MoveTags);
    }
    AddTags(AttackConfiguration.BaseTags, AttackTags);
    AddTags(SkillConfiguration.BaseTags, SkillTags);
    AddTags(MoveConfiguration.BaseTags, MoveTags);
}

namespace
{
    //D2-1：变位写入禁止字段按“变位+字段”只 Warning 一次，避免 AI 每帧激活刷屏
    void LogVariantWriteIgnored(const UC_GlyphBase* VariantGlyph, const TCHAR* FieldName, float OldValue, float NewValue)
    {
        static TSet<FString> WarnedKeys;
        const FString Key = FString::Printf(TEXT("%s/%s"), *VariantGlyph->GetGlyphID().ToString(), FieldName);
        if (WarnedKeys.Contains(Key)) {
            UE_LOG(LogGlyph, Verbose, TEXT("BuildRunningContext: variant %s wrote %s (%.3f -> %.3f), ignored (repeat)"),
                *VariantGlyph->GetGlyphID().ToString(), FieldName, OldValue, NewValue);
            return;
        }
        WarnedKeys.Add(Key);
        UE_LOG(LogGlyph, Warning, TEXT("BuildRunningContext: variant %s wrote %s (%.3f -> %.3f), ignored (further repeats logged at Verbose)"),
            *VariantGlyph->GetGlyphID().ToString(), FieldName, OldValue, NewValue);
    }

    //D2-1：按 §1.2 词条表应用单条词条
    void ApplyGlyphAffix(FGlyphConfigurationContext& Context, const FGlyphAffix& Affix)
    {
        switch (Affix.AffixType) {
        case EGlyphAffixType::Damage:            Context.Damage *= (1.f + Affix.Value); break;
        case EGlyphAffixType::CooldownReduction: Context.Cooldown *= (1.f - Affix.Value); break;
        case EGlyphAffixType::CollisionSize:     Context.CollisionSize *= (1.f + Affix.Value); break;
        case EGlyphAffixType::SpawnActorDamage:  Context.SpawnActorContext.Damage *= (1.f + Affix.Value); break;
        case EGlyphAffixType::EffectTime:        Context.EffectTime *= (1.f + Affix.Value); break;
        case EGlyphAffixType::MoveFactor:        Context.MoveFactor *= (1.f + Affix.Value); break;
        default: break;
        }
    }
}

void ClampConfigurationContext(FGlyphConfigurationContext& Context)
{
    //D2-1：§1.2 钳制；未使用的字段常为 0，这里按契约归一到合法范围
    auto ClampNonNegative = [](float& Value, const TCHAR* FieldName)
    {
        if (Value < 0.f) {
            UE_LOG(LogGlyph, Verbose, TEXT("ClampConfigurationContext: %s %.3f -> 0"), FieldName, Value);
            Value = 0.f;
        }
    };

    auto ClampPositiveVector = [](FVector& Value, const TCHAR* FieldName)
    {
        if (Value.X <= 0.f || Value.Y <= 0.f || Value.Z <= 0.f) {
            UE_LOG(LogGlyph, Verbose, TEXT("ClampConfigurationContext: %s (%.3f, %.3f, %.3f) -> positive"),
                FieldName, Value.X, Value.Y, Value.Z);
            Value.X = FMath::Max(Value.X, 0.01f);
            Value.Y = FMath::Max(Value.Y, 0.01f);
            Value.Z = FMath::Max(Value.Z, 0.01f);
        }
    };

    ClampNonNegative(Context.Cooldown, TEXT("Cooldown"));
    ClampNonNegative(Context.Damage, TEXT("Damage"));
    ClampPositiveVector(Context.CollisionSize, TEXT("CollisionSize"));
    ClampNonNegative(Context.SpawnActorContext.Damage, TEXT("SpawnActorContext.Damage"));
    ClampNonNegative(Context.SpawnActorContext.FireSpeed, TEXT("SpawnActorContext.FireSpeed"));
    ClampPositiveVector(Context.SpawnActorContext.Size, TEXT("SpawnActorContext.Size"));
    ClampNonNegative(Context.EffectTime, TEXT("EffectTime"));
    ClampNonNegative(Context.MoveFactor, TEXT("MoveFactor"));

    //12 枚：新增字段钳制（§3.3）
    ClampNonNegative(Context.MoveSpeedRate, TEXT("MoveSpeedRate"));
    Context.DamageReductionBonus = FMath::Clamp(Context.DamageReductionBonus, 0.f, 1.f);
    Context.IgnoreResistanceChance = FMath::Clamp(Context.IgnoreResistanceChance, 0.f, 1.f);
    ClampNonNegative(Context.SpawnActorContext.Range, TEXT("SpawnActorContext.Range"));
    ClampNonNegative(Context.SpawnActorContext.KnockbackDistance, TEXT("SpawnActorContext.KnockbackDistance"));
    for (FGlyphChargeContext& ChargeContext : Context.ChargeContexts)
    {
        ClampNonNegative(ChargeContext.KnockbackDistance, TEXT("ChargeContext.KnockbackDistance"));
    }
}

FGlyphConfigurationContext BuildRunningContext(
    const UC_GlyphBase* BaseGlyph,
    const TArray<UC_GlyphBase*>& VariantGlyphs,
    EGlyphType SlotType,
    int32 Level,
    const TArray<FGlyphAffix>& Affixes)
{
    FGlyphConfigurationContext Context;
    if (!IsValid(BaseGlyph)) {
        UE_LOG(LogGlyph, Warning, TEXT("BuildRunningContext: BaseGlyph is invalid (SlotType=%d)"), static_cast<int32>(SlotType));
        return Context;
    }

    //1. 复制本位对应功能槽的基础配置
    //12 枚：有三级配置表（LevelConfigurations）时直取本级配置，不再乘固定等级倍率；否则走旧单套配置 + 倍率
    const int32 LevelIndex = FMath::Clamp(Level, 1, 3) - 1;
    const bool bHasLevelConfig = BaseGlyph->LevelConfigurations.IsValidIndex(LevelIndex);

    if (bHasLevelConfig) {
        const FGlyphLevelConfig& LevelConfig = BaseGlyph->LevelConfigurations[LevelIndex];
        switch (SlotType) {
        case EGlyphType::AttackBase: Context = LevelConfig.Attack; break;
        case EGlyphType::SkillBase:  Context = LevelConfig.Skill;  break;
        case EGlyphType::MoveBase:   Context = LevelConfig.Move;   break;
        default:
            UE_LOG(LogGlyph, Warning, TEXT("BuildRunningContext: unsupported slot type %d for glyph %s"), static_cast<int32>(SlotType), *GetNameSafe(BaseGlyph));
            return Context;
        }
    } else {
        switch (SlotType) {
        case EGlyphType::AttackBase: Context = BaseGlyph->AttackConfiguration; break;
        case EGlyphType::SkillBase:  Context = BaseGlyph->SkillConfiguration;  break;
        case EGlyphType::MoveBase:   Context = BaseGlyph->MoveConfiguration;   break;
        default:
            UE_LOG(LogGlyph, Warning, TEXT("BuildRunningContext: unsupported slot type %d for glyph %s"), static_cast<int32>(SlotType), *GetNameSafe(BaseGlyph));
            return Context;
        }
    }

    //2. 等级缩放（旧单套配置路径：等级 1 恒等；只缩放伤害/生成物伤害/效果时间；三级表路径不缩放）
    if (!bHasLevelConfig) {
        static const float DamageMultipliers[3] = { 1.0f, 1.25f, 1.5f };
        static const float EffectTimeMultipliers[3] = { 1.0f, 1.1f, 1.2f };
        Context.Damage *= DamageMultipliers[LevelIndex];
        Context.SpawnActorContext.Damage *= DamageMultipliers[LevelIndex];
        Context.EffectTime *= EffectTimeMultipliers[LevelIndex];
    }

    //3. 词条应用（顺序保持在变位预处理之前）
    for (const FGlyphAffix& Affix : Affixes)ApplyGlyphAffix(Context, Affix);

    //4. 变位预处理（PreProcessContext 为蓝图事件，非 const）；Cooldown/BaseTags 禁止改写（MontageRate 已解禁）
    //融合路由后变位来源可以有多个，按数组顺序依次应用（融合本位：副源 → 槽位变位；融合变位：主源 → 副源）
    for (UC_GlyphBase* VariantGlyph : VariantGlyphs) {
        if (!IsValid(VariantGlyph)) continue;
        const float PreVariantCooldown = Context.Cooldown;
        const FGameplayTagContainer PreVariantBaseTags = Context.BaseTags;

        Context = VariantGlyph->PreProcessContext(SlotType, Context);

        if (!FMath::IsNearlyEqual(Context.Cooldown, PreVariantCooldown)) {
            LogVariantWriteIgnored(VariantGlyph, TEXT("Cooldown"), PreVariantCooldown, Context.Cooldown);
            Context.Cooldown = PreVariantCooldown;
        }
        if (Context.BaseTags != PreVariantBaseTags) {
            LogVariantWriteIgnored(VariantGlyph, TEXT("BaseTags"), 0.f, 0.f);
            Context.BaseTags = PreVariantBaseTags;
        }
    }

    //5. 钳制（蓄力结算在运行时完成后再调用一次）
    ClampConfigurationContext(Context);

    UE_LOG(LogGlyph, Verbose, TEXT("BuildRunningContext: Glyph=%s Slot=%d Level=%d Affixes=%d Variants=%d Damage=%.2f SpawnDamage=%.2f EffectTime=%.2f Cooldown=%.2f"),
        *BaseGlyph->GetGlyphID().ToString(), static_cast<int32>(SlotType), Level, Affixes.Num(), VariantGlyphs.Num(),
        Context.Damage, Context.SpawnActorContext.Damage, Context.EffectTime, Context.Cooldown);

    return Context;
}

FGlyphConfigurationContext BuildRunningContext(
    const UC_GlyphBase* BaseGlyph,
    const UC_GlyphBase* VariantGlyph,
    EGlyphType SlotType,
    int32 Level,
    const TArray<FGlyphAffix>& Affixes)
{
    TArray<UC_GlyphBase*> VariantGlyphs;
    if (IsValid(VariantGlyph)) VariantGlyphs.Add(const_cast<UC_GlyphBase*>(VariantGlyph));
    return BuildRunningContext(BaseGlyph, VariantGlyphs, SlotType, Level, Affixes);
}

void UC_GlyphBase::BaseEvent(EBaseEventType EventType, const FGlyphEventContext& Context)
{
    OnBaseEvent.Broadcast(EventType, Context);
}

void UC_GlyphBase::TryEndAbility()
{
    if (!OwningAbility.IsValid())return;
    UC_GameplayAbility* Ability = Cast<UC_GameplayAbility>(OwningAbility.Get());
    if (!IsValid(Ability))return;
    if (Ability->IsActive())Ability->EndAbilityFormRef();
}

void UC_GlyphBase::InitializeActorByContext(AC_GlyphSpawnActor* Actor, const FGlyphSpawnActorContext& Context)
{
    if (!IsValid(Actor))return;
    Actor->SpawnActorType = Context.SpawnType;
    Actor->Damage = Context.Damage;
    Actor->DamageAttribute = Context.DamageAttribute;
    Actor->FireSpeed = Context.FireSpeed;
    Actor->bCanPenetrate = Context.bCanPenetrate;
}

UAbilityTask_WaitGameplayEvent* UC_GlyphBase::CreateWaitGameplayEventTask(FGameplayTag EventTag, AActor* OptionalExternalTarget, bool OnlyTriggerOnce, bool OnlyMatchExact)
{
    if (!OwningAbility.IsValid() || !EventTag.IsValid())return nullptr;

    // 直接调用工厂函数生成，激活并返回
    UAbilityTask_WaitGameplayEvent* Task = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(OwningAbility.Get(), EventTag, OptionalExternalTarget, OnlyTriggerOnce, OnlyMatchExact);
    if(IsValid(Task))Task->ReadyForActivation();
    return Task;
}

UAbilityTask_PlayMontageAndWait* UC_GlyphBase::CreatePlayMontageAndWaitTask(FName TaskInstanceName, UAnimMontage* MontageToPlay, float Rate, FName StartSection, bool bStopWhenAbilityEnds, float AnimRootMotionTranslationScale, float StartTimeSeconds, bool bAllowInterruptAfterBlendOut, bool bAutoEndAbility)
{
    if (!OwningAbility.IsValid())return nullptr;

    // 直接调用工厂函数生成，激活,按需绑定默认结束ability并返回
    //12 枚：C++ 刻印传 bAutoEndAbility=false，由时间轴结束；旧 BP 默认 true 不受影响
    UAbilityTask_PlayMontageAndWait* Task = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(OwningAbility.Get(), TaskInstanceName, MontageToPlay, Rate, StartSection, bStopWhenAbilityEnds, AnimRootMotionTranslationScale, StartTimeSeconds, bAllowInterruptAfterBlendOut);
    if (IsValid(Task)) {
        Task->ReadyForActivation();
        if (bAutoEndAbility) {
            Task->OnBlendOut.AddUniqueDynamic(this, &ThisClass::TryEndAbility);
            Task->OnCancelled.AddUniqueDynamic(this, &ThisClass::TryEndAbility);
            Task->OnCompleted.AddUniqueDynamic(this, &ThisClass::TryEndAbility);
            Task->OnInterrupted.AddUniqueDynamic(this, &ThisClass::TryEndAbility);
        }
    }
    return Task;
}

TArray<AActor*> UC_GlyphBase::SpawnActor(TSubclassOf<AC_GlyphSpawnActor> ActorClass, const FGlyphSpawnActorContext& GlyphSpawnActorContext)
{
    UWorld* World = GetWorld();
    TArray<AActor*> Actors;
    if (!IsValid(World))return Actors;

    if (!IsValid(ActorClass))return Actors;

    if (!OwningAbility.IsValid()) return Actors;
    AC_BaseCharacter* Owner = Cast<AC_BaseCharacter>(OwningAbility.Get()->GetAvatarActorFromActorInfo());
    if (!IsValid(Owner))return Actors;

    //生成
    AC_GlyphSpawnActor* SpawnedActor = nullptr;

    FTransform Transform;
    if (!GlyphSpawnActorContext.bOverrideOrigin)Transform.SetLocation(Owner->GetActorLocation());
    else Transform.SetLocation(GlyphSpawnActorContext.Origin);
    Transform.SetLocation(Transform.GetLocation() + Owner->GetActorForwardVector() * GlyphSpawnActorContext.ForwardOffset + FVector(0.f, 0.f, GlyphSpawnActorContext.ElevationOffset));

    if (!GlyphSpawnActorContext.bOverrideRotation)Transform.SetRotation(Owner->GetActorRotation().Quaternion());
    else Transform.SetRotation(GlyphSpawnActorContext.Rotation);

    Transform.SetScale3D(GlyphSpawnActorContext.Size);

    switch (GlyphSpawnActorContext.SpawnType)
    {
    case EGlyphSpawnActorType::None:
        SpawnedActor = World->SpawnActorDeferred<AC_GlyphSpawnActor>(ActorClass, Transform, Owner, Owner, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        if (SpawnedActor) {
            SpawnedActor->Glyph = TWeakObjectPtr<UC_GlyphBase>(this);
            InitializeActorByContext(SpawnedActor, GlyphSpawnActorContext);

            SpawnedActor->FinishSpawning(Transform);
        }
        if (SpawnedActor) Actors.Add(SpawnedActor);
        break;

    case EGlyphSpawnActorType::Orbit:
        for (int i = 0; i < GlyphSpawnActorContext.Number; i++) {
            SpawnedActor = World->SpawnActorDeferred<AC_GlyphSpawnActor>(ActorClass, Transform, Owner, Owner, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
            if (SpawnedActor) {
                SpawnedActor->Glyph = TWeakObjectPtr<UC_GlyphBase>(this);
                InitializeActorByContext(SpawnedActor, GlyphSpawnActorContext);
                SpawnedActor->SetOrbit(GlyphSpawnActorContext.OrbitDistance, GlyphSpawnActorContext.OrbitAngleSpeed, 360.f / GlyphSpawnActorContext.Number * i);

                SpawnedActor->FinishSpawning(Transform);
            }
            if (SpawnedActor) Actors.Add(SpawnedActor);
        }
        break;
    default:
        break;
    }
    return Actors;
}

namespace
{
    //12 枚：世界阻挡检测（沿线段找第一个非 Pawn 的阻挡物；命中返回距离）
    bool FindFirstObstacleDistance(UWorld* World, const FVector& Start, const FVector& End, const AActor* IgnoredActor, float& OutDistance)
    {
        if (!IsValid(World)) return false;
        TArray<FHitResult> Hits;
        FCollisionQueryParams Params;
        if (IsValid(IgnoredActor)) Params.AddIgnoredActor(IgnoredActor);
        World->LineTraceMultiByChannel(Hits, Start, End, ECC_Visibility, Params);
        for (const FHitResult& Hit : Hits)
        {
            if (!IsValid(Hit.GetActor())) continue;
            if (Hit.GetActor()->IsA<APawn>()) continue;
            OutDistance = FVector::Dist(Start, Hit.ImpactPoint);
            return true;
        }
        return false;
    }
}

TArray<AActor*> UC_GlyphBase::SphereCollisionOverlapCheck(AActor* AvatarActor, float HitBoxRadius, float HitBoxForwardOffset, float HitBoxElevationOffset, bool bDrawDebugs)
{
    //旧 BP 兼容：保持原有行为（不限阵营；不处理障碍截断）
    return SphereCollisionOverlapCheckEx(AvatarActor, HitBoxRadius, HitBoxForwardOffset, HitBoxElevationOffset, bDrawDebugs, false, true, false);
}

TArray<AActor*> UC_GlyphBase::BoxCollisionOverlapCheck(AActor* AvatarActor, FVector BoxSize, float HitBoxForwardOffset, float HitBoxElevationOffset, bool bDrawDebugs)
{
    //旧 BP 兼容：保持原有行为（不限阵营；不处理障碍截断）
    return BoxCollisionOverlapCheckEx(AvatarActor, BoxSize, HitBoxForwardOffset, HitBoxElevationOffset, bDrawDebugs, false, true, false);
}

TArray<AActor*> UC_GlyphBase::LineCollisionHitCheck(AActor* AvatarActor, float Length, float HitBoxForwardOffset, float HitBoxElevationOffset, bool bDrawDebugs)
{
    //旧 BP 兼容：保持原有行为（不截断障碍；不限阵营）
    return LineCollisionHitCheckEx(AvatarActor, Length, HitBoxForwardOffset, HitBoxElevationOffset, bDrawDebugs, false, true, false);
}

//---- 12 枚：带阵营 / 穿透开关的新检测（§4.1 / §4.4）----

namespace
{
    //12 枚（P1）：把与判定体重叠的粉尘球并入检测结果（bIncludeDust；后续 ApplyDamageToTargets 走粉尘分支）
    void AppendDustsInSphere_Glyph(UWorld* World, const FVector& Center, float Radius, TArray<AActor*>& OutActors)
    {
        if (!IsValid(World)) return;
        for (TActorIterator<AC_GlyphDust> It(World); It; ++It)
        {
            AC_GlyphDust* Dust = *It;
            if (!IsValid(Dust) || Dust->IsTriggered()) continue;
            const float Reach = FMath::Max(0.f, Radius) + Dust->GetDustRadius();
            if (FVector::DistSquared(Center, Dust->GetActorLocation()) <= Reach * Reach) OutActors.AddUnique(Dust);
        }
    }

    void AppendDustsInBox_Glyph(UWorld* World, const FVector& Center, const FQuat& Rot, const FVector& Extent, TArray<AActor*>& OutActors)
    {
        if (!IsValid(World)) return;
        const FQuat InvRot = Rot.Inverse();
        for (TActorIterator<AC_GlyphDust> It(World); It; ++It)
        {
            AC_GlyphDust* Dust = *It;
            if (!IsValid(Dust) || Dust->IsTriggered()) continue;
            const FVector Local = InvRot.RotateVector(Dust->GetActorLocation() - Center);
            const float R = Dust->GetDustRadius();
            if (FMath::Abs(Local.X) <= Extent.X + R && FMath::Abs(Local.Y) <= Extent.Y + R && FMath::Abs(Local.Z) <= Extent.Z + R)
            {
                OutActors.AddUnique(Dust);
            }
        }
    }

    void AppendDustsNearSegment_Glyph(UWorld* World, const FVector& Start, const FVector& End, TArray<AActor*>& OutActors)
    {
        if (!IsValid(World)) return;
        const FVector Segment = End - Start;
        const float LenSq = Segment.SizeSquared();
        for (TActorIterator<AC_GlyphDust> It(World); It; ++It)
        {
            AC_GlyphDust* Dust = *It;
            if (!IsValid(Dust) || Dust->IsTriggered()) continue;
            const FVector Point = Dust->GetActorLocation();
            const float T = LenSq > KINDA_SMALL_NUMBER ? FMath::Clamp(FVector::DotProduct(Point - Start, Segment) / LenSq, 0.f, 1.f) : 0.f;
            const FVector Closest = Start + Segment * T;
            const float R = Dust->GetDustRadius();
            if (FVector::DistSquared(Point, Closest) <= R * R) OutActors.AddUnique(Dust);
        }
    }
}

TArray<AActor*> UC_GlyphBase::SphereCollisionOverlapCheckEx(AActor* AvatarActor, float HitBoxRadius, float HitBoxForwardOffset, float HitBoxElevationOffset, bool bDrawDebugs, bool bHostileOnly, bool bIgnoreObstacle, bool bIncludeDust)
{
    //bIgnoreObstacle / bIncludeDust（粉尘 P1 接入）对球判定无额外影响；保留参数以统一调用口径
    if (!IsValid(AvatarActor))return TArray<AActor*>();

    FCollisionQueryParams QueryParams;
    QueryParams.AddIgnoredActor(AvatarActor);

    FCollisionResponseParams ResponseParams;
    ResponseParams.CollisionResponse.SetAllChannels(ECR_Ignore);
    ResponseParams.CollisionResponse.SetResponse(ECC_Pawn, ECR_Block);

    TArray<FOverlapResult> OverlapResults;
    FCollisionShape Sphere = FCollisionShape::MakeSphere(HitBoxRadius);

    const FVector Foward = AvatarActor->GetActorForwardVector() * HitBoxForwardOffset;
    const FVector HitBoxLocation = AvatarActor->GetActorLocation() + Foward + FVector(0.f, 0.f, HitBoxElevationOffset);

    UWorld* World = AvatarActor->GetWorld();
    if (!IsValid(World))return TArray<AActor*>();
    World->OverlapMultiByChannel(OverlapResults, HitBoxLocation, FQuat::Identity, ECC_Pawn, Sphere, QueryParams, ResponseParams);

    TArray<AActor*> ActorsHit;

    for (const FOverlapResult& Result : OverlapResults) {
        AC_BaseCharacter* BaseCharacter = Cast<AC_BaseCharacter>(Result.GetActor());
        if (!IsValid(BaseCharacter))continue;
        if (bHostileOnly && !IsHostileActor(BaseCharacter))continue;
        ActorsHit.AddUnique(BaseCharacter);
    }

    //火属性攻击命中判定附带粉尘球（§3.8）
    if (bIncludeDust)
    {
        AppendDustsInSphere_Glyph(World, HitBoxLocation, HitBoxRadius, ActorsHit);
    }

    if (bDrawDebugs)
    {
        DrawDebugSphere(World, HitBoxLocation, HitBoxRadius, 16, FColor::Red, false, 3.f);

        for (const FOverlapResult& Result : OverlapResults) {
            if (IsValid(Result.GetActor())) {
                FVector DebugLocation = Result.GetActor()->GetActorLocation();
                DebugLocation.Z += 100.f;
                DrawDebugSphere(World, DebugLocation, 30.f, 10, FColor::Green, false, 3.f);
            }
        }
    }
    return ActorsHit;
}

TArray<AActor*> UC_GlyphBase::BoxCollisionOverlapCheckEx(AActor* AvatarActor, FVector BoxSize, float HitBoxForwardOffset, float HitBoxElevationOffset, bool bDrawDebugs, bool bHostileOnly, bool bIgnoreObstacle, bool bIncludeDust)
{
    if (!IsValid(AvatarActor))return TArray<AActor*>();

    FCollisionQueryParams QueryParams;
    QueryParams.AddIgnoredActor(AvatarActor);

    FCollisionResponseParams ResponseParams;
    ResponseParams.CollisionResponse.SetAllChannels(ECR_Ignore);
    ResponseParams.CollisionResponse.SetResponse(ECC_Pawn, ECR_Block);

    TArray<FOverlapResult> OverlapResults;
    FCollisionShape Box = FCollisionShape::MakeBox(BoxSize);

    const FVector Foward = AvatarActor->GetActorForwardVector() * HitBoxForwardOffset;
    const FVector HitBoxLocation = AvatarActor->GetActorLocation() + Foward + FVector(0.f, 0.f, HitBoxElevationOffset);

    UWorld* World = AvatarActor->GetWorld();
    if (!IsValid(World))return TArray<AActor*>();
    World->OverlapMultiByChannel(OverlapResults, HitBoxLocation, AvatarActor->GetActorRotation().Quaternion(), ECC_Pawn, Box, QueryParams, ResponseParams);

    TArray<AActor*> ActorsHit;

    for (const FOverlapResult& Result : OverlapResults) {
        AC_BaseCharacter* BaseCharacter = Cast<AC_BaseCharacter>(Result.GetActor());
        if (!IsValid(BaseCharacter))continue;
        if (bHostileOnly && !IsHostileActor(BaseCharacter))continue;
        ActorsHit.AddUnique(BaseCharacter);
    }

    //火属性攻击命中判定附带粉尘球（§3.8）
    if (bIncludeDust)
    {
        AppendDustsInBox_Glyph(World, HitBoxLocation, AvatarActor->GetActorRotation().Quaternion(), BoxSize, ActorsHit);
    }

    if (bDrawDebugs)
    {
        FQuat Rotation = AvatarActor->GetActorRotation().Quaternion();
        FVector Extent = BoxSize;

        // 8个顶点
        FVector Corners[8];
        int32 Index = 0;
        for (int32 X = -1; X <= 1; X += 2) {
            for (int32 Y = -1; Y <= 1; Y += 2) {
                for (int32 Z = -1; Z <= 1; Z += 2) {
                    Corners[Index++] = HitBoxLocation + Rotation.RotateVector(FVector(X * Extent.X, Y * Extent.Y, Z * Extent.Z));
                }
            }
        }

        // 12条边的索引
        int32 Edges[12][2] = {{0,1}, {0,2}, {0,4},{1,3}, {1,5},{2,3}, {2,6},{3,7},{4,5}, {4,6},{5,7},{6,7}};

        for (const auto& Edge : Edges) {
            DrawDebugLine(World, Corners[Edge[0]], Corners[Edge[1]], FColor::Red, false, 3.f);
        }

        for (const FOverlapResult& Result : OverlapResults) {
            if (IsValid(Result.GetActor())) {
                FVector DebugLocation = Result.GetActor()->GetActorLocation();
                DebugLocation.Z += 100.f;
                DrawDebugSphere(World, DebugLocation, 30.f, 10, FColor::Green, false, 3.f);
            }
        }
    }
    return ActorsHit;
}

TArray<AActor*> UC_GlyphBase::LineCollisionHitCheckEx(AActor* AvatarActor, float Length, float HitBoxForwardOffset, float HitBoxElevationOffset, bool bDrawDebugs, bool bHostileOnly, bool bIgnoreObstacle, bool bIncludeDust)
{
    if (!IsValid(AvatarActor))return TArray<AActor*>();
    FCollisionQueryParams QueryParams;
    QueryParams.AddIgnoredActor(AvatarActor);

    FCollisionResponseParams ResponseParams;
    ResponseParams.CollisionResponse.SetAllChannels(ECR_Ignore);
    ResponseParams.CollisionResponse.SetResponse(ECC_Pawn, ECR_Overlap);

    TArray<FHitResult> HitResults;

    const FVector Forward = AvatarActor->GetActorForwardVector();
    const FVector Foward = Forward * HitBoxForwardOffset;
    const FVector Start = AvatarActor->GetActorLocation() + Foward + FVector(0.f, 0.f, HitBoxElevationOffset);
    FVector End = Start + Forward * Length;

    UWorld* World = AvatarActor->GetWorld();
    if (!IsValid(World))return TArray<AActor*>();

    //12 枚：非穿透障碍时先查世界阻挡，命中线在阻挡处截断（bIgnoreObstacle 时忽略世界阻挡）
    if (!bIgnoreObstacle)
    {
        float ObstacleDistance = 0.f;
        if (FindFirstObstacleDistance(World, Start, End, AvatarActor, ObstacleDistance))
        {
            End = Start + Forward * FMath::Clamp(ObstacleDistance, 0.f, Length);
        }
    }

    World->LineTraceMultiByChannel(HitResults, Start,End, ECC_Pawn, QueryParams, ResponseParams);

    TArray<AActor*> ActorsHit;

    for (const FHitResult& Result : HitResults) {
        AC_BaseCharacter* BaseCharacter = Cast<AC_BaseCharacter>(Result.GetActor());
        if (!IsValid(BaseCharacter))continue;
        if (bHostileOnly && !IsHostileActor(BaseCharacter))continue;
        ActorsHit.AddUnique(BaseCharacter);
    }

    //火属性攻击命中判定附带粉尘球（§3.8）
    if (bIncludeDust)
    {
        AppendDustsNearSegment_Glyph(World, Start, End, ActorsHit);
    }

    if (bDrawDebugs)
    {
        DrawDebugLine(World, Start, End, FColor::Blue, false, 2.0f, 0, 2.0f);

        for (const FHitResult& Result : HitResults) {
            if (IsValid(Result.GetActor())) {
                FVector DebugLocation = Result.GetActor()->GetActorLocation();
                DebugLocation.Z += 100.f;
                DrawDebugSphere(World, DebugLocation, 30.f, 10, FColor::Green, false, 3.f);
            }
        }
    }
    return ActorsHit;
}

bool UC_GlyphBase::IsMeleeExecution() const
{
    static const FGameplayTag MeleeTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Tags.AI.Melee")), false);
    return MeleeTag.IsValid() && RunningConfiguration.BaseTags.HasTag(MeleeTag);
}

float UC_GlyphBase::ApplyDamageToTarget(AActor* Target, float Damage, EGlyphAttribute Attribute, TSubclassOf<UGameplayEffect> DamageEffect,UObject* OptionalParticleSystem)
{
    if (!IsValid(Target))return 0.f;

    //12 枚：粉尘分支（§3.8）——火属性 → 引爆大爆炸；非火属性无操作；不进入 GE / CTags.Events.Hit / OnHit 广播
    if (AC_GlyphDust* Dust = Cast<AC_GlyphDust>(Target))
    {
        if (Attribute == EGlyphAttribute::Fire)
        {
            Dust->TriggerExplosion();
        }
        return 0.f;
    }

    AC_BaseCharacter* TargetCharacter = Cast<AC_BaseCharacter>(Target);
    if (!IsValid(TargetCharacter))return 0.f;
    UAbilitySystemComponent* ASC = TargetCharacter->GetAbilitySystemComponent();
    if (!IsValid(ASC))return 0.f;

    //伤害处理
    Damage = FMath::Max(0.f, Damage);

    //12 枚：施法者隐身突袭——隐身来源刻印等级 ≥ 3 时本次伤害 ×1.5，攻击后解除隐身（§3.6）
    //露珠破隐改在施放普攻/技能槽时（ActivateSlotGlyph）：破隐那一下在本刻印上留 bStealthAmbushPending（首次伤害 ×1.5）
    AC_BaseCharacter* OwnerCharacter = GetOwnerCharacter();
    const bool bWasInvisible = IsValid(OwnerCharacter) && OwnerCharacter->HasStatus(EGlyphStatusType::Invisible);
    const bool bAmbushBonus = bStealthAmbushPending || (bWasInvisible && OwnerCharacter->GetInvisibleSourceLevel() >= 3);
    bStealthAmbushPending = false;
    if (bAmbushBonus)
    {
        Damage *= 1.5f;
    }

    //近战吸血：结算前后读取目标生命差（实际伤害）作为回复基数
    UC_AttributeSet* TargetAttributes = Cast<UC_AttributeSet>(TargetCharacter->GetAttributeSet());
    const float TargetHealthBefore = IsValid(TargetAttributes) ? TargetAttributes->GetHealth() : 0.f;

    if (IsValid(DamageEffect)) {
        FGameplayEffectContextHandle ContextHandle = ASC->MakeEffectContext();
        ContextHandle.AddSourceObject(this);

        FGameplayEffectSpecHandle SpecHandle = ASC->MakeOutgoingSpec(DamageEffect, 1.f, ContextHandle);

        if (SpecHandle.IsValid() && SpecHandle.Data.IsValid())
        {
            UAbilitySystemBlueprintLibrary::AssignTagSetByCallerMagnitude(SpecHandle, CTags::Datas::Damage, Damage);

            //将枚举转为对应的元素Tag
            FGameplayTag ElementTag;
            switch (Attribute)
            {
            case EGlyphAttribute::Fire:  ElementTag = CTags::Datas::Elements::Fire; break;
            case EGlyphAttribute::Water: ElementTag = CTags::Datas::Elements::Water; break;
            case EGlyphAttribute::Wind:  ElementTag = CTags::Datas::Elements::Wind; break;
            case EGlyphAttribute::Soil:  ElementTag = CTags::Datas::Elements::Soil; break;
            default: break;
            }

            if (ElementTag.IsValid())
            {
                SpecHandle.Data->AddDynamicAssetTag(ElementTag);
            }

            //12 枚：无视抗性概率（变位）——命中时给伤害 spec 加动态标签，结算跳过抗性
            const float IgnoreResistanceChance = FMath::Clamp(RunningConfiguration.IgnoreResistanceChance, 0.f, 1.f);
            if (IgnoreResistanceChance > 0.f && FMath::FRand() < IgnoreResistanceChance)
            {
                SpecHandle.Data->AddDynamicAssetTag(CTags::Datas::IgnoreResistance);
            }

            ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
        }
    }

    //近战吸血：玩家方近战执行按实际掉血 × MeleeLifestealRatio 回复施法者生命（多目标分别结算）
    if (IsValid(TargetAttributes)
        && IsMeleeExecution()
        && IsValid(OwnerCharacter)
        && OwnerCharacter != TargetCharacter
        && OwnerCharacter->IsPlayerControlled())
    {
        const float ActualDamage = FMath::Max(0.f, TargetHealthBefore - TargetAttributes->GetHealth());
        if (ActualDamage > 0.f)
        {
            const UC_AttributeSet* OwnerAttributes = Cast<UC_AttributeSet>(OwnerCharacter->GetAttributeSet());
            if (IsValid(OwnerAttributes) && OwnerAttributes->GetHealth() > 0.f)
            {
                const float Healed = HealTarget(OwnerCharacter, ActualDamage * MeleeLifestealRatio);
                if (Healed > 0.f)
                {
                    UE_LOG(LogGlyph, Verbose, TEXT("Melee lifesteal: Glyph=%s Damage=%.2f Heal=%.2f"),
                        *GetGlyphID().ToString(), ActualDamage, Healed);
                }
            }
        }
    }

    //攻击解除隐身（受击解隐在目标端 NotifyDamageReceived）
    if (bWasInvisible)
    {
        OwnerCharacter->ClearStatus(EGlyphStatusType::Invisible);
    }

    //命中事件（M-03：施法者失效时跳过事件并记录日志，伤害已照常结算）
    AActor* Instigator = GetAvatar();
    if (!IsValid(Instigator))
    {
        UE_LOG(LogGlyph, Warning, TEXT("ApplyDamageToTarget: caster is invalid, hit event skipped (Glyph=%s)"), *GetNameSafe(this));
        return Damage;
    }

    FGameplayEventData Payload;
    Payload.Instigator = Instigator;
    Payload.Target = TargetCharacter;
    Payload.EventMagnitude = Damage;
    Payload.OptionalObject = OptionalParticleSystem;
    UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(TargetCharacter, CTags::Events::Hit, Payload);

    FGlyphEventContext EventContext;
    EventContext.BaseGlyph = this;
    EventContext.HitActor = TargetCharacter;
    EventContext.EventMagnitude = Damage;
    //12 枚：命中位置 / 朝向——沉砾 / 潮雾 / 回音等变位要用命中位置
    EventContext.EventLocation = TargetCharacter->GetActorLocation();
    FVector Toward = TargetCharacter->GetActorLocation() - GetOwnerLocation();
    Toward.Z = 0.f;
    EventContext.EventToward = Toward.IsNearlyZero() ? GetOwnerForward() : Toward.GetSafeNormal();
    BaseEvent(EBaseEventType::OnHit, EventContext);

    //灰盒美术（§8.1）：命中回执（BP 子类在 HitLocation 播 HitSpark）
    OnDamageDealtNotify(TargetCharacter, TargetCharacter->GetActorLocation(), Damage);

    return Damage;
}

void UC_GlyphBase::ApplyEffectToTarget(AActor* Target, TSubclassOf<UGameplayEffect> Effect, float Duration, float Level)
{
    if (!IsValid(Effect))return;
    if (!IsValid(Target))return;
    AC_BaseCharacter* TargetCharacter = Cast<AC_BaseCharacter>(Target);
    if (!IsValid(TargetCharacter))return;
    UAbilitySystemComponent* ASC = TargetCharacter->GetAbilitySystemComponent();
    if (!IsValid(ASC))return;
    FGameplayEffectContextHandle ContextHandle = ASC->MakeEffectContext();
    FGameplayEffectSpecHandle SpecHandle = ASC->MakeOutgoingSpec(Effect, Level, ContextHandle);

    if (Duration != 0.f)UAbilitySystemBlueprintLibrary::AssignTagSetByCallerMagnitude(SpecHandle, CTags::Datas::Duration, Duration);

    ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());

}

FGlyphConfigurationContext UC_GlyphBase::PreProcessContext_Implementation(EGlyphType BaseGlyphType, FGlyphConfigurationContext Context)
{
    return Context;
}

//---- 12 枚：入口 C++ 化默认实现 ----

void UC_GlyphBase::PreActivate_Implementation()
{
}

void UC_GlyphBase::AttackBase_Implementation()
{
}

void UC_GlyphBase::SkillBase_Implementation()
{
}

void UC_GlyphBase::MoveBase_Implementation()
{
}

void UC_GlyphBase::BaseEventReceived_Implementation(EBaseEventType EventType, const FGlyphEventContext& Context)
{
}

void UC_GlyphBase::ApplyCooldown_Implementation(EGlyphType BaseGlyphType)
{
    //测试关卡无 CD：玩家库存开启忽略冷却时不再施加冷却 GE（连段的延迟冷却同样走这里，一并跳过）
    if (const AC_BaseCharacter* OwnerCharacter = GetOwnerCharacter())
    {
        if (const UC_GlyphInventoryComponent* Inventory = OwnerCharacter->GlyphInventoryComponent)
        {
            if (Inventory->IsIgnoringCooldown())
            {
                UE_LOG(LogGlyph, Log, TEXT("Cooldown skipped (NoCD): Glyph=%s Slot=%d"),
                    *GetGlyphID().ToString(), static_cast<int32>(BaseGlyphType));
                return;
            }
        }
    }

    //12 枚：C++ 默认冷却实现；与 BP_C_GlyphBase 等价（冷却 GE + Datas.Duration）
    const float Cooldown = RunningConfiguration.Cooldown;
    if (Cooldown <= 0.f) return;

    AC_BaseCharacter* OwnerCharacter = GetOwnerCharacter();
    if (!IsValid(OwnerCharacter)) return;
    UAbilitySystemComponent* ASC = OwnerCharacter->GetAbilitySystemComponent();
    if (!IsValid(ASC)) return;

    TSubclassOf<UGameplayEffect> CooldownEffect;
    switch (BaseGlyphType)
    {
    case EGlyphType::AttackBase: CooldownEffect = AttackCooldownEffect; break;
    case EGlyphType::SkillBase:  CooldownEffect = SkillCooldownEffect; break;
    case EGlyphType::MoveBase:   CooldownEffect = MoveCooldownEffect; break;
    default: break;
    }
    if (!IsValid(CooldownEffect)) return;

    FGameplayEffectContextHandle ContextHandle = ASC->MakeEffectContext();
    ContextHandle.AddSourceObject(this);
    FGameplayEffectSpecHandle SpecHandle = ASC->MakeOutgoingSpec(CooldownEffect, 1.f, ContextHandle);
    if (!SpecHandle.IsValid()) return;

    UAbilitySystemBlueprintLibrary::AssignTagSetByCallerMagnitude(SpecHandle, CTags::Datas::Duration, Cooldown);
    ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
}

//---- 12 枚：施法者查询 ----

AActor* UC_GlyphBase::GetAvatar() const
{
    if (CachedAvatar.IsValid()) return CachedAvatar.Get();
    if (OwningAbility.IsValid()) return OwningAbility->GetAvatarActorFromActorInfo();
    return nullptr;
}

AC_BaseCharacter* UC_GlyphBase::GetOwnerCharacter() const
{
    return Cast<AC_BaseCharacter>(GetAvatar());
}

FVector UC_GlyphBase::GetOwnerLocation() const
{
    const AActor* Avatar = GetAvatar();
    return IsValid(Avatar) ? Avatar->GetActorLocation() : FVector::ZeroVector;
}

FVector UC_GlyphBase::GetOwnerForward() const
{
    const AActor* Avatar = GetAvatar();
    return IsValid(Avatar) ? Avatar->GetActorForwardVector() : FVector::ForwardVector;
}

//---- 12 枚：执行令牌与时间轴（§3.5）----

bool UC_GlyphBase::IsExecutionValid() const
{
    const UGameplayAbility* Ability = OwningAbility.Get();
    return IsValid(Ability) && Ability->IsActive();
}

bool UC_GlyphBase::IsExecutionTokenValid(uint64 Token) const
{
    return Token == ExecutionToken && IsExecutionValid();
}

void UC_GlyphBase::BroadcastCastEvent()
{
    FGlyphEventContext EventContext;
    EventContext.BaseGlyph = this;
    EventContext.EventLocation = GetOwnerLocation();
    EventContext.EventToward = GetOwnerForward();
    EventContext.HitActor = nullptr;
    BaseEvent(EBaseEventType::OnCast, EventContext);
}

const FGlyphTimeline* UC_GlyphBase::GetActiveTimeline() const
{
    const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
    if (!LevelConfigurations.IsValidIndex(LevelIndex)) return nullptr;

    const FGlyphLevelConfig& LevelConfig = LevelConfigurations[LevelIndex];
    switch (GlyphType)
    {
    case EGlyphType::AttackBase: return &LevelConfig.AttackTimeline;
    case EGlyphType::SkillBase:  return &LevelConfig.SkillTimeline;
    case EGlyphType::MoveBase:   return &LevelConfig.MoveTimeline;
    default:                     return nullptr;
    }
}

bool UC_GlyphBase::IsTimelineEmpty(const FGlyphTimeline& Timeline)
{
    return Timeline.Duration <= 0.f && Timeline.Events.Num() == 0;
}

void UC_GlyphBase::StartTimeline(const FGlyphTimeline& Timeline)
{
    StopTimeline();

    UWorld* World = GetWorld();
    if (!IsValid(World)) return;

    const uint64 Token = ExecutionToken;
    const uint32 Generation = TimelineGeneration;

    ActiveTimelineDuration = Timeline.Duration;
    bTimelineEndsOnDuration = Timeline.Duration > 0.f;
    TimelineStartTime = static_cast<float>(World->GetTimeSeconds());

    //灰盒美术（§8.1 D8）：时间轴开始统一通知（Halo 等常驻表现）；时间轴内名为 Begin 的事件不再重复通知
    OnTimelineNotify(FName(TEXT("Begin")));

    //展开重复事件：Interval > 0 的事件按 Time + i * Interval 触发 Count 次
    TimelineOccurrences.Reset();
    TimelineNextIndex = 0;
    for (const FGlyphTimelineEvent& Event : Timeline.Events)
    {
        const int32 RepeatCount = Event.Interval > 0.f ? FMath::Max(1, Event.Count) : 1;
        for (int32 i = 0; i < RepeatCount; ++i)
        {
            FGlyphTimelineOccurrence& Occurrence = TimelineOccurrences.AddDefaulted_GetRef();
            Occurrence.Time = Event.Time + Event.Interval * i;
            Occurrence.Event = Event;
        }
    }
    //按时刻稳定排序（同一时刻保持配置顺序）
    Algo::StableSortBy(TimelineOccurrences, [](const FGlyphTimelineOccurrence& Occurrence) { return Occurrence.Time; });

    //Time <= 0 的事件在启动时同步触发
    while (TimelineNextIndex < TimelineOccurrences.Num() && TimelineOccurrences[TimelineNextIndex].Time <= 0.f)
    {
        const FGlyphTimelineEvent Event = TimelineOccurrences[TimelineNextIndex].Event;
        ++TimelineNextIndex;
        DispatchTimelineEvent(Event);
        //事件内可能已结束能力或重开时间轴
        if (Generation != TimelineGeneration || !IsExecutionTokenValid(Token)) return;
    }

    ScheduleNextTimelineStep();
}

void UC_GlyphBase::StopTimeline()
{
    ++TimelineGeneration;
    TimelineOccurrences.Reset();
    TimelineNextIndex = 0;
    ActiveTimelineDuration = 0.f;
    bTimelineEndsOnDuration = false;
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(TimelineTimerHandle);
    }
}

void UC_GlyphBase::DispatchTimelineEvent(const FGlyphTimelineEvent& Event)
{
    HandleTimelineEvent(Event);
    //灰盒美术（§8.1 D8）："Begin" 已由 StartTimeline 自动通知，这里不重复
    static const FName BeginEventName(TEXT("Begin"));
    if (Event.EventName != BeginEventName)
    {
        OnTimelineNotify(Event.EventName);
    }
}

void UC_GlyphBase::ScheduleNextTimelineStep()
{
    UWorld* World = GetWorld();
    if (!IsValid(World)) return;

    FTimerManager& TimerManager = World->GetTimerManager();
    TimerManager.ClearTimer(TimelineTimerHandle);

    const float Elapsed = static_cast<float>(World->GetTimeSeconds() - TimelineStartTime);
    const float NextEventTime = TimelineNextIndex < TimelineOccurrences.Num()
        ? TimelineOccurrences[TimelineNextIndex].Time
        : TNumericLimits<float>::Max();
    const float EndTime = bTimelineEndsOnDuration ? ActiveTimelineDuration : TNumericLimits<float>::Max();
    const float NextTime = FMath::Min(NextEventTime, EndTime);
    if (NextTime == TNumericLimits<float>::Max()) return;

    const float Delay = FMath::Max(0.f, NextTime - Elapsed);
    const uint64 Token = ExecutionToken;
    const uint32 Generation = TimelineGeneration;
    TimerManager.SetTimer(TimelineTimerHandle, FTimerDelegate::CreateWeakLambda(this, [this, Token, Generation]()
    {
        if (Generation != TimelineGeneration || !IsExecutionTokenValid(Token)) return;
        AdvanceTimeline();
    }), Delay, false);
}

void UC_GlyphBase::AdvanceTimeline()
{
    UWorld* World = GetWorld();
    if (!IsValid(World)) return;

    const uint64 Token = ExecutionToken;
    const uint32 Generation = TimelineGeneration;
    const float Epsilon = 0.001f;
    const float Elapsed = static_cast<float>(World->GetTimeSeconds() - TimelineStartTime);

    //1. 到期事件（Time == Duration 的事件先于自动结束触发）
    while (TimelineNextIndex < TimelineOccurrences.Num()
        && TimelineOccurrences[TimelineNextIndex].Time <= Elapsed + Epsilon
        && (!bTimelineEndsOnDuration || TimelineOccurrences[TimelineNextIndex].Time <= ActiveTimelineDuration + Epsilon))
    {
        const FGlyphTimelineEvent Event = TimelineOccurrences[TimelineNextIndex].Event;
        ++TimelineNextIndex;
        DispatchTimelineEvent(Event);
        if (Generation != TimelineGeneration || !IsExecutionTokenValid(Token)) return;
    }

    //2. Duration 到时自动结束
    if (bTimelineEndsOnDuration && Elapsed + Epsilon >= ActiveTimelineDuration)
    {
        EndAction();
        return;
    }

    //3. 调度下一步
    ScheduleNextTimelineStep();
}

void UC_GlyphBase::HandleTimelineEvent(const FGlyphTimelineEvent& Event)
{
}

void UC_GlyphBase::EndAction()
{
    TryEndAbility();
}

void UC_GlyphBase::EndActionAfter(float Delay)
{
    if (Delay <= 0.f)
    {
        EndAction();
        return;
    }
    TWeakObjectPtr<UC_GlyphBase> WeakThis(this);
    ScheduleDelayed(Delay, [WeakThis]()
    {
        if (UC_GlyphBase* Glyph = WeakThis.Get()) Glyph->EndAction();
    });
}

void UC_GlyphBase::InterruptExecution()
{
    UC_GameplayAbility* Ability = Cast<UC_GameplayAbility>(OwningAbility.Get());
    if (IsValid(Ability) && Ability->IsActive())
    {
        Ability->EndAbilityFormRef(true);
        return;
    }
    CleanupExecution();
}

//---- 12 枚：底层计时工具（执行结束自动清理）----

FTimerHandle UC_GlyphBase::ScheduleDelayed(float Delay, TFunction<void()> Callback)
{
    FTimerHandle Handle;
    UWorld* World = GetWorld();
    if (!IsValid(World) || !Callback) return Handle;

    const uint64 Token = ExecutionToken;
    TWeakObjectPtr<UC_GlyphBase> WeakThis(this);
    FTimerDelegate Delegate = FTimerDelegate::CreateWeakLambda(this, [WeakThis, Token, Callback = MoveTemp(Callback)]()
    {
        const UC_GlyphBase* Glyph = WeakThis.Get();
        if (!IsValid(Glyph) || !Glyph->IsExecutionTokenValid(Token)) return;
        Callback();
    });
    World->GetTimerManager().SetTimer(Handle, Delegate, FMath::Max(0.0001f, Delay), false);
    if (Handle.IsValid()) ScopedTimerHandles.Add(Handle);
    return Handle;
}

FTimerHandle UC_GlyphBase::ScheduleRepeating(float Interval, float Duration, TFunction<void()> Callback, bool bImmediate)
{
    FTimerHandle Handle;
    UWorld* World = GetWorld();
    if (!IsValid(World) || !Callback || Interval <= 0.f) return Handle;

    const uint64 Token = ExecutionToken;
    //Duration > 0：总次数 = ceil(Duration / Interval)；<= 0：直到执行结束
    const int32 TotalTicks = Duration > 0.f ? FMath::Max(1, FMath::CeilToInt(Duration / Interval)) : -1;

    if (bImmediate)
    {
        Callback();
        if (!IsExecutionTokenValid(Token)) return Handle;
        if (TotalTicks == 1) return Handle;
    }

    TWeakObjectPtr<UC_GlyphBase> WeakThis(this);
    TSharedPtr<int32> RemainingTicks = MakeShared<int32>(TotalTicks > 0 && bImmediate ? TotalTicks - 1 : TotalTicks);
    TSharedPtr<FTimerHandle> SharedHandle = MakeShared<FTimerHandle>();
    FTimerDelegate Delegate = FTimerDelegate::CreateWeakLambda(this, [WeakThis, Token, Callback = MoveTemp(Callback), RemainingTicks, SharedHandle]()
    {
        UC_GlyphBase* Glyph = WeakThis.Get();
        if (!IsValid(Glyph) || !Glyph->IsExecutionTokenValid(Token)) return;

        Callback();

        if (*RemainingTicks > 0)
        {
            *RemainingTicks -= 1;
            if (*RemainingTicks <= 0)
            {
                if (UWorld* TimerWorld = Glyph->GetWorld())
                {
                    TimerWorld->GetTimerManager().ClearTimer(*SharedHandle);
                }
            }
        }
    });
    World->GetTimerManager().SetTimer(*SharedHandle, Delegate, Interval, true);
    Handle = *SharedHandle;
    if (Handle.IsValid()) ScopedTimerHandles.Add(Handle);
    return Handle;
}

//---- 12 枚：输入查询 / 输入窗口（§3.4）----

bool UC_GlyphBase::IsSlotInputHeld(EGlyphType SlotType) const
{
    const AC_BaseCharacter* OwnerCharacter = GetOwnerCharacter();
    if (!IsValid(OwnerCharacter) || !IsValid(OwnerCharacter->GlyphInventoryComponent)) return false;
    return OwnerCharacter->GlyphInventoryComponent->IsSlotInputHeld(SlotType);
}

float UC_GlyphBase::GetSlotHeldDuration(EGlyphType SlotType) const
{
    const AC_BaseCharacter* OwnerCharacter = GetOwnerCharacter();
    if (!IsValid(OwnerCharacter) || !IsValid(OwnerCharacter->GlyphInventoryComponent)) return 0.f;
    return OwnerCharacter->GlyphInventoryComponent->GetSlotHeldDuration(SlotType);
}

bool UC_GlyphBase::OpenInputWindow(EGlyphType SlotType, float Duration, TFunction<void(int32)> OnTriggered)
{
    if (!IsExecutionValid()) return false;
    AC_BaseCharacter* OwnerCharacter = GetOwnerCharacter();
    if (!IsValid(OwnerCharacter) || !IsValid(OwnerCharacter->GlyphInventoryComponent)) return false;
    return OwnerCharacter->GlyphInventoryComponent->OpenInputWindow(SlotType, this, Duration, MoveTemp(OnTriggered));
}

void UC_GlyphBase::CloseInputWindow(EGlyphType SlotType)
{
    AC_BaseCharacter* OwnerCharacter = GetOwnerCharacter();
    if (IsValid(OwnerCharacter) && IsValid(OwnerCharacter->GlyphInventoryComponent))
    {
        OwnerCharacter->GlyphInventoryComponent->CloseInputWindow(SlotType);
    }
}

//---- 12 枚：执行清理（自然结束 / 打断同一路径，§3.5）----

void UC_GlyphBase::CleanupExecution()
{
    //连段未结算的冷却：执行提前结束 / 被打断时补上（§3.4.1，防止靠打断白嫖冷却）
    ++ComboGeneration;
    ComboStageIndex = -1;
    if (bCooldownPending)
    {
        bCooldownPending = false;
        ApplyCooldown(GlyphType);
    }

    //提前结束遗留位移（不回调 OnFinished）
    StopMoveInternal(false);

    //令牌自增：待触发的计时器 / 时间轴回调 / 受击回调全部失效
    ++ExecutionToken;
    StopTimeline();

    //清时间轴外的一次性 / 循环计时器
    if (UWorld* World = GetWorld())
    {
        FTimerManager& TimerManager = World->GetTimerManager();
        for (FTimerHandle& Handle : ScopedTimerHandles)
        {
            if (Handle.IsValid()) TimerManager.ClearTimer(Handle);
        }
    }
    ScopedTimerHandles.Reset();

    //关闭本刻印开的输入窗口
    AC_BaseCharacter* OwnerCharacter = GetOwnerCharacter();
    if (IsValid(OwnerCharacter) && IsValid(OwnerCharacter->GlyphInventoryComponent))
    {
        OwnerCharacter->GlyphInventoryComponent->CloseInputWindowsOwnedBy(this);
    }

    //解绑受击回调 + 移除执行期间的移速倍率修饰
    if (IsValid(OwnerCharacter))
    {
        for (const FGlyphDamageWatchHandle& Handle : BoundDamageWatches)
        {
            if (Handle.IsValid()) OwnerCharacter->UnbindOwnerDamaged(Handle);
        }
        OwnerCharacter->RemoveMoveSpeedModifiers(this);
    }
    BoundDamageWatches.Reset();

    OnExecutionEnded();

    //灰盒美术（§8.1 D8）：执行结束 / 被打断统一通知（BP 销毁 Halo）
    OnTimelineNotify(FName(TEXT("End")));
}

//---- 12 枚：索敌与检测工具（§4.4）----

bool UC_GlyphBase::IsHostileActor(const AActor* Other) const
{
    const AC_BaseCharacter* OwnerCharacter = GetOwnerCharacter();
    const AC_BaseCharacter* OtherCharacter = Cast<AC_BaseCharacter>(Other);
    return IsValid(OwnerCharacter) && IsValid(OtherCharacter) && OwnerCharacter->IsHostileTo(OtherCharacter);
}

TArray<AActor*> UC_GlyphBase::FindHostilesInSphere(const FVector& Center, float Radius) const
{
    TArray<AActor*> Results;
    if (Radius <= 0.f) return Results;
    UWorld* World = GetWorld();
    if (!IsValid(World)) return Results;

    FCollisionQueryParams QueryParams;
    if (AActor* Avatar = GetAvatar()) QueryParams.AddIgnoredActor(Avatar);

    FCollisionResponseParams ResponseParams;
    ResponseParams.CollisionResponse.SetAllChannels(ECR_Ignore);
    ResponseParams.CollisionResponse.SetResponse(ECC_Pawn, ECR_Block);

    TArray<FOverlapResult> Overlaps;
    World->OverlapMultiByChannel(Overlaps, Center, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(Radius), QueryParams, ResponseParams);
    for (const FOverlapResult& Overlap : Overlaps)
    {
        AActor* Actor = Overlap.GetActor();
        if (IsHostileActor(Actor)) Results.AddUnique(Actor);
    }
    return Results;
}

TArray<AActor*> UC_GlyphBase::FindHostilesInCone(const FVector& Origin, const FVector& Forward, float Range, float AngleDeg) const
{
    TArray<AActor*> Results;
    if (Range <= 0.f) return Results;

    FVector Forward2D = Forward;
    Forward2D.Z = 0.f;
    if (!Forward2D.Normalize()) return Results;

    const float HalfAngleCos = FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(AngleDeg, 0.f, 360.f) * 0.5f));
    const TArray<AActor*> Candidates = FindHostilesInSphere(Origin, Range);
    for (AActor* Candidate : Candidates)
    {
        if (!IsValid(Candidate)) continue;
        FVector To = Candidate->GetActorLocation() - Origin;
        To.Z = 0.f;
        if (To.IsNearlyZero())
        {
            Results.Add(Candidate);
            continue;
        }
        if (FVector::DotProduct(To.GetSafeNormal(), Forward2D) >= HalfAngleCos)
        {
            Results.Add(Candidate);
        }
    }
    return Results;
}

AActor* UC_GlyphBase::FindNearestHostile(const FVector& Origin, float MaxRange, const TArray<AActor*>& Exclude) const
{
    AActor* Best = nullptr;
    float BestDistSq = TNumericLimits<float>::Max();
    for (AActor* Candidate : FindHostilesInSphere(Origin, MaxRange))
    {
        if (!IsValid(Candidate) || Exclude.Contains(Candidate)) continue;
        const float DistSq = FVector::DistSquared(Origin, Candidate->GetActorLocation());
        if (DistSq < BestDistSq)
        {
            BestDistSq = DistSq;
            Best = Candidate;
        }
    }
    return Best;
}

TArray<AActor*> UC_GlyphBase::FindHostilesInRange(const FVector& Origin, float MaxRange) const
{
    TArray<AActor*> Results = FindHostilesInSphere(Origin, MaxRange);
    Algo::Sort(Results, [Origin](const AActor* A, const AActor* B)
    {
        return FVector::DistSquared(Origin, A->GetActorLocation()) < FVector::DistSquared(Origin, B->GetActorLocation());
    });
    return Results;
}

TArray<AActor*> UC_GlyphBase::DistributeTargets(const TArray<AActor*>& Candidates, int32 Count) const
{
    TArray<AActor*> Result;
    if (Candidates.Num() == 0 || Count <= 0) return Result;

    //先每个候选 1 个（按传入顺序），多余随机分配到已有目标并返回重复项（调用方按下标算衰减）
    for (AActor* Candidate : Candidates)
    {
        if (!IsValid(Candidate)) continue;
        Result.Add(Candidate);
        if (Result.Num() >= Count) return Result;
    }
    if (Result.Num() == 0) return Result;

    while (Result.Num() < Count)
    {
        //先拷贝到局部再 Add：直接 Result.Add(Result[i]) 会把数组自身元素引用传给 Add，触发 TArray 断言
        AActor* Picked = Result[FMath::RandRange(0, Result.Num() - 1)];
        Result.Add(Picked);
    }
    return Result;
}

//---- 12 枚：伤害 / 治疗 / 护盾 / 状态工具（§4.5）----

int32 UC_GlyphBase::ApplyDamageToTargets(const TArray<AActor*>& Targets, float Damage, EGlyphAttribute Attribute, TSubclassOf<UGameplayEffect> DamageEffect)
{
    const TSubclassOf<UGameplayEffect> ResolvedEffect = IsValid(DamageEffect) ? DamageEffect : DefaultDamageEffect;
    int32 HitCount = 0;
    for (AActor* Target : Targets)
    {
        if (!IsValid(Target)) continue;
        ApplyDamageToTarget(Target, Damage, Attribute, ResolvedEffect);
        ++HitCount;
    }
    return HitCount;
}

int32 UC_GlyphBase::ApplyAreaDamage(const FVector& Center, float Radius, float Damage, EGlyphAttribute Attribute, TSubclassOf<UGameplayEffect> DamageEffect)
{
    //12 枚：圆心范围伤害（敌对角色）
    const TArray<AActor*> Targets = FindHostilesInSphere(Center, Radius);
    int32 HitCount = ApplyDamageToTargets(Targets, Damage, Attribute, DamageEffect);

    //火属性同时把与范围球相交的粉尘球纳入目标（ApplyDamageToTarget 粉尘分支 → 引爆；§3.8 自然连锁）
    if (Attribute == EGlyphAttribute::Fire)
    {
        if (UWorld* World = GetWorld())
        {
            for (TActorIterator<AC_GlyphDust> It(World); It; ++It)
            {
                AC_GlyphDust* Dust = *It;
                if (!IsValid(Dust) || Dust->IsTriggered()) continue;
                const float Reach = FMath::Max(0.f, Radius) + Dust->GetDustRadius();
                if (FVector::DistSquared(Center, Dust->GetActorLocation()) <= Reach * Reach)
                {
                    ApplyDamageToTarget(Dust, Damage, Attribute, DamageEffect);
                    ++HitCount;
                }
            }
        }
    }
    return HitCount;
}

void UC_GlyphBase::ApplyStackedEffect(AActor* Target, TSubclassOf<UGameplayEffect> Effect, int32 Stacks, float Duration, float Magnitude)
{
    if (!IsValid(Target) || !IsValid(Effect) || Stacks <= 0) return;
    AC_BaseCharacter* TargetCharacter = Cast<AC_BaseCharacter>(Target);
    if (!IsValid(TargetCharacter)) return;

    //DebuffImmune 期间拒绝新的减益（含 DOT）
    if (TargetCharacter->HasStatus(EGlyphStatusType::DebuffImmune)) return;

    UAbilitySystemComponent* ASC = TargetCharacter->GetAbilitySystemComponent();
    if (!IsValid(ASC)) return;

    FGameplayEffectContextHandle ContextHandle = ASC->MakeEffectContext();
    ContextHandle.AddSourceObject(this);
    FGameplayEffectSpecHandle SpecHandle = ASC->MakeOutgoingSpec(Effect, 1.f, ContextHandle);
    if (!SpecHandle.IsValid() || !SpecHandle.Data.IsValid()) return;

    UAbilitySystemBlueprintLibrary::AssignTagSetByCallerMagnitude(SpecHandle, CTags::Datas::Duration, FMath::Max(0.f, Duration));
    if (Magnitude >= 0.f)
    {
        //层数 × 每层数值写入 Datas.Damage
        UAbilitySystemBlueprintLibrary::AssignTagSetByCallerMagnitude(SpecHandle, CTags::Datas::Damage, Magnitude * Stacks);
    }
    SpecHandle.Data->SetStackCount(FMath::Max(1, Stacks));
    ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
}

float UC_GlyphBase::HealTarget(AActor* Target, float Amount)
{
    if (!IsValid(Target) || Amount <= 0.f) return 0.f;
    AC_BaseCharacter* TargetCharacter = Cast<AC_BaseCharacter>(Target);
    if (!IsValid(TargetCharacter)) return 0.f;
    UC_AttributeSet* Attributes = Cast<UC_AttributeSet>(TargetCharacter->GetAttributeSet());
    if (!IsValid(Attributes)) return 0.f;

    const float OldHealth = Attributes->GetHealth();
    const float NewHealth = FMath::Clamp(OldHealth + Amount, 0.f, Attributes->GetMaxHealth());
    Attributes->SetHealth(NewHealth);
    return NewHealth - OldHealth;
}

void UC_GlyphBase::GrantShield(AActor* Target, float Amount, float Duration, float Cap)
{
    AC_BaseCharacter* TargetCharacter = Cast<AC_BaseCharacter>(Target);
    if (!IsValid(TargetCharacter)) return;
    TargetCharacter->AddShield(Amount, Duration, Cap);
}

void UC_GlyphBase::ApplySlow(AActor* Target, float Percent, float Duration)
{
    if (AC_BaseCharacter* TargetCharacter = Cast<AC_BaseCharacter>(Target))
    {
        TargetCharacter->AddStatus(EGlyphStatusType::Slow, FMath::Clamp(Percent, 0.f, 1.f), Duration);
    }
}

void UC_GlyphBase::ApplyRoot(AActor* Target, float Duration)
{
    if (AC_BaseCharacter* TargetCharacter = Cast<AC_BaseCharacter>(Target))
    {
        TargetCharacter->AddStatus(EGlyphStatusType::Root, 0.f, Duration);
    }
}

void UC_GlyphBase::ApplyWet(AActor* Target, float VulnerablePercent, float Duration)
{
    if (AC_BaseCharacter* TargetCharacter = Cast<AC_BaseCharacter>(Target))
    {
        TargetCharacter->AddStatus(EGlyphStatusType::Wet, FMath::Clamp(VulnerablePercent, 0.f, 1.f), Duration);
    }
}

void UC_GlyphBase::ApplyBlind(AActor* Target, float Duration)
{
    if (AC_BaseCharacter* TargetCharacter = Cast<AC_BaseCharacter>(Target))
    {
        //失明盲行方向：取目标当前朝向（行为响应后置到 AI 阶段，§3.7）
        TargetCharacter->SetBlinded(TargetCharacter->GetActorForwardVector(), Duration);
    }
}

void UC_GlyphBase::ApplyTaunt(AActor* Enemy, AActor* TauntActor, float Duration)
{
    if (AC_BaseCharacter* EnemyCharacter = Cast<AC_BaseCharacter>(Enemy))
    {
        EnemyCharacter->SetTaunt(TauntActor, Duration);
    }
}

void UC_GlyphBase::ApplyInvisible(AActor* Owner, float Duration)
{
    if (AC_BaseCharacter* OwnerCharacter = Cast<AC_BaseCharacter>(Owner))
    {
        //记录来源刻印与等级：3 级解隐攻击 ×1.5（§3.6）
        OwnerCharacter->SetInvisible(Duration, this, CurrentLevel);
    }
}

void UC_GlyphBase::BreakInvisible(AActor* Owner)
{
    if (AC_BaseCharacter* OwnerCharacter = Cast<AC_BaseCharacter>(Owner))
    {
        OwnerCharacter->ClearStatus(EGlyphStatusType::Invisible);
    }
}

void UC_GlyphBase::ApplyDamageImmune(AActor* Target, float Duration)
{
    if (AC_BaseCharacter* TargetCharacter = Cast<AC_BaseCharacter>(Target))
    {
        TargetCharacter->AddStatus(EGlyphStatusType::DamageImmune, 0.f, Duration);
    }
}

void UC_GlyphBase::ApplyGuard(AActor* Target, float ReductionPercent, float Duration)
{
    if (AC_BaseCharacter* TargetCharacter = Cast<AC_BaseCharacter>(Target))
    {
        TargetCharacter->AddStatus(EGlyphStatusType::Guard, FMath::Clamp(ReductionPercent, 0.f, 1.f), Duration);
    }
}

void UC_GlyphBase::CleanseDebuffs(AActor* Target, float ImmunityDuration)
{
    AC_BaseCharacter* TargetCharacter = Cast<AC_BaseCharacter>(Target);
    if (!IsValid(TargetCharacter)) return;

    //1) 状态层 debuff
    TargetCharacter->ClearStatus(EGlyphStatusType::Slow);
    TargetCharacter->ClearStatus(EGlyphStatusType::Root);
    TargetCharacter->ClearStatus(EGlyphStatusType::Wet);
    TargetCharacter->ClearStatus(EGlyphStatusType::Blinded);
    TargetCharacter->ClearStatus(EGlyphStatusType::Taunted);

    //2) 周期型 DOT GE（Tags.States.DOT.*）
    if (UAbilitySystemComponent* ASC = TargetCharacter->GetAbilitySystemComponent())
    {
        FGameplayTagContainer DotTags;
        const FName DotLeafNames[] = {
            FName(TEXT("Tags.States.DOT.Fire")), FName(TEXT("Tags.States.DOT.Water")),
            FName(TEXT("Tags.States.DOT.Wind")), FName(TEXT("Tags.States.DOT.Soil"))
        };
        for (const FName& TagName : DotLeafNames)
        {
            const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(TagName, false);
            if (Tag.IsValid()) DotTags.AddTag(Tag);
        }
        if (DotTags.Num() > 0)
        {
            const TArray<FActiveGameplayEffectHandle> DotHandles = ASC->GetActiveEffects(FGameplayEffectQuery::MakeQuery_MatchAnyEffectTags(DotTags));
            for (const FActiveGameplayEffectHandle& Handle : DotHandles)
            {
                ASC->RemoveActiveGameplayEffect(Handle);
            }
        }
    }

    //3) 免疫 debuff（状态层 DebuffImmune 期间拒绝新减益）
    if (ImmunityDuration > 0.f)
    {
        TargetCharacter->AddStatus(EGlyphStatusType::DebuffImmune, 0.f, ImmunityDuration);
    }
}

FGlyphDamageWatchHandle UC_GlyphBase::BindOwnerDamaged(TFunction<void(float RawDamage, float FinalDamage)> Callback)
{
    AC_BaseCharacter* OwnerCharacter = GetOwnerCharacter();
    if (!IsValid(OwnerCharacter) || !Callback) return FGlyphDamageWatchHandle();

    const FGlyphDamageWatchHandle Handle = OwnerCharacter->BindOwnerDamaged(MoveTemp(Callback));
    if (Handle.IsValid()) BoundDamageWatches.Add(Handle);
    return Handle;
}

void UC_GlyphBase::UnbindOwnerDamaged(FGlyphDamageWatchHandle Handle)
{
    if (!Handle.IsValid()) return;
    if (AC_BaseCharacter* OwnerCharacter = GetOwnerCharacter())
    {
        OwnerCharacter->UnbindOwnerDamaged(Handle);
    }
    BoundDamageWatches.RemoveAll([&Handle](const FGlyphDamageWatchHandle& Entry) { return Entry.Id == Handle.Id; });
}

//---- 12 枚：生成物（§4.6）----

AC_GlyphProjectile* UC_GlyphBase::SpawnProjectile(const FGlyphProjectileParams& Params)
{
    UWorld* World = GetWorld();
    if (!IsValid(World)) return nullptr;
    AC_BaseCharacter* OwnerCharacter = GetOwnerCharacter();

    FGlyphProjectileParams InitParams = Params;
    //间隙变位「穿透障碍」（bIgnoreObstacle）同时让直线投射物贯穿敌人：命中不销毁（投射物内按每目标 1 次去重）；追踪弹保持单体
    if (RunningConfiguration.bIgnoreObstacle && InitParams.PenetrateCount >= 0 && InitParams.Motion == EGlyphProjectileMotion::Linear)
    {
        InitParams.PenetrateCount = -1;
    }
    if (InitParams.Origin.IsNearlyZero())
    {
        //未指定原点：施法者位置 + 上方 60cm
        InitParams.Origin = GetOwnerLocation() + FVector(0.f, 0.f, 60.f);
    }
    InitParams.Direction.Z = 0.f;
    if (!InitParams.Direction.Normalize()) InitParams.Direction = FVector::ForwardVector;

    UClass* SpawnClass = IsValid(ProjectileClass) ? ProjectileClass.Get() : AC_GlyphProjectile::StaticClass();
    const FTransform Transform(InitParams.Direction.Rotation(), InitParams.Origin);
    AC_GlyphProjectile* Projectile = World->SpawnActorDeferred<AC_GlyphProjectile>(SpawnClass, Transform, OwnerCharacter, OwnerCharacter, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!IsValid(Projectile)) return nullptr;

    Projectile->Glyph = TWeakObjectPtr<UC_GlyphBase>(this);
    Projectile->InitProjectile(InitParams, this, OwnerCharacter);
    Projectile->FinishSpawning(Transform);
    return Projectile;
}

TArray<AC_GlyphProjectile*> UC_GlyphBase::FireProjectileVolley(const FGlyphProjectileParams& BaseParams, const TArray<FVector>& Directions, float PerShotInterval)
{
    TArray<AC_GlyphProjectile*> Spawned;
    if (Directions.Num() == 0) return Spawned;

    //不间隔：立即全部生成
    if (PerShotInterval <= 0.f)
    {
        for (const FVector& Direction : Directions)
        {
            FGlyphProjectileParams Copy = BaseParams;
            Copy.Direction = Direction;
            if (AC_GlyphProjectile* Projectile = SpawnProjectile(Copy)) Spawned.Add(Projectile);
        }
        return Spawned;
    }

    //连射：首发生成，其余由执行内延迟生成
    for (int32 Index = 0; Index < Directions.Num(); ++Index)
    {
        FGlyphProjectileParams Copy = BaseParams;
        Copy.Direction = Directions[Index];
        if (Index == 0)
        {
            if (AC_GlyphProjectile* Projectile = SpawnProjectile(Copy)) Spawned.Add(Projectile);
        }
        else
        {
            TWeakObjectPtr<UC_GlyphBase> WeakThis(this);
            ScheduleDelayed(PerShotInterval * Index, [WeakThis, Copy]()
            {
                if (UC_GlyphBase* Glyph = WeakThis.Get()) Glyph->SpawnProjectile(Copy);
            });
        }
    }
    return Spawned;
}

AC_GlyphField* UC_GlyphBase::SpawnField(const FGlyphFieldParams& Params)
{
    UWorld* World = GetWorld();
    if (!IsValid(World)) return nullptr;
    AC_BaseCharacter* OwnerCharacter = GetOwnerCharacter();

    FVector SpawnLocation = Params.Location;
    FRotator SpawnRotation = FRotator::ZeroRotator;
    if (Params.Shape == EGlyphFieldShape::Segment)
    {
        SpawnLocation = (Params.SegmentStart + Params.SegmentEnd) * 0.5f;
        SpawnRotation = (Params.SegmentEnd - Params.SegmentStart).Rotation();
    }

    UClass* SpawnClass = IsValid(FieldClass) ? FieldClass.Get() : AC_GlyphField::StaticClass();
    const FTransform Transform(SpawnRotation, SpawnLocation);
    AC_GlyphField* Field = World->SpawnActorDeferred<AC_GlyphField>(SpawnClass, Transform, OwnerCharacter, OwnerCharacter, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!IsValid(Field)) return nullptr;

    Field->Glyph = TWeakObjectPtr<UC_GlyphBase>(this);
    Field->InitField(Params, this, OwnerCharacter);
    Field->FinishSpawning(Transform);
    return Field;
}

AC_GlyphDust* UC_GlyphBase::SpawnDust(const FGlyphDustParams& Params)
{
    UWorld* World = GetWorld();
    if (!IsValid(World)) return nullptr;
    AC_BaseCharacter* OwnerCharacter = GetOwnerCharacter();

    UClass* SpawnClass = IsValid(DustClass) ? DustClass.Get() : AC_GlyphDust::StaticClass();
    const FTransform Transform(FRotator::ZeroRotator, Params.Location);
    AC_GlyphDust* Dust = World->SpawnActorDeferred<AC_GlyphDust>(SpawnClass, Transform, OwnerCharacter, OwnerCharacter, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!IsValid(Dust)) return nullptr;

    Dust->Glyph = TWeakObjectPtr<UC_GlyphBase>(this);
    Dust->InitDust(Params, this, OwnerCharacter, DefaultDamageEffect);
    Dust->FinishSpawning(Transform);
    return Dust;
}

AC_GlyphSummonActor* UC_GlyphBase::SpawnSummon(const FGlyphSummonParams& Params)
{
    UWorld* World = GetWorld();
    if (!IsValid(World)) return nullptr;
    AC_BaseCharacter* OwnerCharacter = GetOwnerCharacter();

    UClass* SpawnClass = IsValid(SummonClass) ? SummonClass.Get() : AC_GlyphSummonActor::StaticClass();
    FVector Direction = Params.Forward;
    Direction.Z = 0.f;
    if (!Direction.Normalize()) Direction = FVector::ForwardVector;
    const FTransform Transform(Direction.Rotation(), Params.Location);
    AC_GlyphSummonActor* Summon = World->SpawnActorDeferred<AC_GlyphSummonActor>(SpawnClass, Transform, OwnerCharacter, OwnerCharacter, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!IsValid(Summon)) return nullptr;

    Summon->InitSummon(Params, this, OwnerCharacter, DefaultDamageEffect);
    Summon->FinishSpawning(Transform);
    return Summon;
}

//---- 12 枚：移动与位移（§4.3）----

void UC_GlyphBase::MoveOwner(const FGlyphMoveRequest& Request)
{
    AC_BaseCharacter* OwnerCharacter = GetOwnerCharacter();
    if (!IsValid(OwnerCharacter)) return;

    StopMoveInternal(false);

    FVector Direction = Request.Direction;
    Direction.Z = 0.f;
    if (!Direction.Normalize()) Direction = FVector::ForwardVector;
    const float Distance = FMath::Max(0.f, Request.Distance);

    //Blink 或零时长：立即位移
    if (Request.Mode == EGlyphMoveMode::Blink || Request.Duration <= 0.f)
    {
        const bool bSweep = Request.Mode == EGlyphMoveMode::Sweep;
        OwnerCharacter->SetActorLocation(OwnerCharacter->GetActorLocation() + Direction * Distance, bSweep);
        if (Request.OnFinished) Request.OnFinished();
        return;
    }

    UWorld* World = GetWorld();
    if (!IsValid(World)) return;

    ActiveMove = FGlyphActiveMove();
    ActiveMove.bActive = true;
    ActiveMove.Direction = Direction;
    ActiveMove.Distance = Distance;
    ActiveMove.Duration = Request.Duration;
    ActiveMove.bGhost = Request.Mode == EGlyphMoveMode::Ghost;
    //OnTravel 始终广播（燃屑变位等沿轨迹生成粉尘用）；没有监听者时无副作用
    ActiveMove.bEmitTravel = true;
    ActiveMove.bArc = Request.ArcHeight > 0.f;
    ActiveMove.ArcHeight = FMath::Max(0.f, Request.ArcHeight);
    ActiveMove.BaseZ = OwnerCharacter->GetActorLocation().Z;
    ActiveMove.OnFinished = Request.OnFinished;
    ActiveMove.LastTickTime = World->GetTimeSeconds();

    //Ghost：位移期间关闭角色碰撞（穿敌穿障碍；否则 CharacterMovement 会把角色从敌人胶囊里推出来）
    if (ActiveMove.bGhost)
    {
        OwnerCharacter->SetActorEnableCollision(false);
    }

    const uint64 Token = ExecutionToken;
    World->GetTimerManager().SetTimer(ActiveMove.TimerHandle, FTimerDelegate::CreateWeakLambda(this, [this, Token]()
    {
        if (Token != ExecutionToken || !IsExecutionValid()) return;
        TickMoveOwner();
    }), 0.01f, true);
}

void UC_GlyphBase::TickMoveOwner()
{
    if (!ActiveMove.bActive) return;
    UWorld* World = GetWorld();
    AC_BaseCharacter* OwnerCharacter = GetOwnerCharacter();
    if (!IsValid(World) || !IsValid(OwnerCharacter))
    {
        StopMoveInternal(false);
        return;
    }

    const double Now = World->GetTimeSeconds();
    const float Delta = static_cast<float>(FMath::Clamp(Now - ActiveMove.LastTickTime, 0.0, 0.1));
    ActiveMove.LastTickTime = Now;
    ActiveMove.Elapsed += Delta;

    //按时间均匀推进：Duration 内走满 Distance
    const float Alpha = ActiveMove.Duration > 0.f ? FMath::Clamp(ActiveMove.Elapsed / ActiveMove.Duration, 0.f, 1.f) : 1.f;
    const float StepDistance = FMath::Max(0.f, ActiveMove.Distance * Alpha - ActiveMove.Moved);

    //Z 轴抛物线（腾跃）：先抬到当前时刻弧高，再做水平扫掠（可在抬升高度越过矮目标）
    if (ActiveMove.bArc)
    {
        const float ArcZ = FMath::Sin(Alpha * PI) * ActiveMove.ArcHeight;
        FVector Lifted = OwnerCharacter->GetActorLocation();
        Lifted.Z = ActiveMove.BaseZ + ArcZ;
        OwnerCharacter->SetActorLocation(Lifted, /*bSweep*/false);
    }

    bool bBlocked = false;
    if (StepDistance > 0.f)
    {
        const FVector From = OwnerCharacter->GetActorLocation();
        const FVector To = From + ActiveMove.Direction * StepDistance;
        if (ActiveMove.bGhost)
        {
            OwnerCharacter->SetActorLocation(To, /*bSweep*/false);
        }
        else
        {
            FHitResult Hit;
            bBlocked = !OwnerCharacter->SetActorLocation(To, /*bSweep*/true, &Hit, ETeleportType::None);
        }
        const float ActuallyMoved = FVector::Dist(From, OwnerCharacter->GetActorLocation());
        ActiveMove.Moved += ActuallyMoved;

        //沿途按距离广播 OnTravel（燃屑变位等）
        if (ActiveMove.bEmitTravel)
        {
            ActiveMove.TravelAccumulated += ActuallyMoved;
            while (ActiveMove.TravelAccumulated >= TravelEventDistance)
            {
                ActiveMove.TravelAccumulated -= TravelEventDistance;
                FGlyphEventContext EventContext;
                EventContext.BaseGlyph = this;
                EventContext.EventLocation = OwnerCharacter->GetActorLocation();
                EventContext.EventToward = ActiveMove.Direction;
                EventContext.HitActor = nullptr;
                BaseEvent(EBaseEventType::OnTravel, EventContext);
            }
        }
    }

    if (bBlocked || Alpha >= 1.f)
    {
        StopMoveInternal(true);
    }
}

void UC_GlyphBase::StopMoveInternal(bool bInvokeOnFinished)
{
    if (!ActiveMove.bActive) return;
    ActiveMove.bActive = false;
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(ActiveMove.TimerHandle);
    }

    //收尾：还原 Z（弧线被打断 / 结束时落回原高度）与碰撞（Ghost 期间关闭）
    if (AC_BaseCharacter* OwnerCharacter = GetOwnerCharacter())
    {
        if (ActiveMove.bArc || ActiveMove.bGhost)
        {
            FVector Location = OwnerCharacter->GetActorLocation();
            if (ActiveMove.bArc) Location.Z = ActiveMove.BaseZ;
            OwnerCharacter->SetActorLocation(Location, /*bSweep*/false);
        }
        if (ActiveMove.bGhost)
        {
            OwnerCharacter->SetActorEnableCollision(true);
        }
    }

    TFunction<void()> OnFinished = MoveTemp(ActiveMove.OnFinished);
    ActiveMove = FGlyphActiveMove();
    if (bInvokeOnFinished && OnFinished) OnFinished();
}

void UC_GlyphBase::StopMove()
{
    //提前结束位移（潮雾 / 沉砾）：触发 OnFinished，保证破土等收尾结算
    if (ActiveMove.bActive) StopMoveInternal(true);
}

void UC_GlyphBase::TeleportOwner(const FVector& Location)
{
    if (AC_BaseCharacter* OwnerCharacter = GetOwnerCharacter())
    {
        StopMoveInternal(false);
        OwnerCharacter->SetActorLocation(Location, /*bSweep*/false);
    }
}

void UC_GlyphBase::ApplyKnockback(AActor* Target, const FVector& Direction, float Distance, float Duration, float LaunchZ)
{
    if (AC_BaseCharacter* TargetCharacter = Cast<AC_BaseCharacter>(Target))
    {
        TargetCharacter->ApplyKnockbackMotion(Direction, Distance, Duration, LaunchZ);
    }
}

void UC_GlyphBase::ApplyPullStep(AActor* Target, const FVector& Center, float StrengthPerSecond, float DeltaTime)
{
    if (AC_BaseCharacter* TargetCharacter = Cast<AC_BaseCharacter>(Target))
    {
        TargetCharacter->ApplyPullStepMotion(Center, StrengthPerSecond, DeltaTime);
    }
}

void UC_GlyphBase::SetMoveSpeedRate(float Rate, float Duration)
{
    if (AC_BaseCharacter* OwnerCharacter = GetOwnerCharacter())
    {
        //按 Source=this 登记：执行结束 CleanupExecution 自动移除
        OwnerCharacter->AddMoveSpeedModifier(this, Rate, Duration);
    }
}

//---- 12 枚：连段（Combo，§3.4.1）----

const TArray<float>* UC_GlyphBase::GetActiveComboWindows() const
{
    const int32 LevelIndex = FMath::Clamp(CurrentLevel, 1, 3) - 1;
    if (!LevelConfigurations.IsValidIndex(LevelIndex)) return nullptr;

    const FGlyphLevelConfig& LevelConfig = LevelConfigurations[LevelIndex];
    switch (GlyphType)
    {
    case EGlyphType::AttackBase: return &LevelConfig.AttackComboWindows;
    case EGlyphType::SkillBase:  return &LevelConfig.SkillComboWindows;
    case EGlyphType::MoveBase:   return &LevelConfig.MoveComboWindows;
    default:                     return nullptr;
    }
}

void UC_GlyphBase::OpenComboWindow(int32 CompletedStageIndex)
{
    if (!IsExecutionValid()) return;
    const TArray<float>* Windows = GetActiveComboWindows();
    if (!Windows || !Windows->IsValidIndex(CompletedStageIndex)) return;
    const float WindowTime = (*Windows)[CompletedStageIndex];
    if (WindowTime <= 0.f) return;

    //连段中：冷却延迟到连段结束 / 窗口过期 / 提前结束时结算
    bCooldownPending = true;
    const uint64 Token = ExecutionToken;
    const uint32 Generation = ++ComboGeneration;

    const bool bOpened = OpenInputWindow(GlyphType, WindowTime, [this, Token, Generation, CompletedStageIndex](int32)
    {
        if (Token != ExecutionToken || Generation != ComboGeneration) return;
        HandleComboStageInput(CompletedStageIndex);
    });
    if (!bOpened)
    {
        //窗口无法打开：按连段结束处理，冷却不悬空
        FinishCombo();
        return;
    }

    //窗口到期未输入：结束连段并收尾
    TWeakObjectPtr<UC_GlyphBase> WeakThis(this);
    ScheduleDelayed(WindowTime, [WeakThis, Token, Generation]()
    {
        UC_GlyphBase* Glyph = WeakThis.Get();
        if (!IsValid(Glyph) || Token != Glyph->ExecutionToken || Generation != Glyph->ComboGeneration) return;
        Glyph->FinishCombo();
        Glyph->EndAction();
    });
}

void UC_GlyphBase::HandleComboStageInput(int32 CompletedStageIndex)
{
    const uint64 Token = ExecutionToken;
    const int32 NextStage = CompletedStageIndex + 1;
    ComboStageIndex = NextStage;
    //使旧窗口的到期定时器失效
    ++ComboGeneration;

    ExecuteComboStage(NextStage);

    //子类段执行内可能已结束执行（EndAction / InterruptExecution）
    if (Token != ExecutionToken || !IsExecutionValid()) return;

    const TArray<float>* Windows = GetActiveComboWindows();
    const bool bHasNextWindow = Windows && Windows->IsValidIndex(NextStage) && (*Windows)[NextStage] > 0.f;
    if (bHasNextWindow)
    {
        OpenComboWindow(NextStage);
        return;
    }
    //最后一段：立即进入冷却（子类段执行里自行收尾时间轴 / EndAction）
    FinishCombo();
}

void UC_GlyphBase::FinishCombo()
{
    ++ComboGeneration;
    ComboStageIndex = -1;

    //关闭该槽连段窗口
    if (AC_BaseCharacter* OwnerCharacter = GetOwnerCharacter())
    {
        if (IsValid(OwnerCharacter->GlyphInventoryComponent))
        {
            OwnerCharacter->GlyphInventoryComponent->CloseInputWindow(GlyphType);
        }
    }

    //延迟冷却在此生效
    if (bCooldownPending)
    {
        bCooldownPending = false;
        ApplyCooldown(GlyphType);
    }
}

//---- 12 枚：时间轴构造辅助 / 配置驱动判定 ----

FGlyphTimelineEvent UC_GlyphBase::MakeTimelineEvent(float Time, FName EventName, float Interval, int32 Count)
{
    FGlyphTimelineEvent Event;
    Event.Time = Time;
    Event.EventName = EventName;
    Event.Interval = Interval;
    Event.Count = Count;
    return Event;
}

FGlyphTimeline UC_GlyphBase::MakeTimeline(float Duration, std::initializer_list<FGlyphTimelineEvent> Events)
{
    FGlyphTimeline Timeline;
    Timeline.Duration = Duration;
    Timeline.Events = TArray<FGlyphTimelineEvent>(Events);
    return Timeline;
}

TArray<AActor*> UC_GlyphBase::HitCheckForwardBox(const FGlyphConfigurationContext& Config, bool bIncludeDust)
{
    AActor* Avatar = GetAvatar();
    const FVector Size = Config.CollisionSize;
    const FVector HalfExtent(FMath::Max(1.f, Size.X * 0.5f), FMath::Max(1.f, Size.Y * 0.5f), FMath::Max(1.f, Size.Z * 0.5f));
    const float ForwardOffset = Config.HitBoxForwardOffset + HalfExtent.X;
    return BoxCollisionOverlapCheckEx(Avatar, HalfExtent, ForwardOffset, Config.HitBoxElevationOffset, false, true, Config.bIgnoreObstacle, bIncludeDust);
}

TArray<AActor*> UC_GlyphBase::HitCheckRadialSphere(const FGlyphConfigurationContext& Config, bool bIncludeDust)
{
    AActor* Avatar = GetAvatar();
    const float Radius = FMath::Max(1.f, Config.CollisionSize.X);
    return SphereCollisionOverlapCheckEx(Avatar, Radius, Config.HitBoxForwardOffset, Config.HitBoxElevationOffset, false, true, Config.bIgnoreObstacle, bIncludeDust);
}

TArray<AActor*> UC_GlyphBase::HitCheckForwardLine(const FGlyphConfigurationContext& Config, bool bIncludeDust)
{
    AActor* Avatar = GetAvatar();
    const float Length = FMath::Max(0.f, Config.CollisionSize.X);
    return LineCollisionHitCheckEx(Avatar, Length, Config.HitBoxForwardOffset, Config.HitBoxElevationOffset, false, true, Config.bIgnoreObstacle, bIncludeDust);
}

//---- 灰盒美术（C++ 实现）：BP 表现钩子的默认实现 ----

void UC_GlyphBase::OnTimelineNotify_Implementation(FName EventName)
{
    //时间轴事件（含 Begin / End / 手动通知）→ C++ 灰盒表现路由（《刻印灰盒美术方案》§8.7）
    GreyVfx::HandleGlyphVisualEvent(this, EventName);
}

void UC_GlyphBase::OnDamageDealtNotify_Implementation(AActor* Target, FVector HitLocation, float Damage)
{
    //所有刻印命中统一的 HitSpark（近战 / 投射物 / 场 / 粉尘命中都会走 ApplyDamageToTarget）
    if (!GreyVfx::IsEnabled()) return;
    if (UWorld* World = GetWorld())
    {
        GreyVfx::SpawnHitSpark(World, HitLocation, GreyVfx::GetGlyphColor(this));
    }
}




