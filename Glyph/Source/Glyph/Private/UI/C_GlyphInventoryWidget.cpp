// 融合与瞬切：刻印库面板（纯 C++ 控件树：左侧瞬切记录 6 格 + 中间库存 8 格 + 右侧放置位 6 格 + 保存按钮）

#include "UI/C_GlyphInventoryWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Glyph/C_FusedGlyph.h"
#include "Glyph/C_GlyphInventoryComponent.h"
#include "GlyphLog.h"
#include "Kismet/GameplayStatics.h"
#include "Map/C_GameMode.h"
#include "Styling/CoreStyle.h"
#include "TimerManager.h"
#include "UI/C_GlyphAcquisitionDialogWidget.h"

namespace
{
	const EGlyphType SlotTypeOrder[] = {
		EGlyphType::AttackBase, EGlyphType::AttackVariant,
		EGlyphType::SkillBase, EGlyphType::SkillVariant,
		EGlyphType::MoveBase, EGlyphType::MoveVariant
	};
	constexpr int32 SlotTypeCount = UE_ARRAY_COUNT(SlotTypeOrder);

	const FLinearColor TitleColor(0.55f, 0.85f, 1.f, 1.f);
	const FLinearColor HeaderColor(0.85f, 0.9f, 1.f, 1.f);
	const FLinearColor DimTextColor(0.58f, 0.58f, 0.64f, 1.f);
	const FLinearColor BrightTextColor(0.96f, 0.96f, 1.f, 1.f);

	const FLinearColor InventoryEmptyColor(0.07f, 0.07f, 0.09f, 0.9f);
	const FLinearColor InventoryNormalColor(0.13f, 0.15f, 0.22f, 1.f);
	const FLinearColor InventoryPlacedColor(0.13f, 0.24f, 0.19f, 1.f);
	const FLinearColor PlacementNormalColor(0.14f, 0.18f, 0.24f, 1.f);
	const FLinearColor PlacementSelectedColor(0.36f, 0.28f, 0.1f, 1.f);
	const FLinearColor QuickCellColor(0.09f, 0.11f, 0.16f, 0.95f);
	const FLinearColor SaveButtonColor(0.14f, 0.24f, 0.32f, 1.f);
}

//---- 绑定 / 生命周期 ----

void UC_GlyphInventoryWidget::SetInventory(UC_GlyphInventoryComponent* InInventory)
{
	if (Inventory.Get() != InInventory && IsValid(Inventory))
	{
		Inventory->OnGlyphInventoryChange.RemoveDynamic(this, &ThisClass::HandleInventoryChanged);
		Inventory->OnGlyphTypeChange.RemoveDynamic(this, &ThisClass::HandleGlyphTypeChanged);
		Inventory->OnGlyphAcquired.RemoveDynamic(this, &ThisClass::HandleGlyphAcquired);
		Inventory->OnGlyphPresetChanged.RemoveDynamic(this, &ThisClass::HandlePresetChanged);
	}

	Inventory = InInventory;

	if (IsValid(Inventory))
	{
		Inventory->OnGlyphInventoryChange.AddUniqueDynamic(this, &ThisClass::HandleInventoryChanged);
		Inventory->OnGlyphTypeChange.AddUniqueDynamic(this, &ThisClass::HandleGlyphTypeChanged);
		Inventory->OnGlyphAcquired.AddUniqueDynamic(this, &ThisClass::HandleGlyphAcquired);
		Inventory->OnGlyphPresetChanged.AddUniqueDynamic(this, &ThisClass::HandlePresetChanged);
	}

	Refresh();
}

TSharedRef<SWidget> UC_GlyphInventoryWidget::RebuildWidget()
{
	if (WidgetTree != nullptr && WidgetTree->RootWidget == nullptr)
	{
		BuildWidgetTree();
	}

	return Super::RebuildWidget();
}

