// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Enemy/C_EnemyBase.h"
#include "C_SmallMobCharacter.generated.h"

class AC_PlayerCharacter;
class AC_SmallMobProjectile;
class UGameplayEffect;

//D3：小怪固定行为模式；不走三槽与行为树
UENUM(BlueprintType)
enum class ESmallMobAttackMode : uint8
{
	Melee,
	Ranged
};

/**
 * D1-1：小怪基类，固定能力/蒙太奇/外观，不持有刻印库容。
 * D3：固定行为在 C++ 实现——近战贴身攻击，远程保持距离射击；
 *     外观、模型、数值与模式由 BP 子类默认值配置（见编辑器计划）。
 */
UCLASS()
class GLYPH_API AC_SmallMobCharacter : public AC_EnemyBase
{
	GENERATED_BODY()

public:
	AC_SmallMobCharacter();

	virtual void Tick(float DeltaSeconds) override;

	//近战 / 远程固定行为
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob")
	ESmallMobAttackMode AttackMode = ESmallMobAttackMode::Melee;

	//近战攻击距离
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob")
	float MeleeRange = 180.f;

	//远程理想距离：过远靠近，过近后撤
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob")
	float RangedPreferredRange = 800.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob")
	float RangedMinRange = 500.f;

	//到达目标距离的容差，避免抖动
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob")
	float MoveTolerance = 60.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob")
	float AttackInterval = 1.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob")
	float AttackDamage = 8.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob")
	EGlyphAttribute AttackAttribute = EGlyphAttribute::None;

	//伤害 GE，默认加载 GE_Damage，可在 BP 覆盖
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob")
	TSubclassOf<UGameplayEffect> AttackDamageEffect;

	//基础生命初始化 GE，默认加载 GE_Init
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob")
	TSubclassOf<UGameplayEffect> InitialAttributesEffect;

	//远程投射物类；为空时远程模式不攻击并告警
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob")
	TSubclassOf<AC_SmallMobProjectile> ProjectileClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob")
	float ProjectileSpeed = 1200.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "C|Mob")
	float TurnInterpSpeed = 6.f;

protected:
	virtual void BeginPlay() override;

private:
	void UpdateMovement(float DeltaSeconds);

	void TryAttack();

	AC_PlayerCharacter* FindPlayer();

	void ApplyMeleeDamage(AC_PlayerCharacter* Target);

	void FireProjectile(AC_PlayerCharacter* Target);

	//GE_Init 只在 MaxHealth 未初始化时应用一次
	void ApplyInitialAttributes();

	TWeakObjectPtr<AC_PlayerCharacter> TargetPlayer;

	FTimerHandle AttackTimerHandle;
};
