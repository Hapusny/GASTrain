// 测试关卡：底部 6 格刻印编辑条（纯 C++ 控件树；Tab 进出编辑模式）

#include "UI/C_TestRangeWidget.h"

#include "Algo/Sort.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Enemy/C_SmallMobCharacter.h"
#include "Glyph/C_GlyphInventoryComponent.h"
#include "Glyph/VFX/GreyVfx.h"
#include "GlyphLog.h"
#include "Kismet/GameplayStatics.h"
#include "Styling/CoreStyle.h"
#include "Test/C_TargetDummy.h"
#include "Test/C_TestRangeGameMode.h"
#include "UObject/UObjectIterator.h"

namespace
{
	//布局常量
	constexpr float CellWidth = 118.f;
	constexpr float CellHeight = 56.f;
	constexpr float PopupWidth = 260.f;
	constexpr float PopupListHeight = 360.f;
	constexpr float PopupListPageHeight = 430.f;  //列表页估算高度（只用于定位）
	constexpr float PopupLevelPageHeight = 230.f; //等级页估算高度（只用于定位）

	//颜色
	const FLinearColor CellEmptyColor(0.07f, 0.07f, 0.09f, 0.92f);
	const FLinearColor CellTextDimColor(0.62f, 0.62f, 0.68f, 1.f);
	const FLinearColor CellTextColor(0.96f, 0.96f, 1.f, 1.f);
	const FLinearColor ChoiceButtonColor(0.14f, 0.2f, 0.28f, 1.f);
	const FLinearColor DisabledButtonColor(0.1f, 0.1f, 0.12f, 1.f);
	const FLinearColor PlainButtonColor(0.16f, 0.16f, 0.22f, 1.f);
	const FLinearColor ClearButtonColor(0.3f, 0.12f, 0.12f, 1.f);
	const FLinearColor ToolButtonColor(0.16f, 0.2f, 0.24f, 1.f);
	const FLinearColor NoCdOnColor(0.12f, 0.36f, 0.22f, 1.f);

	//按元素色生成暗色底：Strength 越大元素色越明显
	FLinearColor MakeElementTint(const FLinearColor& ElementColor, float Strength)
	{
		return FLinearColor(
			0.10f + ElementColor.R * Strength,
			0.10f + ElementColor.G * Strength,
			0.10f + ElementColor.B * Strength,
			0.95f);
	}

	//与图鉴 / 调试命令一致的可收集刻印过滤：排除模板 / 默认回退，只取叶子类
	bool IsGlyphClassCandidate(const UClass* Class)
	{
		return IsValid(Class)
			&& Class != UC_GlyphBase::StaticClass()
			&& Class->IsChildOf(UC_GlyphBase::StaticClass())
			&& !Class->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists);
	}

	bool HasLoadedGlyphSubclass(const UClass* Class)
	{
		for (TObjectIterator<UClass> It; It; ++It)
		{
			UClass* Candidate = *It;
			if (Candidate == Class || !Candidate->IsChildOf(Class))continue;
			if (IsGlyphClassCandidate(Candidate))return true;
		}
		return false;
	}

	bool IsCollectibleGlyphClass(UClass* Class)
	{
		if (!IsGlyphClassCandidate(Class))return false;
		if (HasLoadedGlyphSubclass(Class))return false;

		const UC_GlyphBase* DefaultObject = Class->GetDefaultObject<UC_GlyphBase>();
		if (!IsValid(DefaultObject))return false;

		const FName GlyphID = DefaultObject->GetGlyphID();
		return !GlyphID.IsNone()
			&& GlyphID != FName(TEXT("Base"))
			&& DefaultObject->GlyphAttribute != EGlyphAttribute::None;
	}
}

//---- 测试关卡按钮 ----

UC_TestRangeButton::UC_TestRangeButton()
{
	//不可被键盘聚焦：避免点击后 Tab 被 Slate 焦点导航吃掉（Tab 要回传给 IA_Menu 切换编辑模式）
	InitIsFocusable(false);
}

void UC_TestRangeButton::HandleClicked()
{
	OnChoiceClicked.Broadcast(ChoiceIndex);
}

//---- 编辑条 ----

void UC_TestRangeWidget::Init(UC_GlyphInventoryComponent* InInventory)
{
	Inventory = InInventory;
	if (IsValid(Inventory))
	{
		Inventory->OnGlyphTypeChange.AddUniqueDynamic(this, &ThisClass::HandleGlyphTypeChanged);
		Inventory->OnGlyphInventoryChange.AddUniqueDynamic(this, &ThisClass::HandleInventoryChanged);
	}

	if (WidgetTree != nullptr && WidgetTree->RootWidget == nullptr)
	{
		BuildWidgetTree();
	}
	RefreshCells();
}

TSharedRef<SWidget> UC_TestRangeWidget::RebuildWidget()
{
	if (WidgetTree != nullptr && WidgetTree->RootWidget == nullptr)
	{
		BuildWidgetTree();
	}

	return Super::RebuildWidget();
}

