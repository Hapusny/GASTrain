// 流程控制：开始界面

#include "UI/C_StartScreenWidget.h"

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

void UC_StartScreenWidget::SetGameMode(AC_GameMode* InGameMode)
{
	GameMode = InGameMode;
}

TSharedRef<SWidget> UC_StartScreenWidget::RebuildWidget()
{
	if (WidgetTree != nullptr && WidgetTree->RootWidget == nullptr)
	{
		BuildWidgetTree();
	}

	return Super::RebuildWidget();
}

void UC_StartScreenWidget::BuildWidgetTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("StartScreenRoot"));
	WidgetTree->RootWidget = Root;

	//全屏深色遮罩：挡住背后的战斗场景与点击
	UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("StartScreenBackdrop"));
	Backdrop->SetBrushColor(FLinearColor(0.01f, 0.012f, 0.02f, 0.9f));
	UCanvasPanelSlot* BackdropSlot = Root->AddChildToCanvas(Backdrop);
	BackdropSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	BackdropSlot->SetAlignment(FVector2D(0.f, 0.f));
	BackdropSlot->SetOffsets(FMargin(0.f));

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("StartScreenPanel"));
	Panel->SetBrushColor(FLinearColor(0.02f, 0.03f, 0.05f, 0.96f));
	Panel->SetPadding(FMargin(32.f, 24.f));

	UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Panel);
	PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
	PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	PanelSlot->SetAutoSize(true);

	USizeBox* PanelSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("StartScreenSize"));
	PanelSize->SetWidthOverride(560.f);
	Panel->SetContent(PanelSize);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("StartScreenColumn"));
	PanelSize->AddChild(Column);

	auto MakeLabel = [this](const FString& Text, int32 FontSize, const FLinearColor& Color, bool bBold)
	{
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>();
		Label->SetText(FText::FromString(Text));
		Label->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular")), FontSize));
		Label->SetColorAndOpacity(FSlateColor(Color));
		return Label;
	};

	TitleText = MakeLabel(TEXT("刻印回廊"), 44, FLinearColor(0.55f, 0.85f, 1.f), true);
	TitleText->SetJustification(ETextJustify::Center);
	UVerticalBoxSlot* TitleSlot = Column->AddChildToVerticalBox(TitleText);
	TitleSlot->SetHorizontalAlignment(HAlign_Center);

	SubtitleText = MakeLabel(TEXT("选择刻印 · 进入循环 · 坠落更深一层"), 14, FLinearColor(0.8f, 0.82f, 0.9f), false);
	SubtitleText->SetJustification(ETextJustify::Center);
	UVerticalBoxSlot* SubtitleSlot = Column->AddChildToVerticalBox(SubtitleText);
	SubtitleSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	SubtitleSlot->SetHorizontalAlignment(HAlign_Center);

	InfoText = MakeLabel(TEXT(""), 12, FLinearColor(0.85f, 0.9f, 0.95f), false);
	InfoText->SetAutoWrapText(true);
	UVerticalBoxSlot* InfoSlot = Column->AddChildToVerticalBox(InfoText);
	InfoSlot->SetPadding(FMargin(0.f, 18.f, 0.f, 10.f));
	InfoSlot->SetHorizontalAlignment(HAlign_Fill);

	ActionBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("StartScreenActions"));
	UVerticalBoxSlot* ActionSlot = Column->AddChildToVerticalBox(ActionBox);
	ActionSlot->SetHorizontalAlignment(HAlign_Fill);

	AddActionButton(0, TEXT("进入循环"), FLinearColor(0.14f, 0.3f, 0.46f, 1.f));
	AddActionButton(1, TEXT("残响图鉴"), FLinearColor(0.16f, 0.24f, 0.32f, 1.f));
	AddActionButton(2, TEXT("退出游戏"), FLinearColor(0.3f, 0.16f, 0.16f, 1.f));

	HintText = MakeLabel(
		TEXT("进入循环：选择初始刻印 → 5 秒装配刻印（打开刻印库时倒计时暂停）→ 小怪波 → Boss 波。\n死亡或通关后结算本轮残响收获，可回到此界面。"),
		11, FLinearColor(0.65f, 0.68f, 0.74f), false);
	HintText->SetAutoWrapText(true);
	UVerticalBoxSlot* HintSlot = Column->AddChildToVerticalBox(HintText);
	HintSlot->SetPadding(FMargin(0.f, 16.f, 0.f, 0.f));
	HintSlot->SetHorizontalAlignment(HAlign_Fill);
}

