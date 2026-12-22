// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/TimerHandle.h"
#include "C_UIComponent.generated.h"

class UC_CombatHUDWidget;
class UC_GlyphAcquisitionDialogWidget;
class UC_GlyphCodexWidget;
class UC_GlyphDetailWidget;
class UC_GlyphEpiphanyWidget;
class UC_GlyphInitialPoolWidget;
class UC_GlyphInventoryWidget;
class UC_GlyphPresetWidget;
class UC_TestRangeWidget;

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

	//D2-4：初始池选择完成后关闭界面
	UFUNCTION()
	void HandleInitialPoolResolved();

	//D2-4：图鉴（Glyph.Codex 调试命令入口）
	UFUNCTION(BlueprintCallable, Category = "C|UI")
	void ToggleCodex();

	UFUNCTION(BlueprintCallable, Category = "C|UI")
	void ShowCodex();

	UFUNCTION()
	void HideCodex();

	//测试关卡：底部 6 格刻印编辑条（仅测试关卡 GameMode 下创建；正常流程不创建）
	UFUNCTION(BlueprintCallable, Category = "C|UI|TestRange")
	void SetTestRangeEditMode(bool bEdit);

	UFUNCTION(BlueprintPure, Category = "C|UI|TestRange")
	bool IsTestRangeMode() const;

	UPROPERTY(EditDefaultsOnly, Category = "C|UI|TestRange")
	TSubclassOf<UC_TestRangeWidget> TestRangeWidgetClass;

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

	//D2-4：初始池选择界面；默认纯 C++ 控件树
	UPROPERTY(EditDefaultsOnly, Category = "C|UI")
	TSubclassOf<UC_GlyphInitialPoolWidget> InitialPoolWidgetClass;

	//D2-4：图鉴界面；默认纯 C++ 控件树
	UPROPERTY(EditDefaultsOnly, Category = "C|UI")
	TSubclassOf<UC_GlyphCodexWidget> CodexWidgetClass;

	//D2-5：预设面板；随库存菜单显示
	UPROPERTY(EditDefaultsOnly, Category = "C|UI")
	TSubclassOf<UC_GlyphPresetWidget> PresetWidgetClass;

	//D2-6：详情面板；随库存菜单显示
	UPROPERTY(EditDefaultsOnly, Category = "C|UI")
	TSubclassOf<UC_GlyphDetailWidget> DetailWidgetClass;

private:
	UPROPERTY()
	TObjectPtr<UC_GlyphInventoryWidget>GlyphInventoryWidget;

	UPROPERTY()
	TObjectPtr<UC_CombatHUDWidget> CombatHUDWidget;

	UPROPERTY()
	TObjectPtr<UC_GlyphAcquisitionDialogWidget> AcquisitionDialogWidget;

	UPROPERTY()
	TObjectPtr<UC_GlyphEpiphanyWidget> EpiphanyWidget;

	UPROPERTY()
	TObjectPtr<UC_GlyphInitialPoolWidget> InitialPoolWidget;

	UPROPERTY()
	TObjectPtr<UC_GlyphCodexWidget> CodexWidget;

	UPROPERTY()
	TObjectPtr<UC_GlyphPresetWidget> PresetWidget;

	UPROPERTY()
	TObjectPtr<UC_GlyphDetailWidget> DetailWidget;

	//测试关卡：底部 6 格刻印编辑条
	UPROPERTY()
	TObjectPtr<UC_TestRangeWidget> TestRangeWidget;

	//D2-5/D2-6：模态弹窗期间隐藏预设/详情侧栏，关闭后按库存界面状态恢复
	void SetMenuSidePanelsVisible(bool bVisible);

	//D2-2：弹窗打开前游戏未暂停时，关闭后恢复
	bool bPausedByDialog = false;

	//D2-3：顿悟界面打开前游戏未暂停时，关闭后恢复
	bool bPausedByEpiphany = false;

	//D2-4
	bool bPausedByInitialPool = false;

	bool bPausedByCodex = false;

	FTimerHandle InitialPoolTimer;

	void TryShowInitialPoolDialog();

	void ShowInitialPoolDialog();

	//恢复暂停/鼠标/输入；库存界面仍打开时保持 GameAndUI
	void RestoreGameplayInput();
};