void UC_GlyphInventoryWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (IsValid(Inventory))
	{
		Inventory->OnGlyphInventoryChange.AddUniqueDynamic(this, &ThisClass::HandleInventoryChanged);
		Inventory->OnGlyphTypeChange.AddUniqueDynamic(this, &ThisClass::HandleGlyphTypeChanged);
		Inventory->OnGlyphAcquired.AddUniqueDynamic(this, &ThisClass::HandleGlyphAcquired);
		Inventory->OnGlyphPresetChanged.AddUniqueDynamic(this, &ThisClass::HandlePresetChanged);
	}

	//冷却倒计时与选中/提示文字 0.1 秒刷新（槽位/库存变化走事件刷新）
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(RefreshTimer,
			FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				RefreshStatus();
			}), 0.1f, true);
	}

	Refresh();
	UE_LOG(LogGlyph, Log, TEXT("Inventory panel constructed: Glyphs=%d PresetSaved=%s"),
		IsValid(Inventory) ? Inventory->GetGlyphCount() : 0,
		IsValid(Inventory) && Inventory->HasSavedPreset() ? TEXT("true") : TEXT("false"));
}

void UC_GlyphInventoryWidget::NativeDestruct()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RefreshTimer);
	}

	if (IsValid(Inventory))
	{
		Inventory->OnGlyphInventoryChange.RemoveDynamic(this, &ThisClass::HandleInventoryChanged);
		Inventory->OnGlyphTypeChange.RemoveDynamic(this, &ThisClass::HandleGlyphTypeChanged);
		Inventory->OnGlyphAcquired.RemoveDynamic(this, &ThisClass::HandleGlyphAcquired);
		Inventory->OnGlyphPresetChanged.RemoveDynamic(this, &ThisClass::HandlePresetChanged);
	}

	Super::NativeDestruct();
}

//---- 构建 ----

UTextBlock* UC_GlyphInventoryWidget::MakeLabel(const FString& Text, int32 FontSize, const FLinearColor& Color, bool bBold)
{
	UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>();
	Label->SetText(FText::FromString(Text));
	Label->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular")), FontSize));
	Label->SetColorAndOpacity(FSlateColor(Color));
	return Label;
}

