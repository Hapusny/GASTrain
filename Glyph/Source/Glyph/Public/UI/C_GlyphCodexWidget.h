// D2-4：图鉴界面；纯 C++ 控件树

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "C_GlyphCodexWidget.generated.h"

class AC_GameMode;
class UC_GlyphChoiceButton;
class UC_GlyphInventoryComponent;
class UTextBlock;
class UVerticalBox;

//D2-4：图鉴关闭请求；由 UC_UIComponent 绑定并恢复输入/暂停
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FGlyphCodexClosed);

/**
 * D2-4：图鉴。
 * 列出所有已加载的可收集刻印：ID/元素/已见/残响次数/初始池状态。
 * “已见”不写入存档（存档只含协议字段），按本次持有或累计残响 > 0 判定。
 */
UCLASS()
class GLYPH_API UC_GlyphCodexWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetGameMode(AC_GameMode* InGameMode);

	void SetInventory(UC_GlyphInventoryComponent* InInventory);

	void RefreshDialog();

	UPROPERTY(BlueprintAssignable, Category = "C|UI")
	FGlyphCodexClosed OnCloseRequested;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void BuildWidgetTree();

	void ClearList();

	void AddRow(const FString& Text, const FLinearColor& Color);

	UFUNCTION()
	void HandleClose();

	UFUNCTION()
	void HandleChoice(int32 ChoiceIndex);

	AC_GameMode* GetGlyphGameMode() const;

	void CollectGlyphClasses(TArray<UClass*>& OutClasses) const;

	bool IsGlyphOwned(FName GlyphID) const;

	UPROPERTY(Transient)
	TObjectPtr<AC_GameMode> GameMode;

	UPROPERTY(Transient)
	TObjectPtr<UC_GlyphInventoryComponent> Inventory;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SummaryText;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> ListBox;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> ActionBox;

	//流程控制：清理存档（二次确认）
	UPROPERTY(Transient)
	TObjectPtr<UC_GlyphChoiceButton> ClearSaveButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ClearSaveLabel;

	UPROPERTY(Transient)
	TObjectPtr<UC_GlyphChoiceButton> CancelClearButton;

	bool bConfirmClearSave = false;

	FString Message;
};
