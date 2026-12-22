// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "C_PlayerController.generated.h"

class UInputMappingContext;
class UInputAction;
struct FInputActionValue;
struct FGameplayTag;
enum class EGlyphType : uint8;
/**
 * 
 */
UCLASS()
class GLYPH_API AC_PlayerController : public APlayerController
{
	GENERATED_BODY()
	

protected:
	virtual void SetupInputComponent() override;

private:

	UPROPERTY(EditDefaultsOnly, Category = "C|Input")
	TArray<TObjectPtr<UInputMappingContext>> InputMappingContexts;

	UPROPERTY(EditDefaultsOnly, Category = "C|Input|Movement")
	TObjectPtr<UInputAction> WalkAction;

	UPROPERTY(EditDefaultsOnly, Category = "C|Input|Movement")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditDefaultsOnly, Category = "C|Input|Abilities")
	TObjectPtr<UInputAction> AttackAction;

	UPROPERTY(EditDefaultsOnly, Category = "C|Input|Abilities")
	TObjectPtr<UInputAction> SkillAction;

	UPROPERTY(EditDefaultsOnly, Category = "C|Input|Abilities")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditDefaultsOnly, Category = "C|Input|Glyph")
	TObjectPtr<UInputAction> MenuAction;

	void Walk(const FInputActionValue& Value);

	void Look(const FInputActionValue& Value);

	//12 枚：三槽改按下沿（Started）/ 松开沿（Completed），按住不自动连发（§3.4）
	void OnAttackPressed();
	void OnAttackReleased();

	void OnSkillPressed();
	void OnSkillReleased();

	void OnMovePressed();
	void OnMoveReleased();

	void Menu();

	//测试关卡：菜单键（Tab）切换底部 6 格编辑模式，不打开库存菜单
	bool ToggleTestRangeEditMode();

	//按下：GIC 先处理（未过期输入窗口 / 执行中刻印），未被消费才激活 Ability
	void HandleSlotPressed(EGlyphType SlotType, const FGameplayTag& AbilityTag);

	//松开：GIC 按槽路由（蓄力结算 / OnSlotInputReleased）
	void HandleSlotReleased(EGlyphType SlotType);

	void ActivateAbility(const FGameplayTag& AbilityTag)const;

	//D1-5：转场中按战斗键时跳过相机转场与 BossTransition；返回是否吞掉本次输入
	bool TrySkipCameraTransition();

	//D1-7：死亡阶段冻结操作，任一确认键请求重开
	bool IsPlayerDeathPhase() const;

	void ConfirmRestart();

	bool bLookingMenu = false;
};
