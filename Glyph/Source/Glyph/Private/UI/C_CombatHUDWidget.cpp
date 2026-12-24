// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/C_CombatHUDWidget.h"

#include "Ability/C_AttributeSet.h"
#include "Ability/C_Tags.h"
#include "AbilitySystemComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Enemy/C_EnemyBase.h"
#include "Enemy/C_GlyphMonsterCharacter.h"
#include "Engine/World.h"
#include "GameplayEffect.h"
#include "Glyph/C_GlyphInventoryComponent.h"
#include "GlyphLog.h"
#include "Kismet/GameplayStatics.h"
#include "Map/C_GameMode.h"
#include "Map/C_GameState.h"
#include "Player/C_PlayerCharacter.h"
#include "Styling/CoreStyle.h"

namespace
{
	FString GetHUDPhaseName(EGamePhase Phase)
	{
		const UEnum* PhaseEnum = StaticEnum<EGamePhase>();
		return IsValid(PhaseEnum) ? PhaseEnum->GetNameStringByValue(static_cast<int64>(Phase)) : TEXT("Unknown");
	}

	const FLinearColor HealthFillColor(0.15f, 0.75f, 0.25f);
	const FLinearColor StaminaFillColor(0.95f, 0.70f, 0.20f);
	const FLinearColor CooldownFillColor(0.25f, 0.6f, 0.95f);
	const FLinearColor FireColor(1.f, 0.25f, 0.1f);
	const FLinearColor WaterColor(0.1f, 0.45f, 1.f);
	const FLinearColor WindColor(0.2f, 0.9f, 0.35f);
	const FLinearColor SoilColor(0.75f, 0.55f, 0.2f);
	const FLinearColor BossFillColor(0.85f, 0.15f, 0.1f);
	const FLinearColor SkipColor(1.f, 0.9f, 0.3f);

	//D3：Boss 信息摘要使用的短名
	FString GetGlyphTypeShortName(EGlyphType Type)
	{
		switch (Type)
		{
		case EGlyphType::AttackBase:    return TEXT("ATK");
		case EGlyphType::AttackVariant: return TEXT("ATK-V");
		case EGlyphType::SkillBase:     return TEXT("SKL");
		case EGlyphType::SkillVariant:  return TEXT("SKL-V");
		case EGlyphType::MoveBase:      return TEXT("MOV");
		case EGlyphType::MoveVariant:   return TEXT("MOV-V");
		default:                        return TEXT("None");
		}
	}

	FString GetAffixTypeShortName(EGlyphAffixType Type)
	{
		switch (Type)
		{
		case EGlyphAffixType::Damage:            return TEXT("Dmg");
		case EGlyphAffixType::CooldownReduction: return TEXT("CD");
		case EGlyphAffixType::CollisionSize:     return TEXT("Size");
		case EGlyphAffixType::SpawnActorDamage:  return TEXT("SpawnDmg");
		case EGlyphAffixType::EffectTime:        return TEXT("EffectTime");
		case EGlyphAffixType::MoveFactor:        return TEXT("Move");
		default:                                 return TEXT("Affix");
		}
	}

	FString GetBossSizeLabel(EBossSize Size)
	{
		const UEnum* SizeEnum = StaticEnum<EBossSize>();
		return IsValid(SizeEnum) ? SizeEnum->GetNameStringByValue(static_cast<int64>(Size)) : TEXT("Unknown");
	}

	const FGlyphConfigurationContext* GetGlyphSlotConfig(const UC_GlyphBase* Glyph)
	{
		if (!IsValid(Glyph))return nullptr;
		switch (Glyph->GlyphType)
		{
		case EGlyphType::AttackBase:
		case EGlyphType::AttackVariant: return &Glyph->AttackConfiguration;
		case EGlyphType::SkillBase:
		case EGlyphType::SkillVariant:  return &Glyph->SkillConfiguration;
		case EGlyphType::MoveBase:
		case EGlyphType::MoveVariant:   return &Glyph->MoveConfiguration;
		default:                        return nullptr;
		}
	}

