// Fill out your copyright notice in the Description page of Project Settings.


#include "Character/C_BaseCharacter.h"
#include "Glyph/C_GlyphInventoryComponent.h"
#include "Glyph/C_GlyphBase.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"

// Sets default values
AC_BaseCharacter::AC_BaseCharacter()
{
	//12 枚：状态层移速结算需要 Tick（玩家/小怪/刻印怪都走基类 Tick）
	PrimaryActorTick.bCanEverTick = true;
}

UAbilitySystemComponent* AC_BaseCharacter::GetAbilitySystemComponent() const
{
	return nullptr;
}

UAttributeSet* AC_BaseCharacter::GetAttributeSet() const
{
	return nullptr;
}

void AC_BaseCharacter::HandleDeath(const FGlyphKillSource& KillSource)
{
}

bool AC_BaseCharacter::CanActivateGlyphSlot(EGlyphType SlotType, const UC_GlyphBase* BaseGlyph)
{
	return true;
}

void AC_BaseCharacter::GiveStartupAbilities()
{
	if (!IsValid(GetAbilitySystemComponent()))return;
	for (const auto& Ability : StartupAbilities) {
		FGameplayAbilitySpec AbilitySpec = FGameplayAbilitySpec(Ability);
		GetAbilitySystemComponent()->GiveAbility(AbilitySpec);
	}
}

void AC_BaseCharacter::BeginPlay()
{
	Super::BeginPlay();
	//12 枚：捕获基础移速（BP 默认值已在此前生效）
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		BaseWalkSpeed = Movement->MaxWalkSpeed;
	}
}

void AC_BaseCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	//12 枚：移速结算——MaxWalkSpeed = 基础 × (1 − 减速) × 移速倍率；Root 时 0 并停移动
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!IsValid(Movement)) return;

	if (BaseWalkSpeed < 0.f)
	{
		BaseWalkSpeed = Movement->MaxWalkSpeed;
	}

	PurgeExpiredStatuses();
	DamageReductionModifiers.RemoveAll([](const FGlyphDamageReductionModifier& Modifier)
	{
		return Modifier.Source.IsStale();
	});
	const float Slow = FMath::Clamp(GetStatusValue(EGlyphStatusType::Slow), 0.f, 1.f);
	const bool bRooted = HasStatus(EGlyphStatusType::Root);
	const float Speed = bRooted ? 0.f : BaseWalkSpeed * (1.f - Slow) * GetMoveSpeedRateMultiplier();
	Movement->MaxWalkSpeed = FMath::Max(0.f, Speed);
	if (bRooted && !bWasRooted)
	{
		Movement->StopMovementImmediately();
	}
	bWasRooted = bRooted;
}

//---- 12 枚：阵营 ----

bool AC_BaseCharacter::IsHostileTo(const AActor* Other) const
{
	const AC_BaseCharacter* OtherCharacter = Cast<AC_BaseCharacter>(Other);
	return IsValid(OtherCharacter) && OtherCharacter->GetTeamId() != GetTeamId();
}

//---- 12 枚：状态层 ----

void AC_BaseCharacter::PurgeExpiredStatuses() const
{
	const UWorld* World = GetWorld();
	if (!IsValid(World)) return;
	const double Now = World->GetTimeSeconds();
	for (auto It = StatusEntries.CreateIterator(); It; ++It)
	{
		if (It.Value().ExpireTime > 0.0 && Now > It.Value().ExpireTime)
		{
			It.RemoveCurrent();
		}
	}
}

FGlyphStatusEntry& AC_BaseCharacter::AddOrRefreshStatus(EGlyphStatusType Type, float Value, float Duration)
{
	PurgeExpiredStatuses();
	const UWorld* World = GetWorld();
	const double Now = IsValid(World) ? World->GetTimeSeconds() : 0.0;
	const double ExpireTime = Duration > 0.f ? Now + Duration : 0.0;

	//数值类状态（减速 / 易伤 / 减伤）：取较大值并刷新时长；其余直接覆盖载荷
	const bool bNumericStatus = Type == EGlyphStatusType::Slow
		|| Type == EGlyphStatusType::Wet
		|| Type == EGlyphStatusType::Guard;
	if (bNumericStatus)
	{
		if (FGlyphStatusEntry* Existing = StatusEntries.Find(Type))
		{
			Existing->Value = FMath::Max(Existing->Value, Value);
			Existing->ExpireTime = ExpireTime;
			return *Existing;
		}
	}

	FGlyphStatusEntry& Entry = StatusEntries.FindOrAdd(Type);
	Entry = FGlyphStatusEntry();
	Entry.Value = Value;
	Entry.ExpireTime = ExpireTime;
	return Entry;
}

