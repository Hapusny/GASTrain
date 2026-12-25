// Fill out your copyright notice in the Description page of Project Settings.


#include "Glyph/C_GlyphInventoryComponent.h"
#include "Abilities/GameplayAbility.h"
#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Character/C_BaseCharacter.h"
#include "Ability/C_GameplayAbility.h"
#include "Ability/C_Tags.h"
#include "Engine/World.h"
#include "Glyph/C_FusedGlyph.h"
#include "Glyph/VFX/GreyVfx.h"
#include "GlyphLog.h"
#include "HAL/PlatformTime.h"
#include "Map/C_GameMode.h"

namespace
{
	FString GlyphTypeToString(EGlyphType Type)
	{
		switch (Type)
		{
		case EGlyphType::AttackBase:    return TEXT("AttackBase");
		case EGlyphType::AttackVariant: return TEXT("AttackVariant");
		case EGlyphType::SkillBase:     return TEXT("SkillBase");
		case EGlyphType::SkillVariant:  return TEXT("SkillVariant");
		case EGlyphType::MoveBase:      return TEXT("MoveBase");
		case EGlyphType::MoveVariant:   return TEXT("MoveVariant");
		default:                        return TEXT("None");
		}
	}

	//本位槽 → 同功能槽变位槽（给变位来源刻印分发当前放置槽：变位逻辑按 GlyphType 分槽 + 击杀归因记录放置槽）
	EGlyphType GetVariantSlotType(EGlyphType BaseType)
	{
		switch (BaseType) {
		case EGlyphType::AttackBase: return EGlyphType::AttackVariant;
		case EGlyphType::SkillBase:  return EGlyphType::SkillVariant;
		case EGlyphType::MoveBase:   return EGlyphType::MoveVariant;
		default:                     return EGlyphType::None;
		}
	}
}

UC_GlyphInventoryComponent::UC_GlyphInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = true;

	GlyphInventory.Reserve(MaxGlyphInventorySize);
	DirectSlotGlyphs.Init(nullptr, 7);
	AttackSlot.Init(nullptr, 2);
	SkillSlot.Init(nullptr, 2);
	MoveSlot.Init(nullptr, 2);
}

UC_GlyphBase* UC_GlyphInventoryComponent::AddGlyph(TSubclassOf<UC_GlyphBase> GlyphClass)
{
	if (!GlyphClass) {
		UE_LOG(LogGlyph, Warning, TEXT("AddGlyph rejected: GlyphClass is null"));
		return nullptr;
	}

	//D2-2：pending 期间阻塞其它库容变更
	if (IsValid(PendingGlyph)) {
		UE_LOG(LogGlyph, Warning, TEXT("AddGlyph rejected: pending acquisition from %s is unresolved"),
			*PendingGlyph->GetGlyphID().ToString());
		return nullptr;
	}

	//D0-4：满库直接拒绝，不改任何状态
	if (GlyphInventory.Num() >= MaxGlyphInventorySize) {
		UE_LOG(LogGlyph, Warning, TEXT("AddGlyph rejected: inventory full (%d/%d, Class=%s)"),
			GlyphInventory.Num(), MaxGlyphInventorySize, *GetNameSafe(GlyphClass.Get()));
		return nullptr;
	}

	//D0-4：按 GlyphID 查重；ID 未填时 GetGlyphID 回退 GlyphName
	const UC_GlyphBase* DefaultGlyph = GlyphClass->GetDefaultObject<UC_GlyphBase>();
	if (!IsValid(DefaultGlyph)) {
		UE_LOG(LogGlyph, Warning, TEXT("AddGlyph rejected: failed to get default object (Class=%s)"), *GetNameSafe(GlyphClass.Get()));
		return nullptr;
	}
	const FName NewGlyphID = DefaultGlyph->GetGlyphID();
	for (const TObjectPtr<UC_GlyphBase>& Glyph : GlyphInventory) {
		if (IsValid(Glyph) && Glyph->GetGlyphID() == NewGlyphID) {
			UE_LOG(LogGlyph, Warning, TEXT("AddGlyph rejected: duplicate GlyphID %s"), *NewGlyphID.ToString());
			return nullptr;
		}
	}

	UC_GlyphBase* NewGlyph = CreateGlyphInstance(GlyphClass);
	if (!NewGlyph)return nullptr;

	GlyphInventory.Add((NewGlyph));
	UE_LOG(LogGlyph, Log, TEXT("Glyph added: ID=%s Class=%s (%d/%d)"),
		*NewGlyph->GetGlyphID().ToString(), *GetNameSafe(GlyphClass.Get()), GlyphInventory.Num(), MaxGlyphInventorySize);
	OnGlyphInventoryChange.Broadcast(true, NewGlyph->GlyphName);
	return NewGlyph;
}

void UC_GlyphInventoryComponent::RemoveGlyph(UC_GlyphBase* TargetGlyph)
{
	//D2-2：pending 期间阻塞其它库容变更
	if (IsValid(PendingGlyph)) {
		UE_LOG(LogGlyph, Warning, TEXT("RemoveGlyph rejected: pending acquisition from %s is unresolved"),
			*PendingGlyph->GetGlyphID().ToString());
		return;
	}
	RemoveGlyphInternal(TargetGlyph);
}

void UC_GlyphInventoryComponent::RemoveGlyphInternal(UC_GlyphBase* TargetGlyph)
{
	if (!TargetGlyph || !IsValid(TargetGlyph))return;
	//D0-4：只允许移除库容内的刻印，避免误清空其 GlyphType 指向的槽位
	if (!GlyphInventory.Contains(TargetGlyph)) {
		UE_LOG(LogGlyph, Warning, TEXT("RemoveGlyph rejected: %s is not in inventory"), *TargetGlyph->GetGlyphID().ToString());
		return;
	}

	//正在执行的刻印先打断（结束其槽位 Ability），避免移除后 Ability 悬挂
	if (IsGlyphExecuting(TargetGlyph)) {
		TargetGlyph->InterruptExecution();
	}

	UnbindGlyph();

	//将原槽位置空
	SlotContent(1,TargetGlyph->GlyphType);
	OnGlyphTypeChange.Broadcast(EGlyphType::None, TargetGlyph->GlyphName, TargetGlyph->GlyphType);

	BindGlyph();

	if (GlyphInventory.RemoveSingle(TargetGlyph)) {
		UE_LOG(LogGlyph, Log, TEXT("Glyph removed: ID=%s (%d/%d)"),
			*TargetGlyph->GetGlyphID().ToString(), GlyphInventory.Num(), MaxGlyphInventorySize);
		if(IsValid(TargetGlyph))OnGlyphInventoryChange.Broadcast(false, TargetGlyph->GlyphName);
		if (IsValid(TargetGlyph))TargetGlyph->MarkAsGarbage();
	}
}

void UC_GlyphInventoryComponent::SetGlyphType(UC_GlyphBase* TargetGlyph, EGlyphType TargetType)
{
	if (!TargetGlyph || !IsValid(TargetGlyph))return;
	//M-21：只有库容内的刻印才能改变放置位
	if (!GlyphInventory.Contains(TargetGlyph)) {
		UE_LOG(LogGlyph, Warning, TEXT("SetGlyphType rejected: %s is not in inventory"), *TargetGlyph->GlyphName.ToString());
		return;
	}
	if (TargetType == EGlyphType::None) {
		UE_LOG(LogGlyph, Warning, TEXT("SetGlyphType rejected: target type None is invalid for %s"), *TargetGlyph->GlyphName.ToString());
		return;
	}
	if (TargetType == TargetGlyph->GlyphType)return;

	//融合刻印可作为本位或变位，也可与槽位里的另一枚变位/本位共存（激活时按 ResolveSlotRouting 叠加）
	const EGlyphType OldType = TargetGlyph->GlyphType;

	UnbindGlyph();

	if (UC_GlyphBase* Content = SlotContent(0,TargetType)) {
		SlotContent(2, TargetGlyph->GlyphType,Content);
		OnGlyphTypeChange.Broadcast(TargetGlyph->GlyphType, Content->GlyphName, Content->GlyphType);
		Content->GlyphType = TargetGlyph->GlyphType;
	}
	else {
		//Content为nullptr时不做交换，仅将原槽位置空
		SlotContent(1, TargetGlyph->GlyphType);
		OnGlyphTypeChange.Broadcast(EGlyphType::None, TargetGlyph->GlyphName, TargetGlyph->GlyphType);
	}
	SlotContent(2, TargetType, TargetGlyph);
	OnGlyphTypeChange.Broadcast(TargetType, TargetGlyph->GlyphName, TargetGlyph->GlyphType);
	TargetGlyph->GlyphType = TargetType;

	UE_LOG(LogGlyph, Log, TEXT("Glyph slot changed: ID=%s %s -> %s"),
		*TargetGlyph->GetGlyphID().ToString(), *GlyphTypeToString(OldType), *GlyphTypeToString(TargetType));

	BindGlyph();
}

void UC_GlyphInventoryComponent::UnequipSlot(EGlyphType SlotType)
{
	if (SlotType == EGlyphType::None || !IsValidSlotStateIndex(SlotType)) {
		UE_LOG(LogGlyph, Warning, TEXT("UnequipSlot rejected: invalid slot type %d"), static_cast<int32>(SlotType));
		return;
	}

	UC_GlyphBase* OldGlyph = SlotContent(0, SlotType);
	if (!IsValid(OldGlyph))return;

	if (IsGlyphExecuting(OldGlyph)) {
		OldGlyph->InterruptExecution();
		OldGlyph = SlotContent(0, SlotType);
		if (!IsValid(OldGlyph))return;
	}

	const FName OldName = OldGlyph->GlyphName;
	const FString OldID = OldGlyph->GetGlyphID().ToString();
	const bool bInInventory = IsGlyphInInventory(OldGlyph);

	UnbindGlyph();
	SlotContent(1, SlotType);
	OldGlyph->GlyphType = EGlyphType::None;
	DirectSlotGlyphs[static_cast<int32>(SlotType)] = nullptr;
	if (!bInInventory)OldGlyph->MarkAsGarbage();
	BindGlyph();

	OnGlyphTypeChange.Broadcast(EGlyphType::None, OldName, SlotType);

	UE_LOG(LogGlyph, Log, TEXT("Glyph slot unequipped: %s (was %s%s)"),
		*GlyphTypeToString(SlotType), *OldID, bInInventory ? TEXT("") : TEXT(", sandbox instance"));
}

//---- 测试关卡：沙盒直放（不经 8 格库容；同一刻印可放多格，各格独立实例）----

