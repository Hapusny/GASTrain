// D2-5：预设/瞬切面板

#include "UI/C_GlyphPresetWidget.h"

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
#include "TimerManager.h"
#include "UI/C_GlyphAcquisitionDialogWidget.h"

void UC_GlyphPresetWidget::SetInventory(UC_GlyphInventoryComponent* InInventory)
{
	if (Inventory.Get() != InInventory && IsValid(Inventory))
	{
		Inventory->OnGlyphPresetChanged.RemoveDynamic(this, &ThisClass::HandlePresetChanged);
	}

	Inventory = InInventory;

	if (IsValid(Inventory))
	{
		Inventory->OnGlyphPresetChanged.AddUniqueDynamic(this, &ThisClass::HandlePresetChanged);
	}
}

TSharedRef<SWidget> UC_GlyphPresetWidget::RebuildWidget()
{
	if (WidgetTree != nullptr && WidgetTree->RootWidget == nullptr)
	{
		BuildWidgetTree();
	}

	return Super::RebuildWidget();
}

void UC_GlyphPresetWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (IsValid(Inventory))
	{
		Inventory->OnGlyphPresetChanged.AddUniqueDynamic(this, &ThisClass::HandlePresetChanged);
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(RefreshTimer,
			FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				Refresh();
			}), 0.1f, true);
	}

	UE_LOG(LogGlyph, Log, TEXT("Preset panel constructed: HasPreset=%s Cooldown=%.1fs"),
		IsValid(Inventory) && Inventory->HasSavedPreset() ? TEXT("true") : TEXT("false"),
		IsValid(Inventory) ? Inventory->GetPresetCooldownRemaining() : 0.f);
}

void UC_GlyphPresetWidget::NativeDestruct()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RefreshTimer);
	}

	if (IsValid(Inventory))
	{
		Inventory->OnGlyphPresetChanged.RemoveDynamic(this, &ThisClass::HandlePresetChanged);
	}

	Super::NativeDestruct();
}

void UC_GlyphPresetWidget::BuildWidgetTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("PresetRoot"));
	WidgetTree->RootWidget = Root;

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PresetPanel"));
	Panel->SetBrushColor(FLinearColor(0.02f, 0.02f, 0.04f, 0.9f));
	Panel->SetPadding(FMargin(14.f, 10.f));

	UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Panel);
	PanelSlot->SetAnchors(FAnchors(1.f, 0.f, 1.f, 0.f));
	PanelSlot->SetAlignment(FVector2D(1.f, 0.f));
	PanelSlot->SetPosition(FVector2D(-24.f, 24.f));
	PanelSlot->SetAutoSize(true);

	USizeBox* PanelSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PresetSize"));
	PanelSize->SetWidthOverride(420.f);
	Panel->SetContent(PanelSize);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PresetColumn"));
	PanelSize->AddChild(Column);

	auto MakeLabel = [this](const FString& Text, int32 FontSize, const FLinearColor& Color, bool bBold)
	{
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>();
		Label->SetText(FText::FromString(Text));
		Label->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular")), FontSize));
		Label->SetColorAndOpacity(FSlateColor(Color));
		return Label;
	};

	UTextBlock* TitleText = MakeLabel(TEXT("刻印预设（1 套）"), 16, FLinearColor(0.55f, 0.85f, 1.f), true);
	UVerticalBoxSlot* TitleSlot = Column->AddChildToVerticalBox(TitleText);
	TitleSlot->SetHorizontalAlignment(HAlign_Center);

	StatusText = MakeLabel(TEXT(""), 11, FLinearColor(0.9f, 0.9f, 0.94f), false);
	StatusText->SetAutoWrapText(true);
	UVerticalBoxSlot* StatusSlot = Column->AddChildToVerticalBox(StatusText);
	StatusSlot->SetPadding(FMargin(0.f, 8.f, 0.f, 6.f));
	StatusSlot->SetHorizontalAlignment(HAlign_Fill);

	ActionBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PresetActions"));
	UVerticalBoxSlot* ActionSlot = Column->AddChildToVerticalBox(ActionBox);
	ActionSlot->SetHorizontalAlignment(HAlign_Fill);

	SaveButton = AddChoiceButton(0, TEXT("保存当前配置"));
	ApplyButton = AddChoiceButton(1, TEXT("应用预设（瞬切）"));
}

