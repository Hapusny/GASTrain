// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/C_UIComponent.h"
#include "UI/C_CombatHUDWidget.h"
#include "UI/C_GlyphAcquisitionDialogWidget.h"
#include "UI/C_GlyphCodexWidget.h"
#include "UI/C_GlyphDetailWidget.h"
#include "UI/C_GlyphEpiphanyWidget.h"
#include "UI/C_GlyphInitialPoolWidget.h"
#include "UI/C_GlyphInventoryWidget.h"
#include "UI/C_GlyphPresetWidget.h"
#include "UI/C_RunResultWidget.h"
#include "UI/C_StartScreenWidget.h"
#include "UI/C_TestRangeWidget.h"
#include "Player/C_PlayerCharacter.h"
#include "Glyph/C_GlyphInventoryComponent.h"
#include "GlyphLog.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Map/C_GameMode.h"
#include "Map/C_GameState.h"
#include "Test/C_TestRangeGameMode.h"
#include "TimerManager.h"

namespace
{
	FString GetUIFlowPhaseName(EGamePhase Phase)
	{
		const UEnum* PhaseEnum = StaticEnum<EGamePhase>();
		return IsValid(PhaseEnum) ? PhaseEnum->GetNameStringByValue(static_cast<int64>(Phase)) : TEXT("Unknown");
	}
}

UC_UIComponent::UC_UIComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	//D1-6：默认使用纯 C++ 构建的战斗 HUD
	CombatHUDWidgetClass = UC_CombatHUDWidget::StaticClass();

	//D2-2：重复/满库弹窗同样使用纯 C++ 控件树
	AcquisitionDialogWidgetClass = UC_GlyphAcquisitionDialogWidget::StaticClass();

	//D2-3：顿悟界面
	EpiphanyWidgetClass = UC_GlyphEpiphanyWidget::StaticClass();

	//D2-4：初始池与图鉴同样使用纯 C++ 控件树
	InitialPoolWidgetClass = UC_GlyphInitialPoolWidget::StaticClass();
	CodexWidgetClass = UC_GlyphCodexWidget::StaticClass();

	//D2-5：预设面板
	PresetWidgetClass = UC_GlyphPresetWidget::StaticClass();

	//D2-6：详情面板
	DetailWidgetClass = UC_GlyphDetailWidget::StaticClass();

	//流程控制：开始界面与死亡/通关结算界面
	StartScreenWidgetClass = UC_StartScreenWidget::StaticClass();
	RunResultWidgetClass = UC_RunResultWidget::StaticClass();

	//测试关卡：底部 6 格刻印编辑条
	TestRangeWidgetClass = UC_TestRangeWidget::StaticClass();
}

