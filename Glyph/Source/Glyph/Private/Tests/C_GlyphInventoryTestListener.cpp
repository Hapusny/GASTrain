// D2-2：库容测试用事件监听器

#include "Tests/C_GlyphInventoryTestListener.h"

void UC_GlyphInventoryTestListener::HandleResonance(FName GlyphID, int32 Amount)
{
	ResonanceCount += Amount;
	LastResonanceID = GlyphID;
}

void UC_GlyphInventoryTestListener::HandleAcquired(FName GlyphID, int32 Level)
{
	AcquiredCount++;
}

void UC_GlyphInventoryTestListener::HandlePending()
{
	PendingCount++;
}
