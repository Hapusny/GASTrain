// D2-4：图鉴界面

#include "UI/C_GlyphCodexWidget.h"

#include "Algo/Sort.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Glyph/C_GlyphBase.h"
#include "Glyph/C_GlyphInventoryComponent.h"
#include "GlyphLog.h"
#include "Kismet/GameplayStatics.h"
#include "Map/C_GameMode.h"
#include "Styling/CoreStyle.h"
#include "UI/C_GlyphAcquisitionDialogWidget.h"
#include "UObject/UObjectIterator.h"

namespace
{
	FString GetCodexEnumShortName(const UEnum* Enum, int32 Value)
	{
		if (!IsValid(Enum))return TEXT("Unknown");

		const FString FullName = Enum->GetNameStringByValue(static_cast<int64>(Value));
		int32 SeparatorIndex = INDEX_NONE;
		return FullName.FindLastChar(TEXT(':'), SeparatorIndex) ? FullName.Mid(SeparatorIndex + 1) : FullName;
	}

	FLinearColor GetCodexElementColor(EGlyphAttribute Attribute)
	{
		switch (Attribute)
		{
		case EGlyphAttribute::Fire:  return FLinearColor(1.f, 0.45f, 0.3f);
		case EGlyphAttribute::Water: return FLinearColor(0.4f, 0.7f, 1.f);
		case EGlyphAttribute::Wind:  return FLinearColor(0.45f, 0.9f, 0.55f);
		case EGlyphAttribute::Soil:  return FLinearColor(0.85f, 0.7f, 0.35f);
		default:                     return FLinearColor(0.8f, 0.8f, 0.8f);
		}
	}

	//与调试命令一致的可收集刻印过滤：排除模板/默认回退
	bool IsCodexCollectibleGlyphClass(UClass* Class)
	{
		if (!IsValid(Class)
			|| Class == UC_GlyphBase::StaticClass()
			|| !Class->IsChildOf(UC_GlyphBase::StaticClass())
			|| Class->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists))
		{
			return false;
		}

		const UC_GlyphBase* DefaultObject = Class->GetDefaultObject<UC_GlyphBase>();
		if (!IsValid(DefaultObject))return false;

		const FName GlyphID = DefaultObject->GetGlyphID();
		return !GlyphID.IsNone()
			&& GlyphID != FName(TEXT("Base"))
			&& DefaultObject->GlyphAttribute != EGlyphAttribute::None;
	}
}

void UC_GlyphCodexWidget::SetGameMode(AC_GameMode* InGameMode)
{
	GameMode = InGameMode;
}

void UC_GlyphCodexWidget::SetInventory(UC_GlyphInventoryComponent* InInventory)
{
	Inventory = InInventory;
}

TSharedRef<SWidget> UC_GlyphCodexWidget::RebuildWidget()
{
	if (WidgetTree != nullptr && WidgetTree->RootWidget == nullptr)
	{
		BuildWidgetTree();
	}

	return Super::RebuildWidget();
}

