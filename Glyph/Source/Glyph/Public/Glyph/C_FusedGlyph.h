// D2-3：融合刻印。主源本位 + 副源变位（A 方案）。

#pragma once

#include "CoreMinimal.h"
#include "Glyph/C_GlyphBase.h"
#include "C_FusedGlyph.generated.h"

/**
 * 融合对象：
 * - 等级/词条/三套配置继承主源；
 * - 作为本位时执行主源本位，绑定副源变位 + 同槽位的外部位变（由库存解析）；
 * - 作为变位时绑定主源、副源两套变位（作用于槽位本位）；
 * - 不可升级、不可再融合；源实例保留在本对象内（不在库容中）。
 */
UCLASS()
class GLYPH_API UC_FusedGlyph : public UC_GlyphBase
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, Category = "C|Glyph|Fused")
	TObjectPtr<UC_GlyphBase> MainGlyph;

	UPROPERTY(BlueprintReadOnly, Category = "C|Glyph|Fused")
	TObjectPtr<UC_GlyphBase> SecondaryGlyph;

	UFUNCTION(BlueprintPure, Category = "C|Glyph|Fused")
	UC_GlyphBase* GetMainGlyph() const { return MainGlyph; }

	UFUNCTION(BlueprintPure, Category = "C|Glyph|Fused")
	UC_GlyphBase* GetSecondaryGlyph() const { return SecondaryGlyph; }

	//变位角色（外部直接调用时）：依次应用主源、副源变位；库存激活走槽位解析器，分别传入主/副源
	virtual FGlyphConfigurationContext PreProcessContext_Implementation(EGlyphType BaseGlyphType, FGlyphConfigurationContext Context) override;
};
