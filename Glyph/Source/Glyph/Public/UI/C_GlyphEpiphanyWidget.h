// D2-3：顿悟界面（融合/升级/跳过）；纯 C++ 控件树

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "C_GlyphEpiphanyWidget.generated.h"

class AC_GameMode;
class UC_GlyphBase;
class UC_GlyphChoiceButton;
class UC_GlyphInventoryComponent;
class UTextBlock;
class UVerticalBox;

/**
 * D2-3：顿悟界面。
 * 根界面：融合 / 升级 / 跳过；融合选两枚同级原始刻印、可交换主副；
 * 点选后由 UC_UIComponent 监听 GameMode 的 OnEpiphanyEnded 关闭并恢复输入。
 */
UCLASS()
class GLYPH_API UC_GlyphEpiphanyWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetInventory(UC_GlyphInventoryComponent* InInventory);

	void SetLayerEnd(bool bInLayerEnd);

	void RefreshDialog();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	enum class EMode : uint8
	{
		Root,
		Upgrade,
		FusionMain,
		FusionSecondary,
		FusionConfirm
	};

	void BuildWidgetTree();

	void ClearActions();

	UC_GlyphChoiceButton* AddChoiceButton(int32 ChoiceIndex, const FString& Label, bool bEnabled = true);

	UFUNCTION()
	void HandleChoice(int32 ChoiceIndex);

	void CompleteEpiphany();

	void ReturnToRoot();

	TArray<UC_GlyphBase*> GetUpgradableGlyphs() const;

	TArray<UC_GlyphBase*> GetFusionCandidates(bool bRequirePartner) const;

	bool HasSameLevelPartner(const UC_GlyphBase* Glyph) const;

	FString DescribeGlyph(const UC_GlyphBase* Glyph) const;

	AC_GameMode* GetGlyphGameMode() const;

	UPROPERTY(Transient)
	TObjectPtr<UC_GlyphInventoryComponent> Inventory;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BodyText;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> ActionBox;

	EMode Mode = EMode::Root;

	bool bLayerEnd = true;

	FString LastError;

	TWeakObjectPtr<UC_GlyphBase> FusionMain;

	TWeakObjectPtr<UC_GlyphBase> FusionSecondary;

	//当前列表模式下按钮索引对应的刻印
	TArray<TWeakObjectPtr<UC_GlyphBase>> CurrentChoices;
};
