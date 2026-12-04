// Fill out your copyright notice in the Description page of Project Settings.


#include "Map/C_GameMode.h"
#include "Enemy/C_EnemyBase.h"
#include "Enemy/C_EnemyCharacter.h"
#include "Enemy/C_GlyphMonsterCharacter.h"
#include "Glyph/C_GlyphBase.h"
#include "Map/C_GameState.h"
#include "GlyphLog.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace
{
	FString GetPhaseName(EGamePhase Phase)
	{
		const UEnum* PhaseEnum = StaticEnum<EGamePhase>();
		return IsValid(PhaseEnum) ? PhaseEnum->GetNameStringByValue(static_cast<int64>(Phase)) : TEXT("Unknown");
	}

	FString GetAttributeName(EGlyphAttribute Attribute)
	{
		const UEnum* AttributeEnum = StaticEnum<EGlyphAttribute>();
		return IsValid(AttributeEnum) ? AttributeEnum->GetNameStringByValue(static_cast<int64>(Attribute)) : TEXT("Unknown");
	}
}

AC_GameMode::AC_GameMode()
{
	//D1-2：默认每只小怪 6 枚刻印，保持现有敌人的行为
	MobGlyphLevelWeights = { 0.f, 0.f, 0.f, 0.f, 0.f, 1.f };
}

void AC_GameMode::BeginPlay()
{
    Super::BeginPlay();

    if (bAutoStartFlow)
    {
        StartFlow();
    }
}

void AC_GameMode::StartFlow()
{
    if (CurrentPhase != EGamePhase::None)
    {
        UE_LOG(LogGlyph, Warning, TEXT("StartFlow ignored: flow already running (Phase=%s, Layer=%d)"),
            *GetPhaseName(CurrentPhase), CurrentLayer);
        return;
    }

    CurrentLayer = 1;
    SetPhase(EGamePhase::LayerStart);
}

bool AC_GameMode::SkipTransition()
{
    if (CurrentPhase != EGamePhase::BossTransition)
    {
        return false;
    }

    UE_LOG(LogGlyph, Log, TEXT("BossTransition skipped (Layer=%d)"), CurrentLayer);
    SetPhase(EGamePhase::BossWave);
    return true;
}

void AC_GameMode::ForcePhase(EGamePhase NewPhase)
{
    if (NewPhase == EGamePhase::None)
    {
        ClearPhaseTimer();
        CurrentPhase = EGamePhase::None;
        CurrentLayer = 1;
        ResetWaveTracking();
        SyncGameState();
        UE_LOG(LogGlyph, Log, TEXT("GamePhase: forced None (flow reset)"));
        return;
    }

    //强制重入小怪波时先清掉上一波跟踪，避免旧弱引用干扰
    if (NewPhase == EGamePhase::MobWave)
    {
        ResetWaveTracking();
    }

    SetPhase(NewPhase);
}

void AC_GameMode::CompleteEpiphany()
{
    if (CurrentPhase != EGamePhase::Epiphany)
    {
        return;
    }

    SetPhase(EGamePhase::Fall);
}

void AC_GameMode::SetPhase(EGamePhase NewPhase)
{
    if (CurrentPhase == NewPhase)
    {
        return;
    }

    const EGamePhase OldPhase = CurrentPhase;
    CurrentPhase = NewPhase;
    ClearPhaseTimer();
    SyncGameState();

    UE_LOG(LogGlyph, Log, TEXT("GamePhase: %s -> %s (Layer %d/%d)"),
        *GetPhaseName(OldPhase), *GetPhaseName(NewPhase), CurrentLayer, GetLayerCount());

    BP_PhaseChanged(OldPhase, NewPhase, CurrentLayer);
    EnterPhase(NewPhase);
}

