// D2-6：刻印详情面板（等级/词条/位置/融合状态）

#include "UI/C_GlyphDetailWidget.h"

#include "Algo/Sort.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Glyph/C_FusedGlyph.h"
#include "Glyph/C_GlyphBase.h"
#include "Glyph/C_GlyphInventoryComponent.h"
#include "GlyphLog.h"
#include "Styling/CoreStyle.h"
#include "TimerManager.h"

namespace
{
	FString GetDetailElementName(EGlyphAttribute Attribute)
	{
		const UEnum* Enum = StaticEnum<EGlyphAttribute>();
		const FString FullName = IsValid(Enum)
			? Enum->GetNameStringByValue(static_cast<int64>(Attribute))
			: FString(TEXT("Unknown"));

		int32 SeparatorIndex = INDEX_NONE;
		return FullName.FindLastChar(TEXT(':'), SeparatorIndex) ? FullName.Mid(SeparatorIndex + 1) : FullName;
	}

	FLinearColor GetDetailElementColor(EGlyphAttribute Attribute)
	{
		switch (Attribute)
		{
		case EGlyphAttribute::Fire:  return FLinearColor(1.f, 0.45f, 0.3f);
		case EGlyphAttribute::Water: return FLinearColor(0.4f, 0.7f, 1.f);
		case EGlyphAttribute::Wind:  return FLinearColor(0.45f, 0.9f, 0.55f);
		case EGlyphAttribute::Soil:  return FLinearColor(0.85f, 0.7f, 0.35f);
		default:                     return FLinearColor(0.75f, 0.75f, 0.75f);
		}
	}

	FString GetDetailAffixName(EGlyphAffixType AffixType)
	{
		const UEnum* Enum = StaticEnum<EGlyphAffixType>();
		const FString FullName = IsValid(Enum)
			? Enum->GetNameStringByValue(static_cast<int64>(AffixType))
			: FString(TEXT("Unknown"));

		int32 SeparatorIndex = INDEX_NONE;
		return FullName.FindLastChar(TEXT(':'), SeparatorIndex) ? FullName.Mid(SeparatorIndex + 1) : FullName;
	}
}

void UC_GlyphDetailWidget::SetInventory(UC_GlyphInventoryComponent* InInventory)
{
	if (Inventory.Get() != InInventory && IsValid(Inventory))
	{
		Inventory->OnGlyphInventoryChange.RemoveDynamic(this, &ThisClass::HandleInventoryChanged);
		Inventory->OnGlyphTypeChange.RemoveDynamic(this, &ThisClass::HandleGlyphTypeChanged);
		Inventory->OnGlyphAcquired.RemoveDynamic(this, &ThisClass::HandleGlyphAcquired);
	}

	Inventory = InInventory;

	if (IsValid(Inventory))
	{
		Inventory->OnGlyphInventoryChange.AddUniqueDynamic(this, &ThisClass::HandleInventoryChanged);
		Inventory->OnGlyphTypeChange.AddUniqueDynamic(this, &ThisClass::HandleGlyphTypeChanged);
		Inventory->OnGlyphAcquired.AddUniqueDynamic(this, &ThisClass::HandleGlyphAcquired);
	}
}

TSharedRef<SWidget> UC_GlyphDetailWidget::RebuildWidget()
{
	if (WidgetTree != nullptr && WidgetTree->RootWidget == nullptr)
	{
		BuildWidgetTree();
	}

	return Super::RebuildWidget();
}

void UC_GlyphDetailWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (IsValid(Inventory))
	{
		Inventory->OnGlyphInventoryChange.AddUniqueDynamic(this, &ThisClass::HandleInventoryChanged);
		Inventory->OnGlyphTypeChange.AddUniqueDynamic(this, &ThisClass::HandleGlyphTypeChanged);
		Inventory->OnGlyphAcquired.AddUniqueDynamic(this, &ThisClass::HandleGlyphAcquired);
	}

	//D2-6：等级/词条没有专门事件，0.2 秒轮询兜底（与 HUD/预设面板同类做法）
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(RefreshTimer,
			FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				Refresh();
			}), 0.2f, true);
	}

	UE_LOG(LogGlyph, Log, TEXT("Detail panel constructed: Glyphs=%d"),
		IsValid(Inventory) ? Inventory->GetGlyphCount() : 0);
}

void UC_GlyphDetailWidget::NativeDestruct()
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
	}

	Super::NativeDestruct();
}

