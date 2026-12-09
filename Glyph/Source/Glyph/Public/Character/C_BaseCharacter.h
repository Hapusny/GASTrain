// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AbilitySystemInterface.h"
#include "C_BaseCharacter.generated.h"


class UC_GlyphInventoryComponent;
class UC_TravelEventComponent;
class UGameplayAbility;
class UAttributeSet;
class UC_GlyphBase;
enum class EGlyphType : uint8;

UCLASS()
class GLYPH_API AC_BaseCharacter : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AC_BaseCharacter();
	virtual UAbilitySystemComponent* GetAbilitySystemComponent()const override;

	virtual UAttributeSet* GetAttributeSet()const;

	//D1-1：库存组件不在基类无条件创建；玩家与刻印怪各自创建，小怪为空
	UPROPERTY(VisibleAnywhere,BlueprintReadOnly)
	TObjectPtr<UC_GlyphInventoryComponent>GlyphInventoryComponent;

	UPROPERTY(BlueprintReadOnly)
	TObjectPtr<UC_TravelEventComponent>TravelEventComponent;

	UPROPERTY(EditDefaultsOnly, Category = "C|Ability")
	TArray<TSubclassOf<UGameplayAbility>>StartupAbilities;

	virtual void HandleDeath(UClass* MarkedGlyphClass);

	//D3：槽位激活前门槛；玩家默认放行，刻印怪可覆写（如 Heal 生命检查）
	virtual bool CanActivateGlyphSlot(EGlyphType SlotType, const UC_GlyphBase* BaseGlyph);

protected:
	void GiveStartupAbilities();

};
