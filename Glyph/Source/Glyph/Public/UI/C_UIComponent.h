// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "C_UIComponent.generated.h"

class UC_CombatHUDWidget;
class UC_GlyphAcquisitionDialogWidget;
class UC_GlyphEpiphanyWidget;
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

	//D2-2：获取弹窗显示/关闭与 HUD 提示
	UFUNCTION()
	void ShowAcquisitionDialog();

	UFUNCTION()
	void HideAcquisitionDialog();

	UFUNCTION()
	void HandleGlyphAcquired(FName GlyphID, int32 Level);

	UFUNCTION()
	void HandleGlyphResonance(FName GlyphID, int32 Amount);

	//D2-3：顿悟界面显示/关闭
	UFUNCTION()
	void ShowEpiphanyDialog(bool bLayerEnd);

	UFUNCTION()
	void HideEpiphanyDialog();

	UPROPERTY(EditDefaultsOnly, Category = "C|UI")
	TSubclassOf<UC_GlyphInventoryWidget>GlyphInventoryWidgetClass;

	//D1-6：战斗 HUD 类；默认使用纯 C++ 控件树
	UPROPERTY(EditDefaultsOnly, Category = "C|UI")
	TSubclassOf<UC_CombatHUDWidget> CombatHUDWidgetClass;

	//D2-2：重复/满库弹窗；默认纯 C++ 控件树
	UPROPERTY(EditDefaultsOnly, Category = "C|UI")
	TSubclassOf<UC_GlyphAcquisitionDialogWidget> AcquisitionDialogWidgetClass;

	//D2-3：顿悟界面；默认纯 C++ 控件树
	UPROPERTY(EditDefaultsOnly, Category = "C|UI")
	TSubclassOf<UC_GlyphEpiphanyWidget> EpiphanyWidgetClass;

private:
	UPROPERTY()
	TObjectPtr<UC_GlyphInventoryWidget>GlyphInventoryWidget;

	UPROPERTY()
	TObjectPtr<UC_CombatHUDWidget> CombatHUDWidget;

	UPROPERTY()
	TObjectPtr<UC_GlyphAcquisitionDialogWidget> AcquisitionDialogWidget;

	UPROPERTY()
	TObjectPtr<UC_GlyphEpiphanyWidget> EpiphanyWidget;

	//D2-2：弹窗打开前游戏未暂停时，关闭后恢复
	bool bPausedByDialog = false;

	//D2-3：顿悟界面打开前游戏未暂停时，关闭后恢复
	bool bPausedByEpiphany = false;
};
