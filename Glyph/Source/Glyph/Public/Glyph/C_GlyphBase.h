// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include <initializer_list>
#include "UObject/NoExportTypes.h"
#include "GameplayTagContainer.h"
#include "Character/C_BaseCharacter.h"
#include "C_GlyphBase.generated.h"

class UGameplayAbility;
class UAbilityTask;
class UAbilityTask_WaitGameplayEvent;
class UAbilityTask_PlayMontageAndWait;
class UGameplayEffect;
class AC_BaseCharacter;


UENUM(BlueprintType)
enum class EGlyphAttribute : uint8
{
	None,
	Fire,
	Water,
	Wind,
	Soil
};

UENUM(BlueprintType)
enum class EGlyphType : uint8
{
	None,
	AttackBase,
	AttackVariant,
	SkillBase,
	SkillVariant,
	MoveBase,
	MoveVariant
};

//击杀归因：造成击杀的刻印 + 伤害元素属性 + 放置槽（槽位+位格）
//信息素记录与 Boss 生成（元素抗性 / 各放置槽刻印权重）使用
struct GLYPH_API FGlyphKillSource
{
	UClass* GlyphClass = nullptr;
	FName GlyphID;
	EGlyphAttribute Attribute = EGlyphAttribute::None;
	EGlyphType PlacementSlot = EGlyphType::None; // AttackBase..MoveVariant；None = 未归因
};

UENUM(BlueprintType)
enum class EBaseEventType : uint8
{
	OnCast,
	OnSpawn,
	OnTravel,
	OnHit,
	OnFinish
};

UENUM(BlueprintType)
enum class EGlyphSpawnActorType : uint8
{
	None,
	RapidFire,
	Scatter,
	Orbit
};

UENUM(BlueprintType)
enum class EGlyphAffixType : uint8
{
	Damage,
	CooldownReduction,
	CollisionSize,
	SpawnActorDamage,
	EffectTime,
	MoveFactor
};

USTRUCT(BlueprintType)
struct FGlyphAffix
{
	GENERATED_BODY()

	//词条类型
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Affix")
	EGlyphAffixType AffixType = EGlyphAffixType::Damage;

	//词条数值（小数表示百分比，0.1 = +10%）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Affix")
	float Value = 0.f;

	//词条档位
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Affix")
	int32 Tier = 1;
};

USTRUCT(BlueprintType)
struct FGlyphSpawnActorContext
{
	GENERATED_BODY()

	//基础伤害 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|SpawnActor")
	float Damage = 0.f;

	//伤害属性 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|SpawnActor")
	EGlyphAttribute DamageAttribute = EGlyphAttribute::None;

	//尺寸
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|SpawnActor")
	FVector Size = FVector(1.f, 1.f, 1.f);

	//前方偏移 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|SpawnActor")
	float ForwardOffset = 0.f;

	//上方偏移 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|SpawnActor")
	float ElevationOffset = 0.f;

	//是否重写旋转 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|SpawnActor")
	bool bOverrideRotation = false;

	//旋转（当 bOverrideRotation 为 true 时使用） 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|SpawnActor")
	FQuat Rotation = FQuat::Identity;

	//发射速度 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|SpawnActor")
	float FireSpeed = 0.f;

	//是否可穿透 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|SpawnActor")
	bool bCanPenetrate = false;

	//是否重写原点 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|SpawnActor")
	bool bOverrideOrigin = false;

	//原点（当 bOverrideOrigin 为 true 时使用） 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|SpawnActor")
	FVector Origin = FVector::ZeroVector;

	//生成物类型 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|SpawnActor")
	EGlyphSpawnActorType SpawnType = EGlyphSpawnActorType::None;

	//生成数量（散射/环绕时有效）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|SpawnActor")
	int32 Number = 1;

	//连射时长（连射时有效）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|SpawnActor")
	float ContinuousTime = 0.f;

	//散射角度（散射时有效，单位：度
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|SpawnActor")
	float ScatteringAngle = 0.f;

	//环绕距离（环绕时有效）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|SpawnActor")
	float OrbitDistance = 100.f;

	//环绕速度（环绕时有效，单位：度）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|SpawnActor")
	float OrbitAngleSpeed = 0.f;

	//射程 / 飞行距离
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|SpawnActor")
	float Range = 0.f;

	//命中击退距离
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|SpawnActor")
	float KnockbackDistance = 0.f;
};

USTRUCT(BlueprintType)
struct FGlyphChargeContext
{
	GENERATED_BODY()

	//蓄力时间（秒）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Charge")
	float ChargeTime = 0.f;