void UC_UIComponent::BeginPlay()
{
	Super::BeginPlay();
	AC_PlayerCharacter* Character = Cast<AC_PlayerCharacter>(GetOwner());
	if (!Character)return;

	APlayerController* PlayerController = Cast<APlayerController>(Character->GetController());

	//D1-6：战斗 HUD 独立于库存控件创建；未配置库存控件时也保留 HUD
	if (IsValid(PlayerController) && CombatHUDWidgetClass)
	{
		CombatHUDWidget = CreateWidget<UC_CombatHUDWidget>(PlayerController, CombatHUDWidgetClass);
		if (IsValid(CombatHUDWidget))CombatHUDWidget->AddToViewport(-10);
	}

	//绑定库存事件（包含 D2-2 获取流程）
	if (UC_GlyphInventoryComponent* Inventory = Character->GlyphInventoryComponent)
	{
		Inventory->OnGlyphInventoryChange.AddDynamic(this, &ThisClass::OnGlyphInventoryChanged);
		Inventory->OnGlyphTypeChange.AddDynamic(this, &ThisClass::OnGlyphTypeChanged);
		Inventory->OnGlyphAcquirePending.AddDynamic(this, &ThisClass::ShowAcquisitionDialog);
		Inventory->OnGlyphAcquireResolved.AddDynamic(this, &ThisClass::HideAcquisitionDialog);
		Inventory->OnGlyphAcquired.AddDynamic(this, &ThisClass::HandleGlyphAcquired);
		Inventory->OnGlyphResonance.AddDynamic(this, &ThisClass::HandleGlyphResonance);
	}

	//测试关卡：仅测试关卡 GameMode 下创建底部 6 格编辑条（正常流程不创建；初始池绑定只对 AC_GameMode 生效，测试关卡自然跳过）
	if (IsTestRangeMode() && IsValid(PlayerController) && TestRangeWidgetClass)
	{
		TestRangeWidget = CreateWidget<UC_TestRangeWidget>(PlayerController, TestRangeWidgetClass);
		if (IsValid(TestRangeWidget))
		{
			TestRangeWidget->Init(Character->GlyphInventoryComponent);
			TestRangeWidget->AddToViewport(5);
			TestRangeWidget->RefreshCells();
			UE_LOG(LogGlyph, Log, TEXT("TestRange widget created: class=%s"), *GetNameSafe(TestRangeWidgetClass.Get()));
		}
		else
		{
			UE_LOG(LogGlyph, Warning, TEXT("TestRange widget creation failed: class=%s"), *GetNameSafe(TestRangeWidgetClass.Get()));
		}
	}

	//D2-3：顿悟请求/结束
	if (AC_GameMode* GameMode = Cast<AC_GameMode>(UGameplayStatics::GetGameMode(this)))
	{
		GameMode->OnEpiphanyRequested.AddDynamic(this, &ThisClass::ShowEpiphanyDialog);
		GameMode->OnEpiphanyEnded.AddDynamic(this, &ThisClass::HideEpiphanyDialog);

		//D2-4：初始池完成事件；延迟 0.1 秒发起选择，避开 BeginPlay 顺序（玩家 BP 起手节点先执行）
		GameMode->OnInitialPoolResolved.AddUniqueDynamic(this, &ThisClass::HandleInitialPoolResolved);

		//流程控制：阶段变化驱动开始界面/初始池/结算界面/HUD
		if (UWorld* World = GetWorld())
		{
			if (AC_GameState* FlowGameState = Cast<AC_GameState>(World->GetGameState()))
			{
				FlowGameState->OnFlowChanged.AddUniqueDynamic(this, &ThisClass::HandleFlowChanged);
			}

			if (GameMode->GetCurrentPhase() == EGamePhase::StartScreen)
			{
				//已在开始界面（启动即 StartScreen）：稍后延迟显示，避开 BeginPlay 顺序
				HandleFlowChanged(EGamePhase::StartScreen, GameMode->GetCurrentLayer());
			}
			else
			{
				World->GetTimerManager().SetTimer(InitialPoolTimer,
					FTimerDelegate::CreateWeakLambda(this, [this]()
					{
						TryShowInitialPoolDialog();
					}), 0.1f, false);
			}
		}
	}

	//流程控制：开始界面/结算阶段先折叠 HUD
	UpdateHUDVisibility();

	//创建库存控件
	if (!GlyphInventoryWidgetClass || !IsValid(PlayerController))return;
	GlyphInventoryWidget = CreateWidget<UC_GlyphInventoryWidget>(PlayerController, GlyphInventoryWidgetClass);
}

void UC_UIComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (AC_GameState* FlowGameState = Cast<AC_GameState>(World->GetGameState()))
		{
			FlowGameState->OnFlowChanged.RemoveDynamic(this, &ThisClass::HandleFlowChanged);
		}
		World->GetTimerManager().ClearTimer(InitialPoolTimer);
		World->GetTimerManager().ClearTimer(StartScreenTimer);
	}

	Super::EndPlay(EndPlayReason);
}

void UC_UIComponent::HandleFlowChanged(EGamePhase NewPhase, int32 NewLayer)
{
	UE_LOG(LogGlyph, Log, TEXT("UI flow changed: Layer=%d Phase=%s"), NewLayer, *GetUIFlowPhaseName(NewPhase));

	if (NewPhase == EGamePhase::StartScreen)
	{
		UpdateHUDVisibility();
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(StartScreenTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				AC_GameMode* CurrentGameMode = Cast<AC_GameMode>(UGameplayStatics::GetGameMode(this));
				if (IsValid(CurrentGameMode) && CurrentGameMode->GetCurrentPhase() == EGamePhase::StartScreen)
				{
					ShowStartScreen();
				}
			}), 0.05f, false);
		}
		return;
	}

	//离开开始界面（进入循环按钮 / 调试 Glyph.EnterLoop / ForcePhase）→ 隐藏并恢复输入
	if (IsValid(StartScreenWidget) && StartScreenWidget->IsInViewport())
	{
		HideStartScreen();
	}

	if (NewPhase == EGamePhase::PlayerDeath || NewPhase == EGamePhase::Victory)
	{
		ShowRunResult(NewPhase == EGamePhase::Victory);
		return;
	}

	//离开结算阶段（调试 ForcePhase）→ 隐藏结算
	if (IsValid(RunResultWidget) && RunResultWidget->IsInViewport())
	{
		HideRunResult();
	}

	UpdateHUDVisibility();

	//第 1 层（尚未完成初始池的开局）延迟一点弹出初始池选择，避开 SetPhase 广播调用栈
	if (NewPhase == EGamePhase::LayerStart)
	{
		const AC_GameMode* GameMode = Cast<AC_GameMode>(UGameplayStatics::GetGameMode(this));
		if (IsValid(GameMode) && !GameMode->IsInitialPoolSelectionCompleted())
		{
			if (UWorld* World = GetWorld())
			{
				World->GetTimerManager().SetTimer(InitialPoolTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
				{
					TryShowInitialPoolDialog();
				}), 0.05f, false);
			}
		}
	}
}