void UC_GlyphInventoryWidget::BuildWidgetTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("InventoryRoot"));
	WidgetTree->RootWidget = Root;

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("InventoryPanel"));
	Panel->SetBrushColor(FLinearColor(0.02f, 0.02f, 0.04f, 0.9f));
	Panel->SetPadding(FMargin(14.f, 10.f));

	UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Panel);
	PanelSlot->SetAnchors(FAnchors(1.f, 0.f, 1.f, 0.f));
	PanelSlot->SetAlignment(FVector2D(1.f, 0.f));
	PanelSlot->SetPosition(FVector2D(-24.f, 24.f));
	PanelSlot->SetAutoSize(true);

	USizeBox* PanelSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("InventorySize"));
	PanelSize->SetWidthOverride(880.f);
	Panel->SetContent(PanelSize);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("InventoryColumn"));
	PanelSize->AddChild(Column);

	TitleText = MakeLabel(TEXT("刻印库"), 16, TitleColor, true);
	TitleText->SetJustification(ETextJustify::Center);
	UVerticalBoxSlot* TitleSlot = Column->AddChildToVerticalBox(TitleText);
	TitleSlot->SetHorizontalAlignment(HAlign_Center);
	TitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));

	UHorizontalBox* ColumnsRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("InventoryColumns"));
	UVerticalBoxSlot* ColumnsSlot = Column->AddChildToVerticalBox(ColumnsRow);
	ColumnsSlot->SetHorizontalAlignment(HAlign_Fill);

	//---- 左侧：瞬切记录（已保存预设的 6 个放置位，只读）----
	{
		USizeBox* LeftSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("QuickColumnSize"));
		LeftSize->SetWidthOverride(180.f);
		UVerticalBox* QuickColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("QuickColumn"));
		LeftSize->AddChild(QuickColumn);

		QuickHeaderText = MakeLabel(TEXT("瞬切记录（未保存）"), 11, HeaderColor, true);
		QuickHeaderText->SetJustification(ETextJustify::Center);
		UVerticalBoxSlot* HeaderSlot = QuickColumn->AddChildToVerticalBox(QuickHeaderText);
		HeaderSlot->SetHorizontalAlignment(HAlign_Center);
		HeaderSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));

		QuickCellBorders.SetNumZeroed(SlotTypeCount);
		QuickCellTexts.SetNumZeroed(SlotTypeCount);
		for (int32 Index = 0; Index < SlotTypeCount; ++Index)
		{
			UBorder* Cell = WidgetTree->ConstructWidget<UBorder>();
			Cell->SetBrushColor(QuickCellColor);
			Cell->SetPadding(FMargin(6.f, 4.f));
			UTextBlock* CellText = MakeLabel(TEXT("—"), 10, DimTextColor);
			CellText->SetAutoWrapText(true);
			Cell->SetContent(CellText);

			UVerticalBoxSlot* CellSlot = QuickColumn->AddChildToVerticalBox(Cell);
			CellSlot->SetPadding(FMargin(0.f, 1.f));
			CellSlot->SetHorizontalAlignment(HAlign_Fill);

			QuickCellBorders[Index] = Cell;
			QuickCellTexts[Index] = CellText;
		}

		UHorizontalBoxSlot* LeftSlot = ColumnsRow->AddChildToHorizontalBox(LeftSize);
		LeftSlot->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
		LeftSlot->SetVerticalAlignment(VAlign_Top);
	}

	//---- 中间：库存 8 格列表 ----
	{
		USizeBox* MiddleSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("InventoryColumnSize"));
		MiddleSize->SetWidthOverride(420.f);
		UVerticalBox* InventoryColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("InventoryListColumn"));
		MiddleSize->AddChild(InventoryColumn);

		UTextBlock* InventoryHeader = MakeLabel(TEXT("库存（8 格）"), 11, HeaderColor, true);
		InventoryHeader->SetJustification(ETextJustify::Center);
		UVerticalBoxSlot* HeaderSlot = InventoryColumn->AddChildToVerticalBox(InventoryHeader);
		HeaderSlot->SetHorizontalAlignment(HAlign_Center);
		HeaderSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));

		InventoryButtons.SetNumZeroed(UC_GlyphInventoryComponent::MaxGlyphInventorySize);
		InventoryTexts.SetNumZeroed(UC_GlyphInventoryComponent::MaxGlyphInventorySize);
		for (int32 Index = 0; Index < UC_GlyphInventoryComponent::MaxGlyphInventorySize; ++Index)
		{
			UC_GlyphChoiceButton* Button = WidgetTree->ConstructWidget<UC_GlyphChoiceButton>();
			Button->ChoiceIndex = Index;
			Button->SetBackgroundColor(InventoryEmptyColor);
			Button->OnClicked.AddDynamic(Button, &UC_GlyphChoiceButton::HandleClicked);
			Button->OnChoiceClicked.AddDynamic(this, &UC_GlyphInventoryWidget::HandleInventoryClicked);

			UTextBlock* CellText = MakeLabel(TEXT("空"), 11, DimTextColor);
			CellText->SetAutoWrapText(true);
			Button->AddChild(CellText);

			UVerticalBoxSlot* ButtonSlot = InventoryColumn->AddChildToVerticalBox(Button);
			ButtonSlot->SetPadding(FMargin(0.f, 1.f));
			ButtonSlot->SetHorizontalAlignment(HAlign_Fill);

			InventoryButtons[Index] = Button;
			InventoryTexts[Index] = CellText;
		}

		UHorizontalBoxSlot* MiddleSlot = ColumnsRow->AddChildToHorizontalBox(MiddleSize);
		MiddleSlot->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
		MiddleSlot->SetVerticalAlignment(VAlign_Top);
	}

	//---- 右侧：6 个放置位（点选）----
	{
		USizeBox* RightSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PlacementColumnSize"));
		RightSize->SetWidthOverride(250.f);
		UVerticalBox* PlacementColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PlacementColumn"));
		RightSize->AddChild(PlacementColumn);

		UTextBlock* PlacementHeader = MakeLabel(TEXT("放置位（点选后点库存放入）"), 11, HeaderColor, true);
		PlacementHeader->SetJustification(ETextJustify::Center);
		UVerticalBoxSlot* HeaderSlot = PlacementColumn->AddChildToVerticalBox(PlacementHeader);
		HeaderSlot->SetHorizontalAlignment(HAlign_Center);
		HeaderSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));

		PlacementButtons.SetNumZeroed(7);
		PlacementTexts.SetNumZeroed(7);
		for (EGlyphType SlotType : SlotTypeOrder)
		{
			UC_GlyphChoiceButton* Button = WidgetTree->ConstructWidget<UC_GlyphChoiceButton>();
			Button->ChoiceIndex = static_cast<int32>(SlotType);
			Button->SetBackgroundColor(PlacementNormalColor);
			Button->OnClicked.AddDynamic(Button, &UC_GlyphChoiceButton::HandleClicked);
			Button->OnChoiceClicked.AddDynamic(this, &UC_GlyphInventoryWidget::HandlePlacementClicked);

			UTextBlock* CellText = MakeLabel(TEXT(""), 11, BrightTextColor);
			Button->AddChild(CellText);

			UVerticalBoxSlot* ButtonSlot = PlacementColumn->AddChildToVerticalBox(Button);
			ButtonSlot->SetPadding(FMargin(0.f, 1.f));
			ButtonSlot->SetHorizontalAlignment(HAlign_Fill);

			const int32 SlotIndex = static_cast<int32>(SlotType);
			PlacementButtons[SlotIndex] = Button;
			PlacementTexts[SlotIndex] = CellText;
		}

		UHorizontalBoxSlot* RightSlot = ColumnsRow->AddChildToHorizontalBox(RightSize);
		RightSlot->SetVerticalAlignment(VAlign_Top);
	}

	//---- 底部：保存为瞬切按钮 + 状态行 ----
	SaveButton = WidgetTree->ConstructWidget<UC_GlyphChoiceButton>();
	SaveButton->SetBackgroundColor(SaveButtonColor);
	SaveButton->OnClicked.AddDynamic(this, &UC_GlyphInventoryWidget::HandleSaveClicked);
	SaveButton->AddChild(MakeLabel(TEXT("保存为瞬切（当前 6 槽）"), 12, BrightTextColor));
	UVerticalBoxSlot* SaveSlot = Column->AddChildToVerticalBox(SaveButton);
	SaveSlot->SetPadding(FMargin(0.f, 8.f, 0.f, 4.f));
	SaveSlot->SetHorizontalAlignment(HAlign_Fill);

	StatusText = MakeLabel(TEXT(""), 10, FLinearColor(0.82f, 0.82f, 0.88f, 1.f));
	StatusText->SetAutoWrapText(true);
	UVerticalBoxSlot* StatusSlot = Column->AddChildToVerticalBox(StatusText);
	StatusSlot->SetHorizontalAlignment(HAlign_Fill);
}