	//蓄力蒙太奇 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Charge")
	UAnimMontage* ChargeMontage = nullptr;

	//伤害影响倍率 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Charge")
	float DamageRate = 1.f;

	//碰撞尺寸影响倍率 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Charge")
	float CollisionSizeRate = 1.f;

	//生成物伤害影响倍率 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Charge")
	float SpawnActorDamageRate = 1.f;

	//生成物尺寸影响倍率 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Charge")
	float SpawnActorSizeRate = 1.f;

	//生成物速度影响倍率
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Charge")
	float SpawnActorSpeedRate = 1.f;

	//生成物射程影响倍率（沉砾蓄力：影响箭矢射程）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Charge")
	float SpawnActorRangeRate = 1.f;

	//效果持续时间影响倍率
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Charge")
	float EffectTimeRate = 1.f;

	//位移系数影响倍率
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Charge")
	float MoveFactorRate = 1.f;

	//该段蓄满时叠加到 SpawnActorContext.KnockbackDistance（部分蓄力不叠加）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Charge")
	float KnockbackDistance = 0.f;
};

USTRUCT(BlueprintType)
struct FGlyphConfigurationContext
{
	GENERATED_BODY()

	//基础冷却
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Config")
	float Cooldown = 0.f;

	//基础伤害
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Config")
	float Damage = 0.f;

	//伤害属性 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Config")
	EGlyphAttribute DamageAttribute = EGlyphAttribute::None;

	//碰撞尺寸 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Config")
	FVector CollisionSize = FVector::ZeroVector;

	//碰撞前方偏移 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Config")
	float HitBoxForwardOffset = 0.f;

	//碰撞上方偏移 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Config")
	float HitBoxElevationOffset = 0.f;

	//动作速率倍率 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Config")
	float MontageRate = 1.f;

	//生成物上下文 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Config")
	FGlyphSpawnActorContext SpawnActorContext;

	//蓄力上下文数组（支持多段蓄力） 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Config")
	TArray<FGlyphChargeContext> ChargeContexts;

	//效果持续时间 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Config")
	float EffectTime = 0.f;

	//位移系数
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Config")
	float MoveFactor = 0.f;

	//移速倍率（执行期间作用于角色 MaxWalkSpeed）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Config")
	float MoveSpeedRate = 1.f;

	//额外减伤比例 0~1
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Config")
	float DamageReductionBonus = 0.f;

	//无视抗性概率 0~1
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Config")
	float IgnoreResistanceChance = 0.f;

	//攻击 / 投射物穿透障碍
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Config")
	bool bIgnoreObstacle = false;

	// 本位标签 - 用于AI决策和行为树
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Glyph|Config|Tags")
	FGameplayTagContainer BaseTags;
};

// 数据化时间轴事件：时刻 + 事件名；做什么由各刻印 C++ HandleTimelineEvent 决定
USTRUCT(BlueprintType)
struct FGlyphTimelineEvent
{
	GENERATED_BODY()

	//相对激活起点的秒；<= 0 在启动时同步触发
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Timeline")
	float Time = 0.f;

	//通知名（子类解释，如 "Hit" / "Stage" / "Spawn" / "LoopTick"）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Timeline")
	FName EventName;

	//> 0 时按周期重复触发
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Timeline")
	float Interval = 0.f;

	//重复次数（仅 Interval > 0 时有效）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Timeline")
	int32 Count = 1;
};

USTRUCT(BlueprintType)
struct FGlyphTimeline
{
	GENERATED_BODY()

	//总时长；到时自动 EndAction；Duration <= 0 且无事件 = 空时间轴
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Timeline")
	float Duration = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Timeline")
	TArray<FGlyphTimelineEvent> Events;
};

USTRUCT(BlueprintType)
struct FGlyphLevelConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Config")
	FGlyphConfigurationContext Attack;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Config")
	FGlyphConfigurationContext Skill;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Config")
	FGlyphConfigurationContext Move;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Timeline")
	FGlyphTimeline AttackTimeline;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Timeline")
	FGlyphTimeline SkillTimeline;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Timeline")
	FGlyphTimeline MoveTimeline;

	//连段窗口数组（§3.4.1）：索引 i = 第 i+1 段就绪后，可再次输入释放第 i+2 段的窗口时长（秒）；空 = 非连段
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Combo")
	TArray<float> AttackComboWindows;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Combo")
	TArray<float> SkillComboWindows;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Combo")
	TArray<float> MoveComboWindows;
};

//时间轴运行时触发点（Interval > 0 的事件展开为 Time + i * Interval）
struct FGlyphTimelineOccurrence
{
	float Time = 0.f;
	FGlyphTimelineEvent Event;
};

