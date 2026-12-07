// Fill out your copyright notice in the Description page of Project Settings.


#include "Glyph/C_GlyphBase.h"
#include "Ability/C_GameplayAbility.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Glyph/C_GlyphSpawnActor.h"
#include "Character/C_BaseCharacter.h"
#include "AbilitySystemComponent.h"
#include "Ability/C_AttributeSet.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Ability/C_Tags.h"
#include "GlyphLog.h"

void UC_GlyphBase::ActivateGlyph()
{
    ApplyCooldown(GlyphType);
    if (GlyphType == EGlyphType::AttackBase) AttackBase();
    if (GlyphType == EGlyphType::SkillBase) SkillBase();
    if (GlyphType == EGlyphType::MoveBase) MoveBase();
}

FName UC_GlyphBase::GetGlyphID() const
{
    //D0-2：GlyphID 未填时回退 GlyphName，保证 8 枚 BP 迁移期唯一性可用
    return GlyphID.IsNone() ? GlyphName : GlyphID;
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
}

FGlyphConfigurationContext BuildRunningContext(
    const UC_GlyphBase* BaseGlyph,
    const UC_GlyphBase* VariantGlyph,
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
    switch (SlotType) {
    case EGlyphType::AttackBase: Context = BaseGlyph->AttackConfiguration; break;
    case EGlyphType::SkillBase:  Context = BaseGlyph->SkillConfiguration; break;
    case EGlyphType::MoveBase:   Context = BaseGlyph->MoveConfiguration; break;
    default:
        UE_LOG(LogGlyph, Warning, TEXT("BuildRunningContext: unsupported slot type %d for glyph %s"), static_cast<int32>(SlotType), *GetNameSafe(BaseGlyph));
        return Context;
    }

    //2. 等级缩放（等级 1 恒等；只缩放伤害/生成物伤害/效果时间）
    static const float DamageMultipliers[3] = { 1.0f, 1.25f, 1.5f };
    static const float EffectTimeMultipliers[3] = { 1.0f, 1.1f, 1.2f };
    const int32 LevelIndex = FMath::Clamp(Level, 1, 3) - 1;
    Context.Damage *= DamageMultipliers[LevelIndex];
    Context.SpawnActorContext.Damage *= DamageMultipliers[LevelIndex];
    Context.EffectTime *= EffectTimeMultipliers[LevelIndex];

    //3. 词条应用（顺序保持在变位预处理之前）
    for (const FGlyphAffix& Affix : Affixes)ApplyGlyphAffix(Context, Affix);

    //4. 变位预处理（PreProcessContext 为蓝图事件，非 const）；Cooldown/MontageRate/BaseTags 禁止改写
    if (IsValid(VariantGlyph)) {
        const float PreVariantCooldown = Context.Cooldown;
        const float PreVariantMontageRate = Context.MontageRate;
        const FGameplayTagContainer PreVariantBaseTags = Context.BaseTags;

        UC_GlyphBase* MutableVariant = const_cast<UC_GlyphBase*>(VariantGlyph);
        Context = MutableVariant->PreProcessContext(SlotType, Context);

        if (!FMath::IsNearlyEqual(Context.Cooldown, PreVariantCooldown)) {
            LogVariantWriteIgnored(VariantGlyph, TEXT("Cooldown"), PreVariantCooldown, Context.Cooldown);
            Context.Cooldown = PreVariantCooldown;
        }
        if (!FMath::IsNearlyEqual(Context.MontageRate, PreVariantMontageRate)) {
            LogVariantWriteIgnored(VariantGlyph, TEXT("MontageRate"), PreVariantMontageRate, Context.MontageRate);
            Context.MontageRate = PreVariantMontageRate;
        }
        if (Context.BaseTags != PreVariantBaseTags) {
            LogVariantWriteIgnored(VariantGlyph, TEXT("BaseTags"), 0.f, 0.f);
            Context.BaseTags = PreVariantBaseTags;
        }
    }

    //5. 钳制（蓄力结算在运行时完成后再调用一次）
    ClampConfigurationContext(Context);

    UE_LOG(LogGlyph, Verbose, TEXT("BuildRunningContext: Glyph=%s Slot=%d Level=%d Affixes=%d Damage=%.2f SpawnDamage=%.2f EffectTime=%.2f Cooldown=%.2f"),
        *BaseGlyph->GetGlyphID().ToString(), static_cast<int32>(SlotType), Level, Affixes.Num(),
        Context.Damage, Context.SpawnActorContext.Damage, Context.EffectTime, Context.Cooldown);

    return Context;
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

UAbilityTask_PlayMontageAndWait* UC_GlyphBase::CreatePlayMontageAndWaitTask(FName TaskInstanceName, UAnimMontage* MontageToPlay, float Rate, FName StartSection, bool bStopWhenAbilityEnds, float AnimRootMotionTranslationScale, float StartTimeSeconds, bool bAllowInterruptAfterBlendOut)
{
    if (!OwningAbility.IsValid())return nullptr;

    // 直接调用工厂函数生成，激活,绑定默认结束ability并返回
    UAbilityTask_PlayMontageAndWait* Task = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(OwningAbility.Get(), TaskInstanceName, MontageToPlay, Rate, StartSection, bStopWhenAbilityEnds, AnimRootMotionTranslationScale, StartTimeSeconds, bAllowInterruptAfterBlendOut);
    if (IsValid(Task)) {
        Task->ReadyForActivation();
        Task->OnBlendOut.AddUniqueDynamic(this, &ThisClass::TryEndAbility);
        Task->OnCancelled.AddUniqueDynamic(this, &ThisClass::TryEndAbility);
        Task->OnCompleted.AddUniqueDynamic(this, &ThisClass::TryEndAbility);
        Task->OnInterrupted.AddUniqueDynamic(this, &ThisClass::TryEndAbility);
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

TArray<AActor*> UC_GlyphBase::SphereCollisionOverlapCheck(AActor* AvatarActor, float HitBoxRadius, float HitBoxForwardOffset, float HitBoxElevationOffset, bool bDrawDebugs)
{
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
        ActorsHit.AddUnique(BaseCharacter);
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

TArray<AActor*> UC_GlyphBase::BoxCollisionOverlapCheck(AActor* AvatarActor, FVector BoxSize, float HitBoxForwardOffset, float HitBoxElevationOffset, bool bDrawDebugs)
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
        ActorsHit.AddUnique(BaseCharacter);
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

TArray<AActor*> UC_GlyphBase::LineCollisionHitCheck(AActor* AvatarActor, float Length, float HitBoxForwardOffset, float HitBoxElevationOffset, bool bDrawDebugs)
{
    if (!IsValid(AvatarActor))return TArray<AActor*>();
    FCollisionQueryParams QueryParams;
    QueryParams.AddIgnoredActor(AvatarActor);

    FCollisionResponseParams ResponseParams;
    ResponseParams.CollisionResponse.SetAllChannels(ECR_Ignore);
    ResponseParams.CollisionResponse.SetResponse(ECC_Pawn, ECR_Overlap);

    TArray<FHitResult> HitResults;

    const FVector Foward = AvatarActor->GetActorForwardVector() * HitBoxForwardOffset;
    const FVector Start = AvatarActor->GetActorLocation() + Foward + FVector(0.f, 0.f, HitBoxElevationOffset);
    const FVector End = Start + AvatarActor->GetActorForwardVector() * Length;

    UWorld* World = AvatarActor->GetWorld();
    if (!IsValid(World))return TArray<AActor*>();
    World->LineTraceMultiByChannel(HitResults, Start,End, ECC_Pawn, QueryParams, ResponseParams);

    TArray<AActor*> ActorsHit;

    for (const FHitResult& Result : HitResults) {
        AC_BaseCharacter* BaseCharacter = Cast<AC_BaseCharacter>(Result.GetActor());
        if (!IsValid(BaseCharacter))continue;
        ActorsHit.AddUnique(BaseCharacter);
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

float UC_GlyphBase::ApplyDamageToTarget(AActor* Target, float Damage, EGlyphAttribute Attribute, TSubclassOf<UGameplayEffect> DamageEffect,UObject* OptionalParticleSystem)
{
    if (!IsValid(Target))return 0.f;
    AC_BaseCharacter* TargetCharacter = Cast<AC_BaseCharacter>(Target);
    if (!IsValid(TargetCharacter))return 0.f;
    UAbilitySystemComponent* ASC = TargetCharacter->GetAbilitySystemComponent();
    if (!IsValid(ASC))return 0.f;

    //伤害处理
    Damage = FMath::Max(0.f, Damage);
    if (IsValid(DamageEffect)) {
        FGameplayEffectContextHandle ContextHandle = ASC->MakeEffectContext();
        ContextHandle.AddSourceObject(this);

        FGameplayEffectSpecHandle SpecHandle = ASC->MakeOutgoingSpec(DamageEffect, 1.f, ContextHandle);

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
            SpecHandle.Data->DynamicAssetTags.AddTag(ElementTag);
        }

        ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
    }

    //命中事件（M-03：OwningAbility 失效时跳过事件并记录日志，伤害已照常结算）
    AActor* Instigator = OwningAbility.IsValid() ? OwningAbility->GetAvatarActorFromActorInfo() : nullptr;
    if (!IsValid(Instigator))
    {
        UE_LOG(LogGlyph, Warning, TEXT("ApplyDamageToTarget: OwningAbility is invalid, hit event skipped (Glyph=%s)"), *GetNameSafe(this));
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
    BaseEvent(EBaseEventType::OnHit, EventContext);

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




