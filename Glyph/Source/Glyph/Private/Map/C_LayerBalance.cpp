// 关卡配置与数值平衡：C++ 默认 5 层配置、初始池、刻印权重池

#include "Map/C_LayerBalance.h"

#include "Enemy/C_SmallMobTypes.h"
#include "Glyph/Glyphs/C_Glyph_BeaconFire.h"
#include "Glyph/Glyphs/C_Glyph_Dewdrop.h"
#include "Glyph/Glyphs/C_Glyph_Echo.h"
#include "Glyph/Glyphs/C_Glyph_EmberShard.h"
#include "Glyph/Glyphs/C_Glyph_FireScar.h"
#include "Glyph/Glyphs/C_Glyph_Gravel.h"
#include "Glyph/Glyphs/C_Glyph_Rift.h"
#include "Glyph/Glyphs/C_Glyph_Slab.h"
#include "Glyph/Glyphs/C_Glyph_Soak.h"
#include "Glyph/Glyphs/C_Glyph_Terracotta.h"
#include "Glyph/Glyphs/C_Glyph_TideMist.h"
#include "Glyph/Glyphs/C_Glyph_Zephyr.h"

namespace
{
	//基础层配置：数量 / 小怪生命倍率 / Boss 生命倍率 / 体型权重 / 灯光与雾覆盖（5 层全部覆盖环境）
	FLayerConfig MakeLayer(
		int32 MobCount,
		float MobHealthScale,
		float BossHealthScale,
		float SmallWeight, float MediumWeight, float LargeWeight, float GiantWeight,
		const FLinearColor& LightColor, float LightIntensity,
		const FLinearColor& FogColor, float FogDensity)
	{
		FLayerConfig Config;
		Config.MobCount = MobCount;
		Config.MobHealthScale = MobHealthScale;
		Config.BossHealthScale = BossHealthScale;
		Config.BossSizeWeights.Small = SmallWeight;
		Config.BossSizeWeights.Medium = MediumWeight;
		Config.BossSizeWeights.Large = LargeWeight;
		Config.BossSizeWeights.Giant = GiantWeight;
		Config.bOverrideDirectionalLight = true;
		Config.DirectionalLightColor = LightColor;
		Config.DirectionalLightIntensity = LightIntensity;
		Config.bOverrideFog = true;
		Config.FogColor = FogColor;
		Config.FogDensity = FogDensity;
		return Config;
	}
}

namespace GlyphBalance
{
	TArray<FLayerConfig> BuildDefaultLayers()
	{
		//平衡计算依据：基础生命 100（GE_Init）；Boss 实际 HP = 100 × BossHealthScale × 体型倍率（1.0/1.6/2.8/4.5）
		//成长曲线：小怪波总 HP 100 → 180 → 350 → 560 → 810；期望 Boss HP 118 → 185 → 285 → 427 → 675
		TArray<FLayerConfig> Layers;
		Layers.Reserve(5);

		//第 1 层：基础近战 + 远程；20 HP/只（2 刀），总 100 HP；小/中 Boss
		{
			FLayerConfig Config = MakeLayer(5, 0.20f, 1.00f,
				0.7f, 0.3f, 0.f, 0.f,
				FLinearColor(1.00f, 0.95f, 0.85f), 4.0f,
				FLinearColor(0.55f, 0.60f, 0.70f), 0.015f);
			Config.MobWeight.Add(AC_SmallMobMelee::StaticClass(), 60.f);
			Config.MobWeight.Add(AC_SmallMobRanged::StaticClass(), 40.f);
			Layers.Add(Config);
		}

		//第 2 层：引入冲锋；30 HP/只（3 刀），总 180 HP；小/中/大 Boss
		{
			FLayerConfig Config = MakeLayer(6, 0.30f, 1.25f,
				0.4f, 0.5f, 0.1f, 0.f,
				FLinearColor(1.00f, 0.90f, 0.75f), 3.5f,
				FLinearColor(0.60f, 0.55f, 0.45f), 0.020f);
			Config.MobWeight.Add(AC_SmallMobMelee::StaticClass(), 40.f);
			Config.MobWeight.Add(AC_SmallMobRanged::StaticClass(), 35.f);
			Config.MobWeight.Add(AC_SmallMobCharger::StaticClass(), 25.f);
			Layers.Add(Config);
		}

		//第 3 层：引入自爆，4 种小怪齐全；50 HP/只（5 刀），总 350 HP；小/中/大 Boss
		{
			FLayerConfig Config = MakeLayer(7, 0.50f, 1.55f,
				0.2f, 0.5f, 0.3f, 0.f,
				FLinearColor(0.75f, 0.85f, 1.00f), 3.0f,
				FLinearColor(0.35f, 0.40f, 0.50f), 0.030f);
			Config.MobWeight.Add(AC_SmallMobMelee::StaticClass(), 30.f);
			Config.MobWeight.Add(AC_SmallMobRanged::StaticClass(), 30.f);
			Config.MobWeight.Add(AC_SmallMobCharger::StaticClass(), 20.f);
			Config.MobWeight.Add(AC_SmallMobBomber::StaticClass(), 20.f);
			Layers.Add(Config);
		}

		//第 4 层：4 种小怪；70 HP/只（7 刀），总 560 HP；首次可能出现巨型 Boss
		{
			FLayerConfig Config = MakeLayer(8, 0.70f, 1.85f,
				0.1f, 0.4f, 0.4f, 0.1f,
				FLinearColor(0.60f, 0.60f, 0.75f), 2.0f,
				FLinearColor(0.20f, 0.20f, 0.28f), 0.050f);
			Config.MobWeight.Add(AC_SmallMobMelee::StaticClass(), 25.f);
			Config.MobWeight.Add(AC_SmallMobRanged::StaticClass(), 30.f);
			Config.MobWeight.Add(AC_SmallMobCharger::StaticClass(), 25.f);
			Config.MobWeight.Add(AC_SmallMobBomber::StaticClass(), 20.f);
			Layers.Add(Config);
		}

		//第 5 层：终层；90 HP/只（9 刀），总 810 HP；Boss 以大/巨为主 + 变位槽；异象 Dusk
		{
			FLayerConfig Config = MakeLayer(9, 0.90f, 2.20f,
				0.f, 0.2f, 0.5f, 0.3f,
				FLinearColor(1.00f, 0.55f, 0.45f), 3.0f,
				FLinearColor(0.35f, 0.15f, 0.15f), 0.040f);
			Config.MobWeight.Add(AC_SmallMobMelee::StaticClass(), 25.f);
			Config.MobWeight.Add(AC_SmallMobRanged::StaticClass(), 25.f);
			Config.MobWeight.Add(AC_SmallMobCharger::StaticClass(), 25.f);
			Config.MobWeight.Add(AC_SmallMobBomber::StaticClass(), 25.f);
			Config.bEnableVariantSlot = true;
			Config.AnomalyType = FName(TEXT("Dusk"));
			Layers.Add(Config);
		}

		return Layers;
	}

