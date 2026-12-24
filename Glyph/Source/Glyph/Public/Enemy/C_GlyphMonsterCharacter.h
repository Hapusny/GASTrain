// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Enemy/C_EnemyBase.h"
#include "Glyph/C_GlyphBase.h"
#include "Map/C_GameFlow.h"
#include "C_GlyphMonsterCharacter.generated.h"

class AC_GreyFxActor;
class UGameplayEffect;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;
class UWidgetComponent;

/**
 * D1-4：按槽位填充刻印的分配项；用于 Boss 按体型生成的槽位方案。
 */
USTRUCT(BlueprintType)
struct FGlyphSlotAssignment
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Enemy|Glyph")
	TSubclassOf<UC_GlyphBase> GlyphClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Enemy|Glyph")
	EGlyphType SlotType = EGlyphType::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Enemy|Glyph")
	int32 Level = 1;

	//D3：Boss 刻印词条；玩家掉落/图鉴/HUD 共用同一词条结构
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "C|Enemy|Glyph")
	TArray<FGlyphAffix> Affixes;
};

/**
 * D1-1：刻印怪，持有刻印库容与三槽能力；后续 Boss 也使用本类。
 */
UCLASS()
class GLYPH_API AC_GlyphMonsterCharacter : public AC_EnemyBase
{
	GENERATED_BODY()

public:
	AC_GlyphMonsterCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	//D3：AI 槽位门槛；Heal 技能在生命 >= 阈值时不施放，改为短重试冷却
	virtual bool CanActivateGlyphSlot(EGlyphType SlotType, const UC_GlyphBase* BaseGlyph) override;

	//敌人开发：Boss 特异化——槽位刻印的 RunningConfiguration 按体型放大范围 / 调整伤害与冷却（玩家默认不改）
	virtual void ModifyGlyphRunningContext(EGlyphType SlotType, UC_GlyphBase* ExecuteBase, FGlyphConfigurationContext& Context) override;

	//D3：Boss 颜色表现；由 GameMode 按主导信息素写入
	UFUNCTION(BlueprintCallable, Category = "C|Enemy|Boss")
	void SetBossVisualTint(const FLinearColor& Color);

	//普攻本位、技能本位、位移本位、普攻变位、技能变位、位移变位分别对应6个等级解锁的槽位
	UFUNCTION(BlueprintCallable, Category = "C|Enemy|Glyph")
	void GiveGlyph(int32 Level, TMap<TSubclassOf<UC_GlyphBase>, float>GlyphPool);

	//D1-4：按显式槽位/等级入库，最后一次 BP_BeginInit；GiveGlyph 与 Boss 生成共用
	UFUNCTION(BlueprintCallable, Category = "C|Enemy|Glyph")
	void GiveGlyphAtSlots(const TArray<FGlyphSlotAssignment>& Assignments);

	//D1-4：记录 Boss 体型后按槽位方案填刻印；BP_BeginInit 可读取 BossSize
	UFUNCTION(BlueprintCallable, Category = "C|Enemy|Boss")
	void ApplyBossConfiguration(EBossSize InSize, const TArray<FGlyphSlotAssignment>& Assignments);

	//D1-4：体型，供 BP/HUD 读取；D3 起同时驱动 Actor 缩放
	UPROPERTY(BlueprintReadOnly, Category = "C|Enemy|Boss")
	EBossSize BossSize = EBossSize::Small;

	//D3：AI Heal 生命阈值（生命 < 阈值才允许施放）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|AI")
	float HealHealthThreshold = 0.5f;

	//敌人开发：基础生命初始化 GE（默认 GE_Init）；C++ 基类在 BP_BeginInit 之后若 MaxHealth 仍为 0 时兜底应用
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|Attribute")
	TSubclassOf<UGameplayEffect> InitialAttributesEffect;

	//D3：Heal 被门槛拒绝时的短重试冷却，避免行为树每帧重试
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|AI")
	float HealGateRetryCooldown = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|AI")
	TSubclassOf<UGameplayEffect> SkillGateCooldownEffect;

	//D3：Boss 颜色光；普通刻印怪保持关闭
	UPROPERTY(VisibleAnywhere, Category = "C|Enemy|Boss")
	TObjectPtr<UPointLightComponent> BossAuraLight;

	//---- 敌人开发：C++ 七标签分层决策器（默认启用；启用时停掉 BP 行为树 brain，不再依赖 BT 接线）----
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|AI")
	bool bUseCppAI = true;

