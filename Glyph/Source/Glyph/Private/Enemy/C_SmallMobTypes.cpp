// Fill out your copyright notice in the Description page of Project Settings.


#include "Enemy/C_SmallMobTypes.h"

#include "Enemy/C_SmallMobProjectile.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
	void SetWalkSpeed(AC_SmallMobCharacter* Mob, float Speed)
	{
		if (UCharacterMovementComponent* Movement = Mob ? Mob->GetCharacterMovement() : nullptr)
		{
			Movement->MaxWalkSpeed = Speed;
		}
	}
}

AC_SmallMobMelee::AC_SmallMobMelee()
{
	AttackMode = ESmallMobAttackMode::Melee;
	AttackInterval = 1.5f;
	AttackDamage = 8.f;
	MeleeRange = 180.f;
	WindupTime = 0.35f;
	RecoverTime = 0.35f;
	BodyColor = FLinearColor(1.f, 0.3f, 0.12f);
	//移速重排：近战略高于玩家默认（520），步行甩不开，需要冲刺/位移
	SetWalkSpeed(this, 560.f);
}

AC_SmallMobRanged::AC_SmallMobRanged()
{
	AttackMode = ESmallMobAttackMode::Ranged;
	AttackInterval = 1.5f;
	AttackDamage = 6.f;
	RangedPreferredRange = 800.f;
	RangedMinRange = 500.f;
	WindupTime = 0.4f;
	RecoverTime = 0.35f;
	ProjectileSpeed = 1200.f;
	ProjectileClass = AC_SmallMobProjectile::StaticClass();
	BodyColor = FLinearColor(0.15f, 0.6f, 1.f);
	//移速重排：远程低于玩家，能被近战贴上去
	SetWalkSpeed(this, 400.f);
}

AC_SmallMobCharger::AC_SmallMobCharger()
{
	AttackMode = ESmallMobAttackMode::Charger;
	AttackInterval = 2.5f;
	AttackDamage = 12.f;
	WindupTime = 0.6f;
	RecoverTime = 0.4f;
	ChargeTriggerRange = 700.f;
	ChargeDistance = 800.f;
	ChargeSpeed = 1600.f;
	ChargeHitRadius = 120.f;
	StaggerTime = 1.5f;
	BodyColor = FLinearColor(0.85f, 0.62f, 0.18f);
	//移速重排：冲锋高于玩家默认（520），配合 1600 冲锋突进
	SetWalkSpeed(this, 600.f);
}

AC_SmallMobBomber::AC_SmallMobBomber()
{
	AttackMode = ESmallMobAttackMode::Bomber;
	AttackInterval = 1.5f;
	AttackDamage = 10.f;
	ExplodeTriggerRange = 150.f;
	FuseTime = 0.5f;
	ExplodeRadius = 250.f;
	bExplodeOnKilled = true;
	BodyColor = FLinearColor(0.72f, 0.12f, 0.58f);
	//移速重排：自爆高速逼近（≈玩家冲刺 702），必须远程击杀或在 250 爆炸半径外引爆
	SetWalkSpeed(this, 700.f);
}