	TMap<TSubclassOf<UC_GlyphBase>, float> BuildDefaultGlyphWeightPool()
	{
		TMap<TSubclassOf<UC_GlyphBase>, float> Pool;
		Pool.Add(UC_Glyph_FireScar::StaticClass(), 1.f);
		Pool.Add(UC_Glyph_EmberShard::StaticClass(), 1.f);
		Pool.Add(UC_Glyph_Dewdrop::StaticClass(), 1.f);
		Pool.Add(UC_Glyph_Soak::StaticClass(), 1.f);
		Pool.Add(UC_Glyph_Zephyr::StaticClass(), 1.f);
		Pool.Add(UC_Glyph_Rift::StaticClass(), 1.f);
		Pool.Add(UC_Glyph_Gravel::StaticClass(), 1.f);
		Pool.Add(UC_Glyph_Slab::StaticClass(), 1.f);
		Pool.Add(UC_Glyph_TideMist::StaticClass(), 1.f);
		Pool.Add(UC_Glyph_Echo::StaticClass(), 1.f);
		Pool.Add(UC_Glyph_BeaconFire::StaticClass(), 1.f);
		Pool.Add(UC_Glyph_Terracotta::StaticClass(), 1.f);
		return Pool;
	}

	TArray<FGlyphInitialPoolEntry> BuildDefaultInitialPoolEntries()
	{
		TArray<FGlyphInitialPoolEntry> Entries;
		Entries.Reserve(12);

		auto AddEntry = [&Entries](TSubclassOf<UC_GlyphBase> GlyphClass, int32 UnlockResonance)
		{
			FGlyphInitialPoolEntry& Entry = Entries.AddDefaulted_GetRef();
			Entry.GlyphClass = GlyphClass;
			Entry.UnlockResonance = UnlockResonance;
		};

		//默认四元素四选一：刻印表最旧的 4 枚（火痕 / 露珠 / 轻风 / 沉砾）
		AddEntry(UC_Glyph_FireScar::StaticClass(), 0);
		AddEntry(UC_Glyph_Dewdrop::StaticClass(), 0);
		AddEntry(UC_Glyph_Zephyr::StaticClass(), 0);
		AddEntry(UC_Glyph_Gravel::StaticClass(), 0);

		//其余 8 枚（原 8 枚中的后 4 枚 + 扩展 4 枚）：对应刻印自身残响达到 5 解锁
		AddEntry(UC_Glyph_EmberShard::StaticClass(), InitialPoolUnlockResonance);
		AddEntry(UC_Glyph_Soak::StaticClass(), InitialPoolUnlockResonance);
		AddEntry(UC_Glyph_Rift::StaticClass(), InitialPoolUnlockResonance);
		AddEntry(UC_Glyph_Slab::StaticClass(), InitialPoolUnlockResonance);
		AddEntry(UC_Glyph_TideMist::StaticClass(), InitialPoolUnlockResonance);
		AddEntry(UC_Glyph_Echo::StaticClass(), InitialPoolUnlockResonance);
		AddEntry(UC_Glyph_BeaconFire::StaticClass(), InitialPoolUnlockResonance);
		AddEntry(UC_Glyph_Terracotta::StaticClass(), InitialPoolUnlockResonance);

		return Entries;
	}
}
