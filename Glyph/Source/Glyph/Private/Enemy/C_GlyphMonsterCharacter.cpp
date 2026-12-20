// Fill out your copyright notice in the Description page of Project Settings.


#include "Enemy/C_GlyphMonsterCharacter.h"

#include "Ability/C_AttributeSet.h"
#include "Ability/C_Tags.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "GameplayEffect.h"
#include "Glyph/C_GlyphBase.h"
#include "Glyph/C_GlyphInventoryComponent.h"
#include "GlyphLog.h"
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

	//D3：Heal 门槛的短重试冷却复用技能 CD GE
	static ConstructorHelpers::FClassFinder<UGameplayEffect> SkillCDFinder(TEXT("/Game/Game/AbilitySystem/Effect/Cooldown/GE_SkillCD"));
	if (SkillCDFinder.Succeeded())SkillGateCooldownEffect = SkillCDFinder.Class;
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

    UE_LOG(LogGlyph, Log, TEXT("%s boss configured: Size=%d Scale=%.2f Slots=%d"),
        *GetNameSafe(this), static_cast<int32>(InSize), VisualScale, Assignments.Num());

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
