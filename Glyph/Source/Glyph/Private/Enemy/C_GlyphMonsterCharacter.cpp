// Fill out your copyright notice in the Description page of Project Settings.


#include "Enemy/C_GlyphMonsterCharacter.h"
#include "Glyph/C_GlyphBase.h"
#include "Glyph/C_GlyphInventoryComponent.h"
#include "GlyphLog.h"

AC_GlyphMonsterCharacter::AC_GlyphMonsterCharacter()
{
	//D1-1：库存组件只由玩家与刻印怪创建，小怪不持有
	GlyphInventoryComponent = CreateDefaultSubobject<UC_GlyphInventoryComponent>("GlyphInventoryComponent");
}

void AC_GlyphMonsterCharacter::GiveGlyph(int32 Level, TMap<TSubclassOf<UC_GlyphBase>, float> GlyphPool)
{
    TArray<TSubclassOf<UC_GlyphBase>> SelectedGlyphs = GetMultipleRandomWeightedGlyphs(GlyphPool, Level);
    EGlyphType SlotTypes[] = {EGlyphType::AttackBase, EGlyphType::SkillBase,EGlyphType::MoveBase, EGlyphType::AttackVariant,EGlyphType::SkillVariant,EGlyphType::MoveVariant};

    FString SelectedIDs;
    for (const TSubclassOf<UC_GlyphBase>& SelectedClass : SelectedGlyphs)
    {
        const UC_GlyphBase* SelectedDefault = IsValid(SelectedClass) ? SelectedClass->GetDefaultObject<UC_GlyphBase>() : nullptr;
        const FString SelectedID = IsValid(SelectedDefault) ? SelectedDefault->GetGlyphID().ToString() : TEXT("Invalid");
        SelectedIDs += SelectedIDs.IsEmpty() ? SelectedID : TEXT(", ") + SelectedID;
    }
    UE_LOG(LogGlyph, Log, TEXT("%s GiveGlyph: Level=%d selected=%d [%s]"),
        *GetNameSafe(this), Level, SelectedGlyphs.Num(), *SelectedIDs);

    if (!IsValid(GlyphInventoryComponent))
    {
        UE_LOG(LogGlyph, Warning, TEXT("%s GiveGlyph: GlyphInventoryComponent is invalid"), *GetNameSafe(this));
        BP_BeginInit(Level);
        return;
    }

    for (int32 i = 0; i < SelectedGlyphs.Num() && i < 6; i++)
    {
        UC_GlyphBase* Glyph = GlyphInventoryComponent->AddGlyph(SelectedGlyphs[i]);
        if (Glyph)GlyphInventoryComponent->SetGlyphType(Glyph, SlotTypes[i]);
    }

    BP_BeginInit(Level);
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
