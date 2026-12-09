// Fill out your copyright notice in the Description page of Project Settings.


#include "Enemy/C_SmallMobCharacter.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "AIController.h"
#include "Ability/C_AttributeSet.h"
#include "Ability/C_Tags.h"
#include "Enemy/C_SmallMobProjectile.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GlyphLog.h"
#include "Kismet/GameplayStatics.h"
#include "Player/C_PlayerCharacter.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AC_SmallMobCharacter::AC_SmallMobCharacter()
{
	//D3：固定行为用 Tick 移动 + 定时攻击，不需要行为树；
	//需要一个轻量 AIController 让 CharacterMovement 消费移动输入
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = AAIController::StaticClass();
	bUseControllerRotationYaw = false;

	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->bOrientRotationToMovement = false;
	}

	//默认伤害与初始化 GE；BP 可覆盖
	static ConstructorHelpers::FClassFinder<UGameplayEffect> DamageEffectFinder(TEXT("/Game/Game/AbilitySystem/Effect/GE_Damage"));
	if (DamageEffectFinder.Succeeded())AttackDamageEffect = DamageEffectFinder.Class;

	static ConstructorHelpers::FClassFinder<UGameplayEffect> InitEffectFinder(TEXT("/Game/Game/AbilitySystem/Effect/Test/GE_Init"));
	if (InitEffectFinder.Succeeded())InitialAttributesEffect = InitEffectFinder.Class;
}

void AC_SmallMobCharacter::BeginPlay()
{
	Super::BeginPlay();

	ApplyInitialAttributes();

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(AttackTimerHandle, this, &ThisClass::TryAttack,
			FMath::Max(0.1f, AttackInterval), true);
	}

	UE_LOG(LogGlyph, Log, TEXT("%s small mob ready: Mode=%s Interval=%.2f Damage=%.1f"),
		*GetNameSafe(this),
		AttackMode == ESmallMobAttackMode::Melee ? TEXT("Melee") : TEXT("Ranged"),
		AttackInterval, AttackDamage);
}

void AC_SmallMobCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const UC_AttributeSet* Attributes = Cast<UC_AttributeSet>(GetAttributeSet());
	if (IsValid(Attributes) && Attributes->GetMaxHealth() > 0.f && Attributes->GetHealth() <= 0.f)
	{
		return;
	}

	UpdateMovement(DeltaSeconds);
}

void AC_SmallMobCharacter::ApplyInitialAttributes()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	UC_AttributeSet* Attributes = Cast<UC_AttributeSet>(GetAttributeSet());
	if (!IsValid(ASC) || !IsValid(Attributes))return;

	//已有 BP 初始化（MaxHealth > 0）时不重复应用
	if (Attributes->GetMaxHealth() > 0.f)return;

	if (!IsValid(InitialAttributesEffect))
	{
		UE_LOG(LogGlyph, Warning, TEXT("%s has no InitialAttributesEffect; health stays at 0"), *GetNameSafe(this));
		return;
	}

	FGameplayEffectContextHandle ContextHandle = ASC->MakeEffectContext();
	ContextHandle.AddSourceObject(this);
	ASC->ApplyGameplayEffectToSelf(InitialAttributesEffect.GetDefaultObject(), 1.f, ContextHandle);

	UE_LOG(LogGlyph, Verbose, TEXT("%s initial attributes applied: Health=%.1f/%.1f"),
		*GetNameSafe(this), Attributes->GetHealth(), Attributes->GetMaxHealth());
}

AC_PlayerCharacter* AC_SmallMobCharacter::FindPlayer()
{
	if (!TargetPlayer.IsValid())
	{
		TargetPlayer = Cast<AC_PlayerCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	}
	return TargetPlayer.Get();
}

void AC_SmallMobCharacter::UpdateMovement(float DeltaSeconds)
{
	AC_PlayerCharacter* Target = FindPlayer();
	if (!IsValid(Target))return;

	FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
	ToTarget.Z = 0.f;
	const float Distance = ToTarget.Size();
	if (Distance <= KINDA_SMALL_NUMBER)return;

	const FVector Direction = ToTarget / Distance;

	float MoveInput = 0.f;
	if (AttackMode == ESmallMobAttackMode::Melee)
	{
		if (Distance > MeleeRange + MoveTolerance)MoveInput = 1.f;
	}
	else
	{
		if (Distance > RangedPreferredRange)MoveInput = 1.f;
		else if (Distance < RangedMinRange)MoveInput = -1.f;
	}

	if (!FMath::IsNearlyZero(MoveInput))
	{
		//由 AAIController 持有 Pawn，AddMovementInput 会进入 CharacterMovement
		AddMovementInput(Direction, MoveInput);
	}

	//始终面向玩家；Yaw 插值，保持 Pitch/Roll 为 0
	const FRotator DesiredRotation(0.f, Direction.Rotation().Yaw, 0.f);
	const FRotator NewRotation = FMath::RInterpTo(GetActorRotation(), DesiredRotation, DeltaSeconds, TurnInterpSpeed);
	SetActorRotation(FRotator(0.f, NewRotation.Yaw, 0.f));
}

