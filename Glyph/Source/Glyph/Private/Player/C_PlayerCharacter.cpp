// Fill out your copyright notice in the Description page of Project Settings.


#include "Player/C_PlayerCharacter.h"
#include "Player/C_PlayerState.h"
#include "UI/C_UIComponent.h"
#include "Glyph/C_GlyphInventoryComponent.h"
#include "Glyph/VFX/C_GreyVfxComponent.h"
#include "Map/C_GameMode.h"
#include "Map/C_GameState.h"
#include "GlyphLog.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	FString GetCameraModeName(EPlayerCameraMode Mode)
	{
		const UEnum* ModeEnum = StaticEnum<EPlayerCameraMode>();
		return IsValid(ModeEnum) ? ModeEnum->GetNameStringByValue(static_cast<int64>(Mode)) : TEXT("Unknown");
	}
}

AC_PlayerCharacter::AC_PlayerCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	//D1-5：默认预设；BP 类默认值可覆盖
	MobViewCameraPreset.TargetArmLength = 1200.f;
	MobViewCameraPreset.RelativeRotation = FRotator(-70.f, 0.f, 0.f);
	MobViewCameraPreset.SocketOffset = FVector::ZeroVector;
	MobViewCameraPreset.FieldOfView = 90.f;
	MobViewCameraPreset.bUsePawnControlRotation = true;
	MobViewCameraPreset.bInheritPitch = false;
	MobViewCameraPreset.bInheritYaw = true;
	MobViewCameraPreset.bInheritRoll = false;

	BossViewCameraPreset.TargetArmLength = 350.f;
	BossViewCameraPreset.RelativeRotation = FRotator(-10.f, 0.f, 0.f);
	BossViewCameraPreset.SocketOffset = FVector(0.f, 60.f, 50.f);
	BossViewCameraPreset.FieldOfView = 90.f;
	BossViewCameraPreset.bUsePawnControlRotation = true;
	BossViewCameraPreset.bInheritPitch = false;
	BossViewCameraPreset.bInheritYaw = true;
	BossViewCameraPreset.bInheritRoll = false;

	//D1-1：库存组件从基类移出，玩家显式创建
	GlyphInventoryComponent = CreateDefaultSubobject<UC_GlyphInventoryComponent>("GlyphInventoryComponent");

	UIComponent = CreateDefaultSubobject<UC_UIComponent>("UIComponent");

	//灰盒美术（C++ 实现）：蓄力 Halo / 连烽层数驱动（每帧读 GIC，无需 BP 驱动器）
	GreyVfxComponent = CreateDefaultSubobject<UC_GreyVfxComponent>("GreyVfxComponent");

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>("CameraBoom");
	CameraBoom->SetupAttachment(GetRootComponent());
	CameraBoom->TargetArmLength = MobViewCameraPreset.TargetArmLength;
	CameraBoom->SetRelativeRotation(MobViewCameraPreset.RelativeRotation);
	CameraBoom->SocketOffset = MobViewCameraPreset.SocketOffset;
	CameraBoom->bUsePawnControlRotation = MobViewCameraPreset.bUsePawnControlRotation;
	CameraBoom->bInheritPitch = MobViewCameraPreset.bInheritPitch;
	CameraBoom->bInheritYaw = MobViewCameraPreset.bInheritYaw;
	CameraBoom->bInheritRoll = MobViewCameraPreset.bInheritRoll;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>("FollowCamera");
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;
	FollowCamera->SetFieldOfView(MobViewCameraPreset.FieldOfView);
}

UAbilitySystemComponent* AC_PlayerCharacter::GetAbilitySystemComponent() const
{
	if (!IsValid(GetPlayerState<AC_PlayerState>()))return nullptr;
	return GetPlayerState<AC_PlayerState>()->GetAbilitySystemComponent();
}

UAttributeSet* AC_PlayerCharacter::GetAttributeSet() const
{
	if (!IsValid(GetPlayerState<AC_PlayerState>()))return nullptr;
	return GetPlayerState<AC_PlayerState>()->GetAttributeSet();
}

