// D2-4：开局初始池选择界面

#include "UI/C_GlyphInitialPoolWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Glyph/C_GlyphBase.h"
#include "GlyphLog.h"
#include "Kismet/GameplayStatics.h"
#include "Styling/CoreStyle.h"
#include "UI/C_GlyphAcquisitionDialogWidget.h"

namespace
{
	FString GetInitialPoolEnumShortName(const UEnum* Enum, int32 Value)
	{
		if (!IsValid(Enum))return TEXT("Unknown");

		const FString FullName = Enum->GetNameStringByValue(static_cast<int64>(Value));
		int32 SeparatorIndex = INDEX_NONE;
		return FullName.FindLastChar(TEXT(':'), SeparatorIndex) ? FullName.Mid(SeparatorIndex + 1) : FullName;
	}
}

void UC_GlyphInitialPoolWidget::SetGameMode(AC_GameMode* InGameMode)
{
	GameMode = InGameMode;
}

TSharedRef<SWidget> UC_GlyphInitialPoolWidget::RebuildWidget()
{
	if (WidgetTree != nullptr && WidgetTree->RootWidget == nullptr)
	{
		BuildWidgetTree();
	}

	return Super::RebuildWidget();
}

void UC_GlyphInitialPoolWidget::BuildWidgetTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("InitialPoolRoot"));
	WidgetTree->RootWidget = Root;

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("InitialPoolPanel"));
	Panel->SetBrushColor(FLinearColor(0.02f, 0.03f, 0.05f, 0.94f));
	Panel->SetPadding(FMargin(24.f, 18.f));

	UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Panel);
	PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
	PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	PanelSlot->SetAutoSize(true);

	USizeBox* PanelSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("InitialPoolSize"));
	PanelSize->SetWidthOverride(640.f);
	Panel->SetContent(PanelSize);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("InitialPoolColumn"));
	PanelSize->AddChild(Column);

	auto MakeLabel = [this](const FString& Text, int32 FontSize, const FLinearColor& Color, bool bBold)
	{
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>();
		Label->SetText(FText::FromString(Text));
		Label->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular")), FontSize));
		Label->SetColorAndOpacity(FSlateColor(Color));
		return Label;
	};

	TitleText = MakeLabel(TEXT("选择初始刻印"), 22, FLinearColor(0.55f, 0.85f, 1.f), true);
	TitleText->SetJustification(ETextJustify::Center);
	UVerticalBoxSlot* TitleSlot = Column->AddChildToVerticalBox(TitleText);
	TitleSlot->SetHorizontalAlignment(HAlign_Center);

	BodyText = MakeLabel(TEXT(""), 12, FLinearColor(0.92f, 0.92f, 0.96f), false);
	BodyText->SetAutoWrapText(true);
	UVerticalBoxSlot* BodySlot = Column->AddChildToVerticalBox(BodyText);
	BodySlot->SetPadding(FMargin(0.f, 10.f, 0.f, 8.f));
	BodySlot->SetHorizontalAlignment(HAlign_Fill);

	ActionBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("InitialPoolActions"));
	UVerticalBoxSlot* ActionSlot = Column->AddChildToVerticalBox(ActionBox);
	ActionSlot->SetHorizontalAlignment(HAlign_Fill);
}

void UC_GlyphInitialPoolWidget::RefreshDialog()
{
	if (WidgetTree == nullptr)
	{
		UE_LOG(LogGlyph, Warning, TEXT("Initial pool refresh skipped: WidgetTree is null"));
		return;
	}
	if (WidgetTree->RootWidget == nullptr)BuildWidgetTree();

	if (!IsValid(TitleText) || !IsValid(BodyText) || !IsValid(ActionBox))return;

	ClearActions();
	CurrentOptions.Reset();

	AC_GameMode* GlyphGameMode = GetGlyphGameMode();
	if (!IsValid(GlyphGameMode))
	{
		BodyText->SetText(FText::FromString(TEXT("GameMode 不可用。")));
		UE_LOG(LogGlyph, Warning, TEXT("Initial pool refresh skipped: GameMode is invalid"));
		return;
	}

	CurrentOptions = GlyphGameMode->GetInitialPoolOptions();
	const int32 UnlockedCount = CurrentOptions.FilterByPredicate(
		[](const FGlyphInitialPoolOption& Option) { return Option.bUnlocked; }).Num();
	const int32 DefaultCount = CurrentOptions.FilterByPredicate(
		[](const FGlyphInitialPoolOption& Option) { return Option.UnlockResonance <= 0; }).Num();

	TArray<int32> Thresholds;
	for (const FGlyphInitialPoolOption& Option : CurrentOptions)
	{
		if (Option.UnlockResonance > 0)Thresholds.AddUnique(Option.UnlockResonance);
	}
	Thresholds.Sort();

	FString UnlockText;
	for (int32 Index = 0; Index < Thresholds.Num(); ++Index)
	{
		if (Index > 0)UnlockText += TEXT("/");
		UnlockText += FString::FromInt(Thresholds[Index]);
	}
	if (UnlockText.IsEmpty())UnlockText = TEXT("无额外解锁");

	FString Body = FString::Printf(
		TEXT("总残响：%d · 可用选项：%d/%d（默认 %d 枚；其余刻印需对应残响达 %s 解锁）\n选择 1 枚作为起手；其余刻印通过击杀小怪掉落获得。\n确认后进入 %.1f 秒装配时间：按 Tab 打开刻印库放置刻印（打开刻印库时倒计时暂停）。"),
		GlyphGameMode->GetTotalResonance(), UnlockedCount, CurrentOptions.Num(), DefaultCount, *UnlockText,
		GlyphGameMode->GetInitialEquipDuration());
	if (!LastError.IsEmpty())Body += TEXT("\n") + LastError;
	BodyText->SetText(FText::FromString(Body));

	for (int32 Index = 0; Index < CurrentOptions.Num(); ++Index)
	{
		const FGlyphInitialPoolOption& Option = CurrentOptions[Index];
		AddChoiceButton(Index, DescribeOption(Option), Option.bUnlocked);
	}

	UE_LOG(LogGlyph, Log, TEXT("Initial pool dialog refreshed: Options=%d Unlocked=%d Actions=%d"),
		CurrentOptions.Num(), UnlockedCount, ActionBox->GetChildrenCount());
}