class AC_GlyphProjectile;
class AC_GlyphField;
class AC_GlyphDust;
class AC_GlyphSummonActor;
class AC_GreyFxActor;
struct FGlyphProjectileParams;
struct FGlyphFieldParams;
struct FGlyphDustParams;
struct FGlyphSummonParams;

//位移模式（§4.3）
UENUM(BlueprintType)
enum class EGlyphMoveMode : uint8
{
	Sweep,   //带碰撞扫掠（被阻挡提前停止）
	Ghost,   //穿障碍与敌人（无扫掠）
	Blink    //瞬移（立即到达）
};

//位移请求（纯 C++ 结构）
struct FGlyphMoveRequest
{
	FVector Direction = FVector::ForwardVector;
	float Distance = 0.f;
	float Duration = 0.5f;
	EGlyphMoveMode Mode = EGlyphMoveMode::Sweep;
	bool bEmitTravelEvents = false;      //兼容保留：OnTravel 现始终广播，见 MoveOwner
	float ArcHeight = 0.f;               //> 0 时位移带 Z 轴抛物线（腾跃）
	TFunction<void()> OnFinished;
};

//位移运行时状态（MoveOwner）
struct FGlyphActiveMove
{
	bool bActive = false;
	FVector Direction = FVector::ForwardVector;
	float Distance = 0.f;
	float Duration = 0.f;
	float Elapsed = 0.f;
	float Moved = 0.f;
	bool bGhost = false;
	bool bEmitTravel = false;
	float TravelAccumulated = 0.f;
	bool bArc = false;
	float ArcHeight = 0.f;
	float BaseZ = 0.f;
	double LastTickTime = 0.0;
	TFunction<void()> OnFinished;
	FTimerHandle TimerHandle;
};

USTRUCT(BlueprintType)
struct FGlyphEventContext
{
	GENERATED_BODY()

	//本位刻印引用（用于获取刻印信息及使用刻印函数） 
	UPROPERTY(BlueprintReadWrite, Category = "Glyph|Event")
	UC_GlyphBase* BaseGlyph = nullptr;

	//事件发生位置 
	UPROPERTY(BlueprintReadWrite, Category = "Glyph|Event")
	FVector EventLocation = FVector::ZeroVector;

	//事件发生朝向 
	UPROPERTY(BlueprintReadWrite, Category = "Glyph|Event")
	FVector EventToward = FVector::ZeroVector;

	//碰撞目标
	UPROPERTY(BlueprintReadWrite, Category = "Glyph|Event")
	AActor* HitActor = nullptr;

	//本次命中伤害量（OnHit 广播时填充；回音变位等按"本次伤害 × 比例"用）
	UPROPERTY(BlueprintReadWrite, Category = "Glyph|Event")
	float EventMagnitude = 0.f;
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FBaseEventReceived, EBaseEventType, const FGlyphEventContext&);

/**
 * 
 */
UCLASS(Blueprintable, BlueprintType)
class GLYPH_API UC_GlyphBase : public UObject
{
	GENERATED_BODY()
	
public:

