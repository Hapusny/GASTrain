// D2-3：顿悟界面（融合/升级/跳过）；纯 C++ 控件树

#include "UI/C_GlyphEpiphanyWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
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
#include "UI/C_GlyphAcquisitionDialogWidget.h"

namespace
{
	FString GetEpiphanyEnumShortName(const UEnum* Enum, int32 Value)
	{
		if (!IsValid(Enum))return TEXT("Unknown");

		const FString FullName = Enum->GetNameStringByValue(static_cast<int64>(Value));
		int32 SeparatorIndex = INDEX_NONE;
		return FullName.FindLastChar(TEXT(':'), SeparatorIndex) ? FullName.Mid(SeparatorIndex + 1) : FullName;
	}

	FString GetEpiphanyAffixText(const UC_GlyphBase* Glyph)
	{
		if (!IsValid(Glyph) || Glyph->Affixes.IsEmpty())return TEXT("无词条");

		const FGlyphAffix& Affix = Glyph->Affixes[0];
		return FString::Printf(TEXT("%s %+.1f%%"),
			*GetEpiphanyEnumShortName(StaticEnum<EGlyphAffixType>(), static_cast<int32>(Affix.AffixType)),
			Affix.Value * 100.f);
	}
}

void UC_GlyphEpiphanyWidget::SetInventory(UC_GlyphInventoryComponent* InInventory)
{
	Inventory = InInventory;
}

void UC_GlyphEpiphanyWidget::SetLayerEnd(bool bInLayerEnd)
{
	bLayerEnd = bInLayerEnd;
}

TSharedRef<SWidget> UC_GlyphEpiphanyWidget::RebuildWidget()
{
	if (WidgetTree != nullptr && WidgetTree->RootWidget == nullptr)
	{
		BuildWidgetTree();
	}

	return Super::RebuildWidget();
}

void UC_GlyphEpiphanyWidget::BuildWidgetTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("EpiphanyRoot"));
	WidgetTree->RootWidget = Root;

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("EpiphanyPanel"));
	Panel->SetBrushColor(FLinearColor(0.03f, 0.02f, 0.05f, 0.94f));
	Panel->SetPadding(FMargin(24.f, 18.f));

	UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Panel);
	PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
	PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	PanelSlot->SetAutoSize(true);

	USizeBox* PanelSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("EpiphanySize"));
	PanelSize->SetWidthOverride(620.f);
	Panel->SetContent(PanelSize);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("EpiphanyColumn"));
	PanelSize->AddChild(Column);

	auto MakeLabel = [this](const FString& Text, int32 FontSize, const FLinearColor& Color, bool bBold)
	{
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>();
		Label->SetText(FText::FromString(Text));
		Label->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular")), FontSize));
		Label->SetColorAndOpacity(FSlateColor(Color));
		return Label;
	};

	TitleText = MakeLabel(TEXT("顿悟"), 22, FLinearColor(0.95f, 0.85f, 0.4f), true);
	TitleText->SetJustification(ETextJustify::Center);
	UVerticalBoxSlot* TitleSlot = Column->AddChildToVerticalBox(TitleText);
	TitleSlot->SetHorizontalAlignment(HAlign_Center);

	BodyText = MakeLabel(TEXT(""), 12, FLinearColor(0.92f, 0.92f, 0.96f), false);
	BodyText->SetAutoWrapText(true);
	UVerticalBoxSlot* BodySlot = Column->AddChildToVerticalBox(BodyText);
	BodySlot->SetPadding(FMargin(0.f, 10.f, 0.f, 8.f));
	BodySlot->SetHorizontalAlignment(HAlign_Fill);

	ActionBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("EpiphanyActions"));
	UVerticalBoxSlot* ActionSlot = Column->AddChildToVerticalBox(ActionBox);
	ActionSlot->SetHorizontalAlignment(HAlign_Fill);
}