void AC_SmallMobCharacter::TryAttack()
{
	AC_PlayerCharacter* Target = FindPlayer();
	if (!IsValid(Target))return;

	const UC_AttributeSet* Attributes = Cast<UC_AttributeSet>(GetAttributeSet());
	if (IsValid(Attributes) && Attributes->GetHealth() <= 0.f)return;

	FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
	ToTarget.Z = 0.f;
	const float Distance = ToTarget.Size();

	if (AttackMode == ESmallMobAttackMode::Melee)
	{
		if (Distance <= MeleeRange + MoveTolerance)ApplyMeleeDamage(Target);
	}
	else
	{
		if (Distance >= RangedMinRange - MoveTolerance && Distance <= RangedPreferredRange + MoveTolerance)
		{
			FireProjectile(Target);
		}
	}
}

void AC_SmallMobCharacter::ApplyMeleeDamage(AC_PlayerCharacter* Target)
{
	if (!IsValid(Target) || !IsValid(AttackDamageEffect))return;

	UAbilitySystemComponent* TargetASC = Target->GetAbilitySystemComponent();
	if (!IsValid(TargetASC))return;

	FGameplayEffectContextHandle ContextHandle = TargetASC->MakeEffectContext();
	ContextHandle.AddSourceObject(this);

	FGameplayEffectSpecHandle SpecHandle = TargetASC->MakeOutgoingSpec(AttackDamageEffect, 1.f, ContextHandle);
	if (!SpecHandle.IsValid())return;

	UAbilitySystemBlueprintLibrary::AssignTagSetByCallerMagnitude(SpecHandle, CTags::Datas::Damage, FMath::Max(0.f, AttackDamage));

	FGameplayTag ElementTag;
	switch (AttackAttribute)
	{
	case EGlyphAttribute::Fire:  ElementTag = CTags::Datas::Elements::Fire; break;
	case EGlyphAttribute::Water: ElementTag = CTags::Datas::Elements::Water; break;
	case EGlyphAttribute::Wind:  ElementTag = CTags::Datas::Elements::Wind; break;
	case EGlyphAttribute::Soil:  ElementTag = CTags::Datas::Elements::Soil; break;
	default: break;
	}
	if (ElementTag.IsValid())SpecHandle.Data->DynamicAssetTags.AddTag(ElementTag);

	TargetASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());

	UE_LOG(LogGlyph, Verbose, TEXT("%s melee hit %s (Damage=%.1f)"), *GetNameSafe(this), *GetNameSafe(Target), AttackDamage);
}

void AC_SmallMobCharacter::FireProjectile(AC_PlayerCharacter* Target)
{
	if (!IsValid(Target))return;

	if (!IsValid(ProjectileClass))
	{
		UE_LOG(LogGlyph, Warning, TEXT("%s is Ranged but ProjectileClass is not configured"), *GetNameSafe(this));
		return;
	}

	UWorld* World = GetWorld();
	if (!IsValid(World))return;

	const FVector SpawnLocation = GetActorLocation() + GetActorForwardVector() * 80.f + FVector(0.f, 0.f, 40.f);
	const FRotator SpawnRotation = (Target->GetActorLocation() - SpawnLocation).Rotation();

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Owner = this;
	SpawnParameters.Instigator = this;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AC_SmallMobProjectile* Projectile = World->SpawnActor<AC_SmallMobProjectile>(
		ProjectileClass, SpawnLocation, SpawnRotation, SpawnParameters);
	if (!IsValid(Projectile))return;

	Projectile->InitProjectile(AttackDamage, AttackAttribute, AttackDamageEffect, this, ProjectileSpeed);

	UE_LOG(LogGlyph, Verbose, TEXT("%s fired projectile at %s (Damage=%.1f)"), *GetNameSafe(this), *GetNameSafe(Target), AttackDamage);
}