void UC_UIComponent::HandleStartScreenAction(int32 ActionIndex)
{
	UE_LOG(LogGlyph, Log, TEXT("StartScreen action requested: %d"), ActionIndex);

	if (ActionIndex == 0)
	{
		//进入循环：阶段变化（StartScreen → LayerStart）驱动隐藏开始界面 / HUD / 初始池弹窗
		AC_GameMode* GameMode = Cast<AC_GameMode>(UGameplayStatics::GetGameMode(this));
		if (!IsValid(GameMode))
		{
			UE_LOG(LogGlyph, Warning, TEXT("StartScreen enter loop failed: C_GameMode not found"));
			return;
		}
		if (!GameMode->EnterLoop())
		{
			UE_LOG(LogGlyph, Warning, TEXT("StartScreen enter loop rejected: flow already running"));
		}
	}
	else if (ActionIndex == 1)
	{
		ShowCodex();
	}
	else if (ActionIndex == 2)
	{
		AC_GameMode* GameMode = Cast<AC_GameMode>(UGameplayStatics::GetGameMode(this));
		if (IsValid(GameMode))GameMode->SaveMetaProgress();

		AC_PlayerCharacter* Character = Cast<AC_PlayerCharacter>(GetOwner());
		APlayerController* PlayerController = IsValid(Character) ? Cast<APlayerController>(Character->GetController()) : nullptr;
		UE_LOG(LogGlyph, Log, TEXT("StartScreen quit requested"));
		UKismetSystemLibrary::QuitGame(this, PlayerController, EQuitPreference::Quit, false);
	}
}

void UC_UIComponent::ShowStartScreen()
{
	AC_PlayerCharacter* Character = Cast<AC_PlayerCharacter>(GetOwner());
	if (!IsValid(Character))return;

	AC_GameMode* GameMode = Cast<AC_GameMode>(UGameplayStatics::GetGameMode(this));
	APlayerController* PlayerController = Cast<APlayerController>(Character->GetController());
	if (!IsValid(GameMode) || !IsValid(PlayerController))return;

	if (IsValid(StartScreenWidget) && StartScreenWidget->IsInViewport())
	{
		StartScreenWidget->RefreshDialog();
		return;
	}

	if (!IsValid(StartScreenWidget))
	{
		if (!StartScreenWidgetClass)
		{
			UE_LOG(LogGlyph, Warning, TEXT("StartScreen UI unavailable: widget class is not configured"));
			return;
		}

		StartScreenWidget = CreateWidget<UC_StartScreenWidget>(PlayerController, StartScreenWidgetClass);
		if (!IsValid(StartScreenWidget))
		{
			UE_LOG(LogGlyph, Warning, TEXT("StartScreen UI unavailable: failed to create widget"));
			return;
		}
		StartScreenWidget->OnActionRequested.AddUniqueDynamic(this, &ThisClass::HandleStartScreenAction);
	}

	StartScreenWidget->SetGameMode(GameMode);
	//流程控制：z=15 位于战斗 HUD(-10) 之上、所有模态弹窗(图鉴 22 / 初始池 22 / 结算 25 等)之下，图鉴可叠在开始界面上方
	StartScreenWidget->AddToViewport(15);
	StartScreenWidget->RefreshDialog();

	if (!UGameplayStatics::IsGamePaused(this) && UGameplayStatics::SetGamePaused(this, true))
	{
		bPausedByStartScreen = true;
	}

	PlayerController->SetShowMouseCursor(true);
	FInputModeGameAndUI InputMode;
	PlayerController->SetInputMode(InputMode);
	SetMenuSidePanelsVisible(false);
	UpdateHUDVisibility();

	UE_LOG(LogGlyph, Log, TEXT("StartScreen shown: Paused=%s"), bPausedByStartScreen ? TEXT("true") : TEXT("false"));
}