	FString BuildBossInfo(const AC_EnemyBase* Boss)
	{
		if (!IsValid(Boss))return FString();

		const AC_GlyphMonsterCharacter* Monster = Cast<AC_GlyphMonsterCharacter>(Boss);
		const FString SizeLabel = IsValid(Monster) ? GetBossSizeLabel(Monster->BossSize) : TEXT("Unknown");

		const UC_GlyphInventoryComponent* Inventory = Boss->GlyphInventoryComponent;
		const int32 GlyphCount = IsValid(Inventory) ? Inventory->GetGlyphCount() : 0;

		FString Text = FString::Printf(TEXT("Size %s · Glyphs %d"), *SizeLabel, GlyphCount);

		if (IsValid(Inventory))
		{
			for (int32 Index = 0; Index < GlyphCount; ++Index)
			{
				const UC_GlyphBase* Glyph = Inventory->GetGlyph(Index);
				if (!IsValid(Glyph))continue;

				FString Tags;
				if (const FGlyphConfigurationContext* Config = GetGlyphSlotConfig(Glyph))
				{
					for (const FGameplayTag& Tag : Config->BaseTags)
					{
						FString TagName = Tag.ToString();
						TagName.RemoveFromStart(TEXT("Tags.AI."));
						Tags += Tags.IsEmpty() ? TagName : TEXT(",") + TagName;
					}
				}

				FString Affix;
				if (Glyph->Affixes.Num() > 0)
				{
					const FGlyphAffix& FirstAffix = Glyph->Affixes[0];
					Affix = FString::Printf(TEXT(" · %s %+.0f%% T%d"),
						*GetAffixTypeShortName(FirstAffix.AffixType), FirstAffix.Value * 100.f, FirstAffix.Tier);
				}

				Text += FString::Printf(TEXT("\n%s %s Lv%d [%s]%s"),
					*GetGlyphTypeShortName(Glyph->GlyphType), *Glyph->GetGlyphID().ToString(),
					Glyph->CurrentLevel, Tags.IsEmpty() ? TEXT("-") : *Tags, *Affix);
			}
		}

		if (const UC_AttributeSet* Attributes = Cast<UC_AttributeSet>(Boss->GetAttributeSet()))
		{
			Text += FString::Printf(TEXT("\nRes F%d W%d Wi%d S%d"),
				FMath::RoundToInt(Attributes->GetFireResistance() * 100.f),
				FMath::RoundToInt(Attributes->GetWaterResistance() * 100.f),
				FMath::RoundToInt(Attributes->GetWindResistance() * 100.f),
				FMath::RoundToInt(Attributes->GetSoilResistance() * 100.f));
		}

		return Text;
	}
}

TSharedRef<SWidget> UC_CombatHUDWidget::RebuildWidget()
{
	if (WidgetTree != nullptr && WidgetTree->RootWidget == nullptr)
	{
		BuildWidgetTree();
	}

	return Super::RebuildWidget();
}

