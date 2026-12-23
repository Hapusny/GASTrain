// 测试关卡 GameMode：无波次流程 / 无初始池 / 无元存档；关卡中央生成高血量靶子并在击杀后重新生成

#include "Test/C_TestRangeGameMode.h"

#include "Components/CapsuleComponent.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Enemy/C_SmallMobTypes.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GlyphLog.h"
#include "Kismet/GameplayStatics.h"
#include "Map/C_GameState.h"
#include "Player/C_PlayerCharacter.h"
#include "Player/C_PlayerController.h"
#include "Player/C_PlayerState.h"
#include "Test/C_TargetDummy.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AC_TestRangeGameMode::AC_TestRangeGameMode()
{
	//相机 / 战斗 HUD 读取 GameState（层数 / 阶段；阶段保持 None → 俯视视角）
	GameStateClass = AC_GameState::StaticClass();

	//沿用现有玩家资产（BP 类默认值里已配好输入映射 / 初始刻印 / 初始属性 GE）；缺失时回退 C++ 基类
	static ConstructorHelpers::FClassFinder<APlayerController> ControllerFinder(TEXT("/Game/Game/Player/BP_C_PlayerController"));
	if (ControllerFinder.Succeeded())PlayerControllerClass = ControllerFinder.Class;
	else PlayerControllerClass = AC_PlayerController::StaticClass();

	static ConstructorHelpers::FClassFinder<APawn> PawnFinder(TEXT("/Game/Game/Player/BP_C_PlayerCharacter"));
	if (PawnFinder.Succeeded())DefaultPawnClass = PawnFinder.Class;
	else DefaultPawnClass = AC_PlayerCharacter::StaticClass();

	static ConstructorHelpers::FClassFinder<APlayerState> PlayerStateFinder(TEXT("/Game/Game/Player/BP_C_PlayerState"));
	if (PlayerStateFinder.Succeeded())PlayerStateClass = PlayerStateFinder.Class;
	else PlayerStateClass = AC_PlayerState::StaticClass();

	DummyClass = AC_TargetDummy::StaticClass();
	DummySpawnTag = FName(TEXT("ArenaCenter"));
	DummyFallbackLocation = FVector::ZeroVector;
}

void AC_TestRangeGameMode::BeginPlay()
{
	Super::BeginPlay();

	//生成点：优先 ArenaCenter 标签的 TargetPoint，否则回退坐标
	FVector RequestedLocation = DummyFallbackLocation;
	FRotator RequestedRotation = FRotator::ZeroRotator;
	if (const ATargetPoint* SpawnPoint = FindDummySpawnPoint())
	{
		RequestedLocation = SpawnPoint->GetActorLocation();
		RequestedRotation = SpawnPoint->GetActorRotation();
		RequestedRotation.Pitch = 0.f;
		RequestedRotation.Roll = 0.f;
	}

	const FTransform SpawnTransform(RequestedRotation, ResolveDummySpawnLocation(RequestedLocation));
	AC_TargetDummy* Dummy = SpawnDummyAt(SpawnTransform);
	if (IsValid(Dummy))
	{
		UE_LOG(LogGlyph, Log, TEXT("TestRange: dummy spawned at %s (tag=%s)"),
			*SpawnTransform.GetLocation().ToCompactString(), *DummySpawnTag.ToString());
	}
	else
	{
		UE_LOG(LogGlyph, Warning, TEXT("TestRange: dummy spawn failed at %s"), *SpawnTransform.GetLocation().ToCompactString());
	}
}

void AC_TestRangeGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RespawnTimerHandle);
	}
	Super::EndPlay(EndPlayReason);
}

ATargetPoint* AC_TestRangeGameMode::FindDummySpawnPoint() const
{
	UWorld* World = GetWorld();
	if (!IsValid(World) || DummySpawnTag == NAME_None)return nullptr;

	//与 AC_GameMode 一致：同名 Tag 取最后遍历到的一个
	ATargetPoint* Result = nullptr;
	for (TActorIterator<ATargetPoint> It(World); It; ++It)
	{
		ATargetPoint* Point = *It;
		if (IsValid(Point) && Point->Tags.Contains(DummySpawnTag))
		{
			Result = Point;
		}
	}
	return Result;
}