void UC_GlyphCodexWidget::BuildWidgetTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("CodexRoot"));
	WidgetTree->RootWidget = Root;

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("CodexPanel"));
	Panel->SetBrushColor(FLinearColor(0.02f, 0.02f, 0.04f, 0.95f));
	Panel->SetPadding(FMargin(24.f, 18.f));

	UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Panel);
	PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
	PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	PanelSlot->SetAutoSize(true);

	USizeBox* PanelSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("CodexSize"));
	PanelSize->SetWidthOverride(760.f);
	Panel->SetContent(PanelSize);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("CodexColumn"));
	PanelSize->AddChild(Column);

	auto MakeLabel = [this](const FString& Text, int32 FontSize, const FLinearColor& Color, bool bBold)
	{
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>();
		Label->SetText(FText::FromString(Text));
		Label->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular")), FontSize));
		Label->SetColorAndOpacity(FSlateColor(Color));
		return Label;
	};

	TitleText = MakeLabel(TEXT("刻印图鉴"), 22, FLinearColor(0.55f, 0.85f, 1.f), true);
	TitleText->SetJustification(ETextJustify::Center);
	UVerticalBoxSlot* TitleSlot = Column->AddChildToVerticalBox(TitleText);
	TitleSlot->SetHorizontalAlignment(HAlign_Center);

	SummaryText = MakeLabel(TEXT(""), 12, FLinearColor(0.85f, 0.85f, 0.9f), false);
	SummaryText->SetAutoWrapText(true);
	UVerticalBoxSlot* SummarySlot = Column->AddChildToVerticalBox(SummaryText);
	SummarySlot->SetPadding(FMargin(0.f, 10.f, 0.f, 8.f));
	SummarySlot->SetHorizontalAlignment(HAlign_Fill);

	ListBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("CodexList"));
	UVerticalBoxSlot* ListSlot = Column->AddChildToVerticalBox(ListBox);
	ListSlot->SetHorizontalAlignment(HAlign_Fill);

	ActionBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("CodexActions"));
	UVerticalBoxSlot* ActionSlot = Column->AddChildToVerticalBox(ActionBox);
	ActionSlot->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
	ActionSlot->SetHorizontalAlignment(HAlign_Fill);

	UC_GlyphChoiceButton* CloseButton = WidgetTree->ConstructWidget<UC_GlyphChoiceButton>();
	if (IsValid(CloseButton))
	{
		CloseButton->ChoiceIndex = 0;
		CloseButton->SetBackgroundColor(FLinearColor(0.18f, 0.16f, 0.28f, 1.f));
		CloseButton->OnClicked.AddDynamic(CloseButton, &UC_GlyphChoiceButton::HandleClicked);
		CloseButton->OnChoiceClicked.AddDynamic(this, &UC_GlyphCodexWidget::HandleChoice);

		UTextBlock* CloseLabel = WidgetTree->ConstructWidget<UTextBlock>();
		CloseLabel->SetText(FText::FromString(TEXT("关闭")));
		CloseLabel->SetFont(FCoreStyle::GetDefaultFontStyle(FName(TEXT("Regular")), 12));
		CloseLabel->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		CloseButton->AddChild(CloseLabel);

		UVerticalBoxSlot* ButtonSlot = ActionBox->AddChildToVerticalBox(CloseButton);
		ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
	}
}

void UC_GlyphCodexWidget::RefreshDialog()
{
	if (WidgetTree == nullptr)
	{
		UE_LOG(LogGlyph, Warning, TEXT("Codex refresh skipped: WidgetTree is null"));
		return;
	}
	if (WidgetTree->RootWidget == nullptr)BuildWidgetTree();

	if (!IsValid(TitleText) || !IsValid(SummaryText) || !IsValid(ListBox))return;

	ClearList();

	AC_GameMode* GlyphGameMode = GetGlyphGameMode();
	TArray<UClass*> Classes;
	CollectGlyphClasses(Classes);

	TArray<FGlyphInitialPoolOption> PoolOptions;
	if (IsValid(GlyphGameMode))PoolOptions = GlyphGameMode->GetInitialPoolOptions();

	const int32 TotalResonance = IsValid(GlyphGameMode) ? GlyphGameMode->GetTotalResonance() : 0;
	int32 SeenCount = 0;
	int32 OwnedCount = 0;
	int32 UnlockedOptions = 0;
	for (const FGlyphInitialPoolOption& Option : PoolOptions)
	{
		if (Option.bUnlocked)++UnlockedOptions;
	}

	for (UClass* GlyphClass : Classes)
	{
		const UC_GlyphBase* DefaultObject = GlyphClass->GetDefaultObject<UC_GlyphBase>();
		if (!IsValid(DefaultObject))continue;

		const FName GlyphID = DefaultObject->GetGlyphID();
		const int32 Resonance = IsValid(GlyphGameMode) ? GlyphGameMode->GetResonanceCount(GlyphID) : 0;
		const bool bOwned = IsGlyphOwned(GlyphID);
		const bool bSeen = bOwned || Resonance > 0;
		if (bSeen)++SeenCount;
		if (bOwned)++OwnedCount;

		FString PoolStatus;
		if (const FGlyphInitialPoolOption* Option = PoolOptions.FindByPredicate(
			[GlyphID](const FGlyphInitialPoolOption& Entry) { return Entry.GlyphID == GlyphID; }))
		{
			if (Option->UnlockResonance <= 0)PoolStatus = TEXT(" · 初始池：默认");
			else if (Option->bUnlocked)PoolStatus = TEXT(" · 初始池：已解锁");
			else PoolStatus = FString::Printf(TEXT(" · 初始池：需总残响 %d"), Option->UnlockResonance);
		}

		const FString Line = FString::Printf(TEXT("%s   [%s]   残响 x%d   %s%s"),
			*GlyphID.ToString(),
			*GetCodexEnumShortName(StaticEnum<EGlyphAttribute>(), static_cast<int32>(DefaultObject->GlyphAttribute)),
			Resonance,
			bSeen ? TEXT("已见") : TEXT("未见"),
			*PoolStatus);

		const FLinearColor Color = bSeen
			? GetCodexElementColor(DefaultObject->GlyphAttribute)
			: FLinearColor(0.45f, 0.45f, 0.5f);
		AddRow(Line, Color);
	}

	SummaryText->SetText(FText::FromString(FString::Printf(
		TEXT("总残响：%d · 已见：%d/%d · 当前持有：%d · 初始池解锁：%d/%d\n“已见”按当前持有或累计残响 > 0 判定（不写入存档）。"),
		TotalResonance, SeenCount, Classes.Num(), OwnedCount, UnlockedOptions, PoolOptions.Num())));

	UE_LOG(LogGlyph, Log, TEXT("Codex dialog refreshed: Glyphs=%d Seen=%d Owned=%d TotalResonance=%d UnlockedOptions=%d/%d"),
		Classes.Num(), SeenCount, OwnedCount, TotalResonance, UnlockedOptions, PoolOptions.Num());
}