UC_GlyphBase* UC_GlyphInventoryComponent::SetSlotGlyphDirect(EGlyphType SlotType, TSubclassOf<UC_GlyphBase> GlyphClass, int32 Level)
{
	if (SlotType == EGlyphType::None || !IsValidSlotStateIndex(SlotType)) {
		UE_LOG(LogGlyph, Warning, TEXT("SetSlotGlyphDirect rejected: invalid slot type %d"), static_cast<int32>(SlotType));
		return nullptr;
	}
	if (!GlyphClass) {
		UE_LOG(LogGlyph, Warning, TEXT("SetSlotGlyphDirect rejected: GlyphClass is null (Slot=%s)"), *GlyphTypeToString(SlotType));
		return nullptr;
	}

	//正在执行的旧刻印先打断（结束 Ability 并清理计时器 / 蓄力 / 时间轴）
	UC_GlyphBase* OldGlyph = SlotContent(0, SlotType);
	if (IsValid(OldGlyph) && IsGlyphExecuting(OldGlyph)) {
		OldGlyph->InterruptExecution();
	}

	UC_GlyphBase* NewGlyph = CreateConfiguredGlyph(GlyphClass, Level, TArray<FGlyphAffix>());
	if (!IsValid(NewGlyph)) {
		UE_LOG(LogGlyph, Warning, TEXT("SetSlotGlyphDirect failed: could not create instance (Class=%s)"), *GetNameSafe(GlyphClass.Get()));
		return nullptr;
	}
	NewGlyph->GlyphType = SlotType;

	UnbindGlyph();

	//旧内容：库容内刻印只解除放置（留在库容）；沙盒实例丢弃并标记销毁
	UC_GlyphBase* Previous = SlotContent(2, SlotType, NewGlyph);
	const FString PreviousID = IsValid(Previous) ? Previous->GetGlyphID().ToString() : FString(TEXT("None"));
	if (IsValid(Previous)) {
		Previous->GlyphType = EGlyphType::None;
		if (!IsGlyphInInventory(Previous))Previous->MarkAsGarbage();
	}

	DirectSlotGlyphs[static_cast<int32>(SlotType)] = NewGlyph;

	BindGlyph();

	OnGlyphTypeChange.Broadcast(SlotType, NewGlyph->GlyphName, EGlyphType::None);

	UE_LOG(LogGlyph, Log, TEXT("Glyph slot direct-set: ID=%s Lv%d -> %s (replaced=%s)"),
		*NewGlyph->GetGlyphID().ToString(), NewGlyph->CurrentLevel, *GlyphTypeToString(SlotType), *PreviousID);
	return NewGlyph;
}

void UC_GlyphInventoryComponent::ClearSlotDirect(EGlyphType SlotType)
{
	if (SlotType == EGlyphType::None || !IsValidSlotStateIndex(SlotType)) {
		UE_LOG(LogGlyph, Warning, TEXT("ClearSlotDirect rejected: invalid slot type %d"), static_cast<int32>(SlotType));
		return;
	}

	UC_GlyphBase* OldGlyph = SlotContent(0, SlotType);
	if (!IsValid(OldGlyph))return;

	if (IsGlyphExecuting(OldGlyph)) {
		OldGlyph->InterruptExecution();
		OldGlyph = SlotContent(0, SlotType);
		if (!IsValid(OldGlyph))return;
	}

	const FName OldName = OldGlyph->GlyphName;
	const FString OldID = OldGlyph->GetGlyphID().ToString();

	UnbindGlyph();
	SlotContent(1, SlotType);
	OldGlyph->GlyphType = EGlyphType::None;
	if (!IsGlyphInInventory(OldGlyph))OldGlyph->MarkAsGarbage();
	DirectSlotGlyphs[static_cast<int32>(SlotType)] = nullptr;
	BindGlyph();

	OnGlyphTypeChange.Broadcast(EGlyphType::None, OldName, SlotType);

	UE_LOG(LogGlyph, Log, TEXT("Glyph slot direct-cleared: %s (was %s)"), *GlyphTypeToString(SlotType), *OldID);
}

//---- 测试关卡 / 调试：忽略冷却开关 ----

void UC_GlyphInventoryComponent::SetIgnoreCooldown(bool bIgnore)
{
	if (bIgnoreCooldown == bIgnore)return;
	bIgnoreCooldown = bIgnore;

	//开启时立刻清掉正在进行中的冷却（HUD 冷却条随即回到 Ready）
	if (bIgnoreCooldown)ClearCooldownEffects();

	UE_LOG(LogGlyph, Log, TEXT("Glyph cooldown ignore: %s"), bIgnoreCooldown ? TEXT("on") : TEXT("off"));
}

void UC_GlyphInventoryComponent::ClearCooldownEffects()
{
	const AC_BaseCharacter* OwnerCharacter = Cast<AC_BaseCharacter>(GetOwner());
	UAbilitySystemComponent* ASC = IsValid(OwnerCharacter) ? OwnerCharacter->GetAbilitySystemComponent() : nullptr;
	if (!IsValid(ASC))return;

	FGameplayTagContainer CooldownTags;
	CooldownTags.AddTag(CTags::Cooldowns::Attack);
	CooldownTags.AddTag(CTags::Cooldowns::Skill);
	CooldownTags.AddTag(CTags::Cooldowns::Move);

	const int32 Removed = ASC->RemoveActiveEffectsWithGrantedTags(CooldownTags);
	if (Removed > 0)
	{
		UE_LOG(LogGlyph, Log, TEXT("Cooldown effects cleared: %d"), Removed);
	}
}

void UC_GlyphInventoryComponent::RemoveAllGlyph()
{
	//D2-2：整库清空时丢弃 pending（不转残响），并通知 UI 关闭弹窗
	if (IsValid(PendingGlyph)) {
		UE_LOG(LogGlyph, Log, TEXT("Pending acquisition discarded by RemoveAllGlyph: %s"),
			*PendingGlyph->GetGlyphID().ToString());
		ClearPendingAcquisition();
		OnGlyphAcquireResolved.Broadcast();
	}

	//测试关卡：直放槽位一并清空（不转残响）
	TArray<UC_GlyphBase*> DirectGlyphs;
	TArray<EGlyphType> DirectGlyphSlots;
	for (int32 Index = 1; Index < DirectSlotGlyphs.Num(); ++Index) {
		if (UC_GlyphBase* DirectGlyph = DirectSlotGlyphs[Index]) {
			if (IsGlyphExecuting(DirectGlyph))DirectGlyph->InterruptExecution();
			DirectGlyph->GlyphType = EGlyphType::None;
			DirectGlyphs.Add(DirectGlyph);
			DirectGlyphSlots.Add(static_cast<EGlyphType>(Index));
			DirectSlotGlyphs[Index] = nullptr;
		}
	}

	//M-04：解绑 → 清空槽位/重置类型 → 清空数组 → 广播 → 标记销毁
	UnbindGlyph();

	AttackSlot[0] = nullptr;
	AttackSlot[1] = nullptr;
	SkillSlot[0] = nullptr;
	SkillSlot[1] = nullptr;
	MoveSlot[0] = nullptr;
	MoveSlot[1] = nullptr;

	TArray<UC_GlyphBase*> RemovedGlyphs;
	RemovedGlyphs.Reserve(GlyphInventory.Num());
	for (const TObjectPtr<UC_GlyphBase>& Glyph : GlyphInventory) {
		if (IsValid(Glyph))RemovedGlyphs.Add(Glyph);
	}
	GlyphInventory.Empty();

	BindGlyph();

	for (UC_GlyphBase* Glyph : RemovedGlyphs) {
		const EGlyphType OldType = Glyph->GlyphType;
		Glyph->GlyphType = EGlyphType::None;
		OnGlyphInventoryChange.Broadcast(false, Glyph->GlyphName);
		if (OldType != EGlyphType::None)OnGlyphTypeChange.Broadcast(EGlyphType::None, Glyph->GlyphName, OldType);
		Glyph->MarkAsGarbage();
	}

	for (int32 Index = 0; Index < DirectGlyphs.Num(); ++Index) {
		UC_GlyphBase* DirectGlyph = DirectGlyphs[Index];
		if (!IsValid(DirectGlyph))continue;
		OnGlyphTypeChange.Broadcast(EGlyphType::None, DirectGlyph->GlyphName, DirectGlyphSlots[Index]);
		DirectGlyph->MarkAsGarbage();
	}

	UE_LOG(LogGlyph, Log, TEXT("Glyph inventory cleared: %d glyphs removed, %d direct slots cleared"),
		RemovedGlyphs.Num(), DirectGlyphs.Num());
}

UC_GlyphBase* UC_GlyphInventoryComponent::NameToGlyph(FName Name)
{
	for (UC_GlyphBase* Glyph : GlyphInventory) {
		if (Glyph->GlyphName == Name)return Glyph;
	}
	return nullptr;
}

