// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "C_UIComponent.generated.h"

class UC_CombatHUDWidget;
class UC_GlyphInventoryWidget;

enum class EGlyphType : uint8;

UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class GLYPH_API UC_UIComponent : public UActorComponent
{
	GENERATED_BODY()

public:	
	UC_UIComponent();

	virtual void BeginPlay()override;

	bool GetWidgetState();

	void ShowWidget();

	void CloseWidget();

	UFUNCTION()
	void OnGlyphInventoryChanged(bool bAdded, FName GlyphName);

	UFUNCTION()
	void OnGlyphTypeChanged(EGlyphType NewType, FName GlyphName,EGlyphType OldType);

	UPROPERTY(EditDefaultsOnly, Category = "C|UI")
	TSubclassOf<UC_GlyphInventoryWidget>GlyphInventoryWidgetClass;

	//D1-6：战斗 HUD 类；默认使用纯 C++ 控件树
	UPROPERTY(EditDefaultsOnly, Category = "C|UI")
	TSubclassOf<UC_CombatHUDWidget> CombatHUDWidgetClass;

private:
	UPROPERTY()
	TObjectPtr<UC_GlyphInventoryWidget>GlyphInventoryWidget;

	UPROPERTY()
	TObjectPtr<UC_CombatHUDWidget> CombatHUDWidget;
};
