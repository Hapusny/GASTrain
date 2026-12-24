// 流程控制：死亡/通关结算界面；纯 C++ 控件树（残响收获 + 回到开始界面/再来一局）

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "C_RunResultWidget.generated.h"

class AC_GameMode;
class UC_GlyphChoiceButton;
class UTextBlock;
class UVerticalBox;

/**
 * 流程控制：死亡（PlayerDeath）与通关（Victory）共用的结算界面。
 * 显示层数、本轮残响收获（与进入循环时的快照对比）、新解锁初始池，以及「回到开始界面」「再来一局」按钮。
 */
UCLASS()
class GLYPH_API UC_RunResultWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetGameMode(AC_GameMode* InGameMode);

	void RefreshDialog();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void BuildWidgetTree();

	UC_GlyphChoiceButton* AddActionButton(int32 ActionIndex, const FString& Label, const FLinearColor& BackgroundColor);

	UFUNCTION()
	void HandleChoice(int32 ChoiceIndex);

	AC_GameMode* GetGlyphGameMode() const;

	UPROPERTY(Transient)
	TObjectPtr<AC_GameMode> GameMode;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SubtitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GainsHeaderText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GainsText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TotalText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> UnlockText;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> ActionBox;
};
