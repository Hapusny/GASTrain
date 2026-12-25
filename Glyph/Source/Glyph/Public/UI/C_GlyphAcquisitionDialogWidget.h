// D2-2：重复/满库获取弹窗；纯 C++ 控件树，不建 WBP

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "C_GlyphAcquisitionDialogWidget.generated.h"

class UC_GlyphBase;
class UC_GlyphInventoryComponent;
class UTextBlock;
class UVerticalBox;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGlyphChoiceClicked, int32, ChoiceIndex);

//D2-2：带索引的按钮；用于弹窗内的动态选项
UCLASS()
class GLYPH_API UC_GlyphChoiceButton : public UButton
{
	GENERATED_BODY()

public:
	UC_GlyphChoiceButton();

	UPROPERTY(BlueprintReadWrite, Category = "C|UI")
	int32 ChoiceIndex = -1;

	UPROPERTY(BlueprintAssignable, Category = "C|UI")
	FGlyphChoiceClicked OnChoiceClicked;

	UFUNCTION()
	void HandleClicked();
};

/**
 * D2-2：刻印获取弹窗。
 * 重复：保留旧 / 换新；满库：列出 8 枚（含取消）。
 * 弹窗生命周期由 UC_UIComponent 管理（显示/暂停/输入恢复）。
 */
UCLASS()
class GLYPH_API UC_GlyphAcquisitionDialogWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetInventory(UC_GlyphInventoryComponent* InInventory);

	void RefreshDialog();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void BuildWidgetTree();

	void ClearActions();

	UC_GlyphChoiceButton* AddChoiceButton(int32 ChoiceIndex, const FString& Label);

	UFUNCTION()
	void HandleChoice(int32 ChoiceIndex);

	FString DescribeGlyph(const UC_GlyphBase* Glyph) const;

	UPROPERTY(Transient)
	TObjectPtr<UC_GlyphInventoryComponent> Inventory;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BodyText;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> ActionBox;
};
