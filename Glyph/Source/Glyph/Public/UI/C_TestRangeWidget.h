// 测试关卡：底部 6 格刻印编辑条（纯 C++ 控件树；Tab 进出编辑模式）

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Glyph/C_GlyphBase.h"
#include "C_TestRangeWidget.generated.h"

class UC_GlyphInventoryComponent;
class UBorder;
class UCanvasPanel;
class UScrollBox;
class USizeBox;
class UTextBlock;
class UVerticalBox;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTestRangeChoiceClicked, int32, ChoiceIndex);

//测试关卡按钮：不可被键盘聚焦（避免点击后 Tab 被 Slate 焦点导航吃掉）；带索引的按钮用 OnChoiceClicked 区分
UCLASS()
class GLYPH_API UC_TestRangeButton : public UButton
{
	GENERATED_BODY()

public:
	UC_TestRangeButton();

	UPROPERTY(BlueprintReadWrite, Category = "C|UI")
	int32 ChoiceIndex = -1;

	UPROPERTY(BlueprintAssignable, Category = "C|UI")
	FTestRangeChoiceClicked OnChoiceClicked;

	UFUNCTION()
	void HandleClicked();
};

/**
 * 测试关卡底部编辑条：
 * - 常驻显示 3 个功能槽（普攻 / 技能 / 位移）× 2 个位置（本位 / 变位）= 6 格
 * - Tab 进入编辑模式后格子可点：点格子 → 格子正上方弹出全部刻印列表 → 点刻印 → 选等级（Lv1~3）→ 放入该格
 * - 弹窗内另有「清空该格」；点弹窗外部或退出编辑模式关闭弹窗
 */
UCLASS()
class GLYPH_API UC_TestRangeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	//绑定玩家库存（创建后、AddToViewport 前调用）
	void Init(UC_GlyphInventoryComponent* InInventory);

	//编辑模式开关（Tab 切换）：开启后格子可点，退出时关闭弹窗
	void SetEditMode(bool bEdit);

	UFUNCTION(BlueprintPure, Category = "C|TestRange")
	bool IsEditMode() const { return bEditMode; }

	//按库存当前 6 个槽位刷新格子显示（同时刷新工具列）
	void RefreshCells();

	//刷新工具列（生成靶子 / 无CD：文字、配色、编辑模式才可点）
	void RefreshToolButtons();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	virtual void NativeConstruct() override;

private:
	//---- 构建 ----
	void BuildWidgetTree();

	UTextBlock* MakeLabel(const FString& Text, int32 FontSize, const FLinearColor& Color, bool bBold = false);

	UC_TestRangeButton* MakeChoiceButton(const FString& Label, const FLinearColor& Background, bool bEnabled = true);

	UC_TestRangeButton* MakePlainButton(const FString& Label, const FLinearColor& Background);

	void AddCell(class UHorizontalBox* CellRow, EGlyphType SlotType, const FString& PositionLabel);

	//---- 格子 ----
	void RefreshCell(EGlyphType SlotType);

	//---- 弹窗 ----
	void OpenGlyphListForCell(EGlyphType SlotType);

	void OpenLevelListForGlyph(int32 GlyphIndex);

	void RebuildPopupContent();

	void PositionPopupAtCell(EGlyphType SlotType);

	void ClosePopup();

	//---- 刻印目录 ----
	void CollectGlyphClasses();

	static FString GetGlyphDisplayName(FName GlyphID);

	static FString GetPositionLabel(EGlyphType SlotType);

	static FString GetSlotLabel(EGlyphType SlotType);

	//---- 回调 ----
	UFUNCTION()
	void HandleCellClicked(int32 ChoiceIndex);

	UFUNCTION()
	void HandleGlyphClicked(int32 ChoiceIndex);

	UFUNCTION()
	void HandleLevelClicked(int32 ChoiceIndex);

	UFUNCTION()
	void HandleBackClicked();

	UFUNCTION()
	void HandleClearClicked();

	UFUNCTION()
	void HandlePopupCatcherClicked();

	UFUNCTION()
	void HandleSpawnDummyClicked();

	UFUNCTION()
	void HandleSpawnMobClicked(int32 ChoiceIndex);

	UFUNCTION()
	void HandleToggleNoCdClicked();

	UFUNCTION()
	void HandleInventoryChanged(bool bAdded, FName GlyphName);

	UFUNCTION()
	void HandleGlyphTypeChanged(EGlyphType NewType, FName GlyphName, EGlyphType OldType);

private:
	UPROPERTY(Transient)
	TObjectPtr<UC_GlyphInventoryComponent> Inventory;

	//底部条
	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> RootCanvas;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> EditHintText;

	//6 格按钮与文本（索引 = EGlyphType 数值，1~6）
	UPROPERTY(Transient)
	TArray<TObjectPtr<UC_TestRangeButton>> CellButtons;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> CellNameTexts;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> CellLevelTexts;

	//工具列（编辑模式下可点）
	UPROPERTY(Transient)
	TObjectPtr<UC_TestRangeButton> SpawnDummyButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SpawnDummyText;

	UPROPERTY(Transient)
	TObjectPtr<UC_TestRangeButton> NoCdButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NoCdText;

	//敌人开发：生成指定类型小怪按钮（近战 / 远程 / 冲锋 / 自爆；ChoiceIndex = ESmallMobAttackMode）
	UPROPERTY(Transient)
	TArray<TObjectPtr<UC_TestRangeButton>> SpawnMobButtons;

	//弹窗
	UPROPERTY(Transient)
	TObjectPtr<UC_TestRangeButton> PopupCatcher;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> PopupBorder;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PopupTitle;

	UPROPERTY(Transient)
	TObjectPtr<USizeBox> PopupListSize;

	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> PopupGlyphList;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> PopupLevelBox;

	//状态
	bool bEditMode = false;

	bool bPopupOpen = false;

	EGlyphType PopupSlotType = EGlyphType::None;

	//-1 = 弹窗在刻印列表页；>=0 = 在等级页（GlyphClasses 下标）
	int32 PendingGlyphIndex = INDEX_NONE;

	//当前可收集刻印类（按 GlyphID 排序；每次打开弹窗重新收集）
	TArray<UClass*> GlyphClasses;
};
