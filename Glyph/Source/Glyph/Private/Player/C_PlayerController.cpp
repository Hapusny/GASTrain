// Fill out your copyright notice in the Description page of Project Settings.


#include "Player/C_PlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedInputComponent.h"
#include "AbilitySystemComponent.h"
#include "Glyph/C_GlyphInventoryComponent.h"
#include "Ability/C_Tags.h"
#include "Player/C_PlayerCharacter.h"
#include "UI/C_UIComponent.h"
#include "Map/C_GameMode.h"
#include "Test/C_TestRangeGameMode.h"
#include "Kismet/GameplayStatics.h"

void AC_PlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	UEnhancedInputLocalPlayerSubsystem* InputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
	if (!IsValid(InputSubsystem))return;

	for (UInputMappingContext* Context : InputMappingContexts) {
		InputSubsystem->AddMappingContext(Context, 0);
	}

	UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(InputComponent);
	if (!IsValid(EnhancedInputComponent))return;

	EnhancedInputComponent->BindAction(WalkAction, ETriggerEvent::Triggered, this, &ThisClass::Walk);
	EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &ThisClass::Look);
	//12 枚：三槽改按下沿 Started / 松开沿 Completed；Triggered 不再用于激活（按住不自动连发）
	EnhancedInputComponent->BindAction(AttackAction, ETriggerEvent::Started, this, &ThisClass::OnAttackPressed);
	EnhancedInputComponent->BindAction(AttackAction, ETriggerEvent::Completed, this, &ThisClass::OnAttackReleased);
	EnhancedInputComponent->BindAction(SkillAction, ETriggerEvent::Started, this, &ThisClass::OnSkillPressed);
	EnhancedInputComponent->BindAction(SkillAction, ETriggerEvent::Completed, this, &ThisClass::OnSkillReleased);
	EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Started, this, &ThisClass::OnMovePressed);
	EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Completed, this, &ThisClass::OnMoveReleased);
	EnhancedInputComponent->BindAction(MenuAction, ETriggerEvent::Started, this, &ThisClass::Menu);
}

void AC_PlayerController::Walk(const FInputActionValue& Value)
{
	if (IsPlayerDeathPhase())return;
	if (!IsValid(GetPawn()))return;

	const AC_PlayerCharacter* PlayerCharacter = Cast<AC_PlayerCharacter>(GetPawn());
	if (IsValid(PlayerCharacter) && PlayerCharacter->IsCameraTransitionActive())return;

	const FVector2D MovementVector = Value.Get<FVector2D>();

	const FRotator YawRotation(0.f, GetControlRotation().Yaw, 0.f);
	const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
	const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

	GetPawn()->AddMovementInput(ForwardDirection, MovementVector.Y);
	GetPawn()->AddMovementInput(RightDirection, MovementVector.X);
}

void AC_PlayerController::Look(const FInputActionValue& Value)
{
	if (bLookingMenu || IsPlayerDeathPhase())return;

	const AC_PlayerCharacter* PlayerCharacter = Cast<AC_PlayerCharacter>(GetPawn());
	if (IsValid(PlayerCharacter) && PlayerCharacter->IsCameraTransitionActive())return;

	const FVector2D LookAxisVector = Value.Get<FVector2D>();

	AddYawInput(LookAxisVector.X);
	AddPitchInput(LookAxisVector.Y);
}

void AC_PlayerController::OnAttackPressed()
{
	if (IsPlayerDeathPhase())
	{
		ConfirmRestart();
		return;
	}
	HandleSlotPressed(EGlyphType::AttackBase, CTags::Abilities::Attack);
}

void AC_PlayerController::OnAttackReleased()
{
	if (IsPlayerDeathPhase())return;
	HandleSlotReleased(EGlyphType::AttackBase);
}

void AC_PlayerController::OnSkillPressed()
{
	if (IsPlayerDeathPhase())
	{
		ConfirmRestart();
		return;
	}
	HandleSlotPressed(EGlyphType::SkillBase, CTags::Abilities::Skill);
}

void AC_PlayerController::OnSkillReleased()
{
	if (IsPlayerDeathPhase())return;
	HandleSlotReleased(EGlyphType::SkillBase);
}

void AC_PlayerController::OnMovePressed()
{
	if (IsPlayerDeathPhase())
	{
		ConfirmRestart();
		return;
	}
	HandleSlotPressed(EGlyphType::MoveBase, CTags::Abilities::Move);
}

void AC_PlayerController::OnMoveReleased()
{
	if (IsPlayerDeathPhase())return;
	HandleSlotReleased(EGlyphType::MoveBase);
}

void AC_PlayerController::HandleSlotPressed(EGlyphType SlotType, const FGameplayTag& AbilityTag)
{
	//12 枚：按下处理（§3.4）——未过期输入窗口消费 / 执行中刻印 OnSlotInputPressed / 否则激活 Ability
	if (bLookingMenu || IsPlayerDeathPhase())return;
	if (TrySkipCameraTransition())return;

	AC_PlayerCharacter* PlayerCharacter = Cast<AC_PlayerCharacter>(GetPawn());
	if (!IsValid(PlayerCharacter))return;

	UC_GlyphInventoryComponent* GIC = PlayerCharacter->GlyphInventoryComponent;
	if (IsValid(GIC) && GIC->HandleSlotInputPressed(SlotType))return;

	ActivateAbility(AbilityTag);
}