void UC_CombatHUDWidget::BuildWidgetTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("CombatHUDRoot"));
	WidgetTree->RootWidget = Root;

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("CombatHUDPanel"));
	Panel->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.45f));
	Panel->SetPadding(FMargin(12.f));

	UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Panel);
	PanelSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
	PanelSlot->SetAlignment(FVector2D(0.f, 0.f));
	PanelSlot->SetPosition(FVector2D(24.f, 24.f));
	PanelSlot->SetAutoSize(true);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("CombatHUDColumn"));
	Panel->SetContent(Column);

	HealthBar = AddBarRow(Column, TEXT("HP"), FLinearColor::White, HealthFillColor, 220.f, HealthValueText);
	//移速/体力：STA 体力条（Shift 冲刺消耗，停顿后回复）
	StaminaBar = AddBarRow(Column, TEXT("STA"), FLinearColor::White, StaminaFillColor, 220.f, StaminaValueText);
	AttackCooldownBar = AddBarRow(Column, TEXT("ATK"), FLinearColor::White, CooldownFillColor, 160.f, AttackCooldownText);
	SkillCooldownBar = AddBarRow(Column, TEXT("SKL"), FLinearColor::White, CooldownFillColor, 160.f, SkillCooldownText);
	MoveCooldownBar = AddBarRow(Column, TEXT("MOV"), FLinearColor::White, CooldownFillColor, 160.f, MoveCooldownText);

	FlowText = CreateLabel(TEXT("Layer 1/1"), 12, FLinearColor::White, true);
	UVerticalBoxSlot* FlowSlot = Column->AddChildToVerticalBox(FlowText);
	FlowSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	FlowSlot->SetHorizontalAlignment(HAlign_Left);

	MobText = CreateLabel(TEXT("Mobs 0/0"), 12, FLinearColor::White);
	UVerticalBoxSlot* MobSlot = Column->AddChildToVerticalBox(MobText);
	MobSlot->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));
	MobSlot->SetHorizontalAlignment(HAlign_Left);

	UTextBlock* PheromoneHeader = CreateLabel(TEXT("Pheromone"), 12, FLinearColor::White, true);
	UVerticalBoxSlot* PheromoneHeaderSlot = Column->AddChildToVerticalBox(PheromoneHeader);
	PheromoneHeaderSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	PheromoneHeaderSlot->SetHorizontalAlignment(HAlign_Left);

	FirePheromoneBar = AddBarRow(Column, TEXT("Fire"), FireColor, FireColor, 160.f, FirePheromoneText);
	WaterPheromoneBar = AddBarRow(Column, TEXT("Water"), WaterColor, WaterColor, 160.f, WaterPheromoneText);
	WindPheromoneBar = AddBarRow(Column, TEXT("Wind"), WindColor, WindColor, 160.f, WindPheromoneText);
	SoilPheromoneBar = AddBarRow(Column, TEXT("Soil"), SoilColor, SoilColor, 160.f, SoilPheromoneText);

	BossBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("CombatHUDBossBox"));
	BossBox->SetVisibility(ESlateVisibility::Collapsed);
	UVerticalBoxSlot* BossSlot = Column->AddChildToVerticalBox(BossBox);
	BossSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	BossSlot->SetHorizontalAlignment(HAlign_Left);
	BossHealthBar = AddBarRow(BossBox, TEXT("Boss"), FLinearColor::White, BossFillColor, 220.f, BossHealthText);

	//D3：Boss 信息摘要（体型/刻印/词条/抗性）
	BossInfoText = CreateLabel(TEXT(""), 10, FLinearColor(0.9f, 0.9f, 0.9f));
	BossInfoText->SetAutoWrapText(true);
	UVerticalBoxSlot* BossInfoSlot = BossBox->AddChildToVerticalBox(BossInfoText);
	BossInfoSlot->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
	BossInfoSlot->SetHorizontalAlignment(HAlign_Left);

	SkipText = CreateLabel(TEXT("Press Attack / Skill / Move to skip"), 12, SkipColor, true);
	SkipText->SetVisibility(ESlateVisibility::Collapsed);
	UVerticalBoxSlot* SkipSlot = Column->AddChildToVerticalBox(SkipText);
	SkipSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	SkipSlot->SetHorizontalAlignment(HAlign_Left);

	//流程控制：装配刻印倒计时（Equip 阶段）与 Boss 生成倒计时（BossWave 延迟期间）
	EquipText = CreateLabel(TEXT(""), 12, SkipColor, true);
	EquipText->SetVisibility(ESlateVisibility::Collapsed);
	UVerticalBoxSlot* EquipSlot = Column->AddChildToVerticalBox(EquipText);
	EquipSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	EquipSlot->SetHorizontalAlignment(HAlign_Left);

	BossSpawnText = CreateLabel(TEXT(""), 12, FLinearColor(1.f, 0.5f, 0.35f), true);
	BossSpawnText->SetVisibility(ESlateVisibility::Collapsed);
	UVerticalBoxSlot* BossSpawnSlot = Column->AddChildToVerticalBox(BossSpawnText);
	BossSpawnSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	BossSpawnSlot->SetHorizontalAlignment(HAlign_Left);

	//D2-2：获得刻印/残响提示行
	NoticeText = CreateLabel(TEXT(""), 12, FLinearColor(0.6f, 1.f, 0.6f), true);
	NoticeText->SetVisibility(ESlateVisibility::Collapsed);
	UVerticalBoxSlot* NoticeSlot = Column->AddChildToVerticalBox(NoticeText);
	NoticeSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	NoticeSlot->SetHorizontalAlignment(HAlign_Left);
}

