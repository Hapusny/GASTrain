// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Math/RandomStream.h"
#include "Map/C_GameFlow.h"
#include "Map/C_PheromoneData.h"
#include "C_Pheromone.h"
#include "C_GameMode.generated.h"

class AC_EnemyBase;
class AC_EnemyCharacter;
class AC_GlyphMonsterCharacter;
class APostProcessVolume;
class ATargetPoint;
class UDataTable;
class UC_GlyphBase;
class UC_GlyphInventoryComponent;
class UGlyphSaveGame;

struct FGlyphKillSource;

//D2-3：顿悟请求/结束；bLayerEnd 区分 Boss 层末与波次中触发
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FEpiphanyRequested, bool, bLayerEnd);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FEpiphanyEnded);

//D2-4：初始池选择完成（所选刻印已入库；2026-12-24 起不再随机附带 3 枚）
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FInitialPoolResolved);

//D2-4：初始池配置项；UnlockResonance=0 表示默认可用，>0 为总残响解锁阈值
USTRUCT(BlueprintType)
struct FGlyphInitialPoolEntry
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|GameMode|InitialPool")
	TSubclassOf<UC_GlyphBase> GlyphClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|GameMode|InitialPool")
	int32 UnlockResonance = 0;
};

//D2-4：运行时初始池选项（含解锁状态）
USTRUCT(BlueprintType)
struct FGlyphInitialPoolOption
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "C|GameMode|InitialPool")
	TSubclassOf<UC_GlyphBase> GlyphClass;

	UPROPERTY(BlueprintReadOnly, Category = "C|GameMode|InitialPool")
	FName GlyphID;

	UPROPERTY(BlueprintReadOnly, Category = "C|GameMode|InitialPool")
	int32 UnlockResonance = 0;

	UPROPERTY(BlueprintReadOnly, Category = "C|GameMode|InitialPool")
	bool bUnlocked = true;
};

/**
 *
 */
UCLASS()
class GLYPH_API AC_GameMode : public AGameModeBase
{
	GENERATED_BODY()


public:
	AC_GameMode();

	virtual void BeginPlay()override;

