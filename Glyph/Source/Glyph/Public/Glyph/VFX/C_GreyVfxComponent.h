// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "C_GreyVfxComponent.generated.h"

class AC_BaseCharacter;
class AC_GreyFxActor;

/**
 * 灰盒美术（C++ 实现，方案 §8.8）：挂在玩家身上的常驻反馈驱动（无需 BP 驱动器）
 * - 蓄力 Halo：每帧读 GIC->IsCharging() / GetChargeProgress01()（D2 钩子）；蓄满 / 松开瞬间亮闪一次
 * - 连烽层数：读槽位里 UC_Glyph_BeaconFire::GetBeaconStacks()，头顶 5 个火点随层数点亮
 */
UCLASS()
class GLYPH_API UC_GreyVfxComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UC_GreyVfxComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void UpdateChargeHalo(AC_BaseCharacter* OwnerCharacter);
	void UpdateStealthSphere(AC_BaseCharacter* OwnerCharacter);
	void UpdateStackPips(AC_BaseCharacter* OwnerCharacter);
	void DestroyPips();

	UPROPERTY(Transient)
	TObjectPtr<AC_GreyFxActor> ChargeHalo;

	//隐身状态球（随 Invisible 状态开/关：破隐立刻消失）
	UPROPERTY(Transient)
	TObjectPtr<AC_GreyFxActor> StealthSphere;

	//最近一次蓄力指示色（取正在蓄力刻印的元素色；松开/蓄满亮闪沿用）
	FLinearColor ChargeColor = FLinearColor(0.1f, 0.45f, 1.0f);

	UPROPERTY(Transient)
	TArray<TObjectPtr<AC_GreyFxActor>> StackPips;

	bool bWasCharging = false;
	bool bStackPipsCreated = false;
	int32 LastLitPips = -1;
};