void UC_TestRangeWidget::NativeConstruct()
{
	Super::NativeConstruct();

	//根容器自身不拦截点击（空白区域点击穿透），子按钮仍可点
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (IsValid(EditHintText))EditHintText->SetVisibility(bEditMode ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (IsValid(PopupCatcher))PopupCatcher->SetVisibility(ESlateVisibility::Collapsed);
	if (IsValid(PopupBorder))PopupBorder->SetVisibility(ESlateVisibility::Collapsed);
	RefreshCells();
}

void UC_TestRangeWidget::BuildWidgetTree()
{
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("TestRangeRoot"));
	WidgetTree->RootWidget = RootCanvas;

	CellButtons.SetNumZeroed(7);
	CellNameTexts.SetNumZeroed(7);
	CellLevelTexts.SetNumZeroed(7);

	//---- 弹窗点击捕获层（全屏；弹窗打开时才可见；先加 → 位于底部条与弹窗之下）----
	PopupCatcher = WidgetTree->ConstructWidget<UC_TestRangeButton>(UC_TestRangeButton::StaticClass(), TEXT("TestRangePopupCatcher"));
	if (IsValid(PopupCatcher))
	{
		PopupCatcher->SetBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.25f));
		PopupCatcher->OnClicked.AddDynamic(this, &UC_TestRangeWidget::HandlePopupCatcherClicked);
		PopupCatcher->SetVisibility(ESlateVisibility::Collapsed);
		UCanvasPanelSlot* CatcherSlot = RootCanvas->AddChildToCanvas(PopupCatcher);
		CatcherSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		CatcherSlot->SetOffsets(FMargin(0.f));
		CatcherSlot->SetZOrder(0);
	}

	//---- 底部编辑条：提示行 + 3 组（普攻 / 技能 / 位移）× 2 格（本位 / 变位）----
	UVerticalBox* Bar = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TestRangeBar"));

	EditHintText = MakeLabel(TEXT("编辑模式：点击格子设置刻印（Tab 退出）"), 13, FLinearColor(1.f, 0.9f, 0.45f, 1.f), true);
	EditHintText->SetJustification(ETextJustify::Center);
	EditHintText->SetVisibility(ESlateVisibility::Collapsed);
	UVerticalBoxSlot* HintSlot = Bar->AddChildToVerticalBox(EditHintText);
	HintSlot->SetHorizontalAlignment(HAlign_Center);
	HintSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));

	UHorizontalBox* GroupsRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("TestRangeGroups"));
	UVerticalBoxSlot* GroupsSlot = Bar->AddChildToVerticalBox(GroupsRow);
	GroupsSlot->SetHorizontalAlignment(HAlign_Center);

	//---- 测试工具列（编辑模式下可点）：生成靶子 / 无CD 开关 ----
	{
		UVerticalBox* ToolColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UTextBlock* ToolTitle = MakeLabel(TEXT("测试工具"), 12, FLinearColor(0.85f, 0.9f, 1.f, 1.f), true);
		ToolTitle->SetJustification(ETextJustify::Center);
		UVerticalBoxSlot* ToolTitleSlot = ToolColumn->AddChildToVerticalBox(ToolTitle);
		ToolTitleSlot->SetHorizontalAlignment(HAlign_Center);
		ToolTitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 3.f));

		SpawnDummyButton = MakePlainButton(TEXT("生成靶子"), ToolButtonColor);
		if (IsValid(SpawnDummyButton))
		{
			SpawnDummyButton->OnClicked.AddDynamic(this, &UC_TestRangeWidget::HandleSpawnDummyClicked);
			SpawnDummyText = Cast<UTextBlock>(SpawnDummyButton->GetContent());
			UVerticalBoxSlot* ButtonSlot = ToolColumn->AddChildToVerticalBox(SpawnDummyButton);
			ButtonSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
			ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
		}

		NoCdButton = MakePlainButton(TEXT("无CD：关"), ToolButtonColor);
		if (IsValid(NoCdButton))
		{
			NoCdButton->OnClicked.AddDynamic(this, &UC_TestRangeWidget::HandleToggleNoCdClicked);
			NoCdText = Cast<UTextBlock>(NoCdButton->GetContent());
			UVerticalBoxSlot* ButtonSlot = ToolColumn->AddChildToVerticalBox(NoCdButton);
			ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
		}

		//敌人开发：生成指定类型小怪（4 种；Boss 不提供）——编辑模式下可点，点一次生成一只
		UTextBlock* MobTitle = MakeLabel(TEXT("生成怪物"), 11, FLinearColor(0.85f, 0.9f, 1.f, 1.f), true);
		MobTitle->SetJustification(ETextJustify::Center);
		UVerticalBoxSlot* MobTitleSlot = ToolColumn->AddChildToVerticalBox(MobTitle);
		MobTitleSlot->SetHorizontalAlignment(HAlign_Center);
		MobTitleSlot->SetPadding(FMargin(0.f, 4.f, 0.f, 2.f));

		UHorizontalBox* MobRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		struct FMobButtonDef { const TCHAR* Label; ESmallMobAttackMode Mode; };
		const FMobButtonDef MobButtonDefs[] = {
			{ TEXT("近战"), ESmallMobAttackMode::Melee },
			{ TEXT("远程"), ESmallMobAttackMode::Ranged },
			{ TEXT("冲锋"), ESmallMobAttackMode::Charger },
			{ TEXT("自爆"), ESmallMobAttackMode::Bomber },
		};
		for (const FMobButtonDef& Def : MobButtonDefs)
		{
			UC_TestRangeButton* MobButton = MakePlainButton(Def.Label, ToolButtonColor);
			if (!IsValid(MobButton))continue;
			MobButton->ChoiceIndex = static_cast<int32>(Def.Mode);
			MobButton->OnClicked.AddDynamic(MobButton, &UC_TestRangeButton::HandleClicked);
			MobButton->OnChoiceClicked.AddDynamic(this, &UC_TestRangeWidget::HandleSpawnMobClicked);
			UHorizontalBoxSlot* MobButtonSlot = MobRow->AddChildToHorizontalBox(MobButton);
			MobButtonSlot->SetPadding(FMargin(2.f, 0.f));
			SpawnMobButtons.Add(MobButton);
		}
		UVerticalBoxSlot* MobRowSlot = ToolColumn->AddChildToVerticalBox(MobRow);
		MobRowSlot->SetHorizontalAlignment(HAlign_Center);

		UHorizontalBoxSlot* ToolSlot = GroupsRow->AddChildToHorizontalBox(ToolColumn);
		ToolSlot->SetPadding(FMargin(14.f, 0.f, 14.f, 0.f));
		ToolSlot->SetVerticalAlignment(VAlign_Bottom);
	}

	struct FSlotGroupDef { const TCHAR* Title; EGlyphType Base; EGlyphType Variant; };
	const FSlotGroupDef GroupDefs[] = {
		{ TEXT("普攻"), EGlyphType::AttackBase, EGlyphType::AttackVariant },
		{ TEXT("技能"), EGlyphType::SkillBase, EGlyphType::SkillVariant },
		{ TEXT("位移"), EGlyphType::MoveBase, EGlyphType::MoveVariant },
	};
	for (const FSlotGroupDef& GroupDef : GroupDefs)
	{
		UVerticalBox* GroupColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UTextBlock* GroupTitle = MakeLabel(GroupDef.Title, 12, FLinearColor(0.85f, 0.9f, 1.f, 1.f), true);
		GroupTitle->SetJustification(ETextJustify::Center);
		UVerticalBoxSlot* GroupTitleSlot = GroupColumn->AddChildToVerticalBox(GroupTitle);
		GroupTitleSlot->SetHorizontalAlignment(HAlign_Center);
		GroupTitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 3.f));

		UHorizontalBox* CellRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		AddCell(CellRow, GroupDef.Base, TEXT("本位"));
		AddCell(CellRow, GroupDef.Variant, TEXT("变位"));
		UVerticalBoxSlot* RowSlot = GroupColumn->AddChildToVerticalBox(CellRow);
		RowSlot->SetHorizontalAlignment(HAlign_Center);

		UHorizontalBoxSlot* GroupSlot = GroupsRow->AddChildToHorizontalBox(GroupColumn);
		GroupSlot->SetPadding(FMargin(14.f, 0.f, 14.f, 0.f));
		GroupSlot->SetVerticalAlignment(VAlign_Bottom);
	}

	UCanvasPanelSlot* BarSlot = RootCanvas->AddChildToCanvas(Bar);
	BarSlot->SetAnchors(FAnchors(0.5f, 1.f, 0.5f, 1.f));
	BarSlot->SetAlignment(FVector2D(0.5f, 1.f));
	BarSlot->SetPosition(FVector2D(0.f, -14.f));
	BarSlot->SetAutoSize(true);
	BarSlot->SetZOrder(1);

	//---- 弹窗（刻印列表 / 等级选择）----
	PopupBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TestRangePopup"));
	PopupBorder->SetBrushColor(FLinearColor(0.03f, 0.03f, 0.05f, 0.96f));
	PopupBorder->SetPadding(FMargin(12.f, 10.f));
	PopupBorder->SetVisibility(ESlateVisibility::Collapsed);
	{
		UCanvasPanelSlot* PopupSlot = RootCanvas->AddChildToCanvas(PopupBorder);
		PopupSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
		PopupSlot->SetAutoSize(true);
		PopupSlot->SetZOrder(2);
	}

	USizeBox* PopupSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	PopupSize->SetWidthOverride(PopupWidth);
	PopupBorder->SetContent(PopupSize);

	UVerticalBox* PopupColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TestRangePopupColumn"));
	PopupSize->AddChild(PopupColumn);

	PopupTitle = MakeLabel(TEXT("选择刻印"), 14, FLinearColor(0.55f, 0.85f, 1.f, 1.f), true);
	PopupTitle->SetJustification(ETextJustify::Center);
	UVerticalBoxSlot* PopupTitleSlot = PopupColumn->AddChildToVerticalBox(PopupTitle);
	PopupTitleSlot->SetHorizontalAlignment(HAlign_Center);
	PopupTitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));

	PopupListSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	PopupListSize->SetHeightOverride(PopupListHeight);
	PopupGlyphList = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("TestRangeGlyphList"));
	PopupListSize->AddChild(PopupGlyphList);
	UVerticalBoxSlot* ListSlot = PopupColumn->AddChildToVerticalBox(PopupListSize);
	ListSlot->SetHorizontalAlignment(HAlign_Fill);

	PopupLevelBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TestRangeLevelBox"));
	PopupLevelBox->SetVisibility(ESlateVisibility::Collapsed);
	UVerticalBoxSlot* LevelSlot = PopupColumn->AddChildToVerticalBox(PopupLevelBox);
	LevelSlot->SetHorizontalAlignment(HAlign_Fill);
}