void AC_BaseCharacter::AddStatus(EGlyphStatusType Type, float Value, float Duration)
{
	//DebuffImmune 期间拒绝新的减益（减速 / 禁锢 / 潮湿 / 失明 / 嘲讽）
	const bool bIsDebuff = Type == EGlyphStatusType::Slow
		|| Type == EGlyphStatusType::Root
		|| Type == EGlyphStatusType::Wet
		|| Type == EGlyphStatusType::Blinded
		|| Type == EGlyphStatusType::Taunted;
	if (bIsDebuff && HasStatus(EGlyphStatusType::DebuffImmune)) return;

	AddOrRefreshStatus(Type, Value, Duration);
}

void AC_BaseCharacter::ClearStatus(EGlyphStatusType Type)
{
	PurgeExpiredStatuses();
	StatusEntries.Remove(Type);
}

bool AC_BaseCharacter::HasStatus(EGlyphStatusType Type) const
{
	PurgeExpiredStatuses();
	return StatusEntries.Contains(Type);
}

float AC_BaseCharacter::GetStatusValue(EGlyphStatusType Type) const
{
	PurgeExpiredStatuses();
	const FGlyphStatusEntry* Entry = StatusEntries.Find(Type);
	return Entry ? Entry->Value : 0.f;
}

void AC_BaseCharacter::SetTaunt(AActor* TauntActor, float Duration)
{
	if (HasStatus(EGlyphStatusType::DebuffImmune)) return;
	FGlyphStatusEntry& Entry = AddOrRefreshStatus(EGlyphStatusType::Taunted, 0.f, Duration);
	Entry.SourceActor = TauntActor;
}

void AC_BaseCharacter::SetInvisible(float Duration, int32 SourceLevel)
{
	FGlyphStatusEntry& Entry = AddOrRefreshStatus(EGlyphStatusType::Invisible, 0.f, Duration);
	Entry.SourceLevel = SourceLevel;
}

void AC_BaseCharacter::SetBlinded(const FVector& Direction, float Duration)
{
	if (HasStatus(EGlyphStatusType::DebuffImmune)) return;
	FGlyphStatusEntry& Entry = AddOrRefreshStatus(EGlyphStatusType::Blinded, 0.f, Duration);
	Entry.Direction = Direction.GetSafeNormal2D();
	if (Entry.Direction.IsNearlyZero())
	{
		Entry.Direction = GetActorForwardVector().GetSafeNormal2D();
	}
}

AActor* AC_BaseCharacter::GetTaunter() const
{
	PurgeExpiredStatuses();
	const FGlyphStatusEntry* Entry = StatusEntries.Find(EGlyphStatusType::Taunted);
	return Entry ? Entry->SourceActor.Get() : nullptr;
}

int32 AC_BaseCharacter::GetInvisibleSourceLevel() const
{
	PurgeExpiredStatuses();
	const FGlyphStatusEntry* Entry = StatusEntries.Find(EGlyphStatusType::Invisible);
	return Entry ? Entry->SourceLevel : 0;
}

FVector AC_BaseCharacter::GetBlindDirection() const
{
	PurgeExpiredStatuses();
	const FGlyphStatusEntry* Entry = StatusEntries.Find(EGlyphStatusType::Blinded);
	return Entry ? Entry->Direction : GetActorForwardVector();
}

bool AC_BaseCharacter::IsHiddenFromEnemies() const
{
	return HasStatus(EGlyphStatusType::Invisible) || HasStatus(EGlyphStatusType::Underground);
}

bool AC_BaseCharacter::IsDamageImmune() const
{
	return HasStatus(EGlyphStatusType::DamageImmune);
}

float AC_BaseCharacter::GetIncomingDamageMultiplier() const
{
	const float Vulnerable = FMath::Max(0.f, GetStatusValue(EGlyphStatusType::Wet));
	const float Guard = FMath::Clamp(GetStatusValue(EGlyphStatusType::Guard) + GetDamageReductionModifierTotal(), 0.f, 1.f);
	return FMath::Max(0.f, (1.f + Vulnerable) * (1.f - Guard));
}