void AC_GameMode::EnterPhase(EGamePhase NewPhase)
{
    switch (NewPhase)
    {
    case EGamePhase::LayerStart:
        ResetWaveTracking();
        bWaveFinishedBroadcast = false;
        UE_LOG(LogGlyph, Log, TEXT("LayerStart: Layer=%d/%d"), CurrentLayer, GetLayerCount());
        SchedulePhase(EGamePhase::MobWave, LayerStartDelay);
        break;

    case EGamePhase::MobWave:
        SpawnMobWave();
        break;

    case EGamePhase::BossTransition:
        UE_LOG(LogGlyph, Log, TEXT("BossTransition: %.2fs, skippable"), BossTransitionDuration);
        SchedulePhase(EGamePhase::BossWave, BossTransitionDuration);
        break;

    case EGamePhase::BossWave:
        AbsorbPheromoneForBoss();
        SpawnBoss();
        break;

    case EGamePhase::Epiphany:
        UE_LOG(LogGlyph, Log, TEXT("Epiphany: placeholder phase (D2 wires the UI)"));
        if (EpiphanyPlaceholderDuration > 0.f)
        {
            UWorld* World = GetWorld();
            if (IsValid(World))
            {
                World->GetTimerManager().SetTimer(PhaseTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
                {
                    CompleteEpiphany();
                }), EpiphanyPlaceholderDuration, false);
            }
        }
        break;

    case EGamePhase::Fall:
        UE_LOG(LogGlyph, Log, TEXT("Fall: Layer=%d/%d"), CurrentLayer, GetLayerCount());
        {
            UWorld* World = GetWorld();
            if (!IsValid(World)) break;

            World->GetTimerManager().SetTimer(PhaseTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
            {
                if (CurrentLayer >= GetLayerCount())
                {
                    SetPhase(EGamePhase::Victory);
                }
                else
                {
                    ++CurrentLayer;
                    SetPhase(EGamePhase::LayerStart);
                }
            }), FMath::Max(0.f, FallDuration), false);
        }
        break;

    case EGamePhase::Victory:
        UE_LOG(LogGlyph, Log, TEXT("Victory: Layer=%d/%d"), CurrentLayer, GetLayerCount());
        break;

    case EGamePhase::PlayerDeath:
        UE_LOG(LogGlyph, Log, TEXT("PlayerDeath: placeholder phase (D1-7 wires death/restart)"));
        break;

    default:
        break;
    }
}

void AC_GameMode::ClearPhaseTimer()
{
    UWorld* World = GetWorld();
    if (!IsValid(World))return;

    World->GetTimerManager().ClearTimer(PhaseTimer);
}

void AC_GameMode::SchedulePhase(EGamePhase NextPhase, float Delay)
{
    if (Delay <= 0.f)
    {
        SetPhase(NextPhase);
        return;
    }

    UWorld* World = GetWorld();
    if (!IsValid(World))return;

    World->GetTimerManager().SetTimer(PhaseTimer, FTimerDelegate::CreateWeakLambda(this, [this, NextPhase]()
    {
        SetPhase(NextPhase);
    }), Delay, false);
}

void AC_GameMode::ResetWaveTracking()
{
    WaveEnemies.Reset();
    BossEnemy.Reset();
    WaveSpawnedCount = 0;
}

void AC_GameMode::SpawnMobWave()
{
    ResetWaveTracking();
    bWaveFinishedBroadcast = false;

    const FLayerConfig* Config = GetLayerConfig();
    if (!Config)
    {
        UE_LOG(LogGlyph, Error, TEXT("MobWave: no LayerConfig for layer %d; advancing to BossTransition"), CurrentLayer);
        SetPhase(EGamePhase::BossTransition);
        return;
    }

    FlowOrigin = GetFlowOrigin();

    const int32 MobCount = FMath::Max(0, Config->MobCount);
    bool bWarnedInvalidMob = false;

    for (int32 Index = 0; Index < MobCount; ++Index)
    {
        TSubclassOf<AC_EnemyBase> MobClass = PickMobClass(*Config);
        if (!IsValid(MobClass.Get()))
        {
            if (!bWarnedInvalidMob)
            {
                UE_LOG(LogGlyph, Warning, TEXT("MobWave: layer %d has no valid MobWeight entry; remaining mobs skipped"), CurrentLayer);
                bWarnedInvalidMob = true;
            }
            break;
        }

        const float AngleDegrees = 360.f * static_cast<float>(Index) / static_cast<float>(FMath::Max(1, MobCount));
        const FVector Offset = FRotator(0.f, AngleDegrees, 0.f).Vector() * MobSpawnRingRadius;
        FVector Location = FlowOrigin + Offset;
        Location.Z = FlowOrigin.Z + MobSpawnHeightOffset;

        if (AC_EnemyBase* Mob = SpawnFlowEnemy(MobClass, Location, Config->MobHealthScale, false))
        {
            WaveEnemies.Add(Mob);
            ++WaveSpawnedCount;
        }
    }

    UE_LOG(LogGlyph, Log, TEXT("MobWave spawned: %d/%d (Layer=%d)"), WaveSpawnedCount, MobCount, CurrentLayer);

    if (WaveSpawnedCount <= 0)
    {
        UE_LOG(LogGlyph, Error, TEXT("MobWave spawned no enemies; advancing to BossTransition"));
        SetPhase(EGamePhase::BossTransition);
        return;
    }

    //生成过程中若已被清空，立即进入转场
    if (GetAliveWaveEnemyCount() == 0)
    {
        HandleMobWaveCleared();
    }
}

