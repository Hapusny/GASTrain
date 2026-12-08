// D2-4：开局初始池选择界面；纯 C++ 控件树

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Map/C_GameMode.h"
#include "C_GlyphInitialPoolWidget.generated.h"

class AC_GameMode;
class UC_GlyphChoiceButton;
class UTextBlock;
class UVerticalBox;

/**
 * D2-4：开局选择 1 枚起手刻印。
 * 3 个默认选项 + 最多 2 个按总残响解锁；锁定项禁用并显示阈值。
 * 选择后由 GameMode 广播 OnInitialPoolResolved，UC_UIComponent 关闭界面并恢复输入。
 */
UCLASS()
class GLYPH_API UC_GlyphInitialPoolWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetGameMode(AC_GameMode* InGameMode);

	void RefreshDialog();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void BuildWidgetTree();

	void ClearActions();

	UC_GlyphChoiceButton* AddChoiceButton(int32 OptionIndex, const FString& Label, bool bEnabled = true);

	UFUNCTION()
	void HandleChoice(int32 ChoiceIndex);

	FString DescribeOption(const FGlyphInitialPoolOption& Option) const;

	AC_GameMode* GetGlyphGameMode() const;

	UPROPERTY(Transient)
	TObjectPtr<AC_GameMode> GameMode;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BodyText;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> ActionBox;

	TArray<FGlyphInitialPoolOption> CurrentOptions;

	FString LastError;
};