bool UC_GlyphInventoryComponent::ActivateSlotGlyph(EGlyphType SlotType, UGameplayAbility* Ability)
{
	//获取对应槽位刻印
	UC_GlyphBase* BaseGlyph = nullptr, *VariantGlyph = nullptr;
	switch (SlotType)
	{
	case EGlyphType::AttackBase:
		if (AttackSlot[0].IsValid())BaseGlyph = AttackSlot[0].Get();
		if (AttackSlot[1].IsValid())VariantGlyph = AttackSlot[1].Get();
		break;
	case EGlyphType::SkillBase:
		if (SkillSlot[0].IsValid())BaseGlyph = SkillSlot[0].Get();
		if (SkillSlot[1].IsValid())VariantGlyph = SkillSlot[1].Get();
		break;
	case EGlyphType::MoveBase:
		if (MoveSlot[0].IsValid())BaseGlyph = MoveSlot[0].Get();
		if (MoveSlot[1].IsValid())VariantGlyph = MoveSlot[1].Get();
		break;
	default:
		return false;
	}

	//D0-5：仅当本位/变位都为空时回退默认刻印；技能空槽或孤立变位保持失败
	bool bUsingDefaultGlyph = false;
	if (BaseGlyph == nullptr) {
		if (VariantGlyph != nullptr || SlotType == EGlyphType::SkillBase)return false;
		BaseGlyph = GetOrCreateDefaultGlyph(SlotType);
		if (BaseGlyph == nullptr)return false;
		bUsingDefaultGlyph = true;
	}

	//D3：所有者门槛（如刻印怪 Heal 技能的生命检查），在装配与冷却前拒绝
	if (AC_BaseCharacter* OwnerCharacter = Cast<AC_BaseCharacter>(GetOwner()))
	{
		if (!OwnerCharacter->CanActivateGlyphSlot(SlotType, BaseGlyph))
		{
			UE_LOG(LogGlyph, Verbose, TEXT("ActivateSlotGlyph blocked by owner gate: Slot=%s Base=%s"),
				*GlyphTypeToString(SlotType), *BaseGlyph->GetGlyphID().ToString());
			return false;
		}
	}

	//融合路由：作为本位 = 执行单元1本位 + 绑定单元2变位与槽位变位；作为变位 = 执行槽位本位 + 绑定单元1、2变位
	const FGlyphSlotRouting Routing = ResolveSlotRouting(BaseGlyph, VariantGlyph);
	if (!IsValid(Routing.ExecuteBase))
	{
		UE_LOG(LogGlyph, Warning, TEXT("ActivateSlotGlyph rejected: slot routing invalid (Base=%s Variant=%s)"),
			*GetNameSafe(BaseGlyph), *GetNameSafe(VariantGlyph));
		return false;
	}
	UC_GlyphBase* ExecuteBase = Routing.ExecuteBase;

	//露珠隐身：施放普攻/技能槽即解除隐身（位移槽不解除）；L3 隐身来源 → 本次执行刻印首次伤害 ×1.5（ApplyDamageToTarget 读）
	ExecuteBase->SetStealthAmbushPending(false);
	if (SlotType == EGlyphType::AttackBase || SlotType == EGlyphType::SkillBase)
	{
		if (AC_BaseCharacter* OwnerCharacter = Cast<AC_BaseCharacter>(GetOwner()))
		{
			if (OwnerCharacter->HasStatus(EGlyphStatusType::Invisible))
			{
				const bool bAmbush = OwnerCharacter->GetInvisibleSourceLevel() >= 3;
				OwnerCharacter->ClearStatus(EGlyphStatusType::Invisible);
				ExecuteBase->SetStealthAmbushPending(bAmbush);
				UE_LOG(LogGlyph, Verbose, TEXT("Stealth broken by slot %d (ambush=%s)"), static_cast<int32>(SlotType), bAmbush ? TEXT("true") : TEXT("false"));
			}
		}
	}

	//D0-3：统一装配入口；变位 OwningAbility 必须在预处理前赋值
	//变位来源统一归属到当前变位槽（含融合内源）：变位逻辑按 GlyphType 分槽，击杀归因也要记录真实放置槽
	const EGlyphType VariantSlotType = GetVariantSlotType(SlotType);
	for (UC_GlyphBase* VariantSource : Routing.VariantSources)
	{
		if (IsValid(VariantSource))
		{
			VariantSource->OwningAbility = MakeWeakObjectPtr<UGameplayAbility>(Ability);
			if (VariantSlotType != EGlyphType::None)VariantSource->GlyphType = VariantSlotType;
		}
	}
	//变位槽内的融合包装对象也记录 Ability（执行中移除/替换判定用）
	if (IsValid(VariantGlyph))VariantGlyph->OwningAbility = MakeWeakObjectPtr<UGameplayAbility>(Ability);

	//12 枚：融合主源（ExecuteBase）作为装配基础刻印，保证融合后仍走三级配置表与时间轴
	FGlyphConfigurationContext RunningContext = BuildRunningContext(ExecuteBase, Routing.VariantSources, SlotType, ExecuteBase->CurrentLevel, ExecuteBase->Affixes);

	//敌人开发：所有者修正（Boss 按体型调范围 / 伤害 / 冷却；玩家默认不改）
	if (AC_BaseCharacter* ContextOwner = Cast<AC_BaseCharacter>(GetOwner()))
	{
		ContextOwner->ModifyGlyphRunningContext(SlotType, ExecuteBase, RunningContext);
	}

	//变位实例也写入运行配置，供事件类变位（OnHit 等）的工具读取
	for (UC_GlyphBase* VariantSource : Routing.VariantSources)
	{
		if (IsValid(VariantSource))VariantSource->RunningConfiguration = RunningContext;
	}

	FString VariantIDList;
	for (UC_GlyphBase* VariantSource : Routing.VariantSources)
	{
		if (!IsValid(VariantSource))continue;
		if (!VariantIDList.IsEmpty())VariantIDList += TEXT(",");
		VariantIDList += VariantSource->GetGlyphID().ToString();
	}
	if (VariantIDList.IsEmpty())VariantIDList = TEXT("None");
	UE_LOG(LogGlyph, Verbose, TEXT("ActivateSlotGlyph: Slot=%s Base=%s Variant=%s Execute=%s Default=%s"),
		*GlyphTypeToString(SlotType), *BaseGlyph->GetGlyphID().ToString(), *VariantIDList,
		*ExecuteBase->GetGlyphID().ToString(), bUsingDefaultGlyph ? TEXT("true") : TEXT("false"));
	for (UC_GlyphBase* VariantSource : Routing.VariantSources)
	{
		if (IsValid(VariantSource))VariantSource->PreActivate();
	}

	BaseGlyph->OwningAbility = MakeWeakObjectPtr<UGameplayAbility>(Ability);
	BaseGlyph->RunningConfiguration = RunningContext;

	//主源实例不在库容中，执行/冷却/事件都落在主源上
	ExecuteBase->GlyphType = SlotType;
	ExecuteBase->OwningAbility = MakeWeakObjectPtr<UGameplayAbility>(Ability);
	ExecuteBase->RunningConfiguration = RunningContext;
	ExecuteBase->PreActivate();

	//12 枚：记录该槽当前执行刻印与 Ability（蓄力也补槽位，松开按槽路由）
	const int32 SlotIndex = static_cast<int32>(SlotType);
	if (SlotIndex >= 0 && SlotIndex < SlotStateCount)
	{
		FGlyphSlotRuntimeState& SlotState = SlotStates[SlotIndex];
		SlotState.ExecutingGlyph = ExecuteBase;
		SlotState.ExecutingAbility = Ability;
	}

	//蓄力输出模式处理
	if (RunningContext.ChargeContexts.IsEmpty())ExecuteBase->ActivateGlyph();
	else {
		if (!IsValid(GetWorld()))return false;
		if (SlotIndex >= 0 && SlotIndex < SlotStateCount)
		{
			FGlyphSlotRuntimeState& SlotState = SlotStates[SlotIndex];
			SlotState.ChargeGlyph = ExecuteBase;
			SlotState.ChargeContext = RunningContext;
			SlotState.ChargeStartTime = GetWorld()->GetTimeSeconds();
			SlotState.IndexChangeTime = SlotState.ChargeStartTime;
			SlotState.ChargeIndex = 0;
			for (int i = 0; i < SlotState.ChargeContext.ChargeContexts.Num(); i++)
				SlotState.ChargeContext.ChargeContexts[i].ChargeTime /= SlotState.ChargeContext.MontageRate;
			if (SlotState.ChargeGlyph.IsValid() && SlotState.ChargeContext.ChargeContexts.Num() > SlotState.ChargeIndex
				&& IsValid(SlotState.ChargeContext.ChargeContexts[SlotState.ChargeIndex].ChargeMontage))
			{
				SlotState.ChargeMontage = MakeWeakObjectPtr<UAnimMontage>(SlotState.ChargeContext.ChargeContexts[SlotState.ChargeIndex].ChargeMontage);
				if (SlotState.ChargeMontage.IsValid())PlayChargeMontage(SlotState.ChargeMontage.Get(), SlotState.ChargeContext.MontageRate);
			}
		}
	}
	return true;
}

void UC_GlyphInventoryComponent::EndRunningCharge()
{
	//12 枚：无参版本兼容旧调用——结算所有槽的进行中蓄力
	for (int32 Index = 0; Index < SlotStateCount; ++Index)
	{
		ReleaseChargeForSlot(SlotStates[Index]);
	}
}

bool UC_GlyphInventoryComponent::IsChargeValidForSlot(const FGlyphSlotRuntimeState& State) const
{
	const UC_GlyphBase* Glyph = State.ChargeGlyph.Get();
	if (!IsValid(Glyph) || !Glyph->OwningAbility.IsValid())return false;

	const UC_GameplayAbility* Ability = Cast<UC_GameplayAbility>(Glyph->OwningAbility.Get());
	return IsValid(Ability) && Ability->IsActive();
}

void UC_GlyphInventoryComponent::AbortChargeForSlot(FGlyphSlotRuntimeState& State)
{
	if (State.ChargeIndex != -1) {
		UE_LOG(LogGlyph, Warning, TEXT("Charge aborted: running glyph or owning ability is no longer valid"));
	}
	State.ChargeIndex = -1;
	if (State.ChargeMontage.IsValid())StopChargeMontage(State.ChargeMontage.Get());
	State.ChargeMontage = nullptr;
	State.ChargeGlyph = nullptr;
}

void UC_GlyphInventoryComponent::ReleaseChargeForSlot(FGlyphSlotRuntimeState& State)
{
	if (!State.ChargeGlyph.IsValid())return;
	if (State.ChargeIndex == -1)return;
	//M-16：刻印或所属 Ability 失效时中断蓄力，不再激活
	if (!IsChargeValidForSlot(State)) {
		AbortChargeForSlot(State);
		return;
	}

	if (State.ChargeIndex < State.ChargeContext.ChargeContexts.Num()) {
		State.ChargeIndex = -1;
		if (State.ChargeMontage.IsValid())StopChargeMontage(State.ChargeMontage.Get());
		State.ChargeMontage = nullptr;
		if (!IsValid(GetWorld())) {
			State.ChargeGlyph = nullptr;
			return;
		}
		SettleCharge(State.ChargeContext, GetWorld()->GetTimeSeconds() - State.ChargeStartTime);
		//D2-1：蓄力结算后做最终钳制
		ClampConfigurationContext(State.ChargeContext);
		UC_GlyphBase* Glyph = State.ChargeGlyph.Get();
		if (IsValid(Glyph)) {
			Glyph->RunningConfiguration = State.ChargeContext;
			Glyph->ActivateGlyph();
		}
		State.ChargeGlyph = nullptr;
	}
}

void UC_GlyphInventoryComponent::TickChargeForSlot(FGlyphSlotRuntimeState& State)
{
	if (!State.ChargeGlyph.IsValid() || State.ChargeIndex == -1)return;
	if (!IsValid(GetWorld()))return;

	//M-16：刻印或所属 Ability 失效时中断蓄力，不再激活
	if (!IsChargeValidForSlot(State)) {
		AbortChargeForSlot(State);
		return;
	}
	if (State.ChargeIndex >= State.ChargeContext.ChargeContexts.Num()) {
		//蓄满：结算并激活
		State.ChargeIndex = -1;
		if (State.ChargeMontage.IsValid())StopChargeMontage(State.ChargeMontage.Get());
		State.ChargeMontage = nullptr;
		SettleCharge(State.ChargeContext, GetWorld()->GetTimeSeconds() - State.ChargeStartTime);
		//D2-1：蓄力结算后做最终钳制
		ClampConfigurationContext(State.ChargeContext);
		UC_GlyphBase* Glyph = State.ChargeGlyph.Get();
		if (IsValid(Glyph)) {
			Glyph->RunningConfiguration = State.ChargeContext;
			Glyph->ActivateGlyph();
		}
		State.ChargeGlyph = nullptr;
	}
	else if (State.ChargeIndex >= 0 && (GetWorld()->GetTimeSeconds() - State.IndexChangeTime) >= State.ChargeContext.ChargeContexts[State.ChargeIndex].ChargeTime) {
		State.ChargeIndex++;
		//多段蓄力（露珠变位）：完成一段进入下一段时脚下小爆闪（颜色取蓄力配置的元素色），让分段蓄力可见
		if (State.ChargeIndex > 0 && State.ChargeIndex < State.ChargeContext.ChargeContexts.Num())
		{
			if (const AC_BaseCharacter* OwnerCharacter = Cast<AC_BaseCharacter>(GetOwner()))
			{
				const EGlyphAttribute ChargeAttribute = State.ChargeContext.DamageAttribute != EGlyphAttribute::None
					? State.ChargeContext.DamageAttribute
					: EGlyphAttribute::Water;
				GreyVfx::SpawnBurst(GetWorld(), GreyVfx::GetGroundPoint(OwnerCharacter),
					GreyVfx::GetElementColor(ChargeAttribute), 90.f, 0.55f, 0.25f);
			}
		}
		if (State.ChargeGlyph.IsValid() && State.ChargeContext.ChargeContexts.Num() > State.ChargeIndex && IsValid(State.ChargeContext.ChargeContexts[State.ChargeIndex].ChargeMontage)) {
			State.ChargeMontage = MakeWeakObjectPtr<UAnimMontage>(State.ChargeContext.ChargeContexts[State.ChargeIndex].ChargeMontage);
			if (State.ChargeMontage.IsValid())PlayChargeMontage(State.ChargeMontage.Get(), State.ChargeContext.MontageRate);
		}
		State.IndexChangeTime = GetWorld()->GetTimeSeconds();
	}
}

