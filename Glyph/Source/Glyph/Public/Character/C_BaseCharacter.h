// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AbilitySystemInterface.h"
#include "C_BaseCharacter.generated.h"


class UC_GlyphInventoryComponent;
class UGameplayAbility;
class UAttributeSet;
class UC_GlyphBase;
enum class EGlyphType : uint8;
struct FGlyphConfigurationContext;
struct FGlyphKillSource;

//12 枚：状态层状态类型（带数值 / 时长 / 载荷的临时状态一律进状态层，§3.6）
UENUM(BlueprintType)
enum class EGlyphStatusType : uint8
{
	Slow,
	Root,
	Wet,
	Blinded,
	Taunted,
	Invisible,
	Underground,
	DamageImmune,
	DebuffImmune,
	Guard
};

//状态条目（轻量状态表 + 到期时间，World Time 懒检查）
struct FGlyphStatusEntry
{
	float Value = 0.f;                              //百分比 / 减伤比例（0~1）
	double ExpireTime = 0.0;                        //世界时间；<= 0 表示不过期，直到清除
	TWeakObjectPtr<AActor> SourceActor;             //嘲讽体
	int32 SourceLevel = 0;                          //隐身来源刻印等级
	FVector Direction = FVector::ForwardVector;     //失明盲行方向
};

//受击回调句柄
struct FGlyphDamageWatchHandle
{
	int32 Id = 0;
	bool IsValid() const { return Id > 0; }
};

//移速倍率修饰（执行期间 / 槽位效果；按 Source 清理）
struct FGlyphMoveSpeedModifier
{
	TWeakObjectPtr<const UObject> Source;
	float Rate = 1.f;
	double ExpireTime = 0.0;                        //世界时间；<= 0 无到期（由清理按 Source 移除）
};

//常驻减伤修饰（槽位效果用；按 Source 清理）
struct FGlyphDamageReductionModifier
{
	TWeakObjectPtr<const UObject> Source;
	float Fraction = 0.f;                           //0~1；与 Guard 状态相加后钳到 1
};

//受击回调条目
struct FGlyphDamageWatch
{
	int32 Id = 0;
	TFunction<void(float RawDamage, float FinalDamage)> Callback;
};

