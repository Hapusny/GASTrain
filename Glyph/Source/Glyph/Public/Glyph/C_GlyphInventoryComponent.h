// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Glyph/C_GlyphBase.h"
#include "C_GlyphInventoryComponent.generated.h"

class UGameplayAbility;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGlyphInventoryChange,bool,bIsAdd,FName,GlyphName);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FGlyphTypeChange, EGlyphType,NewGlyphType , FName, GlyphName, EGlyphType, OldGlyphType);

//D2-2：掉落获取结果；Duplicate/Full 时新刻印进入 pending，等待 UI 抉择
UENUM(BlueprintType)
enum class EGlyphAcquireResult : uint8
{
	Failed,
	Added,
	PendingDuplicate,
	PendingFull
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FGlyphAcquirePending);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FGlyphAcquireResolved);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGlyphAcquired, FName, GlyphID, int32, Level);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGlyphResonanceGained, FName, GlyphID, int32, Amount);

//D2-5：预设保存/应用后广播；UI 刷新摘要与冷却
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FGlyphPresetChanged);

//12 枚：每槽执行 / 输入 / 蓄力 / 输入窗口运行时状态（索引 = EGlyphType 数值）
struct FGlyphSlotRuntimeState
{
	//当前执行刻印与 Ability（含蓄力期间）
	TWeakObjectPtr<UC_GlyphBase> ExecutingGlyph;
	TWeakObjectPtr<UGameplayAbility> ExecutingAbility;

	//输入按住状态（按住不自动连发）
	bool bInputHeld = false;
	double InputPressedTime = -1.0;

	//蓄力状态（按槽路由，松开不再三槽共用）
	TWeakObjectPtr<UC_GlyphBase> ChargeGlyph;
	FGlyphConfigurationContext ChargeContext;
	TWeakObjectPtr<UAnimMontage> ChargeMontage;
	int32 ChargeIndex = -1;
	float ChargeStartTime = 0.f;
	float IndexChangeTime = 0.f;

	//输入窗口（每槽至多一个）
	bool bWindowOpen = false;
	double WindowExpireTime = 0.0;
	TWeakObjectPtr<UC_GlyphBase> WindowOwnerGlyph;
	TFunction<void(int32)> WindowCallback;
	int32 WindowStageIndex = 0;

	//上一次被触发（消费）的窗口：同刻印同槽回调内重开窗口时 StageIndex +1
	TWeakObjectPtr<UC_GlyphBase> LastClosedWindowOwner;
	int32 LastClosedStageIndex = -1;
};

UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class GLYPH_API UC_GlyphInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UC_GlyphInventoryComponent();

	//库容固定 8 格
	static constexpr int32 MaxGlyphInventorySize = 8;

	//空普攻/位移回退用的默认刻印类（不占库容、不显示在库存）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|GlyphInventory")
	TSubclassOf<UC_GlyphBase> DefaultGlyphClass;

	UFUNCTION(BlueprintCallable, Category = "C|GlyphInventory")
	UC_GlyphBase* AddGlyph(TSubclassOf<UC_GlyphBase> GlyphClass);

	UFUNCTION(BlueprintCallable, Category = "C|GlyphInventory")
	void RemoveGlyph(UC_GlyphBase* TargetGlyph);

	UFUNCTION(BlueprintCallable, Category = "C|GlyphInventory")
	void SetGlyphType(UC_GlyphBase* TargetGlyph,EGlyphType TargetType);

	//把槽位内容卸下（刻印保留在库容并置为未放置；直放沙盒实例直接丢弃）
	UFUNCTION(BlueprintCallable, Category = "C|GlyphInventory")
	void UnequipSlot(EGlyphType SlotType);

	//测试关卡：沙盒直放——直接把一枚刻印放进指定槽位（不经过 8 格库容、不查同 ID 去重；同一刻印可放多格，各格独立实例）
	//覆盖已有内容；旧刻印正在执行时先 InterruptExecution。返回新实例（失败为 null）
	UFUNCTION(BlueprintCallable, Category = "C|GlyphInventory|TestRange")
	UC_GlyphBase* SetSlotGlyphDirect(EGlyphType SlotType, TSubclassOf<UC_GlyphBase> GlyphClass, int32 Level = 1);

	//测试关卡：清空指定槽位的直放内容（库容内刻印只解除放置，留在库容）
	UFUNCTION(BlueprintCallable, Category = "C|GlyphInventory|TestRange")
	void ClearSlotDirect(EGlyphType SlotType);

	//---- 测试关卡 / 调试：忽略冷却开关 ----
	//开启时：立即清除现有冷却 GE；ApplyCooldown 不再施加冷却（连段延迟冷却同样跳过）；关闭后恢复原行为
	UFUNCTION(BlueprintCallable, Category = "C|GlyphInventory|Cooldown")
	void SetIgnoreCooldown(bool bIgnore);

	UFUNCTION(BlueprintPure, Category = "C|GlyphInventory|Cooldown")
	bool IsIgnoringCooldown() const { return bIgnoreCooldown; }

	//立即移除玩家身上由冷却 GE 授予的效果（攻击 / 技能 / 位移三个冷却标签）
	UFUNCTION(BlueprintCallable, Category = "C|GlyphInventory|Cooldown")
	void ClearCooldownEffects();

	UFUNCTION(BlueprintCallable, Category = "C|GlyphInventory")
	void RemoveAllGlyph();

	UPROPERTY(BlueprintAssignable, Category = "C|GlyphInventory")
	FGlyphInventoryChange OnGlyphInventoryChange;

	UPROPERTY(BlueprintAssignable, Category = "C|GlyphInventory")
	FGlyphTypeChange OnGlyphTypeChange;

	UFUNCTION(BlueprintCallable, Category = "C|GlyphInventory")
	UC_GlyphBase* NameToGlyph(FName Name);

	UFUNCTION(BlueprintCallable, Category = "C|GlyphInventory")
	bool ActivateSlotGlyph(EGlyphType SlotType,UGameplayAbility* Ability);

	UFUNCTION(BlueprintCallable, Category = "C|GlyphInventory")
	void EndRunningCharge();

	//---- 12 枚：输入管线 / 执行状态（§3.4 / §3.5）----

	//按下：未过期输入窗口 → 消费并回调；否则执行中刻印 OnSlotInputPressed；都没有返回 false 由 Controller 激活 Ability
	UFUNCTION(BlueprintCallable, Category = "C|GlyphInventory|Input")
	bool HandleSlotInputPressed(EGlyphType SlotType);

	//松开：该槽蓄力 → 结算并激活；否则执行中刻印 OnSlotInputReleased；被吞掉/无刻印为空操作
	UFUNCTION(BlueprintCallable, Category = "C|GlyphInventory|Input")
	void HandleSlotInputReleased(EGlyphType SlotType);

	UFUNCTION(BlueprintPure, Category = "C|GlyphInventory|Input")
	bool IsSlotInputHeld(EGlyphType SlotType) const;

	UFUNCTION(BlueprintPure, Category = "C|GlyphInventory|Input")
	float GetSlotHeldDuration(EGlyphType SlotType) const;

	//灰盒美术（§8.1 D2）：蓄力只读查询（蓄力 Halo 进度环驱动器用）
	UFUNCTION(BlueprintPure, Category = "C|GlyphInventory|Input")
	bool IsCharging() const;

	//当前正在蓄力的刻印（蓄力指示色按它的元素取；无蓄力返回 null）
	UFUNCTION(BlueprintPure, Category = "C|GlyphInventory|Input")
	UC_GlyphBase* GetChargingGlyph() const;

	UFUNCTION(BlueprintPure, Category = "C|GlyphInventory|Input")
	float GetChargeProgress01() const;

	//输入窗口（每槽至多一个；过期在按下时懒判定；开窗刻印执行结束自动关闭）
	bool OpenInputWindow(EGlyphType SlotType, UC_GlyphBase* OwnerGlyph, float Duration, TFunction<void(int32 StageIndex)> OnTriggered);
	void CloseInputWindow(EGlyphType SlotType);
	void CloseInputWindowsOwnedBy(const UC_GlyphBase* OwnerGlyph);

	//Ability 结束通知（自然结束 / 打断 / 取消同一清理路径）
	void NotifyAbilityEnded(UGameplayAbility* Ability);

	//受击中断：执行刻印 bInterruptOnDamaged 时打断其执行（§3.5）
	void HandleOwnerDamagedInterrupt();

	UFUNCTION(BlueprintPure, Category = "C|GlyphInventory|Input")
	UC_GlyphBase* GetExecutingGlyph(EGlyphType SlotType) const;

	UFUNCTION(BlueprintCallable, Category = "C|GlyphInventory")
	UC_GlyphBase* GetSlotContent(EGlyphType Type);

	//D0-6：只读查询，供调试命令与后续 UI 使用
	UFUNCTION(BlueprintPure, Category = "C|GlyphInventory")
	int32 GetGlyphCount() const;

	UFUNCTION(BlueprintPure, Category = "C|GlyphInventory")
	UC_GlyphBase* GetGlyph(int32 Index) const;

	//D2-2：掉落获取入口；重复/满库进入 pending，等待 UI 抉择
	UFUNCTION(BlueprintCallable, Category = "C|GlyphInventory")
	EGlyphAcquireResult RequestAcquireGlyph(TSubclassOf<UC_GlyphBase> GlyphClass, int32 Level, const TArray<FGlyphAffix>& Affixes);

	//D2-2：重复-保留旧（新刻印转残响）/ 换新（旧刻印转残响）
	UFUNCTION(BlueprintCallable, Category = "C|GlyphInventory")
	void ResolvePendingKeepOld();

	UFUNCTION(BlueprintCallable, Category = "C|GlyphInventory")
	void ResolvePendingReplaceOld();

	//D2-2：满库-舍弃指定刻印（转残响）后入库
	UFUNCTION(BlueprintCallable, Category = "C|GlyphInventory")
	void ResolvePendingDiscard(UC_GlyphBase* GlyphToDiscard);

	//D2-2：满库-取消获取（不入残响）；重复获取必须二选一
	UFUNCTION(BlueprintCallable, Category = "C|GlyphInventory")
	void CancelPendingAcquisition();

	UFUNCTION(BlueprintPure, Category = "C|GlyphInventory")
	bool HasPendingAcquisition() const { return IsValid(PendingGlyph); }

	UFUNCTION(BlueprintPure, Category = "C|GlyphInventory")
	UC_GlyphBase* GetPendingGlyph() const { return PendingGlyph; }

	UFUNCTION(BlueprintPure, Category = "C|GlyphInventory")
	EGlyphAcquireResult GetPendingReason() const { return PendingReason; }

	UFUNCTION(BlueprintPure, Category = "C|GlyphInventory")
	UC_GlyphBase* GetPendingDuplicateOf() const { return PendingDuplicateOf; }

	//D2-3：顿悟升级/融合
	UFUNCTION(BlueprintPure, Category = "C|GlyphInventory")
	bool CanUpgradeGlyph(const UC_GlyphBase* Glyph) const;

	UFUNCTION(BlueprintCallable, Category = "C|GlyphInventory")
	bool UpgradeGlyph(UC_GlyphBase* TargetGlyph);

	UFUNCTION(BlueprintCallable, Category = "C|GlyphInventory")
	bool CanFuseGlyphs(const UC_GlyphBase* MainGlyph, const UC_GlyphBase* SecondaryGlyph, FString& OutReason) const;

	//D2-3：两枚同级原始刻印 2→1；结果继承主源等级/词条，源不转残响
	UFUNCTION(BlueprintCallable, Category = "C|GlyphInventory")
	UC_GlyphBase* FuseGlyphs(UC_GlyphBase* MainGlyph, UC_GlyphBase* SecondaryGlyph);

	//执行中（蓄力或 Ability 仍激活）的刻印不能融合
	UFUNCTION(BlueprintPure, Category = "C|GlyphInventory")
	bool IsGlyphExecuting(const UC_GlyphBase* Glyph) const;

	//D2-5：1 套预设，保存当前 6 个放置位的对象引用；再次保存直接覆盖
	UFUNCTION(BlueprintCallable, Category = "C|GlyphInventory|Preset")
	bool SavePreset();

	UFUNCTION(BlueprintPure, Category = "C|GlyphInventory|Preset")
	bool HasSavedPreset() const { return Preset.bSaved; }

	//D2-5：冷却与应用资格（引用仍在库容、未融合/舍弃、角色合法）
	UFUNCTION(BlueprintCallable, Category = "C|GlyphInventory|Preset")
	bool CanApplyPreset(FString& OutReason) const;

	//D2-5：解绑 → 原子替换 6 槽 → 重绑 → 广播；失败恢复快照
	UFUNCTION(BlueprintCallable, Category = "C|GlyphInventory|Preset")
	bool ApplyPreset(FString& OutReason);

	//瞬切（Q）：把当前 6 槽写回预设，并应用原预设（当前 ↔ 预设互换）；尚无预设时只保存当前（不触发冷却）
	UFUNCTION(BlueprintCallable, Category = "C|GlyphInventory|Preset")
	bool QuickSwitchPreset(FString& OutReason);

	UFUNCTION(BlueprintPure, Category = "C|GlyphInventory|Preset")
	float GetPresetCooldownRemaining() const;

	UFUNCTION(BlueprintPure, Category = "C|GlyphInventory|Preset")
	UC_GlyphBase* GetPresetSlotContent(EGlyphType Type) const;

	//D2-5：瞬切冷却；不暂停游戏
	UPROPERTY(EditDefaultsOnly, Category = "C|GlyphInventory|Preset")
	float PresetCooldownSeconds = 5.f;

	UPROPERTY(BlueprintAssignable, Category = "C|GlyphInventory|Preset")
	FGlyphPresetChanged OnGlyphPresetChanged;

	//D2-2：UI 事件；Acquired 只在掉落/解决后入库时触发
	UPROPERTY(BlueprintAssignable, Category = "C|GlyphInventory")
	FGlyphAcquirePending OnGlyphAcquirePending;

	UPROPERTY(BlueprintAssignable, Category = "C|GlyphInventory")
	FGlyphAcquireResolved OnGlyphAcquireResolved;

	UPROPERTY(BlueprintAssignable, Category = "C|GlyphInventory")
	FGlyphAcquired OnGlyphAcquired;

	//D2-4 接残响计数；D2-2 只广播转换事件
	UPROPERTY(BlueprintAssignable, Category = "C|GlyphInventory")
	FGlyphResonanceGained OnGlyphResonance;