void AC_PlayerCharacter::BeginPlay()
{
	Super::BeginPlay();

	//移速重排：C++ 接管玩家默认移速（BP 的 600 在基类 BeginPlay 已被捕获，这里覆盖为 BaseMoveSpeed）
	const float BPMaxWalkSpeed = BaseWalkSpeed;
	BaseWalkSpeed = FMath::Max(1.f, BaseMoveSpeed);
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->MaxWalkSpeed = BaseWalkSpeed;
	}
	Stamina = MaxStamina;
	StaminaRegenDelayRemaining = 0.f;
	bSprinting = false;
	bSprintExhausted = false;
	UE_LOG(LogGlyph, Log, TEXT("%s move speed: base %.0f -> %.0f (sprint x%.2f, stamina %.0f)"),
		*GetNameSafe(this), BPMaxWalkSpeed, BaseWalkSpeed, SprintSpeedMultiplier, MaxStamina);

	GetAbilitySystemComponent()->InitAbilityActorInfo(GetPlayerState(), this);
	GiveStartupAbilities();

	//D1-5：按当前阶段应用相机；之后按 OnFlowChanged 切换
	EGamePhase InitialPhase = EGamePhase::None;
	UWorld* World = GetWorld();
	AC_GameState* GameState = IsValid(World) ? Cast<AC_GameState>(World->GetGameState()) : nullptr;
	if (IsValid(GameState))
	{
		GameState->OnFlowChanged.AddUniqueDynamic(this, &AC_PlayerCharacter::HandleFlowChanged);
		InitialPhase = GameState->GetCurrentPhase();
	}
	else
	{
		UE_LOG(LogGlyph, Warning, TEXT("%s camera: C_GameState not found; phase-driven camera disabled"), *GetNameSafe(this));
	}

	ApplyCameraPresetInstant(GetCameraModeForPhase(InitialPhase));
	bCameraInitialized = true;
	UE_LOG(LogGlyph, Log, TEXT("%s camera initialized: %s (Phase=%d)"),
		*GetNameSafe(this), *GetCameraModeName(CurrentCameraMode), static_cast<int32>(InitialPhase));
}

void AC_PlayerCharacter::Tick(float DeltaSeconds)
{
	//移速/体力：先更新冲刺状态（AddMoveSpeedModifier），再让基类 Tick 结算 MaxWalkSpeed
	UpdateSprintAndStamina(DeltaSeconds);
	Super::Tick(DeltaSeconds);

	if (!bCameraTransitionActive)return;

	if (!IsValid(CameraBoom) || !IsValid(FollowCamera))
	{
		UE_LOG(LogGlyph, Warning, TEXT("%s camera transition aborted: camera components are invalid"), *GetNameSafe(this));
		bCameraTransitionActive = false;
		return;
	}

	TransitionElapsed += DeltaSeconds;
	const float Alpha = CameraTransitionDuration > 0.f
		? FMath::Clamp(TransitionElapsed / CameraTransitionDuration, 0.f, 1.f)
		: 1.f;
	const float EasedAlpha = FMath::InterpEaseInOut(0.f, 1.f, Alpha, 2.f);
	const FPlayerCameraPreset& TargetPreset = GetCameraPreset(TargetCameraMode);

	CameraBoom->TargetArmLength = FMath::Lerp(TransitionStartArmLength, TargetPreset.TargetArmLength, EasedAlpha);
	CameraBoom->SetRelativeRotation(FMath::Lerp(TransitionStartRotation, TargetPreset.RelativeRotation, EasedAlpha));
	CameraBoom->SocketOffset = FMath::Lerp(TransitionStartSocketOffset, TargetPreset.SocketOffset, EasedAlpha);
	FollowCamera->SetFieldOfView(FMath::Lerp(TransitionStartFOV, TargetPreset.FieldOfView, EasedAlpha));

	if (Alpha >= 1.f)
	{
		FinishCameraTransition();
	}
}

void AC_PlayerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (AC_GameState* GameState = Cast<AC_GameState>(World->GetGameState()))
		{
			GameState->OnFlowChanged.RemoveDynamic(this, &AC_PlayerCharacter::HandleFlowChanged);
		}
	}

	Super::EndPlay(EndPlayReason);
}

void AC_PlayerCharacter::HandleDeath(const FGlyphKillSource& KillSource)
{
	if (bIsDead)return;
	bIsDead = true;

	//死亡停掉冲刺并移除移速修饰
	SetSprintingState(false);

	Super::HandleDeath(KillSource);

	UE_LOG(LogGlyph, Log, TEXT("%s player died: Source=%s"),
		*GetNameSafe(this), *GetNameSafe(KillSource.GlyphClass));

	//D1-7：结束蓄力并取消进行中的玩家能力，死亡后不再响应操作
	if (IsValid(GlyphInventoryComponent))GlyphInventoryComponent->EndRunningCharge();
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		ASC->CancelAllAbilities();
	}

	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}

	if (AC_GameMode* GameMode = Cast<AC_GameMode>(UGameplayStatics::GetGameMode(this)))
	{
		GameMode->HandlePlayerDeath();
	}
	else
	{
		UE_LOG(LogGlyph, Warning, TEXT("%s player death: C_GameMode not found; PlayerDeath phase not entered"), *GetNameSafe(this));
	}
}