float AC_TestRangeGameMode::GetDummyHalfHeight() const
{
	const UClass* Class = DummyClass ? DummyClass.Get() : AC_TargetDummy::StaticClass();
	const AC_TargetDummy* DefaultDummy = IsValid(Class) ? Class->GetDefaultObject<AC_TargetDummy>() : nullptr;
	const UCapsuleComponent* Capsule = IsValid(DefaultDummy) ? DefaultDummy->GetCapsuleComponent() : nullptr;
	return IsValid(Capsule) ? Capsule->GetUnscaledCapsuleHalfHeight() : 110.f;
}

FVector AC_TestRangeGameMode::ResolveDummySpawnLocation(const FVector& RequestedLocation) const
{
	const float HalfHeight = GetDummyHalfHeight();
	const float GroundClearance = 2.f;

	//从请求坐标上下各取一段做向下射线找地面
	if (UWorld* World = GetWorld())
	{
		const FVector Start = RequestedLocation + FVector(0.f, 0.f, 500.f);
		const FVector End = RequestedLocation - FVector(0.f, 0.f, 5000.f);
		FHitResult Hit;
		FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(TestRangeDummySpawn), false);
		const bool bHit = World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, QueryParams)
			|| World->LineTraceSingleByChannel(Hit, Start, End, ECC_WorldStatic, QueryParams);
		if (bHit)
		{
			return Hit.ImpactPoint + FVector(0.f, 0.f, HalfHeight + GroundClearance);
		}
	}

	//没有地面：直接把胶囊底放在请求 Z 上
	return RequestedLocation + FVector(0.f, 0.f, HalfHeight + GroundClearance);
}

AC_TargetDummy* AC_TestRangeGameMode::SpawnDummyAt(const FTransform& Transform)
{
	UWorld* World = GetWorld();
	UClass* Class = DummyClass ? DummyClass.Get() : AC_TargetDummy::StaticClass();
	if (!IsValid(World) || !IsValid(Class))
	{
		UE_LOG(LogGlyph, Warning, TEXT("TestRange: cannot spawn dummy (world or class invalid)"));
		return nullptr;
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AC_TargetDummy* Dummy = World->SpawnActor<AC_TargetDummy>(Class, Transform, SpawnParameters);
	CurrentDummy = Dummy;
	return Dummy;
}

AC_TargetDummy* AC_TestRangeGameMode::SpawnExtraDummy(float HealthOverride)
{
	UWorld* World = GetWorld();
	UClass* Class = DummyClass ? DummyClass.Get() : AC_TargetDummy::StaticClass();
	if (!IsValid(World) || !IsValid(Class))return nullptr;

	//以玩家前方为圆心呈环形排布：6 只一圈，每多一圈半径 +ExtraDummyRingSpacing
	FVector Forward = FVector::ForwardVector;
	FVector Center = DummyFallbackLocation;
	if (const APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(World, 0))
	{
		Forward = PlayerPawn->GetActorForwardVector();
		Forward.Z = 0.f;
		if (!Forward.Normalize())
		{
			const AController* Controller = PlayerPawn->GetController();
			Forward = IsValid(Controller)
				? FRotator(0.f, Controller->GetControlRotation().Yaw, 0.f).Vector()
				: FVector::ForwardVector;
		}
		Center = PlayerPawn->GetActorLocation() + Forward * ExtraDummySpawnAhead;
	}
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward).GetSafeNormal();

	const int32 Index = ExtraDummySpawnIndex++;
	const int32 Ring = Index / 6;
	const int32 SlotInRing = Index % 6;
	const float AngleRad = FMath::DegreesToRadians(SlotInRing * 60.f);
	const float Radius = ExtraDummyRingRadius + Ring * ExtraDummyRingSpacing;
	const FVector Requested = Center + Right * (FMath::Cos(AngleRad) * Radius) + Forward * (FMath::Sin(AngleRad) * Radius);

	const FVector Location = ResolveDummySpawnLocation(Requested);
	const FTransform Transform(FRotator(0.f, Forward.Rotation().Yaw, 0.f), Location);

	//延迟生成：在 BeginPlay（属性初始化）前写入血量 / 不重生 / 配色
	AC_TargetDummy* Dummy = World->SpawnActorDeferred<AC_TargetDummy>(Class, Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!IsValid(Dummy))
	{
		UE_LOG(LogGlyph, Warning, TEXT("TestRange: extra dummy spawn failed at %s"), *Location.ToCompactString());
		return nullptr;
	}

	Dummy->MaxHealth = HealthOverride > 0.f ? HealthOverride : ExtraDummyHealth;
	Dummy->bRespawnOnDeath = false;
	Dummy->BodyColor = ExtraDummyBodyColor;
	Dummy->FinishSpawning(Transform);

	ExtraDummies.Add(Dummy);
	UE_LOG(LogGlyph, Log, TEXT("TestRange: extra dummy #%d spawned at %s (Health=%.0f)"),
		Index + 1, *Location.ToCompactString(), Dummy->MaxHealth);
	return Dummy;
}