void UC_GlyphDetailWidget::BuildWidgetTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("DetailRoot"));
	WidgetTree->RootWidget = Root;

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("DetailPanel"));
	Panel->SetBrushColor(FLinearColor(0.02f, 0.02f, 0.04f, 0.9f));
	Panel->SetPadding(FMargin(14.f, 10.f));

	UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Panel);
	PanelSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
	PanelSlot->SetAlignment(FVector2D(0.f, 0.f));
	PanelSlot->SetPosition(FVector2D(24.f, 24.f));
	PanelSlot->SetAutoSize(true);

	USizeBox* PanelSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("DetailSize"));
	PanelSize->SetWidthOverride(600.f);
	Panel->SetContent(PanelSize);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("DetailColumn"));
	PanelSize->AddChild(Column);

	auto MakeLabel = [this](const FString& Text, int32 FontSize, const FLinearColor& Color, bool bBold)
	{
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>();
		Label->SetText(FText::FromString(Text));
		Label->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular")), FontSize));
		Label->SetColorAndOpacity(FSlateColor(Color));
		return Label;
	};

	TitleText = MakeLabel(TEXT("刻印详情"), 16, FLinearColor(0.55f, 0.85f, 1.f), true);
	TitleText->SetJustification(ETextJustify::Center);
	UVerticalBoxSlot* TitleSlot = Column->AddChildToVerticalBox(TitleText);
	TitleSlot->SetHorizontalAlignment(HAlign_Center);

	UTextBlock* HintText = MakeLabel(TEXT("按放置位排序 · 融合对象不可升级/再融合"), 10, FLinearColor(0.65f, 0.65f, 0.7f), false);
	HintText->SetAutoWrapText(true);
	UVerticalBoxSlot* HintSlot = Column->AddChildToVerticalBox(HintText);
	HintSlot->SetPadding(FMargin(0.f, 4.f, 0.f, 6.f));
	HintSlot->SetHorizontalAlignment(HAlign_Center);

	ListBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("DetailList"));
	UVerticalBoxSlot* ListSlot = Column->AddChildToVerticalBox(ListBox);
	ListSlot->SetHorizontalAlignment(HAlign_Fill);
}

void UC_GlyphDetailWidget::Refresh()
{
	if (!IsValid(TitleText) || !IsValid(ListBox))
	{
		UE_LOG(LogGlyph, Verbose, TEXT("Detail panel refresh skipped: widget tree is not built"));
		return;
	}

	ClearList();

	if (!IsValid(Inventory))
	{
		TitleText->SetText(FText::FromString(TEXT("刻印详情（库不可用）")));
		return;
	}

	TArray<UC_GlyphBase*> Glyphs;
	CollectSortedGlyphs(Glyphs);

	int32 PlacedCount = 0;
	for (const UC_GlyphBase* Glyph : Glyphs)
	{
		if (IsValid(Glyph) && Glyph->GlyphType != EGlyphType::None)++PlacedCount;
	}

	TitleText->SetText(FText::FromString(FString::Printf(TEXT("刻印详情 %d/%d · 已放置 %d"),
		Inventory->GetGlyphCount(), UC_GlyphInventoryComponent::MaxGlyphInventorySize, PlacedCount)));

	if (Glyphs.Num() == 0)
	{
		AddRow(TEXT("库容为空。"), FLinearColor(0.55f, 0.55f, 0.6f));
		UE_LOG(LogGlyph, Log, TEXT("Detail panel refreshed: Glyphs=0"));
		return;
	}

	for (const UC_GlyphBase* Glyph : Glyphs)
	{
		if (!IsValid(Glyph))continue;

		const FString TitleLine = BuildGlyphTitle(Glyph);
		const FString MetaLine = BuildGlyphMeta(Glyph);

		const bool bPlaced = Glyph->GlyphType != EGlyphType::None;
		const FLinearColor TitleColor = bPlaced
			? GetDetailElementColor(Glyph->GlyphAttribute)
			: FLinearColor(0.5f, 0.5f, 0.55f);
		AddRow(TitleLine, TitleColor);
		AddRow(MetaLine, FLinearColor(0.72f, 0.72f, 0.78f));

		UE_LOG(LogGlyph, Verbose, TEXT("  Detail %s | %s"), *TitleLine, *MetaLine);
	}

	UE_LOG(LogGlyph, Log, TEXT("Detail panel refreshed: Glyphs=%d Placed=%d"), Glyphs.Num(), PlacedCount);
}

void UC_GlyphDetailWidget::ClearList()
{
	if (IsValid(ListBox))ListBox->ClearChildren();
}

void UC_GlyphDetailWidget::AddRow(const FString& Text, const FLinearColor& Color, bool bIsHeader)
{
	if (!IsValid(ListBox))return;

	UTextBlock* Row = WidgetTree->ConstructWidget<UTextBlock>();
	Row->SetText(FText::FromString(Text));
	Row->SetFont(FCoreStyle::GetDefaultFontStyle(bIsHeader ? FName(TEXT("Bold")) : FName(TEXT("Regular")), 11));
	Row->SetColorAndOpacity(FSlateColor(Color));
	Row->SetAutoWrapText(true);

	UVerticalBoxSlot* RowSlot = ListBox->AddChildToVerticalBox(Row);
	RowSlot->SetPadding(FMargin(0.f, 1.f));
	RowSlot->SetHorizontalAlignment(HAlign_Fill);
}