//---- 刷新 ----

void UC_GlyphInventoryWidget::Refresh()
{
	if (!IsValid(TitleText) || !IsValid(StatusText))return;

	if (!IsValid(Inventory))
	{
		TitleText->SetText(FText::FromString(TEXT("刻印库（不可用）")));
		RefreshStatus();
		return;
	}

	TitleText->SetText(FText::FromString(FString::Printf(TEXT("刻印库 %d/%d"),
		Inventory->GetGlyphCount(), UC_GlyphInventoryComponent::MaxGlyphInventorySize)));

	RebuildQuickSwitchCells();
	RebuildInventoryCells();
	RebuildPlacementCells();
	RefreshStatus();
}

void UC_GlyphInventoryWidget::RebuildQuickSwitchCells()
{
	const bool bSaved = IsValid(Inventory) && Inventory->HasSavedPreset();
	if (IsValid(QuickHeaderText))
	{
		QuickHeaderText->SetText(FText::FromString(bSaved ? TEXT("瞬切记录（已保存）") : TEXT("瞬切记录（未保存）")));
	}

	for (int32 Index = 0; Index < SlotTypeCount; ++Index)
	{
		const EGlyphType SlotType = SlotTypeOrder[Index];
		const UC_GlyphBase* PresetGlyph = (bSaved && QuickCellTexts.IsValidIndex(Index))
			? Inventory->GetPresetSlotContent(SlotType)
			: nullptr;

		if (QuickCellTexts.IsValidIndex(Index) && IsValid(QuickCellTexts[Index]))
		{
			QuickCellTexts[Index]->SetText(FText::FromString(FString::Printf(TEXT("%s  %s"),
				*GetSlotLabel(SlotType), *DescribeSlotContent(PresetGlyph))));
			QuickCellTexts[Index]->SetColorAndOpacity(FSlateColor(IsValid(PresetGlyph) ? BrightTextColor : DimTextColor));
		}
		if (QuickCellBorders.IsValidIndex(Index) && IsValid(QuickCellBorders[Index]))
		{
			QuickCellBorders[Index]->SetBrushColor(QuickCellColor);
		}
	}
}

