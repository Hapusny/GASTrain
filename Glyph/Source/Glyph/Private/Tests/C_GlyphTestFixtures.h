// 自动化测试公共夹具：C++ 刻印类表 / 词条构造 / 库存工厂（不依赖旧 BP 资产）

#pragma once

#include "CoreMinimal.h"
#include "UObject/Package.h"
#include "Glyph/C_GlyphInventoryComponent.h"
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

namespace GlyphTestFixtures
{
	inline TArray<UClass*> AllGlyphClasses()
	{
		TArray<UClass*> Classes;
		Classes.Add(UC_Glyph_FireScar::StaticClass());
		Classes.Add(UC_Glyph_EmberShard::StaticClass());
		Classes.Add(UC_Glyph_Dewdrop::StaticClass());
		Classes.Add(UC_Glyph_Soak::StaticClass());
		Classes.Add(UC_Glyph_Zephyr::StaticClass());
		Classes.Add(UC_Glyph_Rift::StaticClass());
		Classes.Add(UC_Glyph_Slab::StaticClass());
		Classes.Add(UC_Glyph_Gravel::StaticClass());
		Classes.Add(UC_Glyph_Terracotta::StaticClass());
		Classes.Add(UC_Glyph_TideMist::StaticClass());
		Classes.Add(UC_Glyph_Echo::StaticClass());
		Classes.Add(UC_Glyph_BeaconFire::StaticClass());
		return Classes;
	}

	inline FGlyphAffix MakeAffix(EGlyphAffixType Type, float Value, int32 Tier = 1)
	{
		FGlyphAffix Affix;
		Affix.AffixType = Type;
		Affix.Value = Value;
		Affix.Tier = Tier;
		return Affix;
	}

	inline UC_GlyphInventoryComponent* MakeInventory()
	{
		return NewObject<UC_GlyphInventoryComponent>(GetTransientPackage(), NAME_None, RF_Transient);
	}
}
