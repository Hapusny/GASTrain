// 流程控制：开始界面；纯 C++ 控件树（全屏遮罩 + 进入循环/残响图鉴/退出游戏）

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "C_StartScreenWidget.generated.h"

class AC_GameMode;
class UC_GlyphChoiceButton;
class UTextBlock;
class UVerticalBox;

//按钮索引：0 进入循环、1 残响图鉴、2 退出游戏；由 UC_UIComponent 绑定并执行
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FStartScreenActionRequested, int32, ActionIndex);

/**
 * 流程控制：开始界面。
 * 显示在 MainMap 内的全屏遮罩（暂停世界、隐藏 HUD）；点击「进入循环」后由 GameMode::EnterLoop 开始流程。
 */
UCLASS()
class GLYPH_API UC_StartScreenWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetGameMode(AC_GameMode* InGameMode);

	void RefreshDialog();

	UPROPERTY(BlueprintAssignable, Category = "C|UI")
	FStartScreenActionRequested OnActionRequested;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void BuildWidgetTree();

	UC_GlyphChoiceButton* AddActionButton(int32 ActionIndex, const FString& Label, const FLinearColor& BackgroundColor);

	UFUNCTION()
	void HandleChoice(int32 ActionIndex);

	AC_GameMode* GetGlyphGameMode() const;

	UPROPERTY(Transient)
	TObjectPtr<AC_GameMode> GameMode;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SubtitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> InfoText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HintText;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> ActionBox;
};