void UC_GlyphInventoryWidget::RebuildInventoryCells()
{
	for (int32 Index = 0; Index < UC_GlyphInventoryComponent::MaxGlyphInventorySize; ++Index)
	{
		if (!InventoryButtons.IsValidIndex(Index) || !IsValid(InventoryButtons[Index]))continue;
		UC_GlyphChoiceButton* Button = InventoryButtons[Index];
		UTextBlock* CellText = InventoryTexts.IsValidIndex(Index) ? InventoryTexts[Index].Get() : nullptr;

		const UC_GlyphBase* Glyph = IsValid(Inventory) ? Inventory->GetGlyph(Index) : nullptr;
		if (!IsValid(Glyph))
		{
			Button->SetBackgroundColor(InventoryEmptyColor);
			Button->SetIsEnabled(false);
			if (IsValid(CellText))
			{
				CellText->SetText(FText::FromString(TEXT("空")));
				CellText->SetColorAndOpacity(FSlateColor(DimTextColor));
			}
			continue;
		}

		const bool bPlaced = Glyph->GlyphType != EGlyphType::None;
		Button->SetBackgroundColor(bPlaced ? InventoryPlacedColor : InventoryNormalColor);
		Button->SetIsEnabled(true);
		if (IsValid(CellText))
		{
			CellText->SetText(FText::FromString(DescribeInventoryGlyph(Glyph)));
			CellText->SetColorAndOpacity(FSlateColor(bPlaced ? GetElementColor(Glyph->GlyphAttribute) : FLinearColor(0.8f, 0.8f, 0.86f, 1.f)));
		}
	}
}

void UC_GlyphInventoryWidget::RebuildPlacementCells()
{
	for (EGlyphType SlotType : SlotTypeOrder)
	{
		const int32 SlotIndex = static_cast<int32>(SlotType);
		if (!PlacementButtons.IsValidIndex(SlotIndex) || !IsValid(PlacementButtons[SlotIndex]))continue;

		UC_GlyphChoiceButton* Button = PlacementButtons[SlotIndex];
		UTextBlock* CellText = PlacementTexts.IsValidIndex(SlotIndex) ? PlacementTexts[SlotIndex].Get() : nullptr;

		const UC_GlyphBase* SlotGlyph = IsValid(Inventory) ? Inventory->GetSlotContent(SlotType) : nullptr;
		const bool bSelected = SelectedSlot == SlotType;

		Button->SetBackgroundColor(bSelected ? PlacementSelectedColor : PlacementNormalColor);
		if (IsValid(CellText))
		{
			CellText->SetText(FText::FromString(FString::Printf(TEXT("%s  %s"),
				*GetSlotLabel(SlotType), *DescribeSlotContent(SlotGlyph))));
			CellText->SetColorAndOpacity(FSlateColor(IsValid(SlotGlyph) ? BrightTextColor : DimTextColor));
		}
	}
}