void AC_PlayerController::HandleSlotReleased(EGlyphType SlotType)
{
	if (bLookingMenu || IsPlayerDeathPhase())return;

	AC_PlayerCharacter* PlayerCharacter = Cast<AC_PlayerCharacter>(GetPawn());
	if (!IsValid(PlayerCharacter))return;

	UC_GlyphInventoryComponent* GIC = PlayerCharacter->GlyphInventoryComponent;
	if (!IsValid(GIC))return;
	GIC->HandleSlotInputReleased(SlotType);
}

bool AC_PlayerController::TrySkipCameraTransition()
{
	AC_PlayerCharacter* PlayerCharacter = Cast<AC_PlayerCharacter>(GetPawn());
	if (!IsValid(PlayerCharacter) || !PlayerCharacter->IsCameraTransitionActive())return false;

	PlayerCharacter->SkipCameraTransition();

	//D1-5：BossTransition 期间同步推进阶段；其他阶段该调用无副作用
	if (AC_GameMode* GameMode = Cast<AC_GameMode>(UGameplayStatics::GetGameMode(this)))
	{
		GameMode->SkipTransition();
	}
	return true;
}

bool AC_PlayerController::IsPlayerDeathPhase() const
{
	const AC_GameMode* GameMode = Cast<AC_GameMode>(UGameplayStatics::GetGameMode(this));
	return IsValid(GameMode) && GameMode->GetCurrentPhase() == EGamePhase::PlayerDeath;
}

void AC_PlayerController::ConfirmRestart()
{
	AC_GameMode* GameMode = Cast<AC_GameMode>(UGameplayStatics::GetGameMode(this));
	if (IsValid(GameMode))
	{
		GameMode->RequestRestart();
	}
}

void AC_PlayerController::Menu()
{
	//D1-7：死亡阶段菜单键也作为重开确认，不再打开库存
	if (IsPlayerDeathPhase())
	{
		ConfirmRestart();
		return;
	}

	//测试关卡：菜单键（Tab）切换底部 6 格编辑模式，不打开库存菜单
	if (Cast<AC_TestRangeGameMode>(UGameplayStatics::GetGameMode(this)))
	{
		ToggleTestRangeEditMode();
		return;
	}

	AC_PlayerCharacter* PlayerCharacter = Cast<AC_PlayerCharacter>(GetPawn());
	if (!IsValid(PlayerCharacter))return;
	UC_UIComponent* UIComponent = PlayerCharacter->UIComponent;
	if (!IsValid(UIComponent))return;

	//控件显示中则隐藏，反之显示
	if (UIComponent->GetWidgetState()) {
		UIComponent->CloseWidget();
		SetShowMouseCursor(false);
		FInputModeGameOnly InputMode;
		SetInputMode(InputMode);
		bLookingMenu = false;
	}
	else {
		UIComponent->ShowWidget();
		SetShowMouseCursor(true);
		FInputModeGameAndUI InputMode;
		SetInputMode(InputMode);
		bLookingMenu = true;
	}
}

bool AC_PlayerController::ToggleTestRangeEditMode()
{
	AC_PlayerCharacter* PlayerCharacter = Cast<AC_PlayerCharacter>(GetPawn());
	if (!IsValid(PlayerCharacter))return false;
	UC_UIComponent* UIComponent = PlayerCharacter->UIComponent;
	if (!IsValid(UIComponent))return false;

	//复用 bLookingMenu：编辑中屏蔽三槽输入与视角（与库存菜单一致，仍允许移动）
	bLookingMenu = !bLookingMenu;
	UIComponent->SetTestRangeEditMode(bLookingMenu);
	SetShowMouseCursor(bLookingMenu);
	if (bLookingMenu)
	{
		FInputModeGameAndUI InputMode;
		SetInputMode(InputMode);
	}
	else
	{
		FInputModeGameOnly InputMode;
		SetInputMode(InputMode);
	}
	return true;
}

void AC_PlayerController::ActivateAbility(const FGameplayTag& AbilityTag) const
{
	if (bLookingMenu || IsPlayerDeathPhase())return;
	AC_PlayerCharacter* PlayerCharacter = Cast<AC_PlayerCharacter>(GetPawn());
	if (!IsValid(PlayerCharacter))return;
	UAbilitySystemComponent* ASC = PlayerCharacter->GetAbilitySystemComponent();
	if (!IsValid(ASC))return;

	//测试关卡无 CD 兜底：旧 BP 刻印类仍可能在蓝图 ApplyCooldown 里施加冷却 GE —— 激活前清掉现有冷却，保证可立即再次激活
	if (UC_GlyphInventoryComponent* GIC = PlayerCharacter->GlyphInventoryComponent)
	{
		if (GIC->IsIgnoringCooldown())GIC->ClearCooldownEffects();
	}

	ASC->TryActivateAbilitiesByTag(AbilityTag.GetSingleTagContainer());
}
