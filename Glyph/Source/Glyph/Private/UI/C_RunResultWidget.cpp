// 流程控制：死亡/通关结算界面

#include "UI/C_RunResultWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GlyphLog.h"
#include "Kismet/GameplayStatics.h"
#include "Map/C_GameMode.h"
#include "Styling/CoreStyle.h"
#include "UI/C_GlyphAcquisitionDialogWidget.h"

void UC_RunResultWidget::SetGameMode(AC_GameMode* InGameMode)
{
	GameMode = InGameMode;
}

TSharedRef<SWidget> UC_RunResultWidget::RebuildWidget()
{
	if (WidgetTree != nullptr && WidgetTree->RootWidget == nullptr)
	{
		BuildWidgetTree();
	}

	return Super::RebuildWidget();
}

void UC_RunResultWidget::BuildWidgetTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RunResultRoot"));
	WidgetTree->RootWidget = Root;

	//全屏深色遮罩：挡住背后的战斗画面与点击
	UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("RunResultBackdrop"));
	Backdrop->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.84f));
	UCanvasPanelSlot* BackdropSlot = Root->AddChildToCanvas(Backdrop);
	BackdropSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	BackdropSlot->SetAlignment(FVector2D(0.f, 0.f));
	BackdropSlot->SetOffsets(FMargin(0.f));

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("RunResultPanel"));
	Panel->SetBrushColor(FLinearColor(0.02f, 0.025f, 0.04f, 0.96f));
	Panel->SetPadding(FMargin(32.f, 22.f));

	UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Panel);
	PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
	PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	PanelSlot->SetAutoSize(true);

	USizeBox* PanelSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("RunResultSize"));
	PanelSize->SetWidthOverride(560.f);
	Panel->SetContent(PanelSize);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("RunResultColumn"));
	PanelSize->AddChild(Column);

	auto MakeLabel = [this](const FString& Text, int32 FontSize, const FLinearColor& Color, bool bBold)
	{
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>();
		Label->SetText(FText::FromString(Text));
		Label->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular")), FontSize));
		Label->SetColorAndOpacity(FSlateColor(Color));
		return Label;
	};

	TitleText = MakeLabel(TEXT("轮回终结"), 32, FLinearColor(0.9f, 0.12f, 0.12f), true);
	TitleText->SetJustification(ETextJustify::Center);
	UVerticalBoxSlot* TitleSlot = Column->AddChildToVerticalBox(TitleText);
	TitleSlot->SetHorizontalAlignment(HAlign_Center);

	SubtitleText = MakeLabel(TEXT(""), 14, FLinearColor(0.85f, 0.86f, 0.92f), false);
	SubtitleText->SetJustification(ETextJustify::Center);
	UVerticalBoxSlot* SubtitleSlot = Column->AddChildToVerticalBox(SubtitleText);
	SubtitleSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	SubtitleSlot->SetHorizontalAlignment(HAlign_Center);

	GainsHeaderText = MakeLabel(TEXT("残响收获"), 16, FLinearColor(0.55f, 0.85f, 1.f), true);
	UVerticalBoxSlot* GainsHeaderSlot = Column->AddChildToVerticalBox(GainsHeaderText);
	GainsHeaderSlot->SetPadding(FMargin(0.f, 18.f, 0.f, 4.f));
	GainsHeaderSlot->SetHorizontalAlignment(HAlign_Left);

	GainsText = MakeLabel(TEXT(""), 13, FLinearColor(0.92f, 0.92f, 0.96f), false);
	GainsText->SetAutoWrapText(true);
	UVerticalBoxSlot* GainsSlot = Column->AddChildToVerticalBox(GainsText);
	GainsSlot->SetHorizontalAlignment(HAlign_Fill);

	TotalText = MakeLabel(TEXT(""), 13, FLinearColor(0.95f, 0.9f, 0.7f), true);
	TotalText->SetAutoWrapText(true);
	UVerticalBoxSlot* TotalSlot = Column->AddChildToVerticalBox(TotalText);
	TotalSlot->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
	TotalSlot->SetHorizontalAlignment(HAlign_Fill);

	UnlockText = MakeLabel(TEXT(""), 12, FLinearColor(0.6f, 1.f, 0.6f), true);
	UnlockText->SetAutoWrapText(true);
	UnlockText->SetVisibility(ESlateVisibility::Collapsed);
	UVerticalBoxSlot* UnlockSlot = Column->AddChildToVerticalBox(UnlockText);
	UnlockSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	UnlockSlot->SetHorizontalAlignment(HAlign_Fill);

	ActionBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("RunResultActions"));
	UVerticalBoxSlot* ActionSlot = Column->AddChildToVerticalBox(ActionBox);
	ActionSlot->SetPadding(FMargin(0.f, 16.f, 0.f, 0.f));
	ActionSlot->SetHorizontalAlignment(HAlign_Fill);

	AddActionButton(0, TEXT("回到开始界面"), FLinearColor(0.14f, 0.3f, 0.46f, 1.f));
	AddActionButton(1, TEXT("再来一局"), FLinearColor(0.15f, 0.34f, 0.22f, 1.f));
}

