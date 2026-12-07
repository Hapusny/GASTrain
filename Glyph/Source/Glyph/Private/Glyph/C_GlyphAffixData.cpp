// D2-1：词条数据表行结构与按层滚动词条

#include "Glyph/C_GlyphAffixData.h"
#include "GlyphLog.h"

int32 GetAffixTierForLayer(int32 Layer)
{
	if (Layer <= 2)return 1;
	if (Layer <= 4)return 2;
	return 3;
}

bool RollGlyphAffix(const UDataTable* AffixTable, int32 Layer, FRandomStream& Random, FGlyphAffix& OutAffix)
{
	//D2-1：表未配置时返回失败，由调用方决定回退（不生成词条）
	if (!IsValid(AffixTable)) {
		UE_LOG(LogGlyph, Warning, TEXT("RollGlyphAffix: AffixTable is not set (Layer=%d)"), Layer);
		return false;
	}

	const int32 TargetTier = GetAffixTierForLayer(Layer);
	TArray<const FGlyphAffixRow*> Candidates;
	AffixTable->ForeachRow<FGlyphAffixRow>(TEXT("RollGlyphAffix"),
		[TargetTier, &Candidates](const FName& RowName, const FGlyphAffixRow& Row)
		{
			if (Row.Tier == TargetTier && Row.MinValue <= Row.MaxValue)Candidates.Add(&Row);
			else if (Row.Tier == TargetTier) {
				UE_LOG(LogGlyph, Warning, TEXT("RollGlyphAffix: row %s has invalid range [%.3f, %.3f], skipped"),
					*RowName.ToString(), Row.MinValue, Row.MaxValue);
			}
		});

	if (Candidates.IsEmpty()) {
		UE_LOG(LogGlyph, Warning, TEXT("RollGlyphAffix: no row for Tier=%d (Layer=%d, table=%s)"),
			TargetTier, Layer, *GetNameSafe(AffixTable));
		return false;
	}

	//均匀抽取一行，再在区间内均匀滚值
	const FGlyphAffixRow* PickedRow = Candidates[Random.RandRange(0, Candidates.Num() - 1)];
	OutAffix.AffixType = PickedRow->AffixType;
	OutAffix.Tier = PickedRow->Tier;
	OutAffix.Value = Random.FRandRange(PickedRow->MinValue, PickedRow->MaxValue);

	UE_LOG(LogGlyph, Verbose, TEXT("RollGlyphAffix: Layer=%d Tier=%d Type=%d Value=%.3f"),
		Layer, OutAffix.Tier, static_cast<int32>(OutAffix.AffixType), OutAffix.Value);
	return true;
}
