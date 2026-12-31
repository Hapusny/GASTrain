// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Character/C_BaseCharacter.h"
#include "Glyph/C_GlyphBase.h"
#include "C_EnemyBase.generated.h"

class UAbilitySystemComponent;
class UAttributeSet;
class AC_PlayerCharacter;
class UGameplayEffect;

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
	virtual void HandleDeath(const FGlyphKillSource& KillSource) override;

	//D1-2：按层配置缩放基础生命；在 GE_Init/GiveGlyph 之后调用
	UFUNCTION(BlueprintCallable, Category = "C|Enemy|Attribute")
	void ApplyHealthScale(float Scale);

	//D1-4：Boss 生成时按信息素占比写入单元素抗性
	UFUNCTION(BlueprintCallable, Category = "C|Enemy|Attribute")
	void SetElementalResistance(EGlyphAttribute Element, float Value);

	//敌人开发：默认伤害 GE（GE_Damage）；ApplyDamageToTarget 的默认效果（小怪沿用自身 AttackDamageEffect 覆盖）
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Enemy|Attack")
	TSubclassOf<UGameplayEffect> DefaultAttackDamageEffect;

	//敌人开发：对目标结算一次伤害（GE_Damage：AssignTagSetByCaller Damage + 可选元素标签）；小怪 / Boss 基础攻击共用（目标可为玩家或玩家侧召唤物 / 嘲讽泥偶）
	void ApplyDamageToTarget(AC_BaseCharacter* Target, float Damage, EGlyphAttribute Attribute = EGlyphAttribute::None, TSubclassOf<UGameplayEffect> EffectOverride = nullptr);

	//状态响应：当前可感知的攻击目标——被嘲讽时取嘲讽者（有效且敌对）；否则取玩家（隐身 / 地下时看不见）；无目标返回 nullptr
	AC_BaseCharacter* FindAttackTarget() const;

	//敌人通用：对任意角色结算一次 GE 伤害（伤害 GE + SetByCaller Damage + 元素标签）
	static void ApplyDamageEffectTo(AActor* Target, float Damage, EGlyphAttribute Attribute, TSubclassOf<UGameplayEffect> Effect, UObject* SourceObject);

protected:
	//敌人通用：MaxHealth 仍为 0 时应用 GE_Init 兜底（小怪 / Boss 共用）
	void EnsureInitialAttributes(TSubclassOf<UGameplayEffect> InitEffect, bool bVerboseLog = false);

public:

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