void UC_CombatHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();

	AttackCooldownTags.Reset();
	SkillCooldownTags.Reset();
	MoveCooldownTags.Reset();
	AttackCooldownTags.AddTag(CTags::Cooldowns::Attack);
	SkillCooldownTags.AddTag(CTags::Cooldowns::Skill);
	MoveCooldownTags.AddTag(CTags::Cooldowns::Move);

	if (AC_GameState* GameState = GetGlyphGameState())
	{
		GameState->OnFlowChanged.AddUniqueDynamic(this, &UC_CombatHUDWidget::HandleFlowChanged);
		GameState->OnPheromoneChanged.AddUniqueDynamic(this, &UC_CombatHUDWidget::HandlePheromoneChanged);
	}
	else
	{
		UE_LOG(LogGlyph, Warning, TEXT("CombatHUD: C_GameState not found; flow/pheromone updates disabled"));
	}

	RefreshAll();

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(RefreshTimerHandle,
			FTimerDelegate::CreateUObject(this, &UC_CombatHUDWidget::RefreshAll), 0.1f, true);
	}

	const AC_GameState* GameState = GetGlyphGameState();
	const FString PhaseName = GameState ? GetHUDPhaseName(GameState->GetCurrentPhase()) : TEXT("None");
	UE_LOG(LogGlyph, Log, TEXT("CombatHUD constructed: Player=%s Layer=%d Phase=%s"),
		*GetNameSafe(GetPlayerCharacter()), GameState ? GameState->GetCurrentLayer() : 0, *PhaseName);
}

void UC_CombatHUDWidget::NativeDestruct()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RefreshTimerHandle);
		World->GetTimerManager().ClearTimer(NoticeTimerHandle);
	}

	if (AC_GameState* GameState = GetGlyphGameState())
	{
		GameState->OnFlowChanged.RemoveDynamic(this, &UC_CombatHUDWidget::HandleFlowChanged);
		GameState->OnPheromoneChanged.RemoveDynamic(this, &UC_CombatHUDWidget::HandlePheromoneChanged);
	}

	Super::NativeDestruct();
}

void UC_CombatHUDWidget::HandleFlowChanged(EGamePhase NewPhase, int32 NewLayer)
{
	UE_LOG(LogGlyph, Log, TEXT("CombatHUD flow: Layer=%d Phase=%s"), NewLayer, *GetHUDPhaseName(NewPhase));
	RefreshFlow();
	RefreshEnemies();
}

void UC_CombatHUDWidget::HandlePheromoneChanged()
{
	RefreshPheromone();
}

void UC_CombatHUDWidget::ShowNotice(const FString& Message, float Duration)
{
	if (!IsValid(NoticeText))return;

	NoticeText->SetText(FText::FromString(Message));
	NoticeText->SetVisibility(ESlateVisibility::Visible);

	UWorld* World = GetWorld();
	if (!IsValid(World))return;

	World->GetTimerManager().ClearTimer(NoticeTimerHandle);
	if (Duration > 0.f)
	{
		World->GetTimerManager().SetTimer(NoticeTimerHandle,
			FTimerDelegate::CreateUObject(this, &ThisClass::ClearNotice), Duration, false);
	}

	UE_LOG(LogGlyph, Log, TEXT("CombatHUD notice: %s"), *Message);
}

void UC_CombatHUDWidget::ClearNotice()
{
	if (IsValid(NoticeText))NoticeText->SetVisibility(ESlateVisibility::Collapsed);
}