void AC_TestRangeGameMode::ClearExtraDummies()
{
	int32 Removed = 0;
	for (const TWeakObjectPtr<AC_TargetDummy>& WeakDummy : ExtraDummies)
	{
		if (AC_TargetDummy* Dummy = WeakDummy.Get())
		{
			Dummy->Destroy();
			++Removed;
		}
	}
	ExtraDummies.Reset();
	ExtraDummySpawnIndex = 0;
	UE_LOG(LogGlyph, Log, TEXT("TestRange: cleared %d extra dummies"), Removed);
}

int32 AC_TestRangeGameMode::GetExtraDummyCount() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AC_TargetDummy>& WeakDummy : ExtraDummies)
	{
		if (WeakDummy.IsValid())++Count;
	}
	return Count;
}

//---- 敌人开发：生成指定类型小怪（Melee/Ranged/Charger/Bomber；不提供 Boss）----

AC_SmallMobCharacter* AC_TestRangeGameMode::SpawnTestMob(ESmallMobAttackMode Mode)
{
	UWorld* World = GetWorld();
	if (!IsValid(World))return nullptr;

	//按类型选 C++ 小怪子类（几何体外观 + 状态机，无需 BP）
	UClass* MobClass = AC_SmallMobMelee::StaticClass();
	switch (Mode)
	{
	case ESmallMobAttackMode::Ranged:  MobClass = AC_SmallMobRanged::StaticClass(); break;
	case ESmallMobAttackMode::Charger: MobClass = AC_SmallMobCharger::StaticClass(); break;
	case ESmallMobAttackMode::Bomber:  MobClass = AC_SmallMobBomber::StaticClass(); break;
	case ESmallMobAttackMode::Melee:
	default: break;
	}

	//以玩家前方为圆心环形布点（6 只一圈，每多一圈半径 +TestMobRingSpacing），与生成靶子一致
	FVector Forward = FVector::ForwardVector;
	FVector Center = DummyFallbackLocation;
	if (const APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(World, 0))
	{
		Forward = PlayerPawn->GetActorForwardVector();
		Forward.Z = 0.f;
		if (!Forward.Normalize())
		{
			const AController* Controller = PlayerPawn->GetController();
			Forward = IsValid(Controller)
				? FRotator(0.f, Controller->GetControlRotation().Yaw, 0.f).Vector()
				: FVector::ForwardVector;
		}
		Center = PlayerPawn->GetActorLocation() + Forward * TestMobSpawnAhead;
	}
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward).GetSafeNormal();

	const int32 Index = TestMobSpawnIndex++;
	const int32 Ring = Index / 6;
	const int32 SlotInRing = Index % 6;
	const float AngleRad = FMath::DegreesToRadians(SlotInRing * 60.f);
	const float Radius = TestMobRingRadius + Ring * TestMobRingSpacing;
	const FVector Requested = Center + Right * (FMath::Cos(AngleRad) * Radius) + Forward * (FMath::Sin(AngleRad) * Radius);

	const FVector Location = ResolveDummySpawnLocation(Requested);
	const FTransform Transform(FRotator(0.f, Forward.Rotation().Yaw, 0.f), Location);

	AC_SmallMobCharacter* Mob = World->SpawnActorDeferred<AC_SmallMobCharacter>(MobClass, Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!IsValid(Mob))
	{
		UE_LOG(LogGlyph, Warning, TEXT("TestRange: test mob spawn failed at %s"), *Location.ToCompactString());
		return nullptr;
	}
	Mob->AttackMode = Mode;
	Mob->FinishSpawning(Transform);

	TestMobs.Add(Mob);
	UE_LOG(LogGlyph, Log, TEXT("TestRange: test mob spawned: Type=%d at %s"), static_cast<int32>(Mode), *Location.ToCompactString());
	return Mob;
}

