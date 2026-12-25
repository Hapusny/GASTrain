// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Enemy/C_EnemyBase.h"
#include "C_SmallMobCharacter.generated.h"

class AC_PlayerCharacter;
class AC_SmallMobProjectile;
class UGameplayEffect;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;
class UWidgetComponent;

//D3 / 敌人开发：小怪固定行为类型（4 种：近战追击 / 远程射手 / 冲锋蛮牛 / 自爆囊泡）
UENUM(BlueprintType)
enum class ESmallMobAttackMode : uint8
{
	Melee,
	Ranged,
	Charger,
	Bomber
};

/**
 * D1-1：小怪基类，固定能力/蒙太奇/外观，不持有刻印库容。
 * 敌人开发：固定行为在 C++ 用轻量状态机实现（Chase → Windup → 出手 / 冲锋 / 引信 → Recover / Stagger），
 * 外观用引擎 BasicShapes + 灰盒 Opaque 材质在 C++ 里搭（不依赖骨骼网格）；
 * 4 种类型的具体数值由 C++ 子类 AC_SmallMobMelee / AC_SmallMobRanged / AC_SmallMobCharger / AC_SmallMobBomber 预设（C_SmallMobTypes.h）。
 */
UCLASS()
class GLYPH_API AC_SmallMobCharacter : public AC_EnemyBase
{
	GENERATED_BODY()

public:
	AC_SmallMobCharacter();

	virtual void Tick(float DeltaSeconds) override;

	//被击杀：自爆囊泡先进入引信，引信走完爆炸后再真正死亡（保留击杀来源）
	virtual void HandleDeath(const FGlyphKillSource& KillSource) override;

	//近战 / 远程 / 冲锋 / 自爆
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob")
	ESmallMobAttackMode AttackMode = ESmallMobAttackMode::Melee;

	//近战攻击距离
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob")
	float MeleeRange = 180.f;

	//远程理想距离：过远靠近，过近后撤
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob")
	float RangedPreferredRange = 800.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob")
	float RangedMinRange = 500.f;

	//到达目标距离的容差，避免抖动
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob")
	float MoveTolerance = 60.f;

	//两次攻击（前摇开始）之间的间隔
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob")
	float AttackInterval = 1.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob")
	float AttackDamage = 8.f;

	//前摇 / 后摇时长（秒）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob")
	float WindupTime = 0.35f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob")
	float RecoverTime = 0.35f;

	//近战扑击（Melee）：前摇结束后起跳前扑——跃起 MeleePounceHeight + 前进（≤ MeleePounceDistance）；
	//扑击期间身体被橙色球（半径 MeleePounceRadius）包裹，橙色球碰到玩家即结算一次伤害
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob|Melee")
	float MeleePounceDistance = 260.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob|Melee")
	float MeleePounceHeight = 70.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob|Melee")
	float MeleePounceDuration = 0.35f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob|Melee")
	float MeleePounceRadius = 75.f;

	//冲锋（Charger）：触发距离 / 冲锋距离 / 冲锋速度 / 命中半径 / 撞停硬直
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob|Charger")
	float ChargeTriggerRange = 700.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob|Charger")
	float ChargeDistance = 800.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob|Charger")
	float ChargeSpeed = 1600.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob|Charger")
	float ChargeHitRadius = 120.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob|Charger")
	float StaggerTime = 1.5f;

	//自爆（Bomber）：触发距离 / 引信时长 / 爆炸半径 / 被击杀也引爆
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob|Bomber")
	float ExplodeTriggerRange = 150.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob|Bomber")
	float FuseTime = 0.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob|Bomber")
	float ExplodeRadius = 250.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob|Bomber")
	bool bExplodeOnKilled = true;

	//群体分离：与同伴距离小于该值时互相推开（避免叠堆）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob")
	float SeparationRadius = 110.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob")
	EGlyphAttribute AttackAttribute = EGlyphAttribute::None;

	//伤害 GE，默认加载 GE_Damage，可在 BP 覆盖
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob")
	TSubclassOf<UGameplayEffect> AttackDamageEffect;

	//基础生命初始化 GE，默认加载 GE_Init
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob")
	TSubclassOf<UGameplayEffect> InitialAttributesEffect;

	//远程投射物类；为空时远程模式不攻击并告警
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob")
	TSubclassOf<AC_SmallMobProjectile> ProjectileClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob")
	float ProjectileSpeed = 1200.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob")
	float TurnInterpSpeed = 6.f;

	//类型色：几何体外观、投射物 / 爆炸共用
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Mob|Visual")
	FLinearColor BodyColor = FLinearColor(1.f, 0.3f, 0.12f);