	//D2-4：退出/关卡卸载时保存元进度
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason)override;

	//D1-2：流程入口；bAutoStartFlow 为 true 时 BeginPlay 自动调用
	UFUNCTION(BlueprintCallable, Category = "C|GameMode|Flow")
	void StartFlow();

	//流程控制：开始界面「进入循环」；StartScreen（或 None）→ StartFlow
	UFUNCTION(BlueprintCallable, Category = "C|GameMode|Flow")
	bool EnterLoop();

	//流程控制：装配刻印倒计时剩余秒数（仅 Equip 阶段有效）
	UFUNCTION(BlueprintPure, Category = "C|GameMode|Flow")
	float GetEquipRemainingSeconds() const;

	//流程控制：装配窗口配置时长（秒）
	UFUNCTION(BlueprintPure, Category = "C|GameMode|Flow")
	float GetInitialEquipDuration() const { return InitialEquipDuration; }

	//流程控制：BossWave 内延迟生成 Boss 的倒计时
	UFUNCTION(BlueprintPure, Category = "C|GameMode|Flow")
	bool IsBossSpawnPending() const { return bBossSpawnPending; }

	UFUNCTION(BlueprintPure, Category = "C|GameMode|Flow")
	float GetBossSpawnRemainingSeconds() const;

	//流程控制：死亡/通关结算数据（进入 PlayerDeath / Victory 时生成）
	UFUNCTION(BlueprintPure, Category = "C|GameMode|Flow")
	FRunResultSummary GetRunSummary() const { return RunSummary; }

	//D1-2：仅 BossTransition 可跳过
	UFUNCTION(BlueprintCallable, Category = "C|GameMode|Flow")
	bool SkipTransition();

	//D1-2：调试/跳阶段；None 表示重置流程状态（不清理世界敌人）
	UFUNCTION(BlueprintCallable, Category = "C|GameMode|Flow")
	void ForcePhase(EGamePhase NewPhase);

	//D2-3：顿悟结束；层末顿悟推进到 Fall，波次中顿悟只恢复当前波次
	UFUNCTION(BlueprintCallable, Category = "C|GameMode|Flow")
	void CompleteEpiphany();

	//D2-3：主动触发顿悟（小怪/Boss/调试）；bLayerEnd 控制完成后是否进入 Fall
	UFUNCTION(BlueprintCallable, Category = "C|GameMode|Flow")
	void TriggerEpiphany(bool bLayerEnd);

	UFUNCTION(BlueprintPure, Category = "C|GameMode|Flow")
	bool IsEpiphanyActive() const { return bEpiphanyActive; }

	UPROPERTY(BlueprintAssignable, Category = "C|GameMode|Flow")
	FEpiphanyRequested OnEpiphanyRequested;

	UPROPERTY(BlueprintAssignable, Category = "C|GameMode|Flow")
	FEpiphanyEnded OnEpiphanyEnded;

	//D1-7：玩家死亡；任意活跃阶段可进入，重复调用忽略
	UFUNCTION(BlueprintCallable, Category = "C|GameMode|Flow")
	void HandlePlayerDeath();

	//D1-7：死亡/通关结算后重载当前关卡并直接进入循环（?StartLoop=1），整局状态全量重置
	UFUNCTION(BlueprintCallable, Category = "C|GameMode|Flow")
	void RequestRestart();

	//流程控制：死亡/通关结算后重载当前关卡回到开始界面（StartScreen）
	UFUNCTION(BlueprintCallable, Category = "C|GameMode|Flow")
	bool ReturnToStartScreen();

	UFUNCTION(BlueprintPure, Category = "C|GameMode|Flow")
	EGamePhase GetCurrentPhase() const { return CurrentPhase; }

	UFUNCTION(BlueprintPure, Category = "C|GameMode|Flow")
	int32 GetCurrentLayer() const { return CurrentLayer; }

	//关卡配置：当前生效的 5 层配置（只读；调试/验证/调平衡用）
	const TArray<FLayerConfig>& GetLayerConfigs() const { return LayerConfigs; }

	//调试/验收：直接切换当前层（1~层数；同步 GameState）
	UFUNCTION(BlueprintCallable, Category = "C|GameMode|Flow")
	bool SetCurrentLayer(int32 NewLayer);

	//D1-6：HUD 查询层数与波次/ Boss 运行时数据
	UFUNCTION(BlueprintPure, Category = "C|GameMode|Flow")
	int32 GetLayerCount() const;

	UFUNCTION(BlueprintPure, Category = "C|GameMode|Enemy")
	int32 GetRemainingWaveEnemyCount() const { return GetAliveWaveEnemyCount(); }

	UFUNCTION(BlueprintPure, Category = "C|GameMode|Enemy")
	int32 GetWaveSpawnedCount() const { return WaveSpawnedCount; }

	UFUNCTION(BlueprintPure, Category = "C|GameMode|Boss")
	AC_EnemyBase* GetBossEnemy() const;

	//D2-4：残响与元进度；AddResonance 由库存主动放弃路径调用
	UFUNCTION(BlueprintCallable, Category = "C|GameMode|Meta")
	void AddResonance(FName GlyphID, int32 Amount = 1);

	UFUNCTION(BlueprintPure, Category = "C|GameMode|Meta")
	int32 GetResonanceCount(FName GlyphID) const;

	UFUNCTION(BlueprintPure, Category = "C|GameMode|Meta")
	int32 GetTotalResonance() const;

	UFUNCTION(BlueprintPure, Category = "C|GameMode|Meta")
	bool IsInitialPoolUnlocked(FName GlyphID) const;

	UFUNCTION(BlueprintPure, Category = "C|GameMode|Meta")
	TArray<FGlyphInitialPoolOption> GetInitialPoolOptions() const;

	UFUNCTION(BlueprintPure, Category = "C|GameMode|Meta")
	bool IsInitialPoolSelectionActive() const { return bInitialPoolSelectionActive; }

	UFUNCTION(BlueprintPure, Category = "C|GameMode|Meta")
	bool IsInitialPoolSelectionCompleted() const { return bInitialPoolSelectionCompleted; }

	UFUNCTION(BlueprintPure, Category = "C|GameMode|Meta")
	int32 GetMetaSaveVersion() const;

	UFUNCTION(BlueprintPure, Category = "C|GameMode|Meta")
	bool AreHintsSeen() const;

	UFUNCTION(BlueprintCallable, Category = "C|GameMode|Meta")
	void MarkHintsSeen();

	//D2-4：开局初始池；UI 调用 Begin 显示，选择后 Confirm 入库
	UFUNCTION(BlueprintCallable, Category = "C|GameMode|Meta")
	bool BeginInitialPoolSelection();

	UFUNCTION(BlueprintCallable, Category = "C|GameMode|Meta")
	bool ConfirmInitialGlyph(TSubclassOf<UC_GlyphBase> GlyphClass);

	UFUNCTION(BlueprintCallable, Category = "C|GameMode|Meta")
	bool ConfirmRandomInitialGlyph();

	//D2-4：死亡/胜利/退出时调用；不每帧写盘
	UFUNCTION(BlueprintCallable, Category = "C|GameMode|Meta")
	void SaveMetaProgress();

	//流程控制：清空元存档（残响/初始池解锁/提示标记），并立即写盘、刷新初始池解锁状态
	UFUNCTION(BlueprintCallable, Category = "C|GameMode|Meta")
	void ClearMetaProgress();

	//D2-4：调试/验收用；解锁全部带阈值的初始池选项，返回新增数量
	UFUNCTION(BlueprintCallable, Category = "C|GameMode|Meta")
	int32 UnlockAllInitialPoolOptions();

	UPROPERTY(BlueprintAssignable, Category = "C|GameMode|Meta")
	FInitialPoolResolved OnInitialPoolResolved;

	//调试命令/诊断用；返回的是 MetaSave 内部容器（空时返回空容器）
	const TMap<FName, int32>& GetResonanceMap() const;

	const TArray<FName>& GetUnlockedInitialPoolIDs() const;

	//D1-2：阶段变化事件，供灯光/转场/黑场等 BP 表现使用
	UFUNCTION(BlueprintImplementableEvent, Category = "C|GameMode|Flow")
	void BP_PhaseChanged(EGamePhase OldPhase, EGamePhase NewPhase, int32 Layer);

	//D1-2：流程配置检查，供 Glyph.Validate 使用
	bool ValidateFlowConfig(TArray<FString>& OutWarnings) const;

	UFUNCTION(BlueprintCallable, Category = "C|GameMode|Enemy")
	AC_EnemyCharacter* SpawnEnemy(TSubclassOf<AC_EnemyCharacter> ActorClass,FVector Location, TArray<float>Values, TMap<TSubclassOf<UC_GlyphBase>, float>GlyphPool);

	//D1-3：不再生成死亡点 Actor；字段保留以兼容现有 BP 默认值，D4 清理
	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Pheromone")
	TSubclassOf<AC_Pheromone> PheromoneClass;

	//D1-3：击杀归属；仅小怪波击杀计入 GameState 账户（元素 + 刻印 + 放置槽）
	void AddPheromoneForKill(const FGlyphKillSource& KillSource);

	//D2-2：重设游戏随机流；Glyph.Seed 使用
	UFUNCTION(BlueprintCallable, Category = "C|GameMode|Flow")
	void SetRandomSeed(int32 Seed);

	//D2-2：掉落与调试共用入口；滚 1 条词条后请求玩家库存获取
	UFUNCTION(BlueprintCallable, Category = "C|GameMode|Drop")
	void GrantPlayerGlyphDrop(TSubclassOf<UC_GlyphBase> GlyphClass, int32 Level = 1);

	//D1-3：Boss 波开始时吸收的快照，D1-4 用于生成 Boss
	UPROPERTY(BlueprintReadOnly, Category = "C|GameMode|Pheromone")
	FPheromoneData AbsorbedPheromone;

	UFUNCTION(BlueprintPure, Category = "C|GameMode|Pheromone")
	FPheromoneData GetAbsorbedPheromone() const { return AbsorbedPheromone; }

	//D1-4：调试用，强制后续 Boss 抽取体型；Glyph.BossSize 调用
	UFUNCTION(BlueprintCallable, Category = "C|GameMode|Boss")
	void SetForcedBossSize(EBossSize Size);

	//D3：调试/验收用，立即应用或清理异象；Glyph.Anomaly 调用
	UFUNCTION(BlueprintCallable, Category = "C|GameMode|Flow")
	void ApplyAnomalyForDebug(FName AnomalyType);

	UFUNCTION(BlueprintCallable, Category = "C|GameMode|Boss")
	void ClearForcedBossSize();

	UFUNCTION(BlueprintPure, Category = "C|GameMode|Boss")
	EBossSize GetLastBossSize() const { return LastBossSize; }

	UFUNCTION(BlueprintCallable, Category = "C|GameMode|Enemy")
	int32 GetEnemyCount()const;

	//敌人开发：小怪群体分离等需要遍历在场敌人（只读）
	const TArray<TWeakObjectPtr<AC_EnemyBase>>& GetEnemies() const { return Enemys; }

	UFUNCTION(BlueprintCallable, Category = "C|GameMode|Enemy")
	void RemoveEnemy(AC_EnemyBase* Enemy);

	UFUNCTION(BlueprintImplementableEvent, Category = "C|GameMode|Enemy")
	void BP_WaveFinished();