void UC_GlyphEpiphanyWidget::RefreshDialog()
{
	//控件树在 AddToViewport/TakeWidget 时才构建；若被提前调用，这里兜底构建
	if (WidgetTree == nullptr)
	{
		UE_LOG(LogGlyph, Warning, TEXT("Epiphany dialog refresh skipped: WidgetTree is null"));
		return;
	}
	if (WidgetTree->RootWidget == nullptr)BuildWidgetTree();

	if (!IsValid(TitleText) || !IsValid(BodyText) || !IsValid(ActionBox))return;

	ClearActions();
	CurrentChoices.Reset();

	if (!IsValid(Inventory))
	{
		TitleText->SetText(FText::FromString(TEXT("顿悟")));
		BodyText->SetText(FText::FromString(TEXT("刻印库不可用。")));
		AddChoiceButton(2, TEXT("跳过"));
		return;
	}

	const TArray<UC_GlyphBase*> UpgradableGlyphs = GetUpgradableGlyphs();
	const TArray<UC_GlyphBase*> FusionCandidates = GetFusionCandidates(true);

	switch (Mode)
	{
	case EMode::Root:
	{
		TitleText->SetText(FText::FromString(TEXT("顿悟")));

		FString Body = bLayerEnd
			? TEXT("击败首领：获得一次顿悟。\n选择一项：")
			: TEXT("击杀触发顿悟。\n选择一项：");
		if (UpgradableGlyphs.IsEmpty() && FusionCandidates.IsEmpty())
		{
			Body += TEXT("\n当前没有可用的升级/融合选项。");
		}
		BodyText->SetText(FText::FromString(Body));

		AddChoiceButton(0, TEXT("融合（两枚同级原始刻印 2 → 1）"), !FusionCandidates.IsEmpty());
		AddChoiceButton(1, TEXT("升级（未满级、未融合刻印 +1 级）"), !UpgradableGlyphs.IsEmpty());
		AddChoiceButton(2, TEXT("跳过"));
		break;
	}

	case EMode::Upgrade:
	{
		TitleText->SetText(FText::FromString(TEXT("顿悟 · 升级")));
		BodyText->SetText(FText::FromString(TEXT("选择一枚刻印提升 1 级（最高 3 级）：")));

		for (UC_GlyphBase* Glyph : UpgradableGlyphs)CurrentChoices.Add(Glyph);
		for (int32 Index = 0; Index < CurrentChoices.Num(); ++Index)
		{
			AddChoiceButton(Index, DescribeGlyph(CurrentChoices[Index].Get()));
		}
		AddChoiceButton(-1, TEXT("返回"));
		break;
	}

	case EMode::FusionMain:
	{
		TitleText->SetText(FText::FromString(TEXT("顿悟 · 融合")));
		BodyText->SetText(FText::FromString(TEXT("选择主源刻印（需要另一枚同级刻印）：")));

		for (UC_GlyphBase* Glyph : FusionCandidates)CurrentChoices.Add(Glyph);
		for (int32 Index = 0; Index < CurrentChoices.Num(); ++Index)
		{
			AddChoiceButton(Index, DescribeGlyph(CurrentChoices[Index].Get()));
		}
		AddChoiceButton(-1, TEXT("返回"));
		break;
	}

	case EMode::FusionSecondary:
	{
		TitleText->SetText(FText::FromString(TEXT("顿悟 · 融合")));

		const UC_GlyphBase* MainGlyph = FusionMain.Get();
		FString Body = FString::Printf(TEXT("主源：%s\n选择副源（同级、不同刻印）："),
			*DescribeGlyph(MainGlyph));
		BodyText->SetText(FText::FromString(Body));

		if (IsValid(MainGlyph) && IsValid(Inventory))
		{
			for (int32 Index = 0; Index < Inventory->GetGlyphCount(); ++Index)
			{
				UC_GlyphBase* Glyph = Inventory->GetGlyph(Index);
				if (!IsValid(Glyph) || Glyph == MainGlyph)continue;
				if (Cast<UC_FusedGlyph>(Glyph))continue;
				if (Glyph->CurrentLevel != MainGlyph->CurrentLevel)continue;
				CurrentChoices.Add(Glyph);
			}
		}

		for (int32 Index = 0; Index < CurrentChoices.Num(); ++Index)
		{
			AddChoiceButton(Index, DescribeGlyph(CurrentChoices[Index].Get()));
		}
		AddChoiceButton(-1, TEXT("返回"));
		break;
	}

	case EMode::FusionConfirm:
	{
		TitleText->SetText(FText::FromString(TEXT("顿悟 · 融合")));

		UC_GlyphBase* MainGlyph = FusionMain.Get();
		UC_GlyphBase* SecondaryGlyph = FusionSecondary.Get();
		FString Body = FString::Printf(
			TEXT("主源：%s\n副源：%s\n结果：%s+%s Lv%d\n等级/词条继承主源；融合结果不可再融合/升级。"),
			*DescribeGlyph(MainGlyph), *DescribeGlyph(SecondaryGlyph),
			IsValid(MainGlyph) ? *MainGlyph->GetGlyphID().ToString() : TEXT("?"),
			IsValid(SecondaryGlyph) ? *SecondaryGlyph->GetGlyphID().ToString() : TEXT("?"),
			IsValid(MainGlyph) ? MainGlyph->CurrentLevel : 0);
		if (!LastError.IsEmpty())Body += TEXT("\n") + LastError;
		BodyText->SetText(FText::FromString(Body));

		AddChoiceButton(0, TEXT("交换主副"));
		AddChoiceButton(1, TEXT("确认融合"));
		AddChoiceButton(2, TEXT("返回"));
		break;
	}
	}

	UE_LOG(LogGlyph, Log, TEXT("Epiphany dialog refreshed: Mode=%d LayerEnd=%s Actions=%d"),
		static_cast<int32>(Mode), bLayerEnd ? TEXT("true") : TEXT("false"),
		IsValid(ActionBox) ? ActionBox->GetChildrenCount() : 0);
}