	//Glyph Information
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly,Category = "C|Glyph")
	FName GlyphName = FName("Base");

	//稳定标识：存档/图鉴/唯一性使用；发布后不改名
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Glyph")
	FName GlyphID;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Glyph")
	EGlyphAttribute GlyphAttribute = EGlyphAttribute::None;

	//等级上限
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Glyph")
	int32 MaxLevel = 3;

	//当前等级（实例状态）
	UPROPERTY(BlueprintReadOnly, Category = "C|Glyph")
	int32 CurrentLevel = 1;

	//词条（实例状态，Demo 每枚 1 条）
	UPROPERTY(BlueprintReadOnly, Category = "C|Glyph")
	TArray<FGlyphAffix> Affixes;

	UPROPERTY(BlueprintReadOnly, Category = "C|Glyph")
	EGlyphType GlyphType = EGlyphType::None;

	//GlyphID 为空时回退 GlyphName（仅作迁移期兜底）
	UFUNCTION(BlueprintPure, Category = "C|Glyph")
	FName GetGlyphID() const;

	//显示名：普通刻印查内置中文名表（回退 GlyphID）；融合刻印 = 主源显示名 + "+" + 副源显示名
	UFUNCTION(BlueprintPure, Category = "C|Glyph")
	FString GetDisplayName() const;

	UPROPERTY(BlueprintReadOnly, Category = "C|Ability")
	TWeakObjectPtr<UGameplayAbility>OwningAbility;

	//Glyph Configuration
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Glyph|Attack")
	FGlyphConfigurationContext AttackConfiguration;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Glyph|Skill")
	FGlyphConfigurationContext SkillConfiguration;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Glyph|Move")
	FGlyphConfigurationContext MoveConfiguration;

	//三级配置表（索引 0/1/2 = 1/2/3 级）；有表时 BuildRunningContext 直取本级，不乘等级倍率
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Glyph")
	TArray<FGlyphLevelConfig> LevelConfigurations;

	UPROPERTY(BlueprintReadOnly, Category = "C|Glyph")
	FGlyphConfigurationContext RunningConfiguration;

	//敌人开发：给三档配置写入 AI 行为标签（GDD 七标签：Melee/Ranged/AOE/Dash/Escape/Heal/Summon；三档各一组，空数组 = 不写）
	void ApplyAITags(const TArray<FName>& AttackTags, const TArray<FName>& SkillTags, const TArray<FName>& MoveTags);

	//受击是否中断当前执行（默认 false；岩片盾反/格挡依赖受击且免伤判定，不能被打断）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Glyph")
	bool bInterruptOnDamaged = false;

	//冷却 GE 默认类（构造中默认加载 GE_AttackCD / GE_SkillCD / GE_MoveCD，可被 BP 覆盖）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Glyph|Cooldown")
	TSubclassOf<UGameplayEffect> AttackCooldownEffect;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Glyph|Cooldown")
	TSubclassOf<UGameplayEffect> SkillCooldownEffect;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Glyph|Cooldown")
	TSubclassOf<UGameplayEffect> MoveCooldownEffect;

	//默认伤害 GE（GE_Damage），可被 BP 覆盖
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Glyph|Effect")
	TSubclassOf<UGameplayEffect> DefaultDamageEffect;

	//Tool Function
	UFUNCTION(BlueprintCallable, Category = "C|Tool|Tasks")
	UAbilityTask_WaitGameplayEvent* CreateWaitGameplayEventTask(FGameplayTag EventTag, AActor* OptionalExternalTarget = nullptr, bool OnlyTriggerOnce = false, bool OnlyMatchExact = true);

	UFUNCTION(BlueprintCallable, Category = "C|Tool|Tasks")
	UAbilityTask_PlayMontageAndWait* CreatePlayMontageAndWaitTask(FName TaskInstanceName, UAnimMontage* MontageToPlay, float Rate = 1.f, FName StartSection = NAME_None, bool bStopWhenAbilityEnds = true, float AnimRootMotionTranslationScale = 1.f, float StartTimeSeconds = 0.f, bool bAllowInterruptAfterBlendOut = false, bool bAutoEndAbility = true);

	UFUNCTION(BlueprintCallable, Category = "C|Tool|Spawn")
	TArray<AActor*> SpawnActor(TSubclassOf<AC_GlyphSpawnActor> ActorClass,const FGlyphSpawnActorContext& GlyphSpawnActorContext);

	UFUNCTION(BlueprintCallable, Category = "C|Tool|Collision")
	TArray<AActor*> SphereCollisionOverlapCheck(AActor* AvatarActor, float HitBoxRadius, float HitBoxForwardOffset = 0.f, float HitBoxElevationOffset = 0.f, bool bDrawDebugs = false);

	UFUNCTION(BlueprintCallable, Category = "C|Tool|Collision")
	TArray<AActor*> BoxCollisionOverlapCheck(AActor* AvatarActor, FVector BoxSize, float HitBoxForwardOffset = 0.f, float HitBoxElevationOffset = 0.f, bool bDrawDebugs = false);

	UFUNCTION(BlueprintCallable, Category = "C|Tool|Collision")
	TArray<AActor*> LineCollisionHitCheck(AActor* AvatarActor, float Length, float HitBoxForwardOffset = 0.f, float HitBoxElevationOffset = 0.f, bool bDrawDebugs = false);

	UFUNCTION(BlueprintCallable, Category = "C|Tool|Damage")
	float ApplyDamageToTarget(AActor* Target, float Damage,EGlyphAttribute Attribute,TSubclassOf<UGameplayEffect> DamageEffect, UObject* OptionalParticleSystem = nullptr);

	//近战吸血：本次执行配置的 BaseTags 含 Tags.AI.Melee（近战攻击）时，玩家方按实际伤害的此比例回复生命
	static constexpr float MeleeLifestealRatio = 0.15f;

	//当前执行是否近战（按 RunningConfiguration.BaseTags 的 Tags.AI.Melee 判定）
	UFUNCTION(BlueprintPure, Category = "C|Glyph")
	bool IsMeleeExecution() const;

	//隐身突袭标记（露珠 L3）：破隐的那次施放在本刻印上记录，首次伤害 ×1.5 后清除；下次激活本刻印时重置
	void SetStealthAmbushPending(bool bPending) { bStealthAmbushPending = bPending; }

	UFUNCTION(BlueprintPure, Category = "C|Glyph")
	bool IsStealthAmbushPending() const { return bStealthAmbushPending; }

	UFUNCTION(BlueprintCallable, Category = "C|Tool|Effect")
	void ApplyEffectToTarget(AActor* Target, TSubclassOf<UGameplayEffect> Effect, float Duration = 0.f,float Level = 1.f);

	//---- 12 枚：索敌与检测（§4.4）----
	bool IsHostileActor(const AActor* Other) const;
	TArray<AActor*> FindHostilesInSphere(const FVector& Center, float Radius) const;
	TArray<AActor*> FindHostilesInCone(const FVector& Origin, const FVector& Forward, float Range, float AngleDeg) const;
	AActor* FindNearestHostile(const FVector& Origin, float MaxRange, const TArray<AActor*>& Exclude = TArray<AActor*>()) const;
	TArray<AActor*> FindHostilesInRange(const FVector& Origin, float MaxRange) const;
	TArray<AActor*> DistributeTargets(const TArray<AActor*>& Candidates, int32 Count) const;

	//带阵营 / 穿透开关的新检测（旧签名 UFUNCTION 保留给旧 BP；bIncludeDust 在 P1 随 AC_GlyphDust 接入）
	TArray<AActor*> SphereCollisionOverlapCheckEx(AActor* AvatarActor, float HitBoxRadius, float HitBoxForwardOffset = 0.f, float HitBoxElevationOffset = 0.f, bool bDrawDebugs = false, bool bHostileOnly = false, bool bIgnoreObstacle = false, bool bIncludeDust = false);
	TArray<AActor*> BoxCollisionOverlapCheckEx(AActor* AvatarActor, FVector BoxSize, float HitBoxForwardOffset = 0.f, float HitBoxElevationOffset = 0.f, bool bDrawDebugs = false, bool bHostileOnly = false, bool bIgnoreObstacle = false, bool bIncludeDust = false);
	TArray<AActor*> LineCollisionHitCheckEx(AActor* AvatarActor, float Length, float HitBoxForwardOffset = 0.f, float HitBoxElevationOffset = 0.f, bool bDrawDebugs = false, bool bHostileOnly = false, bool bIgnoreObstacle = false, bool bIncludeDust = false);

	//---- 12 枚：伤害 / 治疗 / 护盾 / 状态（§4.5）----
	UFUNCTION(BlueprintCallable, Category = "C|Tool|Damage")
	int32 ApplyDamageToTargets(const TArray<AActor*>& Targets, float Damage, EGlyphAttribute Attribute, TSubclassOf<UGameplayEffect> DamageEffect);

	UFUNCTION(BlueprintCallable, Category = "C|Tool|Damage")
	int32 ApplyAreaDamage(const FVector& Center, float Radius, float Damage, EGlyphAttribute Attribute, TSubclassOf<UGameplayEffect> DamageEffect);

	UFUNCTION(BlueprintCallable, Category = "C|Tool|Effect")
	void ApplyStackedEffect(AActor* Target, TSubclassOf<UGameplayEffect> Effect, int32 Stacks, float Duration, float Magnitude = -1.f);

	UFUNCTION(BlueprintCallable, Category = "C|Tool|Effect")
	float HealTarget(AActor* Target, float Amount);

	UFUNCTION(BlueprintCallable, Category = "C|Tool|Status")
	void GrantShield(AActor* Target, float Amount, float Duration, float Cap = 0.f);

	UFUNCTION(BlueprintCallable, Category = "C|Tool|Status")
	void ApplySlow(AActor* Target, float Percent, float Duration);

	UFUNCTION(BlueprintCallable, Category = "C|Tool|Status")
	void ApplyRoot(AActor* Target, float Duration);

	UFUNCTION(BlueprintCallable, Category = "C|Tool|Status")
	void ApplyWet(AActor* Target, float VulnerablePercent, float Duration);

	UFUNCTION(BlueprintCallable, Category = "C|Tool|Status")
	void ApplyBlind(AActor* Target, float Duration);

	UFUNCTION(BlueprintCallable, Category = "C|Tool|Status")
	void ApplyTaunt(AActor* Enemy, AActor* TauntActor, float Duration);

	UFUNCTION(BlueprintCallable, Category = "C|Tool|Status")
	void ApplyInvisible(AActor* Owner, float Duration);

	UFUNCTION(BlueprintCallable, Category = "C|Tool|Status")
	void BreakInvisible(AActor* Owner);

	UFUNCTION(BlueprintCallable, Category = "C|Tool|Status")
	void ApplyDamageImmune(AActor* Target, float Duration);

	UFUNCTION(BlueprintCallable, Category = "C|Tool|Status")
	void ApplyGuard(AActor* Target, float ReductionPercent, float Duration);

	UFUNCTION(BlueprintCallable, Category = "C|Tool|Status")
	void CleanseDebuffs(AActor* Target, float ImmunityDuration);

	//受击回调（自动随执行结束解绑）
	FGlyphDamageWatchHandle BindOwnerDamaged(TFunction<void(float RawDamage, float FinalDamage)> Callback);
	void UnbindOwnerDamaged(FGlyphDamageWatchHandle Handle);

	//---- 12 枚：生成物（§4.6）----
	//生成物外观 BP 子类（留空时使用 C++ 基类默认外观）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Glyph|SpawnClass")
	TSubclassOf<AC_GlyphProjectile> ProjectileClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Glyph|SpawnClass")
	TSubclassOf<AC_GlyphField> FieldClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Glyph|SpawnClass")
	TSubclassOf<AC_GlyphDust> DustClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Glyph|SpawnClass")
	TSubclassOf<AC_GlyphSummonActor> SummonClass;

	AC_GlyphProjectile* SpawnProjectile(const FGlyphProjectileParams& Params);
	TArray<AC_GlyphProjectile*> FireProjectileVolley(const FGlyphProjectileParams& BaseParams, const TArray<FVector>& Directions, float PerShotInterval = 0.f);
	AC_GlyphField* SpawnField(const FGlyphFieldParams& Params);
	AC_GlyphDust* SpawnDust(const FGlyphDustParams& Params);
	AC_GlyphSummonActor* SpawnSummon(const FGlyphSummonParams& Params);

	//---- 12 枚：移动与位移（§4.3）----
	void MoveOwner(const FGlyphMoveRequest& Request);
	void StopMove();
	void TeleportOwner(const FVector& Location);
	void ApplyKnockback(AActor* Target, const FVector& Direction, float Distance, float Duration = 0.25f, float LaunchZ = 0.f);
	void ApplyPullStep(AActor* Target, const FVector& Center, float StrengthPerSecond, float DeltaTime);
	void SetMoveSpeedRate(float Rate, float Duration);

	//Glyph Ability
	UC_GlyphBase();

	UFUNCTION(BlueprintNativeEvent, Category = "C|Glyph|Variant")
	FGlyphConfigurationContext PreProcessContext(EGlyphType BaseGlyphType, FGlyphConfigurationContext Context);

	UFUNCTION(BlueprintNativeEvent, Category = "C|Glyph")
	void PreActivate();

	//12 枚：虚函数，子类可重写做激活前重置 / 记录（重写时先重置再调 Super，或按需）
	virtual void ActivateGlyph();

	UFUNCTION(BlueprintNativeEvent, Category = "C|Glyph|Base")
	void AttackBase();

	UFUNCTION(BlueprintNativeEvent, Category = "C|Glyph|Base")
	void SkillBase();

	UFUNCTION(BlueprintNativeEvent, Category = "C|Glyph|Base")
	void MoveBase();

	FBaseEventReceived OnBaseEvent;

	UFUNCTION(BlueprintCallable, Category = "C|Glyph|Base")
	void BaseEvent(EBaseEventType EventType, const FGlyphEventContext& Context);

	UFUNCTION(BlueprintNativeEvent, Category = "C|Glyph|Variant")
	void BaseEventReceived(EBaseEventType EventType, const FGlyphEventContext& Context);

	UFUNCTION(BlueprintCallable, Category = "C|Glyph")
	void TryEndAbility();

	UFUNCTION(BlueprintNativeEvent, Category = "C|Glyph")
	void ApplyCooldown(EGlyphType BaseGlyphType);

	//---- 12 枚框架（§3.1 / §3.4 / §3.5 / §4.2）----

	//施法者与位置（激活时缓存 Avatar，能力结束后生成物命中回调仍可用）
	AActor* GetAvatar() const;
	AC_BaseCharacter* GetOwnerCharacter() const;

	UFUNCTION(BlueprintPure, Category = "C|Glyph")
	FVector GetOwnerLocation() const;

	UFUNCTION(BlueprintPure, Category = "C|Glyph")
	FVector GetOwnerForward() const;

	//执行令牌一致且 OwningAbility 有效且 active
	bool IsExecutionValid() const;

	//填位置 / 朝向并广播 OnCast
	UFUNCTION(BlueprintCallable, Category = "C|Glyph|Timeline")
	void BroadcastCastEvent();

	//数据化时间轴（§3.5）：事件 = 时刻 + 事件名，做什么由 C++ HandleTimelineEvent 决定
	UFUNCTION(BlueprintCallable, Category = "C|Glyph|Timeline")
	void StartTimeline(const FGlyphTimeline& Timeline);

	UFUNCTION(BlueprintCallable, Category = "C|Glyph|Timeline")
	void StopTimeline();

	//时间轴事件处理（纯 C++ 虚函数，子类重写）
	virtual void HandleTimelineEvent(const FGlyphTimelineEvent& Event);

	//表现钩子（刀光 / 音效），不承载逻辑
	//灰盒美术（§8.1 D8）：StartTimeline 自动发 "Begin"、CleanupExecution 自动发 "End"；时间轴内名为 Begin 的事件不重复通知
	//灰盒美术（C++ 实现）：默认实现路由到 GreyVfx::HandleGlyphVisualEvent（Glyph/VFX/GreyVfx.h）；BP 子类仍可覆盖
	UFUNCTION(BlueprintNativeEvent, Category = "C|Glyph|Timeline")
	void OnTimelineNotify(FName EventName);

	//灰盒美术（§8.1）：命中回执；ApplyDamageToTarget 命中角色后调用，粉尘分支不调用
	//灰盒美术（C++ 实现）：默认实现在 HitLocation 播 C++ HitSpark；BP 子类仍可覆盖
	UFUNCTION(BlueprintNativeEvent, Category = "C|Glyph|Timeline")
	void OnDamageDealtNotify(AActor* Target, FVector HitLocation, float Damage);

	//灰盒美术（C++ 实现）：当前执行中的 Halo / 临时盾罩（Begin 生成、End 销毁；见 Glyph/VFX/GreyVfx.h）
	UPROPERTY(Transient)
	TObjectPtr<AC_GreyFxActor> GreyVfxHalo;

	UPROPERTY(Transient)
	TObjectPtr<AC_GreyFxActor> GreyVfxShield;

	UFUNCTION(BlueprintCallable, Category = "C|Glyph")
	void EndAction();

	UFUNCTION(BlueprintCallable, Category = "C|Glyph")
	void EndActionAfter(float Delay);

	//打断结束（bWasCancelled=true，与自然结束同一清理路径）
	UFUNCTION(BlueprintCallable, Category = "C|Glyph")
	void InterruptExecution();

	//底层计时工具（执行结束自动清理）
	FTimerHandle ScheduleDelayed(float Delay, TFunction<void()> Callback);
	FTimerHandle ScheduleRepeating(float Interval, float Duration, TFunction<void()> Callback, bool bImmediate = false);

	//执行钩子（子类重写）
	virtual void OnSlotInputPressed(EGlyphType SlotType) {}
	virtual void OnSlotInputReleased(EGlyphType SlotType) {}
	virtual void OnExecutionEnded() {}

	UFUNCTION(BlueprintPure, Category = "C|Glyph|Input")
	bool IsSlotInputHeld(EGlyphType SlotType) const;

	UFUNCTION(BlueprintPure, Category = "C|Glyph|Input")
	float GetSlotHeldDuration(EGlyphType SlotType) const;

	//输入窗口：该槽下一次按下被截获；每槽至多一个窗口，随执行结束自动关闭
	bool OpenInputWindow(EGlyphType SlotType, float Duration, TFunction<void(int32)> OnTriggered);
	void CloseInputWindow(EGlyphType SlotType);

	//由 Inventory 在 Ability 结束时调用（自然结束 / 打断同一清理路径）
	void CleanupExecution();

	//---- 12 枚：连段（Combo，§3.4.1）----
	//第 N 段就绪时由刻印逻辑调用：按连段数组开该槽输入窗口 + 到期定时器（激活时已延迟冷却）
	UFUNCTION(BlueprintCallable, Category = "C|Glyph|Combo")
	void OpenComboWindow(int32 CompletedStageIndex);

	//连段后续段执行（子类重写；StageIndex >= 1；第 1 段走正常 ActivateGlyph 逻辑）
	virtual void ExecuteComboStage(int32 StageIndex) {}

	UFUNCTION(BlueprintPure, Category = "C|Glyph|Combo")
	bool IsInCombo() const { return ComboStageIndex >= 0; }

	UFUNCTION(BlueprintPure, Category = "C|Glyph|Combo")
	int32 GetComboStageIndex() const { return ComboStageIndex; }

	//---- 12 枚：配置驱动的判定（§0.3：CollisionSize X=长度/半径，Y=宽度，Z=高度；偏移为判定基准偏移）----
	//前方盒：覆盖前方 CollisionSize.X 长度（中心 = 偏移 + X/2）
	TArray<AActor*> HitCheckForwardBox(const FGlyphConfigurationContext& Config, bool bIncludeDust = false);
	//周身球：以自身为圆心，半径 = CollisionSize.X
	TArray<AActor*> HitCheckRadialSphere(const FGlyphConfigurationContext& Config, bool bIncludeDust = false);
	//前方线：起点在偏移处，长度 = CollisionSize.X
	TArray<AActor*> HitCheckForwardLine(const FGlyphConfigurationContext& Config, bool bIncludeDust = false);

