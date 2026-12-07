// D2-2：库容测试用事件监听器

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "C_GlyphInventoryTestListener.generated.h"

UCLASS()
class UC_GlyphInventoryTestListener : public UObject
{
	GENERATED_BODY()

public:
	int32 ResonanceCount = 0;
	int32 AcquiredCount = 0;
	int32 PendingCount = 0;
	FName LastResonanceID;

	UFUNCTION()
	void HandleResonance(FName GlyphID, int32 Amount);

	UFUNCTION()
	void HandleAcquired(FName GlyphID, int32 Level);

	UFUNCTION()
	void HandlePending();
};