UC_GlyphBase* UC_GlyphInventoryComponent::GetSlotContent(EGlyphType Type)
{
	//M-06：移除调试屏显，只做一次查询
	return SlotContent(0, Type);
}

int32 UC_GlyphInventoryComponent::GetGlyphCount() const
{
	return GlyphInventory.Num();
}

UC_GlyphBase* UC_GlyphInventoryComponent::GetGlyph(int32 Index) const
{
	if (!GlyphInventory.IsValidIndex(Index))return nullptr;
	return GlyphInventory[Index];
}

EGlyphAcquireResult UC_GlyphInventoryComponent::RequestAcquireGlyph(TSubclassOf<UC_GlyphBase> GlyphClass, int32 Level, const TArray<FGlyphAffix>& Affixes)
{
	if (!GlyphClass) {
		UE_LOG(LogGlyph, Warning, TEXT("RequestAcquireGlyph rejected: GlyphClass is null"));
		return EGlyphAcquireResult::Failed;
	}
	if (IsValid(PendingGlyph)) {
		UE_LOG(LogGlyph, Warning, TEXT("RequestAcquireGlyph rejected: pending acquisition from %s is unresolved"),
			*PendingGlyph->GetGlyphID().ToString());
		return EGlyphAcquireResult::Failed;
	}

	const UC_GlyphBase* DefaultGlyph = GlyphClass->GetDefaultObject<UC_GlyphBase>();
	if (!IsValid(DefaultGlyph)) {
		UE_LOG(LogGlyph, Warning, TEXT("RequestAcquireGlyph rejected: failed to get default object (Class=%s)"),
			*GetNameSafe(GlyphClass.Get()));
		return EGlyphAcquireResult::Failed;
	}

	const FName NewGlyphID = DefaultGlyph->GetGlyphID();
	UC_GlyphBase* ExistingGlyph = FindGlyphByID(NewGlyphID);
	UC_GlyphBase* NewGlyph = CreateConfiguredGlyph(GlyphClass, Level, Affixes);
	if (!IsValid(NewGlyph))return EGlyphAcquireResult::Failed;

	//D2-2：重复优先于满库——保留旧或换新都不改变库容数量
	if (IsValid(ExistingGlyph)) {
		PendingGlyph = NewGlyph;
		PendingDuplicateOf = ExistingGlyph;
		PendingReason = EGlyphAcquireResult::PendingDuplicate;
		UE_LOG(LogGlyph, Log, TEXT("Acquire pending (duplicate): ID=%s Level=%d Affixes=%d"),
			*NewGlyphID.ToString(), NewGlyph->CurrentLevel, NewGlyph->Affixes.Num());
		OnGlyphAcquirePending.Broadcast();
		return EGlyphAcquireResult::PendingDuplicate;
	}

	if (GlyphInventory.Num() >= MaxGlyphInventorySize) {
		PendingGlyph = NewGlyph;
		PendingDuplicateOf = nullptr;
		PendingReason = EGlyphAcquireResult::PendingFull;
		UE_LOG(LogGlyph, Log, TEXT("Acquire pending (inventory full): ID=%s Level=%d (%d/%d)"),
			*NewGlyphID.ToString(), NewGlyph->CurrentLevel, GlyphInventory.Num(), MaxGlyphInventorySize);
		OnGlyphAcquirePending.Broadcast();
		return EGlyphAcquireResult::PendingFull;
	}

	GlyphInventory.Add(NewGlyph);
	UE_LOG(LogGlyph, Log, TEXT("Glyph acquired: ID=%s Level=%d Affixes=%d (%d/%d)"),
		*NewGlyphID.ToString(), NewGlyph->CurrentLevel, NewGlyph->Affixes.Num(),
		GlyphInventory.Num(), MaxGlyphInventorySize);
	OnGlyphInventoryChange.Broadcast(true, NewGlyph->GlyphName);
	OnGlyphAcquired.Broadcast(NewGlyph->GetGlyphID(), NewGlyph->CurrentLevel);

	return EGlyphAcquireResult::Added;
}

void UC_GlyphInventoryComponent::ResolvePendingKeepOld()
{
	if (PendingReason != EGlyphAcquireResult::PendingDuplicate || !IsValid(PendingGlyph)) {
		UE_LOG(LogGlyph, Warning, TEXT("ResolvePendingKeepOld ignored: no duplicate pending acquisition"));
		return;
	}

	UC_GlyphBase* OldGlyph = PendingDuplicateOf;
	UC_GlyphBase* NewGlyph = PendingGlyph;

	PendingGlyph = nullptr;
	PendingDuplicateOf = nullptr;
	PendingReason = EGlyphAcquireResult::Failed;

	//旧刻印无效时不应出现（pending 期间禁止移除）；兜底直接丢弃新刻印
	if (!IsValid(OldGlyph) || !GlyphInventory.Contains(OldGlyph)) {
		UE_LOG(LogGlyph, Warning, TEXT("ResolvePendingKeepOld: duplicate target is invalid; dropped new glyph %s"),
			*NewGlyph->GetGlyphID().ToString());
		NewGlyph->MarkAsGarbage();
		OnGlyphAcquireResolved.Broadcast();
		return;
	}

	UE_LOG(LogGlyph, Log, TEXT("Acquire resolved (keep old): ID=%s oldLevel=%d newLevel=%d"),
		*OldGlyph->GetGlyphID().ToString(), OldGlyph->CurrentLevel, NewGlyph->CurrentLevel);
	ConvertGlyphToResonance(NewGlyph, TEXT("duplicate: keep old"));
	NewGlyph->MarkAsGarbage();
	OnGlyphAcquireResolved.Broadcast();
}

void UC_GlyphInventoryComponent::ResolvePendingReplaceOld()
{
	if (PendingReason != EGlyphAcquireResult::PendingDuplicate || !IsValid(PendingGlyph)) {
		UE_LOG(LogGlyph, Warning, TEXT("ResolvePendingReplaceOld ignored: no duplicate pending acquisition"));
		return;
	}

	UC_GlyphBase* OldGlyph = PendingDuplicateOf;
	if (!IsValid(OldGlyph) || !GlyphInventory.Contains(OldGlyph)) {
		UE_LOG(LogGlyph, Warning, TEXT("ResolvePendingReplaceOld rejected: duplicate target is no longer in inventory"));
		return;
	}

	FinishPendingIntoInventory(OldGlyph, true);
}

void UC_GlyphInventoryComponent::ResolvePendingDiscard(UC_GlyphBase* GlyphToDiscard)
{
	if (PendingReason != EGlyphAcquireResult::PendingFull || !IsValid(PendingGlyph)) {
		UE_LOG(LogGlyph, Warning, TEXT("ResolvePendingDiscard ignored: no full-inventory pending acquisition"));
		return;
	}

	if (!IsValid(GlyphToDiscard) || !GlyphInventory.Contains(GlyphToDiscard)) {
		UE_LOG(LogGlyph, Warning, TEXT("ResolvePendingDiscard rejected: target glyph is not in inventory"));
		return;
	}

	FinishPendingIntoInventory(GlyphToDiscard, false);
}

void UC_GlyphInventoryComponent::CancelPendingAcquisition()
{
	//D2-2：重复获取必须二选一，不允许取消
	if (PendingReason != EGlyphAcquireResult::PendingFull || !IsValid(PendingGlyph)) {
		UE_LOG(LogGlyph, Warning, TEXT("CancelPendingAcquisition ignored: no cancellable (full-inventory) pending acquisition"));
		return;
	}

	UE_LOG(LogGlyph, Log, TEXT("Acquire canceled (inventory full): dropped %s"),
		*PendingGlyph->GetGlyphID().ToString());

	UC_GlyphBase* DroppedGlyph = PendingGlyph;
	PendingGlyph = nullptr;
	PendingDuplicateOf = nullptr;
	PendingReason = EGlyphAcquireResult::Failed;
	DroppedGlyph->MarkAsGarbage();
	OnGlyphAcquireResolved.Broadcast();
}

bool UC_GlyphInventoryComponent::IsGlyphInInventory(const UC_GlyphBase* Glyph) const
{
	if (!IsValid(Glyph))return false;

	for (const TObjectPtr<UC_GlyphBase>& Entry : GlyphInventory) {
		if (Entry.Get() == Glyph)return true;
	}
	return false;
}

bool UC_GlyphInventoryComponent::IsGlyphExecuting(const UC_GlyphBase* Glyph) const
{
	if (!IsValid(Glyph))return false;
	for (int32 Index = 0; Index < SlotStateCount; ++Index)
	{
		if (SlotStates[Index].ExecutingGlyph.Get() == Glyph || SlotStates[Index].ChargeGlyph.Get() == Glyph) return true;
	}

	const UGameplayAbility* Ability = Glyph->OwningAbility.Get();
	return IsValid(Ability) && Ability->IsActive();
}

bool UC_GlyphInventoryComponent::CanUpgradeGlyph(const UC_GlyphBase* Glyph) const
{
	if (!IsGlyphInInventory(Glyph))return false;
	if (Cast<UC_FusedGlyph>(Glyph))return false;
	return Glyph->CurrentLevel < FMath::Max(1, Glyph->MaxLevel);
}

bool UC_GlyphInventoryComponent::UpgradeGlyph(UC_GlyphBase* TargetGlyph)
{
	if (!CanUpgradeGlyph(TargetGlyph)) {
		UE_LOG(LogGlyph, Warning, TEXT("UpgradeGlyph rejected: %s (missing, fused, or max level)"),
			IsValid(TargetGlyph) ? *TargetGlyph->GetGlyphID().ToString() : TEXT("null"));
		return false;
	}

	const int32 OldLevel = TargetGlyph->CurrentLevel;
	TargetGlyph->CurrentLevel = FMath::Min(TargetGlyph->MaxLevel, TargetGlyph->CurrentLevel + 1);
	UE_LOG(LogGlyph, Log, TEXT("Glyph upgraded: ID=%s Lv%d -> Lv%d"),
		*TargetGlyph->GetGlyphID().ToString(), OldLevel, TargetGlyph->CurrentLevel);
	return true;
}