void AC_GameMode::SpawnBoss()
{
    BossEnemy.Reset();

    if (!IsValid(BossClass.Get()))
    {
        UE_LOG(LogGlyph, Error, TEXT("BossWave: BossClass is not configured; advancing to Epiphany"));
        SetPhase(EGamePhase::Epiphany);
        return;
    }

    FlowOrigin = GetFlowOrigin();

    const FLayerConfig* Config = GetLayerConfig();
    const float HealthScale = Config ? Config->BossHealthScale : 1.f;

    AC_EnemyBase* Boss = SpawnFlowEnemy(BossClass, FlowOrigin + BossSpawnOffset, HealthScale, true);
    if (!IsValid(Boss))
    {
        UE_LOG(LogGlyph, Error, TEXT("BossWave: failed to spawn boss; advancing to Epiphany"));
        SetPhase(EGamePhase::Epiphany);
        return;
    }

    BossEnemy = Boss;
    UE_LOG(LogGlyph, Log, TEXT("BossWave spawned: %s (Layer=%d)"), *GetNameSafe(Boss), CurrentLayer);
}

AC_EnemyBase* AC_GameMode::SpawnFlowEnemy(TSubclassOf<AC_EnemyBase> EnemyClass, FVector Location, float HealthScale, bool bBoss)
{
    UWorld* World = GetWorld();
    if (!IsValid(World) || !IsValid(EnemyClass.Get()))
    {
        UE_LOG(LogGlyph, Warning, TEXT("SpawnFlowEnemy rejected: world or class invalid (Class=%s)"),
            *GetNameSafe(EnemyClass.Get()));
        return nullptr;
    }

    FActorSpawnParameters SpawnParameters;
    //D1-2：生成点被占用时自动调整，避免固定点碰撞导致整波生成失败
    SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

    AC_EnemyBase* Enemy = World->SpawnActor<AC_EnemyBase>(EnemyClass, Location, FRotator::ZeroRotator, SpawnParameters);
    if (!IsValid(Enemy))
    {
        UE_LOG(LogGlyph, Warning, TEXT("SpawnFlowEnemy failed: Class=%s Location=%s"),
            *GetNameSafe(EnemyClass.Get()), *Location.ToCompactString());
        return nullptr;
    }

    Enemys.AddUnique(MakeWeakObjectPtr<AC_EnemyBase>(Enemy));

    if (AC_GlyphMonsterCharacter* GlyphMonster = Cast<AC_GlyphMonsterCharacter>(Enemy))
    {
        const int32 GlyphCount = bBoss ? BossGlyphLevel : RollMobGlyphLevel();
        if (GlyphCount > 0)
        {
            if (GlyphWeightPool.Num() > 0)
            {
                GlyphMonster->GiveGlyph(GlyphCount, GlyphWeightPool);
            }
            else
            {
                UE_LOG(LogGlyph, Warning, TEXT("SpawnFlowEnemy: GlyphWeightPool is empty; %s spawned without glyphs"), *GetNameSafe(Enemy));
            }
        }
    }

    //GiveGlyph/BP_BeginInit 已结算基础生命，再应用层倍率
    Enemy->ApplyHealthScale(HealthScale);

    UE_LOG(LogGlyph, Log, TEXT("FlowEnemy spawned: %s Class=%s Boss=%d Location=%s registered=%d"),
        *GetNameSafe(Enemy), *GetNameSafe(EnemyClass.Get()), bBoss ? 1 : 0, *Location.ToCompactString(), GetEnemyCount());

    return Enemy;
}

