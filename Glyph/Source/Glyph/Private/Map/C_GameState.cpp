// Fill out your copyright notice in the Description page of Project Settings.


#include "Map/C_GameState.h"
#include "GlyphLog.h"

namespace
{
	FString GetPheromoneAttributeName(EGlyphAttribute Attribute)
	{
		const UEnum* AttributeEnum = StaticEnum<EGlyphAttribute>();
		return IsValid(AttributeEnum) ? AttributeEnum->GetNameStringByValue(static_cast<int64>(Attribute)) : TEXT("Unknown");
	}

	FString GetPheromoneSlotName(EGlyphType SlotType)
	{
		switch (SlotType)
		{
		case EGlyphType::AttackBase:    return TEXT("AttackBase");
		case EGlyphType::AttackVariant: return TEXT("AttackVariant");
		case EGlyphType::SkillBase:     return TEXT("SkillBase");
		case EGlyphType::SkillVariant:  return TEXT("SkillVariant");
		case EGlyphType::MoveBase:      return TEXT("MoveBase");
		case EGlyphType::MoveVariant:   return TEXT("MoveVariant");
		default:                        return TEXT("None");
		}
	}
}

void AC_GameState::SetFlowState(int32 NewLayer, EGamePhase NewPhase)
{
    if (CurrentLayer == NewLayer && CurrentPhase == NewPhase)
    {
        return;
    }

    CurrentLayer = NewLayer;
    CurrentPhase = NewPhase;

    const UEnum* PhaseEnum = StaticEnum<EGamePhase>();
    const FString PhaseName = IsValid(PhaseEnum)
        ? PhaseEnum->GetNameStringByValue(static_cast<int64>(NewPhase))
        : TEXT("Unknown");
    UE_LOG(LogGlyph, Verbose, TEXT("GameState flow: Layer=%d Phase=%s"), CurrentLayer, *PhaseName);

    OnFlowChanged.Broadcast(NewPhase, NewLayer);
}

void AC_GameState::AddPheromone(EGlyphAttribute Attribute, float Amount)
{
    if (Attribute == EGlyphAttribute::None || Amount <= 0.f)
    {
        UE_LOG(LogGlyph, Verbose, TEXT("Pheromone add ignored: Attribute=%s Amount=%.2f"),
            *GetPheromoneAttributeName(Attribute), Amount);
        return;
    }

    PheromoneData.Add(Attribute, Amount);
    UE_LOG(LogGlyph, Verbose, TEXT("Pheromone added: %s +%.2f Total=%.2f"),
        *GetPheromoneAttributeName(Attribute), Amount, PheromoneData.TotalAmount);

    OnPheromoneChanged.Broadcast();
}

void AC_GameState::AddPheromoneKill(EGlyphAttribute Attribute, FName GlyphID, EGlyphType SlotType, float Amount, int32 KillCount)
{
	if (Attribute == EGlyphAttribute::None || Amount <= 0.f || KillCount <= 0)
	{
		UE_LOG(LogGlyph, Verbose, TEXT("Pheromone kill ignored: Attribute=%s Glyph=%s Slot=%s Amount=%.2f Count=%d"),
			*GetPheromoneAttributeName(Attribute), *GlyphID.ToString(), *GetPheromoneSlotName(SlotType), Amount, KillCount);
		return;
	}

	PheromoneData.AddKill(Attribute, GlyphID, SlotType, Amount, KillCount);
	UE_LOG(LogGlyph, Log, TEXT("Pheromone from kill: Element=%s Glyph=%s Slot=%s Amount=%.2f Count=%d Total=%.2f"),
		*GetPheromoneAttributeName(Attribute), *GlyphID.ToString(), *GetPheromoneSlotName(SlotType),
		Amount, KillCount, PheromoneData.TotalAmount);

	OnPheromoneChanged.Broadcast();
}

FPheromoneData AC_GameState::AbsorbPheromone()
{
    const FPheromoneData Snapshot = PheromoneData.Absorb();

    UE_LOG(LogGlyph, Log, TEXT("Pheromone absorbed: Total=%.2f"), Snapshot.TotalAmount);
    OnPheromoneChanged.Broadcast();

    return Snapshot;
}

void AC_GameState::ClearPheromone()
{
    PheromoneData.Clear();
    UE_LOG(LogGlyph, Verbose, TEXT("Pheromone cleared"));
    OnPheromoneChanged.Broadcast();
}

float AC_GameState::GetPheromoneAmount(EGlyphAttribute Attribute) const
{
    return PheromoneData.GetAmount(Attribute);
}

float AC_GameState::GetPheromoneTotal() const
{
    return PheromoneData.TotalAmount;
}
