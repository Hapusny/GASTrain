// Fill out your copyright notice in the Description page of Project Settings.


#include "Glyph/VFX/C_GreyVfxComponent.h"
#include "Glyph/VFX/C_GreyFxActor.h"
#include "Glyph/VFX/GreyVfx.h"
#include "Character/C_BaseCharacter.h"
#include "Glyph/C_GlyphInventoryComponent.h"
#include "Glyph/Glyphs/C_Glyph_BeaconFire.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"

namespace
{
	constexpr int32 BeaconPipCount = 5;
	constexpr float BeaconPipRadius = 5.f;
	constexpr float BeaconPipSpacing = 14.f;
	constexpr float BeaconPipHeadOffset = 28.f;
}

UC_GreyVfxComponent::UC_GreyVfxComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UC_GreyVfxComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!GreyVfx::IsEnabled()) return;

	AC_BaseCharacter* OwnerCharacter = Cast<AC_BaseCharacter>(GetOwner());
	if (!IsValid(OwnerCharacter)) return;

	UpdateChargeHalo(OwnerCharacter);
	UpdateStealthSphere(OwnerCharacter);
	UpdateStackPips(OwnerCharacter);
}

void UC_GreyVfxComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (IsValid(ChargeHalo)) ChargeHalo->Destroy();
	ChargeHalo = nullptr;
	if (IsValid(StealthSphere)) StealthSphere->Destroy();
	StealthSphere = nullptr;
	DestroyPips();
	Super::EndPlay(EndPlayReason);
}

void UC_GreyVfxComponent::UpdateStealthSphere(AC_BaseCharacter* OwnerCharacter)
{
	//隐身形体球：随 Invisible 状态开/关（攻击/受击提前破隐时立即消失，不再等原时长自然过期）
	const bool bInvisible = OwnerCharacter->HasStatus(EGlyphStatusType::Invisible);
	if (bInvisible)
	{
		if (!IsValid(StealthSphere))
		{
			//Duration 0：不自动销毁，由状态驱动移除
			StealthSphere = GreyVfx::SpawnShieldSphere(OwnerCharacter, GreyVfx::GetElementColor(EGlyphAttribute::Water), 80.f, 0.3f, 0.f);
		}
	}
	else if (IsValid(StealthSphere))
	{
		StealthSphere->Destroy();
		StealthSphere = nullptr;
	}
}

void UC_GreyVfxComponent::UpdateChargeHalo(AC_BaseCharacter* OwnerCharacter)
{
	UC_GlyphInventoryComponent* Inventory = OwnerCharacter->GlyphInventoryComponent;
	const bool bCharging = IsValid(Inventory) && Inventory->IsCharging();
	const float Progress = bCharging ? Inventory->GetChargeProgress01() : 0.f;

	if (bCharging)
	{
		//蓄力 Halo：颜色取正在蓄力刻印的元素色（露珠=水、沉砾=土…），Progress 0→1 径向填充 + 内收 + 提亮（§2 蓄力插值规则）
		const UC_GlyphBase* ChargingGlyph = IsValid(Inventory) ? Inventory->GetChargingGlyph() : nullptr;
		ChargeColor = IsValid(ChargingGlyph)
			? GreyVfx::GetGlyphColor(ChargingGlyph)
			: GreyVfx::GetElementColor(EGlyphAttribute::Water);
		if (!IsValid(ChargeHalo))
		{
			ChargeHalo = GreyVfx::SpawnHalo(OwnerCharacter, ChargeColor);
		}
		if (IsValid(ChargeHalo)) ChargeHalo->SetProgress(Progress);
	}
	else
	{
		if (IsValid(ChargeHalo))
		{
			ChargeHalo->Destroy();
			ChargeHalo = nullptr;
		}
		//蓄满 / 松开瞬间（IsCharging 真→假）亮闪一次，环扩一圈（颜色沿用本次蓄力色）
		if (bWasCharging)
		{
			if (UWorld* World = OwnerCharacter->GetWorld())
			{
				GreyVfx::SpawnBurst(World, GreyVfx::GetGroundPoint(OwnerCharacter), ChargeColor, 120.f, 0.75f, 0.25f);
			}
		}
	}
	bWasCharging = bCharging;
}

void UC_GreyVfxComponent::UpdateStackPips(AC_BaseCharacter* OwnerCharacter)
{
	//连烽层数存在刻印实例里：遍历 6 个槽位取层数最大值（懒过期由 GetBeaconStacks 处理）
	int32 Stacks = 0;
	UC_GlyphInventoryComponent* Inventory = OwnerCharacter->GlyphInventoryComponent;
	if (IsValid(Inventory))
	{
		for (int32 SlotIndex = 1; SlotIndex <= 6; ++SlotIndex)
		{
			if (const UC_Glyph_BeaconFire* Beacon = Cast<UC_Glyph_BeaconFire>(Inventory->GetSlotContent(static_cast<EGlyphType>(SlotIndex))))
			{
				Stacks = FMath::Max(Stacks, Beacon->GetBeaconStacks());
			}
		}
	}

	if (Stacks <= 0)
	{
		DestroyPips();
		return;
	}

	if (!bStackPipsCreated)
	{
		//头顶 5 个火点：相对根组件（胶囊）水平排开
		float HalfHeight = 0.f;
		if (const ACharacter* Character = Cast<ACharacter>(OwnerCharacter))
		{
			if (const UCapsuleComponent* Capsule = Character->GetCapsuleComponent())
			{
				HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
			}
		}
		const FLinearColor FireColor = GreyVfx::GetElementColor(EGlyphAttribute::Fire);
		for (int32 Index = 0; Index < BeaconPipCount; ++Index)
		{
			const FVector RelativeLocation(0.f, (Index - (BeaconPipCount - 1) * 0.5f) * BeaconPipSpacing, HalfHeight + BeaconPipHeadOffset);
			StackPips.Add(GreyVfx::SpawnPip(OwnerCharacter, FireColor, BeaconPipRadius, RelativeLocation));
		}
		bStackPipsCreated = true;
		LastLitPips = -1;
	}

	const int32 LitCount = FMath::Clamp(Stacks, 0, BeaconPipCount);
	if (LitCount != LastLitPips)
	{
		for (int32 Index = 0; Index < StackPips.Num(); ++Index)
		{
			if (IsValid(StackPips[Index])) StackPips[Index]->SetLit(Index < LitCount);
		}
		LastLitPips = LitCount;
	}
}

void UC_GreyVfxComponent::DestroyPips()
{
	for (AC_GreyFxActor* Pip : StackPips)
	{
		if (IsValid(Pip)) Pip->Destroy();
	}
	StackPips.Reset();
	bStackPipsCreated = false;
	LastLitPips = -1;
}
