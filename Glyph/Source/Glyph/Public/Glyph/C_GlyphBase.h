// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "GameplayTagContainer.h"
#include "C_GlyphBase.generated.h"

class UGameplayAbility;
class UAbilityTask;
class UAbilityTask_WaitGameplayEvent;
class UAbilityTask_PlayMontageAndWait;
class UGameplayEffect;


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

	//效果持续时间影响倍率 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Charge")
	float EffectTimeRate = 1.f;

	//位移系数影响倍率 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glyph|Charge")
	float MoveFactorRate = 1.f;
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

	// 本位标签 - 用于AI决策和行为树
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Glyph|Config|Tags")
	FGameplayTagContainer BaseTags;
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
	AActor* HitActor;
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

	UPROPERTY(BlueprintReadOnly, Category = "C|Ability")
	TWeakObjectPtr<UGameplayAbility>OwningAbility;

	//Glyph Configuration
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Glyph|Attack")
	FGlyphConfigurationContext AttackConfiguration;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Glyph|Skill")
	FGlyphConfigurationContext SkillConfiguration;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Glyph|Move")
	FGlyphConfigurationContext MoveConfiguration;

	UPROPERTY(BlueprintReadOnly, Category = "C|Glyph")
	FGlyphConfigurationContext RunningConfiguration;

	//Tool Function
	UFUNCTION(BlueprintCallable, Category = "C|Tool|Tasks")
	UAbilityTask_WaitGameplayEvent* CreateWaitGameplayEventTask(FGameplayTag EventTag, AActor* OptionalExternalTarget = nullptr, bool OnlyTriggerOnce = false, bool OnlyMatchExact = true);

	UFUNCTION(BlueprintCallable, Category = "C|Tool|Tasks")
	UAbilityTask_PlayMontageAndWait* CreatePlayMontageAndWaitTask(FName TaskInstanceName, UAnimMontage* MontageToPlay, float Rate = 1.f, FName StartSection = NAME_None, bool bStopWhenAbilityEnds = true, float AnimRootMotionTranslationScale = 1.f, float StartTimeSeconds = 0.f, bool bAllowInterruptAfterBlendOut = false);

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

	UFUNCTION(BlueprintCallable, Category = "C|Tool|Effect")
	void ApplyEffectToTarget(AActor* Target, TSubclassOf<UGameplayEffect> Effect, float Duration = 0.f,float Level = 1.f);

	//Glyph Ability
	UFUNCTION(BlueprintNativeEvent, Category = "C|Glyph|Variant")
	FGlyphConfigurationContext PreProcessContext(EGlyphType BaseGlyphType, FGlyphConfigurationContext Context);

	UFUNCTION(BlueprintImplementableEvent, Category = "C|Glyph")
	void PreActivate();

	void ActivateGlyph();

	UFUNCTION(BlueprintImplementableEvent, Category = "C|Glyph|Base")
	void AttackBase();

	UFUNCTION(BlueprintImplementableEvent, Category = "C|Glyph|Base")
	void SkillBase();

	UFUNCTION(BlueprintImplementableEvent, Category = "C|Glyph|Base")
	void MoveBase();

	FBaseEventReceived OnBaseEvent;

	UFUNCTION(BlueprintCallable, Category = "C|Glyph|Base")
	void BaseEvent(EBaseEventType EventType, const FGlyphEventContext& Context);

	UFUNCTION(BlueprintImplementableEvent, Category = "C|Glyph|Variant")
	void BaseEventReceived(EBaseEventType EventType, const FGlyphEventContext& Context);

	UFUNCTION(BlueprintCallable, Category = "C|Glyph")
	void TryEndAbility();

	UFUNCTION(BlueprintImplementableEvent, Category = "C|Glyph")
	void ApplyCooldown(EGlyphType BaseGlyphType);

private:
	void InitializeActorByContext(AC_GlyphSpawnActor* Actor,const FGlyphSpawnActorContext& Context);
};

//唯一装配入口。顺序：基础配置 → 等级缩放 → 词条 → 变位预处理 → 钳制（蓄力结算在运行时另接）。
GLYPH_API FGlyphConfigurationContext BuildRunningContext(
	const UC_GlyphBase* BaseGlyph,
	const UC_GlyphBase* VariantGlyph,
	EGlyphType SlotType,
	int32 Level,
	const TArray<FGlyphAffix>& Affixes);

//D2-1：§1.2 最终钳制；装配末尾与蓄力结算后调用
GLYPH_API void ClampConfigurationContext(FGlyphConfigurationContext& Context);
