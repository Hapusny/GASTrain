// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Enemy/C_SmallMobCharacter.h"
#include "C_SmallMobTypes.generated.h"

/**
 * 敌人开发：4 种小怪 C++ 子类（直接可用，无需 BP；几何体外观由 C_SmallMobCharacter 按 AttackMode 搭建）。
 * 只预设类型数值与类型色，行为状态机全部在 AC_SmallMobCharacter。
 */

//近战·追击（橙红）：贴近 → 前摇 0.35s → 短扑击 → 后摇
UCLASS()
class GLYPH_API AC_SmallMobMelee : public AC_SmallMobCharacter
{
	GENERATED_BODY()

public:
	AC_SmallMobMelee();
};

//远程·射手（青蓝）：保持 500~800 → 瞄准 0.4s → 单发投射物
UCLASS()
class GLYPH_API AC_SmallMobRanged : public AC_SmallMobCharacter
{
	GENERATED_BODY()

public:
	AC_SmallMobRanged();
};

//冲锋·蛮牛（土黄）：锁定方向蓄力 0.6s → 直线冲锋 8m → 撞墙硬直 1.5s
UCLASS()
class GLYPH_API AC_SmallMobCharger : public AC_SmallMobCharacter
{
	GENERATED_BODY()

public:
	AC_SmallMobCharger();
};

//自爆·囊泡（紫红）：缓慢逼近，进入 1.5m 或被击杀 → 引信 0.5s → 2.5m 爆炸
UCLASS()
class GLYPH_API AC_SmallMobBomber : public AC_SmallMobCharacter
{
	GENERATED_BODY()

public:
	AC_SmallMobBomber();
};
