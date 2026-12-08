// D2-4：元进度存档；只存跨局数据（残响/初始池解锁/提示标记）

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "C_GlyphSaveGame.generated.h"

/**
 * D2-4：跨局元进度。
 * 不保存当局库容/槽位/信息素/预设；读档失败或版本不符时由 LoadFromSlot 回退默认值。
 */
UCLASS()
class GLYPH_API UGlyphSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr int32 CurrentSaveVersion = 1;

	UPROPERTY(BlueprintReadOnly, Category = "C|Save")
	int32 SaveVersion = CurrentSaveVersion;

	//GlyphID → 累计残响次数
	UPROPERTY(BlueprintReadOnly, Category = "C|Save")
	TMap<FName, int32> Resonance;

	//已解锁的初始池选项（GlyphID）
	UPROPERTY(BlueprintReadOnly, Category = "C|Save")
	TArray<FName> UnlockedInitialPool;

	//D4 引导使用；D2-4 只持久化
	UPROPERTY(BlueprintReadOnly, Category = "C|Save")
	bool bHintsSeen = false;

	UFUNCTION(BlueprintPure, Category = "C|Save")
	int32 GetResonance(FName GlyphID) const;

	UFUNCTION(BlueprintPure, Category = "C|Save")
	int32 GetTotalResonance() const;

	UFUNCTION(BlueprintCallable, Category = "C|Save")
	bool AddResonance(FName GlyphID, int32 Amount);

	UFUNCTION(BlueprintPure, Category = "C|Save")
	bool IsUnlockedForInitialPool(FName GlyphID) const;

	//写入指定槽位；返回是否成功
	bool SaveToSlot(const FString& SlotName);

	//读取指定槽位；缺失/类型不符/版本不符时返回默认对象并记日志
	static UGlyphSaveGame* LoadFromSlot(const FString& SlotName, bool& bOutLoaded);
};