void UC_CombatHUDWidget::RefreshAll()
{
	RefreshFlow();
	RefreshHealthAndCooldowns();
	RefreshEnemies();
	RefreshPheromone();
}

void UC_CombatHUDWidget::RefreshFlow()
{
	const AC_GameState* GameState = GetGlyphGameState();
	const AC_GameMode* GameMode = GetGlyphGameMode();
	const int32 Layer = GameState ? GameState->GetCurrentLayer() : 1;
	const EGamePhase Phase = GameState ? GameState->GetCurrentPhase() : EGamePhase::None;
	const int32 LayerCount = GameMode ? GameMode->GetLayerCount() : 1;

	if (IsValid(FlowText))
	{
		FlowText->SetText(FText::FromString(FString::Printf(TEXT("Layer %d/%d  %s"), Layer, LayerCount, *GetHUDPhaseName(Phase))));
	}

	if (IsValid(SkipText))
	{
		SkipText->SetVisibility(Phase == EGamePhase::BossTransition
			? ESlateVisibility::Visible
			: ESlateVisibility::Collapsed);
	}

	//流程控制：装配刻印倒计时（打开刻印库时暂停计时）
	if (IsValid(EquipText))
	{
		if (Phase == EGamePhase::Equip && IsValid(GameMode))
		{
			EquipText->SetText(FText::FromString(FString::Printf(
				TEXT("装配刻印：%.1fs · 按 Tab 打开刻印库装配（打开时暂停计时）"),
				GameMode->GetEquipRemainingSeconds())));
			EquipText->SetVisibility(ESlateVisibility::Visible);
		}
		else
		{
			EquipText->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	//流程控制：Boss 生成倒计时（视角转场后 3s 才生成 Boss）
	if (IsValid(BossSpawnText))
	{
		if (Phase == EGamePhase::BossWave && IsValid(GameMode) && GameMode->IsBossSpawnPending())
		{
			BossSpawnText->SetText(FText::FromString(FString::Printf(
				TEXT("Boss 即将出现：%.1fs"), GameMode->GetBossSpawnRemainingSeconds())));
			BossSpawnText->SetVisibility(ESlateVisibility::Visible);
		}
		else
		{
			BossSpawnText->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
}

void UC_CombatHUDWidget::RefreshHealthAndCooldowns()
{
	const AC_PlayerCharacter* Character = GetPlayerCharacter();
	UC_AttributeSet* AttributeSet = IsValid(Character) ? Cast<UC_AttributeSet>(Character->GetAttributeSet()) : nullptr;
	const float Health = IsValid(AttributeSet) ? AttributeSet->GetHealth() : 0.f;
	const float MaxHealth = IsValid(AttributeSet) ? AttributeSet->GetMaxHealth() : 0.f;

	if (IsValid(HealthBar))
	{
		HealthBar->SetPercent(MaxHealth > 0.f ? FMath::Clamp(Health / MaxHealth, 0.f, 1.f) : 0.f);
	}
	if (IsValid(HealthValueText))
	{
		HealthValueText->SetText(FText::FromString(FString::Printf(TEXT("%.0f/%.0f"), Health, MaxHealth)));
	}

	//移速/体力：STA 体力条
	const float Stamina = IsValid(Character) ? Character->GetStamina() : 0.f;
	const float MaxStamina = IsValid(Character) ? Character->GetMaxStamina() : 0.f;
	if (IsValid(StaminaBar))
	{
		StaminaBar->SetPercent(MaxStamina > 0.f ? FMath::Clamp(Stamina / MaxStamina, 0.f, 1.f) : 0.f);
	}
	if (IsValid(StaminaValueText))
	{
		StaminaValueText->SetText(FText::FromString(FString::Printf(TEXT("%.0f/%.0f"), Stamina, MaxStamina)));
	}

	UAbilitySystemComponent* ASC = IsValid(Character) ? Character->GetAbilitySystemComponent() : nullptr;
	RefreshCooldown(ASC, AttackCooldownTags, AttackCooldownBar, AttackCooldownText);
	RefreshCooldown(ASC, SkillCooldownTags, SkillCooldownBar, SkillCooldownText);
	RefreshCooldown(ASC, MoveCooldownTags, MoveCooldownBar, MoveCooldownText);
}

void UC_CombatHUDWidget::RefreshCooldown(UAbilitySystemComponent* ASC, const FGameplayTagContainer& CooldownTags,
	UProgressBar* Bar, UTextBlock* ValueText)
{
	float TimeRemaining = 0.f;
	float CooldownDuration = 0.f;

	//与 UGameplayAbility::GetCooldownTimeRemainingAndDuration 相同的查询：
	//匹配冷却 GE 授予的标签，取剩余时间最长的一条
	if (IsValid(ASC) && !CooldownTags.IsEmpty())
	{
		const FGameplayEffectQuery Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(CooldownTags);
		const TArray<TPair<float, float>> DurationAndTimeRemaining = ASC->GetActiveEffectsTimeRemainingAndDuration(Query);

		for (const TPair<float, float>& Entry : DurationAndTimeRemaining)
		{
			if (Entry.Key > TimeRemaining)
			{
				TimeRemaining = Entry.Key;
				CooldownDuration = Entry.Value;
			}
		}
	}

	const bool bOnCooldown = TimeRemaining > 0.f && CooldownDuration > 0.f;

	if (IsValid(Bar))
	{
		Bar->SetPercent(bOnCooldown ? FMath::Clamp(1.f - TimeRemaining / CooldownDuration, 0.f, 1.f) : 1.f);
	}
	if (IsValid(ValueText))
	{
		ValueText->SetText(FText::FromString(bOnCooldown
			? FString::Printf(TEXT("%.1fs"), TimeRemaining)
			: FString(TEXT("Ready"))));
	}
}

void UC_CombatHUDWidget::RefreshEnemies()
{
	const AC_GameMode* GameMode = GetGlyphGameMode();
	const AC_GameState* GameState = GetGlyphGameState();
	const EGamePhase Phase = GameState ? GameState->GetCurrentPhase() : EGamePhase::None;

	if (IsValid(MobText))
	{
		if (IsValid(GameMode) && Phase == EGamePhase::MobWave)
		{
			MobText->SetText(FText::FromString(FString::Printf(TEXT("Mobs %d/%d"),
				GameMode->GetRemainingWaveEnemyCount(), GameMode->GetWaveSpawnedCount())));
			MobText->SetVisibility(ESlateVisibility::Visible);
		}
		else
		{
			MobText->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	AC_EnemyBase* Boss = IsValid(GameMode) ? GameMode->GetBossEnemy() : nullptr;
	const bool bShowBoss = IsValid(Boss) && Phase == EGamePhase::BossWave;

	if (IsValid(BossBox))
	{
		BossBox->SetVisibility(bShowBoss ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}

	if (bShowBoss)
	{
		UC_AttributeSet* BossAttributeSet = Cast<UC_AttributeSet>(Boss->GetAttributeSet());
		const float BossHealth = IsValid(BossAttributeSet) ? BossAttributeSet->GetHealth() : 0.f;
		const float BossMaxHealth = IsValid(BossAttributeSet) ? BossAttributeSet->GetMaxHealth() : 0.f;

		if (IsValid(BossHealthBar))
		{
			BossHealthBar->SetPercent(BossMaxHealth > 0.f ? FMath::Clamp(BossHealth / BossMaxHealth, 0.f, 1.f) : 0.f);
		}
		if (IsValid(BossHealthText))
		{
			BossHealthText->SetText(FText::FromString(FString::Printf(TEXT("%.0f/%.0f"), BossHealth, BossMaxHealth)));
		}

		//D3：体型/携带刻印与标签/词条/抗性
		if (IsValid(BossInfoText))
		{
			BossInfoText->SetText(FText::FromString(BuildBossInfo(Boss)));
		}
	}
}

void UC_CombatHUDWidget::RefreshPheromone()
{
	const AC_GameState* GameState = GetGlyphGameState();
	RefreshPheromoneRow(GameState, EGlyphAttribute::Fire, FirePheromoneBar, FirePheromoneText);
	RefreshPheromoneRow(GameState, EGlyphAttribute::Water, WaterPheromoneBar, WaterPheromoneText);
	RefreshPheromoneRow(GameState, EGlyphAttribute::Wind, WindPheromoneBar, WindPheromoneText);
	RefreshPheromoneRow(GameState, EGlyphAttribute::Soil, SoilPheromoneBar, SoilPheromoneText);
}

void UC_CombatHUDWidget::RefreshPheromoneRow(const AC_GameState* GameState, EGlyphAttribute Attribute,
	UProgressBar* Bar, UTextBlock* ValueText)
{
	const float Amount = GameState ? GameState->GetPheromoneAmount(Attribute) : 0.f;
	const float Total = GameState ? GameState->GetPheromoneTotal() : 0.f;

	if (IsValid(Bar))
	{
		Bar->SetPercent(Total > 0.f ? FMath::Clamp(Amount / Total, 0.f, 1.f) : 0.f);
	}
	if (IsValid(ValueText))
	{
		ValueText->SetText(FText::FromString(FString::Printf(TEXT("%.1f"), Amount)));
	}
}

UTextBlock* UC_CombatHUDWidget::CreateLabel(const FString& Text, int32 FontSize, const FLinearColor& Color, bool bBold)
{
	UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>();
	Label->SetText(FText::FromString(Text));
	Label->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular")), FontSize));
	Label->SetColorAndOpacity(FSlateColor(Color));
	return Label;
}

UProgressBar* UC_CombatHUDWidget::AddBarRow(UVerticalBox* Column, const FString& Label, const FLinearColor& LabelColor,
	const FLinearColor& FillColor, float BarWidth, TObjectPtr<UTextBlock>& OutValueText)
{
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();

	UTextBlock* LabelText = CreateLabel(Label, 11, LabelColor);
	UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(LabelText);
	LabelSlot->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
	LabelSlot->SetVerticalAlignment(VAlign_Center);

	UProgressBar* Bar = WidgetTree->ConstructWidget<UProgressBar>();
	Bar->SetPercent(1.f);
	Bar->SetFillColorAndOpacity(FillColor);

	USizeBox* BarSizeBox = WidgetTree->ConstructWidget<USizeBox>();
	BarSizeBox->SetWidthOverride(BarWidth);
	BarSizeBox->SetHeightOverride(12.f);
	BarSizeBox->AddChild(Bar);
	UHorizontalBoxSlot* BarSlot = Row->AddChildToHorizontalBox(BarSizeBox);
	BarSlot->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
	BarSlot->SetVerticalAlignment(VAlign_Center);

	OutValueText = CreateLabel(TEXT("0"), 11, FLinearColor::White);

	USizeBox* ValueSizeBox = WidgetTree->ConstructWidget<USizeBox>();
	ValueSizeBox->SetWidthOverride(64.f);
	ValueSizeBox->AddChild(OutValueText);
	UHorizontalBoxSlot* ValueSlot = Row->AddChildToHorizontalBox(ValueSizeBox);
	ValueSlot->SetVerticalAlignment(VAlign_Center);

	UVerticalBoxSlot* RowSlot = Column->AddChildToVerticalBox(Row);
	RowSlot->SetPadding(FMargin(0.f, 1.f));
	RowSlot->SetHorizontalAlignment(HAlign_Left);

	return Bar;
}

AC_PlayerCharacter* UC_CombatHUDWidget::GetPlayerCharacter() const
{
	return Cast<AC_PlayerCharacter>(GetOwningPlayerPawn());
}

AC_GameState* UC_CombatHUDWidget::GetGlyphGameState() const
{
	if (UWorld* World = GetWorld())
	{
		return Cast<AC_GameState>(World->GetGameState());
	}
	return nullptr;
}

AC_GameMode* UC_CombatHUDWidget::GetGlyphGameMode() const
{
	return Cast<AC_GameMode>(UGameplayStatics::GetGameMode(this));
}
