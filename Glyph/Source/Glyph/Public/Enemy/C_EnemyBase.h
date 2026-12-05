// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Character/C_BaseCharacter.h"
#include "Glyph/C_GlyphBase.h"
#include "C_EnemyBase.generated.h"

class UAbilitySystemComponent;
class UAttributeSet;

/**
 * D1-1：敌人基类，持有 ASC/AttributeSet 与统一死亡流程。
 * 小怪与刻印怪都从这里派生；是否持有刻印库容由子类决定。
 */
UCLASS()
class GLYPH_API AC_EnemyBase : public AC_BaseCharacter
{
	GENERATED_BODY()

public:
	AC_EnemyBase();

	virtual UAbilitySystemComponent* GetAbilitySystemComponent()const override;
	virtual UAttributeSet* GetAttributeSet()const override;

	//D1-1：统一死亡流程；来源刻印无效时不产信息素
	virtual void HandleDeath(UClass* MarkedGlyphClass)override;

	//D1-2：按层配置缩放基础生命；在 GE_Init/GiveGlyph 之后调用
	UFUNCTION(BlueprintCallable, Category = "C|Enemy|Attribute")
	void ApplyHealthScale(float Scale);

	//D1-4：Boss 生成时按信息素占比写入单元素抗性
	UFUNCTION(BlueprintCallable, Category = "C|Enemy|Attribute")
	void SetElementalResistance(EGlyphAttribute Element, float Value);

	UFUNCTION(BlueprintImplementableEvent, Category = "C|Enemy|Death")
	void BP_HandleDeath(UClass* MarkedGlyphClass);

protected:
	virtual void BeginPlay()override;

private:
	UPROPERTY(VisibleAnywhere, Category = "C|Ability")
	TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY()
	TObjectPtr<UAttributeSet> AttributeSet;
};
