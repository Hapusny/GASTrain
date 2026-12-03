// Fill out your copyright notice in the Description page of Project Settings.


#include "Map/C_GameMode.h"
#include "Enemy/C_EnemyBase.h"
#include "Enemy/C_EnemyCharacter.h"
#include "Map/C_GameState.h"
#include "GlyphLog.h"

void AC_GameMode::BeginPlay()
{
    Super::BeginPlay();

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

void AC_GameMode::SpawnPheromone(FVector Location, UClass* MarkedGlyphClass)
{
    UWorld* World = GetWorld();
    if (!IsValid(World))return;
    if (!IsValid(PheromoneClass))return;
    AC_Pheromone* Pheromone = World->SpawnActor<AC_Pheromone>(PheromoneClass, Location, FRotator(0.f, 0.f, 0.f));
    if (!IsValid(Pheromone))return;
	Pheromone->MarkedGlyphClass = MarkedGlyphClass;
    AC_GameState* GS = Cast<AC_GameState>(World->GetGameState());
    if (!IsValid(GS))return;
	GS->AddPheromone(Pheromone);

    UE_LOG(LogGlyph, Verbose, TEXT("Pheromone spawned: Source=%s Location=%s"),
        *GetNameSafe(MarkedGlyphClass), *Location.ToCompactString());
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

    UE_LOG(LogGlyph, Verbose, TEXT("Enemy removed: %s remaining=%d"), *GetNameSafe(Enemy), GetEnemyCount());

    //M-20：每个阶段只广播一次波次完成
    if (GetEnemyCount() == 0 && !bWaveFinishedBroadcast)
    {
        bWaveFinishedBroadcast = true;
        UE_LOG(LogGlyph, Log, TEXT("Wave finished: all enemies cleared"));
        BP_WaveFinished();
    }
}