void UC_GlyphEpiphanyWidget::ClearActions()
{
	if (IsValid(ActionBox))ActionBox->ClearChildren();
}

UC_GlyphChoiceButton* UC_GlyphEpiphanyWidget::AddChoiceButton(int32 ChoiceIndex, const FString& Label, bool bEnabled)
{
	if (!IsValid(ActionBox))return nullptr;

	UC_GlyphChoiceButton* Button = WidgetTree->ConstructWidget<UC_GlyphChoiceButton>();
	if (!IsValid(Button))return nullptr;

	Button->ChoiceIndex = ChoiceIndex;
	Button->SetBackgroundColor(bEnabled
		? FLinearColor(0.18f, 0.16f, 0.28f, 1.f)
		: FLinearColor(0.1f, 0.1f, 0.12f, 1.f));
	Button->SetIsEnabled(bEnabled);
	Button->OnClicked.AddDynamic(Button, &UC_GlyphChoiceButton::HandleClicked);
	Button->OnChoiceClicked.AddDynamic(this, &UC_GlyphEpiphanyWidget::HandleChoice);

	UTextBlock* LabelText = WidgetTree->ConstructWidget<UTextBlock>();
	LabelText->SetText(FText::FromString(Label));
	LabelText->SetFont(FCoreStyle::GetDefaultFontStyle(FName(TEXT("Regular")), 12));
	LabelText->SetColorAndOpacity(FSlateColor(bEnabled ? FLinearColor::White : FLinearColor(0.5f, 0.5f, 0.5f)));
	Button->AddChild(LabelText);

	UVerticalBoxSlot* ButtonSlot = ActionBox->AddChildToVerticalBox(Button);
	ButtonSlot->SetPadding(FMargin(0.f, 3.f));
	ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
	return Button;
}

void UC_GlyphEpiphanyWidget::HandleChoice(int32 ChoiceIndex)
{
	if (!IsValid(Inventory))return;

	LastError.Reset();

	switch (Mode)
	{
	case EMode::Root:
	{
		if (ChoiceIndex == 0)
		{
			Mode = EMode::FusionMain;
			FusionMain.Reset();
			FusionSecondary.Reset();
			RefreshDialog();
		}
		else if (ChoiceIndex == 1)
		{
			Mode = EMode::Upgrade;
			RefreshDialog();
		}
		else if (ChoiceIndex == 2)
		{
			CompleteEpiphany();
		}
		break;
	}

	case EMode::Upgrade:
	{
		if (ChoiceIndex < 0)
		{
			ReturnToRoot();
			break;
		}

		UC_GlyphBase* Glyph = CurrentChoices.IsValidIndex(ChoiceIndex) ? CurrentChoices[ChoiceIndex].Get() : nullptr;
		if (Inventory->UpgradeGlyph(Glyph))CompleteEpiphany();
		else
		{
			LastError = TEXT("升级失败：刻印已满级或不可升级。");
			RefreshDialog();
		}
		break;
	}

	case EMode::FusionMain:
	{
		if (ChoiceIndex < 0)
		{
			ReturnToRoot();
			break;
		}

		UC_GlyphBase* Glyph = CurrentChoices.IsValidIndex(ChoiceIndex) ? CurrentChoices[ChoiceIndex].Get() : nullptr;
		if (!IsValid(Glyph))
		{
			LastError = TEXT("无效的刻印选择。");
			RefreshDialog();
			break;
		}

		FusionMain = Glyph;
		FusionSecondary.Reset();
		Mode = EMode::FusionSecondary;
		RefreshDialog();
		break;
	}

	case EMode::FusionSecondary:
	{
		if (ChoiceIndex < 0)
		{
			Mode = EMode::FusionMain;
			RefreshDialog();
			break;
		}

		UC_GlyphBase* Glyph = CurrentChoices.IsValidIndex(ChoiceIndex) ? CurrentChoices[ChoiceIndex].Get() : nullptr;
		if (!IsValid(Glyph))
		{
			LastError = TEXT("无效的刻印选择。");
			RefreshDialog();
			break;
		}

		FusionSecondary = Glyph;
		Mode = EMode::FusionConfirm;
		RefreshDialog();
		break;
	}

	case EMode::FusionConfirm:
	{
		if (ChoiceIndex == 0)
		{
			UC_GlyphBase* OldMain = FusionMain.Get();
			UC_GlyphBase* OldSecondary = FusionSecondary.Get();
			FusionMain = OldSecondary;
			FusionSecondary = OldMain;
			RefreshDialog();
		}
		else if (ChoiceIndex == 1)
		{
			FString Reason;
			if (!Inventory->CanFuseGlyphs(FusionMain.Get(), FusionSecondary.Get(), Reason))
			{
				LastError = Reason;
				RefreshDialog();
				break;
			}

			if (IsValid(Inventory->FuseGlyphs(FusionMain.Get(), FusionSecondary.Get())))CompleteEpiphany();
			else
			{
				LastError = TEXT("融合失败，请重试。");
				RefreshDialog();
			}
		}
		else if (ChoiceIndex == 2)
		{
			Mode = EMode::FusionSecondary;
			RefreshDialog();
		}
		break;
	}
	}
}

