// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Character/C_BaseCharacter.h"
#include "Map/C_GameFlow.h"
#include "C_PlayerCharacter.generated.h"

class UC_UIComponent;
class USpringArmComponent;
class UCameraComponent;
class UC_GreyVfxComponent;

//D1-5：小怪波俯视 / Boss 波越肩
UENUM(BlueprintType)
enum class EPlayerCameraMode : uint8
{
	MobView,
	BossView
};

//D1-5：单套 SpringArm 预设；两套预设之间按 0.5 秒插值
USTRUCT(BlueprintType)
struct FPlayerCameraPreset
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Camera")
	float TargetArmLength = 600.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Camera")
	FRotator RelativeRotation = FRotator(-10.f, 0.f, 0.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Camera")
	FVector SocketOffset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Camera")
	float FieldOfView = 90.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Camera")
	bool bUsePawnControlRotation = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Camera")
	bool bInheritPitch = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Camera")
	bool bInheritYaw = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Camera")
	bool bInheritRoll = false;
};

/**
 *
 */
UCLASS()
class GLYPH_API AC_PlayerCharacter : public AC_BaseCharacter
{
	GENERATED_BODY()

public:
	AC_PlayerCharacter();

	virtual UAbilitySystemComponent* GetAbilitySystemComponent()const override;

	virtual UAttributeSet* GetAttributeSet()const override;


	virtual void BeginPlay()override;

	virtual void Tick(float DeltaSeconds)override;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason)override;

	//D1-7：玩家死亡入口；停移动/取消能力并通知 GameMode 进入 PlayerDeath
	virtual void HandleDeath(UClass* MarkedGlyphClass)override;

	UPROPERTY(VisibleAnywhere,BlueprintReadOnly)
	TObjectPtr<UC_UIComponent>UIComponent;

	//灰盒美术（C++ 实现）：蓄力 Halo / 连烽层数常驻反馈驱动（Glyph/VFX/C_GreyVfxComponent.h）
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "C|VFX")
	TObjectPtr<UC_GreyVfxComponent> GreyVfxComponent;

	UPROPERTY(VisibleAnywhere, Category = "Camera");
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, Category = "Camera");
	TObjectPtr<UCameraComponent> FollowCamera;

	//D1-5：两套视角预设；BP 类默认值可调
	UPROPERTY(EditDefaultsOnly, Category = "C|Camera|Preset")
	FPlayerCameraPreset MobViewCameraPreset;

	UPROPERTY(EditDefaultsOnly, Category = "C|Camera|Preset")
	FPlayerCameraPreset BossViewCameraPreset;

	UPROPERTY(EditDefaultsOnly, Category = "C|Camera", meta = (ClampMin = "0.0"))
	float CameraTransitionDuration = 0.5f;

	UFUNCTION(BlueprintPure, Category = "C|Camera")
	bool IsCameraTransitionActive() const { return bCameraTransitionActive; }

	UFUNCTION(BlueprintPure, Category = "C|Camera")
	EPlayerCameraMode GetCurrentCameraMode() const { return CurrentCameraMode; }

	//D1-5：输入跳过时立即完成相机插值
	UFUNCTION(BlueprintCallable, Category = "C|Camera")
	void SkipCameraTransition();

private:
	UFUNCTION()
	void HandleFlowChanged(EGamePhase NewPhase, int32 NewLayer);

	const FPlayerCameraPreset& GetCameraPreset(EPlayerCameraMode Mode) const;

	EPlayerCameraMode GetCameraModeForPhase(EGamePhase Phase) const;

	void ApplyCameraPresetInstant(EPlayerCameraMode Mode);

	void StartCameraTransition(EPlayerCameraMode Mode);

	void FinishCameraTransition();

	bool bCameraTransitionActive = false;

	bool bCameraInitialized = false;

	//D1-7：死亡只处理一次
	bool bIsDead = false;

	EPlayerCameraMode CurrentCameraMode = EPlayerCameraMode::MobView;

	EPlayerCameraMode TargetCameraMode = EPlayerCameraMode::MobView;

	float TransitionElapsed = 0.f;

	float TransitionStartArmLength = 0.f;

	FRotator TransitionStartRotation = FRotator::ZeroRotator;

	FVector TransitionStartSocketOffset = FVector::ZeroVector;

	float TransitionStartFOV = 90.f;
};