void UC_GlyphDetailWidget::CollectSortedGlyphs(TArray<UC_GlyphBase*>& OutGlyphs) const
{
	OutGlyphs.Reset();
	if (!IsValid(Inventory))return;

	TSet<UC_GlyphBase*> AddedGlyphs;

	const EGlyphType SlotTypes[] = {
		EGlyphType::AttackBase, EGlyphType::AttackVariant,
		EGlyphType::SkillBase, EGlyphType::SkillVariant,
		EGlyphType::MoveBase, EGlyphType::MoveVariant
	};
	for (EGlyphType SlotType : SlotTypes)
	{
		UC_GlyphBase* Glyph = Inventory->GetSlotContent(SlotType);
		if (!IsValid(Glyph) || AddedGlyphs.Contains(Glyph))continue;

		AddedGlyphs.Add(Glyph);
		OutGlyphs.Add(Glyph);
	}

	TArray<UC_GlyphBase*> UnplacedGlyphs;
	for (int32 Index = 0; Index < Inventory->GetGlyphCount(); ++Index)
	{
		UC_GlyphBase* Glyph = Inventory->GetGlyph(Index);
		if (!IsValid(Glyph) || AddedGlyphs.Contains(Glyph))continue;
		UnplacedGlyphs.Add(Glyph);
	}

	Algo::SortBy(UnplacedGlyphs, [](const UC_GlyphBase* Glyph)
	{
		return IsValid(Glyph) ? Glyph->GetGlyphID().ToString() : FString();
	});

	OutGlyphs.Append(UnplacedGlyphs);
}

FString UC_GlyphDetailWidget::BuildGlyphTitle(const UC_GlyphBase* Glyph) const
{
	if (!IsValid(Glyph))return TEXT("无效刻印");

	const bool bFused = Cast<UC_FusedGlyph>(Glyph) != nullptr;
	const FString LevelText = bFused
		? FString::Printf(TEXT("Lv%d（融合锁定）"), Glyph->CurrentLevel)
		: FString::Printf(TEXT("Lv%d/%d"), Glyph->CurrentLevel, FMath::Max(1, Glyph->MaxLevel));

	return FString::Printf(TEXT("%s  %s  [%s] · %s"),
		*Glyph->GetGlyphID().ToString(), *LevelText,
		*GetDetailElementName(Glyph->GlyphAttribute),
		*DescribePosition(Glyph->GlyphType));
}

FString UC_GlyphDetailWidget::BuildGlyphMeta(const UC_GlyphBase* Glyph) const
{
	if (!IsValid(Glyph))return TEXT("");

	FString AffixText = TEXT("无词条");
	if (Glyph->Affixes.Num() > 0)
	{
		TArray<FString> Parts;
		for (const FGlyphAffix& Affix : Glyph->Affixes)
		{
			Parts.Add(FString::Printf(TEXT("%s %+.1f%% · T%d"),
				*GetDetailAffixName(Affix.AffixType), Affix.Value * 100.f, Affix.Tier));
		}
		AffixText = FString::Join(Parts, TEXT("，"));
	}

	FString FusionText = TEXT("原始刻印");
	if (const UC_FusedGlyph* Fused = Cast<UC_FusedGlyph>(Glyph))
	{
		FusionText = FString::Printf(TEXT("融合：%s + %s（不可升级/再融合）"),
			IsValid(Fused->MainGlyph) ? *Fused->MainGlyph->GetGlyphID().ToString() : TEXT("?"),
			IsValid(Fused->SecondaryGlyph) ? *Fused->SecondaryGlyph->GetGlyphID().ToString() : TEXT("?"));
	}

	return FString::Printf(TEXT("    词条：%s  · %s"), *AffixText, *FusionText);
}

FString UC_GlyphDetailWidget::DescribePosition(EGlyphType Type) const
{
	switch (Type)
	{
	case EGlyphType::AttackBase:    return TEXT("普攻本位");
	case EGlyphType::AttackVariant: return TEXT("普攻变位");
	case EGlyphType::SkillBase:     return TEXT("技能本位");
	case EGlyphType::SkillVariant:  return TEXT("技能变位");
	case EGlyphType::MoveBase:      return TEXT("位移本位");
	case EGlyphType::MoveVariant:   return TEXT("位移变位");
	default:                        return TEXT("未放置");
	}
}

void UC_GlyphDetailWidget::HandleInventoryChanged(bool bAdded, FName GlyphName)
{
	Refresh();
}

void UC_GlyphDetailWidget::HandleGlyphTypeChanged(EGlyphType NewType, FName GlyphName, EGlyphType OldType)
{
	Refresh();
}

void UC_GlyphDetailWidget::HandleGlyphAcquired(FName GlyphID, int32 Level)
{
	Refresh();
}