bool UC_GlyphInventoryComponent::CanFuseGlyphs(const UC_GlyphBase* MainGlyph, const UC_GlyphBase* SecondaryGlyph, FString& OutReason) const
{
	auto Reject = [&OutReason](const TCHAR* Reason) {
		OutReason = Reason;
		return false;
	};

	if (!IsValid(MainGlyph) || !IsValid(SecondaryGlyph))return Reject(TEXT("需要两枚有效刻印"));
	if (MainGlyph == SecondaryGlyph)return Reject(TEXT("需要两枚不同的刻印"));
	if (!IsGlyphInInventory(MainGlyph) || !IsGlyphInInventory(SecondaryGlyph))return Reject(TEXT("刻印必须在库容中"));
	if (Cast<UC_FusedGlyph>(MainGlyph) || Cast<UC_FusedGlyph>(SecondaryGlyph))return Reject(TEXT("融合刻印不能再次融合"));
	if (MainGlyph->CurrentLevel != SecondaryGlyph->CurrentLevel)return Reject(TEXT("需要相同等级的刻印"));
	if (IsValid(PendingGlyph))return Reject(TEXT("有未处理的刻印获取"));
	if (IsGlyphExecuting(MainGlyph) || IsGlyphExecuting(SecondaryGlyph))return Reject(TEXT("执行中/蓄力中的刻印不能融合"));

	OutReason.Reset();
	return true;
}

UC_GlyphBase* UC_GlyphInventoryComponent::FuseGlyphs(UC_GlyphBase* MainGlyph, UC_GlyphBase* SecondaryGlyph)
{
	FString Reason;
	if (!CanFuseGlyphs(MainGlyph, SecondaryGlyph, Reason)) {
		UE_LOG(LogGlyph, Warning, TEXT("FuseGlyphs rejected: %s"), *Reason);
		return nullptr;
	}

	//D2-3：局部快照；两枚源移除后创建失败则恢复
	FGlyphInventorySnapshot Snapshot;
	SaveInventorySnapshot(Snapshot);

	const EGlyphType MainOldType = MainGlyph->GlyphType;
	const EGlyphType SecondaryOldType = SecondaryGlyph->GlyphType;

	UnbindGlyph();

	GlyphInventory.RemoveSingle(MainGlyph);
	GlyphInventory.RemoveSingle(SecondaryGlyph);

	UC_FusedGlyph* Fused = NewObject<UC_FusedGlyph>(this);
	if (!IsValid(Fused)) {
		RestoreInventorySnapshot(Snapshot);
		BindGlyph();
		UE_LOG(LogGlyph, Error, TEXT("FuseGlyphs failed: could not create fused glyph instance"));
		return nullptr;
	}

	//D2-3：等级/词条/三套配置继承主源；组合 ID；不可升级
	const FString FusedID = FString::Printf(TEXT("%s+%s"),
		*MainGlyph->GetGlyphID().ToString(), *SecondaryGlyph->GetGlyphID().ToString());
	Fused->MainGlyph = MainGlyph;
	Fused->SecondaryGlyph = SecondaryGlyph;
	Fused->GlyphName = FName(*FusedID);
	Fused->GlyphID = Fused->GlyphName;
	Fused->GlyphAttribute = MainGlyph->GlyphAttribute;
	Fused->MaxLevel = FMath::Max(1, MainGlyph->CurrentLevel);
	Fused->CurrentLevel = MainGlyph->CurrentLevel;
	Fused->Affixes = MainGlyph->Affixes;
	Fused->AttackConfiguration = MainGlyph->AttackConfiguration;
	Fused->SkillConfiguration = MainGlyph->SkillConfiguration;
	Fused->MoveConfiguration = MainGlyph->MoveConfiguration;
	Fused->GlyphType = EGlyphType::None;

	if (MainOldType != EGlyphType::None)SlotContent(1, MainOldType);
	if (SecondaryOldType != EGlyphType::None)SlotContent(1, SecondaryOldType);
	MainGlyph->GlyphType = EGlyphType::None;
	SecondaryGlyph->GlyphType = EGlyphType::None;

	GlyphInventory.Add(Fused);

	BindGlyph();

	if (MainOldType != EGlyphType::None)OnGlyphTypeChange.Broadcast(EGlyphType::None, MainGlyph->GlyphName, MainOldType);
	if (SecondaryOldType != EGlyphType::None)OnGlyphTypeChange.Broadcast(EGlyphType::None, SecondaryGlyph->GlyphName, SecondaryOldType);
	OnGlyphInventoryChange.Broadcast(false, MainGlyph->GlyphName);
	OnGlyphInventoryChange.Broadcast(false, SecondaryGlyph->GlyphName);
	OnGlyphInventoryChange.Broadcast(true, Fused->GlyphName);
	OnGlyphAcquired.Broadcast(Fused->GetGlyphID(), Fused->CurrentLevel);

	UE_LOG(LogGlyph, Log, TEXT("Glyphs fused: %s + %s -> %s (Level=%d, inventory=%d/%d)"),
		*MainGlyph->GetGlyphID().ToString(), *SecondaryGlyph->GetGlyphID().ToString(),
		*Fused->GetGlyphID().ToString(), Fused->CurrentLevel,
		GlyphInventory.Num(), MaxGlyphInventorySize);

	return Fused;
}

void UC_GlyphInventoryComponent::CaptureCurrentPreset(FGlyphSlotPreset& OutPreset)
{
	OutPreset = FGlyphSlotPreset();
	OutPreset.bSaved = true;

	const EGlyphType SlotTypes[] = {
		EGlyphType::AttackBase, EGlyphType::AttackVariant,
		EGlyphType::SkillBase, EGlyphType::SkillVariant,
		EGlyphType::MoveBase, EGlyphType::MoveVariant
	};

	for (EGlyphType SlotType : SlotTypes)
	{
		UC_GlyphBase* Content = SlotContent(0, SlotType);
		FGlyphPresetSlot& Entry = OutPreset.Slots[static_cast<int32>(SlotType)];
		Entry.Glyph = Content;
		Entry.bWasOccupied = IsValid(Content);
	}
}

bool UC_GlyphInventoryComponent::SavePreset()
{
	//D2-5：再次保存直接覆盖；仅捕获引用，不改变当前槽位
	CaptureCurrentPreset(Preset);

	int32 OccupiedCount = 0;
	for (const FGlyphPresetSlot& Entry : Preset.Slots)
	{
		if (Entry.bWasOccupied)++OccupiedCount;
	}

	UE_LOG(LogGlyph, Log, TEXT("Preset saved: Slots=%d/6"), OccupiedCount);
	OnGlyphPresetChanged.Broadcast();
	return true;
}

bool UC_GlyphInventoryComponent::ValidatePreset(FString& OutReason) const
{
	OutReason.Reset();

	const EGlyphType SlotTypes[] = {
		EGlyphType::AttackBase, EGlyphType::AttackVariant,
		EGlyphType::SkillBase, EGlyphType::SkillVariant,
		EGlyphType::MoveBase, EGlyphType::MoveVariant
	};

	TSet<const UC_GlyphBase*> SeenGlyphs;
	for (EGlyphType SlotType : SlotTypes)
	{
		const FGlyphPresetSlot& Entry = Preset.Slots[static_cast<int32>(SlotType)];
		if (!Entry.bWasOccupied)continue;

		const UC_GlyphBase* Glyph = Entry.Glyph.Get();
		if (!IsValid(Glyph))
		{
			OutReason = TEXT("预设中的刻印已失效（已销毁）");
			return false;
		}

		//融合源仍可能有效但已不在库容；舍弃/清除同样在此拒绝
		if (!IsGlyphInInventory(Glyph))
		{
			OutReason = FString::Printf(TEXT("预设中的刻印 %s 已不在库容（可能被融合或舍弃）"),
				*Glyph->GetGlyphID().ToString());
			return false;
		}

		if (SeenGlyphs.Contains(Glyph))
		{
			OutReason = FString::Printf(TEXT("预设中刻印 %s 占用了多个槽位"),
				*Glyph->GetGlyphID().ToString());
			return false;
		}
		SeenGlyphs.Add(Glyph);
	}

	//融合刻印可放本位/变位，也可与同槽另一枚变位共存（不再限制变位位必须为空）
	return true;
}

double UC_GlyphInventoryComponent::GetPresetNowSeconds() const
{
	if (const UWorld* World = GetWorld())
	{
		return World->GetTimeSeconds();
	}

	//自动化测试中的库存没有世界；用平台时间保证冷却仍可验证
	return FPlatformTime::Seconds();
}

float UC_GlyphInventoryComponent::GetPresetCooldownRemaining() const
{
	if (PresetCooldownSeconds <= 0.f || PresetCooldownEndTime <= 0.0)return 0.f;

	const double Remaining = PresetCooldownEndTime - GetPresetNowSeconds();
	return static_cast<float>(FMath::Max(0.0, Remaining));
}

bool UC_GlyphInventoryComponent::CanApplyPreset(FString& OutReason) const
{
	if (!Preset.bSaved)
	{
		OutReason = TEXT("尚未保存预设");
		return false;
	}

	const float Remaining = GetPresetCooldownRemaining();
	if (Remaining > 0.f)
	{
		OutReason = FString::Printf(TEXT("瞬切冷却中：%.1f 秒"), Remaining);
		return false;
	}

	return ValidatePreset(OutReason);
}