void AC_BaseCharacter::NotifyDamageReceived(float RawDamage, float FinalDamage)
{
	//受击解除隐身
	if (RawDamage > 0.f)
	{
		ClearStatus(EGlyphStatusType::Invisible);
	}

	//受击回调（盾反 / 格挡成功判定）；拷贝一份避免回调内增删
	TArray<FGlyphDamageWatch> Watchers = DamageWatches;
	for (const FGlyphDamageWatch& Watch : Watchers)
	{
		if (Watch.Callback) Watch.Callback(RawDamage, FinalDamage);
	}

	//受击中断判定：RawDamage > 0 && !IsDamageImmune() && 执行刻印->bInterruptOnDamaged
	if (RawDamage > 0.f && !IsDamageImmune())
	{
		CheckInterruptOnDamaged();
	}
}

void AC_BaseCharacter::CheckInterruptOnDamaged()
{
	if (IsValid(GlyphInventoryComponent))
	{
		GlyphInventoryComponent->HandleOwnerDamagedInterrupt();
	}
}

FGlyphDamageWatchHandle AC_BaseCharacter::BindOwnerDamaged(TFunction<void(float RawDamage, float FinalDamage)> Callback)
{
	FGlyphDamageWatchHandle Handle;
	if (!Callback) return Handle;

	FGlyphDamageWatch Watch;
	Watch.Id = NextDamageWatchId++;
	Watch.Callback = MoveTemp(Callback);
	Handle.Id = Watch.Id;
	DamageWatches.Add(MoveTemp(Watch));
	return Handle;
}

void AC_BaseCharacter::UnbindOwnerDamaged(FGlyphDamageWatchHandle Handle)
{
	if (!Handle.IsValid()) return;
	DamageWatches.RemoveAll([&Handle](const FGlyphDamageWatch& Watch) { return Watch.Id == Handle.Id; });
}

//---- 12 枚：护盾池 ----

void AC_BaseCharacter::AddShield(float Amount, float Duration, float Cap)
{
	if (Amount <= 0.f) return;
	const UWorld* World = GetWorld();
	const double Now = IsValid(World) ? World->GetTimeSeconds() : 0.0;
	const bool bActive = ShieldAmount > 0.f && (ShieldExpireTime <= 0.0 || Now <= ShieldExpireTime);

	float NewAmount = (bActive ? ShieldAmount : 0.f) + Amount;
	if (Cap > 0.f)
	{
		NewAmount = FMath::Min(NewAmount, Cap);
	}
	ShieldAmount = FMath::Max(0.f, NewAmount);
	ShieldExpireTime = (Duration > 0.f && IsValid(World)) ? Now + Duration : 0.0;
}

void AC_BaseCharacter::AbsorbByShield(float& InOutDamage)
{
	if (InOutDamage <= 0.f) return;
	const UWorld* World = GetWorld();
	const double Now = IsValid(World) ? World->GetTimeSeconds() : 0.0;

	//懒过期
	if (ShieldExpireTime > 0.0 && Now > ShieldExpireTime)
	{
		ShieldAmount = 0.f;
		ShieldExpireTime = 0.0;
	}
	if (ShieldAmount <= 0.f) return;

	const float Absorbed = FMath::Min(ShieldAmount, InOutDamage);
	ShieldAmount -= Absorbed;
	InOutDamage -= Absorbed;
	if (ShieldAmount <= KINDA_SMALL_NUMBER)
	{
		ShieldAmount = 0.f;
		ShieldExpireTime = 0.0;
	}
}

float AC_BaseCharacter::GetShieldAmount() const
{
	const UWorld* World = GetWorld();
	const double Now = IsValid(World) ? World->GetTimeSeconds() : 0.0;
	if (ShieldExpireTime > 0.0 && Now > ShieldExpireTime) return 0.f;
	return ShieldAmount;
}

//---- 12 枚：移速倍率修饰 ----

void AC_BaseCharacter::AddMoveSpeedModifier(const UObject* Source, float Rate, float Duration)
{
	RemoveMoveSpeedModifiers(Source);
	const UWorld* World = GetWorld();
	const double Now = IsValid(World) ? World->GetTimeSeconds() : 0.0;

	FGlyphMoveSpeedModifier Modifier;
	Modifier.Source = Source;
	Modifier.Rate = FMath::Max(0.f, Rate);
	Modifier.ExpireTime = Duration > 0.f ? Now + Duration : 0.0;
	MoveSpeedModifiers.Add(Modifier);
}

void AC_BaseCharacter::RemoveMoveSpeedModifiers(const UObject* Source)
{
	MoveSpeedModifiers.RemoveAll([Source](const FGlyphMoveSpeedModifier& Modifier)
	{
		return Modifier.Source.Get() == Source;
	});
}