UTextBlock* UC_TestRangeWidget::MakeLabel(const FString& Text, int32 FontSize, const FLinearColor& Color, bool bBold)
{
	UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>();
	Label->SetText(FText::FromString(Text));
	Label->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular")), FontSize));
	Label->SetColorAndOpacity(FSlateColor(Color));
	return Label;
}

UC_TestRangeButton* UC_TestRangeWidget::MakeChoiceButton(const FString& Label, const FLinearColor& Background, bool bEnabled)
{
	UC_TestRangeButton* Button = WidgetTree->ConstructWidget<UC_TestRangeButton>();
	if (!IsValid(Button))return nullptr;

	Button->SetBackgroundColor(Background);
	Button->SetIsEnabled(bEnabled);
	Button->OnClicked.AddDynamic(Button, &UC_TestRangeButton::HandleClicked);

	UTextBlock* LabelText = MakeLabel(Label, 12, bEnabled ? FLinearColor::White : FLinearColor(0.5f, 0.5f, 0.5f, 1.f));
	LabelText->SetJustification(ETextJustify::Center);
	Button->AddChild(LabelText);
	return Button;
}

UC_TestRangeButton* UC_TestRangeWidget::MakePlainButton(const FString& Label, const FLinearColor& Background)
{
	UC_TestRangeButton* Button = WidgetTree->ConstructWidget<UC_TestRangeButton>();
	if (!IsValid(Button))return nullptr;

	Button->SetBackgroundColor(Background);
	UTextBlock* LabelText = MakeLabel(Label, 12, FLinearColor::White);
	LabelText->SetJustification(ETextJustify::Center);
	Button->AddChild(LabelText);
	return Button;
}