protected:
	//D1-2：层配置；先放 1 条，后续扩到 5 层
	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Flow")
	TArray<FLayerConfig> LayerConfigs;

	//D1-2：Boss 刻印怪类；D1-4 替换为信息素驱动生成
	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Flow")
	TSubclassOf<AC_GlyphMonsterCharacter> BossClass;

	//D1-2：生成敌人用的刻印权重池，D1-4 的 Boss 抽取复用
	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Flow")
	TMap<TSubclassOf<UC_GlyphBase>, float> GlyphWeightPool;

	//D1-2：小怪刻印数量权重；索引 i 对应 i+1 枚，默认全 6 枚
	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Flow")
	TArray<float> MobGlyphLevelWeights;

	//已废弃：D1-4 起 Boss 刻印数量/槽位由体型决定，本字段不再读取；保留避免 BP 默认值丢失告警，D4 清理
	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Flow")
	int32 BossGlyphLevel = 6;

	//D1-4：Boss 刻印抽取时，元素对应信息素 >0 的刻印权重倍率
	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Flow")
	float BossSameElementWeightMultiplier = 3.f;

	//击杀归因权重：玩家在该放置槽（槽位+位格）用某刻印造成击杀的次数 → 该槽抽到该刻印的权重 +此倍率 × 次数
	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Flow")
	float BossSlotKillWeightPerKill = 0.5f;

	//D1-2：是否在 BeginPlay 自动开局
	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Flow")
	bool bAutoStartFlow = true;

	//流程控制：启动时先进入开始界面（StartScreen）；带 ?StartLoop=1 或关闭时按 bAutoStartFlow 直接开局
	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Flow")
	bool bEnableStartScreen = true;

	//关卡配置接管：BeginPlay 时用 C++ 平衡表覆盖 BP 里保存的 LayerConfigs / InitialPoolEntries / GlyphWeightPool / BossClass；
	//设 false 可回到 BP 手调（默认 true：C++ 表为唯一配置来源）
	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Flow")
	bool bUseCppLayerConfig = true;

	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Flow|Timing")
	float LayerStartDelay = 1.f;

	//流程控制：选择初始刻印后的装配窗口（秒）；打开刻印库面板时暂停计时
	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Flow|Timing")
	float InitialEquipDuration = 5.f;

	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Flow|Timing")
	float BossTransitionDuration = 0.5f;

	//流程控制：进入 BossWave 后延迟多少秒才生成 Boss（视角转场后留出的喘息时间）
	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Flow|Timing")
	float BossSpawnDelay = 3.f;

	//D1-2：占位顿悟停留时间；<=0 时等待 CompleteEpiphany（D2）
	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Flow|Timing")
	float EpiphanyPlaceholderDuration = 0.5f;

	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Flow|Timing")
	float FallDuration = 0.5f;

	//D1-8：正式生成点（ATargetPoint）标签；地图未配置时回退环形/偏移生成
	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Flow|Spawn")
	FName ArenaCenterTag = FName("ArenaCenter");

	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Flow|Spawn")
	FName MobSpawnPointTag = FName("ArenaMobSpawn");

	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Flow|Spawn")
	FName BossSpawnPointTag = FName("ArenaBossSpawn");

	//D1-2：小怪环形生成的半径（无生成点时回退使用，以流程原点为圆心）
	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Flow|Spawn")
	float MobSpawnRingRadius = 1500.f;

	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Flow|Spawn")
	float MobSpawnHeightOffset = 100.f;

	//D1-2：Boss 相对流程原点的生成偏移（无生成点时回退使用）
	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Flow|Spawn")
	FVector BossSpawnOffset = FVector(1500.f, 0.f, 100.f);

	//D1-3：每次击杀计入的信息素量
	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Pheromone")
	float PheromonePerKill = 1.f;

	//D2-2：小怪掉落概率与词条表；构造默认加载 DT_Affix
	//平衡配置：默认 0.4（20% -> 40%），BeginPlay 时由 ApplyCppDefaultConfig 应用
	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Drop")
	float MobGlyphDropChance = 0.4f;

	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Drop")
	TObjectPtr<UDataTable> AffixTable;

	//D2-2：非 0 时作为随机流初始种子；0 表示每次启动随机
	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Flow")
	int32 RandomSeed = 0;

	//D2-3：小怪击杀触发顿悟概率；Boss 击败固定 100%
	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Flow")
	float MobEpiphanyChance = 0.05f;

	//D2-4：初始池选项；为空时按 GlyphWeightPool 自动生成（元素均衡默认 3 + 排序解锁）
	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Meta")
	TArray<FGlyphInitialPoolEntry> InitialPoolEntries;

	//D2-4：默认选项数量（阈值=0）；超出部分按 InitialPoolUnlockThresholds 解锁
	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Meta")
	int32 InitialPoolDefaultCount = 3;

	//D2-4：总残响解锁阈值，按升序对应剩余选项
	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Meta")
	TArray<int32> InitialPoolUnlockThresholds = { 1, 3 };

	//D2-4：元进度存档槽位
	UPROPERTY(EditDefaultsOnly, Category = "C|GameMode|Meta")
	FString MetaSaveSlotName = TEXT("GlyphMeta");

