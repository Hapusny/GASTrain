// D2-2：重复/满库获取弹窗；纯 C++ 控件树，不建 WBP

#include "UI/C_GlyphAcquisitionDialogWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Glyph/C_GlyphInventoryComponent.h"
#include "GlyphLog.h"
#include "Styling/CoreStyle.h"

namespace
{
	FString GetAcquisitionEnumShortName(const UEnum* Enum, int32 Value)
	{
		if (!IsValid(Enum))return TEXT("Unknown");

		const FString FullName = Enum->GetNameStringByValue(static_cast<int64>(Value));
		int32 SeparatorIndex = INDEX_NONE;
		return FullName.FindLastChar(TEXT(':'), SeparatorIndex) ? FullName.Mid(SeparatorIndex + 1) : FullName;
	}

	FString GetAcquisitionAffixText(const UC_GlyphBase* Glyph)
	{
		if (!IsValid(Glyph) || Glyph->Affixes.IsEmpty())return TEXT("无词条");

		const FGlyphAffix& Affix = Glyph->Affixes[0];
		return FString::Printf(TEXT("%s %+.1f%%"),
			*GetAcquisitionEnumShortName(StaticEnum<EGlyphAffixType>(), static_cast<int32>(Affix.AffixType)),
			Affix.Value * 100.f);
	}
}

UC_GlyphChoiceButton::UC_GlyphChoiceButton()
{
	//不可被键盘聚焦：避免点击后被 Slate 焦点导航吃掉 Tab（库存菜单用 Tab 关闭、测试关卡用 Tab 退出编辑）
	InitIsFocusable(false);
}

void UC_GlyphChoiceButton::HandleClicked()
{
	OnChoiceClicked.Broadcast(ChoiceIndex);
}

void UC_GlyphAcquisitionDialogWidget::SetInventory(UC_GlyphInventoryComponent* InInventory)
{
	Inventory = InInventory;
}

TSharedRef<SWidget> UC_GlyphAcquisitionDialogWidget::RebuildWidget()
{
	if (WidgetTree != nullptr && WidgetTree->RootWidget == nullptr)
	{
		BuildWidgetTree();
	}

	return Super::RebuildWidget();
}

void UC_GlyphAcquisitionDialogWidget::BuildWidgetTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("AcquisitionDialogRoot"));
	WidgetTree->RootWidget = Root;

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("AcquisitionDialogPanel"));
	Panel->SetBrushColor(FLinearColor(0.02f, 0.02f, 0.03f, 0.92f));
	Panel->SetPadding(FMargin(24.f, 18.f));

	UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Panel);
	PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
	PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	PanelSlot->SetAutoSize(true);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("AcquisitionDialogColumn"));
	Panel->SetContent(Column);

	auto MakeLabel = [this](const FString& Text, int32 FontSize, const FLinearColor& Color, bool bBold)
	{
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>();
		Label->SetText(FText::FromString(Text));
		Label->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular")), FontSize));
		Label->SetColorAndOpacity(FSlateColor(Color));
		return Label;
	};

	TitleText = MakeLabel(TEXT("刻印获取"), 20, FLinearColor::White, true);
	TitleText->SetJustification(ETextJustify::Center);
	UVerticalBoxSlot* TitleSlot = Column->AddChildToVerticalBox(TitleText);
	TitleSlot->SetHorizontalAlignment(HAlign_Center);

	BodyText = MakeLabel(TEXT(""), 12, FLinearColor(0.9f, 0.9f, 0.95f), false);
	BodyText->SetJustification(ETextJustify::Left);
	BodyText->SetAutoWrapText(true);
	UVerticalBoxSlot* BodySlot = Column->AddChildToVerticalBox(BodyText);
	BodySlot->SetPadding(FMargin(0.f, 10.f, 0.f, 6.f));
	BodySlot->SetHorizontalAlignment(HAlign_Fill);

	ActionBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("AcquisitionDialogActions"));
	UVerticalBoxSlot* ActionSlot = Column->AddChildToVerticalBox(ActionBox);
	ActionSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	ActionSlot->SetHorizontalAlignment(HAlign_Fill);
}