void UC_TestRangeWidget::AddCell(UHorizontalBox* CellRow, EGlyphType SlotType, const FString& PositionLabel)
{
	if (!IsValid(CellRow))return;

	UC_TestRangeButton* Cell = WidgetTree->ConstructWidget<UC_TestRangeButton>();
	if (!IsValid(Cell))return;
	Cell->ChoiceIndex = static_cast<int32>(SlotType);
	Cell->SetBackgroundColor(CellEmptyColor);
	Cell->OnClicked.AddDynamic(Cell, &UC_TestRangeButton::HandleClicked);
	Cell->OnChoiceClicked.AddDynamic(this, &UC_TestRangeWidget::HandleCellClicked);

	UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UTextBlock* NameText = MakeLabel(TEXT("空"), 13, CellTextDimColor, true);
	NameText->SetJustification(ETextJustify::Center);
	UTextBlock* LevelText = MakeLabel(FString::Printf(TEXT("%s · —"), *PositionLabel), 10, CellTextDimColor);
	LevelText->SetJustification(ETextJustify::Center);
	UVerticalBoxSlot* NameSlot = Content->AddChildToVerticalBox(NameText);
	NameSlot->SetHorizontalAlignment(HAlign_Center);
	UVerticalBoxSlot* LevelSlot = Content->AddChildToVerticalBox(LevelText);
	LevelSlot->SetHorizontalAlignment(HAlign_Center);
	Cell->AddChild(Content);

	USizeBox* CellSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	CellSize->SetWidthOverride(CellWidth);
	CellSize->SetHeightOverride(CellHeight);
	CellSize->AddChild(Cell);

	UHorizontalBoxSlot* CellSlot = CellRow->AddChildToHorizontalBox(CellSize);
	CellSlot->SetPadding(FMargin(3.f, 0.f));

	const int32 Index = static_cast<int32>(SlotType);
	if (CellButtons.IsValidIndex(Index))
	{
		CellButtons[Index] = Cell;
		CellNameTexts[Index] = NameText;
		CellLevelTexts[Index] = LevelText;
	}
}