private:
	//D1-1：计数覆盖小怪与刻印怪
	TArray<TWeakObjectPtr<AC_EnemyBase>>Enemys;

	//D1-2：本波小怪与 Boss 分别跟踪，用于阶段推进
	TArray<TWeakObjectPtr<AC_EnemyBase>> WaveEnemies;

	TWeakObjectPtr<AC_EnemyBase> BossEnemy;

	int32 WaveSpawnedCount = 0;

	EGamePhase CurrentPhase = EGamePhase::None;

	int32 CurrentLayer = 1;

	FTimerHandle PhaseTimer;

	FVector FlowOrigin = FVector::ZeroVector;

	//M-20：每个阶段只广播一次波次完成
	bool bWaveFinishedBroadcast = false;

	//D1-7：重开只发起一次
	bool bRestartRequested = false;

	//D1-8：地图生成点缓存；StartFlow 时读取
	TArray<TWeakObjectPtr<ATargetPoint>> MobSpawnPoints;

	TWeakObjectPtr<ATargetPoint> BossSpawnPoint;

	TWeakObjectPtr<ATargetPoint> ArenaCenterPoint;

	//D1-4：最近一次 Boss 体型与调试强制体型
	EBossSize LastBossSize = EBossSize::Small;

	bool bHasForcedBossSize = false;

	EBossSize ForcedBossSize = EBossSize::Small;

	//D2-4：元进度与初始池状态
	UPROPERTY()
	TObjectPtr<UGlyphSaveGame> MetaSave;

	//流程控制：初始池确认事件（第 1 层 LayerStart 等待初始池 → 进入 Equip）
	UFUNCTION()
	void HandleInitialPoolResolved();

	UFUNCTION()
	void TickEquip();

	//流程控制：本轮快照与结算
	void CaptureRunBaseline();

	void BuildRunSummary(bool bVictory);

	//关卡配置接管：应用 C++ 默认配置（5 层平衡表 + 初始池 + 刻印权重池 + BossClass）
	void ApplyCppDefaultConfig();

	//残响规则：游戏结束时把库存里的所有刻印转换为残响（融合刻印按主源 + 副源各 +1）
	void ConvertInventoryGlyphsToResonance();

	//每局只转换一次
	bool bRunResonanceConverted = false;

	//装配窗口暂停判定：玩家打开了刻印库面板（库存/预设/详情）
	bool IsInventoryMenuOpen() const;

	FRunResultSummary RunSummary;

	TMap<FName, int32> RunBaselineResonance;

	TArray<FName> RunBaselineUnlockedPool;

	float EquipRemaining = 0.f;

	float EquipLastTickTime = 0.f;

	bool bBossSpawnPending = false;

	//ForcePhase(BossWave) 调试用：跳过本次 Boss 生成延迟
	bool bSkipBossSpawnDelayOnce = false;

	UPROPERTY()
	TArray<FGlyphInitialPoolOption> ResolvedInitialPoolOptions;

	bool bInitialPoolSelectionActive = false;

	bool bInitialPoolSelectionCompleted = false;

	void LoadMetaProgress();

	void BuildInitialPoolOptions();

	void RefreshInitialPoolUnlocks();

	void GrantInitialGlyphs(TSubclassOf<UC_GlyphBase> ChosenClass);

	void SetPhase(EGamePhase NewPhase);

	void EnterPhase(EGamePhase NewPhase);

	void ClearPhaseTimer();

	void SchedulePhase(EGamePhase NextPhase, float Delay);

	void ResetWaveTracking();

	//D1-8：读取并排序地图上的生成点
	void CacheSpawnPoints();

	//D3：层环境（灯光/雾）与第 5 层异象
	void ApplyLayerEnvironment();

	void ApplyAnomaly(const FName& AnomalyType);

	UPROPERTY()
	TObjectPtr<APostProcessVolume> AnomalyVolume;

	FVector GetMobSpawnLocation(int32 Index, int32 MobCount) const;

	void SpawnMobWave();

	void SpawnBoss();

	//D1-3：Boss 波开始吸收层内信息素并保存快照
	void AbsorbPheromoneForBoss();

	AC_EnemyBase* SpawnFlowEnemy(TSubclassOf<AC_EnemyBase> EnemyClass, FVector Location);

	//D1-4：按吸收快照写入 Boss 四元素抗性（占比 ×0.6）
	void ApplyBossResistances(AC_EnemyBase* Boss) const;

	TSubclassOf<AC_EnemyBase> PickMobClass(const FLayerConfig& Config);

	int32 RollMobGlyphLevel();

	//D2-2：小怪掉落（仅 MobWave）；滚概率 → 抽类 → 请求入库
	void TryRollMobDrop();

	//D2-3：小怪 5% 顿悟；pending 获取未解决时跳过（不可攒）
	void TryRollMobEpiphany();

	bool bEpiphanyActive = false;

	bool bEpiphanyLayerEnd = false;

	TSubclassOf<UC_GlyphBase> PickDropGlyphClass();

	UC_GlyphInventoryComponent* GetPlayerGlyphInventory() const;

	//D2-2：掉落/词条/Boss 抽取统一使用的随机流
	FRandomStream RandomStream;

	FVector GetFlowOrigin() const;

	const FLayerConfig* GetLayerConfig() const;

	int32 GetAliveWaveEnemyCount() const;

	void HandleMobWaveCleared();

	void SyncGameState();
};