protected:
	//12 枚：时间轴构造辅助（子类构造函数里用）
	static FGlyphTimelineEvent MakeTimelineEvent(float Time, FName EventName, float Interval = 0.f, int32 Count = 1);
	static FGlyphTimeline MakeTimeline(float Duration, std::initializer_list<FGlyphTimelineEvent> Events);

private:
	void InitializeActorByContext(AC_GlyphSpawnActor* Actor,const FGlyphSpawnActorContext& Context);

	const FGlyphTimeline* GetActiveTimeline() const;
	static bool IsTimelineEmpty(const FGlyphTimeline& Timeline);
	bool IsExecutionTokenValid(uint64 Token) const;
	void DispatchTimelineEvent(const FGlyphTimelineEvent& Event);
	void ScheduleNextTimelineStep();
	void AdvanceTimeline();

	//施法者弱引用缓存
	TWeakObjectPtr<AActor> CachedAvatar;

	//执行令牌：每次激活 / 清理自增，过期计时器回调失效
	uint64 ExecutionToken = 0;

	//隐身突袭标记（破隐攻击的首次伤害 ×1.5，见 ApplyDamageToTarget）
	bool bStealthAmbushPending = false;

	//时间轴运行时状态
	TArray<FGlyphTimelineOccurrence> TimelineOccurrences;
	int32 TimelineNextIndex = 0;
	float TimelineStartTime = 0.f;
	float ActiveTimelineDuration = 0.f;
	bool bTimelineEndsOnDuration = false;
	uint32 TimelineGeneration = 0;
	FTimerHandle TimelineTimerHandle;

	//时间轴外的一次性 / 循环计时器（执行结束清理）
	TArray<FTimerHandle> ScopedTimerHandles;

	//本刻印绑定的受击回调（执行结束自动解绑）
	TArray<FGlyphDamageWatchHandle> BoundDamageWatches;

	//位移运行时状态（MoveOwner）
	FGlyphActiveMove ActiveMove;
	static constexpr float TravelEventDistance = 100.f; //OnTravel 按距离广播间隔（cm）
	void TickMoveOwner();
	void StopMoveInternal(bool bInvokeOnFinished);

	//---- 12 枚：连段运行时（§3.4.1）----
	const TArray<float>* GetActiveComboWindows() const;
	void HandleComboStageInput(int32 CompletedStageIndex);
	void FinishCombo();

	int32 ComboStageIndex = -1;      //当前段序号（0 起）；-1 = 非连段 / 未开始
	bool bCooldownPending = false;   //连段中延迟冷却标记
	uint32 ComboGeneration = 0;      //连段代际号：使旧窗口到期定时器失效
};

//唯一装配入口。顺序：基础配置 → 等级缩放 → 词条 → 变位预处理 → 钳制（蓄力结算在运行时另接）。
//融合路由后变位来源可以有多个（如融合本位 + 槽位变位，融合变位的主/副源），按数组顺序依次预处理。
GLYPH_API FGlyphConfigurationContext BuildRunningContext(
	const UC_GlyphBase* BaseGlyph,
	const TArray<UC_GlyphBase*>& VariantGlyphs,
	EGlyphType SlotType,
	int32 Level,
	const TArray<FGlyphAffix>& Affixes);

//单变位兼容入口（内部转调多变位重载）
GLYPH_API FGlyphConfigurationContext BuildRunningContext(
	const UC_GlyphBase* BaseGlyph,
	const UC_GlyphBase* VariantGlyph,
	EGlyphType SlotType,
	int32 Level,
	const TArray<FGlyphAffix>& Affixes);

//D2-1：§1.2 最终钳制；装配末尾与蓄力结算后调用
GLYPH_API void ClampConfigurationContext(FGlyphConfigurationContext& Context);