bool UC_GlyphInventoryComponent::ApplyPreset(FString& OutReason)
{
	if (!CanApplyPreset(OutReason))
	{
		UE_LOG(LogGlyph, Warning, TEXT("ApplyPreset rejected: %s"), *OutReason);
		return false;
	}

	OutReason.Reset();

	const EGlyphType SlotTypes[] = {
		EGlyphType::AttackBase, EGlyphType::AttackVariant,
		EGlyphType::SkillBase, EGlyphType::SkillVariant,
		EGlyphType::MoveBase, EGlyphType::MoveVariant
	};

	TMap<UC_GlyphBase*, EGlyphType> OldTypes;
	for (const TObjectPtr<UC_GlyphBase>& Glyph : GlyphInventory)
	{
		if (IsValid(Glyph))OldTypes.Add(Glyph.Get(), Glyph->GlyphType);
	}

	//D2-5：校验在修改之前完成；保存快照用于异常路径回滚
	FGlyphInventorySnapshot Snapshot;
	SaveInventorySnapshot(Snapshot);

	TArray<TPair<EGlyphType, UC_GlyphBase*>> Assignment;
	for (EGlyphType SlotType : SlotTypes)
	{
		const FGlyphPresetSlot& Entry = Preset.Slots[static_cast<int32>(SlotType)];
		if (!Entry.bWasOccupied)continue;

		UC_GlyphBase* Glyph = Entry.Glyph.Get();
		if (!IsValid(Glyph))
		{
			RestoreInventorySnapshot(Snapshot);
			OutReason = TEXT("预设中的刻印在应用前失效");
			return false;
		}
		Assignment.Emplace(SlotType, Glyph);
	}

	UnbindGlyph();

	//清空全部 6 槽并重置库容内刻印的放置位，再原子写入预设
	for (EGlyphType SlotType : SlotTypes)SlotContent(1, SlotType);
	for (const TObjectPtr<UC_GlyphBase>& Glyph : GlyphInventory)
	{
		if (IsValid(Glyph))Glyph->GlyphType = EGlyphType::None;
	}
	for (const TPair<EGlyphType, UC_GlyphBase*>& Pair : Assignment)
	{
		SlotContent(2, Pair.Key, Pair.Value);
		Pair.Value->GlyphType = Pair.Key;
	}

	BindGlyph();

	int32 ChangedCount = 0;
	for (const TObjectPtr<UC_GlyphBase>& Glyph : GlyphInventory)
	{
		if (!IsValid(Glyph))continue;

		const EGlyphType OldType = OldTypes.FindRef(Glyph.Get());
		const EGlyphType NewType = Glyph->GlyphType;
		if (OldType == NewType)continue;

		OnGlyphTypeChange.Broadcast(NewType, Glyph->GlyphName, OldType);
		++ChangedCount;
	}

	PresetCooldownEndTime = GetPresetNowSeconds() + FMath::Max(0.f, PresetCooldownSeconds);
	OnGlyphPresetChanged.Broadcast();

	UE_LOG(LogGlyph, Log, TEXT("Preset applied: Slots=%d ChangedGlyphs=%d Cooldown=%.1fs"),
		Assignment.Num(), ChangedCount, PresetCooldownSeconds);
	return true;
}

bool UC_GlyphInventoryComponent::QuickSwitchPreset(FString& OutReason)
{
	OutReason.Reset();

	//尚无预设：按 Q 先把当前搭配保存为瞬切（不切换、不触发冷却）
	if (!Preset.bSaved)
	{
		SavePreset();
		UE_LOG(LogGlyph, Log, TEXT("QuickSwitch: no saved preset; saved current loadout as preset only"));
		return true;
	}

	if (!CanApplyPreset(OutReason))
	{
		UE_LOG(LogGlyph, Warning, TEXT("QuickSwitch rejected: %s"), *OutReason);
		return false;
	}

	//把当前 6 槽写回预设，并应用原预设（当前 ↔ 预设 互换）
	FGlyphSlotPreset CurrentSnapshot;
	CaptureCurrentPreset(CurrentSnapshot);

	if (!ApplyPreset(OutReason))
	{
		UE_LOG(LogGlyph, Warning, TEXT("QuickSwitch failed to apply preset: %s"), *OutReason);
		return false;
	}

	Preset = CurrentSnapshot;
	OnGlyphPresetChanged.Broadcast();

	UE_LOG(LogGlyph, Log, TEXT("QuickSwitch: swapped current loadout with preset (cooldown=%.1fs)"), PresetCooldownSeconds);
	return true;
}

UC_GlyphBase* UC_GlyphInventoryComponent::GetPresetSlotContent(EGlyphType Type) const
{
	const int32 Index = static_cast<int32>(Type);
	if (!Preset.bSaved || Index < 0 || Index >= UE_ARRAY_COUNT(Preset.Slots))return nullptr;

	const FGlyphPresetSlot& Entry = Preset.Slots[Index];
	return Entry.bWasOccupied ? Entry.Glyph.Get() : nullptr;
}

void UC_GlyphInventoryComponent::FinishPendingIntoInventory(UC_GlyphBase* OldGlyph, bool bReplaceOld)
{
	UC_GlyphBase* NewGlyph = PendingGlyph;
	if (!IsValid(NewGlyph))return;

	//D2-2：局部快照；失败路径恢复，不建通用事务框架
	FGlyphInventorySnapshot Snapshot;
	SaveInventorySnapshot(Snapshot);

	const EGlyphType OldType = IsValid(OldGlyph) ? OldGlyph->GlyphType : EGlyphType::None;

	//正在执行（含蓄力 / 引导）的旧刻印先打断：结束其所在槽位的 Ability 并清理时间轴 / 计时器；
	//否则替换后该槽 Ability 仍处于 Active，永远不会结束
	if (IsValid(OldGlyph) && IsGlyphExecuting(OldGlyph)) {
		UE_LOG(LogGlyph, Log, TEXT("Pending resolution: interrupting executing glyph %s (ID=%s)"),
			*GetNameSafe(OldGlyph), *OldGlyph->GetGlyphID().ToString());
		OldGlyph->InterruptExecution();
	}

	UnbindGlyph();

	if (IsValid(OldGlyph)) {
		if (!GlyphInventory.RemoveSingle(OldGlyph)) {
			RestoreInventorySnapshot(Snapshot);
			BindGlyph();
			UE_LOG(LogGlyph, Warning, TEXT("Pending resolution aborted: old glyph %s was not in inventory"),
				*OldGlyph->GetGlyphID().ToString());
			return;
		}
		if (OldType != EGlyphType::None)SlotContent(1, OldType);
	}

	GlyphInventory.Add(NewGlyph);

	PendingGlyph = nullptr;
	PendingDuplicateOf = nullptr;
	PendingReason = EGlyphAcquireResult::Failed;

	BindGlyph();

	const FString OldGlyphID = IsValid(OldGlyph) ? OldGlyph->GetGlyphID().ToString() : FString(TEXT("None"));
	UE_LOG(LogGlyph, Log, TEXT("Acquire resolved (%s): newID=%s Level=%d, oldID=%s"),
		bReplaceOld ? TEXT("replace") : TEXT("discard"),
		*NewGlyph->GetGlyphID().ToString(), NewGlyph->CurrentLevel, *OldGlyphID);

	if (IsValid(OldGlyph)) {
		OldGlyph->GlyphType = EGlyphType::None;
		if (OldType != EGlyphType::None)OnGlyphTypeChange.Broadcast(EGlyphType::None, OldGlyph->GlyphName, OldType);
		OnGlyphInventoryChange.Broadcast(false, OldGlyph->GlyphName);
		ConvertGlyphToResonance(OldGlyph, bReplaceOld ? TEXT("duplicate: replace old") : TEXT("full: discard"));
		OldGlyph->MarkAsGarbage();
	}

	OnGlyphInventoryChange.Broadcast(true, NewGlyph->GlyphName);
	OnGlyphAcquired.Broadcast(NewGlyph->GetGlyphID(), NewGlyph->CurrentLevel);
	OnGlyphAcquireResolved.Broadcast();
}

UC_GlyphBase* UC_GlyphInventoryComponent::FindGlyphByID(FName GlyphID) const
{
	for (const TObjectPtr<UC_GlyphBase>& Glyph : GlyphInventory) {
		if (IsValid(Glyph) && Glyph->GetGlyphID() == GlyphID)return Glyph;
	}
	return nullptr;
}

UC_GlyphBase* UC_GlyphInventoryComponent::CreateConfiguredGlyph(TSubclassOf<UC_GlyphBase> GlyphClass, int32 Level, const TArray<FGlyphAffix>& Affixes)
{
	UC_GlyphBase* Glyph = CreateGlyphInstance(GlyphClass);
	if (!IsValid(Glyph))return nullptr;

	Glyph->CurrentLevel = FMath::Clamp(Level, 1, FMath::Max(1, Glyph->MaxLevel));
	Glyph->Affixes = Affixes;
	Glyph->GlyphType = EGlyphType::None;
	return Glyph;
}

void UC_GlyphInventoryComponent::SaveInventorySnapshot(FGlyphInventorySnapshot& OutSnapshot) const
{
	OutSnapshot.Inventory = GlyphInventory;

	OutSnapshot.GlyphTypes.Reset();
	OutSnapshot.GlyphTypes.Reserve(GlyphInventory.Num());
	for (const TObjectPtr<UC_GlyphBase>& Glyph : GlyphInventory) {
		OutSnapshot.GlyphTypes.Add(IsValid(Glyph) ? Glyph->GlyphType : EGlyphType::None);
	}

	OutSnapshot.AttackSlot = AttackSlot;
	OutSnapshot.SkillSlot = SkillSlot;
	OutSnapshot.MoveSlot = MoveSlot;
}

void UC_GlyphInventoryComponent::RestoreInventorySnapshot(const FGlyphInventorySnapshot& Snapshot)
{
	GlyphInventory = Snapshot.Inventory;

	const int32 TypeCount = FMath::Min(Snapshot.GlyphTypes.Num(), GlyphInventory.Num());
	for (int32 Index = 0; Index < TypeCount; ++Index) {
		if (IsValid(GlyphInventory[Index]))GlyphInventory[Index]->GlyphType = Snapshot.GlyphTypes[Index];
	}

	AttackSlot = Snapshot.AttackSlot;
	SkillSlot = Snapshot.SkillSlot;
	MoveSlot = Snapshot.MoveSlot;
}

void UC_GlyphInventoryComponent::ConvertGlyphToResonance(UC_GlyphBase* Glyph, const TCHAR* Reason)
{
	if (!IsValid(Glyph))return;

	//融合刻印按主源 + 副源各 +1（与游戏结束结算口径一致；普通刻印记自身 ID）
	TArray<FName> ResonanceIDs;
	if (const UC_FusedGlyph* Fused = Cast<UC_FusedGlyph>(Glyph))
	{
		if (IsValid(Fused->MainGlyph))ResonanceIDs.Add(Fused->MainGlyph->GetGlyphID());
		if (IsValid(Fused->SecondaryGlyph))ResonanceIDs.Add(Fused->SecondaryGlyph->GetGlyphID());
	}
	else
	{
		ResonanceIDs.Add(Glyph->GetGlyphID());
	}

	for (const FName& GlyphID : ResonanceIDs)
	{
		if (GlyphID.IsNone())continue;

		UE_LOG(LogGlyph, Log, TEXT("Glyph converted to resonance: ID=%s Reason=%s%s"),
			*GlyphID.ToString(), Reason, ResonanceIDs.Num() > 1 ? TEXT(" (fused source)") : TEXT(""));

		//D2-4：只在主动放弃路径计入跨局元进度；测试环境无世界/GameMode 时跳过
		if (UWorld* World = GetWorld())
		{
			if (AC_GameMode* GameMode = Cast<AC_GameMode>(World->GetAuthGameMode()))
			{
				GameMode->AddResonance(GlyphID, 1);
			}
		}

		OnGlyphResonance.Broadcast(GlyphID, 1);
	}
}

void UC_GlyphInventoryComponent::ClearPendingAcquisition()
{
	if (IsValid(PendingGlyph))PendingGlyph->MarkAsGarbage();
	PendingGlyph = nullptr;
	PendingDuplicateOf = nullptr;
	PendingReason = EGlyphAcquireResult::Failed;
}

UC_GlyphBase* UC_GlyphInventoryComponent::CreateGlyphInstance(TSubclassOf<UC_GlyphBase> GlyphClass)
{
	if (!GlyphClass)return nullptr;
	UC_GlyphBase* Glyph = NewObject<UC_GlyphBase>(this, GlyphClass);
	if (!IsValid(Glyph))return nullptr;
	return Glyph;
}

