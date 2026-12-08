// D2-5：预设/瞬切面板；随库存菜单显示，纯 C++ 控件树

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Engine/TimerHandle.h"
#include "C_GlyphPresetWidget.generated.h"

class UC_GlyphChoiceButton;
class UC_GlyphInventoryComponent;
class UTextBlock;
class UVerticalBox;
enum class EGlyphType : uint8;

/**
 * D2-5：1 套预设的保存/应用面板。
 * 显示 6 槽摘要、5 秒瞬切冷却与失效原因；暂停/死亡阶段禁用按钮。
 */
UCLASS()
class GLYPH_API UC_GlyphPresetWidget : public UUserWidget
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

	UC_GlyphChoiceButton* AddChoiceButton(int32 ChoiceIndex, const FString& Label);

	UFUNCTION()
	void HandleChoice(int32 ChoiceIndex);

	UFUNCTION()
	void HandlePresetChanged();

	FString DescribePresetSlot(EGlyphType Type) const;

	UPROPERTY(Transient)
	TObjectPtr<UC_GlyphInventoryComponent> Inventory;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StatusText;

	UPROPERTY(Transient)
	TObjectPtr<UC_GlyphChoiceButton> SaveButton;

	UPROPERTY(Transient)
	TObjectPtr<UC_GlyphChoiceButton> ApplyButton;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> ActionBox;

	FTimerHandle RefreshTimer;

	FString Message;
};
