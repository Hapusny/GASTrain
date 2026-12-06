// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/C_UIComponent.h"
#include "UI/C_CombatHUDWidget.h"
#include "UI/C_GlyphInventoryWidget.h"
#include "Player/C_PlayerCharacter.h"
#include "Glyph/C_GlyphInventoryComponent.h"

UC_UIComponent::UC_UIComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	//D1-6：默认使用纯 C++ 构建的战斗 HUD
	CombatHUDWidgetClass = UC_CombatHUDWidget::StaticClass();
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

	if (!GlyphInventoryWidgetClass)return;

	//绑定库存事件
	UC_GlyphInventoryComponent* Inventory = Character->GlyphInventoryComponent;
	if (!Inventory)return;
	Inventory->OnGlyphInventoryChange.AddDynamic(this, &ThisClass::OnGlyphInventoryChanged);
	Inventory->OnGlyphTypeChange.AddDynamic(this, &ThisClass::OnGlyphTypeChanged);

	//创建库存控件
	if (!IsValid(PlayerController))return;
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