UC_GlyphBase* UC_GlyphInventoryComponent::GetOrCreateDefaultGlyph(EGlyphType SlotType)
{
	if (SlotType != EGlyphType::AttackBase && SlotType != EGlyphType::MoveBase)return nullptr;

	//D0-5：普攻/位移各缓存一个实例，创建后不随槽位变化销毁
	TObjectPtr<UC_GlyphBase>* CachedGlyph = (SlotType == EGlyphType::AttackBase) ? &DefaultAttackGlyph : &DefaultMoveGlyph;
	if (IsValid(*CachedGlyph))return *CachedGlyph;

	if (!DefaultGlyphClass) {
		UE_LOG(LogGlyph, Warning, TEXT("Default glyph unavailable: DefaultGlyphClass is not set (SlotType=%d)"), static_cast<int32>(SlotType));
		return nullptr;
	}

	UC_GlyphBase* NewGlyph = CreateGlyphInstance(DefaultGlyphClass);
	if (!IsValid(NewGlyph)) {
		UE_LOG(LogGlyph, Warning, TEXT("Default glyph unavailable: failed to create instance (Class=%s)"), *GetNameSafe(DefaultGlyphClass.Get()));
		return nullptr;
	}

	NewGlyph->GlyphType = SlotType;
	NewGlyph->CurrentLevel = 1;
	*CachedGlyph = NewGlyph;
	UE_LOG(LogGlyph, Verbose, TEXT("Default glyph created: SlotType=%d Class=%s"), static_cast<int32>(SlotType), *GetNameSafe(DefaultGlyphClass.Get()));
	return NewGlyph;
}

void UC_GlyphInventoryComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!IsValid(GetWorld()))return;

	//12 枚：蓄力按槽推进
	for (int32 Index = 0; Index < SlotStateCount; ++Index)
	{
		TickChargeForSlot(SlotStates[Index]);
	}
}

//---- 12 枚：槽状态下标 ----

bool UC_GlyphInventoryComponent::IsValidSlotStateIndex(EGlyphType SlotType)
{
	const int32 Index = static_cast<int32>(SlotType);
	return Index >= 0 && Index < SlotStateCount;
}

//---- 12 枚：输入管线（§3.4）----

bool UC_GlyphInventoryComponent::HandleSlotInputPressed(EGlyphType SlotType)
{
	if (!IsValidSlotStateIndex(SlotType)) return false;
	FGlyphSlotRuntimeState& State = SlotStates[static_cast<int32>(SlotType)];
	UWorld* World = GetWorld();

	//记录按下状态（按住不自动连发；转场/菜单/死亡吞掉的按下不走这里）
	State.bInputHeld = true;
	State.InputPressedTime = IsValid(World) ? World->GetTimeSeconds() : 0.0;

	//1. 该槽有未过期输入窗口 → 触发回调并消费本次按下
	if (State.bWindowOpen)
	{
		const double Now = IsValid(World) ? World->GetTimeSeconds() : 0.0;
		if (Now <= State.WindowExpireTime)
		{
			TFunction<void(int32)> Callback = MoveTemp(State.WindowCallback);
			const int32 StageIndex = State.WindowStageIndex;
			State.bWindowOpen = false;
			State.WindowCallback = nullptr;
			//记录已消费窗口：同刻印同槽回调内重开窗口时 StageIndex +1（多段输入）
			State.LastClosedWindowOwner = State.WindowOwnerGlyph;
			State.LastClosedStageIndex = StageIndex;
			State.WindowOwnerGlyph = nullptr;
			if (Callback) Callback(StageIndex);
			return true;
		}
		//过期：按下时懒判定并关闭
		State.bWindowOpen = false;
		State.WindowCallback = nullptr;
		State.WindowOwnerGlyph = nullptr;
	}

	//2. 该槽有执行中刻印 → 执行中按下钩子
	if (UC_GlyphBase* ExecutingGlyph = State.ExecutingGlyph.Get())
	{
		ExecutingGlyph->OnSlotInputPressed(SlotType);
		return true;
	}

	//3. 都没有 → 返回 false，由 Controller 照旧激活 Ability
	return false;
}

void UC_GlyphInventoryComponent::HandleSlotInputReleased(EGlyphType SlotType)
{
	if (!IsValidSlotStateIndex(SlotType)) return;
	FGlyphSlotRuntimeState& State = SlotStates[static_cast<int32>(SlotType)];

	const bool bWasHeld = State.bInputHeld;
	State.bInputHeld = false;
	State.InputPressedTime = -1.0;
	//被转场/菜单/死亡吞掉的按下不触发松开
	if (!bWasHeld) return;

	//1. 该槽正在蓄力 → 现有蓄力结算并激活
	if (State.ChargeGlyph.IsValid() && State.ChargeIndex != -1)
	{
		ReleaseChargeForSlot(State);
		return;
	}

	//2. 该槽有执行中刻印 → 松开钩子（岩片普攻松开 → 盾击）
	if (UC_GlyphBase* ExecutingGlyph = State.ExecutingGlyph.Get())
	{
		ExecutingGlyph->OnSlotInputReleased(SlotType);
	}
	//3. 被窗口消费过的按下且无执行中刻印 → 空操作
}

bool UC_GlyphInventoryComponent::IsSlotInputHeld(EGlyphType SlotType) const
{
	if (!IsValidSlotStateIndex(SlotType)) return false;
	return SlotStates[static_cast<int32>(SlotType)].bInputHeld;
}

float UC_GlyphInventoryComponent::GetSlotHeldDuration(EGlyphType SlotType) const
{
	if (!IsValidSlotStateIndex(SlotType)) return 0.f;
	const FGlyphSlotRuntimeState& State = SlotStates[static_cast<int32>(SlotType)];
	if (!State.bInputHeld) return 0.f;
	const UWorld* World = GetWorld();
	if (!IsValid(World)) return 0.f;
	return static_cast<float>(FMath::Max(0.0, World->GetTimeSeconds() - State.InputPressedTime));
}

//---- 灰盒美术（§8.1 D2）：蓄力只读查询 ----

bool UC_GlyphInventoryComponent::IsCharging() const
{
	for (int32 Index = 0; Index < SlotStateCount; ++Index)
	{
		const FGlyphSlotRuntimeState& State = SlotStates[Index];
		if (State.ChargeGlyph.IsValid() && State.ChargeIndex != -1) return true;
	}
	return false;
}

UC_GlyphBase* UC_GlyphInventoryComponent::GetChargingGlyph() const
{
	for (int32 Index = 0; Index < SlotStateCount; ++Index)
	{
		const FGlyphSlotRuntimeState& State = SlotStates[Index];
		if (State.ChargeGlyph.IsValid() && State.ChargeIndex != -1) return State.ChargeGlyph.Get();
	}
	return nullptr;
}

float UC_GlyphInventoryComponent::GetChargeProgress01() const
{
	const UWorld* World = GetWorld();
	if (!IsValid(World)) return 0.f;
	const float Now = World->GetTimeSeconds();

	for (int32 Index = 0; Index < SlotStateCount; ++Index)
	{
		const FGlyphSlotRuntimeState& State = SlotStates[Index];
		if (!State.ChargeGlyph.IsValid() || State.ChargeIndex == -1) continue;

		//总蓄力时长 = 各段 ChargeTime 之和（已按 MontageRate 缩放）；进度 = 已蓄时长 / 总时长
		float TotalTime = 0.f;
		for (const FGlyphChargeContext& ChargeContext : State.ChargeContext.ChargeContexts)
		{
			TotalTime += ChargeContext.ChargeTime;
		}
		if (TotalTime <= 0.f) return 0.f;
		return FMath::Clamp((Now - State.ChargeStartTime) / TotalTime, 0.f, 1.f);
	}
	return 0.f;
}

bool UC_GlyphInventoryComponent::OpenInputWindow(EGlyphType SlotType, UC_GlyphBase* OwnerGlyph, float Duration, TFunction<void(int32 StageIndex)> OnTriggered)
{
	if (!IsValidSlotStateIndex(SlotType) || !IsValid(OwnerGlyph) || Duration <= 0.f) return false;
	UWorld* World = GetWorld();
	if (!IsValid(World)) return false;

	FGlyphSlotRuntimeState& State = SlotStates[static_cast<int32>(SlotType)];
	const bool bWasOpen = State.bWindowOpen;

	//回调内重开（上一窗口刚被消费）：同刻印同槽 StageIndex +1；其余从 0 开始
	const bool bContinuing = !bWasOpen
		&& State.LastClosedWindowOwner.Get() == OwnerGlyph
		&& State.LastClosedStageIndex >= 0;
	const int32 NextStageIndex = bContinuing ? State.LastClosedStageIndex + 1 : 0;
	//消费掉“刚关闭窗口”记录：后续非回调重开的窗口重新从 0 开始
	State.LastClosedWindowOwner = nullptr;
	State.LastClosedStageIndex = -1;

	State.bWindowOpen = true;
	State.WindowExpireTime = World->GetTimeSeconds() + Duration;
	State.WindowOwnerGlyph = OwnerGlyph;
	State.WindowCallback = MoveTemp(OnTriggered);
	State.WindowStageIndex = NextStageIndex;
	return true;
}

void UC_GlyphInventoryComponent::CloseInputWindow(EGlyphType SlotType)
{
	if (!IsValidSlotStateIndex(SlotType)) return;
	FGlyphSlotRuntimeState& State = SlotStates[static_cast<int32>(SlotType)];
	State.bWindowOpen = false;
	State.WindowCallback = nullptr;
	State.WindowOwnerGlyph = nullptr;
	State.LastClosedWindowOwner = nullptr;
	State.LastClosedStageIndex = -1;
}

void UC_GlyphInventoryComponent::CloseInputWindowsOwnedBy(const UC_GlyphBase* OwnerGlyph)
{
	for (int32 Index = 0; Index < SlotStateCount; ++Index)
	{
		FGlyphSlotRuntimeState& State = SlotStates[Index];
		if (State.WindowOwnerGlyph.Get() == OwnerGlyph)
		{
			State.bWindowOpen = false;
			State.WindowCallback = nullptr;
			State.WindowOwnerGlyph = nullptr;
		}
		if (State.LastClosedWindowOwner.Get() == OwnerGlyph)
		{
			State.LastClosedWindowOwner = nullptr;
			State.LastClosedStageIndex = -1;
		}
	}
}

UC_GlyphBase* UC_GlyphInventoryComponent::GetExecutingGlyph(EGlyphType SlotType) const
{
	if (!IsValidSlotStateIndex(SlotType)) return nullptr;
	return SlotStates[static_cast<int32>(SlotType)].ExecutingGlyph.Get();
}