void UC_GlyphEpiphanyWidget::CompleteEpiphany()
{
	if (AC_GameMode* GameMode = GetGlyphGameMode())
	{
		GameMode->CompleteEpiphany();
		return;
	}

	UE_LOG(LogGlyph, Warning, TEXT("Epiphany UI: C_GameMode not found; cannot complete epiphany"));
}

void UC_GlyphEpiphanyWidget::ReturnToRoot()
{
	Mode = EMode::Root;
	FusionMain.Reset();
	FusionSecondary.Reset();
	LastError.Reset();
	RefreshDialog();
}

TArray<UC_GlyphBase*> UC_GlyphEpiphanyWidget::GetUpgradableGlyphs() const
{
	TArray<UC_GlyphBase*> Result;
	if (!IsValid(Inventory))return Result;

	for (int32 Index = 0; Index < Inventory->GetGlyphCount(); ++Index)
	{
		UC_GlyphBase* Glyph = Inventory->GetGlyph(Index);
		if (Inventory->CanUpgradeGlyph(Glyph))Result.Add(Glyph);
	}
	return Result;
}

TArray<UC_GlyphBase*> UC_GlyphEpiphanyWidget::GetFusionCandidates(bool bRequirePartner) const
{
	TArray<UC_GlyphBase*> Result;
	if (!IsValid(Inventory))return Result;

	for (int32 Index = 0; Index < Inventory->GetGlyphCount(); ++Index)
	{
		UC_GlyphBase* Glyph = Inventory->GetGlyph(Index);
		if (!IsValid(Glyph) || Cast<UC_FusedGlyph>(Glyph))continue;
		if (bRequirePartner && !HasSameLevelPartner(Glyph))continue;
		Result.Add(Glyph);
	}
	return Result;
}

bool UC_GlyphEpiphanyWidget::HasSameLevelPartner(const UC_GlyphBase* Glyph) const
{
	if (!IsValid(Glyph) || !IsValid(Inventory))return false;

	for (int32 Index = 0; Index < Inventory->GetGlyphCount(); ++Index)
	{
		const UC_GlyphBase* Other = Inventory->GetGlyph(Index);
		if (!IsValid(Other) || Other == Glyph)continue;
		if (Cast<UC_FusedGlyph>(Other))continue;
		if (Other->CurrentLevel == Glyph->CurrentLevel)return true;
	}
	return false;
}

FString UC_GlyphEpiphanyWidget::DescribeGlyph(const UC_GlyphBase* Glyph) const
{
	if (!IsValid(Glyph))return TEXT("无效刻印");

	const FString SlotName = Glyph->GlyphType == EGlyphType::None
		? FString(TEXT("未放置"))
		: GetEpiphanyEnumShortName(StaticEnum<EGlyphType>(), static_cast<int32>(Glyph->GlyphType));

	return FString::Printf(TEXT("%s Lv%d · %s · %s"),
		*Glyph->GetGlyphID().ToString(), Glyph->CurrentLevel, *GetEpiphanyAffixText(Glyph), *SlotName);
}

AC_GameMode* UC_GlyphEpiphanyWidget::GetGlyphGameMode() const
{
	return Cast<AC_GameMode>(UGameplayStatics::GetGameMode(this));
}