TSubclassOf<AC_EnemyBase> AC_GameMode::PickMobClass(const FLayerConfig& Config) const
{
    float TotalWeight = 0.f;
    for (const TPair<TSubclassOf<AC_EnemyBase>, float>& Pair : Config.MobWeight)
    {
        if (IsValid(Pair.Key.Get()) && Pair.Value > 0.f)
        {
            TotalWeight += Pair.Value;
        }
    }
    if (TotalWeight <= 0.f)return nullptr;

    const float Roll = FMath::FRandRange(0.f, TotalWeight);
    float Accumulated = 0.f;
    TSubclassOf<AC_EnemyBase> LastValid = nullptr;

    for (const TPair<TSubclassOf<AC_EnemyBase>, float>& Pair : Config.MobWeight)
    {
        if (!IsValid(Pair.Key.Get()) || Pair.Value <= 0.f)continue;

        LastValid = Pair.Key;
        Accumulated += Pair.Value;
        if (Roll <= Accumulated)
        {
            return Pair.Key;
        }
    }

    return LastValid;
}

int32 AC_GameMode::RollMobGlyphLevel() const
{
    float TotalWeight = 0.f;
    for (float Weight : MobGlyphLevelWeights)
    {
        if (Weight > 0.f)TotalWeight += Weight;
    }
    if (TotalWeight <= 0.f)return 0;

    const float Roll = FMath::FRandRange(0.f, TotalWeight);
    float Accumulated = 0.f;

    for (int32 Index = 0; Index < MobGlyphLevelWeights.Num(); ++Index)
    {
        const float Weight = FMath::Max(0.f, MobGlyphLevelWeights[Index]);
        if (Weight <= 0.f)continue;

        Accumulated += Weight;
        if (Roll <= Accumulated)
        {
            return Index + 1;
        }
    }

    return MobGlyphLevelWeights.Num();
}

FVector AC_GameMode::GetFlowOrigin() const
{
    UWorld* World = GetWorld();
    if (!IsValid(World))return FVector::ZeroVector;

    if (APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(World, 0))
    {
        return PlayerPawn->GetActorLocation();
    }

    for (TActorIterator<APlayerStart> It(World); It; ++It)
    {
        if (IsValid(*It))return It->GetActorLocation();
    }

    UE_LOG(LogGlyph, Warning, TEXT("GetFlowOrigin: no player pawn or PlayerStart found; using world origin"));
    return FVector::ZeroVector;
}

const FLayerConfig* AC_GameMode::GetLayerConfig() const
{
    const int32 Index = CurrentLayer - 1;
    return LayerConfigs.IsValidIndex(Index) ? &LayerConfigs[Index] : nullptr;
}

int32 AC_GameMode::GetLayerCount() const
{
    return FMath::Max(1, LayerConfigs.Num());
}

int32 AC_GameMode::GetAliveWaveEnemyCount() const
{
    int32 Count = 0;
    for (const TWeakObjectPtr<AC_EnemyBase>& Enemy : WaveEnemies)
    {
        if (Enemy.IsValid())Count++;
    }
    return Count;
}

void AC_GameMode::HandleMobWaveCleared()
{
    if (CurrentPhase != EGamePhase::MobWave)return;

    if (!bWaveFinishedBroadcast)
    {
        bWaveFinishedBroadcast = true;
        UE_LOG(LogGlyph, Log, TEXT("Wave finished: all %d mobs cleared (Layer=%d)"), WaveSpawnedCount, CurrentLayer);
        BP_WaveFinished();
    }

    SetPhase(EGamePhase::BossTransition);
}

void AC_GameMode::SyncGameState()
{
    UWorld* World = GetWorld();
    if (!IsValid(World))return;

    AC_GameState* FlowGameState = Cast<AC_GameState>(World->GetGameState());
    if (IsValid(FlowGameState))
    {
        FlowGameState->SetFlowState(CurrentLayer, CurrentPhase);
    }
}