void UC_GlyphInventoryComponent::NotifyAbilityEnded(UGameplayAbility* Ability)
{
	if (!IsValid(Ability)) return;

	for (int32 Index = 0; Index < SlotStateCount; ++Index)
	{
		FGlyphSlotRuntimeState& State = SlotStates[Index];
		if (State.ExecutingAbility.Get() != Ability) continue;

		UC_GlyphBase* ExecutingGlyph = State.ExecutingGlyph.Get();

		//蓄力中断
		if (State.ChargeGlyph.IsValid())
		{
			if (State.ChargeIndex != -1) AbortChargeForSlot(State);
			State.ChargeGlyph = nullptr;
			State.ChargeIndex = -1;
		}

		//关闭该槽输入窗口
		State.bWindowOpen = false;
		State.WindowCallback = nullptr;
		State.WindowOwnerGlyph = nullptr;
		State.LastClosedWindowOwner = nullptr;
		State.LastClosedStageIndex = -1;

		State.ExecutingGlyph = nullptr;
		State.ExecutingAbility = nullptr;

		//执行刻印清理（时间轴 / 计时器 / 输入窗口 / 受击回调 / ... + OnExecutionEnded）
		if (IsValid(ExecutingGlyph))
		{
			ExecutingGlyph->CleanupExecution();
		}
		break;
	}
}

void UC_GlyphInventoryComponent::HandleOwnerDamagedInterrupt()
{
	//受击中断：收集后统一触发，避免 InterruptExecution 清理槽位状态时打断迭代
	TArray<UC_GlyphBase*> InterruptGlyphs;
	for (int32 Index = 0; Index < SlotStateCount; ++Index)
	{
		UC_GlyphBase* ExecutingGlyph = SlotStates[Index].ExecutingGlyph.Get();
		if (IsValid(ExecutingGlyph) && ExecutingGlyph->bInterruptOnDamaged)
		{
			InterruptGlyphs.AddUnique(ExecutingGlyph);
		}
	}
	for (UC_GlyphBase* Glyph : InterruptGlyphs)
	{
		Glyph->InterruptExecution();
	}
}

UC_GlyphBase* UC_GlyphInventoryComponent::SlotContent(int Operation, EGlyphType Type, UC_GlyphBase* TargetGlyph)
{
	UC_GlyphBase* Glyph = nullptr;
	switch (Type) {
	case EGlyphType::AttackBase:
		if(AttackSlot[0].IsValid())Glyph = AttackSlot[0].Get();
		if(Operation == 1)AttackSlot[0] = nullptr;
		if(Operation == 2)AttackSlot[0] = TWeakObjectPtr<UC_GlyphBase>(TargetGlyph);
		break;
	case EGlyphType::AttackVariant:
		if(AttackSlot[1].IsValid())Glyph = AttackSlot[1].Get();
		if (Operation == 1)AttackSlot[1] = nullptr;
		if (Operation == 2)AttackSlot[1] = TWeakObjectPtr<UC_GlyphBase>(TargetGlyph);
		break;
	case EGlyphType::SkillBase:
		if(SkillSlot[0].IsValid())Glyph = SkillSlot[0].Get();
		if (Operation == 1)SkillSlot[0] = nullptr;
		if (Operation == 2)SkillSlot[0] = TWeakObjectPtr<UC_GlyphBase>(TargetGlyph);
		break;
	case EGlyphType::SkillVariant:
		if(SkillSlot[1].IsValid())Glyph = SkillSlot[1].Get();
		if (Operation == 1)SkillSlot[1] = nullptr;
		if (Operation == 2)SkillSlot[1] = TWeakObjectPtr<UC_GlyphBase>(TargetGlyph);
		break;
	case EGlyphType::MoveBase:
		if(MoveSlot[0].IsValid())Glyph = MoveSlot[0].Get();
		if (Operation == 1)MoveSlot[0] = nullptr;
		if (Operation == 2)MoveSlot[0] = TWeakObjectPtr<UC_GlyphBase>(TargetGlyph);
		break;
	case EGlyphType::MoveVariant:
		if(MoveSlot[1].IsValid())Glyph = MoveSlot[1].Get();
		if (Operation == 1)MoveSlot[1] = nullptr;
		if (Operation == 2)MoveSlot[1] = TWeakObjectPtr<UC_GlyphBase>(TargetGlyph);
		break;
	default:break;
	}
	return Glyph;
}

UC_GlyphInventoryComponent::FGlyphSlotRouting UC_GlyphInventoryComponent::ResolveSlotRouting(UC_GlyphBase* BaseGlyph, UC_GlyphBase* VariantGlyph) const
{
	FGlyphSlotRouting Routing;
	if (!IsValid(BaseGlyph))return Routing;

	//作为本位：普通本位执行自身；融合本位执行主源（单元1）并绑定副源（单元2）变位
	if (UC_FusedGlyph* FusedBase = Cast<UC_FusedGlyph>(BaseGlyph))
	{
		if (!IsValid(FusedBase->MainGlyph) || !IsValid(FusedBase->SecondaryGlyph))
		{
			return Routing;
		}
		Routing.ExecuteBase = FusedBase->MainGlyph;
		Routing.VariantSources.AddUnique(FusedBase->SecondaryGlyph);
	}
	else
	{
		Routing.ExecuteBase = BaseGlyph;
	}

	//变位槽：普通变位提供自身；融合变位依次提供单元1、单元2变位（叠加在本位之上）
	if (IsValid(VariantGlyph))
	{
		if (UC_FusedGlyph* FusedVariant = Cast<UC_FusedGlyph>(VariantGlyph))
		{
			if (!IsValid(FusedVariant->MainGlyph) || !IsValid(FusedVariant->SecondaryGlyph))
			{
				Routing.ExecuteBase = nullptr;
				Routing.VariantSources.Reset();
				return Routing;
			}
			Routing.VariantSources.AddUnique(FusedVariant->MainGlyph);
			Routing.VariantSources.AddUnique(FusedVariant->SecondaryGlyph);
		}
		else
		{
			Routing.VariantSources.AddUnique(VariantGlyph);
		}
	}

	return Routing;
}

UC_GlyphInventoryComponent::FGlyphSlotRouting UC_GlyphInventoryComponent::ResolveSlotRoutingForSlot(const TArray<TWeakObjectPtr<UC_GlyphBase>>& Slot) const
{
	if (Slot.Num() < 2)return FGlyphSlotRouting();
	return ResolveSlotRouting(Slot[0].Get(), Slot[1].Get());
}

void UC_GlyphInventoryComponent::BindGlyph()
{
	//事件路由：解析出的执行本位 OnBaseEvent → 全部变位来源的 BaseEventReceived
	//- 融合本位：单元1事件 → 单元2变位 +（若有）槽位变位
	//- 融合变位：槽位本位事件 → 单元1变位 + 单元2变位
	auto BindSlot = [this](const TArray<TWeakObjectPtr<UC_GlyphBase>>& Slot)
	{
		const FGlyphSlotRouting Routing = ResolveSlotRoutingForSlot(Slot);
		if (!IsValid(Routing.ExecuteBase))return;
		for (UC_GlyphBase* VariantSource : Routing.VariantSources)
		{
			if (IsValid(VariantSource))
			{
				Routing.ExecuteBase->OnBaseEvent.AddUObject(VariantSource, &UC_GlyphBase::BaseEventReceived);
			}
		}
	};

	BindSlot(AttackSlot);
	BindSlot(SkillSlot);
	BindSlot(MoveSlot);
}

void UC_GlyphInventoryComponent::UnbindGlyph()
{
	auto UnbindSlot = [this](const TArray<TWeakObjectPtr<UC_GlyphBase>>& Slot)
	{
		const FGlyphSlotRouting Routing = ResolveSlotRoutingForSlot(Slot);
		if (!IsValid(Routing.ExecuteBase))return;
		for (UC_GlyphBase* VariantSource : Routing.VariantSources)
		{
			if (IsValid(VariantSource))
			{
				Routing.ExecuteBase->OnBaseEvent.RemoveAll(VariantSource);
			}
		}
	};

	UnbindSlot(AttackSlot);
	UnbindSlot(SkillSlot);
	UnbindSlot(MoveSlot);
}

void UC_GlyphInventoryComponent::PlayChargeMontage(UAnimMontage* Montage, float Rate)
{
	// 获取角色和动画实例
	AC_BaseCharacter* Owner = Cast<AC_BaseCharacter>(GetOwner());
	if (Owner && Owner->GetMesh())
	{
		UAnimInstance* AnimInst = Owner->GetMesh()->GetAnimInstance();
		if (AnimInst)AnimInst->Montage_Play(Montage, Rate);
	}
}

void UC_GlyphInventoryComponent::StopChargeMontage(UAnimMontage* Montage)
{
	AC_BaseCharacter* Owner = Cast<AC_BaseCharacter>(GetOwner());
	if (Owner && Owner->GetMesh())
	{
		UAnimInstance* AnimInst = Owner->GetMesh()->GetAnimInstance();
		if (AnimInst)AnimInst->Montage_Stop(0.05f,Montage);
	}
}

void UC_GlyphInventoryComponent::SettleCharge(FGlyphConfigurationContext& Context, float ChargeTime)
{
	for (int i = 0; i < Context.ChargeContexts.Num(); i++) {
		if (ChargeTime >= Context.ChargeContexts[i].ChargeTime) {
			//执行对应蓄力修饰
			ApplyChargeRate(Context, i, 1.f);
			ChargeTime -= Context.ChargeContexts[i].ChargeTime;
		}
		else {
			//按比率执行修饰
			ApplyChargeRate(Context, i, ChargeTime / Context.ChargeContexts[i].ChargeTime);
			break;
		}
	}
}

void UC_GlyphInventoryComponent::ApplyChargeRate(FGlyphConfigurationContext& Context, int Index, float TimeRate)
{
	Context.Damage *= (Context.ChargeContexts[Index].DamageRate - 1.f) * TimeRate + 1.f;
	Context.CollisionSize *= (Context.ChargeContexts[Index].CollisionSizeRate - 1.f) * TimeRate + 1.f;
	Context.SpawnActorContext.Damage *= (Context.ChargeContexts[Index].SpawnActorDamageRate - 1.f) * TimeRate + 1.f;
	Context.SpawnActorContext.Size *= (Context.ChargeContexts[Index].SpawnActorSizeRate - 1.f) * TimeRate + 1.f;
	Context.SpawnActorContext.FireSpeed *= (Context.ChargeContexts[Index].SpawnActorSpeedRate - 1.f) * TimeRate + 1.f;
	Context.SpawnActorContext.Range *= (Context.ChargeContexts[Index].SpawnActorRangeRate - 1.f) * TimeRate + 1.f;
	Context.EffectTime *= (Context.ChargeContexts[Index].EffectTimeRate - 1.f) * TimeRate + 1.f;
	Context.MoveFactor *= (Context.ChargeContexts[Index].MoveFactorRate - 1.f) * TimeRate + 1.f;

	//12 枚：该段蓄满时叠加击退距离（部分蓄力不叠加，§3.3）
	if (TimeRate >= 1.f)
	{
		Context.SpawnActorContext.KnockbackDistance += Context.ChargeContexts[Index].KnockbackDistance;
	}
}
