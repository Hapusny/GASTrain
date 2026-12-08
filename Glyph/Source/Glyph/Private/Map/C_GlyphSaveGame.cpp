// D2-4：元进度存档实现

#include "Map/C_GlyphSaveGame.h"

#include "GlyphLog.h"
#include "Kismet/GameplayStatics.h"

int32 UGlyphSaveGame::GetResonance(FName GlyphID) const
{
	const int32* Found = Resonance.Find(GlyphID);
	return Found ? *Found : 0;
}

int32 UGlyphSaveGame::GetTotalResonance() const
{
	int32 Total = 0;
	for (const TPair<FName, int32>& Pair : Resonance)
	{
		Total += Pair.Value;
	}
	return Total;
}

bool UGlyphSaveGame::AddResonance(FName GlyphID, int32 Amount)
{
	if (GlyphID.IsNone() || Amount <= 0)
	{
		UE_LOG(LogGlyph, Warning, TEXT("SaveGame AddResonance rejected: ID=%s Amount=%d"),
			*GlyphID.ToString(), Amount);
		return false;
	}

	int32& Count = Resonance.FindOrAdd(GlyphID);
	Count += Amount;
	return true;
}

bool UGlyphSaveGame::IsUnlockedForInitialPool(FName GlyphID) const
{
	return UnlockedInitialPool.Contains(GlyphID);
}

bool UGlyphSaveGame::SaveToSlot(const FString& SlotName)
{
	if (SlotName.IsEmpty())
	{
		UE_LOG(LogGlyph, Warning, TEXT("Meta save rejected: slot name is empty"));
		return false;
	}

	//不在此处强制版本号：新建对象默认即 CurrentSaveVersion，测试需写入旧版本验证回退
	const bool bSaved = UGameplayStatics::SaveGameToSlot(this, SlotName, 0);
	if (bSaved)
	{
		UE_LOG(LogGlyph, Log, TEXT("Meta save ok: Slot=%s Version=%d ResonanceTotal=%d Unlocked=%d HintsSeen=%s"),
			*SlotName, SaveVersion, GetTotalResonance(), UnlockedInitialPool.Num(),
			bHintsSeen ? TEXT("true") : TEXT("false"));
	}
	else
	{
		UE_LOG(LogGlyph, Warning, TEXT("Meta save failed: Slot=%s Version=%d"), *SlotName, SaveVersion);
	}
	return bSaved;
}

UGlyphSaveGame* UGlyphSaveGame::LoadFromSlot(const FString& SlotName, bool& bOutLoaded)
{
	bOutLoaded = false;

	if (SlotName.IsEmpty())
	{
		UE_LOG(LogGlyph, Warning, TEXT("Meta load rejected: slot name is empty; using defaults"));
		return NewObject<UGlyphSaveGame>();
	}

	if (!UGameplayStatics::DoesSaveGameExist(SlotName, 0))
	{
		UE_LOG(LogGlyph, Log, TEXT("Meta save not found: Slot=%s; using defaults"), *SlotName);
		return NewObject<UGlyphSaveGame>();
	}

	USaveGame* Loaded = UGameplayStatics::LoadGameFromSlot(SlotName, 0);
	if (!IsValid(Loaded))
	{
		UE_LOG(LogGlyph, Warning, TEXT("Meta load failed: Slot=%s could not be read; using defaults"), *SlotName);
		return NewObject<UGlyphSaveGame>();
	}

	UGlyphSaveGame* Save = Cast<UGlyphSaveGame>(Loaded);
	if (!IsValid(Save))
	{
		UE_LOG(LogGlyph, Warning, TEXT("Meta load failed: Slot=%s holds %s instead of UGlyphSaveGame; using defaults"),
			*SlotName, *GetNameSafe(Loaded->GetClass()));
		return NewObject<UGlyphSaveGame>();
	}

	if (Save->SaveVersion != CurrentSaveVersion)
	{
		UE_LOG(LogGlyph, Warning, TEXT("Meta load failed: Slot=%s Version=%d (expected %d); using defaults"),
			*SlotName, Save->SaveVersion, CurrentSaveVersion);
		return NewObject<UGlyphSaveGame>();
	}

	bOutLoaded = true;
	UE_LOG(LogGlyph, Log, TEXT("Meta save loaded: Slot=%s Version=%d ResonanceTotal=%d Unlocked=%d HintsSeen=%s"),
		*SlotName, Save->SaveVersion, Save->GetTotalResonance(), Save->UnlockedInitialPool.Num(),
		Save->bHintsSeen ? TEXT("true") : TEXT("false"));
	return Save;
}
