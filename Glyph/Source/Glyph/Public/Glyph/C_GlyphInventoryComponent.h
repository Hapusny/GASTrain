// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Glyph/C_GlyphBase.h"
#include "C_GlyphInventoryComponent.generated.h"

class UGameplayAbility;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGlyphInventoryChange,bool,bIsAdd,FName,GlyphName);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FGlyphTypeChange, EGlyphType,NewGlyphType , FName, GlyphName, EGlyphType, OldGlyphType);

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

	UFUNCTION(BlueprintCallable, Category = "C|GlyphInventory")
	UC_GlyphBase* GetSlotContent(EGlyphType Type);

	//D0-6：只读查询，供调试命令与后续 UI 使用
	UFUNCTION(BlueprintPure, Category = "C|GlyphInventory")
	int32 GetGlyphCount() const;

	UFUNCTION(BlueprintPure, Category = "C|GlyphInventory")
	UC_GlyphBase* GetGlyph(int32 Index) const;

protected:
	UC_GlyphBase* CreateGlyphInstance(TSubclassOf<UC_GlyphBase> GlyphClass);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UPROPERTY()
	TArray<TObjectPtr<UC_GlyphBase>>GlyphInventory;

	//D0-5：默认刻印按功能槽缓存，避免普攻/位移共享运行状态
	UPROPERTY()
	TObjectPtr<UC_GlyphBase> DefaultAttackGlyph;

	UPROPERTY()
	TObjectPtr<UC_GlyphBase> DefaultMoveGlyph;

	UC_GlyphBase* GetOrCreateDefaultGlyph(EGlyphType SlotType);

	TArray<TWeakObjectPtr<UC_GlyphBase>>AttackSlot;

	TArray<TWeakObjectPtr<UC_GlyphBase>>SkillSlot;

	TArray<TWeakObjectPtr<UC_GlyphBase>>MoveSlot;

	//操作0为查询对应类型槽位内容；操作1为清空对应槽位，返回原先内容；操作2为将槽位置为目标刻印，返回原先内容
	UC_GlyphBase* SlotContent(int Operation,EGlyphType Type, UC_GlyphBase* TargetGlyph = nullptr);

	void BindGlyph();

	void UnbindGlyph();

	//M-16：蓄力有效性检查与中断
	bool IsRunningChargeValid() const;

	void AbortRunningCharge();

	//ChargeInput
	TWeakObjectPtr<UC_GlyphBase> RunningGlyph;

	FGlyphConfigurationContext RunningContext;

	TWeakObjectPtr<UAnimMontage>RunningMontage;

	int32  ChargeIndex = -1;

	float ChargeStartTime = 0.f;

	float IndexChangeTime = 0.f;

	void PlayChargeMontage(UAnimMontage* Montage,float Rate);

	void StopChargeMontage(UAnimMontage* Montage);

	void SettleCharge(FGlyphConfigurationContext& Context, float ChargeTime);

	void ApplyChargeRate(FGlyphConfigurationContext& Context, int Index ,float TimeRate);

};
