// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameplayTagContainer.h"
#include "Glyph/C_GlyphBase.h"
#include "Map/C_GameFlow.h"
#include "TimerManager.h"
#include "C_CombatHUDWidget.generated.h"

class AC_EnemyBase;
class AC_GameMode;
class AC_GameState;
class AC_PlayerCharacter;
class UAbilitySystemComponent;
class UBorder;
class UHorizontalBox;
class UProgressBar;
class USizeBox;
class UTextBlock;
class UVerticalBox;

/**
 * D1-6：最小战斗 HUD。
 * 纯 C++ 构建控件树（引擎默认控件 + 纯色底），无需 WBP 资产。
 * 层/阶段/信息素走 GameState 事件；生命/冷却/波次/Boss 生命由 0.1s 计时器刷新。
 */
UCLASS()
class GLYPH_API UC_CombatHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	//D2-2：掉落/残响提示；持续 Duration 秒后自动折叠
	void ShowNotice(const FString& Message, float Duration = 3.f);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	virtual void NativeConstruct() override;

	virtual void NativeDestruct() override;

	UFUNCTION()
	void HandleFlowChanged(EGamePhase NewPhase, int32 NewLayer);

	UFUNCTION()
	void HandlePheromoneChanged();

private:
	void BuildWidgetTree();

	void RefreshAll();

	void RefreshFlow();

	void RefreshHealthAndCooldowns();

	void RefreshEnemies();

	void RefreshPheromone();

	void RefreshCooldown(UAbilitySystemComponent* ASC, const FGameplayTagContainer& CooldownTags,
		UProgressBar* Bar, UTextBlock* ValueText);

	void RefreshPheromoneRow(const AC_GameState* GameState, EGlyphAttribute Attribute,
		UProgressBar* Bar, UTextBlock* ValueText);

	UTextBlock* CreateLabel(const FString& Text, int32 FontSize, const FLinearColor& Color, bool bBold = false);

	void ClearNotice();

	//构建“标签 + 进度条 + 数值”一行并加入 Column；返回进度条，数值文本写入 OutValueText
	UProgressBar* AddBarRow(UVerticalBox* Column, const FString& Label, const FLinearColor& LabelColor,
		const FLinearColor& FillColor, float BarWidth, TObjectPtr<UTextBlock>& OutValueText);

	AC_PlayerCharacter* GetPlayerCharacter() const;

	AC_GameState* GetGlyphGameState() const;

	AC_GameMode* GetGlyphGameMode() const;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> HealthBar;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HealthValueText;

	//移速/体力：体力条（Shift 冲刺消耗）
	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> StaminaBar;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StaminaValueText;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> AttackCooldownBar;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> AttackCooldownText;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> SkillCooldownBar;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SkillCooldownText;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> MoveCooldownBar;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MoveCooldownText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> FlowText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MobText;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> FirePheromoneBar;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> FirePheromoneText;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> WaterPheromoneBar;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> WaterPheromoneText;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> WindPheromoneBar;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> WindPheromoneText;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> SoilPheromoneBar;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SoilPheromoneText;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> BossBox;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> BossHealthBar;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BossHealthText;

	//D3：Boss 体型/刻印/词条/抗性摘要
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BossInfoText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SkipText;

	//D2-2：获得刻印/残响提示
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NoticeText;

	//流程控制：装配刻印倒计时提示（Equip 阶段）
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> EquipText;

	//流程控制：Boss 生成倒计时提示（BossWave 延迟生成期间）
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BossSpawnText;

	FTimerHandle NoticeTimerHandle;

	FTimerHandle RefreshTimerHandle;

	FGameplayTagContainer AttackCooldownTags;

	FGameplayTagContainer SkillCooldownTags;

	FGameplayTagContainer MoveCooldownTags;
};