void UC_GlyphInventoryWidget::RefreshStatus()
{
	if (!IsValid(StatusText))return;

	if (!IsValid(Inventory))
	{
		StatusText->SetText(FText::FromString(TEXT("刻印库不可用。")));
		if (IsValid(SaveButton))SaveButton->SetIsEnabled(false);
		return;
	}

	const bool bBlocked = IsOperationBlocked(this);
	const float CooldownRemaining = Inventory->GetPresetCooldownRemaining();

	FString Status = Inventory->HasSavedPreset() ? TEXT("瞬切：预设已保存") : TEXT("瞬切：未保存预设");
	if (CooldownRemaining > 0.f)
	{
		Status += FString::Printf(TEXT("\n瞬切冷却：%.1f 秒（Q 暂不可用）"), CooldownRemaining);
	}
	else if (Inventory->HasSavedPreset())
	{
		Status += TEXT("\n瞬切就绪：按 Q 将当前搭配与预设互换（5 秒冷却）");
	}
	else
	{
		Status += TEXT("\n按 Q 可把当前搭配保存为瞬切（再按一次互换）");
	}

	if (SelectedSlot != EGlyphType::None)
	{
		Status += FString::Printf(TEXT("\n已选择：%s — 点库存刻印放入；再点同刻印可卸下"), *GetSlotLabel(SelectedSlot));
	}
	else
	{
		Status += TEXT("\n点右侧槽位选中，再点库存刻印放入/卸下");
	}

	if (bBlocked)
	{
		Status += TEXT("\n暂停/非战斗阶段不可操作。");
	}
	if (!Message.IsEmpty())
	{
		Status += TEXT("\n") + Message;
	}

	StatusText->SetText(FText::FromString(Status));
	if (IsValid(SaveButton))SaveButton->SetIsEnabled(!bBlocked);
}

//---- 点击回调 ----

void UC_GlyphInventoryWidget::HandlePlacementClicked(int32 ChoiceIndex)
{
	if (!IsValid(Inventory) || IsOperationBlocked(this))return;
	if (ChoiceIndex <= static_cast<int32>(EGlyphType::None) || ChoiceIndex > static_cast<int32>(EGlyphType::MoveVariant))return;

	const EGlyphType SlotType = static_cast<EGlyphType>(ChoiceIndex);
	SelectedSlot = (SelectedSlot == SlotType) ? EGlyphType::None : SlotType;
	Message = SelectedSlot == EGlyphType::None
		? FString(TEXT("已取消选择槽位。"))
		: FString::Printf(TEXT("已选择放置位：%s"), *GetSlotLabel(SelectedSlot));

	RebuildPlacementCells();
	RefreshStatus();
}

void UC_GlyphInventoryWidget::HandleInventoryClicked(int32 ChoiceIndex)
{
	if (!IsValid(Inventory) || IsOperationBlocked(this))return;

	UC_GlyphBase* Glyph = Inventory->GetGlyph(ChoiceIndex);
	if (!IsValid(Glyph))return;

	if (SelectedSlot == EGlyphType::None)
	{
		Message = TEXT("请先点击右侧放置位，选中要放入的槽位。");
		RefreshStatus();
		return;
	}

	if (Glyph->GlyphType == SelectedSlot)
	{
		//再点一次已在选中槽的刻印 = 卸下（保留在库存）
		Inventory->UnequipSlot(SelectedSlot);
		Message = FString::Printf(TEXT("已卸下：%s"), *Glyph->GetDisplayName());
	}
	else
	{
		Inventory->SetGlyphType(Glyph, SelectedSlot);
		if (Inventory->GetSlotContent(SelectedSlot) == Glyph)
		{
			Message = FString::Printf(TEXT("已放入 %s：%s"), *GetSlotLabel(SelectedSlot), *Glyph->GetDisplayName());
		}
		else
		{
			Message = TEXT("放入失败。");
		}
	}

	Refresh();
}

void UC_GlyphInventoryWidget::HandleSaveClicked()
{
	if (!IsValid(Inventory) || IsOperationBlocked(this))return;

	Inventory->SavePreset();
	Message = TEXT("已保存当前 6 槽为瞬切预设。");
	Refresh();
}

