// D2-1：词条数据表行结构与按层滚动词条

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Glyph/C_GlyphBase.h"
#include "C_GlyphAffixData.generated.h"

//D2-1：DT_Affix 行；6 类词条 × 3 Tier，共 18 行
USTRUCT(BlueprintType)
struct FGlyphAffixRow : public FTableRowBase
{
	GENERATED_BODY()

	//词条类型
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "C|Affix")
	EGlyphAffixType AffixType = EGlyphAffixType::Damage;

	//词条档位（1~3）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "C|Affix")
	int32 Tier = 1;

	//数值下限（小数表示百分比，0.1 = +10%）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "C|Affix")
	float MinValue = 0.f;

	//数值上限
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "C|Affix")
	float MaxValue = 0.f;
};

//D2-1：层数 → 词条 Tier：1~2 层 Tier1，3~4 层 Tier2，5 层及以上 Tier3
GLYPH_API int32 GetAffixTierForLayer(int32 Layer);

//D2-1：按层在词条表内均匀抽取一条词条；表为空/无对应 Tier/区间非法时返回 false
GLYPH_API bool RollGlyphAffix(const UDataTable* AffixTable, int32 Layer, FRandomStream& Random, FGlyphAffix& OutAffix);
