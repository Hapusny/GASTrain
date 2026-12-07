// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/C_UIComponent.h"
#include "UI/C_CombatHUDWidget.h"
#include "UI/C_GlyphAcquisitionDialogWidget.h"
#include "UI/C_GlyphEpiphanyWidget.h"
#include "UI/C_GlyphInventoryWidget.h"
#include "Player/C_PlayerCharacter.h"
#include "Glyph/C_GlyphInventoryComponent.h"
#include "GlyphLog.h"
#include "Kismet/GameplayStatics.h"
#include "Map/C_GameMode.h"

UC_UIComponent::UC_UIComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	//D1-6：默认使用纯 C++ 构建的战斗 HUD
	CombatHUDWidgetClass = UC_CombatHUDWidget::StaticClass();

	//D2-2：重复/满库弹窗同样使用纯 C++ 控件树
	AcquisitionDialogWidgetClass = UC_GlyphAcquisitionDialogWidget::StaticClass();

	//D2-3：顿悟界面
	EpiphanyWidgetClass = UC_GlyphEpiphanyWidget::StaticClass();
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

	//D2-3：顿悟请求/结束
	if (AC_GameMode* GameMode = Cast<AC_GameMode>(UGameplayStatics::GetGameMode(this)))
	{
		GameMode->OnEpiphanyRequested.AddDynamic(this, &ThisClass::ShowEpiphanyDialog);
		GameMode->OnEpiphanyEnded.AddDynamic(this, &ThisClass::HideEpiphanyDialog);
	}

	//创建库存控件
	if (!GlyphInventoryWidgetClass || !IsValid(PlayerController))return;
	GlyphInventoryWidget = CreateWidget<UC_GlyphInventoryWidget>(PlayerController, GlyphInventoryWidgetClass);
}

bool UC_UIComponent::GetWidgetState()
{
	if (!GlyphInventoryWidget)return false;
	return GlyphInventoryWidget->IsInViewport();
}

void UC_UIComponent::ShowWidget()
{
	if (!GlyphInventoryWidget)return;
	if(!GlyphInventoryWidget->IsInViewport())GlyphInventoryWidget->AddToViewport();
}

void UC_UIComponent::CloseWidget()
{
	if (!GlyphInventoryWidget)return;
	if(GlyphInventoryWidget->IsInViewport())GlyphInventoryWidget->RemoveFromParent();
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

	AC_PlayerCharacter* Character = Cast<AC_PlayerCharacter>(GetOwner());
	APlayerController* PlayerController = IsValid(Character) ? Cast<APlayerController>(Character->GetController()) : nullptr;
	if (IsValid(PlayerController))
	{
		//库存界面仍打开时保持 GameAndUI，否则恢复游戏输入
		const bool bInventoryOpen = IsValid(GlyphInventoryWidget) && GlyphInventoryWidget->IsInViewport();
		PlayerController->SetShowMouseCursor(bInventoryOpen);
		if (bInventoryOpen)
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

	AC_PlayerCharacter* Character = Cast<AC_PlayerCharacter>(GetOwner());
	APlayerController* PlayerController = IsValid(Character) ? Cast<APlayerController>(Character->GetController()) : nullptr;
	if (IsValid(PlayerController))
	{
		const bool bInventoryOpen = IsValid(GlyphInventoryWidget) && GlyphInventoryWidget->IsInViewport();
		PlayerController->SetShowMouseCursor(bInventoryOpen);
		if (bInventoryOpen)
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

	UE_LOG(LogGlyph, Log, TEXT("Epiphany dialog hidden"));
}