UC_GlyphChoiceButton* UC_GlyphPresetWidget::AddChoiceButton(int32 ChoiceIndex, const FString& Label)
{
	if (!IsValid(ActionBox))return nullptr;

	UC_GlyphChoiceButton* Button = WidgetTree->ConstructWidget<UC_GlyphChoiceButton>();
	if (!IsValid(Button))return nullptr;

	Button->ChoiceIndex = ChoiceIndex;
	Button->SetBackgroundColor(FLinearColor(0.14f, 0.24f, 0.32f, 1.f));
	Button->OnClicked.AddDynamic(Button, &UC_GlyphChoiceButton::HandleClicked);
	Button->OnChoiceClicked.AddDynamic(this, &UC_GlyphPresetWidget::HandleChoice);

	UTextBlock* LabelText = WidgetTree->ConstructWidget<UTextBlock>();
	LabelText->SetText(FText::FromString(Label));
	LabelText->SetFont(FCoreStyle::GetDefaultFontStyle(FName(TEXT("Regular")), 12));
	LabelText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
	Button->AddChild(LabelText);

	UVerticalBoxSlot* ButtonSlot = ActionBox->AddChildToVerticalBox(Button);
	ButtonSlot->SetPadding(FMargin(0.f, 3.f));
	ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
	return Button;
}

void UC_GlyphPresetWidget::Refresh()
{
	if (!IsValid(StatusText))
	{
		UE_LOG(LogGlyph, Verbose, TEXT("Preset panel refresh skipped: widget tree is not built"));
		return;
	}

	if (!IsValid(Inventory))
	{
		StatusText->SetText(FText::FromString(TEXT("刻印库不可用。")));
		if (IsValid(SaveButton))SaveButton->SetIsEnabled(false);
		if (IsValid(ApplyButton))ApplyButton->SetIsEnabled(false);
		return;
	}

	const bool bSaved = Inventory->HasSavedPreset();
	const float CooldownRemaining = Inventory->GetPresetCooldownRemaining();

	const bool bPaused = UGameplayStatics::IsGamePaused(this);
	const AC_GameMode* GameMode = Cast<AC_GameMode>(UGameplayStatics::GetGameMode(this));
	const bool bNonCombatPhase = IsValid(GameMode)
		&& (GameMode->GetCurrentPhase() == EGamePhase::StartScreen
			|| GameMode->GetCurrentPhase() == EGamePhase::PlayerDeath
			|| GameMode->GetCurrentPhase() == EGamePhase::Victory);
	const bool bBlocked = bPaused || bNonCombatPhase;

	FString ApplyReason;
	const bool bCanApply = !bBlocked && Inventory->CanApplyPreset(ApplyReason);

	FString Status = FString::Printf(TEXT("预设：%s"), bSaved ? TEXT("已保存") : TEXT("未保存"));
	Status += FString::Printf(TEXT("\n攻击：%s / %s"),
		*DescribePresetSlot(EGlyphType::AttackBase), *DescribePresetSlot(EGlyphType::AttackVariant));
	Status += FString::Printf(TEXT("\n技能：%s / %s"),
		*DescribePresetSlot(EGlyphType::SkillBase), *DescribePresetSlot(EGlyphType::SkillVariant));
	Status += FString::Printf(TEXT("\n位移：%s / %s"),
		*DescribePresetSlot(EGlyphType::MoveBase), *DescribePresetSlot(EGlyphType::MoveVariant));

	if (!bSaved)
	{
		Status += TEXT("\n先保存当前 6 个槽位。");
	}
	else if (CooldownRemaining > 0.f)
	{
		Status += FString::Printf(TEXT("\n瞬切冷却：%.1f 秒"), CooldownRemaining);
	}
	else
	{
		Status += TEXT("\n瞬切可用（5 秒冷却，不暂停战斗）。");
	}

	if (bBlocked)
	{
		Status += TEXT("\n弹窗/非战斗阶段不可切换。");
	}
	else if (bSaved && CooldownRemaining <= 0.f && !bCanApply && !ApplyReason.IsEmpty())
	{
		Status += TEXT("\n") + ApplyReason;
	}

	if (!Message.IsEmpty())Status += TEXT("\n") + Message;

	StatusText->SetText(FText::FromString(Status));
	if (IsValid(SaveButton))SaveButton->SetIsEnabled(!bBlocked);
	if (IsValid(ApplyButton))ApplyButton->SetIsEnabled(bCanApply);
}

void UC_GlyphPresetWidget::HandleChoice(int32 ChoiceIndex)
{
	if (!IsValid(Inventory))return;

	if (UGameplayStatics::IsGamePaused(this))
	{
		Message = TEXT("暂停中不可操作。");
		Refresh();
		return;
	}

	if (ChoiceIndex == 0)
	{
		Inventory->SavePreset();
		Message = TEXT("预设已保存（当前 6 槽）。");
	}
	else if (ChoiceIndex == 1)
	{
		FString Reason;
		if (Inventory->ApplyPreset(Reason))
		{
			Message = TEXT("预设已应用。");
		}
		else
		{
			Message = Reason;
		}
	}

	Refresh();
}

void UC_GlyphPresetWidget::HandlePresetChanged()
{
	Refresh();
}

FString UC_GlyphPresetWidget::DescribePresetSlot(EGlyphType Type) const
{
	if (!IsValid(Inventory))return TEXT("—");

	const UC_GlyphBase* Glyph = Inventory->GetPresetSlotContent(Type);
	return IsValid(Glyph) ? Glyph->GetGlyphID().ToString() : FString(TEXT("—"));
}
