// D2-6：刻印详情面板；随库存菜单显示，纯 C++ 控件树

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Engine/TimerHandle.h"
#include "C_GlyphDetailWidget.generated.h"

class UC_GlyphBase;
class UC_GlyphInventoryComponent;
class UTextBlock;
class UVerticalBox;
enum class EGlyphType : uint8;

/**
 * D2-6：只读详情面板。
 * 列出库内全部刻印：等级、首条词条、放置位、融合状态。
 * 按 6 个放置位排序，未放置刻印按 GlyphID 排在后面。
 */
UCLASS()
class GLYPH_API UC_GlyphDetailWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetInventory(UC_GlyphInventoryComponent* InInventory);

	void Refresh();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	virtual void NativeConstruct() override;

	virtual void NativeDestruct() override;

private:
	void BuildWidgetTree();

	void ClearList();

	void AddRow(const FString& Text, const FLinearColor& Color, bool bIsHeader = false);

	void CollectSortedGlyphs(TArray<UC_GlyphBase*>& OutGlyphs) const;

	FString BuildGlyphTitle(const UC_GlyphBase* Glyph) const;

	FString BuildGlyphMeta(const UC_GlyphBase* Glyph) const;

	FString DescribePosition(EGlyphType Type) const;

	UFUNCTION()
	void HandleInventoryChanged(bool bAdded, FName GlyphName);

	UFUNCTION()
	void HandleGlyphTypeChanged(EGlyphType NewType, FName GlyphName, EGlyphType OldType);

	UFUNCTION()
	void HandleGlyphAcquired(FName GlyphID, int32 Level);

	UPROPERTY(Transient)
	TObjectPtr<UC_GlyphInventoryComponent> Inventory;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> ListBox;

	FTimerHandle RefreshTimer;
};