UCLASS()
class GLYPH_API AC_BaseCharacter : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AC_BaseCharacter();
	virtual UAbilitySystemComponent* GetAbilitySystemComponent()const override;

	virtual UAttributeSet* GetAttributeSet()const;

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	//D1-1：库存组件不在基类无条件创建；玩家与刻印怪各自创建，小怪为空
	UPROPERTY(VisibleAnywhere,BlueprintReadOnly)
	TObjectPtr<UC_GlyphInventoryComponent>GlyphInventoryComponent;

	UPROPERTY(EditDefaultsOnly, Category = "C|Ability")
	TArray<TSubclassOf<UGameplayAbility>>StartupAbilities;

	virtual void HandleDeath(const FGlyphKillSource& KillSource);

	//D3：槽位激活前门槛；玩家默认放行，刻印怪可覆写（如 Heal 生命检查）
	virtual bool CanActivateGlyphSlot(EGlyphType SlotType, const UC_GlyphBase* BaseGlyph);

	//敌人开发：刻印运行配置的所有者修正（Boss 特异化：按体型放大范围 / 调整伤害与冷却）；玩家默认不修改
	virtual void ModifyGlyphRunningContext(EGlyphType SlotType, UC_GlyphBase* ExecuteBase, FGlyphConfigurationContext& Context) {}

	//---- 12 枚：阵营（玩家与玩家侧召唤 = 0，敌人 = 1；召唤体初始化继承施法者）----
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Team")
	int32 TeamId = 0;

	UFUNCTION(BlueprintPure, Category = "C|Team")
	int32 GetTeamId() const { return TeamId; }

	UFUNCTION(BlueprintPure, Category = "C|Team")
	bool IsHostileTo(const AActor* Other) const;

	//---- 12 枚：状态层（轻量状态表 + 到期时间懒检查，§3.6）----
	void AddStatus(EGlyphStatusType Type, float Value, float Duration);
	void ClearStatus(EGlyphStatusType Type);

	UFUNCTION(BlueprintPure, Category = "C|Status")
	bool HasStatus(EGlyphStatusType Type) const;

	UFUNCTION(BlueprintPure, Category = "C|Status")
	float GetStatusValue(EGlyphStatusType Type) const;

	//带载荷状态 setter（内部走状态表）
	void SetTaunt(AActor* TauntActor, float Duration);
	void SetInvisible(float Duration, int32 SourceLevel);
	void SetBlinded(const FVector& Direction, float Duration);
	AActor* GetTaunter() const;
	int32 GetInvisibleSourceLevel() const;
	FVector GetBlindDirection() const;

	//状态对 AI：是否对敌人不可见（隐身 / 遁地）
	UFUNCTION(BlueprintPure, Category = "C|Status")
	bool IsHiddenFromEnemies() const;

	//伤害乘区 / 免伤（含旧 8 枚 BP Block / DamageReduction 标签兼容）
	UFUNCTION(BlueprintPure, Category = "C|Status")
	bool IsDamageImmune() const;

	UFUNCTION(BlueprintPure, Category = "C|Status")
	float GetIncomingDamageMultiplier() const;

	//受击通知（AttributeSet 结算调用）：受击解隐 + 受击回调 + 受击中断判定
	void NotifyDamageReceived(float RawDamage, float FinalDamage);

	FGlyphDamageWatchHandle BindOwnerDamaged(TFunction<void(float RawDamage, float FinalDamage)> Callback);
	void UnbindOwnerDamaged(FGlyphDamageWatchHandle Handle);

	//护盾池（懒过期）
	void AddShield(float Amount, float Duration, float Cap = 0.f);
	void AbsorbByShield(float& InOutDamage);

	UFUNCTION(BlueprintPure, Category = "C|Status")
	float GetShieldAmount() const;

	//移速倍率修饰（执行期间 / 槽位效果；按 Source 清理）
	void AddMoveSpeedModifier(const UObject* Source, float Rate, float Duration);
	void RemoveMoveSpeedModifiers(const UObject* Source);

	//常驻减伤修饰（槽位效果；按 Source 清理；与 Guard 状态相加）
	void AddDamageReductionModifier(const UObject* Source, float Fraction);
	void RemoveDamageReductionModifiers(const UObject* Source);

	//12 枚：击退 / 牵引位移（挂在目标角色自身计时器，不随施法者执行结束清理）
	void ApplyKnockbackMotion(const FVector& Direction, float Distance, float Duration, float LaunchZ = 0.f);
	void ApplyPullStepMotion(const FVector& Center, float StrengthPerSecond, float DeltaTime);

protected:
	void GiveStartupAbilities();

	//移速结算基础值（BeginPlay 捕获）
	float BaseWalkSpeed = -1.f;

private:
	mutable TMap<EGlyphStatusType, FGlyphStatusEntry> StatusEntries;

	//护盾池
	float ShieldAmount = 0.f;
	double ShieldExpireTime = 0.0;

	//移速修饰
	TArray<FGlyphMoveSpeedModifier> MoveSpeedModifiers;
	//常驻减伤修饰（槽位效果）
	TArray<FGlyphDamageReductionModifier> DamageReductionModifiers;
	bool bWasRooted = false;

	//受击回调
	TArray<FGlyphDamageWatch> DamageWatches;
	int32 NextDamageWatchId = 1;

	//击退位移状态
	bool bKnockbackActive = false;
	FVector KnockbackDirection = FVector::ForwardVector;
	float KnockbackDistance = 0.f;
	float KnockbackDuration = 0.f;
	float KnockbackLaunchZ = 0.f;
	float KnockbackElapsed = 0.f;
	FVector KnockbackStartLocation = FVector::ZeroVector;
	double KnockbackStartTime = 0.0;
	FTimerHandle KnockbackTimerHandle;

	void TickKnockback();
	void StopKnockback();

	void PurgeExpiredStatuses() const;
	FGlyphStatusEntry& AddOrRefreshStatus(EGlyphStatusType Type, float Value, float Duration);
	float GetMoveSpeedRateMultiplier();
	float GetDamageReductionModifierTotal() const;
	void CheckInterruptOnDamaged();
};