void UC_UIComponent::HideStartScreen()
{
	if (IsValid(StartScreenWidget) && StartScreenWidget->IsInViewport())
	{
		StartScreenWidget->RemoveFromParent();
	}

	if (bPausedByStartScreen)
	{
		UGameplayStatics::SetGamePaused(this, false);
		bPausedByStartScreen = false;
	}

	RestoreGameplayInput();
	UpdateHUDVisibility();
	UE_LOG(LogGlyph, Log, TEXT("StartScreen hidden"));
}

void UC_UIComponent::ShowRunResult(bool bVictory)
{
	AC_PlayerCharacter* Character = Cast<AC_PlayerCharacter>(GetOwner());
	if (!IsValid(Character))return;

	AC_GameMode* GameMode = Cast<AC_GameMode>(UGameplayStatics::GetGameMode(this));
	APlayerController* PlayerController = Cast<APlayerController>(Character->GetController());
	if (!IsValid(GameMode) || !IsValid(PlayerController))return;

	//结算前关掉可能开着的图鉴 / 库存 / 预设 / 详情
	if (IsValid(CodexWidget) && CodexWidget->IsInViewport())
	{
		HideCodex();
	}
	if (GetWidgetState())
	{
		CloseWidget();
	}
	SetMenuSidePanelsVisible(false);

	if (!IsValid(RunResultWidget))
	{
		if (!RunResultWidgetClass)
		{
			UE_LOG(LogGlyph, Warning, TEXT("RunResult UI unavailable: widget class is not configured"));
			return;
		}

		RunResultWidget = CreateWidget<UC_RunResultWidget>(PlayerController, RunResultWidgetClass);
		if (!IsValid(RunResultWidget))
		{
			UE_LOG(LogGlyph, Warning, TEXT("RunResult UI unavailable: failed to create widget"));
			return;
		}
	}

	RunResultWidget->SetGameMode(GameMode);
	if (!RunResultWidget->IsInViewport())RunResultWidget->AddToViewport(25);
	RunResultWidget->RefreshDialog();

	if (!UGameplayStatics::IsGamePaused(this) && UGameplayStatics::SetGamePaused(this, true))
	{
		bPausedByRunResult = true;
	}

	PlayerController->SetShowMouseCursor(true);
	FInputModeGameAndUI InputMode;
	PlayerController->SetInputMode(InputMode);
	UpdateHUDVisibility();

	UE_LOG(LogGlyph, Log, TEXT("RunResult shown: Victory=%s Paused=%s"),
		bVictory ? TEXT("true") : TEXT("false"), bPausedByRunResult ? TEXT("true") : TEXT("false"));
}

void UC_UIComponent::HideRunResult()
{
	if (IsValid(RunResultWidget) && RunResultWidget->IsInViewport())
	{
		RunResultWidget->RemoveFromParent();
	}

	if (bPausedByRunResult)
	{
		UGameplayStatics::SetGamePaused(this, false);
		bPausedByRunResult = false;
	}

	RestoreGameplayInput();
	UpdateHUDVisibility();
	UE_LOG(LogGlyph, Log, TEXT("RunResult hidden"));
}

