// Fill out your copyright notice in the Description page of Project Settings.


#include "Ability/C_GameplayAbility.h"
#include "Character/C_BaseCharacter.h"
#include "Glyph/C_GlyphInventoryComponent.h"
#include "Glyph/C_GlyphBase.h"

void UC_GameplayAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	AC_BaseCharacter* BaseCharacter = Cast<AC_BaseCharacter>(GetAvatarActorFromActorInfo());
	if (!IsValid(BaseCharacter))return;
	UC_GlyphInventoryComponent* GIC = BaseCharacter->GlyphInventoryComponent;
	if (!IsValid(GIC))return;
	if(!GIC->ActivateSlotGlyph(SlotType,this))EndAbility(Handle, ActorInfo, ActivationInfo,false,true);
}

void UC_GameplayAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	//12 枚：通知 Inventory 清理该 Ability 的执行刻印（时间轴 / 计时器 / 输入窗口 / 受击回调等）
	const FGameplayAbilityActorInfo* Info = ActorInfo ? ActorInfo : CurrentActorInfo;
	AActor* AvatarActor = Info ? Info->AvatarActor.Get() : nullptr;
	if (AC_BaseCharacter* BaseCharacter = Cast<AC_BaseCharacter>(AvatarActor))
	{
		if (UC_GlyphInventoryComponent* GIC = BaseCharacter->GlyphInventoryComponent)
		{
			GIC->NotifyAbilityEnded(this);
		}
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UC_GameplayAbility::EndAbilityFormRef(bool bWasCancelled)
{
	EndAbility(GetCurrentAbilitySpecHandle(),GetCurrentActorInfo(),GetCurrentActivationInfo(),true,bWasCancelled);
}
