// D2-3：融合刻印。主源本位 + 副源变位（A 方案）。

#include "Glyph/C_FusedGlyph.h"

FGlyphConfigurationContext UC_FusedGlyph::PreProcessContext_Implementation(EGlyphType BaseGlyphType, FGlyphConfigurationContext Context)
{
	if (IsValid(SecondaryGlyph))
	{
		return SecondaryGlyph->PreProcessContext(BaseGlyphType, Context);
	}
	return Context;
}