void AC_PlayerCharacter::SkipCameraTransition()
{
	if (!bCameraTransitionActive)return;

	UE_LOG(LogGlyph, Log, TEXT("%s camera transition skipped -> %s"),
		*GetNameSafe(this), *GetCameraModeName(TargetCameraMode));
	FinishCameraTransition();
}

void AC_PlayerCharacter::HandleFlowChanged(EGamePhase NewPhase, int32 NewLayer)
{
	UE_LOG(LogGlyph, Verbose, TEXT("%s camera flow changed: Layer=%d Phase=%d"),
		*GetNameSafe(this), NewLayer, static_cast<int32>(NewPhase));

	const EPlayerCameraMode NewMode = GetCameraModeForPhase(NewPhase);

	if (!bCameraInitialized)
	{
		ApplyCameraPresetInstant(NewMode);
		bCameraInitialized = true;
		return;
	}

	if (bCameraTransitionActive)
	{
		if (NewMode == TargetCameraMode)return;
	}
	else if (NewMode == CurrentCameraMode)
	{
		return;
	}

	StartCameraTransition(NewMode);
}

const FPlayerCameraPreset& AC_PlayerCharacter::GetCameraPreset(EPlayerCameraMode Mode) const
{
	return Mode == EPlayerCameraMode::BossView ? BossViewCameraPreset : MobViewCameraPreset;
}

EPlayerCameraMode AC_PlayerCharacter::GetCameraModeForPhase(EGamePhase Phase) const
{
	switch (Phase)
	{
	case EGamePhase::BossTransition:
	case EGamePhase::BossWave:
	case EGamePhase::Epiphany:
		return EPlayerCameraMode::BossView;

	default:
		return EPlayerCameraMode::MobView;
	}
}

void AC_PlayerCharacter::ApplyCameraPresetInstant(EPlayerCameraMode Mode)
{
	if (!IsValid(CameraBoom) || !IsValid(FollowCamera))
	{
		UE_LOG(LogGlyph, Warning, TEXT("%s camera: SpringArm or Camera is invalid"), *GetNameSafe(this));
		return;
	}

	const FPlayerCameraPreset& Preset = GetCameraPreset(Mode);
	CameraBoom->TargetArmLength = Preset.TargetArmLength;
	CameraBoom->SetRelativeRotation(Preset.RelativeRotation);
	CameraBoom->SocketOffset = Preset.SocketOffset;
	CameraBoom->bUsePawnControlRotation = Preset.bUsePawnControlRotation;
	CameraBoom->bInheritPitch = Preset.bInheritPitch;
	CameraBoom->bInheritYaw = Preset.bInheritYaw;
	CameraBoom->bInheritRoll = Preset.bInheritRoll;
	FollowCamera->SetFieldOfView(Preset.FieldOfView);

	CurrentCameraMode = Mode;
	TargetCameraMode = Mode;
	bCameraTransitionActive = false;
	TransitionElapsed = 0.f;
}

