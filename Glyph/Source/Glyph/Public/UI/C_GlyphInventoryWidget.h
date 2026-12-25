// 融合与瞬切：刻印库面板（纯 C++ 控件树，替代原 BP_C_GlyphInventoryWidget）
// 布局：左侧 6 格 = 已保存瞬切预设的 6 个放置位记录；中间 8 格列表 = 库存；
//       右侧 6 格竖排 = 当前 6 个放置位（点击选中）；底部「保存为瞬切」按钮；Q 瞬切由 Controller 轮询触发。

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Engine/TimerHandle.h"
#include "Glyph/C_GlyphBase.h"
#include "C_GlyphInventoryWidget.generated.h"

class UC_GlyphChoiceButton;
class UC_GlyphInventoryComponent;
class UBorder;
class UTextBlock;

/**
 * 刻印库面板：
 * - 右侧 6 个放置位（普攻/技能/位移 × 本位/变位）点击选中，再点中间库存刻印放入；
 *   若该刻印已在选中槽则再次点击 = 卸下；目标槽有别的刻印时按 SetGlyphType 规则交换/顶替。
 * - 左侧 6 格只读显示当前已保存的瞬切预设（单套）；底部「保存为瞬切」把当前 6 槽存为预设。
 * - Q 瞬切（Controller 轮询）：当前搭配与预设互换（当前写回预设、应用原预设），5 秒冷却。
 */
UCLASS()
class GLYPH_API UC_GlyphInventoryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	//绑定玩家库存（创建后、AddToViewport 前调用）
	void SetInventory(UC_GlyphInventoryComponent* InInventory);

	//按库存/瞬切状态重建三列格子与状态行
	void Refresh();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	virtual void NativeConstruct() override;

	virtual void NativeDestruct() override;

private:
	void BuildWidgetTree();

	void RebuildQuickSwitchCells();

	void RebuildInventoryCells();

	void RebuildPlacementCells();

	//只刷新状态行（冷却倒计时 / 提示），0.1 秒计时器调用
	void RefreshStatus();

	UTextBlock* MakeLabel(const FString& Text, int32 FontSize, const FLinearColor& Color, bool bBold = false);

	static FString GetSlotLabel(EGlyphType SlotType);

	static FString GetElementName(EGlyphAttribute Attribute);

	static FLinearColor GetElementColor(EGlyphAttribute Attribute);

	//库存行文本：显示名 + 等级 + 元素 + 融合标记 + 放置位
	static FString DescribeInventoryGlyph(const UC_GlyphBase* Glyph);

	//槽位内容文本：显示名 / —
	static FString DescribeSlotContent(const UC_GlyphBase* Glyph);

	static bool IsOperationBlocked(const UObject* Context);

	UFUNCTION()
	void HandlePlacementClicked(int32 ChoiceIndex);

	UFUNCTION()
	void HandleInventoryClicked(int32 ChoiceIndex);

	UFUNCTION()
	void HandleSaveClicked();

	UFUNCTION()
	void HandleInventoryChanged(bool bAdded, FName GlyphName);

	UFUNCTION()
	void HandleGlyphTypeChanged(EGlyphType NewType, FName GlyphName, EGlyphType OldType);

	UFUNCTION()
	void HandleGlyphAcquired(FName GlyphID, int32 Level);

	UFUNCTION()
	void HandlePresetChanged();

private:
	UPROPERTY(Transient)
	TObjectPtr<UC_GlyphInventoryComponent> Inventory;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> QuickHeaderText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StatusText;

	UPROPERTY(Transient)
	TObjectPtr<UC_GlyphChoiceButton> SaveButton;

	//左侧瞬切记录：6 格（按槽位顺序 AttackBase..MoveVariant）
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> QuickCellBorders;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> QuickCellTexts;

	//中间库存：固定 8 格
	UPROPERTY(Transient)
	TArray<TObjectPtr<UC_GlyphChoiceButton>> InventoryButtons;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> InventoryTexts;

	//右侧放置位：索引 = EGlyphType 数值（1~6）
	UPROPERTY(Transient)
	TArray<TObjectPtr<UC_GlyphChoiceButton>> PlacementButtons;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> PlacementTexts;

	FTimerHandle RefreshTimer;

	//当前选中的放置位（None = 未选中）
	EGlyphType SelectedSlot = EGlyphType::None;

	FString Message;
};
