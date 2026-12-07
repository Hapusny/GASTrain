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