void AC_PlayerCharacter::StartCameraTransition(EPlayerCameraMode Mode)
{
	if (!IsValid(CameraBoom) || !IsValid(FollowCamera))
	{
		UE_LOG(LogGlyph, Warning, TEXT("%s camera: SpringArm or Camera is invalid"), *GetNameSafe(this));
		return;
	}

	if (CameraTransitionDuration <= 0.f)
	{
		ApplyCameraPresetInstant(Mode);
		UE_LOG(LogGlyph, Log, TEXT("%s camera mode applied: %s"), *GetNameSafe(this), *GetCameraModeName(Mode));
		return;
	}

	const bool bWasActive = bCameraTransitionActive;
	const EPlayerCameraMode FromMode = bWasActive ? TargetCameraMode : CurrentCameraMode;

	TargetCameraMode = Mode;
	const FPlayerCameraPreset& TargetPreset = GetCameraPreset(Mode);
	CameraBoom->bUsePawnControlRotation = TargetPreset.bUsePawnControlRotation;
	CameraBoom->bInheritPitch = TargetPreset.bInheritPitch;
	CameraBoom->bInheritYaw = TargetPreset.bInheritYaw;
	CameraBoom->bInheritRoll = TargetPreset.bInheritRoll;

	TransitionStartArmLength = CameraBoom->TargetArmLength;
	TransitionStartRotation = CameraBoom->GetRelativeRotation();
	TransitionStartSocketOffset = CameraBoom->SocketOffset;
	TransitionStartFOV = FollowCamera->FieldOfView;
	TransitionElapsed = 0.f;
	bCameraTransitionActive = true;

	if (bWasActive)
	{
		UE_LOG(LogGlyph, Log, TEXT("%s camera transition retargeted: %s -> %s (%.2fs)"),
			*GetNameSafe(this), *GetCameraModeName(FromMode), *GetCameraModeName(Mode), CameraTransitionDuration);
	}
	else
	{
		UE_LOG(LogGlyph, Log, TEXT("%s camera transition: %s -> %s (%.2fs)"),
			*GetNameSafe(this), *GetCameraModeName(FromMode), *GetCameraModeName(Mode), CameraTransitionDuration);
	}
}

void AC_PlayerCharacter::FinishCameraTransition()
{
	const EPlayerCameraMode FinishedMode = TargetCameraMode;
	ApplyCameraPresetInstant(FinishedMode);
	UE_LOG(LogGlyph, Log, TEXT("%s camera mode applied: %s"), *GetNameSafe(this), *GetCameraModeName(FinishedMode));
}

void AC_PlayerCharacter::UpdateSprintAndStamina(float DeltaSeconds)
{
	if (bIsDead)
	{
		SetSprintingState(false);
		return;
	}

	//Shift 冲刺：键位轮询（不需要新增 Enhanced Input 资产）；调试 Glyph.Sprint On 可强制
	bool bSprintHeld = bDebugSprintForced;
	if (!bSprintHeld)
	{
		if (const APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			bSprintHeld = PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift);
		}
	}

	//只在真的在移动时生效（调试强制时跳过该判定）
	const bool bActuallyMoving = bDebugSprintForced || GetVelocity().Size2D() > SprintMinVelocity;

	//耗尽锁存：体力回到恢复阈值后解除
	if (bSprintExhausted && Stamina >= StaminaResumeThreshold)
	{
		bSprintExhausted = false;
		UE_LOG(LogGlyph, Log, TEXT("%s sprint ready again (Stamina=%.0f)"), *GetNameSafe(this), Stamina);
	}

	const bool bWantSprint = bSprintHeld && bActuallyMoving && !bSprintExhausted && Stamina > 0.f;
	if (bWantSprint)
	{
		Stamina = FMath::Max(0.f, Stamina - StaminaDrainPerSecond * DeltaSeconds);
		StaminaRegenDelayRemaining = StaminaRegenDelay;
		SetSprintingState(true);

		if (Stamina <= 0.f)
		{
			bSprintExhausted = true;
			SetSprintingState(false);
			UE_LOG(LogGlyph, Log, TEXT("%s sprint exhausted (Stamina=0)"), *GetNameSafe(this));
		}
		return;
	}

	SetSprintingState(false);
	if (StaminaRegenDelayRemaining > 0.f)
	{
		StaminaRegenDelayRemaining = FMath::Max(0.f, StaminaRegenDelayRemaining - DeltaSeconds);
	}
	else if (Stamina < MaxStamina)
	{
		Stamina = FMath::Min(MaxStamina, Stamina + StaminaRegenPerSecond * DeltaSeconds);
	}
}

void AC_PlayerCharacter::SetSprintingState(bool bNewSprint)
{
	if (bSprinting == bNewSprint)return;
	bSprinting = bNewSprint;
	if (bSprinting)
	{
		//移速倍率走基类现有 AddMoveSpeedModifier（与轻风等移速 buff 乘算；Source=this，结束/死亡时移除）
		AddMoveSpeedModifier(this, SprintSpeedMultiplier, 0.f);
		UE_LOG(LogGlyph, Log, TEXT("%s sprint start (Stamina=%.0f)"), *GetNameSafe(this), Stamina);
	}
	else
	{
		RemoveMoveSpeedModifiers(this);
		UE_LOG(LogGlyph, Log, TEXT("%s sprint end (Stamina=%.0f)"), *GetNameSafe(this), Stamina);
	}
}