bool AC_GameMode::ValidateFlowConfig(TArray<FString>& OutWarnings) const
{
    OutWarnings.Reset();

    if (LayerConfigs.Num() == 0)
    {
        OutWarnings.Add(TEXT("LayerConfigs is empty; the flow cannot spawn a mob wave"));
    }
    else
    {
        for (int32 Index = 0; Index < LayerConfigs.Num(); ++Index)
        {
            const FLayerConfig& Config = LayerConfigs[Index];

            if (Config.MobCount < 0)
            {
                OutWarnings.Add(FString::Printf(TEXT("Layer %d has negative MobCount (%d)"), Index + 1, Config.MobCount));
            }

            float TotalWeight = 0.f;
            for (const TPair<TSubclassOf<AC_EnemyBase>, float>& Pair : Config.MobWeight)
            {
                if (IsValid(Pair.Key.Get()) && Pair.Value > 0.f)
                {
                    TotalWeight += Pair.Value;
                }
            }
            if (TotalWeight <= 0.f)
            {
                OutWarnings.Add(FString::Printf(TEXT("Layer %d MobWeight has no valid positive entry"), Index + 1));
            }

            if (Config.MobHealthScale <= 0.f || Config.BossHealthScale <= 0.f)
            {
                OutWarnings.Add(FString::Printf(TEXT("Layer %d has non-positive health scale (Mob=%.2f Boss=%.2f)"),
                    Index + 1, Config.MobHealthScale, Config.BossHealthScale));
            }
        }
    }

    if (!IsValid(BossClass.Get()))
    {
        OutWarnings.Add(TEXT("BossClass is not configured"));
    }
    if (GlyphWeightPool.Num() == 0)
    {
        OutWarnings.Add(TEXT("GlyphWeightPool is empty; spawned enemies will have no glyphs"));
    }

    for (const FString& Warning : OutWarnings)
    {
        UE_LOG(LogGlyph, Warning, TEXT("FlowConfig: %s"), *Warning);
    }

    return OutWarnings.Num() == 0;
}

AC_EnemyCharacter* AC_GameMode::SpawnEnemy(TSubclassOf<AC_EnemyCharacter> ActorClass, FVector Location, TArray<float> Values, TMap<TSubclassOf<UC_GlyphBase>, float>GlyphPool)
{
    UWorld* World = GetWorld();
    AC_EnemyCharacter* Actor = nullptr;
    if (!IsValid(World)) {
        UE_LOG(LogGlyph, Warning, TEXT("SpawnEnemy rejected: world is invalid"));
        return Actor;
    }

    if (!IsValid(ActorClass)) {
        UE_LOG(LogGlyph, Warning, TEXT("SpawnEnemy rejected: actor class is null"));
        return Actor;
    }
    Actor = World->SpawnActor<AC_EnemyCharacter>(ActorClass, Location,FRotator(0.f,0.f,0.f));
    if (!IsValid(Actor)) {
        UE_LOG(LogGlyph, Warning, TEXT("SpawnEnemy rejected: spawn failed (Class=%s)"), *GetNameSafe(ActorClass.Get()));
        return Actor;
    }

    //M-01：所有生成路径统一登记，保证 GetEnemyCount 准确
    if (GetEnemyCount() == 0)bWaveFinishedBroadcast = false;
    Enemys.AddUnique(MakeWeakObjectPtr<AC_EnemyBase>(Actor));
    UE_LOG(LogGlyph, Log, TEXT("Enemy spawned: Class=%s Location=%s registered=%d"),
        *GetNameSafe(ActorClass.Get()), *Location.ToCompactString(), GetEnemyCount());

    if (Values.Num() == 0) return Actor;

    // 1. 计算总权重
    float TotalWeight = 0.0f;
    for (float Weight : Values)TotalWeight += Weight;

    // 2. 生成随机数 [0, TotalWeight)
    float RandomValue = FMath::FRandRange(0.0f, TotalWeight);

    // 3. 遍历找到对应索引
    float Cumulative = 0.0f;
    for (int32 i = 0; i < Values.Num(); i++)
    {
        Cumulative += Values[i];
        if (RandomValue < Cumulative)
        {
            Actor->GiveGlyph(i + 1, GlyphPool);
            return Actor;
        }
    }

    // 保底返回最后一个（浮点误差兜底）
    Actor->GiveGlyph(Values.Num(), GlyphPool);

    return Actor;
}