UC_GlyphChoiceButton* UC_RunResultWidget::AddActionButton(int32 ActionIndex, const FString& Label, const FLinearColor& BackgroundColor)
{
	if (!IsValid(ActionBox))return nullptr;

	UC_GlyphChoiceButton* Button = WidgetTree->ConstructWidget<UC_GlyphChoiceButton>();
	if (!IsValid(Button))return nullptr;

	Button->ChoiceIndex = ActionIndex;
	Button->SetBackgroundColor(BackgroundColor);
	Button->OnClicked.AddDynamic(Button, &UC_GlyphChoiceButton::HandleClicked);
	Button->OnChoiceClicked.AddDynamic(this, &UC_RunResultWidget::HandleChoice);

	UTextBlock* LabelText = WidgetTree->ConstructWidget<UTextBlock>();
	LabelText->SetText(FText::FromString(Label));
	LabelText->SetFont(FCoreStyle::GetDefaultFontStyle(FName(TEXT("Bold")), 15));
	LabelText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
	LabelText->SetJustification(ETextJustify::Center);
	Button->AddChild(LabelText);

	UVerticalBoxSlot* ButtonSlot = ActionBox->AddChildToVerticalBox(Button);
	ButtonSlot->SetPadding(FMargin(0.f, 4.f));
	ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
	return Button;
}

void UC_RunResultWidget::RefreshDialog()
{
	if (WidgetTree == nullptr)
	{
		UE_LOG(LogGlyph, Warning, TEXT("RunResult refresh skipped: WidgetTree is null"));
		return;
	}
	if (WidgetTree->RootWidget == nullptr)BuildWidgetTree();

	AC_GameMode* GlyphGameMode = GetGlyphGameMode();
	if (!IsValid(TitleText))return;
	if (!IsValid(GlyphGameMode))
	{
		TitleText->SetText(FText::FromString(TEXT("结算不可用")));
		return;
	}

	const FRunResultSummary Summary = GlyphGameMode->GetRunSummary();

	if (IsValid(TitleText))
	{
		TitleText->SetText(FText::FromString(Summary.bVictory ? TEXT("轮回完成") : TEXT("轮回终结")));
		TitleText->SetColorAndOpacity(FSlateColor(Summary.bVictory
			? FLinearColor(1.f, 0.82f, 0.3f)
			: FLinearColor(0.9f, 0.12f, 0.12f)));
	}

	if (IsValid(SubtitleText))
	{
		SubtitleText->SetText(FText::FromString(Summary.bVictory
			? FString::Printf(TEXT("完成全部 %d 层"), Summary.LayerCount)
			: FString::Printf(TEXT("抵达第 %d / %d 层"), Summary.LayerReached, Summary.LayerCount)));
	}

	if (IsValid(GainsText))
	{
		FString Gains = TEXT("本轮未获得残响");
		if (Summary.ResonanceGains.Num() > 0)
		{
			Gains.Reset();
			for (const FRunResonanceGain& Gain : Summary.ResonanceGains)
			{
				const FString Line = FString::Printf(TEXT("%s ×%d"), *Gain.GlyphID.ToString(), Gain.Amount);
				Gains += Gains.IsEmpty() ? Line : TEXT("\n") + Line;
			}
		}
		GainsText->SetText(FText::FromString(Gains));
	}

	if (IsValid(TotalText))
	{
		TotalText->SetText(FText::FromString(FString::Printf(TEXT("本轮回响 +%d · 当前总残响 %d"),
			Summary.TotalResonanceGained, Summary.TotalResonanceAfter)));
	}

	if (IsValid(UnlockText))
	{
		if (Summary.NewlyUnlockedPoolIDs.Num() > 0)
		{
			FString Unlock;
			for (const FName& UnlockedID : Summary.NewlyUnlockedPoolIDs)
			{
				Unlock += Unlock.IsEmpty() ? UnlockedID.ToString() : TEXT("、") + UnlockedID.ToString();
			}
			UnlockText->SetText(FText::FromString(TEXT("解锁初始池：") + Unlock));
			UnlockText->SetVisibility(ESlateVisibility::Visible);
		}
		else
		{
			UnlockText->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	UE_LOG(LogGlyph, Log, TEXT("RunResult refreshed: Victory=%s Layer=%d/%d Gains=%d(+%d) NewUnlocks=%d Total=%d"),
		Summary.bVictory ? TEXT("true") : TEXT("false"), Summary.LayerReached, Summary.LayerCount,
		Summary.ResonanceGains.Num(), Summary.TotalResonanceGained, Summary.NewlyUnlockedPoolIDs.Num(),
		Summary.TotalResonanceAfter);
}

void UC_RunResultWidget::HandleChoice(int32 ChoiceIndex)
{
	AC_GameMode* GlyphGameMode = GetGlyphGameMode();
	if (!IsValid(GlyphGameMode))return;

	UE_LOG(LogGlyph, Log, TEXT("RunResult action: %d"), ChoiceIndex);
	if (ChoiceIndex == 0)
	{
		GlyphGameMode->ReturnToStartScreen();
	}
	else if (ChoiceIndex == 1)
	{
		GlyphGameMode->RequestRestart();
	}
}

AC_GameMode* UC_RunResultWidget::GetGlyphGameMode() const
{
	if (IsValid(GameMode))return GameMode.Get();
	return Cast<AC_GameMode>(UGameplayStatics::GetGameMode(this));
}
