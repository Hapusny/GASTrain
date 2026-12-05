// Fill out your copyright notice in the Description page of Project Settings.


#include "Enemy/C_GlyphMonsterCharacter.h"
#include "Glyph/C_GlyphBase.h"
#include "Glyph/C_GlyphInventoryComponent.h"
#include "GlyphLog.h"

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
	//D1-1：库存组件只由玩家与刻印怪创建，小怪不持有
	GlyphInventoryComponent = CreateDefaultSubobject<UC_GlyphInventoryComponent>("GlyphInventoryComponent");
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
        GlyphInventoryComponent->SetGlyphType(Glyph, Assignment.SlotType);
    }

    BP_BeginInit(Assignments.Num());
}

void AC_GlyphMonsterCharacter::ApplyBossConfiguration(EBossSize InSize, const TArray<FGlyphSlotAssignment>& Assignments)
{
    //D1-4：先写体型，BP_BeginInit 内可直接读取用于外观/初始化
    BossSize = InSize;
    UE_LOG(LogGlyph, Log, TEXT("%s boss configured: Size=%d Slots=%d"),
        *GetNameSafe(this), static_cast<int32>(InSize), Assignments.Num());

    GiveGlyphAtSlots(Assignments);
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