void AC_GameMode::AddPheromoneForKill(UClass* SourceGlyphClass)
{
    if (!IsValid(SourceGlyphClass) || !SourceGlyphClass->IsChildOf(UC_GlyphBase::StaticClass()))
    {
        UE_LOG(LogGlyph, Verbose, TEXT("Pheromone not counted: kill has no glyph source"));
        return;
    }

    const UC_GlyphBase* SourceDefault = SourceGlyphClass->GetDefaultObject<UC_GlyphBase>();
    const EGlyphAttribute Attribute = IsValid(SourceDefault) ? SourceDefault->GlyphAttribute : EGlyphAttribute::None;
    if (Attribute == EGlyphAttribute::None)
    {
        UE_LOG(LogGlyph, Verbose, TEXT("Pheromone not counted: source %s has no element"), *GetNameSafe(SourceGlyphClass));
        return;
    }

    UWorld* World = GetWorld();
    AC_GameState* GS = IsValid(World) ? Cast<AC_GameState>(World->GetGameState()) : nullptr;
    if (!IsValid(GS))
    {
        UE_LOG(LogGlyph, Warning, TEXT("AddPheromoneForKill: GameState is invalid; kill not counted"));
        return;
    }

    GS->AddPheromone(Attribute, PheromonePerKill);
    UE_LOG(LogGlyph, Log, TEXT("Pheromone from kill: Element=%s Amount=%.2f Total=%.2f"),
        *GetAttributeName(Attribute), PheromonePerKill, GS->GetPheromoneTotal());
}

void AC_GameMode::AbsorbPheromoneForBoss()
{
    UWorld* World = GetWorld();
    AC_GameState* GS = IsValid(World) ? Cast<AC_GameState>(World->GetGameState()) : nullptr;
    if (!IsValid(GS))
    {
        UE_LOG(LogGlyph, Warning, TEXT("AbsorbPheromoneForBoss: GameState is invalid; using empty snapshot"));
        AbsorbedPheromone = FPheromoneData();
        return;
    }

    AbsorbedPheromone = GS->AbsorbPheromone();
    UE_LOG(LogGlyph, Log, TEXT("Boss pheromone absorbed: Total=%.2f"), AbsorbedPheromone.TotalAmount);

    for (const TPair<EGlyphAttribute, float>& Pair : AbsorbedPheromone.Amounts)
    {
        UE_LOG(LogGlyph, Log, TEXT("  Boss pheromone %s = %.2f"), *GetAttributeName(Pair.Key), Pair.Value);
    }
}

int32 AC_GameMode::GetEnemyCount() const
{
    int32 Count = 0;
    for (const TWeakObjectPtr<AC_EnemyBase>& Enemy : Enemys)
    {
        if (Enemy.IsValid())Count++;
    }
    return Count;
}

void AC_GameMode::RemoveEnemy(AC_EnemyBase* Enemy)
{
    if (!IsValid(Enemy))return;

    Enemys.Remove(Enemy);
    Enemys.RemoveAll([](const TWeakObjectPtr<AC_EnemyBase>& Entry) { return !Entry.IsValid(); });

    const bool bWasWaveEnemy = WaveEnemies.RemoveAll([Enemy](const TWeakObjectPtr<AC_EnemyBase>& Entry)
    {
        return Entry.Get() == Enemy;
    }) > 0;
    const bool bWasBoss = BossEnemy.Get() == Enemy;
    if (bWasBoss)BossEnemy.Reset();

    UE_LOG(LogGlyph, Verbose, TEXT("Enemy removed: %s remaining=%d waveAlive=%d boss=%d"),
        *GetNameSafe(Enemy), GetEnemyCount(), GetAliveWaveEnemyCount(), bWasBoss ? 1 : 0);

    //D1-2：本波小怪清空推进到 Boss 转场
    if (CurrentPhase == EGamePhase::MobWave && bWasWaveEnemy && WaveSpawnedCount > 0 && GetAliveWaveEnemyCount() == 0)
    {
        HandleMobWaveCleared();
    }
    //D1-2：Boss 击破进入顿悟占位
    else if (CurrentPhase == EGamePhase::BossWave && bWasBoss)
    {
        UE_LOG(LogGlyph, Log, TEXT("Boss defeated: %s (Layer=%d)"), *GetNameSafe(Enemy), CurrentLayer);
        SetPhase(EGamePhase::Epiphany);
    }
}