void UC_GlyphCodexWidget::ClearList()
{
	if (IsValid(ListBox))ListBox->ClearChildren();
}

void UC_GlyphCodexWidget::AddRow(const FString& Text, const FLinearColor& Color)
{
	if (!IsValid(ListBox))return;

	UTextBlock* Row = WidgetTree->ConstructWidget<UTextBlock>();
	Row->SetText(FText::FromString(Text));
	Row->SetFont(FCoreStyle::GetDefaultFontStyle(FName(TEXT("Regular")), 12));
	Row->SetColorAndOpacity(FSlateColor(Color));

	UVerticalBoxSlot* RowSlot = ListBox->AddChildToVerticalBox(Row);
	RowSlot->SetPadding(FMargin(0.f, 2.f));
	RowSlot->SetHorizontalAlignment(HAlign_Fill);
}

void UC_GlyphCodexWidget::HandleClose()
{
	OnCloseRequested.Broadcast();
}

void UC_GlyphCodexWidget::HandleChoice(int32 ChoiceIndex)
{
	HandleClose();
}

AC_GameMode* UC_GlyphCodexWidget::GetGlyphGameMode() const
{
	if (IsValid(GameMode))return GameMode.Get();
	return Cast<AC_GameMode>(UGameplayStatics::GetGameMode(this));
}

void UC_GlyphCodexWidget::CollectGlyphClasses(TArray<UClass*>& OutClasses) const
{
	OutClasses.Reset();
	for (TObjectIterator<UClass> It; It; ++It)
	{
		if (IsCodexCollectibleGlyphClass(*It))OutClasses.Add(*It);
	}

	Algo::SortBy(OutClasses, [](UClass* GlyphClass)
	{
		const UC_GlyphBase* DefaultObject = IsValid(GlyphClass)
			? GlyphClass->GetDefaultObject<UC_GlyphBase>()
			: nullptr;
		return IsValid(DefaultObject) ? DefaultObject->GetGlyphID().ToString() : FString();
	});
}

bool UC_GlyphCodexWidget::IsGlyphOwned(FName GlyphID) const
{
	if (!IsValid(Inventory))return false;

	for (int32 Index = 0; Index < Inventory->GetGlyphCount(); ++Index)
	{
		const UC_GlyphBase* Glyph = Inventory->GetGlyph(Index);
		if (IsValid(Glyph) && Glyph->GetGlyphID() == GlyphID)return true;
	}
	return false;
}