void UC_TestRangeWidget::SetEditMode(bool bEdit)
{
	bEditMode = bEdit;
	if (!bEditMode)ClosePopup();
	if (IsValid(EditHintText))EditHintText->SetVisibility(bEditMode ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	RefreshCells();
	UE_LOG(LogGlyph, Log, TEXT("TestRange widget: edit mode %s"), bEditMode ? TEXT("on") : TEXT("off"));
}

void UC_TestRangeWidget::RefreshCells()
{
	for (int32 Index = static_cast<int32>(EGlyphType::AttackBase); Index <= static_cast<int32>(EGlyphType::MoveVariant); ++Index)
	{
		RefreshCell(static_cast<EGlyphType>(Index));
	}
	RefreshToolButtons();
}

void UC_TestRangeWidget::RefreshToolButtons()
{
	const ESlateVisibility ToolVisibility = bEditMode ? ESlateVisibility::Visible : ESlateVisibility::HitTestInvisible;

	if (IsValid(SpawnDummyButton))SpawnDummyButton->SetVisibility(ToolVisibility);
	for (UC_TestRangeButton* MobButton : SpawnMobButtons)
	{
		if (IsValid(MobButton))MobButton->SetVisibility(ToolVisibility);
	}
	if (IsValid(SpawnDummyText))
	{
		const AC_TestRangeGameMode* GameMode = Cast<AC_TestRangeGameMode>(UGameplayStatics::GetGameMode(this));
		const float ExtraHealth = IsValid(GameMode) ? GameMode->GetExtraDummyHealth() : 100.f;
		SpawnDummyText->SetText(FText::FromString(FString::Printf(TEXT("生成靶子 (%.0f血)"), ExtraHealth)));
	}

	const bool bNoCd = IsValid(Inventory) && Inventory->IsIgnoringCooldown();
	if (IsValid(NoCdButton))
	{
		NoCdButton->SetVisibility(ToolVisibility);
		NoCdButton->SetBackgroundColor(bNoCd ? NoCdOnColor : ToolButtonColor);
	}
	if (IsValid(NoCdText))NoCdText->SetText(FText::FromString(bNoCd ? TEXT("无CD：开") : TEXT("无CD：关")));
}

void UC_TestRangeWidget::RefreshCell(EGlyphType SlotType)
{
	const int32 Index = static_cast<int32>(SlotType);
	if (!CellButtons.IsValidIndex(Index) || !IsValid(CellButtons[Index]))return;

	UC_GlyphBase* Glyph = IsValid(Inventory) ? Inventory->GetSlotContent(SlotType) : nullptr;

	FLinearColor Background = CellEmptyColor;
	if (IsValid(Glyph))
	{
		const FLinearColor ElementColor = GreyVfx::GetElementColor(Glyph->GlyphAttribute);
		Background = MakeElementTint(ElementColor, bEditMode ? 0.42f : 0.30f);
	}
	else if (bEditMode)
	{
		Background = FLinearColor(0.10f, 0.10f, 0.13f, 0.95f);
	}

	UC_TestRangeButton* Button = CellButtons[Index];
	Button->SetBackgroundColor(Background);
	//非编辑模式：纯展示（不拦截点击）
	Button->SetVisibility(bEditMode ? ESlateVisibility::Visible : ESlateVisibility::HitTestInvisible);

	if (UTextBlock* NameText = CellNameTexts.IsValidIndex(Index) ? CellNameTexts[Index].Get() : nullptr)
	{
		NameText->SetText(FText::FromString(IsValid(Glyph) ? GetGlyphDisplayName(Glyph->GetGlyphID()) : FString(TEXT("空"))));
		NameText->SetColorAndOpacity(FSlateColor(IsValid(Glyph) ? CellTextColor : CellTextDimColor));
	}
	if (UTextBlock* LevelText = CellLevelTexts.IsValidIndex(Index) ? CellLevelTexts[Index].Get() : nullptr)
	{
		LevelText->SetText(FText::FromString(IsValid(Glyph)
			? FString::Printf(TEXT("%s · Lv%d"), *GetPositionLabel(SlotType), Glyph->CurrentLevel)
			: FString::Printf(TEXT("%s · —"), *GetPositionLabel(SlotType))));
	}
}

//---- 弹窗：刻印列表 → 等级选择 ----

void UC_TestRangeWidget::OpenGlyphListForCell(EGlyphType SlotType)
{
	if (!bEditMode || !IsValid(Inventory) || SlotType == EGlyphType::None)return;

	CollectGlyphClasses();
	PopupSlotType = SlotType;
	PendingGlyphIndex = INDEX_NONE;
	bPopupOpen = true;

	RebuildPopupContent();
	if (IsValid(PopupCatcher))PopupCatcher->SetVisibility(ESlateVisibility::Visible);
	if (IsValid(PopupBorder))PopupBorder->SetVisibility(ESlateVisibility::Visible);
	PositionPopupAtCell(SlotType);
}

void UC_TestRangeWidget::OpenLevelListForGlyph(int32 GlyphIndex)
{
	if (!bPopupOpen || !GlyphClasses.IsValidIndex(GlyphIndex))return;

	PendingGlyphIndex = GlyphIndex;
	RebuildPopupContent();
	PositionPopupAtCell(PopupSlotType);
}

void UC_TestRangeWidget::RebuildPopupContent()
{
	if (!IsValid(PopupTitle) || !IsValid(PopupGlyphList) || !IsValid(PopupLevelBox))return;

	PopupGlyphList->ClearChildren();
	PopupLevelBox->ClearChildren();

	if (PendingGlyphIndex < 0)
	{
		//刻印列表页
		PopupTitle->SetText(FText::FromString(FString::Printf(TEXT("选择刻印 — %s"), *GetSlotLabel(PopupSlotType))));
		if (IsValid(PopupListSize))PopupListSize->SetVisibility(ESlateVisibility::Visible);
		PopupLevelBox->SetVisibility(ESlateVisibility::Collapsed);

		for (int32 Index = 0; Index < GlyphClasses.Num(); ++Index)
		{
			const UClass* GlyphClass = GlyphClasses[Index];
			const UC_GlyphBase* DefaultObject = IsValid(GlyphClass) ? GlyphClass->GetDefaultObject<UC_GlyphBase>() : nullptr;
			if (!IsValid(DefaultObject))continue;

			const FLinearColor ElementColor = GreyVfx::GetElementColor(DefaultObject->GlyphAttribute);
			const FString Label = FString::Printf(TEXT("%s   %s"), *GetGlyphDisplayName(DefaultObject->GetGlyphID()), *DefaultObject->GetGlyphID().ToString());
			UC_TestRangeButton* Row = MakeChoiceButton(Label, MakeElementTint(ElementColor, 0.30f), true);
			if (!IsValid(Row))continue;
			Row->ChoiceIndex = Index;
			Row->OnChoiceClicked.AddDynamic(this, &UC_TestRangeWidget::HandleGlyphClicked);

			UScrollBoxSlot* RowSlot = Cast<UScrollBoxSlot>(PopupGlyphList->AddChild(Row));
			if (IsValid(RowSlot))
			{
				RowSlot->SetPadding(FMargin(0.f, 2.f));
				RowSlot->SetHorizontalAlignment(HAlign_Fill);
			}
		}
		return;
	}

	//等级选择页
	const UClass* GlyphClass = GlyphClasses.IsValidIndex(PendingGlyphIndex) ? GlyphClasses[PendingGlyphIndex] : nullptr;
	const UC_GlyphBase* DefaultObject = IsValid(GlyphClass) ? GlyphClass->GetDefaultObject<UC_GlyphBase>() : nullptr;
	if (!IsValid(DefaultObject))
	{
		PendingGlyphIndex = INDEX_NONE;
		RebuildPopupContent();
		return;
	}

	PopupTitle->SetText(FText::FromString(FString::Printf(TEXT("选择等级 — %s"), *GetGlyphDisplayName(DefaultObject->GetGlyphID()))));
	if (IsValid(PopupListSize))PopupListSize->SetVisibility(ESlateVisibility::Collapsed);
	PopupLevelBox->SetVisibility(ESlateVisibility::Visible);

	const int32 MaxLevel = FMath::Clamp(DefaultObject->MaxLevel, 1, 3);
	for (int32 Level = 1; Level <= 3; ++Level)
	{
		const bool bEnabled = Level <= MaxLevel;
		UC_TestRangeButton* LevelButton = MakeChoiceButton(FString::Printf(TEXT("Lv%d"), Level), bEnabled ? ChoiceButtonColor : DisabledButtonColor, bEnabled);
		if (!IsValid(LevelButton))continue;
		LevelButton->ChoiceIndex = Level;
		LevelButton->OnChoiceClicked.AddDynamic(this, &UC_TestRangeWidget::HandleLevelClicked);
		UVerticalBoxSlot* ButtonSlot = PopupLevelBox->AddChildToVerticalBox(LevelButton);
		ButtonSlot->SetPadding(FMargin(0.f, 3.f));
		ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
	}

	if (UC_TestRangeButton* BackButton = MakePlainButton(TEXT("返回刻印列表"), PlainButtonColor))
	{
		BackButton->OnClicked.AddDynamic(this, &UC_TestRangeWidget::HandleBackClicked);
		UVerticalBoxSlot* ButtonSlot = PopupLevelBox->AddChildToVerticalBox(BackButton);
		ButtonSlot->SetPadding(FMargin(0.f, 3.f));
		ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
	}

	if (UC_TestRangeButton* ClearButton = MakePlainButton(TEXT("清空该格"), ClearButtonColor))
	{
		ClearButton->OnClicked.AddDynamic(this, &UC_TestRangeWidget::HandleClearClicked);
		UVerticalBoxSlot* ButtonSlot = PopupLevelBox->AddChildToVerticalBox(ClearButton);
		ButtonSlot->SetPadding(FMargin(0.f, 3.f));
		ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
	}
}

void UC_TestRangeWidget::PositionPopupAtCell(EGlyphType SlotType)
{
	if (!IsValid(PopupBorder) || !IsValid(RootCanvas))return;
	UCanvasPanelSlot* PopupSlot = Cast<UCanvasPanelSlot>(PopupBorder->Slot);
	if (!IsValid(PopupSlot))return;

	const int32 Index = static_cast<int32>(SlotType);
	const UWidget* Cell = CellButtons.IsValidIndex(Index) ? CellButtons[Index].Get() : nullptr;
	if (!IsValid(Cell))return;

	const FGeometry RootGeometry = RootCanvas->GetCachedGeometry();
	const FGeometry CellGeometry = Cell->GetCachedGeometry();
	if (RootGeometry.GetLocalSize().IsNearlyZero() || CellGeometry.GetLocalSize().IsNearlyZero())return;

	const FVector2D CellTopLeft = RootGeometry.AbsoluteToLocal(CellGeometry.GetAbsolutePosition());
	const FVector2D CellBottomRight = RootGeometry.AbsoluteToLocal(CellGeometry.LocalToAbsolute(CellGeometry.GetLocalSize()));
	const FVector2D CellSize = CellBottomRight - CellTopLeft;
	const FVector2D RootSize = RootGeometry.GetLocalSize();

	const float EstimatedHeight = PendingGlyphIndex >= 0 ? PopupLevelPageHeight : PopupListPageHeight;
	const float Margin = 8.f;

	//默认：格子正上方居中对齐；上方放不下则放到格子下方；整体钳制在屏幕内
	float X = CellTopLeft.X + (CellSize.X - PopupWidth) * 0.5f;
	float Y = CellTopLeft.Y - EstimatedHeight - Margin;
	if (Y < Margin)Y = CellBottomRight.Y + Margin;
	X = FMath::Clamp(X, Margin, FMath::Max(Margin, RootSize.X - PopupWidth - Margin));
	Y = FMath::Clamp(Y, Margin, FMath::Max(Margin, RootSize.Y - EstimatedHeight - Margin));

	PopupSlot->SetPosition(FVector2D(X, Y));
}

void UC_TestRangeWidget::ClosePopup()
{
	bPopupOpen = false;
	PopupSlotType = EGlyphType::None;
	PendingGlyphIndex = INDEX_NONE;
	if (IsValid(PopupCatcher))PopupCatcher->SetVisibility(ESlateVisibility::Collapsed);
	if (IsValid(PopupBorder))PopupBorder->SetVisibility(ESlateVisibility::Collapsed);
}

//---- 回调 ----

void UC_TestRangeWidget::HandleCellClicked(int32 ChoiceIndex)
{
	if (!bEditMode)return;
	OpenGlyphListForCell(static_cast<EGlyphType>(ChoiceIndex));
}

void UC_TestRangeWidget::HandleGlyphClicked(int32 ChoiceIndex)
{
	OpenLevelListForGlyph(ChoiceIndex);
}

void UC_TestRangeWidget::HandleLevelClicked(int32 ChoiceIndex)
{
	if (!IsValid(Inventory) || !GlyphClasses.IsValidIndex(PendingGlyphIndex) || PopupSlotType == EGlyphType::None)return;

	const FString SlotLabel = GetSlotLabel(PopupSlotType);
	UC_GlyphBase* Placed = Inventory->SetSlotGlyphDirect(PopupSlotType, GlyphClasses[PendingGlyphIndex], ChoiceIndex);
	UE_LOG(LogGlyph, Log, TEXT("TestRange widget: place %s Lv%d -> %s (%s)"),
		*GetNameSafe(GlyphClasses[PendingGlyphIndex]), ChoiceIndex, *SlotLabel,
		IsValid(Placed) ? TEXT("ok") : TEXT("failed"));

	ClosePopup();
	RefreshCells();
}

void UC_TestRangeWidget::HandleBackClicked()
{
	if (!bPopupOpen)return;
	PendingGlyphIndex = INDEX_NONE;
	RebuildPopupContent();
	PositionPopupAtCell(PopupSlotType);
}

void UC_TestRangeWidget::HandleClearClicked()
{
	if (!bPopupOpen)return;
	if (IsValid(Inventory) && PopupSlotType != EGlyphType::None)
	{
		const FString SlotLabel = GetSlotLabel(PopupSlotType);
		Inventory->ClearSlotDirect(PopupSlotType);
		UE_LOG(LogGlyph, Log, TEXT("TestRange widget: clear %s"), *SlotLabel);
	}
	ClosePopup();
	RefreshCells();
}

void UC_TestRangeWidget::HandlePopupCatcherClicked()
{
	ClosePopup();
}

void UC_TestRangeWidget::HandleSpawnDummyClicked()
{
	if (!bEditMode)return;

	AC_TestRangeGameMode* GameMode = Cast<AC_TestRangeGameMode>(UGameplayStatics::GetGameMode(this));
	if (!IsValid(GameMode))
	{
		UE_LOG(LogGlyph, Warning, TEXT("TestRange widget: spawn dummy ignored (C_TestRangeGameMode not found)"));
		return;
	}

	if (AC_TargetDummy* Dummy = GameMode->SpawnExtraDummy())
	{
		UE_LOG(LogGlyph, Log, TEXT("TestRange widget: spawned extra dummy (Health=%.0f)"), Dummy->MaxHealth);
	}
}

void UC_TestRangeWidget::HandleSpawnMobClicked(int32 ChoiceIndex)
{
	if (!bEditMode)return;

	AC_TestRangeGameMode* GameMode = Cast<AC_TestRangeGameMode>(UGameplayStatics::GetGameMode(this));
	if (!IsValid(GameMode))
	{
		UE_LOG(LogGlyph, Warning, TEXT("TestRange widget: spawn mob ignored (C_TestRangeGameMode not found)"));
		return;
	}

	const ESmallMobAttackMode Mode = static_cast<ESmallMobAttackMode>(FMath::Clamp(ChoiceIndex, 0, 3));
	if (AC_SmallMobCharacter* Mob = GameMode->SpawnTestMob(Mode))
	{
		UE_LOG(LogGlyph, Log, TEXT("TestRange widget: spawned test mob (Mode=%d)"), static_cast<int32>(Mode));
	}
}

void UC_TestRangeWidget::HandleToggleNoCdClicked()
{
	if (!bEditMode || !IsValid(Inventory))return;

	const bool bNewState = !Inventory->IsIgnoringCooldown();
	Inventory->SetIgnoreCooldown(bNewState);
	UE_LOG(LogGlyph, Log, TEXT("TestRange widget: NoCD %s"), bNewState ? TEXT("on") : TEXT("off"));
	RefreshToolButtons();
}

void UC_TestRangeWidget::HandleInventoryChanged(bool bAdded, FName GlyphName)
{
	RefreshCells();
}

void UC_TestRangeWidget::HandleGlyphTypeChanged(EGlyphType NewType, FName GlyphName, EGlyphType OldType)
{
	RefreshCells();
}

//---- 刻印目录 / 显示文本 ----

void UC_TestRangeWidget::CollectGlyphClasses()
{
	GlyphClasses.Reset();
	for (TObjectIterator<UClass> It; It; ++It)
	{
		if (IsCollectibleGlyphClass(*It))GlyphClasses.Add(*It);
	}

	Algo::SortBy(GlyphClasses, [](const UClass* GlyphClass)
	{
		const UC_GlyphBase* DefaultObject = IsValid(GlyphClass) ? GlyphClass->GetDefaultObject<UC_GlyphBase>() : nullptr;
		return IsValid(DefaultObject) ? DefaultObject->GetGlyphID().ToString() : FString();
	});
}

FString UC_TestRangeWidget::GetGlyphDisplayName(FName GlyphID)
{
	struct FEntry { const TCHAR* ID; const TCHAR* Name; };
	static const FEntry Entries[] = {
		{ TEXT("FireScar"), TEXT("火痕") },
		{ TEXT("EmberShard"), TEXT("燃屑") },
		{ TEXT("Dewdrop"), TEXT("露珠") },
		{ TEXT("Soak"), TEXT("浸润") },
		{ TEXT("Zephyr"), TEXT("轻风") },
		{ TEXT("Rift"), TEXT("间隙") },
		{ TEXT("Gravel"), TEXT("沉砾") },
		{ TEXT("Slab"), TEXT("岩片") },
		{ TEXT("Terracotta"), TEXT("陶俑") },
		{ TEXT("TideMist"), TEXT("潮雾") },
		{ TEXT("Echo"), TEXT("回音") },
		{ TEXT("BeaconFire"), TEXT("连烽") },
	};
	for (const FEntry& Entry : Entries)
	{
		if (GlyphID == FName(Entry.ID))return FString(Entry.Name);
	}
	return GlyphID.ToString();
}

FString UC_TestRangeWidget::GetPositionLabel(EGlyphType SlotType)
{
	switch (SlotType)
	{
	case EGlyphType::AttackVariant:
	case EGlyphType::SkillVariant:
	case EGlyphType::MoveVariant:
		return TEXT("变位");
	default:
		return TEXT("本位");
	}
}

FString UC_TestRangeWidget::GetSlotLabel(EGlyphType SlotType)
{
	switch (SlotType)
	{
	case EGlyphType::AttackBase:
	case EGlyphType::AttackVariant:
		return FString::Printf(TEXT("普攻 · %s"), *GetPositionLabel(SlotType));
	case EGlyphType::SkillBase:
	case EGlyphType::SkillVariant:
		return FString::Printf(TEXT("技能 · %s"), *GetPositionLabel(SlotType));
	case EGlyphType::MoveBase:
	case EGlyphType::MoveVariant:
		return FString::Printf(TEXT("位移 · %s"), *GetPositionLabel(SlotType));
	default:
		return TEXT("槽位");
	}
}