void AC_TestRangeGameMode::ClearTestMobs()
{
	int32 Removed = 0;
	for (const TWeakObjectPtr<AC_SmallMobCharacter>& WeakMob : TestMobs)
	{
		if (AC_SmallMobCharacter* Mob = WeakMob.Get())
		{
			Mob->Destroy();
			++Removed;
		}
	}
	TestMobs.Reset();
	TestMobSpawnIndex = 0;
	UE_LOG(LogGlyph, Log, TEXT("TestRange: cleared %d test mobs"), Removed);
}

int32 AC_TestRangeGameMode::GetTestMobCount() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AC_SmallMobCharacter>& WeakMob : TestMobs)
	{
		if (WeakMob.IsValid())++Count;
	}
	return Count;
}

void AC_TestRangeGameMode::NotifyDummyKilled(AC_TargetDummy* Dummy)
{
	if (!IsValid(Dummy))return;

	++KillCount;

	//一次性靶子（SpawnExtraDummy 生成）：只计数不重生
	if (!Dummy->bRespawnOnDeath)
	{
		ExtraDummies.RemoveAll([Dummy](const TWeakObjectPtr<AC_TargetDummy>& Entry)
		{
			return !Entry.IsValid() || Entry.Get() == Dummy;
		});
		UE_LOG(LogGlyph, Log, TEXT("TestRange: extra dummy killed (no respawn); kill #%d, extra alive=%d"),
			KillCount, GetExtraDummyCount());
		return;
	}

	PendingRespawnLocation = Dummy->GetActorLocation();
	PendingRespawnRotation = Dummy->GetActorRotation();
	PendingRespawnRotation.Pitch = 0.f;
	PendingRespawnRotation.Roll = 0.f;

	UWorld* World = GetWorld();
	if (!IsValid(World))return;

	const float Delay = FMath::Max(0.f, Dummy->GetRespawnDelay());
	if (Delay <= 0.f)
	{
		RespawnDummy();
		return;
	}

	World->GetTimerManager().SetTimer(RespawnTimerHandle,
		FTimerDelegate::CreateUObject(this, &ThisClass::RespawnDummy), Delay, false);
	UE_LOG(LogGlyph, Log, TEXT("TestRange: dummy kill #%d; respawn scheduled in %.2fs"), KillCount, Delay);
}

void AC_TestRangeGameMode::RespawnDummy()
{
	AC_TargetDummy* Dummy = SpawnDummyAt(FTransform(PendingRespawnRotation, PendingRespawnLocation));
	UE_LOG(LogGlyph, Log, TEXT("TestRange: dummy respawn %s at %s (kill #%d)"),
		IsValid(Dummy) ? TEXT("succeeded") : TEXT("failed"),
		*PendingRespawnLocation.ToCompactString(), KillCount);
}

AC_TargetDummy* AC_TestRangeGameMode::GetCurrentDummy() const
{
	return CurrentDummy.Get();
}