void UC_UIComponent::UpdateHUDVisibility()
{
	if (!IsValid(CombatHUDWidget))return;

	const AC_GameMode* GameMode = Cast<AC_GameMode>(UGameplayStatics::GetGameMode(this));
	const EGamePhase Phase = IsValid(GameMode) ? GameMode->GetCurrentPhase() : EGamePhase::None;
	const bool bHide = Phase == EGamePhase::StartScreen
		|| Phase == EGamePhase::PlayerDeath
		|| Phase == EGamePhase::Victory;
	CombatHUDWidget->SetVisibility(bHide ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
}

bool UC_UIComponent::IsAnyModalOpen() const
{
	return (IsValid(StartScreenWidget) && StartScreenWidget->IsInViewport())
		|| (IsValid(RunResultWidget) && RunResultWidget->IsInViewport())
		|| (IsValid(InitialPoolWidget) && InitialPoolWidget->IsInViewport())
		|| (IsValid(AcquisitionDialogWidget) && AcquisitionDialogWidget->IsInViewport())
		|| (IsValid(EpiphanyWidget) && EpiphanyWidget->IsInViewport())
		|| (IsValid(CodexWidget) && CodexWidget->IsInViewport());
}

void UC_UIComponent::TryShowInitialPoolDialog()
{
	AC_GameMode* GameMode = Cast<AC_GameMode>(UGameplayStatics::GetGameMode(this));
	if (!IsValid(GameMode))
	{
		UE_LOG(LogGlyph, Warning, TEXT("Initial pool dialog skipped: C_GameMode not found"));
		return;
	}

	//流程控制：还在开始界面时不弹初始池；等进入循环（LayerStart）后再弹
	if (GameMode->GetCurrentPhase() == EGamePhase::StartScreen)
	{
		UE_LOG(LogGlyph, Verbose, TEXT("Initial pool dialog skipped: start screen is active"));
		return;
	}

	if (GameMode->IsInitialPoolSelectionCompleted())
	{
		UE_LOG(LogGlyph, Verbose, TEXT("Initial pool dialog skipped: already completed"));
		return;
	}

	if (!GameMode->BeginInitialPoolSelection())return;

	ShowInitialPoolDialog();
}

void UC_UIComponent::ShowInitialPoolDialog()
{
	AC_PlayerCharacter* Character = Cast<AC_PlayerCharacter>(GetOwner());
	if (!IsValid(Character))return;

	AC_GameMode* GameMode = Cast<AC_GameMode>(UGameplayStatics::GetGameMode(this));
	if (!IsValid(GameMode))return;

	APlayerController* PlayerController = Cast<APlayerController>(Character->GetController());
	if (!IsValid(PlayerController))return;

	if (IsValid(InitialPoolWidget) && InitialPoolWidget->IsInViewport())return;

	if (!IsValid(InitialPoolWidget))
	{
		if (!InitialPoolWidgetClass)
		{
			UE_LOG(LogGlyph, Warning, TEXT("Initial pool UI unavailable: widget class is not configured"));
			return;
		}

		InitialPoolWidget = CreateWidget<UC_GlyphInitialPoolWidget>(PlayerController, InitialPoolWidgetClass);
		if (!IsValid(InitialPoolWidget))
		{
			UE_LOG(LogGlyph, Warning, TEXT("Initial pool UI unavailable: failed to create widget"));
			return;
		}
	}

	InitialPoolWidget->SetGameMode(GameMode);
	InitialPoolWidget->AddToViewport(22);
	InitialPoolWidget->RefreshDialog();

	if (!UGameplayStatics::IsGamePaused(this) && UGameplayStatics::SetGamePaused(this, true))
	{
		bPausedByInitialPool = true;
	}

	PlayerController->SetShowMouseCursor(true);
	FInputModeGameAndUI InputMode;
	PlayerController->SetInputMode(InputMode);

	//D2-5：模态弹窗期间隐藏预设面板
	SetMenuSidePanelsVisible(false);

	UE_LOG(LogGlyph, Log, TEXT("Initial pool dialog shown: Paused=%s"),
		bPausedByInitialPool ? TEXT("true") : TEXT("false"));
}

void UC_UIComponent::HandleInitialPoolResolved()
{
	if (IsValid(InitialPoolWidget) && InitialPoolWidget->IsInViewport())
	{
		InitialPoolWidget->RemoveFromParent();
	}

	if (bPausedByInitialPool)
	{
		UGameplayStatics::SetGamePaused(this, false);
		bPausedByInitialPool = false;
	}

	RestoreGameplayInput();
	SetMenuSidePanelsVisible(IsValid(GlyphInventoryWidget) && GlyphInventoryWidget->IsInViewport());
	UE_LOG(LogGlyph, Log, TEXT("Initial pool dialog hidden"));
}

void UC_UIComponent::ToggleCodex()
{
	if (IsValid(CodexWidget) && CodexWidget->IsInViewport())
	{
		HideCodex();
	}
	else
	{
		ShowCodex();
	}
}

void UC_UIComponent::ShowCodex()
{
	AC_PlayerCharacter* Character = Cast<AC_PlayerCharacter>(GetOwner());
	if (!IsValid(Character))return;

	APlayerController* PlayerController = Cast<APlayerController>(Character->GetController());
	if (!IsValid(PlayerController))return;

	const bool bOtherModalOpen =
		(IsValid(InitialPoolWidget) && InitialPoolWidget->IsInViewport())
		|| (IsValid(AcquisitionDialogWidget) && AcquisitionDialogWidget->IsInViewport())
		|| (IsValid(EpiphanyWidget) && EpiphanyWidget->IsInViewport())
		|| (IsValid(RunResultWidget) && RunResultWidget->IsInViewport());
	if (bOtherModalOpen)
	{
		UE_LOG(LogGlyph, Warning, TEXT("Codex rejected: another modal dialog is open"));
		return;
	}

	if (IsValid(CodexWidget) && CodexWidget->IsInViewport())return;

	if (!IsValid(CodexWidget))
	{
		if (!CodexWidgetClass)
		{
			UE_LOG(LogGlyph, Warning, TEXT("Codex UI unavailable: widget class is not configured"));
			return;
		}

		CodexWidget = CreateWidget<UC_GlyphCodexWidget>(PlayerController, CodexWidgetClass);
		if (!IsValid(CodexWidget))
		{
			UE_LOG(LogGlyph, Warning, TEXT("Codex UI unavailable: failed to create widget"));
			return;
		}
		CodexWidget->OnCloseRequested.AddUniqueDynamic(this, &ThisClass::HideCodex);
	}

	CodexWidget->SetGameMode(Cast<AC_GameMode>(UGameplayStatics::GetGameMode(this)));
	CodexWidget->SetInventory(Character->GlyphInventoryComponent);
	CodexWidget->AddToViewport(22);
	CodexWidget->RefreshDialog();

	if (!UGameplayStatics::IsGamePaused(this) && UGameplayStatics::SetGamePaused(this, true))
	{
		bPausedByCodex = true;
	}

	PlayerController->SetShowMouseCursor(true);
	FInputModeGameAndUI InputMode;
	PlayerController->SetInputMode(InputMode);

	//D2-5：模态弹窗期间隐藏预设面板
	SetMenuSidePanelsVisible(false);

	UE_LOG(LogGlyph, Log, TEXT("Codex shown: Paused=%s"), bPausedByCodex ? TEXT("true") : TEXT("false"));
}

void UC_UIComponent::HideCodex()
{
	if (IsValid(CodexWidget) && CodexWidget->IsInViewport())
	{
		CodexWidget->RemoveFromParent();
	}

	if (bPausedByCodex)
	{
		UGameplayStatics::SetGamePaused(this, false);
		bPausedByCodex = false;
	}

	RestoreGameplayInput();
	SetMenuSidePanelsVisible(IsValid(GlyphInventoryWidget) && GlyphInventoryWidget->IsInViewport());

	//流程控制：图鉴可能清理了存档；若开始界面还在，刷新其元进度摘要
	if (IsValid(StartScreenWidget) && StartScreenWidget->IsInViewport())
	{
		StartScreenWidget->RefreshDialog();
	}

	UE_LOG(LogGlyph, Log, TEXT("Codex hidden"));
}

void UC_UIComponent::RestoreGameplayInput()
{
	AC_PlayerCharacter* Character = Cast<AC_PlayerCharacter>(GetOwner());
	APlayerController* PlayerController = IsValid(Character)
		? Cast<APlayerController>(Character->GetController())
		: nullptr;
	if (!IsValid(PlayerController))return;

	//流程控制：模态界面（开始界面/结算/图鉴/初始池/获取/顿悟）或库存界面仍打开时保持 GameAndUI，否则恢复游戏输入
	const bool bModalOpen = IsAnyModalOpen();
	const bool bInventoryOpen = IsValid(GlyphInventoryWidget) && GlyphInventoryWidget->IsInViewport();
	const bool bKeepUI = bModalOpen || bInventoryOpen;
	PlayerController->SetShowMouseCursor(bKeepUI);
	if (bKeepUI)
	{
		FInputModeGameAndUI InputMode;
		PlayerController->SetInputMode(InputMode);
	}
	else
	{
		FInputModeGameOnly InputMode;
		PlayerController->SetInputMode(InputMode);
	}
}

bool UC_UIComponent::GetWidgetState()
{
	const bool bInventoryOpen = IsValid(GlyphInventoryWidget) && GlyphInventoryWidget->IsInViewport();
	const bool bPresetOpen = IsValid(PresetWidget) && PresetWidget->IsInViewport();
	const bool bDetailOpen = IsValid(DetailWidget) && DetailWidget->IsInViewport();
	return bInventoryOpen || bPresetOpen || bDetailOpen;
}

void UC_UIComponent::ShowWidget()
{
	AC_PlayerCharacter* Character = Cast<AC_PlayerCharacter>(GetOwner());
	APlayerController* PlayerController = IsValid(Character)
		? Cast<APlayerController>(Character->GetController())
		: nullptr;

	if (IsValid(GlyphInventoryWidget) && !GlyphInventoryWidget->IsInViewport())
	{
		GlyphInventoryWidget->AddToViewport();
	}

	if (!IsValid(PlayerController) || !IsValid(Character))return;

	//D2-5：预设面板与库存菜单同开同关
	if (PresetWidgetClass)
	{
		if (!IsValid(PresetWidget))
		{
			PresetWidget = CreateWidget<UC_GlyphPresetWidget>(PlayerController, PresetWidgetClass);
		}

		if (IsValid(PresetWidget))
		{
			PresetWidget->SetInventory(Character->GlyphInventoryComponent);
			if (!PresetWidget->IsInViewport())PresetWidget->AddToViewport(1);
			PresetWidget->Refresh();
		}
	}

	//D2-6：详情面板与库存菜单同开同关
	if (DetailWidgetClass)
	{
		if (!IsValid(DetailWidget))
		{
			DetailWidget = CreateWidget<UC_GlyphDetailWidget>(PlayerController, DetailWidgetClass);
		}

		if (IsValid(DetailWidget))
		{
			DetailWidget->SetInventory(Character->GlyphInventoryComponent);
			if (!DetailWidget->IsInViewport())DetailWidget->AddToViewport(1);
			DetailWidget->Refresh();
		}
	}
}

void UC_UIComponent::CloseWidget()
{
	if (IsValid(GlyphInventoryWidget) && GlyphInventoryWidget->IsInViewport())
	{
		GlyphInventoryWidget->RemoveFromParent();
	}

	if (IsValid(PresetWidget) && PresetWidget->IsInViewport())
	{
		PresetWidget->RemoveFromParent();
	}

	if (IsValid(DetailWidget) && DetailWidget->IsInViewport())
	{
		DetailWidget->RemoveFromParent();
	}
}

void UC_UIComponent::SetMenuSidePanelsVisible(bool bVisible)
{
	if (IsValid(PresetWidget))
	{
		if (bVisible && !PresetWidget->IsInViewport())
		{
			PresetWidget->AddToViewport(1);
			PresetWidget->Refresh();
		}
		else if (!bVisible && PresetWidget->IsInViewport())
		{
			PresetWidget->RemoveFromParent();
		}
	}

	if (IsValid(DetailWidget))
	{
		if (bVisible && !DetailWidget->IsInViewport())
		{
			DetailWidget->AddToViewport(1);
			DetailWidget->Refresh();
		}
		else if (!bVisible && DetailWidget->IsInViewport())
		{
			DetailWidget->RemoveFromParent();
		}
	}
}

void UC_UIComponent::OnGlyphInventoryChanged(bool bAdded, FName GlyphName)
{
	if (!GlyphInventoryWidget)return;
	GlyphInventoryWidget->GlyphInventoryChanged(bAdded, GlyphName);
}

void UC_UIComponent::OnGlyphTypeChanged(EGlyphType NewType, FName GlyphName,EGlyphType OldType)
{
	if (!GlyphInventoryWidget)return;
	GlyphInventoryWidget->GlyphTypeChanged(NewType, GlyphName,OldType);
}

void UC_UIComponent::ShowAcquisitionDialog()
{
	AC_PlayerCharacter* Character = Cast<AC_PlayerCharacter>(GetOwner());
	if (!IsValid(Character))return;

	UC_GlyphInventoryComponent* Inventory = Character->GlyphInventoryComponent;
	if (!IsValid(Inventory) || !Inventory->HasPendingAcquisition())return;

	APlayerController* PlayerController = Cast<APlayerController>(Character->GetController());
	if (!IsValid(PlayerController))return;

	if (!IsValid(AcquisitionDialogWidget))
	{
		if (!AcquisitionDialogWidgetClass)
		{
			UE_LOG(LogGlyph, Warning, TEXT("Acquisition dialog unavailable: widget class is not configured"));
			return;
		}

		AcquisitionDialogWidget = CreateWidget<UC_GlyphAcquisitionDialogWidget>(PlayerController, AcquisitionDialogWidgetClass);
		if (!IsValid(AcquisitionDialogWidget))
		{
			UE_LOG(LogGlyph, Warning, TEXT("Acquisition dialog unavailable: failed to create widget"));
			return;
		}
	}

	AcquisitionDialogWidget->SetInventory(Inventory);
	//D2 修复：控件树在 AddToViewport/TakeWidget 时才构建，必须先入视口再刷新
	AcquisitionDialogWidget->AddToViewport(20);
	AcquisitionDialogWidget->RefreshDialog();

	//D2-2：必须抉择的弹窗暂停游戏，避免选择期间被攻击
	if (!UGameplayStatics::IsGamePaused(this) && UGameplayStatics::SetGamePaused(this, true))
	{
		bPausedByDialog = true;
	}

	PlayerController->SetShowMouseCursor(true);
	FInputModeGameAndUI InputMode;
	PlayerController->SetInputMode(InputMode);

	//D2-5：模态弹窗期间隐藏预设面板
	SetMenuSidePanelsVisible(false);

	UE_LOG(LogGlyph, Log, TEXT("Acquisition dialog shown: Reason=%d Paused=%s"),
		static_cast<int32>(Inventory->GetPendingReason()), bPausedByDialog ? TEXT("true") : TEXT("false"));
}

void UC_UIComponent::HideAcquisitionDialog()
{
	if (IsValid(AcquisitionDialogWidget) && AcquisitionDialogWidget->IsInViewport())
	{
		AcquisitionDialogWidget->RemoveFromParent();
	}

	if (bPausedByDialog)
	{
		UGameplayStatics::SetGamePaused(this, false);
		bPausedByDialog = false;
	}

	RestoreGameplayInput();

	//D2-5：库存界面仍打开时恢复预设面板
	SetMenuSidePanelsVisible(IsValid(GlyphInventoryWidget) && GlyphInventoryWidget->IsInViewport());

	UE_LOG(LogGlyph, Log, TEXT("Acquisition dialog hidden"));
}

void UC_UIComponent::HandleGlyphAcquired(FName GlyphID, int32 Level)
{
	if (IsValid(CombatHUDWidget))
	{
		CombatHUDWidget->ShowNotice(FString::Printf(TEXT("获得刻印：%s Lv%d"), *GlyphID.ToString(), Level));
	}
}

void UC_UIComponent::HandleGlyphResonance(FName GlyphID, int32 Amount)
{
	if (IsValid(CombatHUDWidget))
	{
		CombatHUDWidget->ShowNotice(FString::Printf(TEXT("残响 +%d：%s"), Amount, *GlyphID.ToString()));
	}
}

void UC_UIComponent::ShowEpiphanyDialog(bool bLayerEnd)
{
	AC_PlayerCharacter* Character = Cast<AC_PlayerCharacter>(GetOwner());
	if (!IsValid(Character))return;

	UC_GlyphInventoryComponent* Inventory = Character->GlyphInventoryComponent;
	if (!IsValid(Inventory))return;

	APlayerController* PlayerController = Cast<APlayerController>(Character->GetController());
	if (!IsValid(PlayerController))return;

	if (!IsValid(EpiphanyWidget))
	{
		if (!EpiphanyWidgetClass)
		{
			UE_LOG(LogGlyph, Warning, TEXT("Epiphany UI unavailable: widget class is not configured"));
			return;
		}

		EpiphanyWidget = CreateWidget<UC_GlyphEpiphanyWidget>(PlayerController, EpiphanyWidgetClass);
		if (!IsValid(EpiphanyWidget))
		{
			UE_LOG(LogGlyph, Warning, TEXT("Epiphany UI unavailable: failed to create widget"));
			return;
		}
	}

	EpiphanyWidget->SetInventory(Inventory);
	EpiphanyWidget->SetLayerEnd(bLayerEnd);
	//D2 修复：控件树在 AddToViewport/TakeWidget 时才构建，必须先入视口再刷新
	EpiphanyWidget->AddToViewport(21);
	EpiphanyWidget->RefreshDialog();

	if (!UGameplayStatics::IsGamePaused(this) && UGameplayStatics::SetGamePaused(this, true))
	{
		bPausedByEpiphany = true;
	}

	PlayerController->SetShowMouseCursor(true);
	FInputModeGameAndUI InputMode;
	PlayerController->SetInputMode(InputMode);

	//D2-5：模态弹窗期间隐藏预设面板
	SetMenuSidePanelsVisible(false);

	UE_LOG(LogGlyph, Log, TEXT("Epiphany dialog shown: LayerEnd=%s Paused=%s"),
		bLayerEnd ? TEXT("true") : TEXT("false"), bPausedByEpiphany ? TEXT("true") : TEXT("false"));
}

void UC_UIComponent::HideEpiphanyDialog()
{
	if (IsValid(EpiphanyWidget) && EpiphanyWidget->IsInViewport())
	{
		EpiphanyWidget->RemoveFromParent();
	}

	if (bPausedByEpiphany)
	{
		UGameplayStatics::SetGamePaused(this, false);
		bPausedByEpiphany = false;
	}

	RestoreGameplayInput();

	//D2-5：库存界面仍打开时恢复预设面板
	SetMenuSidePanelsVisible(IsValid(GlyphInventoryWidget) && GlyphInventoryWidget->IsInViewport());

	UE_LOG(LogGlyph, Log, TEXT("Epiphany dialog hidden"));
}

void UC_UIComponent::SetTestRangeEditMode(bool bEdit)
{
	if (IsValid(TestRangeWidget))TestRangeWidget->SetEditMode(bEdit);
}

bool UC_UIComponent::IsTestRangeMode() const
{
	return Cast<AC_TestRangeGameMode>(UGameplayStatics::GetGameMode(this)) != nullptr;
}