float AC_BaseCharacter::GetMoveSpeedRateMultiplier()
{
	const UWorld* World = GetWorld();
	const double Now = IsValid(World) ? World->GetTimeSeconds() : 0.0;
	MoveSpeedModifiers.RemoveAll([Now](const FGlyphMoveSpeedModifier& Modifier)
	{
		return Modifier.Source.IsStale() || (Modifier.ExpireTime > 0.0 && Now > Modifier.ExpireTime);
	});

	float Rate = 1.f;
	for (const FGlyphMoveSpeedModifier& Modifier : MoveSpeedModifiers)
	{
		Rate *= FMath::Max(0.f, Modifier.Rate);
	}
	return Rate;
}

//---- 槽位效果：常驻减伤修饰 ----

void AC_BaseCharacter::AddDamageReductionModifier(const UObject* Source, float Fraction)
{
	RemoveDamageReductionModifiers(Source);
	FGlyphDamageReductionModifier Modifier;
	Modifier.Source = Source;
	Modifier.Fraction = FMath::Clamp(Fraction, 0.f, 1.f);
	if (Modifier.Fraction > 0.f) DamageReductionModifiers.Add(Modifier);
}

void AC_BaseCharacter::RemoveDamageReductionModifiers(const UObject* Source)
{
	DamageReductionModifiers.RemoveAll([Source](const FGlyphDamageReductionModifier& Modifier)
	{
		return Modifier.Source.Get() == Source;
	});
}

float AC_BaseCharacter::GetDamageReductionModifierTotal() const
{
	float Total = 0.f;
	for (const FGlyphDamageReductionModifier& Modifier : DamageReductionModifiers)
	{
		if (!Modifier.Source.IsStale()) Total += Modifier.Fraction;
	}
	return FMath::Clamp(Total, 0.f, 1.f);
}

//---- 12 枚：击退 / 牵引位移 ----

void AC_BaseCharacter::ApplyKnockbackMotion(const FVector& Direction, float Distance, float Duration, float LaunchZ)
{
	if (Distance <= 0.f && LaunchZ <= 0.f) return;
	UWorld* World = GetWorld();
	if (!IsValid(World)) return;

	StopKnockback();

	KnockbackDirection = Direction;
	KnockbackDirection.Z = 0.f;
	if (!KnockbackDirection.Normalize()) KnockbackDirection = FVector::ForwardVector;
	KnockbackDistance = FMath::Max(0.f, Distance);
	KnockbackLaunchZ = FMath::Max(0.f, LaunchZ);
	KnockbackDuration = FMath::Max(0.02f, Duration);
	KnockbackElapsed = 0.f;
	KnockbackStartLocation = GetActorLocation();
	KnockbackStartTime = World->GetTimeSeconds();
	bKnockbackActive = true;

	World->GetTimerManager().SetTimer(KnockbackTimerHandle, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (IsValid(this)) TickKnockback();
	}), 0.01f, true);
}

void AC_BaseCharacter::TickKnockback()
{
	if (!bKnockbackActive)
	{
		StopKnockback();
		return;
	}
	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		StopKnockback();
		return;
	}

	KnockbackElapsed = static_cast<float>(World->GetTimeSeconds() - KnockbackStartTime);
	const float Alpha = FMath::Clamp(KnockbackElapsed / KnockbackDuration, 0.f, 1.f);

	//水平位移线性推进 + 垂直抛物线 LaunchZ × 4t(1−t)（回到原高度），带扫掠碰撞
	const FVector TargetLocation = KnockbackStartLocation
		+ KnockbackDirection * (KnockbackDistance * Alpha)
		+ FVector(0.f, 0.f, KnockbackLaunchZ * 4.f * Alpha * (1.f - Alpha));

	FHitResult Hit;
	SetActorLocation(TargetLocation, /*bSweep*/true, &Hit, ETeleportType::None);

	if (Alpha >= 1.f || Hit.bBlockingHit)
	{
		StopKnockback();
	}
}

void AC_BaseCharacter::StopKnockback()
{
	bKnockbackActive = false;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(KnockbackTimerHandle);
	}
}

void AC_BaseCharacter::ApplyPullStepMotion(const FVector& Center, float StrengthPerSecond, float DeltaTime)
{
	if (StrengthPerSecond <= 0.f || DeltaTime <= 0.f) return;
	//被禁锢时不移动
	if (HasStatus(EGlyphStatusType::Root)) return;

	FVector ToCenter = Center - GetActorLocation();
	ToCenter.Z = 0.f;
	const float Distance = ToCenter.Size();
	if (Distance <= KINDA_SMALL_NUMBER) return;

	const float Step = FMath::Min(Distance, StrengthPerSecond * DeltaTime);
	SetActorLocation(GetActorLocation() + (ToCenter / Distance) * Step, /*bSweep*/true);
}