	//期望距离带：Ranged 600~1000，Melee < 200（GDD 七标签）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|AI")
	float AIRangedMin = 600.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|AI")
	float AIRangedMax = 1000.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|AI")
	float AIMeleeRange = 200.f;

	//距离容差 / 决策间隔 / 施放后短暂停手 / 受击后视为受威胁的时长
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|AI")
	float AIApproachTolerance = 60.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|AI")
	float AIThinkInterval = 0.15f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|AI")
	float AICastBusyTime = 0.25f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|AI")
	float AIThreatMemory = 0.6f;

	//---- 敌人开发：Boss 特异化（基础攻击 + 刻印可选能力池 + Boss 化数值 + 走位 / 避障）----

	//预警色（基础攻击 / 蓄势统一用红色）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Enemy|Visual")
	FLinearColor WarningColor = FLinearColor(1.f, 0.05f, 0.03f);

	//基础攻击·横扫（前方扇形；范围/伤害（中型基准）吃体型倍率）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|BasicAttack")
	float BasicSweepRange = 320.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|BasicAttack")
	float BasicSweepAngle = 100.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|BasicAttack")
	float BasicSweepDamage = 6.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|BasicAttack")
	float BasicSweepCooldown = 2.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|BasicAttack")
	float BasicSweepWindup = 0.45f;

	//基础攻击·震地（自身周围环形）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|BasicAttack")
	float BasicSlamRadius = 400.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|BasicAttack")
	float BasicSlamDamage = 8.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|BasicAttack")
	float BasicSlamCooldown = 6.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|BasicAttack")
	float BasicSlamWindup = 0.55f;

	//基础攻击结算后的停顿（秒）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|BasicAttack")
	float BasicAttackRecover = 0.25f;

	//移速重排：Boss 移速按体型（小 600 / 中 560 / 大 530 / 巨 500）；大/巨更慢但攻击范围倍率更高
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|BossScale")
	TArray<float> BossMoveSpeeds = { 600.f, 560.f, 530.f, 500.f };

	//Boss 化刻印数值：按体型（小 / 中 / 大 / 巨）的倍率——判定范围（CollisionSize / 生成物 Size、Range）、伤害、冷却
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|BossScale")
	TArray<float> BossRangeScales = { 1.3f, 1.5f, 1.8f, 2.2f };

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|BossScale")
	TArray<float> BossDamageScales = { 0.8f, 1.0f, 1.2f, 1.4f };

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|BossScale")
	TArray<float> BossCooldownScales = { 1.5f, 1.6f, 1.8f, 2.0f };

	//Boss 刻印能力最低冷却（秒；原本 0 冷却的刻印也给）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|BossScale")
	float MinBossGlyphCooldown = 3.f;

	//Boss 施放刻印能力前的蓄势时长（秒；站定 + 红色环预警）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|BossScale")
	float BossCastWindup = 0.4f;

	//位移槽：玩家超过 RangedMax × 该倍率时用 Dash 拉近
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|AI")
	float AIFarDashFactor = 1.3f;

	//走位：目标距离带内切向环绕（速度比例 / 换向间隔）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|AI")
	bool bEnableStrafe = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|AI")
	float StrafeInputScale = 0.7f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|AI")
	float StrafeFlipMin = 2.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|AI")
	float StrafeFlipMax = 4.f;

	//避障：每 AvoidCheckInterval 秒检查一次实际位移；被挡则沿切线绕行 AvoidDuration 秒（左右射线选空侧）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|AI")
	float AvoidCheckInterval = 0.2f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|AI")
	float AvoidDuration = 0.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|AI")
	float AvoidProbeDistance = 200.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|AI")
	float AvoidStuckThreshold = 25.f;

	UFUNCTION(BlueprintImplementableEvent, Category = "C|Enemy|Init")
	void BP_BeginInit(int32 Level);

private:
	//---- 敌人开发：C++ 决策器内部 ----
	void TickCppAI(float DeltaSeconds);
	void TryStopBehaviorTree();
	bool IsAnySlotAbilityActive() const;
	bool TryActivateSlotByTag(EGlyphType SlotType);
	bool HasSlotAITag(EGlyphType SlotType, const FGameplayTag& Tag) const;
	void FaceDirection(const FVector& Direction, float DeltaSeconds);

	//几何体外观（引擎 BasicShapes + 灰盒 Opaque 材质；不依赖骨骼网格）
	void ApplyBossGeometryAppearance();
	void UpdateBossTintVisuals(const FLinearColor& Color);