UC_GlyphChoiceButton* UC_StartScreenWidget::AddActionButton(int32 ActionIndex, const FString& Label, const FLinearColor& BackgroundColor)
{
	if (!IsValid(ActionBox))return nullptr;

	UC_GlyphChoiceButton* Button = WidgetTree->ConstructWidget<UC_GlyphChoiceButton>();
	if (!IsValid(Button))return nullptr;

	Button->ChoiceIndex = ActionIndex;
	Button->SetBackgroundColor(BackgroundColor);
	Button->OnClicked.AddDynamic(Button, &UC_GlyphChoiceButton::HandleClicked);
	Button->OnChoiceClicked.AddDynamic(this, &UC_StartScreenWidget::HandleChoice);

	UTextBlock* LabelText = WidgetTree->ConstructWidget<UTextBlock>();
	LabelText->SetText(FText::FromString(Label));
	LabelText->SetFont(FCoreStyle::GetDefaultFontStyle(FName(TEXT("Bold")), 16));
	LabelText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
	LabelText->SetJustification(ETextJustify::Center);
	Button->AddChild(LabelText);

	UVerticalBoxSlot* ButtonSlot = ActionBox->AddChildToVerticalBox(Button);
	ButtonSlot->SetPadding(FMargin(0.f, 4.f));
	ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
	return Button;
}

void UC_StartScreenWidget::RefreshDialog()
{
	if (WidgetTree == nullptr)
	{
		UE_LOG(LogGlyph, Warning, TEXT("StartScreen refresh skipped: WidgetTree is null"));
		return;
	}
	if (WidgetTree->RootWidget == nullptr)BuildWidgetTree();
	if (!IsValid(InfoText))return;

	AC_GameMode* GlyphGameMode = GetGlyphGameMode();
	if (!IsValid(GlyphGameMode))
	{
		InfoText->SetText(FText::FromString(TEXT("GameMode 不可用。")));
		return;
	}

	const TArray<FGlyphInitialPoolOption> Options = GlyphGameMode->GetInitialPoolOptions();
	const int32 UnlockedCount = Options.FilterByPredicate(
		[](const FGlyphInitialPoolOption& Option) { return Option.bUnlocked; }).Num();

	InfoText->SetText(FText::FromString(FString::Printf(
		TEXT("总残响：%d · 初始池解锁：%d/%d · 层数：%d"),
		GlyphGameMode->GetTotalResonance(), UnlockedCount, Options.Num(), GlyphGameMode->GetLayerCount())));

	UE_LOG(LogGlyph, Log, TEXT("StartScreen refreshed: TotalResonance=%d UnlockedOptions=%d/%d Layers=%d"),
		GlyphGameMode->GetTotalResonance(), UnlockedCount, Options.Num(), GlyphGameMode->GetLayerCount());
}

void UC_StartScreenWidget::HandleChoice(int32 ActionIndex)
{
	UE_LOG(LogGlyph, Log, TEXT("StartScreen action: %d"), ActionIndex);
	OnActionRequested.Broadcast(ActionIndex);
}

AC_GameMode* UC_StartScreenWidget::GetGlyphGameMode() const
{
	if (IsValid(GameMode))return GameMode.Get();
	return Cast<AC_GameMode>(UGameplayStatics::GetGameMode(this));
}