void UC_GlyphInitialPoolWidget::ClearActions()
{
	if (IsValid(ActionBox))ActionBox->ClearChildren();
}

UC_GlyphChoiceButton* UC_GlyphInitialPoolWidget::AddChoiceButton(int32 OptionIndex, const FString& Label, bool bEnabled)
{
	if (!IsValid(ActionBox))return nullptr;

	UC_GlyphChoiceButton* Button = WidgetTree->ConstructWidget<UC_GlyphChoiceButton>();
	if (!IsValid(Button))return nullptr;

	Button->ChoiceIndex = OptionIndex;
	Button->SetBackgroundColor(bEnabled
		? FLinearColor(0.14f, 0.24f, 0.32f, 1.f)
		: FLinearColor(0.1f, 0.1f, 0.12f, 1.f));
	Button->SetIsEnabled(bEnabled);
	Button->OnClicked.AddDynamic(Button, &UC_GlyphChoiceButton::HandleClicked);
	Button->OnChoiceClicked.AddDynamic(this, &UC_GlyphInitialPoolWidget::HandleChoice);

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

void UC_GlyphInitialPoolWidget::HandleChoice(int32 ChoiceIndex)
{
	LastError.Reset();

	AC_GameMode* GlyphGameMode = GetGlyphGameMode();
	if (!IsValid(GlyphGameMode) || !CurrentOptions.IsValidIndex(ChoiceIndex))
	{
		LastError = TEXT("无效的初始池选项。");
		RefreshDialog();
		return;
	}

	const FGlyphInitialPoolOption& Option = CurrentOptions[ChoiceIndex];
	if (!Option.bUnlocked)
	{
		LastError = TEXT("该选项尚未解锁。");
		RefreshDialog();
		return;
	}

	if (!GlyphGameMode->ConfirmInitialGlyph(Option.GlyphClass))
	{
		LastError = TEXT("选择失败，请重试。");
		RefreshDialog();
		return;
	}

	//成功后由 GameMode 的 OnInitialPoolResolved 驱动 UIComponent 关闭界面
	UE_LOG(LogGlyph, Log, TEXT("Initial pool choice submitted: %s"), *Option.GlyphID.ToString());
}

FString UC_GlyphInitialPoolWidget::DescribeOption(const FGlyphInitialPoolOption& Option) const
{
	const UClass* GlyphClass = Option.GlyphClass.Get();
	const UC_GlyphBase* DefaultObject = IsValid(GlyphClass)
		? GlyphClass->GetDefaultObject<UC_GlyphBase>()
		: nullptr;

	const FString ElementName = IsValid(DefaultObject)
		? GetInitialPoolEnumShortName(StaticEnum<EGlyphAttribute>(), static_cast<int32>(DefaultObject->GlyphAttribute))
		: FString(TEXT("Unknown"));

	FString Status;
	if (Option.UnlockResonance <= 0)Status = TEXT("默认");
	else if (Option.bUnlocked)Status = TEXT("已解锁");
	else Status = FString::Printf(TEXT("需自身残响 %d"), Option.UnlockResonance);

	return FString::Printf(TEXT("%s  [%s]  · %s"),
		*Option.GlyphID.ToString(), *ElementName, *Status);
}

AC_GameMode* UC_GlyphInitialPoolWidget::GetGlyphGameMode() const
{
	if (IsValid(GameMode))return GameMode.Get();
	return Cast<AC_GameMode>(UGameplayStatics::GetGameMode(this));
}
