// 关卡配置与数值平衡：C++ 默认 5 层配置、初始池、刻印权重池
// 数值来源与推算见 Documents/work/关卡配置与数值平衡方案.md

#pragma once

#include "CoreMinimal.h"
#include "Map/C_GameFlow.h"
#include "Map/C_GameMode.h"

namespace GlyphBalance
{
	//平衡规则：非默认初始池刻印解锁所需的「对应刻印自身残响」
	constexpr int32 InitialPoolUnlockResonance = 5;

	//掉落概率：小怪击杀掉刻印（原 20% -> 40%；起手只发 1 枚后靠掉落补构筑）
	constexpr float MobGlyphDropChance = 0.4f;

	//5 层关卡配置（小怪数量/配比/生命倍率/Boss 生命倍率/体型权重/环境/异象/变位槽）
	TArray<FLayerConfig> BuildDefaultLayers();

	//12 枚刻印权重池（各权重 1；小怪掉落 / Boss 抽取共用）
	TMap<TSubclassOf<UC_GlyphBase>, float> BuildDefaultGlyphWeightPool();

	//初始池：刻印表最旧的四元素各 1 枚默认（火痕/露珠/轻风/沉砾 四选一）；
	//其余 8 枚需「对应刻印自身残响」达到 InitialPoolUnlockResonance 解锁（起手只发所选 1 枚）
	TArray<FGlyphInitialPoolEntry> BuildDefaultInitialPoolEntries();
}