protected:
	UC_GlyphBase* CreateGlyphInstance(TSubclassOf<UC_GlyphBase> GlyphClass);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UPROPERTY()
	TArray<TObjectPtr<UC_GlyphBase>>GlyphInventory;

	//测试关卡：直放槽位实例的强引用（索引 = EGlyphType 数值；槽位数组本身是弱引用，需此处保活）
	UPROPERTY()
	TArray<TObjectPtr<UC_GlyphBase>> DirectSlotGlyphs;

	//测试关卡：忽略冷却开关（默认关；只由测试关卡 UI / 调试命令开启）
	bool bIgnoreCooldown = false;

	//D0-5：默认刻印按功能槽缓存，避免普攻/位移共享运行状态
	UPROPERTY()
	TObjectPtr<UC_GlyphBase> DefaultAttackGlyph;

	UPROPERTY()
	TObjectPtr<UC_GlyphBase> DefaultMoveGlyph;

	UC_GlyphBase* GetOrCreateDefaultGlyph(EGlyphType SlotType);

	//D2-2：pending 获取状态；pending 期间阻塞其它获取与移除
	UPROPERTY()
	TObjectPtr<UC_GlyphBase> PendingGlyph;

	UPROPERTY()
	TObjectPtr<UC_GlyphBase> PendingDuplicateOf;

	EGlyphAcquireResult PendingReason = EGlyphAcquireResult::Failed;

	//D2-5：预设槽位条目；弱引用 + 占用标记，便于区分“保存时为空”和“引用已失效”
	struct FGlyphPresetSlot
	{
		TWeakObjectPtr<UC_GlyphBase> Glyph;
		bool bWasOccupied = false;
	};

	//D2-5：索引 = EGlyphType 数值（None=0, AttackBase=1 … MoveVariant=6）
	struct FGlyphSlotPreset
	{
		FGlyphPresetSlot Slots[7];
		bool bSaved = false;
	};

	FGlyphSlotPreset Preset;

	double PresetCooldownEndTime = -1.0;

	bool ValidatePreset(FString& OutReason) const;

	//捕获当前 6 个放置位为一份预设快照（不改变槽位）
	void CaptureCurrentPreset(FGlyphSlotPreset& OutPreset);

	double GetPresetNowSeconds() const;

	//D2-2：局部快照（库容 + 6 槽引用），仅用于重复/满库解决方案，不做通用事务
	struct FGlyphInventorySnapshot
	{
		TArray<TObjectPtr<UC_GlyphBase>> Inventory;
		TArray<EGlyphType> GlyphTypes;
		TArray<TWeakObjectPtr<UC_GlyphBase>> AttackSlot;
		TArray<TWeakObjectPtr<UC_GlyphBase>> SkillSlot;
		TArray<TWeakObjectPtr<UC_GlyphBase>> MoveSlot;
	};

	void SaveInventorySnapshot(FGlyphInventorySnapshot& OutSnapshot) const;

	void RestoreInventorySnapshot(const FGlyphInventorySnapshot& Snapshot);

	UC_GlyphBase* FindGlyphByID(FName GlyphID) const;

	bool IsGlyphInInventory(const UC_GlyphBase* Glyph) const;

	UC_GlyphBase* CreateConfiguredGlyph(TSubclassOf<UC_GlyphBase> GlyphClass, int32 Level, const TArray<FGlyphAffix>& Affixes);

	void RemoveGlyphInternal(UC_GlyphBase* TargetGlyph);

	void ConvertGlyphToResonance(UC_GlyphBase* Glyph, const TCHAR* Reason);

	void ClearPendingAcquisition();

	//解绑 → 清槽/改数组 → 重绑 → 广播
	void FinishPendingIntoInventory(UC_GlyphBase* OldGlyph, bool bReplaceOld);

	TArray<TWeakObjectPtr<UC_GlyphBase>>AttackSlot;

	TArray<TWeakObjectPtr<UC_GlyphBase>>SkillSlot;

	TArray<TWeakObjectPtr<UC_GlyphBase>>MoveSlot;

	//操作0为查询对应类型槽位内容；操作1为清空对应槽位，返回原先内容；操作2为将槽位置为目标刻印，返回原先内容
	UC_GlyphBase* SlotContent(int Operation,EGlyphType Type, UC_GlyphBase* TargetGlyph = nullptr);

	//融合路由结果：执行本位的实例 + 变位来源（按 PreProcessContext / 事件绑定顺序）
	struct FGlyphSlotRouting
	{
		UC_GlyphBase* ExecuteBase = nullptr;
		TArray<UC_GlyphBase*> VariantSources;
	};

	//融合作为本位：执行单元1本位，副源变位 + 槽位变位；融合作为变位：槽位本位 + 单元1、2变位
	FGlyphSlotRouting ResolveSlotRouting(UC_GlyphBase* BaseGlyph, UC_GlyphBase* VariantGlyph) const;
	FGlyphSlotRouting ResolveSlotRoutingForSlot(const TArray<TWeakObjectPtr<UC_GlyphBase>>& Slot) const;

	void BindGlyph();

	void UnbindGlyph();

	//---- 12 枚：每槽执行 / 输入 / 蓄力 / 输入窗口状态 ----

	static constexpr int32 SlotStateCount = 7; // EGlyphType：None=0 … MoveVariant=6

	FGlyphSlotRuntimeState SlotStates[SlotStateCount];

	static bool IsValidSlotStateIndex(EGlyphType SlotType);

	//M-16：蓄力有效性检查与中断（按槽）
	bool IsChargeValidForSlot(const FGlyphSlotRuntimeState& State) const;

	void AbortChargeForSlot(FGlyphSlotRuntimeState& State);

	void ReleaseChargeForSlot(FGlyphSlotRuntimeState& State);

	void TickChargeForSlot(FGlyphSlotRuntimeState& State);

	//ChargeInput
	void PlayChargeMontage(UAnimMontage* Montage,float Rate);

	void StopChargeMontage(UAnimMontage* Montage);

	void SettleCharge(FGlyphConfigurationContext& Context, float ChargeTime);

	void ApplyChargeRate(FGlyphConfigurationContext& Context, int Index ,float TimeRate);

};
