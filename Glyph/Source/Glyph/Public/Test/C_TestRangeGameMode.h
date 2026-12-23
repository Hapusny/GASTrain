// 测试关卡 GameMode：无波次流程 / 无初始池 / 无元存档；关卡中央生成高血量靶子并在击杀后重新生成

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Enemy/C_SmallMobCharacter.h"
#include "C_TestRangeGameMode.generated.h"

class AC_TargetDummy;
class ATargetPoint;

/**
 * 测试关卡 GameMode（独立地图 TestRange 的 GameMode Override）：
 * - 不是 AC_GameMode：不跑层/波次流程、不弹初始池、不读写元存档；GameState 用 AC_GameState（相机 / 战斗 HUD 照常工作）
 * - 玩家角色 / 控制器 / PlayerState 默认指向现有 BP_C_Player*（C++ 构造里 FClassFinder，缺失回退 C++ 基类）
 * - BeginPlay 在 ArenaCenter 生成点（无则回退坐标）生成一只 AC_TargetDummy；靶子死亡后延迟在原地重新生成
 */
UCLASS()
class GLYPH_API AC_TestRangeGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AC_TestRangeGameMode();

	virtual void BeginPlay() override;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	//靶子类（默认 C_TargetDummy）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|TestRange")
	TSubclassOf<AC_TargetDummy> DummyClass;

	//靶子生成点：地图中 Tags 含该名字的 ATargetPoint（沿用主关卡 ArenaCenter 约定）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|TestRange")
	FName DummySpawnTag;

	//找不到生成点时的回退坐标（Z 由向下射线落到地面后修正）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|TestRange")
	FVector DummyFallbackLocation;

	//---- 测试生成的一次性靶子（默认 100 血、死亡不重生，用于多目标测试）----

	//生成靶子的血量（默认 100）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|TestRange|Extra")
	float ExtraDummyHealth = 100.f;

	//生成布点：玩家前方圆心距离 / 环形半径 / 每多一圈的半径增量（6 只一圈）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|TestRange|Extra")
	float ExtraDummySpawnAhead = 450.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|TestRange|Extra")
	float ExtraDummyRingRadius = 150.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|TestRange|Extra")
	float ExtraDummyRingSpacing = 120.f;

	//生成靶子的颜色（黄橙，与中心靶子区分）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|TestRange|Extra")
	FLinearColor ExtraDummyBodyColor = FLinearColor(1.f, 0.75f, 0.2f);

	//在玩家前方按环形布点生成一只一次性靶子（HealthOverride > 0 时覆盖血量；默认 ExtraDummyHealth = 100）
	UFUNCTION(BlueprintCallable, Category = "C|TestRange")
	AC_TargetDummy* SpawnExtraDummy(float HealthOverride = -1.f);

	//清除所有由 SpawnExtraDummy 生成的靶子（不影响中心靶子）
	UFUNCTION(BlueprintCallable, Category = "C|TestRange")
	void ClearExtraDummies();

	UFUNCTION(BlueprintPure, Category = "C|TestRange")
	float GetExtraDummyHealth() const { return ExtraDummyHealth; }

	UFUNCTION(BlueprintPure, Category = "C|TestRange")
	int32 GetExtraDummyCount() const;

	//由靶子死亡时调用：中心靶子记录位置/朝向并延迟重新生成；一次性靶子只计数不重生
	void NotifyDummyKilled(AC_TargetDummy* Dummy);

	UFUNCTION(BlueprintPure, Category = "C|TestRange")
	AC_TargetDummy* GetCurrentDummy() const;

	UFUNCTION(BlueprintPure, Category = "C|TestRange")
	int32 GetKillCount() const { return KillCount; }

	//---- 敌人开发：生成指定类型小怪（Melee/Ranged/Charger/Bomber；不提供 Boss）----

	//生成布点：玩家前方圆心距离 / 环形半径 / 每多一圈的半径增量（6 只一圈，与生成靶子一致）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|TestRange|Mob")
	float TestMobSpawnAhead = 450.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|TestRange|Mob")
	float TestMobRingRadius = 150.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|TestRange|Mob")
	float TestMobRingSpacing = 120.f;

	//在玩家前方环形布点生成一只指定类型的小怪（C++ 小怪子类，几何体外观 + 状态机）
	UFUNCTION(BlueprintCallable, Category = "C|TestRange")
	AC_SmallMobCharacter* SpawnTestMob(ESmallMobAttackMode Mode);

	//清除所有由 SpawnTestMob 生成且仍存活的小怪
	UFUNCTION(BlueprintCallable, Category = "C|TestRange")
	void ClearTestMobs();

	UFUNCTION(BlueprintPure, Category = "C|TestRange")
	int32 GetTestMobCount() const;

private:
	ATargetPoint* FindDummySpawnPoint() const;

	//把请求坐标落到地面并抬高到胶囊半高（胶囊底贴地）
	FVector ResolveDummySpawnLocation(const FVector& RequestedLocation) const;

	float GetDummyHalfHeight() const;

	AC_TargetDummy* SpawnDummyAt(const FTransform& Transform);

	void RespawnDummy();

	TWeakObjectPtr<AC_TargetDummy> CurrentDummy;

	//由 SpawnExtraDummy 生成的靶子（弱引用；死亡/清除后自然失效）
	TArray<TWeakObjectPtr<AC_TargetDummy>> ExtraDummies;

	//下一次生成布点序号（0 起；每 6 只进一圈）
	int32 ExtraDummySpawnIndex = 0;

	//由 SpawnTestMob 生成的小怪（弱引用；死亡/清除后自然失效）与下一次布点序号
	TArray<TWeakObjectPtr<AC_SmallMobCharacter>> TestMobs;

	int32 TestMobSpawnIndex = 0;

	FVector PendingRespawnLocation = FVector::ZeroVector;

	FRotator PendingRespawnRotation = FRotator::ZeroRotator;

	FTimerHandle RespawnTimerHandle;

	int32 KillCount = 0;
};