void UC_GlyphAcquisitionDialogWidget::RefreshDialog()
{
	//控件树在 AddToViewport/TakeWidget 时才构建；若被提前调用，这里兜底构建
	if (WidgetTree == nullptr)
	{
		UE_LOG(LogGlyph, Warning, TEXT("Acquisition dialog refresh skipped: WidgetTree is null"));
		return;
	}
	if (WidgetTree->RootWidget == nullptr)BuildWidgetTree();

	if (!IsValid(TitleText) || !IsValid(BodyText) || !IsValid(ActionBox))return;

	ClearActions();

	if (!IsValid(Inventory) || !Inventory->HasPendingAcquisition())
	{
		TitleText->SetText(FText::FromString(TEXT("刻印获取")));
		BodyText->SetText(FText::FromString(TEXT("没有待处理的获取。")));
		return;
	}

	UC_GlyphBase* PendingGlyph = Inventory->GetPendingGlyph();
	const EGlyphAcquireResult Reason = Inventory->GetPendingReason();

	if (Reason == EGlyphAcquireResult::PendingDuplicate)
	{
		UC_GlyphBase* OldGlyph = Inventory->GetPendingDuplicateOf();

		TitleText->SetText(FText::FromString(TEXT("重复刻印")));
		BodyText->SetText(FText::FromString(FString::Printf(
			TEXT("旧：%s\n新：%s\n保留旧会让新刻印转为残响；换新会让旧刻印转为残响。"),
			*DescribeGlyph(OldGlyph), *DescribeGlyph(PendingGlyph))));

		AddChoiceButton(0, TEXT("保留旧刻印（新 → 残响）"));
		AddChoiceButton(1, TEXT("替换为新刻印（旧 → 残响）"));
	}
	else if (Reason == EGlyphAcquireResult::PendingFull)
	{
		FString Body = FString::Printf(TEXT("刻印库已满（%d/%d）。\n新：%s\n选择一枚舍弃（转为残响）："),
			Inventory->GetGlyphCount(), UC_GlyphInventoryComponent::MaxGlyphInventorySize,
			*DescribeGlyph(PendingGlyph));

		TitleText->SetText(FText::FromString(TEXT("刻印库已满")));
		BodyText->SetText(FText::FromString(Body));

		for (int32 Index = 0; Index < Inventory->GetGlyphCount(); ++Index)
		{
			UC_GlyphBase* Glyph = Inventory->GetGlyph(Index);
			if (!IsValid(Glyph))continue;

			AddChoiceButton(Index, FString::Printf(TEXT("舍弃 %d. %s"), Index + 1, *DescribeGlyph(Glyph)));
		}

		AddChoiceButton(-1, TEXT("取消（放弃新刻印）"));
	}
	else
	{
		TitleText->SetText(FText::FromString(TEXT("刻印获取")));
		BodyText->SetText(FText::FromString(TEXT("获取状态异常。")));
	}

	UE_LOG(LogGlyph, Log, TEXT("Acquisition dialog refreshed: Reason=%d Actions=%d Pending=%s"),
		static_cast<int32>(Reason), IsValid(ActionBox) ? ActionBox->GetChildrenCount() : 0,
		*DescribeGlyph(PendingGlyph));
}

void UC_GlyphAcquisitionDialogWidget::ClearActions()
{
	if (IsValid(ActionBox))ActionBox->ClearChildren();
}

UC_GlyphChoiceButton* UC_GlyphAcquisitionDialogWidget::AddChoiceButton(int32 ChoiceIndex, const FString& Label)
{
	if (!IsValid(ActionBox))return nullptr;

	UC_GlyphChoiceButton* Button = WidgetTree->ConstructWidget<UC_GlyphChoiceButton>();
	if (!IsValid(Button))return nullptr;

	Button->ChoiceIndex = ChoiceIndex;
	Button->SetBackgroundColor(FLinearColor(0.16f, 0.2f, 0.28f, 1.f));
	Button->OnClicked.AddDynamic(Button, &UC_GlyphChoiceButton::HandleClicked);
	Button->OnChoiceClicked.AddDynamic(this, &UC_GlyphAcquisitionDialogWidget::HandleChoice);

	UTextBlock* LabelText = WidgetTree->ConstructWidget<UTextBlock>();
	LabelText->SetText(FText::FromString(Label));
	LabelText->SetFont(FCoreStyle::GetDefaultFontStyle(FName(TEXT("Regular")), 12));
	LabelText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
	LabelText->SetJustification(ETextJustify::Center);
	Button->AddChild(LabelText);

	UVerticalBoxSlot* ButtonSlot = ActionBox->AddChildToVerticalBox(Button);
	ButtonSlot->SetPadding(FMargin(0.f, 3.f));
	ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
	return Button;
}

void UC_GlyphAcquisitionDialogWidget::HandleChoice(int32 ChoiceIndex)
{
	if (!IsValid(Inventory))return;

	const EGlyphAcquireResult Reason = Inventory->GetPendingReason();
	if (Reason == EGlyphAcquireResult::PendingDuplicate)
	{
		if (ChoiceIndex == 0)Inventory->ResolvePendingKeepOld();
		else if (ChoiceIndex == 1)Inventory->ResolvePendingReplaceOld();
	}
	else if (Reason == EGlyphAcquireResult::PendingFull)
	{
		if (ChoiceIndex < 0)
		{
			Inventory->CancelPendingAcquisition();
		}
		else
		{
			UC_GlyphBase* TargetGlyph = Inventory->GetGlyph(ChoiceIndex);
			if (IsValid(TargetGlyph))Inventory->ResolvePendingDiscard(TargetGlyph);
		}
	}

	UE_LOG(LogGlyph, Log, TEXT("Acquisition dialog choice: Index=%d Reason=%d PendingLeft=%s"),
		ChoiceIndex, static_cast<int32>(Reason),
		Inventory->HasPendingAcquisition() ? TEXT("true") : TEXT("false"));
	//弹窗关闭由 UC_UIComponent 监听 OnGlyphAcquireResolved 处理，兼容调试命令解决 pending
}

FString UC_GlyphAcquisitionDialogWidget::DescribeGlyph(const UC_GlyphBase* Glyph) const
{
	if (!IsValid(Glyph))return TEXT("无效刻印");

	const FString SlotName = Glyph->GlyphType == EGlyphType::None
		? FString(TEXT("未放置"))
		: GetAcquisitionEnumShortName(StaticEnum<EGlyphType>(), static_cast<int32>(Glyph->GlyphType));

	return FString::Printf(TEXT("%s Lv%d · %s · %s"),
		*Glyph->GetGlyphID().ToString(), Glyph->CurrentLevel, *GetAcquisitionAffixText(Glyph), *SlotName);
}