void UC_GlyphInventoryWidget::HandleInventoryChanged(bool bAdded, FName GlyphName)
{
	Refresh();
}

void UC_GlyphInventoryWidget::HandleGlyphTypeChanged(EGlyphType NewType, FName GlyphName, EGlyphType OldType)
{
	Refresh();
}

void UC_GlyphInventoryWidget::HandleGlyphAcquired(FName GlyphID, int32 Level)
{
	Refresh();
}

void UC_GlyphInventoryWidget::HandlePresetChanged()
{
	Refresh();
}

//---- 文本 / 颜色工具 ----

FString UC_GlyphInventoryWidget::GetSlotLabel(EGlyphType SlotType)
{
	switch (SlotType)
	{
	case EGlyphType::AttackBase:    return TEXT("普攻·本位");
	case EGlyphType::AttackVariant: return TEXT("普攻·变位");
	case EGlyphType::SkillBase:     return TEXT("技能·本位");
	case EGlyphType::SkillVariant:  return TEXT("技能·变位");
	case EGlyphType::MoveBase:      return TEXT("位移·本位");
	case EGlyphType::MoveVariant:   return TEXT("位移·变位");
	default:                        return TEXT("未放置");
	}
}

FString UC_GlyphInventoryWidget::GetElementName(EGlyphAttribute Attribute)
{
	switch (Attribute)
	{
	case EGlyphAttribute::Fire:  return TEXT("火");
	case EGlyphAttribute::Water: return TEXT("水");
	case EGlyphAttribute::Wind:  return TEXT("风");
	case EGlyphAttribute::Soil:  return TEXT("土");
	default:                     return TEXT("无");
	}
}

FLinearColor UC_GlyphInventoryWidget::GetElementColor(EGlyphAttribute Attribute)
{
	switch (Attribute)
	{
	case EGlyphAttribute::Fire:  return FLinearColor(1.f, 0.52f, 0.36f, 1.f);
	case EGlyphAttribute::Water: return FLinearColor(0.45f, 0.72f, 1.f, 1.f);
	case EGlyphAttribute::Wind:  return FLinearColor(0.48f, 0.92f, 0.58f, 1.f);
	case EGlyphAttribute::Soil:  return FLinearColor(0.88f, 0.74f, 0.4f, 1.f);
	default:                     return FLinearColor(0.75f, 0.75f, 0.75f, 1.f);
	}
}

FString UC_GlyphInventoryWidget::DescribeInventoryGlyph(const UC_GlyphBase* Glyph)
{
	if (!IsValid(Glyph))return TEXT("空");

	FString Text = FString::Printf(TEXT("%s  Lv%d/%d  %s"),
		*Glyph->GetDisplayName(), Glyph->CurrentLevel, FMath::Max(1, Glyph->MaxLevel),
		*GetElementName(Glyph->GlyphAttribute));
	if (Cast<UC_FusedGlyph>(Glyph))
	{
		Text += TEXT("  融合");
	}
	Text += TEXT("  ");
	Text += Glyph->GlyphType == EGlyphType::None ? FString(TEXT("未放置")) : GetSlotLabel(Glyph->GlyphType);
	return Text;
}

FString UC_GlyphInventoryWidget::DescribeSlotContent(const UC_GlyphBase* Glyph)
{
	return IsValid(Glyph) ? Glyph->GetDisplayName() : FString(TEXT("—"));
}

bool UC_GlyphInventoryWidget::IsOperationBlocked(const UObject* Context)
{
	if (UGameplayStatics::IsGamePaused(Context))return true;

	const AC_GameMode* GameMode = Cast<AC_GameMode>(UGameplayStatics::GetGameMode(Context));
	return IsValid(GameMode)
		&& (GameMode->GetCurrentPhase() == EGamePhase::StartScreen
			|| GameMode->GetCurrentPhase() == EGamePhase::PlayerDeath
			|| GameMode->GetCurrentPhase() == EGamePhase::Victory);
}