	//基础生命初始化（MaxHealth <= 0 时才应用一次 GE_Init；BP 已初始化则跳过）
	void ApplyInitialAttributes();

	//---- 敌人开发：Boss 特异化内部 ----
	enum class EBossAction : uint8
	{
		None,
		GlyphWindup,   //刻印能力蓄势（红色环）
		SweepWindup,   //基础攻击·横扫前摇（红色扇形，朝向锁定）
		SlamWindup     //基础攻击·震地前摇（红色环）
	};

	void StartGlyphAction(UWorld* World, EGlyphType SlotType, double Now);
	void StartPendingAction(EBossAction Action, double EndTime);
	void TickPendingAction(UWorld* World, AC_PlayerCharacter* Target, const FVector& Direction, float Distance, double Now);
	int32 ChooseAvoidSign(UWorld* World, const FVector& Tangent, const AActor* Target) const;
	void ResetProgressWindow();

	float GetSizeScaleValue(const TArray<float>& Scales, float Default = 1.f) const;
	float GetBossMoveSpeed() const;
	float GetBossRangeScale() const;
	float GetBossDamageScale() const;
	float GetBossCooldownScale() const;

	bool bBehaviorTreeStopped = false;
	bool bAIMoveSlotTried = false;
	double AIThinkTimer = 0.0;
	double AICastBusyUntil = 0.0;
	double AILastDamagedTime = -100.0;

	//基础攻击 / 蓄势状态
	EBossAction PendingAction = EBossAction::None;
	EGlyphType PendingSlot = EGlyphType::None;
	double PendingActionEndTime = 0.0;
	FVector PendingSweepDirection = FVector::ForwardVector;
	double BasicSweepReadyTime = 0.0;
	double BasicSlamReadyTime = 0.0;
	FLinearColor BossAccentColor = FLinearColor(0.82f, 0.82f, 0.88f, 1.f);

	//走位（环绕）与避障状态
	int32 StrafeSign = 1;
	double StrafeFlipTime = 0.0;
	int32 AvoidSign = 1;
	double AvoidUntilTime = 0.0;
	double ProgressTimer = 0.0;
	FVector LastProgressLocation = FVector::ZeroVector;
	bool bHadMoveCommand = false;

	//几何体外观部件（默认隐藏；BeginPlay 搭建）
	UPROPERTY(VisibleAnywhere, Category = "C|Enemy|Visual")
	TObjectPtr<UStaticMeshComponent> BossBodyMesh;

	UPROPERTY(VisibleAnywhere, Category = "C|Enemy|Visual")
	TObjectPtr<UStaticMeshComponent> BossCoreMesh;

	UPROPERTY(VisibleAnywhere, Category = "C|Enemy|Visual")
	TObjectPtr<UStaticMeshComponent> BossCrownMesh;

	UPROPERTY(VisibleAnywhere, Category = "C|Enemy|Visual")
	TObjectPtr<UStaticMeshComponent> BossCrownMeshLeft;

	UPROPERTY(VisibleAnywhere, Category = "C|Enemy|Visual")
	TObjectPtr<UStaticMeshComponent> BossCrownMeshRight;

	//敌人开发：头顶血条（纯 C++ 控件树，屏幕空间）
	UPROPERTY(VisibleAnywhere, Category = "C|Enemy|Visual")
	TObjectPtr<UWidgetComponent> HealthWidgetComponent;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> BossBodyMID;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> BossCoreMID;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> BossCrownMID;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> BossCrownLeftMID;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> BossCrownRightMID;

	//脚下主导色环（GreyVfx::SpawnHalo；跟随本体，本体失效自动销毁）
	UPROPERTY()
	TObjectPtr<AC_GreyFxActor> BossGroundRing;

	/*
	 从权重池中一次性抽取 N 个不同的刻印（无放回）
	 GlyphPool        权重池
	 Count            需要抽取的数量
	 bAllowFallback   如果池子不够大，是否允许返回部分结果（false则返回空数组）
	 return           抽取到的刻印类数组
	 */
	static TArray<TSubclassOf<UC_GlyphBase>> GetMultipleRandomWeightedGlyphs(TMap<TSubclassOf<UC_GlyphBase>, float> Pool, int32 Count, bool bAllowFallback = true);

	//D3：Heal 门槛日志节流
	double LastHealGateLogTime = -2.0;
};