	//预警色：所有攻击前摇预警统一用红色（与攻击 / 类型色区分）
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "C|Mob|Visual")
	FLinearColor WarningColor = FLinearColor(1.f, 0.05f, 0.03f);

protected:
	virtual void BeginPlay() override;

private:
	//固定行为状态机
	enum class EMobState : uint8
	{
		Chase,    //追击 / 保持距离
		Windup,   //前摇（预警）
		Pounce,   //近战起跳前扑（Melee）
		Charge,   //冲锋中（Charger）
		Recover,  //后摇
		Stagger,  //硬直（冲锋撞停）
		Fuse      //自爆引信（Bomber；含被击杀后的延迟引爆）
	};

	void EnterState(EMobState NewState, float Duration = 0.f);
	void TickChase(float DeltaSeconds, AC_PlayerCharacter* Target, float Distance, const FVector& Direction);
	void TickWindup(float DeltaSeconds, AC_PlayerCharacter* Target, float Distance, const FVector& Direction);
	void TickPounce(float DeltaSeconds, AC_PlayerCharacter* Target);
	void TickCharge(float DeltaSeconds, AC_PlayerCharacter* Target);
	void TickFuse(float DeltaSeconds);
	void EnterFuse();
	void Explode();

	//群体分离推力（平面上远离附近敌人；无附近目标返回零向量）
	FVector ComputeSeparation() const;

	void FaceDirection(const FVector& Direction, float DeltaSeconds);

	AC_PlayerCharacter* FindPlayer();

	void ApplyDamageToPlayer(AC_PlayerCharacter* Target, float Damage);

	void FireProjectile(AC_PlayerCharacter* Target);

	//GE_Init 只在 MaxHealth 未初始化时应用一次
	void ApplyInitialAttributes();

	//几何体外观（按 AttackMode 用引擎 BasicShapes 搭；灰盒 Opaque 材质染色）
	void ApplyGeometryAppearance();
	//配置橙色碰撞球（半径 cm；橙色半透明球包裹身体，代表扑击 / 冲锋的攻击碰撞）
	void ConfigureAttackOrb(float Radius);
	UMaterialInstanceDynamic* ConfigureMeshPart(UStaticMeshComponent* MeshComp, const TCHAR* MeshPath, const FVector& Location,
		const FRotator& Rotation, const FVector& Scale, const FLinearColor& Color, float EmissiveBoost);

	TWeakObjectPtr<AC_PlayerCharacter> TargetPlayer;

	//状态机
	EMobState State = EMobState::Chase;
	float StateTime = 0.f;
	float StateDuration = 0.f;
	double NextAttackTime = 0.0;
	FVector PounceStartLocation = FVector::ZeroVector;
	FVector PounceDirection = FVector::ForwardVector;
	float CurrentPounceDistance = 0.f;
	bool bPounceHitPlayer = false;
	FVector LockedChargeDir = FVector::ForwardVector;
	FVector ChargeStartLocation = FVector::ZeroVector;
	bool bChargeHitPlayer = false;

	//自爆被击杀：记下来源，引信走完后用 Super::HandleDeath 结算
	//击杀归因（元素/刻印/槽位/位格），引信走完后用于死亡结算
	FGlyphKillSource PendingKillSource;
	bool bHasPendingKill = false;
	bool bExploded = false;

	//几何体外观部件（默认隐藏；BeginPlay 按类型配置）
	UPROPERTY(VisibleAnywhere, Category = "C|Mob|Visual")
	TObjectPtr<UStaticMeshComponent> BodyMeshComponent;

	UPROPERTY(VisibleAnywhere, Category = "C|Mob|Visual")
	TObjectPtr<UStaticMeshComponent> FrontMeshComponent;

	UPROPERTY(VisibleAnywhere, Category = "C|Mob|Visual")
	TObjectPtr<UStaticMeshComponent> TopMeshComponent;

	UPROPERTY(VisibleAnywhere, Category = "C|Mob|Visual")
	TObjectPtr<UStaticMeshComponent> AccentMeshComponentA;

	UPROPERTY(VisibleAnywhere, Category = "C|Mob|Visual")
	TObjectPtr<UStaticMeshComponent> AccentMeshComponentB;

	//近战扑击 / 冲锋时的橙色碰撞球（Melee：半径 MeleePounceRadius；Charger：半径 ChargeHitRadius；Pounce / Charge 期间显示）
	UPROPERTY(VisibleAnywhere, Category = "C|Mob|Visual")
	TObjectPtr<UStaticMeshComponent> PounceOrbComponent;

	//引信闪烁用的顶部 MID（Bomber）
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> TopMeshMID;

	//敌人开发：头顶血条（纯 C++ 控件树，屏幕空间）
	UPROPERTY(VisibleAnywhere, Category = "C|Mob|Visual")
	TObjectPtr<UWidgetComponent> HealthWidgetComponent;
};
